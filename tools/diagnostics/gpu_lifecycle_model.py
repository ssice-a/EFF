"""Executable design checks, NOT Unity bindings. Python 3.11+, no GPU or game required."""
from dataclasses import dataclass, field
from itertools import permutations
import json
import unittest


@dataclass(frozen=True)
class Epoch:
    device: int
    owner: int       # lifetime, not pointer value
    page: int        # accepted UI binding or world/session generation
    path: int        # actual camera path epoch
    shape: int       # extent, format or view change


@dataclass(frozen=True)
class Ticket:
    context: Epoch
    content: str
    controls: int
    attempt: int     # retry with identical bytes still supersedes old work


@dataclass
class Lease:
    ticket: Ticket
    state: str = 'live'
    seen_packets: set = field(default_factory=set)  # bounded to test traces; real tokens must not repeat
    seen_reads: set = field(default_factory=set)
    recorded: set = field(default_factory=set)
    inflight: set = field(default_factory=set)
    readbacks: set = field(default_factory=set)
    releases: int = 0

    def collect(self):
        if self.state == 'closing' and not (self.recorded or self.inflight or self.readbacks):
            self.state = 'released'
            self.releases += 1

    def close(self):
        if self.state == 'live':
            self.state = 'closing'
        self.collect()

    def record(self, packet):
        if self.state != 'live' or packet in self.seen_packets:
            return False
        self.seen_packets.add(packet)
        self.recorded.add(packet)
        return True

    def resolve(self, packet, executed):
        # May occur AFTER logical detach. Only acknowledged cancellation clears the pin.
        if packet not in self.recorded or self.state == 'quarantined':
            return False
        self.recorded.remove(packet)
        if executed:
            self.inflight.add(packet)
        self.collect()
        return True

    def completion(self, packet, device):
        if device != self.ticket.context.device or packet not in self.inflight:
            return False
        self.inflight.remove(packet)
        self.collect()
        return True

    def read(self, packet):
        if self.state != 'live' or packet not in self.inflight or packet in self.seen_reads:
            return False
        self.seen_reads.add(packet)
        self.readbacks.add(packet)
        return True

    def callback(self, packet, *, done, error, version_ok, size_ok):
        if not done or packet not in self.readbacks:
            return False
        if not version_ok:
            # Unknown request identity is not even evidence of cancellation.
            return False
        self.readbacks.remove(packet)
        deliver = self.state == 'live' and not error and size_ok
        self.collect()
        return deliver

    def lose_device(self):
        if self.state != 'released':
            self.state = 'quarantined'  # never call a dead device


class Slot:
    """One consumer. Program sharing is outside this model, writable state is not."""
    def __init__(self, context):
        self.context = context
        self.latest = self.current = None
        self.serial = 0
        self.open = True

    def request(self, content, controls):
        if not self.open:
            return None
        self.serial += 1
        self.latest = Ticket(self.context, content, controls, self.serial)
        return self.latest

    def accept(self, ticket, *, ready=True):
        if not self.open or ticket is None or ticket != self.latest or ticket.context != self.context:
            return False
        self.latest = None
        if not ready:
            return False
        old, self.current = self.current, Lease(ticket)
        if old:
            old.close()
        return True

    def invalidate(self, replacement=None):
        self.latest = None
        if self.current:
            self.current.close()
        self.current = None
        self.open = replacement is not None
        self.context = replacement


class History:
    """Conservative simulation scheduling, no implied completion after N frames."""
    def __init__(self):
        self.read = 0
        self.last_step = -1
        self.planned = None
        self.pins = [set(), set()]

    def plan(self, step):
        target = 1 - self.read
        if self.planned is not None or step <= self.last_step or self.pins[target]:
            return False
        self.planned = (step, target)
        return True

    def commit(self, executed, packet):
        if self.planned is None:
            return False
        step, target = self.planned
        self.planned = None
        if executed:
            self.pins[self.read].add(packet)
            self.pins[target].add(packet)
            self.last_step, self.read = step, target
        return executed

    def consume(self, token):
        if self.planned:
            return False
        self.pins[self.read].add(token)
        return True

    def complete(self, token):
        for pins in self.pins:
            pins.discard(token)


BASE = Epoch(1, 1, 1, 1, 1)


def opened():
    s = Slot(BASE)
    if not s.accept(s.request('A', 0)):
        raise RuntimeError('bad setup')
    return s


class Lifecycle(unittest.TestCase):
    orders = 0

    def test_retirement_all_permitted_orders(self):
        # Two recorded packets, one already submitted with readback.
        # B may submit after a detach or be positively culled. C is culled.
        for executed in (False, True):
            events = ['detach', 'gpuA', 'callbackA', 'resolveB', 'cancelC', 'duplicateDetach']
            if executed:
                events.append('gpuB')
            for order in permutations(events):
                if order.index('detach') > order.index('duplicateDetach'):
                    continue
                if executed and order.index('gpuB') < order.index('resolveB'):
                    continue
                type(self).orders += 1
                x = opened().current
                for label in 'ABC':
                    self.assertTrue(x.record(label))
                self.assertTrue(x.resolve('A', True))
                self.assertTrue(x.read('A'))
                seen = set()
                for ev in order:
                    seen.add(ev)
                    if ev in ('detach', 'duplicateDetach'):
                        x.close()
                        self.assertFalse(x.record('D'))
                    elif ev.startswith('gpu'):
                        self.assertTrue(x.completion(ev[-1], 1))
                    elif ev == 'callbackA':
                        deliver = x.callback('A', done=True, error=False, version_ok=True, size_ok=True)
                        self.assertEqual(deliver, 'detach' not in seen)
                    elif ev == 'resolveB':
                        self.assertTrue(x.resolve('B', executed))
                    else:
                        self.assertTrue(x.resolve('C', False))
                    required = set(events) - {'duplicateDetach'}
                    self.assertEqual(x.releases, int(required <= seen))
                self.assertEqual(x.state, 'released')
                self.assertFalse(x.completion('A', 1))
                self.assertFalse(x.resolve('C', True))
        self.assertEqual(type(self).orders, 1620)

    def test_reused_generation_retry_and_failed_replacement(self):
        s = opened()
        old = s.current
        stale = s.request('A', 1)
        retry = s.request('A', 1)
        self.assertFalse(s.accept(stale))
        self.assertFalse(s.accept(retry, ready=False))
        self.assertIs(s.current, old)
        self.assertFalse(s.accept(retry))
        self.assertTrue(old.record('old'))
        t = s.request('B', 2)
        self.assertTrue(s.accept(t))
        self.assertEqual(old.state, 'closing')
        self.assertTrue(old.resolve('old', True))
        self.assertTrue(old.completion('old', 1))
        self.assertEqual(old.releases, 1)
        self.assertEqual(s.current.state, 'live')

    def test_stale_owner_page_camera_shape_or_device(self):
        for key in vars(BASE):
            s = opened()
            late = s.request('B', 0)
            s.invalidate(Epoch(**{**vars(BASE), key: 2}))
            fresh = s.request('B', 0)
            self.assertFalse(s.accept(late))
            self.assertTrue(s.accept(fresh))

    def test_device_loss_does_not_free_through_dead_device(self):
        s = opened()
        old = s.current
        old.record('A')
        old.resolve('A', True)
        old.lose_device()
        s.invalidate(Epoch(2, 1, 1, 1, 1))
        self.assertFalse(old.completion('A', 2))
        old.close()
        self.assertFalse(old.record('B'))
        self.assertEqual(old.releases, 0)
        self.assertEqual(old.state, 'quarantined')

    def test_disable_and_unconfirmed_submission(self):
        s = opened()
        late = s.request('new', 4)
        old = s.current
        old.record('A')
        s.invalidate()
        self.assertFalse(s.accept(late))
        self.assertIsNone(s.request('new', 5))
        for _ in range(1000):
            old.collect()
        self.assertEqual(old.releases, 0)
        old.resolve('A', False)
        self.assertEqual(old.releases, 1)

    def test_readback_is_not_a_gpu_completion_signal(self):
        x = opened().current
        for packet in ('bad', 'size'):
            x.record(packet)
            x.resolve(packet, True)
            x.read(packet)
            self.assertFalse(x.callback(packet, done=False, error=False, version_ok=True, size_ok=True))
            self.assertFalse(x.callback(packet, done=True, error=True, version_ok=False, size_ok=False))
            self.assertIn(packet, x.readbacks)
            self.assertFalse(x.callback(packet, done=True, error=packet=='bad',
                                        version_ok=True, size_ok=packet!='size'))
        x.close()
        self.assertFalse(x.readbacks)
        self.assertEqual(x.releases, 0)
        x.completion('bad', 1)
        x.completion('size', 1)
        self.assertEqual(x.releases, 1)

    def test_no_swap_on_cull_and_two_cameras(self):
        h = History()
        self.assertTrue(h.plan(1))
        self.assertFalse(h.plan(1))
        self.assertFalse(h.commit(False, 'culled'))
        self.assertEqual(h.read, 0)
        self.assertTrue(h.plan(1))
        self.assertTrue(h.commit(True, 'dispatch1'))
        self.assertEqual(h.read, 1)
        self.assertTrue(h.consume('viewA'))
        self.assertTrue(h.consume('viewB'))
        self.assertFalse(h.plan(1))
        self.assertFalse(h.plan(2))
        h.complete('dispatch1')
        self.assertTrue(h.plan(2))
        h.commit(True, 'dispatch2')
        self.assertEqual(h.read, 0)
        h.complete('dispatch2')
        h.complete('viewA')
        self.assertFalse(h.plan(3))  # viewB still reading 1
        h.complete('viewB')
        self.assertTrue(h.plan(3))

    def test_old_completion_never_frees_new_packet(self):
        x = opened().current
        self.assertTrue(x.record('unique'))
        self.assertTrue(x.resolve('unique', True))
        self.assertTrue(x.read('unique'))
        self.assertTrue(x.callback('unique', done=True, error=False, version_ok=True, size_ok=True))
        self.assertFalse(x.read('unique'))
        self.assertTrue(x.completion('unique', 1))
        self.assertFalse(x.record('unique'))
        x.record('other')
        x.resolve('other', True)
        x.close()
        self.assertFalse(x.completion('unique', 1))
        self.assertEqual(x.releases, 0)
        self.assertTrue(x.completion('other', 1))
        self.assertEqual(x.releases, 1)

    def test_owner_isolation(self):
        a, b = History(), History()
        a.plan(1)
        a.commit(True, 'A')
        self.assertTrue(b.plan(1))
        self.assertEqual(b.read, 0)
        self.assertFalse(b.pins[1])


if __name__ == '__main__':
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(Lifecycle))
    print(json.dumps(dict(scope='policy model only', tests=result.testsRun, orders=Lifecycle.orders,
                          success=result.wasSuccessful())))
    raise SystemExit(0 if result.wasSuccessful() else 1)

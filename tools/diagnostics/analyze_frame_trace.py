"""Read EFF frame CSV or the asynchronous hitch log. Do not infer skill IDs."""
import argparse
import csv
import json
import math
import re
from collections import Counter
from pathlib import Path


# Exclusive self-time buckets only. Older captures contain the first two;
# absent detail counters are zero, not estimates from the inclusive peak.
PREPARATION = ('prepare', 'nativePrepare', 'prepLayout', 'prepCompose', 'prepCarrier', 'prepMatch',
               'prepMaterials', 'prepConsumer', 'prepCommit', 'prepView', 'prepDiscovery', 'prepIsolate')


def parse_hitch(line):
    """The limited log has only nonempty counters and may contain deferred peaks."""
    body = line.partition('[EFF-FRAME-HITCH] ')[2]
    if not body:
        return None
    fields, marker, detail = body.partition(' selfMs/calls:')
    if not marker:
        raise ValueError('missing frame trace counters')
    item = dict(token.split('=', 1) for token in fields.split() if '=' in token)
    for name, ms, count in re.findall(r'(\w+)=([0-9.]+)/(\d+)', detail):
        item[name + 'Ms'] = ms
        item[name + 'Calls'] = count
    return item


def read_rows(path):
    with path.open(encoding='utf-8-sig', errors='replace', newline='') as stream:
        is_csv = path.suffix.lower() == '.csv'
        for row in csv.DictReader(stream) if is_csv else map(parse_hitch, stream):
            if row:
                yield row


def summary(path, limit=10):
    results = []
    flags = Counter()
    for row in read_rows(path):
        stages = {k[:-5]: float(row[k[:-5]+'Ms']) for k in row if k.endswith('Calls') and int(row[k])}
        wall, covered, other = (float(row[key]) for key in ('wallMs', 'coveredMs', 'otherMs'))
        if any(not math.isfinite(t) or t < 0 for t in (wall, covered, other, *stages.values())):
            raise ValueError('invalid duration')
        # The bounded text log rounds to .001 ms per bucket.
        if abs(covered+other-wall) > .003 or abs(sum(stages.values())-covered) > .025:
            raise ValueError('frame totals do not reconcile: '+row['frame'])
        for flag in ['loading', 'video', 'changed', 'hidden']:
            flags[flag] += int(row[flag])
        flags['notFocused'] += int(not int(row['focused']))
        flags['wallOver50ms'] += int(wall >= 50)
        flags['wallOver100ms'] += int(wall >= 100)
        peak = max(stages, key=stages.get, default=None)
        results.append(dict(frame=int(row['frame']), nextFrame=int(row.get('nextFrame', row.get('next'))),
                            endTickMs=int(row['endTickMs']), wallMs=wall, coveredMs=covered, otherMs=other,
                            preparationMs=round(sum(stages.get(k, 0) for k in PREPARATION), 4),
                            prepareWaitMs=stages.get('prepareWait', 0),
                            largestSelf=peak, largestSelfMs=stages.get(peak, 0),
                            longestEvent=row['slow'], inclusiveMs=float(row['slowMs']),
                            key=row['key'], evictedViews=int(row['views']), viewBytes=int(row['viewBytes']),
                            flags=[n for n in ('loading','video','changed','hidden') if int(row[n])]
                                  + ([] if int(row['focused']) else ['notFocused']),
                            stagesMs=stages))
    if not results:
        raise ValueError('No frame traces. Use a new *_frames.csv or a log containing [EFF-FRAME-HITCH].')
    results.sort(key=lambda r:r['wallMs'], reverse=True)
    return dict(source=str(path), rows=len(results),
                scope='rolling history' if path.suffix.lower()=='.csv' else 'rate-limited events only',
                counts=dict(flags), worst=results[:limit])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('file', type=Path)
    parser.add_argument('--top', type=int, default=10)
    args = parser.parse_args()
    if args.top < 1:
        parser.error('--top must be positive')
    try:
        result = summary(args.file, args.top)
    except (OSError, ValueError, KeyError, TypeError) as exc:
        parser.error(str(exc))
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()

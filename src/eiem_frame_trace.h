#pragma once
// Main-thread, hook-to-hook wall time, NOT GPU time or a Present measurement.
// No Unity references, names, or file I/O on the sampling path. A sample is
// labeled with the actual two Update frame numbers (they can skip).
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace EiemFrameTrace {

enum class Kind : unsigned {
  Prepare, NativePrepare, Reclaim, DependencyRelease,
  Capture, Snapshot, Matrices, Release,
  EffectPrefab, EffectStep, EffectCreate, EffectPlay,
  MaterialSlot, MaterialSwitch, Commit, GpuProbe, PrepareWait, NativeMatrices,
  PrepLayout, PrepCompose, PrepCarrier, PrepMatch, PrepMaterials, PrepConsumer, PrepCommit, PrepView, PrepDiscovery, PrepIsolate,
  // Frame phases are parents, not additional estimates of the above work.
  Runtime, Lod, Input, Animation, Material, Shapes, Surface, Post, Cloth,
  Count
};
constexpr size_t N = static_cast<size_t>(Kind::Count);
constexpr const char* Names[] = {
  "prepare","nativePrepare","reclaim","depRelease",
  "capture","snapshot","matrices","captureRelease",
  "fxPrefab","fxStep","fxCreate","fxPlay",
  "materialSlot","materialSwitch","commit","gpuProbe","prepareWait","nativeMatrices",
  "prepLayout","prepCompose","prepCarrier","prepMatch","prepMaterials","prepConsumer","prepCommit","prepView","prepDiscovery","prepIsolate",
  "runtime","lod","input","animation","material","shapes","surface","post","cloth"
};
static_assert(sizeof(Names)/sizeof(*Names)==N);
constexpr size_t Index(Kind k) noexcept { return static_cast<size_t>(k); }
inline const char* Name(Kind k) noexcept { return k==Kind::Count ? "none" : Names[Index(k)]; }
inline int64_t Now() noexcept {
  LARGE_INTEGER t{};
  QueryPerformanceCounter(&t);
  return t.QuadPart;
}

struct Sample {
  int frame = 0, next = 0;
  int64_t start = 0, frequency = 0;
  uint64_t endMs = 0, views = 0, viewBytes = 0;
  bool hidden = false, loading = false, video = false, focused = false, transition = false;
  double wall = 0, covered = 0, other = 0;
  std::array<double,N> self{};
  std::array<unsigned,N> calls{};
  // Inclusive slowest event, not another bucket to add to covered time.
  Kind slow{};
  uint64_t slowKey = 0;
  double slowMs = 0, slowOffset = 0;
};

struct Span;
struct Cursor {
  Sample sample{};
  Span* top = nullptr;
  int64_t change = 0;
  std::array<int64_t,N> ticks{};
  double average = 16.67;
  uint64_t limitStart = 0;
  unsigned emitted = 0, suppressed = 0;
  Sample worst{};
  void Charge(int64_t now) noexcept;
};
// Only the Unity thread which reached Boundary is armed. Workers do not
// charge parallel preparation to the main thread, even across split TUs.
inline thread_local Cursor cursor;

struct Span {
  Kind kind;
  uint64_t key;
  int64_t start = 0;
  Span* parent = nullptr;
  bool live = false;
  explicit Span(Kind k, uint64_t id=0) noexcept : kind(k), key(id) {
    auto& c = cursor;
    if (!c.sample.frequency) return;
    live = true;
    start = Now();
    c.Charge(start);
    parent = c.top;
    c.top = this;
    ++c.sample.calls[Index(kind)];
  }
  Span(const Span&) = delete;
  Span& operator=(const Span&) = delete;
  void Peak(int64_t end) const noexcept {
    auto& s = cursor.sample;
    if (kind >= Kind::Runtime || end <= start) return;
    const double ms = double(end-start)*1000.0/s.frequency;
    if (ms > s.slowMs) {
      s.slow = kind; s.slowMs = ms; s.slowKey = key;
      s.slowOffset = double(start-s.start)*1000.0/s.frequency;
    }
  }
  void Stop() noexcept {
    if (!live) return;
    const auto end = Now();
    auto& c = cursor;
    c.Charge(end);
    Peak(end);
    c.top = parent;
    live = false;
  }
  ~Span() noexcept { Stop(); }
};

inline void Cursor::Charge(int64_t now) noexcept {
  if (top && now > change) ticks[Index(top->kind)] += now - change;
  change = now;
}

inline void Reclaimed(uint64_t views, uint64_t bytes) noexcept {
  auto& s = cursor.sample;
  if (s.frequency) { s.views += views; s.viewBytes += bytes; }
}

// The UI thread copies once per manual export. Formatting and writing happen
// AFTER unlocking. The frame hook never waits for disk or even for this copy.
constexpr size_t Capacity = 4096;
struct Journal {
  SRWLOCK lock = SRWLOCK_INIT;
  std::array<Sample,Capacity> rows{};
  size_t write = 0, size = 0;
  unsigned missed = 0; // single Unity writer
  void Push(const Sample& row) noexcept {
    if (!TryAcquireSRWLockExclusive(&lock)) { ++missed; return; }
    rows[write] = row;
    write = (write+1)%Capacity;
    if (size < Capacity) ++size;
    ReleaseSRWLockExclusive(&lock);
  }
  std::vector<Sample> Copy() {
    std::vector<Sample> copy(Capacity);
    AcquireSRWLockShared(&lock);
    const size_t count = size;
    const size_t begin = (write+Capacity-count)%Capacity;
    for (size_t i=0; i<count; ++i) copy[i] = rows[(begin+i)%Capacity];
    ReleaseSRWLockShared(&lock);
    copy.resize(count);
    return copy;
  }
};
inline Journal journal;

// A narrow text event goes to the existing asynchronous log queue. Never
// write every frame to that queue. Keep the worst overflow event per second.
template<class Write>
inline void Emit(const Sample& s, unsigned suppressed, Write write) {
  char detail[1536]{};
  size_t pos = 0;
  for (size_t i=0; i<N; ++i) if (s.calls[i]) {
    const int n = std::snprintf(detail+pos,sizeof(detail)-pos," %s=%.3f/%u",
                                Names[i],s.self[i],s.calls[i]);
    if (n<=0 || static_cast<size_t>(n)>=sizeof(detail)-pos) break;
    pos+=size_t(n);
  }
  write("[EFF-FRAME-HITCH] frame=%d next=%d endTickMs=%llu wallMs=%.3f coveredMs=%.3f otherMs=%.3f "
        "hidden=%d changed=%d loading=%d video=%d focused=%d views=%llu viewBytes=%llu "
        "slow=%s slowMs=%.3f offsetMs=%.3f key=%016llX suppressed=%u exportMisses=%u selfMs/calls:%s",
        s.frame,s.next,s.endMs,s.wall,s.covered,s.other,int(s.hidden),int(s.transition),
        int(s.loading),int(s.video),int(s.focused),s.views,s.viewBytes,(s.slowMs>0 ? Name(s.slow) : "none"),
        s.slowMs,s.slowOffset,s.slowKey,suppressed,journal.missed,detail);
}

template<class Write>
inline void Boundary(int frame, int64_t now, int64_t freq, uint64_t endMs,
                     bool hidden, bool loading, bool video, Write write) {
  auto& c = cursor;
  auto& s = c.sample;
  const bool valid = s.frequency > 0 && freq == s.frequency && now > s.start;
  if (valid && frame == s.frame) return;
  if (valid) {
    c.Charge(now);
    for (auto p=c.top; p; p=p->parent) p->Peak(now);
    s.next=frame; s.endMs=endMs;
    s.wall=double(now-s.start)*1000.0/freq;
    s.loading |= loading; s.video |= video;
    for (size_t i=0; i<N; ++i) {
      s.self[i] = double(c.ticks[i])*1000.0/freq;
      s.covered += s.self[i];
    }
    s.other = (std::max)(0.0,s.wall-s.covered);
    journal.Push(s);
    if (endMs-c.limitStart>=1000) {
      if (c.suppressed) Emit(c.worst,c.suppressed,write);
      c.limitStart=endMs; c.emitted=c.suppressed=0; c.worst={};
    }
    const double threshold = (std::clamp)(c.average*2.5,33.3,100.0);
    if (s.wall >= threshold || s.slowMs >= 15.0) {
      if (c.emitted<4) { ++c.emitted; Emit(s,0,write); }
      else {
        ++c.suppressed;
        if (s.wall > c.worst.wall) c.worst=s;
      }
    }
    if (s.focused && !s.loading && !s.video && s.wall < 100)
      c.average = 0.96*c.average + 0.04*s.wall;
  }
  s={}; c.ticks.fill(0); c.change=now;
  s.frame=frame; s.start=now; s.frequency=freq;
  s.hidden=hidden; s.loading=loading; s.video=video;
  // Capture/engine callbacks can reach EnsureFrameUpdated mid-scope. Split
  // that span at the boundary instead of charging its lifetime twice.
  for (auto p=c.top; p; p=p->parent) {
    p->start=now;
    ++s.calls[Index(p->kind)];
  }
}
inline void Committed(bool hidden, bool loading) noexcept {
  auto& s=cursor.sample;
  s.transition = s.hidden != hidden;
  s.hidden = hidden;
  s.loading |= loading;
}
inline void Focused(bool value) noexcept { cursor.sample.focused=value; }

inline std::string Csv() {
  const auto rows=journal.Copy();
  std::string text="frame,nextFrame,startQpc,qpcFrequency,endTickMs,wallMs,coveredMs,otherMs,"
                   "hidden,changed,loading,video,focused,views,viewBytes,slow,slowMs,offsetMs,key";
  for (const auto* name:Names) {
    text+=',';text+=name;text+="Ms,";text+=name;text+="Calls";
  }
  text+='\n';
  char buf[512];
  for (const auto& s : rows) {
    std::snprintf(buf,sizeof(buf),"%d,%d,%lld,%lld,%llu,%.4f,%.4f,%.4f,%d,%d,%d,%d,%d,%llu,%llu,%s,%.4f,%.4f,%016llX",
                  s.frame,s.next,s.start,s.frequency,s.endMs,s.wall,s.covered,s.other,int(s.hidden),
                  int(s.transition),int(s.loading),int(s.video),int(s.focused),s.views,s.viewBytes,
                  (s.slowMs>0 ? Name(s.slow) : "none"),s.slowMs,s.slowOffset,s.slowKey);
    text+=buf;
    for (size_t i=0;i<N;++i) {
      std::snprintf(buf,sizeof(buf),",%.4f,%u",s.self[i],s.calls[i]);
      text+=buf;
    }
    text+='\n';
  }
  return text;
}
} // namespace EiemFrameTrace

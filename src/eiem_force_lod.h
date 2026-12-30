#pragma once
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

// Engine-level 3-mode Force LOD0 state & Ins panel channel.
// Pure C++ (zero Unity/IL2CPP dependencies) so UI, config, and unit tests share it cleanly.
namespace EiemForceLod {

enum class Mode : int {
  Off = 0,       // Native game LOD distance switching (default; no forced writes)
  Character = 1, // Characters, squad, NPCs, enemies & weapons locked to LOD0; world stays native
  All = 2,       // Characters + entire world (terrain, foliage, buildings) locked to LOD0
};

inline Mode ClampMode(int raw) noexcept {
  if (raw <= 0) return Mode::Off;
  if (raw >= 2) return Mode::All;
  return Mode::Character;
}

inline const char* ModeName(Mode mode) noexcept {
  switch (mode) {
    case Mode::Character: return "character";
    case Mode::All: return "all";
    default: return "off";
  }
}

inline bool ParseMode(std::string_view text, Mode& out) noexcept {
  std::string low;
  low.reserve(text.size());
  for (unsigned char c : text) {
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
    low.push_back(static_cast<char>(std::tolower(c)));
  }
  if (low == "0" || low == "off" || low == "false" || low == "none") {
    out = Mode::Off;
    return true;
  }
  if (low == "1" || low == "character" || low == "characters" || low == "char" || low == "npc") {
    out = Mode::Character;
    return true;
  }
  if (low == "2" || low == "all" || low == "global" || low == "world" || low == "ultra") {
    out = Mode::All;
    return true;
  }
  return false;
}

struct Options {
  Mode mode = Mode::Off;
  bool keepFarClothFace = true;

  bool operator==(const Options& o) const noexcept {
    return mode == o.mode && keepFarClothFace == o.keepFarClothFace;
  }
  bool operator!=(const Options& o) const noexcept { return !(*this == o); }
};

struct Status {
  bool ready = false;
  bool skippedExternal = false;
  int hooksArmed = 0;
  Mode appliedMode = Mode::Off;
  bool appliedKeepFarClothFace = true;
  size_t trackedModels = 0;
  size_t trackedParts = 0;
  size_t trackedNpcs = 0;
};

class Channel {
  mutable std::mutex lock;
  Options desired;
  Options baseline;
  bool testOff = false;
  std::atomic<bool> frozen{false};
  std::atomic<bool> changed{false};

  void SetDesired(Options next) {
    if (desired == next) return;
    desired = next;
    if (frozen.load(std::memory_order_relaxed))
      changed.store(true, std::memory_order_release);
    else
      revision.fetch_add(1, std::memory_order_release);
  }
  bool modeOverride = false;
  bool clothFaceOverride = false;
  std::shared_ptr<const Status> published;

 public:
  std::atomic<uint64_t> revision{1};

  Options Read() const {
    std::lock_guard<std::mutex> guard(lock);
    return desired;
  }

  // Only the performance monitor owns this transient layer. Never persist
  // a comparison phase or replace the user's per-field preference flags.
  bool Frozen() const noexcept { return frozen.load(std::memory_order_acquire); }

  bool BeginTest() {
    std::lock_guard<std::mutex> guard(lock);
    if (frozen.load(std::memory_order_relaxed)) return false;
    baseline = desired;
    testOff = false;
    changed.store(false, std::memory_order_relaxed);
    frozen.store(true, std::memory_order_release);
    return true;
  }

  bool TestUnchanged() const noexcept {
    return Frozen() && !changed.load(std::memory_order_acquire);
  }

  Options Effective() const {
    std::lock_guard<std::mutex> guard(lock);
    if (!frozen.load(std::memory_order_relaxed)) return desired;
    return testOff ? Options{Mode::Off, baseline.keepFarClothFace} : baseline;
  }

  bool SetTestOff(bool off) {
    std::lock_guard<std::mutex> guard(lock);
    if (!TestUnchanged()) return false;
    if (testOff != off) {
      testOff = off;
      revision.fetch_add(1, std::memory_order_release);
    }
    return true;
  }

  void EndTest() {
    std::lock_guard<std::mutex> guard(lock);
    if (!frozen.load(std::memory_order_relaxed)) return;
    const bool dirty = testOff || desired != baseline;
    testOff = false;
    frozen.store(false, std::memory_order_release);
    if (dirty) revision.fetch_add(1, std::memory_order_release);
  }

  void Write(Options next, bool fromUi = true) {
    std::lock_guard<std::mutex> guard(lock);
    if (fromUi && Frozen()) return;
    if (fromUi) modeOverride = clothFaceOverride = true;
    SetDesired(next);
  }

  // A panel edit or a partial eff_gui.ini must not pin the other setting.
  // Merge under the same lock as config reloads rather than writing a stale snapshot.
  bool WriteOverrides(Options next, bool setMode, bool setClothFace, bool loading = false) {
    if (!setMode && !setClothFace) return false;
    std::lock_guard<std::mutex> guard(lock);
    if (!loading && Frozen()) return false;
    if (setMode) modeOverride = true;
    else next.mode = desired.mode;
    if (setClothFace) clothFaceOverride = true;
    else next.keepFarClothFace = desired.keepFarClothFace;
    SetDesired(next);
    return true;
  }

  void SeedFromConfig(Options defaults) {
    std::lock_guard<std::mutex> guard(lock);
    if (modeOverride) defaults.mode = desired.mode;
    if (clothFaceOverride) defaults.keepFarClothFace = desired.keepFarClothFace;
    SetDesired(defaults);
  }

  bool HasUiOverride() const {
    std::lock_guard<std::mutex> guard(lock);
    return modeOverride || clothFaceOverride;
  }

  void Publish(std::shared_ptr<const Status> next) {
    std::atomic_store(&published, std::move(next));
  }

  std::shared_ptr<const Status> View() const {
    return std::atomic_load(&published);
  }
};

}  // namespace EiemForceLod

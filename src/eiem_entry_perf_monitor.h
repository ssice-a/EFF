#pragma once
#include "eiem_dds_texture.h"
#include "eiem_file_io.h"
#include "eiem_perf_types.h"
#include "eiem_version.h"
#include <dxgi1_4.h>
#include <psapi.h>
#include <wrl/client.h>

namespace Entry {
#if !defined(EIEM_SPLIT_TU_BUILD)
namespace DemandGenerationReload {
bool IsReloadInFlight() noexcept;
void RequestComparisonVisibility(bool hidden) noexcept;
}
#endif

// Real-time Performance & Stutter Attribution runtime monitor.
// ZERO-IDLE-COST INVARIANT:
//   When RuntimeControls::panel.perfSampleLevel == 0 AND no A/B test is active,
//   BeginFrame/EndFrame return after 1 relaxed atomic load (~0 ns): zero DXGI
//   calls, zero memory polling, zero per-Mod ledger walks, zero UI wakeups.
namespace RuntimePerf {

using EiemPerf::AbPhase;
using EiemPerf::AbTestState;
using EiemPerf::Bucket;
using EiemPerf::DemandLoadEvent;
using EiemPerf::HitchRecord;
using EiemPerf::LeakCounters;
using EiemPerf::ModPerfRow;
using EiemPerf::PerfSnapshot;
using EiemPerf::SampleLevel;
using EiemPerf::kBucketCount;
using EiemPerf::kHistoryCapacity;
using EiemPerf::kMaxDemandEvents;
using EiemPerf::kMaxHitches;

struct DxgiVramSampler {
  bool initAttempted = false;
  // Raw pointer detached intentionally: never call DXGI COM Release() inside
  // DLL_PROCESS_DETACH static destructors under the Windows loader lock.
  // Owned strictly by the off-main-thread Win32 poller (never called on Unity thread).
  IDXGIAdapter3* adapter3 = nullptr;
  HMODULE dxgiMod = nullptr;

  bool Query(float& outUsedMb, float& outBudgetMb) noexcept {
    if (!initAttempted) {
      initAttempted = true;
      using CreateFactoryFn = HRESULT(WINAPI*)(REFIID, void**);
      dxgiMod = GetModuleHandleW(L"dxgi.dll");
      if (!dxgiMod) dxgiMod = LoadLibraryW(L"dxgi.dll");
      if (dxgiMod) {
        auto createFn = reinterpret_cast<CreateFactoryFn>(GetProcAddress(dxgiMod, "CreateDXGIFactory1"));
        if (createFn) {
          Microsoft::WRL::ComPtr<IDXGIFactory4> factory;
          if (SUCCEEDED(createFn(IID_PPV_ARGS(&factory))) && factory) {
            // On dual-GPU laptops (AMD iGPU + NVIDIA/AMD dGPU, or Intel + dGPU), prefer the
            // hardware adapter actively reporting non-zero CurrentUsage for this game process;
            // fall back to largest DedicatedVideoMemory / local budget when idle.
            Microsoft::WRL::ComPtr<IDXGIAdapter3> bestActive;
            UINT64 bestActiveUsage = 0;
            Microsoft::WRL::ComPtr<IDXGIAdapter3> bestFallback;
            SIZE_T bestDedicated = 0;
            UINT64 bestBudget = 0;
            for (UINT i = 0; i < 32; ++i) {
              Microsoft::WRL::ComPtr<IDXGIAdapter1> cand;
              if (FAILED(factory->EnumAdapters1(i, &cand)) || !cand) break;
              DXGI_ADAPTER_DESC1 desc{};
              if (FAILED(cand->GetDesc1(&desc))) continue;
              if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
              Microsoft::WRL::ComPtr<IDXGIAdapter3> cand3;
              if (FAILED(cand.As(&cand3)) || !cand3) continue;
              DXGI_QUERY_VIDEO_MEMORY_INFO info{};
              if (FAILED(cand3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info))) continue;
              if (info.CurrentUsage > 0 && (!bestActive || info.CurrentUsage > bestActiveUsage)) {
                bestActiveUsage = info.CurrentUsage;
                bestActive = cand3;
              }
              if (!bestFallback ||
                  desc.DedicatedVideoMemory > bestDedicated ||
                  (desc.DedicatedVideoMemory == bestDedicated && info.Budget > bestBudget)) {
                bestDedicated = desc.DedicatedVideoMemory;
                bestBudget = info.Budget;
                bestFallback = cand3;
              }
            }
            Microsoft::WRL::ComPtr<IDXGIAdapter3> chosen = bestActive ? bestActive : bestFallback;
            if (chosen) adapter3 = chosen.Detach();
          }
        }
      }
    }
    if (!adapter3) return false;
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    if (FAILED(adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info))) return false;
    outUsedMb = float(double(info.CurrentUsage) / (1024.0 * 1024.0));
    outBudgetMb = float(double(info.Budget) / (1024.0 * 1024.0));
    return outBudgetMb > 1.f;
  }
};

struct AbAccumulator {
  std::vector<float> frameMs;
  double totalFrameMs = 0.0;
  double totalEffMs = 0.0;
  double vramSum = 0.0;
  double ramSum = 0.0;
  uint32_t memSamples = 0;
  void Reset() noexcept {
    frameMs.clear();
    frameMs.reserve(512);
    totalFrameMs = 0.0;
    totalEffMs = 0.0;
    vramSum = 0.0;
    ramSum = 0.0;
    memSamples = 0;
  }
  void Push(float dtMs, float effMs, float vramMb, float ramMb) {
    if (frameMs.size() < 4096) frameMs.push_back(dtMs);
    totalFrameMs += double(dtMs);
    totalEffMs += double(effMs);
    if (vramMb > 0.f || ramMb > 0.f) {
      vramSum += double(vramMb);
      ramSum += double(ramMb);
      ++memSamples;
    }
  }
  void Finalize(float& outFps, float& outP1Low, float& outAvgMs, float& outEffMs,
                float& outVram, float& outRam, uint32_t& outFrames) const {
    outFrames = uint32_t(frameMs.size());
    if (frameMs.empty()) {
      outFps = outP1Low = outAvgMs = outEffMs = outVram = outRam = 0.f;
      return;
    }
    outAvgMs = float(totalFrameMs / double(frameMs.size()));
    outFps = outAvgMs > 0.01f ? float(1000.0 / double(outAvgMs)) : 0.f;
    outEffMs = float(totalEffMs / double(frameMs.size()));
    std::vector<float> sorted = frameMs;
    std::sort(sorted.begin(), sorted.end());
    const float p99 = EiemPerf::SortedPercentile(sorted, 99.0);
    outP1Low = p99 > 0.01f ? float(1000.0 / double(p99)) : 0.f;
    outVram = memSamples > 0 ? float(vramSum / double(memSamples)) : 0.f;
    outRam = memSamples > 0 ? float(ramSum / double(memSamples)) : 0.f;
  }
};

struct MonitorState {
  int64_t freq = 10000000;
  int64_t prevFrameQpc = 0;
  int currentFrame = -1;
  bool frameActive = false;
  std::array<int64_t, kBucketCount> curFrameTicks{};
  std::array<float, kBucketCount> pendingMainThreadDemandMs{};

  // Rolling 240-frame history (owned by Unity main thread)
  std::array<float, kHistoryCapacity> histFrameMs{};
  std::array<float, kHistoryCapacity> histEffMs{};
  std::array<uint8_t, kHistoryCapacity> histHitch{};
  std::array<std::array<float, kBucketCount>, kHistoryCapacity> histBuckets{};
  uint32_t histWrite = 0;
  uint32_t histCount = 0;
  uint32_t hitchCountTotal = 0;
  float rollingAvgFrameMs = 16.67f;

  // Hitch log (newest first, max kMaxHitches)
  std::deque<HitchRecord> hitches;

  // Cross-thread Mod-hit demand-load ring (tiny mutex; only hit when a Mod bundle prepares)
  std::mutex demandMutex;
  std::deque<DemandLoadEvent> demandEvents;
  std::atomic<uint64_t> pendingMainDemandMicros{0};
  std::atomic<uint64_t> pendingAsyncDemandMicros{0};

  // Cached 2 Hz RAM/VRAM (polled strictly off the Unity main thread) & 1 Hz Mod ledger
  DxgiVramSampler vramSampler;
  ULONGLONG lastAsyncMemPollTick = 0;
  std::atomic<float> asyncRamWorkingSetMb{0.f};
  std::atomic<float> asyncRamPrivateMb{0.f};
  std::atomic<float> asyncVramUsedMb{0.f};
  std::atomic<float> asyncVramBudgetMb{0.f};
  std::atomic<bool> asyncVramAvailable{false};
  std::atomic<bool> forceMemPoll{false};
  ULONGLONG lastMemQueryTick = 0;
  ULONGLONG lastLedgerTick = 0;
  ULONGLONG lastPublishTick = 0;
  float ramWorkingSetMb = 0.f;
  float ramPrivateMb = 0.f;
  float vramUsedMb = 0.f;
  float vramBudgetMb = 0.f;
  bool vramAvailable = false;
  bool texStreamAvailable = false;
  bool texStreamActive = false;
  bool texNonStreamAvailable = false;
  float texCurrentMb = 0.f;
  float texDesiredMb = 0.f;
  float texTargetMb = 0.f;
  float texNonStreamMb = 0.f;
  float texBudgetMb = 0.f;

  uint64_t totalActiveModVramBytes = 0;
  uint64_t totalInstalledModVramBytes = 0;
  std::vector<ModPerfRow> cachedMods;
  LeakCounters cachedCounters{};

  // Manual leak baseline
  bool hasBaseline = false;
  uint64_t baselineTimestampMs = 0;
  LeakCounters baseline{};

  // 3-second causal A/B test state machine
  std::atomic_bool abRunning{false};
  AbTestState ab{};
  AbAccumulator abOn{}, abOff{};
  ULONGLONG abPhaseStartTick = 0;
  ULONGLONG abSettledAtTick = 0;
  ULONGLONG abRetryAtTick = 0;
  unsigned abRestoreRetries = 0;
  bool abSawRestoredVisibility = false;

  // Report export feedback
  std::string lastExportPath;
  std::string lastExportError;
  uint64_t snapshotVersion = 0;
};

inline MonitorState& State() noexcept {
  static MonitorState s;
  return s;
}

inline SampleLevel ActiveLevel() noexcept {
  const auto lvl = static_cast<SampleLevel>(
      RuntimeControls::panel.perfSampleLevel.load(std::memory_order_relaxed));
  if (lvl != SampleLevel::Off) return lvl;
  return State().abRunning.load(std::memory_order_relaxed) ? SampleLevel::Detailed : SampleLevel::Off;
}

bool IsSampling() noexcept {
  return ActiveLevel() != SampleLevel::Off;
}

bool IsAbTestRunning() noexcept {
  return State().abRunning.load(std::memory_order_acquire);
}

void ResetIfActive() noexcept {
  auto& st = State();
  if (!st.frameActive && st.prevFrameQpc == 0) return;
  st.frameActive = false;
  st.prevFrameQpc = 0;
  st.curFrameTicks.fill(0);
  st.pendingMainDemandMicros.store(0, std::memory_order_relaxed);
  st.pendingAsyncDemandMicros.store(0, std::memory_order_relaxed);
}

void BeginFrame(int frame, int64_t nowQpc, int64_t freq) noexcept {
  if (!IsSampling()) {
    ResetIfActive();
    return;
  }
  auto& st = State();
  if (freq > 0) st.freq = freq;
  st.currentFrame = frame;
  st.curFrameTicks.fill(0);
  st.frameActive = true;
  // Reset prevFrameQpc if there was a long pause (> 5 seconds) since last sample
  if (st.prevFrameQpc > 0) {
    const double gapSec = double(nowQpc - st.prevFrameQpc) / double(st.freq);
    if (gapSec < 0.0 || gapSec > 5.0) st.prevFrameQpc = nowQpc;
  } else {
    st.prevFrameQpc = nowQpc;
  }
}

void AddBucketTicks(Bucket bucket, int64_t ticks) noexcept {
  auto& st = State();
  if (!st.frameActive || ticks <= 0) return;
  const size_t idx = static_cast<size_t>(bucket);
  if (idx < kBucketCount) st.curFrameTicks[idx] += ticks;
}

inline std::vector<std::string> ParseDemandModIds(const std::string& summary) {
  std::vector<std::string> ids;
  size_t pos = 0;
  while (pos < summary.size()) {
    size_t comma = summary.find(',', pos);
    std::string tok = summary.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
    size_t b = tok.find_first_not_of(" \t");
    size_t e = tok.find_last_not_of(" \t");
    if (b != std::string::npos && e != std::string::npos && b <= e) {
      std::string clean = tok.substr(b, e - b + 1);
      if (!clean.empty() && clean[0] != '+') ids.push_back(std::move(clean));
    }
    if (comma == std::string::npos) break;
    pos = comma + 1;
  }
  return ids;
}

void RecordDemandLoad(uint64_t bundleHash, const std::string& modsSummary, double prepareMs,
                      size_t openedHeaders, size_t preparedInputs, size_t materials,
                      double headerReadMs, double materialBuildMs, double texturePrepMs) noexcept {
  try {
    auto& st = State();
    DemandLoadEvent ev{};
    ev.timestampMs = GetTickCount64();
    ev.bundleHash = bundleHash;
    ev.modsSummary = modsSummary;
    ev.modIds = ParseDemandModIds(modsSummary);
    ev.prepareMs = float(std::max(0.0, prepareMs));
    ev.headerReadMs = float(std::max(0.0, headerReadMs));
    ev.materialBuildMs = float(std::max(0.0, materialBuildMs));
    ev.texturePrepMs = float(std::max(0.0, texturePrepMs));
    ev.openedHeaders = uint32_t(openedHeaders);
    ev.preparedInputs = uint32_t(preparedInputs);
    ev.materials = uint32_t(materials);
    {
      std::lock_guard<std::mutex> lock(st.demandMutex);
      st.demandEvents.push_front(std::move(ev));
      while (st.demandEvents.size() > kMaxDemandEvents) st.demandEvents.pop_back();
    }
    if (IsSampling() && prepareMs > 0.0) {
      const uint64_t us = uint64_t(prepareMs * 1000.0);
      if (UnityApi::OnMainThreadFast()) {
        st.pendingMainDemandMicros.fetch_add(us, std::memory_order_relaxed);
      } else {
        st.pendingAsyncDemandMicros.fetch_add(us, std::memory_order_relaxed);
      }
    }
  } catch (...) {}
}

// Runs exclusively on the Win32 poller thread (StartImpl) so CreateDXGIFactory1 /
// EnumAdapters1 / QueryVideoMemoryInfo and overlay DXGI hooks never run on the Unity
// main thread or ImGui UI thread. Zero idle cost when perf sampling is Off.
void PollSystemMemoryOffMainThread(bool force) noexcept {
  if (RuntimeControls::panel.stopping.load(std::memory_order_acquire)) return;
  auto& st = State();
  const bool forced = force || st.forceMemPoll.exchange(false, std::memory_order_acq_rel);
  if (!forced && !IsSampling()) return;
  const ULONGLONG nowTick = GetTickCount64();
  if (!forced && st.lastAsyncMemPollTick != 0 && nowTick >= st.lastAsyncMemPollTick &&
      (nowTick - st.lastAsyncMemPollTick) < 500ULL) return;
  st.lastAsyncMemPollTick = nowTick;
  try {
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof(pmc);
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
      st.asyncRamWorkingSetMb.store(float(double(pmc.WorkingSetSize) / (1024.0 * 1024.0)), std::memory_order_relaxed);
      st.asyncRamPrivateMb.store(float(double(pmc.PrivateUsage) / (1024.0 * 1024.0)), std::memory_order_relaxed);
    }
    float used = 0.f, budget = 0.f;
    if (st.vramSampler.Query(used, budget)) {
      st.asyncVramUsedMb.store(used, std::memory_order_relaxed);
      st.asyncVramBudgetMb.store(budget, std::memory_order_relaxed);
      st.asyncVramAvailable.store(true, std::memory_order_release);
    }
  } catch (...) {}
}

inline void SampleMemoryAndVram(MonitorState& st, ULONGLONG nowTick, bool force = false) noexcept {
  if (force) st.forceMemPoll.store(true, std::memory_order_release);
  st.ramWorkingSetMb = st.asyncRamWorkingSetMb.load(std::memory_order_relaxed);
  st.ramPrivateMb = st.asyncRamPrivateMb.load(std::memory_order_relaxed);
  if (st.asyncVramAvailable.load(std::memory_order_acquire)) {
    st.vramUsedMb = st.asyncVramUsedMb.load(std::memory_order_relaxed);
    st.vramBudgetMb = st.asyncVramBudgetMb.load(std::memory_order_relaxed);
    st.vramAvailable = true;
  }
  if (!force && st.lastMemQueryTick != 0 && nowTick >= st.lastMemQueryTick &&
      (nowTick - st.lastMemQueryTick) < 500ULL) return;
  st.lastMemQueryTick = nowTick;
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
  uint64_t curB = 0, desB = 0, tgtB = 0, nonStreamB = 0;
  float texBudget = 0.f;
  bool texActive = false, hasNonStream = false;
  if (DemandLoadingProbe::SampleTextureStreamingMemory(curB, desB, tgtB, nonStreamB, hasNonStream, texBudget, texActive)) {
    st.texStreamAvailable = true;
    st.texStreamActive = texActive;
    st.texNonStreamAvailable = hasNonStream;
    st.texCurrentMb = float(double(curB) / (1024.0 * 1024.0));
    st.texDesiredMb = float(double(desB) / (1024.0 * 1024.0));
    st.texTargetMb = float(double(tgtB) / (1024.0 * 1024.0));
    st.texNonStreamMb = float(double(nonStreamB) / (1024.0 * 1024.0));
    st.texBudgetMb = texBudget;
  }
#endif
}

inline void CollectLeakCounters(MonitorState& st) noexcept {
  LeakCounters c{};
  c.boundRenderers = uint32_t(RuntimeShapes::bound.size());
  c.lazyRenderers = uint32_t(RuntimeShapes::lazyBoundCount);
  c.compositorRecords = uint32_t(RendererCompositor::records.size());
  c.compositorPooledClones = uint32_t(RendererCompositor::pooledClones.size());
  c.compositorVisHooks = RendererCompositor::activeVisCount.load(std::memory_order_relaxed);
  c.compositorMatHooks = RendererCompositor::activeMatCount.load(std::memory_order_relaxed);
  c.compositorBlockHooks = RendererCompositor::activeBlockCount.load(std::memory_order_relaxed);
  c.compositorPerDrawHooks = RendererCompositor::activePerDrawCount.load(std::memory_order_relaxed);
  c.materialBoundCount = uint32_t(RuntimeMaterials::BoundCount());
  c.dissolveTextureCount = uint32_t(RuntimeMaterials::DissolveTextureCount());
  size_t clothRoots = 0, clothBindings = 0;
  RuntimeGlobalCloth::TelemetryCounts(clothRoots, clothBindings);
  c.globalClothRoots = uint32_t(clothRoots);
  c.globalClothBindings = uint32_t(clothBindings);
  c.pointerRootCacheCount = uint32_t(RuntimePointer::RootCacheCount());
  c.livePartsCount = uint32_t(FullResourceReload::liveParts.size());
  c.liveUIModelsCount = uint32_t(FullResourceReload::liveUIModels.size());
  c.liveControlledClonesCount = uint32_t(FullResourceReload::liveControlledClones.size());
  c.ramWorkingSetMb = st.ramWorkingSetMb;
  c.vramUsedMb = st.vramUsedMb;
  c.texCurrentMb = st.texCurrentMb;
  st.cachedCounters = c;
}

inline void CollectModLedger(MonitorState& st, ULONGLONG nowTick) {
  if (st.lastLedgerTick != 0 && (nowTick - st.lastLedgerTick) < 1000ULL) return;
  st.lastLedgerTick = nowTick;

  CollectLeakCounters(st);
  const uint64_t prevInstalledVram = st.totalInstalledModVramBytes;
  const uint64_t prevActiveVram = st.totalActiveModVramBytes;
  std::unordered_map<std::string, ModPerfRow> prevById;
  prevById.reserve(st.cachedMods.size());
  for (auto& oldRow : st.cachedMods) prevById.emplace(oldRow.id, std::move(oldRow));
  st.cachedMods.clear();
  st.totalActiveModVramBytes = 0;
  st.totalInstalledModVramBytes = 0;

  const auto graph = RuntimeControls::controlGraph;
  if (!graph || graph->empty()) return;

  // Count live bound, actively visible, & lazy renderers per package from RuntimeShapes::bound
  struct BoundStat { uint32_t total = 0; uint32_t visible = 0; uint32_t lazy = 0; };
  std::unordered_map<std::string, BoundStat> byPkg;
  byPkg.reserve(graph->size());
  for (const auto& [rPtr, b] : RuntimeShapes::bound) {
    (void)rPtr;
    const auto* sp = (b.cachedSpecRevision == RuntimeControls::revision && b.cachedSpec)
        ? b.cachedSpec
        : RuntimeControls::FindPartSpec(b.marker);
    if (!sp) continue;
    auto& s = byPkg[sp->package];
    ++s.total;
    if (b.lazyMaterial) ++s.lazy;
    const bool lazyUnloaded = b.lazyMaterial && !b.lazyMaterial->displayed;
    if (!b.authorSuppressed && b.authorVisible && b.nativeEnabled && !lazyUnloaded &&
        (!b.animationCompanion || b.animationVisible)) {
      ++s.visible;
    }
  }

  // Snapshot recent demand load events (last 60s) for per-Mod prep time attribution
  std::vector<DemandLoadEvent> recentDemand;
  {
    std::lock_guard<std::mutex> lock(st.demandMutex);
    for (const auto& ev : st.demandEvents) {
      if (nowTick >= ev.timestampMs && (nowTick - ev.timestampMs) <= 60000ULL) {
        recentDemand.push_back(ev);
      }
    }
  }

  // Track active stage session packages
  std::unordered_set<std::string> activeStagePkgs;
  for (const auto& [sid, sess] : RuntimeControls::stageEngine.sessions) {
    (void)sid;
    if (!sess.package.empty()) activeStagePkgs.insert(sess.package);
  }

  std::unordered_set<std::string> seenInstalledTexKeys;
  std::unordered_set<std::string> seenActiveTexKeys;
  bool anyCatalogLockBusy = false;
  st.cachedMods.reserve(graph->size());
  for (const auto& pkg : *graph) {
    ModPerfRow row{};
    row.id = pkg.id;
    row.label = EiemControlPanel::ModLabel(pkg);
    row.disabledAppearance = RuntimeControls::disabledAppearanceMods.count(pkg.id) != 0;
    row.partCount = uint32_t(pkg.parts.size());

    if (auto it = byPkg.find(pkg.id); it != byPkg.end()) {
      row.boundRenderers = it->second.total;
      row.visibleRenderers = it->second.visible;
      row.lazyRenderers = it->second.lazy;
    }

    // Determine primary character group if any
    for (const auto& [ident, ruleName] : pkg.targetIndex) {
      (void)ruleName;
      auto cid = EiemCharacterMods::AppearanceTarget(ident.path);
      if (!cid.empty()) {
        row.characterGroup = std::move(cid);
        break;
      }
    }

    // Active logic / physics / interaction rules
    if (pkg.program) {
      row.activeClothRules = uint32_t(pkg.program->globalCloths.size());
      row.activeBonePoseRules = uint32_t(pkg.program->globalBonePoses.size());
      row.activeRendererRules = uint32_t(pkg.program->rendererRules.size());
      row.activeFaceRules = uint32_t(pkg.program->faceRules.size());
      row.activeInteracts = uint32_t(pkg.program->interacts.size());
      row.activeSprings = uint32_t(pkg.program->springs.size());
    }

    // Active-in-scene strictly reflects live bound renderers, active stage sessions,
    // or standalone logic Mods — never residual cached textures from retired characters.
    row.activeInScene = (row.boundRenderers > 0) ||
                        (activeStagePkgs.count(pkg.id) != 0) ||
                        (!row.disabledAppearance && (row.activeClothRules > 0 || row.activeRendererRules > 0 ||
                         row.activeInteracts > 0 || row.activeBonePoseRules > 0 ||
                         row.activeFaceRules > 0 || row.activeSprings > 0) && pkg.parts.empty());

    // Exact GPU VRAM & texture tier estimate from in-memory headers (zero disk I/O!).
    // Format 3 Mods store loaded post-cap textures & meshes inside Catalog (pkg.textures is empty).
    uint64_t uniqueInstalledVram = 0;
    uint64_t uniqueActiveVram = 0;
    if (!pkg.textures.empty()) {
      for (const auto& [texId, tex] : pkg.textures) {
        (void)texId;
        ++row.textureCount;
        ++row.loadedTextures;
        const uint32_t dim = std::max(tex.width, tex.height);
        if (dim > row.maxTextureDim) row.maxTextureDim = dim;
        if (dim >= 8192) ++row.textures8K;
        else if (dim >= 4096) ++row.textures4K;
        if (tex.mips <= 1) ++row.nonStreamTextures;
        if (tex.width > 0 && tex.height > 0 && tex.mips > 0) {
          try {
            row.estimatedVramBytes += uint64_t(EiemDdsTexture::MipBytes(tex.width, tex.height, tex.mips, tex.format));
          } catch (...) {
            row.estimatedVramBytes += uint64_t(tex.width) * uint64_t(tex.height) * 4ULL / 3ULL;
          }
        }
      }
      uniqueInstalledVram = row.estimatedVramBytes;
      if (row.activeInScene) uniqueActiveVram = row.estimatedVramBytes;
      std::set<std::string> uniqueMeshRes;
      for (const auto& [meshId, mesh] : pkg.meshes) {
        (void)meshId;
        if (!mesh.resource.empty()) uniqueMeshRes.insert(mesh.resource);
        row.totalMeshVertices += uint64_t(mesh.vertices);
        row.totalBlendShapes += uint32_t(mesh.shapes.size());
      }
      row.uniqueMeshCount = uint32_t(uniqueMeshRes.empty() ? pkg.meshes.size() : uniqueMeshRes.size());
    } else {
#if defined(EIEM_DEMAND_NATIVE_ACCEPTANCE)
      EiemPerf::AuthorTelemetry tel{};
      const auto telStatus = DemandLoadingProbe::CollectAuthorTelemetry(
          pkg.id, tel, &seenInstalledTexKeys,
          row.activeInScene ? &seenActiveTexKeys : nullptr);
      if (telStatus == EiemPerf::AuthorTelemetryStatus::Ok) {
        row.textureCount = tel.declaredTextures;
        row.loadedTextures = tel.loadedTextures;
        row.nonStreamTextures = tel.nonStreamTextures;
        row.maxTextureDim = tel.maxTextureDim;
        row.textures4K = tel.textures4K;
        row.textures8K = tel.textures8K;
        row.estimatedVramBytes = tel.loadedVramBytes;
        row.totalMeshVertices = tel.loadedMeshVertices;
        row.totalBlendShapes = tel.loadedBlendShapes;
        row.uniqueMeshCount = tel.uniqueMeshFiles;
        uniqueInstalledVram = tel.uniqueInstalledVramBytes;
        uniqueActiveVram = tel.uniqueActiveVramBytes;
      } else if (telStatus == EiemPerf::AuthorTelemetryStatus::LockBusy) {
        anyCatalogLockBusy = true;
        if (auto prev = prevById.find(pkg.id); prev != prevById.end()) {
          // Catalog mutex momentarily busy on worker thread; retain last known per-row stats cleanly.
          row.textureCount = prev->second.textureCount;
          row.loadedTextures = prev->second.loadedTextures;
          row.nonStreamTextures = prev->second.nonStreamTextures;
          row.maxTextureDim = prev->second.maxTextureDim;
          row.textures4K = prev->second.textures4K;
          row.textures8K = prev->second.textures8K;
          row.estimatedVramBytes = prev->second.estimatedVramBytes;
          row.totalMeshVertices = prev->second.totalMeshVertices;
          row.totalBlendShapes = prev->second.totalBlendShapes;
          row.uniqueMeshCount = prev->second.uniqueMeshCount;
        }
      }
#endif
      if (row.totalMeshVertices == 0) {
        for (const auto& [meshId, mesh] : pkg.meshes) {
          (void)meshId;
          row.totalMeshVertices += uint64_t(mesh.vertices);
          row.totalBlendShapes += uint32_t(mesh.shapes.size());
        }
      }
      if (row.uniqueMeshCount == 0 && !pkg.meshes.empty()) {
        row.uniqueMeshCount = uint32_t(pkg.meshes.size());
      }
    }

    // Attribute recent demand-load preparation time (exact Mod ID token match, no substring collision)
    for (const auto& ev : recentDemand) {
      const bool matched = std::find(ev.modIds.begin(), ev.modIds.end(), pkg.id) != ev.modIds.end();
      if (matched) {
        row.recentPrepMs += ev.prepareMs;
        row.recentHeaderMs += ev.headerReadMs;
        row.recentMaterialMs += ev.materialBuildMs;
        row.recentTextureMs += ev.texturePrepMs;
        ++row.recentPrepCount;
      }
    }

    const double vramMb = double(row.estimatedVramBytes) / (1024.0 * 1024.0);
    row.impactScore = float(
        (row.activeInScene ? 100.0 : 0.0) +
        vramMb * 1.0 +
        double(row.textures8K) * 80.0 +
        double(row.textures4K) * 15.0 +
        double(row.totalMeshVertices) / 10000.0 +
        double(row.activeClothRules) * 18.0 +
        double(row.activeBonePoseRules) * 10.0 +
        double(row.activeRendererRules) * 4.0 +
        double(row.activeInteracts) * 6.0 +
        double(row.recentPrepMs) * 0.25);

    st.totalInstalledModVramBytes += uniqueInstalledVram;
    if (row.activeInScene) st.totalActiveModVramBytes += uniqueActiveVram;
    st.cachedMods.push_back(std::move(row));
  }

  if (anyCatalogLockBusy) {
    // Preserve previous fully deduplicated totals when a worker briefly held a catalog mutex.
    st.totalInstalledModVramBytes = prevInstalledVram;
    st.totalActiveModVramBytes = prevActiveVram;
  }

  std::stable_sort(st.cachedMods.begin(), st.cachedMods.end(), [](const ModPerfRow& a, const ModPerfRow& b) {
    if (a.activeInScene != b.activeInScene) return a.activeInScene > b.activeInScene;
    return a.impactScore > b.impactScore;
  });
}

inline void TriggerModsToggle() noexcept {
  ++Entry::toggleModsRequests;
  if (Entry::queueEvent) SetEvent(Entry::queueEvent);
}

// Freeze user preferences, not the runtime mode. F11 yields LOD to the game.
inline void FinishAbTest(MonitorState& st) noexcept {
  RuntimeControls::panel.forceLod.EndTest();
  st.abRunning.store(false, std::memory_order_release);
  st.lastPublishTick = 0;
}

inline void StartAbTest(MonitorState& st, ULONGLONG now, bool hidden, bool busy) {
  if (st.abRunning.load(std::memory_order_relaxed)) return;
  st.ab = AbTestState{};
  st.abRestoreRetries = 0;
  st.abRetryAtTick = 0;
  st.abSawRestoredVisibility = false;
  st.lastPublishTick = 0;
  auto reject = [&](const char* zh, const char* en) {
    st.ab.phase = AbPhase::Cancelled;
    st.ab.cancelReasonZh = zh;
    st.ab.cancelReasonEn = en;
  };
  if (busy || DemandGenerationReload::IsReloadInFlight() || !Entry::active.load() || RuntimeControls::panel.stopping.load())
    return reject(u8"请等场景和重载稳定后再开始对照。", "Wait for a stable scene before starting a comparison.");
  if (hidden)
    return reject(u8"请先按 F11 恢复 Mod。", "Restore Mods with F11 first.");

  auto& ch = RuntimeControls::panel.forceLod;
  const auto status = ch.View();
  if (!ch.BeginTest())
    return reject(u8"已有对照在运行。", "Another comparison is in progress.");
  const auto opts = ch.Effective();
  if (status && status->ready &&
      (opts.mode != status->appliedMode ||
       (opts.mode != EiemForceLod::Mode::Off && opts.keepFarClothFace != status->appliedKeepFarClothFace))) {
    ch.EndTest();
    return reject(u8"LOD 设置尚未生效，请稍后重试。", "Wait for the new LOD settings to apply.");
  }
  st.ab.lodMode = status && status->ready ? int(status->appliedMode) : 0;
  st.ab.lodClothFace = st.ab.lodMode != 0 && status->appliedKeepFarClothFace;
  st.ab.originalModsHidden = hidden;
  st.abOn.Reset();
  st.abOff.Reset();
  st.ab.phase = AbPhase::SamplingOn;
  st.ab.progress01 = 0.01f;
  st.abPhaseStartTick = now;
  st.abSettledAtTick = 0;
  st.abRunning.store(true, std::memory_order_release);
}

// Request an absolute target, never an F11 edge. An idle queue with the
// old visibility still present is the observable result of a rejected restore.
inline void RetryAbRestore(MonitorState& st, ULONGLONG nowTick, bool hidden, bool cancelling) noexcept {
  if (hidden == st.ab.originalModsHidden || st.abSawRestoredVisibility ||
      st.abRestoreRetries >= 2 || (!cancelling && nowTick < st.abRetryAtTick) ||
      (Entry::toggleModsRequests.load() & 1u) || DemandGenerationReload::IsReloadInFlight() ||
      RuntimeControls::panel.stopping.load()) return;
  ++st.abRestoreRetries;
  st.abRetryAtTick = nowTick + 1500ULL;
  DemandGenerationReload::RequestComparisonVisibility(st.ab.originalModsHidden);
}

inline void CancelAbTest(MonitorState& st, const char* zh, const char* en,
                         bool modsHiddenNow, bool preserveManualToggle = false) noexcept {
  const AbPhase prevPhase = st.ab.phase;
  if (prevPhase == AbPhase::Idle || prevPhase == AbPhase::Done || prevPhase == AbPhase::Cancelled) return;
  st.ab.phase = AbPhase::Cancelled;
  st.ab.progress01 = 0.f;
  st.ab.cancelReasonZh = zh ? zh : "";
  st.ab.cancelReasonEn = en ? en : "";
  // Publish restoration before unlocking manual F11. A request still waiting
  // in the queue is replaced; one already dequeued is followed by a no-op
  // if it failed, or by a visible generation if it succeeded.
  if (!preserveManualToggle && !(Entry::toggleModsRequests.load() & 1u)) {
    if (prevPhase == AbPhase::WaitingRestore)
      RetryAbRestore(st, GetTickCount64(), modsHiddenNow, true);
    else if (prevPhase == AbPhase::WaitingHide || modsHiddenNow != st.ab.originalModsHidden)
      DemandGenerationReload::RequestComparisonVisibility(st.ab.originalModsHidden);
  }
  FinishAbTest(st);
}

inline void StepAbTest(MonitorState& st, ULONGLONG nowTick, float dtMs, float effMs,
                       bool modsHiddenNow, bool inLoading, bool videoCg) noexcept {
  if (!st.abRunning.load(std::memory_order_relaxed)) return;
  auto& ch = RuntimeControls::panel.forceLod;
  const bool reloadBusy = DemandGenerationReload::IsReloadInFlight();
  if ((Entry::toggleModsRequests.load() & 1u) ||
      (st.ab.phase == AbPhase::WaitingRestore && st.abSawRestoredVisibility &&
       modsHiddenNow != st.ab.originalModsHidden)) {
    CancelAbTest(st, u8"手动切换了 F11，对照已取消。", "Manual F11 override; comparison cancelled.", modsHiddenNow, true);
    return;
  }
  if (inLoading || videoCg || !Entry::active.load() || RuntimeControls::panel.stopping.load() ||
      !ch.TestUnchanged()) {
    CancelAbTest(st, u8"场景、配置或运行状态变化，对照已取消。",
                 "Comparison cancelled: scene, settings or runtime state changed.", modsHiddenNow);
    return;
  }
  constexpr ULONGLONG kSampleMs = 3000ULL;
  constexpr ULONGLONG kSettleMs = 450ULL;
  constexpr ULONGLONG kTransitionTimeoutMs = 10000ULL;
  const auto status = ch.View();
  const int mode = status && status->ready ? int(status->appliedMode) : 0;
  const bool originalLod = mode == st.ab.lodMode &&
      (mode == 0 || status->appliedKeepFarClothFace == st.ab.lodClothFace);
  // Missing status is not an acknowledgement that an active override was released.
  const bool nativeLod = mode == 0 && (st.ab.lodMode == 0 || (status && status->ready));

  switch (st.ab.phase) {
    case AbPhase::SamplingOn: {
      if (modsHiddenNow != st.ab.originalModsHidden) {
        CancelAbTest(st, u8"测试期间手动切换了 F11 隐藏状态，已中止测试。",
                     "Manual F11 toggle detected during test; cancelled.", modsHiddenNow, true);
        return;
      }
      if (!originalLod) {
        CancelAbTest(st, u8"LOD 状态变化，样本已作废。", "LOD changed during sampling; results discarded.", modsHiddenNow);
        return;
      }
      if (reloadBusy) {
        CancelAbTest(st, u8"测试期间检测到热重载，已中止测试。",
                     "Hot-reload detected during A/B test; cancelled.", modsHiddenNow);
        return;
      }
      // Exclude the initial settings transition and the frame that started the trial.
      if (nowTick - st.abPhaseStartTick < kSettleMs) break;
      st.abOn.Push(dtMs, effMs, st.vramUsedMb, st.ramWorkingSetMb);
      const ULONGLONG elapsed = nowTick - st.abPhaseStartTick - kSettleMs;
      st.ab.progress01 = std::clamp(float(elapsed) / float(kSampleMs) * 0.45f, 0.f, 0.45f);
      if (elapsed >= kSampleMs) {
        st.abOn.Finalize(st.ab.onFps, st.ab.onP1LowFps, st.ab.onAvgFrameMs, st.ab.onEffMs,
                         st.ab.onVramMb, st.ab.onRamMb, st.ab.onFrames);
        st.ab.phase = AbPhase::WaitingHide;
        st.abPhaseStartTick = nowTick;
        st.abSettledAtTick = 0;
        DemandGenerationReload::RequestComparisonVisibility(true);
      }
      break;
    }
    case AbPhase::WaitingHide: {
      st.ab.progress01 = 0.48f;
      if (modsHiddenNow && nativeLod && !reloadBusy) {
        if (st.abSettledAtTick == 0) st.abSettledAtTick = nowTick;
        if (nowTick - st.abSettledAtTick >= kSettleMs) {
          st.abOff.Reset();
          st.ab.phase = AbPhase::SamplingOff;
          st.abPhaseStartTick = nowTick;
          st.abSettledAtTick = 0;
        }
      } else {
        st.abSettledAtTick = 0;
        if (nowTick - st.abPhaseStartTick >= kTransitionTimeoutMs)
          CancelAbTest(st, u8"切换对照状态超时，已请求恢复。", "Comparison switch timed out; restoration requested.", modsHiddenNow);
      }
      break;
    }
    case AbPhase::SamplingOff: {
      if (!modsHiddenNow) {
        CancelAbTest(st, u8"测试期间 Mod 状态被外部恢复，已中止测试。",
                     "Mods were restored externally during OFF phase; cancelled.", modsHiddenNow, true);
        return;
      }
      if (!nativeLod) {
        CancelAbTest(st, u8"LOD 状态变化，样本已作废。", "LOD changed during sampling; results discarded.", modsHiddenNow);
        return;
      }
      if (reloadBusy) {
        CancelAbTest(st, u8"测试期间检测到热重载，已中止测试并恢复 Mod。",
                     "Hot-reload detected during OFF phase; cancelled and restoring Mods.", modsHiddenNow);
        return;
      }
      st.abOff.Push(dtMs, effMs, st.vramUsedMb, st.ramWorkingSetMb);
      const ULONGLONG elapsed = nowTick - st.abPhaseStartTick;
      st.ab.progress01 = 0.50f + std::clamp(float(elapsed) / float(kSampleMs) * 0.42f, 0.f, 0.42f);
      if (elapsed >= kSampleMs) {
        st.abOff.Finalize(st.ab.offFps, st.ab.offP1LowFps, st.ab.offAvgFrameMs, st.ab.offEffMs,
                          st.ab.offVramMb, st.ab.offRamMb, st.ab.offFrames);
        st.ab.fpsGainPct = st.ab.onFps > 0.5f ? ((st.ab.offFps - st.ab.onFps) / st.ab.onFps * 100.f) : 0.f;
        st.ab.effSavedMs = st.ab.onEffMs - st.ab.offEffMs;
        st.ab.vramSavedMb = st.ab.onVramMb - st.ab.offVramMb;
        st.ab.phase = AbPhase::WaitingRestore;
        st.abPhaseStartTick = nowTick;
        st.abRetryAtTick = nowTick + 750ULL;
        st.abSettledAtTick = 0;
        DemandGenerationReload::RequestComparisonVisibility(false);
      }
      break;
    }
    case AbPhase::WaitingRestore: {
      st.ab.progress01 = 0.96f;
      if (modsHiddenNow == st.ab.originalModsHidden) st.abSawRestoredVisibility = true;
      if (modsHiddenNow == st.ab.originalModsHidden && originalLod && !reloadBusy) {
        st.ab.phase = AbPhase::Done;
        st.ab.progress01 = 1.f;
        FinishAbTest(st);
      } else if (nowTick - st.abPhaseStartTick >= kTransitionTimeoutMs) {
        CancelAbTest(st, u8"恢复超时，请检查 F11 状态。", "Restore timed out; check F11.", modsHiddenNow);
      } else {
        RetryAbRestore(st, nowTick, modsHiddenNow, false);
      }
      break;
    }
    default:
      FinishAbTest(st);
      break;
  }
}

// EndFrame may be skipped during a reload. Allow the expected F11 transitions
// without keeping the controls locked across an unrelated generation gap.
void OnGenerationGap(bool hidden) noexcept {
  auto& st = State();
  if (!st.abRunning.load(std::memory_order_acquire)) return;
  const ULONGLONG now = GetTickCount64();
  if (Entry::active.load() &&
      (st.ab.phase == AbPhase::WaitingHide || st.ab.phase == AbPhase::WaitingRestore) &&
      now - st.abPhaseStartTick < 10000ULL) {
    if (st.ab.phase == AbPhase::WaitingRestore) {
      if (hidden == st.ab.originalModsHidden) st.abSawRestoredVisibility = true;
      RetryAbRestore(st, now, hidden, false);
    }
    return;
  }
  CancelAbTest(st, u8"资源代次变化，对照已取消。", "Comparison cancelled: resources changed.", hidden);
}

inline std::shared_ptr<PerfSnapshot> BuildSnapshot(MonitorState& st, SampleLevel level,
                                                   ULONGLONG nowTick, bool modsHidden,
                                                   bool inLoading, bool videoCg) {
  auto snap = std::make_shared<PerfSnapshot>();
  snap->version = ++st.snapshotVersion;
  snap->timestampMs = nowTick;
  snap->sampleLevel = level;
  snap->modsHidden = modsHidden;
  if (const auto lod = RuntimeControls::panel.forceLod.View()) {
    snap->lodReady = lod->ready;
    snap->lodMode = lod->ready ? int(lod->appliedMode) : 0;
    snap->lodClothFace = snap->lodMode != 0 && lod->appliedKeepFarClothFace;
  }
  snap->inLoading = inLoading;
  snap->videoCgActive = videoCg;

  snap->historyFrameMs = st.histFrameMs;
  snap->historyEffMs = st.histEffMs;
  snap->historyHitch = st.histHitch;
  snap->historyWriteIdx = st.histWrite;
  snap->historyCount = st.histCount;
  snap->hitchCountTotal = st.hitchCountTotal;
  snap->hitchThresholdMs = std::clamp(std::max(33.3f, st.rollingAvgFrameMs * 2.5f), 33.3f, 100.f);

  if (st.histCount > 0) {
    std::vector<float> sorted;
    sorted.reserve(st.histCount);
    double sumFrame = 0.0, sumEff = 0.0;
    float maxFrame = 0.f, peakEff = 0.f;
    std::array<double, kBucketCount> sumB{};
    std::array<float, kBucketCount> peakB{};
    uint32_t recentHitches = 0;

    const uint32_t startIdx = (st.histWrite + uint32_t(kHistoryCapacity) - st.histCount) % uint32_t(kHistoryCapacity);
    for (uint32_t i = 0; i < st.histCount; ++i) {
      const uint32_t idx = (startIdx + i) % uint32_t(kHistoryCapacity);
      const float fm = st.histFrameMs[idx];
      const float em = st.histEffMs[idx];
      sorted.push_back(fm);
      sumFrame += double(fm);
      sumEff += double(em);
      if (fm > maxFrame) maxFrame = fm;
      if (em > peakEff) peakEff = em;
      if (st.histHitch[idx]) ++recentHitches;
      for (size_t b = 0; b < kBucketCount; ++b) {
        const float bm = st.histBuckets[idx][b];
        sumB[b] += double(bm);
        if (bm > peakB[b]) peakB[b] = bm;
      }
    }
    std::sort(sorted.begin(), sorted.end());
    const float avgMs = float(sumFrame / double(st.histCount));
    snap->avgFrameMs = avgMs;
    snap->currentFps = avgMs > 0.01f ? float(1000.0 / double(avgMs)) : 0.f;
    snap->p95FrameMs = EiemPerf::SortedPercentile(sorted, 95.0);
    snap->p99FrameMs = EiemPerf::SortedPercentile(sorted, 99.0);
    snap->p1LowFps = snap->p99FrameMs > 0.01f ? float(1000.0 / double(snap->p99FrameMs)) : 0.f;
    snap->maxFrameMs = maxFrame;
    snap->effAvgMs = float(sumEff / double(st.histCount));
    snap->effPeakMs = peakEff;
    snap->effSharePct = avgMs > 0.01f ? std::clamp(snap->effAvgMs / avgMs * 100.f, 0.f, 100.f) : 0.f;
    snap->hitchCountRecent = recentHitches;
    for (size_t b = 0; b < kBucketCount; ++b) {
      snap->bucketAvgMs[b] = float(sumB[b] / double(st.histCount));
      snap->bucketPeakMs[b] = peakB[b];
    }
  }

  snap->ramWorkingSetMb = st.ramWorkingSetMb;
  snap->ramPrivateMb = st.ramPrivateMb;
  snap->vramUsedMb = st.vramUsedMb;
  snap->vramBudgetMb = st.vramBudgetMb;
  snap->vramAvailable = st.vramAvailable;
  snap->texStreamAvailable = st.texStreamAvailable;
  snap->texStreamActive = st.texStreamActive;
  snap->texNonStreamAvailable = st.texNonStreamAvailable;
  snap->texCurrentMb = st.texCurrentMb;
  snap->texDesiredMb = st.texDesiredMb;
  snap->texTargetMb = st.texTargetMb;
  snap->texNonStreamMb = st.texNonStreamMb;
  snap->texBudgetMb = st.texBudgetMb;
  snap->totalActiveModVramBytes = st.totalActiveModVramBytes;
  snap->totalInstalledModVramBytes = st.totalInstalledModVramBytes;

  snap->hasBaseline = st.hasBaseline;
  snap->baselineTimestampMs = st.baselineTimestampMs;
  snap->baseline = st.baseline;
  snap->counters = st.cachedCounters;
  snap->abTest = st.ab;
  snap->lastExportPath = st.lastExportPath;
  snap->lastExportError = st.lastExportError;

  if (level == SampleLevel::Detailed) {
    snap->mods = st.cachedMods;
    snap->hitches.assign(st.hitches.begin(), st.hitches.end());
    std::lock_guard<std::mutex> lock(st.demandMutex);
    snap->demandLoads.assign(st.demandEvents.begin(), st.demandEvents.end());
  }

  EiemPerf::ClassifyVerdict(*snap);
  return snap;
}

// Preserve real stalls in history. A known suspension is not a render sample:
// discard it rather than inventing a rolling-average frame.
inline bool SuspendedInterval(float elapsedMs, bool loading, bool video, bool focused) noexcept {
  return elapsedMs >= 5000.f && (loading || video || !focused);
}

void EndFrame(int frame, int64_t nowQpc, bool modsHidden, bool inLoading, bool videoCg) noexcept {
  auto& st = State();
  if (!st.frameActive) return;
  st.frameActive = false;

  const SampleLevel level = ActiveLevel();
  if (level == SampleLevel::Off) return;

  const double toMs = 1000.0 / double(st.freq > 0 ? st.freq : 10000000);
  float dtMs = 0.f;
  if (st.prevFrameQpc > 0 && nowQpc > st.prevFrameQpc) {
    dtMs = float(double(nowQpc - st.prevFrameQpc) * toMs);
  }
  st.prevFrameQpc = nowQpc;
  if (dtMs >= 5000.f) {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (SuspendedInterval(dtMs, inLoading, videoCg, pid == GetCurrentProcessId())) {
      st.pendingMainDemandMicros.exchange(0, std::memory_order_relaxed);
      st.pendingAsyncDemandMicros.exchange(0, std::memory_order_relaxed);
      if (st.abRunning.load(std::memory_order_relaxed))
        CancelAbTest(st, u8"采样暂停，对照已取消。", "Sampling interrupted; comparison cancelled.", modsHidden);
      return;
    }
  }
  if (!(dtMs > 0.05f)) dtMs = st.rollingAvgFrameMs;
  st.rollingAvgFrameMs = st.rollingAvgFrameMs * 0.96f + (std::min)(dtMs, 100.f) * 0.04f;

  // Fold any Mod-hit demand-load time recorded since last frame:
  // main-thread synchronous demand load contributes to both DemandIo and effMs;
  // background worker-thread demand prep contributes to DemandIo only.
  const uint64_t mainDemandUs = st.pendingMainDemandMicros.exchange(0, std::memory_order_relaxed);
  const uint64_t asyncDemandUs = st.pendingAsyncDemandMicros.exchange(0, std::memory_order_relaxed);
  std::array<float, kBucketCount> bMs{};
  float effMs = 0.f;
  for (size_t i = 0; i < kBucketCount; ++i) {
    bMs[i] = float(double(st.curFrameTicks[i]) * toMs);
    effMs += bMs[i];
  }
  const float mainDemandMs = float(double(mainDemandUs) / 1000.0);
  const float asyncDemandMs = float(double(asyncDemandUs) / 1000.0);
  const float demandMs = mainDemandMs + asyncDemandMs;
  bMs[static_cast<size_t>(Bucket::DemandIo)] += demandMs;
  effMs += mainDemandMs;

  const float hitchThresh = std::clamp(std::max(33.3f, st.rollingAvgFrameMs * 2.5f), 33.3f, 100.f);
  const bool isHitch = (dtMs >= hitchThresh) && !inLoading;

  const uint32_t w = st.histWrite;
  st.histFrameMs[w] = dtMs;
  st.histEffMs[w] = effMs;
  st.histHitch[w] = isHitch ? 1u : 0u;
  st.histBuckets[w] = bMs;
  st.histWrite = (w + 1u) % uint32_t(kHistoryCapacity);
  if (st.histCount < uint32_t(kHistoryCapacity)) ++st.histCount;

  const ULONGLONG nowTick = GetTickCount64();
  const int recordedFrame = (st.currentFrame >= 0) ? st.currentFrame : frame;
  if (isHitch) {
    ++st.hitchCountTotal;
    try {
      HitchRecord rec{};
      rec.timestampMs = nowTick;
      rec.frame = recordedFrame;
      rec.frameMs = dtMs;
      rec.effMs = effMs;
      rec.bucketMs = bMs;
      rec.topBucket = EiemPerf::TopBucketOf(bMs);
      rec.inLoading = inLoading;
      rec.modsHidden = modsHidden;
      rec.demandSpike = demandMs >= 15.f;
      // The ledger ranks estimated resource pressure, not work on this frame.
      // Leave topMod empty unless per-frame attribution is available.
      st.hitches.push_front(std::move(rec));
      while (st.hitches.size() > kMaxHitches) st.hitches.pop_back();
    } catch (...) {}
  }

  SampleMemoryAndVram(st, nowTick);
  if (level == SampleLevel::Detailed) {
    try { CollectModLedger(st, nowTick); } catch (...) {}
  }
  StepAbTest(st, nowTick, dtMs, effMs, modsHidden, inLoading, videoCg);

  // Publish at ~4 Hz (250 ms) to UI thread — crisp live curves with near-zero lock traffic.
  const ULONGLONG pubInterval = st.abRunning.load(std::memory_order_relaxed) ? 120ULL : 250ULL;
  if (st.lastPublishTick == 0 || (nowTick - st.lastPublishTick) >= pubInterval) {
    st.lastPublishTick = nowTick;
    try {
      auto snap = BuildSnapshot(st, level, nowTick, modsHidden, inLoading, videoCg);
      RuntimeControls::panel.PublishPerf(std::move(snap));
    } catch (...) {}
  }
}

void HandleCommand(EiemControlPanel::Action action) noexcept {
  try {
    auto& st = State();
    const ULONGLONG nowTick = GetTickCount64();
    const bool modsHidden = RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed);
    const bool inLoading = RuntimeStage::IsInLoadingOrTransition();
    const bool videoCg = RuntimeControls::videoCgActive;

    switch (action) {
      case EiemControlPanel::Action::PerfAbStart: {
        StartAbTest(st, nowTick, modsHidden, inLoading || videoCg);
        break;
      }
      case EiemControlPanel::Action::PerfAbCancel: {
        CancelAbTest(st, u8"已手动取消 3 秒卡顿归因测试。", "3s A/B test cancelled by user.", modsHidden);
        st.lastPublishTick = 0;
        break;
      }
      case EiemControlPanel::Action::PerfCaptureBaseline: {
        SampleMemoryAndVram(st, nowTick, true);
        CollectLeakCounters(st);
        st.baseline = st.cachedCounters;
        st.baselineTimestampMs = nowTick;
        st.hasBaseline = true;
        st.lastPublishTick = 0;
        break;
      }
      case EiemControlPanel::Action::PerfClearBaseline: {
        st.hasBaseline = false;
        st.baseline = LeakCounters{};
        st.baselineTimestampMs = 0;
        st.lastPublishTick = 0;
        break;
      }
      case EiemControlPanel::Action::PerfClearHitches: {
        st.hitches.clear();
        st.hitchCountTotal = 0;
        st.histHitch.fill(0);
        st.lastPublishTick = 0;
        break;
      }
      case EiemControlPanel::Action::PerfResetCounters: {
        st.histCount = 0;
        st.histWrite = 0;
        st.hitches.clear();
        st.hitchCountTotal = 0;
        st.rollingAvgFrameMs = 16.67f;
        st.prevFrameQpc = 0;
        st.pendingMainDemandMicros.store(0, std::memory_order_relaxed);
        st.pendingAsyncDemandMicros.store(0, std::memory_order_relaxed);
        {
          std::lock_guard<std::mutex> lock(st.demandMutex);
          st.demandEvents.clear();
        }
        if (!st.abRunning.load(std::memory_order_relaxed)) {
          st.ab = AbTestState{};
        }
        st.lastExportPath.clear();
        st.lastExportError.clear();
        st.lastPublishTick = 0;
        break;
      }
      case EiemControlPanel::Action::PerfExportReport: {
        // Refresh fresh telemetry snapshot on Unity thread without any blocking disk I/O;
        // the UI worker thread writes eff_perf_report_*.txt/.json off the render thread.
        SampleMemoryAndVram(st, nowTick, true);
        st.lastLedgerTick = 0;
        CollectModLedger(st, nowTick);
        st.lastPublishTick = 0;
        break;
      }
      case EiemControlPanel::Action::TriggerReload: {
        if (st.abRunning.load(std::memory_order_relaxed)) break;
        Entry::reloadClock.store(NativeBundle::Clock());
        Entry::reload.store(true);
        if (Entry::queueEvent) SetEvent(Entry::queueEvent);
        Log("[ENTRY-RELOAD] source=ins-panel transaction=queued");
        break;
      }
      case EiemControlPanel::Action::TriggerToggleMods: {
        if (st.abRunning.load(std::memory_order_relaxed)) break;
        TriggerModsToggle();
        Log("[ENTRY-MOD-VISIBILITY] source=ins-panel transaction=queued");
        break;
      }
      default:
        break;
    }
    // Immediate publish so UI reflects button feedback without waiting 250ms
    if (st.lastPublishTick == 0 && IsSampling()) {
      st.lastPublishTick = nowTick;
      auto snap = BuildSnapshot(st, ActiveLevel(), nowTick, modsHidden, inLoading, videoCg);
      RuntimeControls::panel.PublishPerf(std::move(snap));
    }
  } catch (...) {}
}

}  // namespace RuntimePerf
}  // namespace Entry

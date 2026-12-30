#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

// Pure C++17 performance diagnostics & stutter attribution data model.
// Zero Windows/Unity/ImGui dependencies so it can be shared across TU4 (UI),
// TU5-TU8 (runtime), single-TU builds, and headless unit tests.
namespace EiemPerf {

enum class SampleLevel : uint8_t {
  Off = 0,       // Panel & Mini HUD both closed: 0 DXGI/memory/ledger overhead.
  MiniHud = 1,   // Mini HUD open: 9-bucket QPC timing + 240-frame ring + 2 Hz RAM/VRAM.
  Detailed = 2,  // Perf tab open: adds 1 Hz Mod resource ledger + leak counters + A/B test.
};

enum class Bucket : uint8_t {
  Reload = 0,          // Generation commit, story/scene transition, demand housekeeping
  InputInteract = 1,   // Hotkeys, PanelCommands, RuntimePointer 3D raycast & springs
  Animation = 2,       // Shape/Bone/GameBone/GlobalBonePose/Attachments/AuthorTransforms
  Shapes = 3,          // RuntimeShapes::ApplyOutputs (visibility, lazy/switch, blendshapes)
  ClothPhysics = 4,    // RuntimeGlobalCloth::Frame & cloth projection
  SurfaceMaterial = 5, // RuntimeMaterials + RuntimeCharacterSurface + RendererCompositor
  StageAudio = 6,      // RuntimeStage poses/free-move + RuntimeAudio + RuntimeCamera
  DemandIo = 7,        // DemandLoadingProbe on-demand bundle preparation (async/sync)
  ForceLod = 8,        // EFF LOD control only, not native drawing or simulation
  Count = 9
};

constexpr size_t kBucketCount = static_cast<size_t>(Bucket::Count);
constexpr size_t kHistoryCapacity = 240;
constexpr size_t kMaxHitches = 20;
constexpr size_t kMaxDemandEvents = 24;

inline const char* BucketName(Bucket b, bool english) noexcept {
  switch (b) {
    case Bucket::Reload:          return english ? "Reload / Scene"   : u8"重载与场景";
    case Bucket::InputInteract:   return english ? "Input / 3D Inter" : u8"输入与3D交互";
    case Bucket::Animation:       return english ? "Animation / Rig"  : u8"骨骼与动画";
    case Bucket::Shapes:          return english ? "Shapes / Parts"   : u8"部件与形态键";
    case Bucket::ClothPhysics:    return english ? "Cloth / Physics"  : u8"物理与布料";
    case Bucket::SurfaceMaterial: return english ? "Surface / Mat"    : u8"材质与表面规则";
    case Bucket::StageAudio:      return english ? "Stage / Audio"    : u8"舞台与音频";
    case Bucket::DemandIo:        return english ? "Mod Demand Load"  : u8"按需加载准备";
    case Bucket::ForceLod:        return english ? "LOD0 Control"     : u8"LOD0 控制";
    default:                      return english ? "Other"            : u8"其他";
  }
}

enum class VerdictKind : uint8_t {
  Healthy = 0,
  ModCpuHeavy = 1,
  ModGpuVramHeavy = 2,
  ModLoadHitch = 3,
  GameBottleneck = 4,
  Mixed = 5,
};

struct HitchRecord {
  uint64_t timestampMs = 0;
  int frame = 0;
  float frameMs = 0.f;
  float effMs = 0.f;
  Bucket topBucket = Bucket::Shapes;
  std::array<float, kBucketCount> bucketMs{};
  std::string topMod;
  bool inLoading = false;
  bool modsHidden = false;
  bool demandSpike = false;
};

struct DemandLoadEvent {
  uint64_t timestampMs = 0;
  uint64_t bundleHash = 0;
  std::string modsSummary;
  std::vector<std::string> modIds;
  float prepareMs = 0.f;
  float headerReadMs = 0.f;
  float materialBuildMs = 0.f;
  float texturePrepMs = 0.f;
  uint32_t openedHeaders = 0;
  uint32_t preparedInputs = 0;
  uint32_t materials = 0;
};

enum class AuthorTelemetryStatus : uint8_t {
  Ok = 0,
  NotFound = 1,
  LockBusy = 2,
};

struct AuthorTelemetry {
  uint32_t declaredTextures = 0;
  uint32_t loadedTextures = 0;
  uint32_t maxTextureDim = 0;
  uint32_t textures4K = 0;
  uint32_t textures8K = 0;
  uint32_t nonStreamTextures = 0;
  uint64_t loadedVramBytes = 0;
  uint64_t uniqueInstalledVramBytes = 0;
  uint64_t uniqueActiveVramBytes = 0;
  uint64_t loadedMeshVertices = 0;
  uint32_t loadedBlendShapes = 0;
  uint32_t uniqueMeshFiles = 0;
};

struct ModPerfRow {
  std::string id;
  std::string label;
  std::string characterGroup;
  bool activeInScene = false;
  bool disabledAppearance = false;
  uint32_t boundRenderers = 0;
  uint32_t visibleRenderers = 0;
  uint32_t lazyRenderers = 0;
  uint32_t partCount = 0;
  uint32_t uniqueMeshCount = 0;
  uint32_t textureCount = 0;
  uint32_t loadedTextures = 0;
  uint32_t nonStreamTextures = 0;
  uint32_t maxTextureDim = 0;
  uint32_t textures4K = 0;
  uint32_t textures8K = 0;
  uint64_t estimatedVramBytes = 0;
  uint64_t totalMeshVertices = 0;
  uint32_t totalBlendShapes = 0;
  uint32_t activeClothRules = 0;
  uint32_t activeBonePoseRules = 0;
  uint32_t activeRendererRules = 0;
  uint32_t activeFaceRules = 0;
  uint32_t activeInteracts = 0;
  uint32_t activeSprings = 0;
  float recentPrepMs = 0.f;
  float recentHeaderMs = 0.f;
  float recentMaterialMs = 0.f;
  float recentTextureMs = 0.f;
  uint32_t recentPrepCount = 0;
  float impactScore = 0.f;
};

struct LeakCounters {
  uint32_t boundRenderers = 0;
  uint32_t lazyRenderers = 0;
  uint32_t compositorRecords = 0;
  uint32_t compositorPooledClones = 0;
  uint32_t compositorVisHooks = 0;
  uint32_t compositorMatHooks = 0;
  uint32_t compositorBlockHooks = 0;
  uint32_t compositorPerDrawHooks = 0;
  uint32_t materialBoundCount = 0;
  uint32_t dissolveTextureCount = 0;
  uint32_t globalClothRoots = 0;
  uint32_t globalClothBindings = 0;
  uint32_t pointerRootCacheCount = 0;
  uint32_t livePartsCount = 0;
  uint32_t liveUIModelsCount = 0;
  uint32_t liveControlledClonesCount = 0;
  float ramWorkingSetMb = 0.f;
  float vramUsedMb = 0.f;
  float texCurrentMb = 0.f;
};

enum class AbKind : uint8_t { Mods, ForceLod };

inline const char* LodModeName(int mode) noexcept {
  return mode == 2 ? "all" : mode == 1 ? "character" : "off";
}

enum class AbPhase : uint8_t {
  Idle = 0,
  SamplingOn = 1,
  WaitingHide = 2,
  SamplingOff = 3,
  WaitingRestore = 4,
  Done = 5,
  Cancelled = 6,
};

struct AbTestState {
  AbPhase phase = AbPhase::Idle;
  AbKind kind = AbKind::Mods;
  int lodMode = 0;  // initial mode, preserved across the temporary LOD0-off sample
  bool lodClothFace = false;
  float progress01 = 0.f;
  bool originalModsHidden = false;
  std::string cancelReasonZh;
  std::string cancelReasonEn;
  float onFps = 0.f;
  float onP1LowFps = 0.f;
  float onAvgFrameMs = 0.f;
  float onEffMs = 0.f;
  float onVramMb = 0.f;
  float onRamMb = 0.f;
  uint32_t onFrames = 0;
  float offFps = 0.f;
  float offP1LowFps = 0.f;
  float offAvgFrameMs = 0.f;
  float offEffMs = 0.f;
  float offVramMb = 0.f;
  float offRamMb = 0.f;
  uint32_t offFrames = 0;
  float fpsGainPct = 0.f;   // (offFps - onFps) / max(1, onFps) * 100
  float effSavedMs = 0.f;   // onEffMs - offEffMs
  float vramSavedMb = 0.f;  // onVramMb - offVramMb
};

struct PerfSnapshot {
  uint64_t version = 0;
  uint64_t timestampMs = 0;
  SampleLevel sampleLevel = SampleLevel::Off;
  bool modsHidden = false;
  bool inLoading = false;
  bool videoCgActive = false;
  int lodMode = 0;  // actual current mode
  bool lodClothFace = false;
  bool lodReady = false;

  // Rolling frame & EFF CPU metrics
  float currentFps = 0.f;
  float avgFrameMs = 0.f;
  float p95FrameMs = 0.f;
  float p99FrameMs = 0.f;
  float p1LowFps = 0.f;
  float maxFrameMs = 0.f;
  float effAvgMs = 0.f;
  float effPeakMs = 0.f;
  float effSharePct = 0.f;
  std::array<float, kBucketCount> bucketAvgMs{};
  std::array<float, kBucketCount> bucketPeakMs{};
  uint32_t hitchCountRecent = 0;
  uint32_t hitchCountTotal = 0;
  float hitchThresholdMs = 33.3f;

  // Ring buffer (oldest -> newest reconstructed via historyWriteIdx & historyCount)
  std::array<float, kHistoryCapacity> historyFrameMs{};
  std::array<float, kHistoryCapacity> historyEffMs{};
  std::array<uint8_t, kHistoryCapacity> historyHitch{};
  uint32_t historyWriteIdx = 0;
  uint32_t historyCount = 0;

  // Process RAM, DXGI VRAM & Unity Texture Streaming Pool
  float ramWorkingSetMb = 0.f;
  float ramPrivateMb = 0.f;
  float vramUsedMb = 0.f;
  float vramBudgetMb = 0.f;
  bool vramAvailable = false;
  bool vramNearBudget = false;
  bool vramOverBudget = false;
  bool texStreamAvailable = false;
  bool texStreamActive = false;
  bool texNonStreamAvailable = false;
  float texCurrentMb = 0.f;
  float texDesiredMb = 0.f;
  float texTargetMb = 0.f;
  float texNonStreamMb = 0.f;
  float texBudgetMb = 0.f;
  bool texStreamOverBudget = false;
  uint64_t totalActiveModVramBytes = 0;
  uint64_t totalInstalledModVramBytes = 0;

  // Automatic 4-quadrant stutter verdict
  VerdictKind verdict = VerdictKind::Healthy;
  std::string verdictHeadlineZh;
  std::string verdictHeadlineEn;
  std::string verdictDetailZh;
  std::string verdictDetailEn;
  std::string culpritModId;
  std::string culpritModLabel;

  // Baseline leak diff & detailed tables
  bool hasBaseline = false;
  uint64_t baselineTimestampMs = 0;
  LeakCounters baseline{};
  LeakCounters counters{};
  std::vector<ModPerfRow> mods;
  std::vector<HitchRecord> hitches;
  std::vector<DemandLoadEvent> demandLoads;
  AbTestState abTest{};

  // Report export status
  std::string lastExportPath;
  std::string lastExportError;
};

inline float SortedPercentile(const std::vector<float>& sorted, double pct) noexcept {
  if (sorted.empty()) return 0.f;
  const double clamped = std::clamp(pct, 0.0, 100.0);
  const size_t idx = std::min<size_t>(sorted.size() - 1,
      static_cast<size_t>(std::floor((clamped / 100.0) * double(sorted.size() - 1) + 0.5)));
  return sorted[idx];
}

inline Bucket TopBucketOf(const std::array<float, kBucketCount>& values, float* outMs = nullptr) noexcept {
  size_t best = 0;
  float bestVal = -1.f;
  for (size_t i = 0; i < kBucketCount; ++i) {
    if (values[i] > bestVal) {
      bestVal = values[i];
      best = i;
    }
  }
  if (outMs) *outMs = bestVal > 0.f ? bestVal : 0.f;
  return static_cast<Bucket>(best);
}

inline void ClassifyVerdict(PerfSnapshot& snap) {
  snap.culpritModId.clear();
  snap.culpritModLabel.clear();

  // Pick top active-in-scene Mod culprit (prefer heavy VRAM / 8K / prep spike / physics).
  const ModPerfRow* topActive = nullptr;
  const ModPerfRow* topPrep = nullptr;
  for (const auto& m : snap.mods) {
    if (m.activeInScene && (!topActive || m.impactScore > topActive->impactScore)) topActive = &m;
    if (m.recentPrepMs > 50.f && (!topPrep || m.recentPrepMs > topPrep->recentPrepMs)) topPrep = &m;
  }
  if (topActive) {
    snap.culpritModId = topActive->id;
    snap.culpritModLabel = topActive->label.empty() ? topActive->id : topActive->label;
  }

  const float vramRatio = (snap.vramAvailable && snap.vramBudgetMb > 64.f)
      ? (snap.vramUsedMb / snap.vramBudgetMb) : 0.f;
  snap.vramNearBudget = snap.vramAvailable && vramRatio >= 0.85f;
  snap.vramOverBudget = snap.vramAvailable && vramRatio >= 0.95f;
  // Unity's Mipmap Streaming pool is a fixed-size cache that intentionally stays
  // ~95%-100% full in open-world games (and game-wide desiredTextureMemory normally
  // exceeds budget even with 0 Mods). Only flag true starvation/overflow when:
  //   - nonStreamingTextureMemory (pinned, un-evictable) consumes >= 85% of budget, OR
  //   - Unity's own targetTextureMemory exceeds budget by > 8%, OR
  //   - currentTextureMemory is forced > 15% above budget.
  const bool nonStreamStarved = snap.texNonStreamAvailable && snap.texBudgetMb > 64.f &&
      (snap.texNonStreamMb >= snap.texBudgetMb * 0.85f);
  const bool targetOverBudget = snap.texTargetMb > snap.texBudgetMb * 1.08f;
  const bool currentHardOver = snap.texCurrentMb > snap.texBudgetMb * 1.15f;
  snap.texStreamOverBudget = snap.texStreamAvailable && snap.texStreamActive && snap.texBudgetMb > 64.f &&
      (nonStreamStarved || targetOverBudget || currentHardOver);

  float topBucketMs = 0.f;
  const Bucket topBucket = TopBucketOf(snap.bucketAvgMs, &topBucketMs);
  const bool recentDemandSpike = !snap.demandLoads.empty() && snap.demandLoads.front().prepareMs >= 150.f &&
      (snap.timestampMs >= snap.demandLoads.front().timestampMs) &&
      (snap.timestampMs - snap.demandLoads.front().timestampMs) <= 15000ULL;

  // The Mod A/B changes F11, not LOD. The LOD A/B changes only the LOD override.
  // Keep raw pressure flags above available even when attribution is deferred.
  const auto& ab = snap.abTest;
  const bool lodTest = ab.kind == AbKind::ForceLod;
  const bool sampling = ab.phase == AbPhase::SamplingOn || ab.phase == AbPhase::WaitingHide ||
                        ab.phase == AbPhase::SamplingOff || ab.phase == AbPhase::WaitingRestore;
  auto mixed = [&](const char* titleZh, const char* titleEn, const char* detailZh, const char* detailEn) {
    snap.verdict = VerdictKind::Mixed;
    snap.culpritModId.clear();
    snap.culpritModLabel.clear();
    snap.verdictHeadlineZh = titleZh;
    snap.verdictHeadlineEn = titleEn;
    snap.verdictDetailZh = detailZh;
    snap.verdictDetailEn = detailEn;
  };
  if (sampling) {
    mixed(lodTest ? u8"正在对比 LOD0 开关" : u8"正在对比 Mod 显隐",
          lodTest ? "LOD0 A/B in progress" : "Mod A/B in progress",
          u8"请保持镜头和设置不变。两段采样和恢复完成后再判断。",
          "Keep the camera and settings fixed. Waiting for both samples and restoration.");
    return;
  }
  if (ab.phase == AbPhase::Done && (ab.onFrames < 10 || ab.offFrames < 10)) {
    mixed(u8"A/B 样本不足", "Insufficient A/B samples",
          u8"至少一段不足 10 帧，请在场景稳定后重测。",
          "One or both samples contain fewer than 10 frames. Retest in a stable scene.");
    return;
  }
  if (ab.phase == AbPhase::Done) {
    const float gain = ab.fpsGainPct;
    const float effDelta = ab.effSavedMs;
    const float vramDelta = ab.vramSavedMb;
    const float frameSaved = ab.onAvgFrameMs - ab.offAvgFrameMs;
    const bool improved = gain >= 12.f || (ab.offAvgFrameMs > 0.f && frameSaved >= 3.f);
    char zh[512]{}, en[512]{};
    if (lodTest) {
      std::snprintf(zh, sizeof(zh),
          u8"保持 Mod 显隐不变，关闭 LOD0 后 %.1f → %.1f FPS（%+.1f%%），帧时变化 %+.2f ms，EFF CPU 变化 %+.2f ms。差值包含渲染及远距更新，不是单个 Mod 的耗时。",
          ab.onFps, ab.offFps, gain, -frameSaved, -effDelta);
      std::snprintf(en, sizeof(en),
          "Mods unchanged. LOD0 on/off: %.1f -> %.1f FPS (%+.1f%%), frame time %+.2f ms, EFF CPU %+.2f ms. Includes rendering and distant updates, not an individual Mod.",
          ab.onFps, ab.offFps, gain, -frameSaved, -effDelta);
      mixed(improved ? u8"LOD0 A/B：关闭后性能改善" : u8"LOD0 A/B：关闭后未见明显改善",
            improved ? "LOD0 A/B: faster with LOD0 off" : "LOD0 A/B: no clear gain with LOD0 off", zh, en);
      return;
    }
    if (ab.lodMode != snap.lodMode || (ab.lodMode != 0 && ab.lodClothFace != snap.lodClothFace)) {
      mixed(u8"上次 Mod 对照的 LOD0 设置已变化", "LOD0 settings changed since the Mod A/B",
            u8"当前设置与上次采样不一致，请重新测试。",
            "Current settings differ from the recorded sample. Run a new comparison.");
      return;
    }
    if (ab.lodMode != 0 && !improved) {
      mixed(u8"Mod A/B：两段都启用了 LOD0", "Mod A/B: LOD0 active in both samples",
            u8"隐藏 Mod 后未见明显改善。F11 保留 LOD0，不能据此判定是游戏本体瓶颈。请另测 LOD0 开关。",
            "Hiding Mods did not clearly improve performance. F11 keeps LOD0 active. Test LOD0 separately before attributing this to the base game.");
      return;
    }
    if (ab.lodMode != 0 && improved) {
      snap.culpritModId.clear();
      snap.culpritModLabel.clear();
      snap.verdict = effDelta >= 2.f ? VerdictKind::ModCpuHeavy : VerdictKind::Mixed;
      snap.verdictHeadlineZh = u8"Mod A/B：固定 LOD0 后，隐藏 Mod 有改善";
      snap.verdictHeadlineEn = "Mod A/B: faster with Mods hidden at fixed LOD0";
      std::snprintf(zh, sizeof(zh), u8"隐藏后帧率 %+.1f%%，EFF CPU 变化 %+.2f ms。此对照只测 Mod 显隐差异，未隔离 LOD0 本身的负载。", gain, -effDelta);
      std::snprintf(en, sizeof(en), "Hiding Mods: FPS %+.1f%%, EFF CPU %+.2f ms. This comparison does not isolate LOD0 itself.", gain, -effDelta);
      snap.verdictDetailZh = zh;
      snap.verdictDetailEn = en;
      return;
    }
    if (improved) {
      if (effDelta >= 2.0f) {
        snap.verdict = VerdictKind::ModCpuHeavy;
        std::snprintf(zh, sizeof(zh),
            u8"A/B 实测：隐藏 Mod 后帧率提升 %.1f%%（EFF CPU 减少 %.2f ms），瓶颈在 EFF/Mod CPU 逻辑（最大项：%s）",
            gain, effDelta, BucketName(topBucket, false));
        std::snprintf(en, sizeof(en),
            "A/B Verified: Hiding Mods raised FPS by %.1f%% (EFF CPU -%.2f ms); bottleneck is EFF/Mod CPU (%s)",
            gain, effDelta, BucketName(topBucket, true));
      } else {
        snap.verdict = VerdictKind::ModGpuVramHeavy;
        std::snprintf(zh, sizeof(zh),
            u8"A/B 实测：隐藏 Mod 后帧率提升 %.1f%%（EFF CPU 仅 %.2f ms，显存变化 %+.0f MB），瓶颈在 Mod 模型面数或高分辨率贴图 GPU 渲染",
            gain, snap.abTest.onEffMs, -vramDelta);
        std::snprintf(en, sizeof(en),
            "A/B Verified: Hiding Mods raised FPS by %.1f%% (EFF CPU only %.2f ms, VRAM %+.0f MB); bottleneck is Mod GPU geometry/textures",
            gain, snap.abTest.onEffMs, -vramDelta);
      }
      snap.verdictHeadlineZh = snap.verdict == VerdictKind::ModCpuHeavy
          ? u8"A/B 归因：插件 / Mod CPU 开销偏高"
          : u8"A/B 归因：Mod 高模 / 贴图 GPU 负载偏高";
      snap.verdictHeadlineEn = snap.verdict == VerdictKind::ModCpuHeavy
          ? "A/B Verdict: EFF / Mod CPU Overhead"
          : "A/B Verdict: Mod GPU / VRAM Load";
      snap.verdictDetailZh = zh;
      snap.verdictDetailEn = en;
      return;
    }
    if (snap.abTest.onFps < 50.f && gain < 5.f) {
      snap.verdict = VerdictKind::GameBottleneck;
      std::snprintf(zh, sizeof(zh),
          u8"A/B 实测：隐藏全部 Mod 后帧率几乎无变化（开启 %.1f FPS vs 隐藏 %.1f FPS，EFF 仅 %.2f ms），卡顿主要来自游戏本体或系统/驱动",
          snap.abTest.onFps, snap.abTest.offFps, snap.abTest.onEffMs);
      std::snprintf(en, sizeof(en),
          "A/B Verified: Hiding all Mods barely changed FPS (ON %.1f vs OFF %.1f FPS, EFF %.2f ms); bottleneck is the base game or system",
          snap.abTest.onFps, snap.abTest.offFps, snap.abTest.onEffMs);
      snap.verdictHeadlineZh = u8"A/B 归因：非 Mod 导致（游戏本体 / 系统瓶颈）";
      snap.verdictHeadlineEn = "A/B Verdict: Base Game / System Bottleneck";
      snap.verdictDetailZh = zh;
      snap.verdictDetailEn = en;
      return;
    }
  }

  // The LOD CPU bucket does not include native rendering or distant simulation.
  const bool cpuHigh = snap.effAvgMs >= 2.5f || (snap.avgFrameMs > 1.f && snap.effSharePct >= 15.f);
  const bool slow = snap.historyCount >= 30 && (snap.avgFrameMs >= 20.f || snap.p99FrameMs >= 33.3f);
  if (cpuHigh && topBucket == Bucket::ForceLod) {
    mixed(u8"LOD0 控制耗时偏高", "High LOD0 control cost",
          u8"热点在 LOD0 的主线程处理。请等待切换完成后再测，控制耗时不包含后续 GPU 绘制。",
          "The LOD0 main-thread bucket is high. Retest after the transition. It excludes downstream GPU work.");
    return;
  }
  if (snap.lodMode != 0) {
    snap.culpritModId.clear();
    snap.culpritModLabel.clear();
    if (snap.vramNearBudget || snap.texStreamOverBudget) {
      mixed(u8"LOD0 已开启，显存或贴图池承压", "Memory pressure with LOD0 active",
            u8"显存和贴图池包含原生场景。先做 LOD0 对照，再检查 Mod 贴图占用。",
            "VRAM and texture pool totals include the game scene. Compare LOD0 on/off before attributing this to Mod textures.");
      return;
    }
    if (cpuHigh) {
      char zh[384]{}, en[384]{};
      std::snprintf(zh, sizeof(zh), u8"热点：%s（%.2f ms）。请在同一场景对比 LOD0 开关，区分远距更新与 Mod 开销。",
                    BucketName(topBucket, false), topBucketMs);
      std::snprintf(en, sizeof(en), "Hotspot: %s (%.2f ms). Compare LOD0 on/off in the same scene to isolate distant updates.",
                    BucketName(topBucket, true), topBucketMs);
      mixed(u8"LOD0 已开启，EFF CPU 耗时偏高", "High EFF CPU with LOD0 active", zh, en);
      return;
    }
  }
  if (cpuHigh) {
    snap.verdict = VerdictKind::ModCpuHeavy;
    snap.verdictHeadlineZh = u8"插件 CPU 偏高";
    snap.verdictHeadlineEn = "High EFF CPU Overhead";
    char zh[384]{}, en[384]{};
    std::snprintf(zh, sizeof(zh),
        u8"EFF 每帧耗时 %.2f ms（占总帧时 %.1f%%），热点子系统：%s（%.2f ms）。建议检查对应物理/规则或高频繁更新脚本。",
        snap.effAvgMs, snap.effSharePct, BucketName(topBucket, false), topBucketMs);
    std::snprintf(en, sizeof(en),
        "EFF spends %.2f ms/frame (%.1f%% of frame time); hotspot: %s (%.2f ms).",
        snap.effAvgMs, snap.effSharePct, BucketName(topBucket, true), topBucketMs);
    snap.verdictDetailZh = zh;
    snap.verdictDetailEn = en;
    return;
  }

  if (snap.vramOverBudget || (snap.vramNearBudget && snap.totalActiveModVramBytes >= (256ULL << 20))) {
    snap.verdict = VerdictKind::ModGpuVramHeavy;
    snap.verdictHeadlineZh = snap.vramOverBudget
        ? u8"显存溢出告警（可能触发共享内存换页暴卡）"
        : u8"显存接近上限（Mod 贴图负载偏高）";
    snap.verdictHeadlineEn = snap.vramOverBudget
        ? "VRAM Over Budget (Paging Stutter Risk)"
        : "VRAM Near Budget (Heavy Mod Textures)";
    const double activeModMb = double(snap.totalActiveModVramBytes) / (1024.0 * 1024.0);
    char zh[384]{}, en[384]{};
    std::snprintf(zh, sizeof(zh),
        u8"当前显存 %.0f / %.0f MB（%.0f%%），在场 Mod 估算贴图显存 %.0f MB%s。建议降低 8K/4K 贴图分辨率或设置 mod_texture_max_size。",
        snap.vramUsedMb, snap.vramBudgetMb, vramRatio * 100.f, activeModMb,
        snap.culpritModLabel.empty() ? "" : (std::string(u8"，最大占用：") + snap.culpritModLabel).c_str());
    std::snprintf(en, sizeof(en),
        "VRAM %.0f / %.0f MB (%.0f%%); active Mods ~%.0f MB%s. Lower 8K/4K textures or configure mod_texture_max_size.",
        snap.vramUsedMb, snap.vramBudgetMb, vramRatio * 100.f, activeModMb,
        snap.culpritModLabel.empty() ? "" : (std::string(", top Mod: ") + snap.culpritModLabel).c_str());
    snap.verdictDetailZh = zh;
    snap.verdictDetailEn = en;
    return;
  }

  const double activeModMbForTex = double(snap.totalActiveModVramBytes) / (1024.0 * 1024.0);
  const bool modsSubstantialForPool = !snap.modsHidden &&
      (activeModMbForTex >= 256.0 || (snap.texBudgetMb > 64.f && activeModMbForTex >= double(snap.texBudgetMb) * 0.15));
  if (snap.texStreamOverBudget && modsSubstantialForPool) {
    snap.verdict = VerdictKind::ModGpuVramHeavy;
    snap.verdictHeadlineZh = u8"Unity 贴图流式池承压（Mod 贴图占比偏高）";
    snap.verdictHeadlineEn = "Unity Texture Streaming Pool Starved (Heavy Mod Textures)";
    char zh[384]{}, en[384]{};
    if (snap.texNonStreamAvailable) {
      std::snprintf(zh, sizeof(zh),
          u8"Unity 贴图非流式常驻 %.0f MB / 当前 %.0f MB 逼近或超出 %.0f MB 预算，且在场 Mod 已加载约 %.0f MB%s。建议限制 8K/无Mip 贴图或调低 mod_texture_max_size。",
          snap.texNonStreamMb, snap.texCurrentMb, snap.texBudgetMb, activeModMbForTex,
          snap.culpritModLabel.empty() ? "" : (std::string(u8"，最大占用：") + snap.culpritModLabel).c_str());
      std::snprintf(en, sizeof(en),
          "Unity non-streaming textures %.0f MB / current %.0f MB press %.0f MB budget with ~%.0f MB loaded Mods%s. Cap 8K/single-mip textures or lower mod_texture_max_size.",
          snap.texNonStreamMb, snap.texCurrentMb, snap.texBudgetMb, activeModMbForTex,
          snap.culpritModLabel.empty() ? "" : (std::string(", top Mod: ") + snap.culpritModLabel).c_str());
    } else {
      std::snprintf(zh, sizeof(zh),
          u8"Unity 全游戏贴图当前 %.0f MB（目标 %.0f MB）超出 %.0f MB 流式预算，且在场 Mod 已加载约 %.0f MB%s。建议检查高分辨率贴图或调低 mod_texture_max_size。",
          snap.texCurrentMb, snap.texTargetMb, snap.texBudgetMb, activeModMbForTex,
          snap.culpritModLabel.empty() ? "" : (std::string(u8"，最大占用：") + snap.culpritModLabel).c_str());
      std::snprintf(en, sizeof(en),
          "Unity texture pool %.0f MB (target %.0f MB) exceeds %.0f MB budget with ~%.0f MB loaded Mods%s. Lower high-res textures or mod_texture_max_size.",
          snap.texCurrentMb, snap.texTargetMb, snap.texBudgetMb, activeModMbForTex,
          snap.culpritModLabel.empty() ? "" : (std::string(", top Mod: ") + snap.culpritModLabel).c_str());
    }
    snap.verdictDetailZh = zh;
    snap.verdictDetailEn = en;
    return;
  }

  if (recentDemandSpike || (snap.bucketPeakMs[static_cast<size_t>(Bucket::DemandIo)] >= 150.f && snap.hitchCountRecent > 0)) {
    snap.verdict = VerdictKind::ModLoadHitch;
    snap.verdictHeadlineZh = u8"检测到 Mod 按需加载瞬时卡顿";
    snap.verdictHeadlineEn = "Mod On-Demand Load Hitch Detected";
    const float ms = !snap.demandLoads.empty() ? snap.demandLoads.front().prepareMs
                                               : snap.bucketPeakMs[static_cast<size_t>(Bucket::DemandIo)];
    const std::string who = !snap.demandLoads.empty() && !snap.demandLoads.front().modsSummary.empty()
        ? snap.demandLoads.front().modsSummary
        : (topPrep ? topPrep->label : snap.culpritModLabel);
    char zh[384]{}, en[384]{};
    std::snprintf(zh, sizeof(zh),
        u8"最近角色/场景切换触发了 Mod 资源打包准备（%.0f ms%s），属于一次性加载抖动，稳态帧时正常。",
        ms, who.empty() ? "" : (std::string(u8"，涉及：") + who).c_str());
    std::snprintf(en, sizeof(en),
        "Recent scene/character load prepared Mod resources (%.0f ms%s); one-time load hitch, steady-state frame time is fine.",
        ms, who.empty() ? "" : (std::string(", mods: ") + who).c_str());
    snap.verdictDetailZh = zh;
    snap.verdictDetailEn = en;
    return;
  }

  if (slow && snap.lodMode != 0) {
    mixed(u8"帧时偏高，LOD0 已开启", "High frame time with LOD0 active",
          u8"EFF CPU 计时不含后续渲染和远距模拟。保持 Mod 不变，先对比 LOD0 开关。",
          "EFF CPU timing excludes downstream rendering and simulation. Compare LOD0 on/off with Mods unchanged.");
    return;
  }
  if (slow && snap.effAvgMs < 1.2f) {
    snap.verdict = VerdictKind::GameBottleneck;
    snap.verdictHeadlineZh = u8"EFF CPU 极低，瓶颈在 GPU 渲染或游戏本体";
    snap.verdictHeadlineEn = "Low EFF CPU; GPU or Base Game Bottleneck";
    char zh[384]{}, en[384]{};
    std::snprintf(zh, sizeof(zh),
        u8"EFF 自身仅占 %.2f ms/帧（%.1f%%），当前平均帧时 %.1f ms（1%% Low %.0f FPS）。点击「3秒卡顿归因」可自动隐藏 Mod 实测是否为 Mod 高模/贴图 GPU 开销。",
        snap.effAvgMs, snap.effSharePct, snap.avgFrameMs, snap.p1LowFps);
    std::snprintf(en, sizeof(en),
        "EFF itself uses only %.2f ms/frame (%.1f%%) while frame time is %.1f ms (1%% Low %.0f FPS). Run '3s A/B Test' to isolate Mod GPU cost vs base game.",
        snap.effAvgMs, snap.effSharePct, snap.avgFrameMs, snap.p1LowFps);
    snap.verdictDetailZh = zh;
    snap.verdictDetailEn = en;
    return;
  }

  snap.verdict = VerdictKind::Healthy;
  snap.verdictHeadlineZh = u8"运行健康 · EFF 性能开销极低";
  snap.verdictHeadlineEn = "Healthy · Minimal EFF Overhead";
  char zh[384]{}, en[384]{};
  std::snprintf(zh, sizeof(zh),
      u8"当前 %.0f FPS（1%% Low %.0f FPS），EFF 每帧仅 %.2f ms（占帧时 %.1f%%），显存与内存处于安全区间。",
      snap.currentFps, snap.p1LowFps, snap.effAvgMs, snap.effSharePct);
  std::snprintf(en, sizeof(en),
      "Running at %.0f FPS (1%% Low %.0f FPS); EFF uses %.2f ms/frame (%.1f%%), RAM/VRAM within safe limits.",
      snap.currentFps, snap.p1LowFps, snap.effAvgMs, snap.effSharePct);
  snap.verdictDetailZh = zh;
  snap.verdictDetailEn = en;
}

inline std::string JsonEscape(const std::string& s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (unsigned char c : s) {
    switch (c) {
      case '"':  out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) {
          char hex[8];
          std::snprintf(hex, sizeof(hex), "\\u%04x", unsigned(c));
          out += hex;
        } else {
          out.push_back(char(c));
        }
    }
  }
  return out;
}

inline std::string FormatReportText(const PerfSnapshot& s, const std::string& effVersion) {
  std::ostringstream o;
  o.imbue(std::locale::classic());
  o << "=== EFF Performance & Stutter Diagnostic Report ===\n";
  o << "EFF Version: " << effVersion << "\n";
  o << "Mods Hidden: " << (s.modsHidden ? "yes" : "no")
    << " | In Loading: " << (s.inLoading ? "yes" : "no") << "\n";
  o << "LOD0: " << LodModeName(s.lodMode) << " | Ready: " << (s.lodReady ? "yes" : "no")
    << " | Distant cloth/face: " << (s.lodClothFace ? "on" : "off") << "\n";
  const auto& ab = s.abTest;
  const bool lodTest = ab.kind == AbKind::ForceLod;
  o << "A/B: " << (lodTest ? "LOD0" : "Mods") << " | Phase: " << int(ab.phase)
    << " | Initial LOD0: " << LodModeName(ab.lodMode) << " | Cloth/face: " << (ab.lodClothFace ? "on" : "off")
    << " | Initial Mods hidden: " << (ab.originalModsHidden ? "yes" : "no") << "\n";
  if (ab.phase == AbPhase::Cancelled) o << "A/B cancelled: " << ab.cancelReasonZh << " (" << ab.cancelReasonEn << ")\n";
  o << "Verdict: " << s.verdictHeadlineZh << " (" << s.verdictHeadlineEn << ")\n";
  o << "Detail:  " << s.verdictDetailZh << "\n\n";
  char buf[1024];
  std::snprintf(buf, sizeof(buf),
      "FPS: %.1f | Avg: %.2f ms | P95: %.2f ms | P99: %.2f ms | 1%% Low: %.1f FPS | Max: %.2f ms\n",
      s.currentFps, s.avgFrameMs, s.p95FrameMs, s.p99FrameMs, s.p1LowFps, s.maxFrameMs);
  o << buf;
  std::snprintf(buf, sizeof(buf),
      "EFF CPU: avg %.3f ms (%.1f%% of frame) | peak %.3f ms | Hitches (recent/total): %u / %u\n",
      s.effAvgMs, s.effSharePct, s.effPeakMs, s.hitchCountRecent, s.hitchCountTotal);
  o << buf;
  std::snprintf(buf, sizeof(buf),
      "Process RAM: WorkingSet %.1f MB | Private %.1f MB\n",
      s.ramWorkingSetMb, s.ramPrivateMb);
  o << buf;
  if (s.vramAvailable) {
    std::snprintf(buf, sizeof(buf),
        "DXGI Local VRAM: %.1f / %.1f MB (%.1f%%) | Active Mod Est: %.1f MB | Installed Est: %.1f MB\n",
        s.vramUsedMb, s.vramBudgetMb,
        s.vramBudgetMb > 1.f ? (s.vramUsedMb * 100.f / s.vramBudgetMb) : 0.f,
        double(s.totalActiveModVramBytes) / (1024.0 * 1024.0),
        double(s.totalInstalledModVramBytes) / (1024.0 * 1024.0));
    o << buf;
  }
  if (s.texStreamAvailable) {
    std::snprintf(buf, sizeof(buf),
        "Unity Texture Streaming (all game textures): active=%d | current %.1f MB | nonStream %.1f MB | desired %.1f MB | target %.1f MB | budget %.1f MB | starved=%d\n",
        int(s.texStreamActive), s.texCurrentMb, s.texNonStreamMb, s.texDesiredMb, s.texTargetMb, s.texBudgetMb, int(s.texStreamOverBudget));
    o << buf;
  }
  o << "\n--- EFF Subsystem Breakdown (Avg / Peak ms) ---\n";
  for (size_t i = 0; i < kBucketCount; ++i) {
    std::snprintf(buf, sizeof(buf), "  %-20s : avg %6.3f ms | peak %6.3f ms\n",
        BucketName(static_cast<Bucket>(i), true), s.bucketAvgMs[i], s.bucketPeakMs[i]);
    o << buf;
  }
  if (s.abTest.phase == AbPhase::Done) {
    o << "\n--- 3-Second A/B Attribution Test ---\n";
    std::snprintf(buf, sizeof(buf),
        "  %s ON : %.1f FPS (1%% Low %.1f) | Frame %.2f ms | EFF %.3f ms | VRAM %.0f MB\n"
        "  %s OFF: %.1f FPS (1%% Low %.1f) | Frame %.2f ms | EFF %.3f ms | VRAM %.0f MB\n"
        "  Delta   : FPS %+.1f%% | EFF Saved %.3f ms | VRAM Saved %.0f MB\n",
        lodTest ? "LOD0" : "Mods", s.abTest.onFps, s.abTest.onP1LowFps, s.abTest.onAvgFrameMs, s.abTest.onEffMs, s.abTest.onVramMb,
        lodTest ? "LOD0" : "Mods", s.abTest.offFps, s.abTest.offP1LowFps, s.abTest.offAvgFrameMs, s.abTest.offEffMs, s.abTest.offVramMb,
        s.abTest.fpsGainPct, s.abTest.effSavedMs, s.abTest.vramSavedMb);
    o << buf;
  }
  o << "\n--- Runtime Resource Counters ---\n";
  std::snprintf(buf, sizeof(buf),
      "  boundRenderers=%u lazy=%u compositorRecords=%u pooledClones=%u hooks(vis=%u mat=%u blk=%u pd=%u)\n"
      "  materialBound=%u dissolveTex=%u globalClothRoots=%u globalClothBindings=%u pointerRoots=%u\n"
      "  liveParts=%u liveUI=%u liveClones=%u\n",
      s.counters.boundRenderers, s.counters.lazyRenderers, s.counters.compositorRecords,
      s.counters.compositorPooledClones, s.counters.compositorVisHooks, s.counters.compositorMatHooks,
      s.counters.compositorBlockHooks, s.counters.compositorPerDrawHooks,
      s.counters.materialBoundCount, s.counters.dissolveTextureCount,
      s.counters.globalClothRoots, s.counters.globalClothBindings, s.counters.pointerRootCacheCount,
      s.counters.livePartsCount, s.counters.liveUIModelsCount, s.counters.liveControlledClonesCount);
  o << buf;
  if (!s.mods.empty()) {
    o << "\n--- Top Mods (Resource & Rule Ledger) ---\n";
    const size_t limit = std::min<size_t>(s.mods.size(), 30);
    for (size_t i = 0; i < limit; ++i) {
      const auto& m = s.mods[i];
      std::snprintf(buf, sizeof(buf),
          "  #%02zu %-32s | %s | VRAM ~%5.1f MB (max %upx, 8K:%u 4K:%u) | verts %llu | shapes %u | meshes %u | ren %u (vis %u lazy %u) | rules(cloth:%u pose:%u ren:%u int:%u) | prep %.1fms\n",
          i + 1, m.label.c_str(), m.activeInScene ? "IN-SCENE" : "idle    ",
          double(m.estimatedVramBytes) / (1024.0 * 1024.0), m.maxTextureDim, m.textures8K, m.textures4K,
          static_cast<unsigned long long>(m.totalMeshVertices), m.totalBlendShapes, m.uniqueMeshCount,
          m.boundRenderers, m.visibleRenderers, m.lazyRenderers,
          m.activeClothRules, m.activeBonePoseRules, m.activeRendererRules, m.activeInteracts, m.recentPrepMs);
      o << buf;
    }
  }
  if (!s.hitches.empty()) {
    o << "\n--- Recent Hitch Snapshots ---\n";
    for (const auto& h : s.hitches) {
      std::snprintf(buf, sizeof(buf),
          "  frame=%d frameMs=%.1f effMs=%.2f topBucket=%s loading=%d hidden=%d demand=%d topMod=%s\n",
          h.frame, h.frameMs, h.effMs, BucketName(h.topBucket, true),
          int(h.inLoading), int(h.modsHidden), int(h.demandSpike), h.topMod.c_str());
      o << buf;
    }
  }
  if (!s.demandLoads.empty()) {
    o << "\n--- Recent Mod Demand Loads (Total / Headers / Materials / Textures ms) ---\n";
    for (const auto& ev : s.demandLoads) {
      std::snprintf(buf, sizeof(buf),
          "  bundle=%08llX total=%.1fms (hdr=%.1f mat=%.1f tex=%.1f) headers=%u mats=%u mods=%s\n",
          static_cast<unsigned long long>(ev.bundleHash & 0xFFFFFFFFULL),
          ev.prepareMs, ev.headerReadMs, ev.materialBuildMs, ev.texturePrepMs,
          ev.openedHeaders, ev.materials, ev.modsSummary.c_str());
      o << buf;
    }
  }
  return o.str();
}

inline float SafeJsonFloat(float v) noexcept {
  return std::isfinite(v) ? v : 0.f;
}

inline std::string FormatReportJson(const PerfSnapshot& s, const std::string& effVersion) {
  std::ostringstream o;
  o.imbue(std::locale::classic());
  auto jf = [](float v) noexcept { return SafeJsonFloat(v); };
  o << "{\n";
  o << "  \"effVersion\": \"" << JsonEscape(effVersion) << "\",\n";
  o << "  \"modsHidden\": " << (s.modsHidden ? "true" : "false") << ",\n";
  o << "  \"inLoading\": " << (s.inLoading ? "true" : "false") << ",\n";
  o << "  \"lodMode\": " << s.lodMode << ", \"lodClothFace\": " << (s.lodClothFace ? "true" : "false")
    << ", \"lodReady\": " << (s.lodReady ? "true" : "false") << ",\n";
  const auto& ab = s.abTest;
  o << "  \"abTest\": {\n"
    << "    \"kind\": \"" << (ab.kind == AbKind::ForceLod ? "forceLod" : "mods") << "\", \"phase\": " << int(ab.phase)
    << ", \"progress01\": " << jf(ab.progress01) << ",\n"
    << "    \"lodMode\": " << ab.lodMode << ", \"lodClothFace\": " << (ab.lodClothFace ? "true" : "false")
    << ", \"originalModsHidden\": " << (ab.originalModsHidden ? "true" : "false") << ",\n"
    << "    \"cancelReasonZh\": \"" << JsonEscape(ab.cancelReasonZh) << "\", \"cancelReasonEn\": \"" << JsonEscape(ab.cancelReasonEn) << "\",\n"
    << "    \"onFrames\": " << ab.onFrames << ", \"offFrames\": " << ab.offFrames
    << ", \"onFps\": " << jf(ab.onFps) << ", \"offFps\": " << jf(ab.offFps) << ",\n"
    << "    \"onP1LowFps\": " << jf(ab.onP1LowFps) << ", \"offP1LowFps\": " << jf(ab.offP1LowFps)
    << ", \"onAvgFrameMs\": " << jf(ab.onAvgFrameMs) << ", \"offAvgFrameMs\": " << jf(ab.offAvgFrameMs) << ",\n"
    << "    \"onEffMs\": " << jf(ab.onEffMs) << ", \"offEffMs\": " << jf(ab.offEffMs)
    << ", \"onVramMb\": " << jf(ab.onVramMb) << ", \"offVramMb\": " << jf(ab.offVramMb)
    << ", \"onRamMb\": " << jf(ab.onRamMb) << ", \"offRamMb\": " << jf(ab.offRamMb) << ",\n"
    << "    \"fpsGainPct\": " << jf(ab.fpsGainPct) << ", \"effSavedMs\": " << jf(ab.effSavedMs)
    << ", \"vramSavedMb\": " << jf(ab.vramSavedMb) << "\n"
    << "  },\n";
  o << "  \"verdict\": {\n";
  o << "    \"kind\": " << int(s.verdict) << ",\n";
  o << "    \"headlineZh\": \"" << JsonEscape(s.verdictHeadlineZh) << "\",\n";
  o << "    \"headlineEn\": \"" << JsonEscape(s.verdictHeadlineEn) << "\",\n";
  o << "    \"detailZh\": \"" << JsonEscape(s.verdictDetailZh) << "\",\n";
  o << "    \"detailEn\": \"" << JsonEscape(s.verdictDetailEn) << "\"\n";
  o << "  },\n";
  o << "  \"metrics\": {\n";
  o << "    \"fps\": " << jf(s.currentFps) << ", \"avgFrameMs\": " << jf(s.avgFrameMs)
    << ", \"p95FrameMs\": " << jf(s.p95FrameMs) << ", \"p99FrameMs\": " << jf(s.p99FrameMs)
    << ", \"p1LowFps\": " << jf(s.p1LowFps) << ", \"maxFrameMs\": " << jf(s.maxFrameMs) << ",\n";
  o << "    \"effAvgMs\": " << jf(s.effAvgMs) << ", \"effPeakMs\": " << jf(s.effPeakMs)
    << ", \"effSharePct\": " << jf(s.effSharePct) << ",\n";
  o << "    \"ramWorkingSetMb\": " << jf(s.ramWorkingSetMb) << ", \"ramPrivateMb\": " << jf(s.ramPrivateMb) << ",\n";
  o << "    \"vramAvailable\": " << (s.vramAvailable ? "true" : "false")
    << ", \"vramUsedMb\": " << jf(s.vramUsedMb) << ", \"vramBudgetMb\": " << jf(s.vramBudgetMb) << ",\n"
    << "    \"texStreamAvailable\": " << (s.texStreamAvailable ? "true" : "false")
    << ", \"texStreamActive\": " << (s.texStreamActive ? "true" : "false")
    << ", \"texCurrentMb\": " << jf(s.texCurrentMb) << ", \"texNonStreamMb\": " << jf(s.texNonStreamMb)
    << ", \"texDesiredMb\": " << jf(s.texDesiredMb) << ", \"texTargetMb\": " << jf(s.texTargetMb)
    << ", \"texBudgetMb\": " << jf(s.texBudgetMb) << "\n";
  o << "  },\n";
  o << "  \"buckets\": [\n";
  for (size_t i = 0; i < kBucketCount; ++i) {
    o << "    {\"name\": \"" << JsonEscape(BucketName(static_cast<Bucket>(i), true))
      << "\", \"avgMs\": " << jf(s.bucketAvgMs[i]) << ", \"peakMs\": " << jf(s.bucketPeakMs[i]) << "}"
      << (i + 1 < kBucketCount ? "," : "") << "\n";
  }
  o << "  ],\n";
  o << "  \"mods\": [\n";
  for (size_t i = 0; i < s.mods.size(); ++i) {
    const auto& m = s.mods[i];
    o << "    {\"id\": \"" << JsonEscape(m.id) << "\", \"label\": \"" << JsonEscape(m.label)
      << "\", \"activeInScene\": " << (m.activeInScene ? "true" : "false")
      << ", \"estimatedVramBytes\": " << m.estimatedVramBytes
      << ", \"maxTextureDim\": " << m.maxTextureDim
      << ", \"totalMeshVertices\": " << m.totalMeshVertices
      << ", \"totalBlendShapes\": " << m.totalBlendShapes
      << ", \"uniqueMeshCount\": " << m.uniqueMeshCount
      << ", \"boundRenderers\": " << m.boundRenderers
      << ", \"visibleRenderers\": " << m.visibleRenderers
      << ", \"lazyRenderers\": " << m.lazyRenderers
      << ", \"recentPrepMs\": " << jf(m.recentPrepMs)
      << ", \"recentHeaderMs\": " << jf(m.recentHeaderMs)
      << ", \"recentMaterialMs\": " << jf(m.recentMaterialMs)
      << ", \"recentTextureMs\": " << jf(m.recentTextureMs) << "}"
      << (i + 1 < s.mods.size() ? "," : "") << "\n";
  }
  o << "  ],\n";
  o << "  \"demandLoads\": [\n";
  for (size_t i = 0; i < s.demandLoads.size(); ++i) {
    const auto& ev = s.demandLoads[i];
    o << "    {\"bundleHash\": " << ev.bundleHash
      << ", \"mods\": \"" << JsonEscape(ev.modsSummary)
      << "\", \"prepareMs\": " << jf(ev.prepareMs)
      << ", \"headerReadMs\": " << jf(ev.headerReadMs)
      << ", \"materialBuildMs\": " << jf(ev.materialBuildMs)
      << ", \"texturePrepMs\": " << jf(ev.texturePrepMs)
      << ", \"openedHeaders\": " << ev.openedHeaders
      << ", \"materials\": " << ev.materials << "}"
      << (i + 1 < s.demandLoads.size() ? "," : "") << "\n";
  }
  o << "  ]\n";
  o << "}\n";
  return o.str();
}

}  // namespace EiemPerf

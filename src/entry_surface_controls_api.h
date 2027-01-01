#pragma once
// Cross-TU contract for TU6 (src/eff_runtime_surface.cpp).
// Exposes RendererCompositor, RuntimeControls, RuntimeShapes, RuntimeMaterials,
// RuntimeCharacterSurface, RuntimeAudio, RuntimeCamera, EntryCameraFade,
// RuntimeStory and RuntimeAnimations.
#include "entry_core_context.h"
#include "eiem_shape_animation_player.h"

namespace Entry {
namespace DemandLoadingProbe { struct Manifest; }

namespace RendererCompositor {
extern bool materialHooksEnabled;
void Install(void** assemblies, size_t count) noexcept;
bool Empty() noexcept;
void RetireRenderer(void* renderer, bool suspendOnly, bool keepRetiredVisIntent = false) noexcept;
void SweepDeadRecords() noexcept;
void* UnwrappedBaseMaterial(void* renderer, void* current = nullptr) noexcept;
void CopyPerDraw(void* srcRenderer, void* dstRenderer, bool stripOverlay = false);
void EnterReleaseScope() noexcept;
void LeaveReleaseScope() noexcept;
struct CrossTuReleaseScope {
  CrossTuReleaseScope() noexcept { EnterReleaseScope(); }
  ~CrossTuReleaseScope() noexcept { LeaveReleaseScope(); }
  CrossTuReleaseScope(const CrossTuReleaseScope&) = delete;
  CrossTuReleaseScope& operator=(const CrossTuReleaseScope&) = delete;
};
}  // namespace RendererCompositor

namespace RuntimeControls {
using EiemControlRenderRules::DissolveProfiles;
using EiemControlRenderRules::EventSource;
using EiemControlRenderRules::SourceBit;

struct Spec {
  std::string package, part, marker, meshResource;
  unsigned vertices = 0;
  std::vector<std::string> channels;
  std::map<std::string, std::string> controls;
  std::shared_ptr<EiemExpression> visible;
  std::string material, skeleton;
  bool afterimage = true;
  std::string gameSkeleton;
  std::map<std::string, std::string> sourceShapes;
  bool additive = false;
  bool scopedMaterial = false;
  EiemDirectory::Identity target;
  bool animationAnchor = false;
  std::shared_ptr<const EiemMaterialSwitch::Group> materialSwitch;
};
struct AnimationKey {
  size_t package = 0;
  EiemKeyChord chord;
  std::vector<std::string> groups;
  bool held = false;
};
struct SurfaceRoute { const Package* owner; const EiemControlRenderRules::CharacterSurface* rule; };
struct RendererRuleRoute { const Package* owner; const EiemControlRenderRules::RendererRule* rule; };
struct DissolveRoute { const Package* owner; const EiemControlRenderRules::DissolveRule* rule; };
struct ClothRoute { const Package* owner; const EiemControlProgram::GlobalCloth* rule; };
struct FaceRuleRoute { const Package* owner; const EiemControlProgram::FaceRule* rule; };
struct GlobalBonePoseRoute {
  const Package* owner = nullptr;
  const EiemControlProgram::GlobalBonePoseRule* rule = nullptr;
  std::vector<std::string> scopedShortChars;
  bool MatchesCharacter(const std::string& character) const noexcept {
    if (!rule) return false;
    if (!rule->global) {
      if (scopedShortChars.empty()) return false;
      const auto norm = EiemControlProgram::FaceRule::ShortCharacter(
          EiemControlProgram::FaceRule::NormalizeCharacter(character));
      if (norm.empty() ||
          std::find(scopedShortChars.begin(), scopedShortChars.end(), norm) == scopedShortChars.end()) {
        return false;
      }
    }
    if (!rule->characters.empty()) return rule->MatchesCharacter(character);
    return true;
  }
};
struct FaceDirective { const EiemControlProgram::FaceRule* rule = nullptr; double weight = 0; };
struct RenderRules {
  std::vector<SurfaceRoute> surfaces;
  std::set<std::string> surfaceOwners;
  std::vector<RendererRuleRoute> rendererRules;
  std::set<std::string> rendererRuleOwners;
  bool hasDynamicRendererRules = false;
  bool hasGameStateRendererRules = false;
  bool hasPointerRendererRules = false;
  bool hasMouseRendererRules = false;
  bool hasInteractRendererRules = false;
  bool hasGlobalRendererRules = false;
  bool hasModLocalRendererRules = false;
  std::unordered_set<std::string> dirtyRuleValuePackages;
  uint64_t dirtyRuleValuePkgRevision = 0;
  std::vector<DissolveRoute> dissolves;
  std::set<std::string> conditionalDissolveOwners;
  std::array<std::shared_ptr<const DissolveProfiles>, static_cast<size_t>(EventSource::Count)> dissolveProfiles;
  std::shared_ptr<const DissolveProfiles> activeDissolves;
};
struct State {
  RenderRules renderRules;
  std::vector<ClothRoute> globalCloths;
  std::set<std::string> globalClothOwners;
  std::vector<GlobalBonePoseRoute> globalBonePoses;
  std::vector<GlobalBonePoseRoute> globalBonePosesAllChars;
  std::unordered_map<std::string, std::vector<GlobalBonePoseRoute>> globalBonePosesByShortChar;
  std::unordered_set<std::string> globalBonePoseNonCustomShortChars;
  bool anyGlobalBonePoseRunsOutsideCustomAnim = false;
  bool anyGlobalBonePoseAllCharsRunsOutsideCustomAnim = false;
  std::set<std::string> globalBonePoseOwners;
  std::vector<FaceRuleRoute> globalFaceRules;
  std::map<std::string, std::vector<const EiemControlProgram::FaceRule*>> modFaceRules;
  std::set<std::string> faceRuleOwners;
  bool hasFaceRules = false;
  bool hasMouseFaceRules = false;
  bool hasInteractFaceRules = false;
  bool anyPointerConsumer = false;
  bool anyPointerUsesWheel = false;
  bool anyPointerUsesOverUi = false;
  bool anySpringConsumer = false;
  bool anyLookAtMouseConsumer = false;
  std::string character;
  std::map<std::string, Spec> specs;
  std::set<std::string> primaryMeshNames;
  std::map<std::string, EiemVariables> variables;
  std::map<std::string, std::vector<Binding>> keys;
  std::map<std::string, EiemShapeAnimation::Player> animations;
  std::map<std::string, bool> held;
  std::shared_ptr<const std::vector<Package>> graph;
  std::set<std::string> disabledAppearanceMods;
  std::map<std::string, bool> keySwitchEnabled;
  std::map<std::string, bool> customGuiEnabled;
  EiemAnim::AnimTimelineEngine stageEngine{};
  std::shared_ptr<EiemControlPanel::Snapshot> panelSnapshot;
  std::vector<AnimationKey> animationKeys;
  std::vector<size_t> animationPackages;
  std::map<std::string, std::set<std::string>> continuousChannels;
  std::map<std::string, EiemVariables> effective;
  std::map<std::string, std::string> effectiveErrors;
  std::map<std::string, uint64_t> stateRevisions, effectiveRevisions, shapeStateRevisions;
  std::unordered_set<std::string> materialOnlyAnimPackages;
  std::map<std::string, const Package*> owners;
  std::map<std::string, EiemEntryPreferences::FileData> prefSeeds;
};
#define EIEM_RUNTIME_CONTROLS_TYPES_DEFINED 1

extern EiemControlPanel::Store panel;
extern EiemEntryPreferences preferences;
extern EiemAnim::AnimTimelineEngine stageEngine;
extern uint64_t revision;
extern uint64_t valueRevision;
extern uint64_t shapeValueRevision;
extern std::map<std::string, uint64_t> shapeStateRevisions;
extern std::shared_ptr<const std::vector<Package>> controlGraph;
extern std::map<std::string, const Package*> controlOwners;
extern std::map<std::string, EiemVariables> variables;
extern std::map<std::string, EiemShapeAnimation::Player> animations;
extern std::set<std::pair<std::string, std::string>> boundAnimations;
extern std::vector<ClothRoute> globalCloths;
extern uint64_t globalClothRevision;
extern std::vector<GlobalBonePoseRoute> globalBonePoses;
extern uint64_t globalBonePoseRevision;
extern uint64_t globalBonePoseNonCustomRevision;
extern bool anyGlobalBonePoseRunsOutsideCustomAnim;
extern std::map<std::string, Spec> specs;
extern std::vector<FaceRuleRoute> globalFaceRules;
extern std::map<std::string, std::vector<const EiemControlProgram::FaceRule*>> modFaceRules;
extern bool hasFaceRules;
extern bool hasMouseFaceRules;
extern bool hasInteractFaceRules;
extern uint64_t faceRuleRevision;
extern bool anyPointerConsumer;
extern bool anyPointerUsesOverUi;
extern bool anySpringConsumer;
extern bool anyLookAtMouseConsumer;
extern RenderRules renderRules;
extern std::shared_ptr<const EiemCharacterMods::Groups> characterGroups;
extern std::map<std::string, std::string> liveDisplayNames;
extern bool liveDisplayNamesDirty;
extern bool storyOwnsAnimation;
extern bool videoCgActive;
extern bool nativeSceneLoading;
extern std::atomic<uint64_t> nativeSceneEventRevision;
extern std::atomic<uint64_t> nativeSquadEventRevision;
extern std::set<std::string> disabledAppearanceMods;
extern std::set<std::string> (*collectLiveCharacters)();

const EiemVariables& EffectiveValues(const std::string& package);
std::optional<double> AnimationScalarSample(const std::string& package,const std::string& variable);
const Spec* FindPartSpec(const std::string& marker);
uint64_t StateRevision(const std::string& package);
void Changed(const std::string& package);
void PublishPanel(bool immediate = true);
State PrepareInstalled(const std::shared_ptr<const std::vector<Package>>& models,
                       const std::shared_ptr<const std::vector<Package>>& standalone,
                       const EiemGlobalConfig& config, bool buildPanel = true,
                       const std::shared_ptr<const std::vector<Package>>& liveOverride = nullptr,
                       const std::set<std::string>& disabledAppearance = {});
bool Down(const EiemKeyChord& key);
void MergeLive(State& next, bool (*sample)(const EiemKeyChord&) = Down, bool buildPanel = true);
void PreparePanel(State& state);
void Swap(State& state) noexcept;
const EiemControlProgram::Program::Stage* FindStageDef(const std::string& pkgId,
                                                       const std::string& stageId) noexcept;
bool FollowMainActorForSession(const EiemAnim::AnimSession& session) noexcept;
bool StageAllowTransform(const EiemAnim::AnimSession& session) noexcept;
bool StageYieldsInStory(const EiemAnim::AnimSession& session) noexcept;
bool ConfirmStagePlacement(EiemAnim::AnimSessionId sessionId);
void CaptureStage(const std::string& packageId);
bool ProtectNativeAnimation() noexcept;
bool ProtectNativeCamera() noexcept;
bool SuspendForVideoCg() noexcept;
std::vector<FaceDirective> CollectFaceDirectives(const std::string& character,
                                                 const std::vector<std::string>& modPackages) noexcept;
const std::vector<GlobalBonePoseRoute>& GlobalBonePoseRoutesForCharacter(const std::string& character) noexcept;
bool CharacterHasNonCustomGlobalBonePose(const std::string& character) noexcept;
bool IsValidStageSlotSource(const EiemControlProgram::Program::ActorSlot& slot,
                            const std::string& rawSource, std::string& normalized);
bool ShortcutDown(const EiemKeyChord& key);
bool QueueExternalControl(EiemControlPanel::Action action, const char* mod, const char* name,
                          const char* root, double value);
double ShapeValue(const std::string& package, const std::string& variable);
void Capture(const std::set<std::string>& changed);
bool IsPartInitiallyVisible(const Package& composedPkg, const std::string& composedPartId) noexcept;
}  // namespace RuntimeControls

namespace RuntimeShapes {
inline std::atomic<bool>& managedAlive = UnityApi::managedAlive;
using Ref = UnityApi::Ref;

struct SwitchMaterial {
  enum Status { Waiting, Ready, Failed };
  Status status = Waiting;
  Ref object;
  std::atomic<uint32_t> activeHolders{0};
  std::atomic<uint64_t> idleSeq{0};
};
extern std::atomic<uint64_t> switchLeaseReleaseRevision;
struct SwitchMaterialLease {
  std::shared_ptr<SwitchMaterial> ptr;
  SwitchMaterialLease() noexcept = default;
  SwitchMaterialLease(std::nullptr_t) noexcept {}
  explicit SwitchMaterialLease(std::shared_ptr<SwitchMaterial> p) noexcept : ptr(std::move(p)) {
    if (ptr) {
      ptr->activeHolders.fetch_add(1, std::memory_order_acq_rel);
      ptr->idleSeq.store(0, std::memory_order_relaxed);
    }
  }
  SwitchMaterialLease(const SwitchMaterialLease& o) noexcept : ptr(o.ptr) {
    if (ptr) {
      ptr->activeHolders.fetch_add(1, std::memory_order_acq_rel);
      ptr->idleSeq.store(0, std::memory_order_relaxed);
    }
  }
  SwitchMaterialLease(SwitchMaterialLease&& o) noexcept : ptr(std::move(o.ptr)) {}
  SwitchMaterialLease& operator=(std::nullptr_t) noexcept { reset(); return *this; }
  SwitchMaterialLease& operator=(const SwitchMaterialLease& o) noexcept {
    if (this != &o) {
      if (o.ptr) {
        o.ptr->activeHolders.fetch_add(1, std::memory_order_acq_rel);
        o.ptr->idleSeq.store(0, std::memory_order_relaxed);
      }
      ReleaseRef();
      ptr = o.ptr;
    }
    return *this;
  }
  SwitchMaterialLease& operator=(SwitchMaterialLease&& o) noexcept {
    if (this != &o) {
      ReleaseRef();
      ptr = std::move(o.ptr);
    }
    return *this;
  }
  ~SwitchMaterialLease() { ReleaseRef(); }
  void reset() noexcept {
    ReleaseRef();
    ptr.reset();
  }
  void ReleaseRef() noexcept {
    if (ptr) {
      if (ptr->activeHolders.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        const uint64_t seq = switchLeaseReleaseRevision.fetch_add(1, std::memory_order_acq_rel) + 1;
        ptr->idleSeq.store(seq, std::memory_order_release);
      }
    }
  }
  explicit operator bool() const noexcept { return static_cast<bool>(ptr); }
  SwitchMaterial* get() const noexcept { return ptr.get(); }
  SwitchMaterial* operator->() const noexcept { return ptr.get(); }
  SwitchMaterial& operator*() const noexcept { return *ptr; }
  bool operator==(const SwitchMaterialLease& o) const noexcept { return ptr == o.ptr; }
  bool operator!=(const SwitchMaterialLease& o) const noexcept { return ptr != o.ptr; }
  bool operator==(std::nullptr_t) const noexcept { return !ptr; }
  bool operator!=(std::nullptr_t) const noexcept { return static_cast<bool>(ptr); }
};
using MaterialSwitchOwner = std::shared_ptr<DemandLoadingProbe::Manifest>;
using RequestSwitchMaterial = SwitchMaterialLease (*)(const MaterialSwitchOwner&, const std::string&,
                                                      const std::string&, bool, bool);
using IsSwitchMaterialWarmFn = bool (*)(const MaterialSwitchOwner&, const std::string&,
                                        const std::string&, bool, bool) noexcept;
struct ModelVisibility {
  Ref root;
  std::vector<Ref> renderers;
  int sampledFrame = -2;
  bool visible = false;
};
struct Bound {
  Ref renderer, mesh, trackedMeshRef;
  std::string marker;
  std::map<std::string, int> indices;
  bool nativeEnabled = true;
  bool authorVisible = true;
  bool authorSuppressed = false;
  bool animationCompanion = false;
  bool animationVisible = false;
  bool tracksNativeEnabled = false;
  bool restoreNativeIntent = false;
  bool modelReady = false;
  bool bonesRegistered = false;
  int rendererKind = 0;
  Ref filter;
  uint64_t visibilityRevision = ~uint64_t(0);
  uint64_t visibilityCheckedRevision = ~uint64_t(0);
  uint64_t cachedSpecRevision = ~uint64_t(0);
  const RuntimeControls::Spec* cachedSpec = nullptr;
  const uint64_t* cachedPkgStateRev = nullptr;
  uint64_t cachedPkgStateRevCtrlRev = ~uint64_t(0);
  bool shapeCompatible = true;
  std::shared_ptr<ModelVisibility> modelVisibility;
  struct MaterialSwitch {
    SwitchMaterialLease displayed, requested, outgoingMaterial;
    MaterialSwitchOwner owner;
    Ref original, outgoingRenderer, outgoingFallback;
    std::string selectedPart, displayedPart, outgoingPart, material;
    std::shared_ptr<const RuntimeControls::DissolveProfiles> profiles;
    uint64_t revision = ~uint64_t(0);
    uint64_t controlsRevision = 0;
    bool waiting = false;
    bool slotBlocked = false, slotChanged = false, deferredForInactive = false;
    ULONGLONG failedAt = 0;
  };
  std::shared_ptr<MaterialSwitch> materialSwitch;
  struct LazyMaterial {
    MaterialSwitchOwner owner;
    SwitchMaterialLease requested, displayed;
    Ref original;
    std::string material;
    std::shared_ptr<const RuntimeControls::DissolveProfiles> pendingProfiles;
    uint64_t pendingControlsRevision = 0;
    uint64_t failedStateRev = ~uint64_t(0);
    uint64_t failedControlsRev = ~uint64_t(0);
    bool pendingTarget = false, settled = false, prevWantVisible = false;
    bool scoped = false, waiting = false, slotChanged = false, holdingForSibling = false, deferredForInactive = false;
    Ref bindingSource;
    bool bindingPending = false;
    ULONGLONG bindingRetryAt = 0;
    ULONGLONG failedAt = 0;
  };
  std::shared_ptr<LazyMaterial> lazyMaterial;
};
struct Api {
  void *main = nullptr, *alive = nullptr, *name = nullptr, *mesh = nullptr, *vertices = nullptr;
  void *normals = nullptr, *tangents = nullptr, *readable = nullptr, *vertexCount = nullptr;
  void *shapeCount = nullptr, *shapeName = nullptr, *frameCount = nullptr, *frameWeight = nullptr, *frameVertices = nullptr;
  void *getWeight = nullptr, *setWeight = nullptr, *instantiate = nullptr, *clear = nullptr;
  void *setChannel = nullptr, *recalculateBounds = nullptr, *destroy = nullptr;
  void *frame = nullptr, *elapsed = nullptr;
  void *getEnabled = nullptr, *getShadowCastingMode = nullptr, *modelRenderers = nullptr, *rendererType = nullptr;
  int (*getShadowCastingModeIcall)(void*) = nullptr;
  void* vec3Class = nullptr;
  void (*clearIcall)(void*) = nullptr;
  void *bindPoses = nullptr, *boneWeights = nullptr, *indices = nullptr;
  void *bones = nullptr, *rootBone = nullptr, *transform = nullptr;
  void *localToWorld = nullptr, *worldToLocal = nullptr, *skinningRoot = nullptr;
  void* transformClass = nullptr;
  void *attributeCount = nullptr, *attributeDescriptor = nullptr, *bonesPerVertex = nullptr, *filterMesh = nullptr;
  void *getComponent = nullptr, *filterType = nullptr;
  void *rendererGameObject = nullptr;
  void *activeInHierarchy = nullptr, *forceRenderingOff = nullptr, *rendererVisible = nullptr;
  bool (*rendererVisibleIcall)(void*) = nullptr;
  void* cachedPtrField = nullptr;
  size_t cachedPtrOffset = 0;
  void* skinnedMeshClass = nullptr;
  void* meshRendererClass = nullptr;
  int (*frameIcall)() = nullptr;
  float (*elapsedIcall)() = nullptr;
  float (*getWeightIcall)(void*, int) = nullptr;
  void (*setWeightIcall)(void*, int, float) = nullptr;
  unsigned char (*activeInHierarchyIcall)(void*) = nullptr;
  void (*localToWorldIcall)(void*, ::Matrix4x4*) = nullptr;
  void (*worldToLocalIcall)(void*, ::Matrix4x4*) = nullptr;
};
#define EIEM_RUNTIME_SHAPES_TYPES_DEFINED 1

extern MaterialSwitchOwner (*materialSwitchOwner)(uint64_t);
extern RequestSwitchMaterial requestSwitchMaterial;
extern IsSwitchMaterialWarmFn isSwitchMaterialWarm;
extern Api api;
extern std::unordered_map<void*, Bound> bound;
extern std::atomic<bool> enabled;
extern std::atomic<unsigned> boundCount;
extern std::atomic<uint64_t> boundRevision;
extern bool registrationPaused;
using InitFn = void (*)(void*, void*, void*, void*, bool, void*);
extern InitFn originalInit;
extern int lastFrame;
extern unsigned packageGeneration, checkedGeneration;
extern uint64_t companionVisibilityRevision;

void* Call(void* method, void* self = nullptr, void** arguments = nullptr);
template <class T> inline T Scalar(void* method, void* self = nullptr, void** arguments = nullptr) {
  auto boxed = Call(method, self, arguments);
  T result{};
  Require(boxed && CopyRaw(il2cpp_object_unbox(boxed), &result, sizeof(result)), "runtime shape scalar result");
  return result;
}
template <class T> inline std::vector<T> Array(void* object, size_t expected) {
  size_t length = 0;
  Require(ArrayLength(object, &length) && length == expected, "runtime shape array size");
  std::vector<T> result(length);
  Require(!length || CopyRaw(reinterpret_cast<char*>(object) + 32, result.data(), length * sizeof(T)),
          "runtime shape array data");
  return result;
}
bool Main();
bool Alive(void* object);
bool ActiveInHierarchy(void* go);

bool ActualEnabled(void* renderer);
bool AllowsVisibility(const Bound& binding, void* renderer = nullptr);
int RendererKind(void* renderer);
void* SourceMesh(void* renderer);
void* BindingMesh(void* renderer, void* attached);
bool IsCaptureScopeActive() noexcept;
bool IsVisibilityRuntimeEnabled() noexcept;
const RuntimeControls::Spec* Match(void* renderer, void* mesh, uint64_t* materialScope = nullptr,
                                   void** outgoingRenderer = nullptr, bool* isOutgoing = nullptr,
                                   bool* isLazyMaterial = nullptr);
const RuntimeControls::Spec* Match(void* mesh);
size_t RegisterModel(void* root);
void RetireRenderer(void* renderer, bool keepRetiredVisIntent = true);
bool WriteVisibility(void* renderer, Bound& binding);
float ReadBlendShapeWeight(void* renderer, int index);
void WriteBlendShapeWeight(void* renderer, int index, float target);
int CurrentFrame();
void EnsureFrameUpdated() noexcept;
void PruneCached(void* protectMesh = nullptr);
void SweepDeadRuntimeState() noexcept;
void TelemetryCounts(size_t& outCached, size_t& outGroups, size_t& outLiveSnapshots) noexcept;
void InstallOptional(void** assemblies, size_t count);
void Arm();
}  // namespace RuntimeShapes

namespace RuntimeMaterials {
using ReleaseScope = RendererCompositor::CrossTuReleaseScope;
extern bool enabled;
size_t BoundCount() noexcept;
size_t DissolveTextureCount() noexcept;
void Install(void** assemblies, size_t count);
void Forget(void* renderer);
void Suspend(void* renderer);
void Frame();
}

namespace RuntimeCharacterSurface {
void Install(void** assemblies, size_t count) noexcept;
void OwnerReleasing(void* root) noexcept;
void OverlayRenderersReleasing(const std::unordered_set<void*>& renderers) noexcept;
void RestoreAllOutputs() noexcept;
void* ResolveHelperEntity(void* hlp);
bool IsAllowedCharacterOrNpcHelper(void* hlp) noexcept;
bool IsWeatherSurfaceRenderer(void* renderer) noexcept;
bool ReadNativePerDraw(void* sourceRenderer, std::array<uint32_t, 4>& outNative) noexcept;
bool SyncNativePerDraw(void* targetRenderer, const std::array<uint32_t, 4>& nativeValue,
                       bool fullInit) noexcept;
double ReadGameStateQuery(EiemRendererQuery::GameStateKind kind) noexcept;
}

namespace RuntimeAudio {
void InstallOptional(void** assemblies, size_t count) noexcept;
void YieldToGame() noexcept;
void TriggerAudio(const std::string& pkgId, const std::string& targetId,
                  float volMult = 1.f, float pitchMult = 1.f,
                  const std::array<float, 3>* worldPos = nullptr) noexcept;
void StopAudioTarget(const std::string& pkgId, const std::string& targetId,
                     float fadeOutSec = -1.f) noexcept;
void StopAudioChannel(const std::string& channel, float fadeOutSec = 0.f) noexcept;
void StartEffectLoop(uint64_t effectKey, const std::string& pkgId, const std::string& targetId,
                     const std::array<float, 3>* worldPos = nullptr) noexcept;
void UpdateEffectLoopPos(uint64_t effectKey, const std::array<float, 3>& worldPos) noexcept;
void StopEffectLoop(uint64_t effectKey) noexcept;
}

namespace RuntimeCamera {
void InstallOptional(void** assemblies, size_t count) noexcept;
void YieldToGame() noexcept;
bool IsLeasingCamera() noexcept;
bool ResolveAnchor(EiemAnim::AnimSessionId sessionId, const std::string& packageId,
                   const std::string& space, float heightRef,
                   std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                   float& outHeightScale, const std::string& preferredStage = {}) noexcept;
}

namespace EntryCameraFade {
void InstallOptional(void** assemblies, size_t count);
void Report();
}

namespace EntryForceLod {
void* ResolveForceSetLod(void* klass);
void SetStageNpcLod(void* method, void* obj, bool acquire);
void NpcStarting(void* avatar, void* crowd) noexcept;
void ResetNpc(void* avatar, void* crowd, void* method, void (*original)(void*, void*));
void InstallOptional(void** assemblies, size_t count) noexcept;
bool Tick(EiemForceLod::Channel& channel, bool stopping, bool modsHidden) noexcept;
void Report() noexcept;
}

namespace RuntimeStory {
void Install(void** assemblies, size_t count);
uint64_t ActorRevision() noexcept;
void CollectLiveStoryAnimators(std::vector<void*>& out) noexcept;
bool TryCachedWorldPresent(bool& outPresent) noexcept;
}

namespace RuntimeAnimations {
void Frame(double elapsed, int frame, bool focused);
}

namespace RuntimePerf {
bool IsSampling() noexcept;
bool IsAbTestRunning() noexcept;
void ResetIfActive() noexcept;
void BeginFrame(int frame, int64_t nowQpc, int64_t freq) noexcept;
void AddBucketTicks(EiemPerf::Bucket bucket, int64_t ticks) noexcept;
void EndFrame(int frame, int64_t nowQpc, bool modsHidden, bool inLoading, bool videoCg) noexcept;
void RecordDemandLoad(uint64_t bundleHash, const std::string& modsSummary, double prepareMs,
                      size_t openedHeaders, size_t preparedInputs, size_t materials,
                      double headerReadMs = 0.0, double materialBuildMs = 0.0,
                      double texturePrepMs = 0.0) noexcept;
void HandleCommand(EiemControlPanel::Action action) noexcept;
void PollSystemMemoryOffMainThread(bool force = false) noexcept;
}  // namespace RuntimePerf

}  // namespace Entry

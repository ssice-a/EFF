#pragma once
// Cross-TU contract for TU7 (src/eff_runtime_animation.cpp).
// Exposes PhysicsRuntime, RuntimeBones, GameAnimationCloth, GameFaceAnimation,
// RuntimeGameBones, DisplayPose, AnimPipeline, RuntimeGlobalCloth, RuntimeGlobalBonePoses.
#include "entry_core_context.h"
#include "eiem_author_bone_animation.h"
#include "eiem_animation_samples.h"

namespace Entry {
namespace RuntimeControls { struct Spec; }

namespace PhysicsRuntime {
void Install(void** assemblies, size_t count);
void ClearStageLocks() noexcept;
void SetHasModPhysicsGroups(bool value) noexcept;
void RegisterAuthoredComponent(void* component) noexcept;
void UnregisterAuthoredComponent(void* component) noexcept;
void RegisterGlobalClothComponent(void* component) noexcept;
void UnregisterGlobalClothComponent(void* component) noexcept;
void PruneExpired() noexcept;
}

namespace RuntimeBones {
struct Methods {
  void *parent = nullptr, *position = nullptr, *rotation = nullptr, *scale = nullptr;
  void *getRotation = nullptr;
  void *getPosition = nullptr, *getScale = nullptr;
  void (*setLocalPosIcall)(void*, const float*) = nullptr;
  void (*setLocalRotIcall)(void*, const float*) = nullptr;
  void (*setLocalScaleIcall)(void*, const float*) = nullptr;
  void (*setLocalPosRotIcall)(void*, const float*, const float*) = nullptr;
  void (*getLocalPosIcall)(void*, float*) = nullptr;
  void (*getLocalRotIcall)(void*, float*) = nullptr;
  void (*getLocalScaleIcall)(void*, float*) = nullptr;
  void (*getWorldPosIcall)(void*, float*) = nullptr;
  void (*setWorldPosIcall)(void*, const float*) = nullptr;
  void (*getWorldRotIcall)(void*, float*) = nullptr;
  void (*setWorldRotIcall)(void*, const float*) = nullptr;
  void (*setWorldPosRotIcall)(void*, const float*, const float*) = nullptr;
  void* (*getParentIcall)(void*) = nullptr;
};
#define EIEM_RUNTIME_BONES_METHODS_DEFINED 1
extern Methods methods;
void BindMethods();
bool OwnsTransformFast(void* transform) noexcept;
bool HasBone(void* transform) noexcept;
bool HasAnyBones() noexcept;
void* ReadParent(void* transform, void* fallbackMethod = nullptr);
std::array<float, 3> ReadLocalScale(void* transform, void* fallbackMethod = nullptr);
std::array<float, 3> ReadWorldPos(void* transform, void* fallbackMethod);
EiemAuthorBoneAnimation::Rotation ReadWorldRot(void* transform, void* fallbackMethod);
void Write(void* transform, const EiemAuthorBoneAnimation::TransformSample& sample);
void WriteLocalPosRot(void* transform, const float* pos, const float* rot);
void WriteLocalPosRot(void* transform, const EiemAuthorBoneAnimation::TransformSample& sample);
void WriteRotation(void* transform, EiemAuthorBoneAnimation::Rotation rotation);
void WriteWorldPosRot(void* transform, const std::array<float, 3>& pos,
                      const EiemAuthorBoneAnimation::Rotation& rot, void* fbPos, void* fbRot);
void WriteWorldRot(void* transform, const EiemAuthorBoneAnimation::Rotation& rot, void* fbRot);
void Register(void* renderer, const RuntimeControls::Spec& spec);
void Forget(void* renderer) noexcept;
void RefreshControls(const std::set<std::string>& packages);
void ApplyBonePoses(int frame, bool postPass = false) noexcept;
void Frame();
void FrameRetargets(bool postPass = false);
}  // namespace RuntimeBones

namespace GameAnimationCloth {
enum class Backend { Beyond, Magica };
struct Weights { float simulate, blend; };
struct StageOverride {
  Weights weights{1.f, 1.f};
  int32_t lodThreshold = 0;
  int32_t abilityLodThreshold = 0;
  uint8_t resetWhenWeightLow = 0;
  bool hasLod = false;
  bool hasAbilityLod = false;
  bool hasResetLow = false;
  bool lockedWeight = false;
  bool runningSynced = false;
  bool buildRetried = false;
  bool rebuiltForNormal = false;
  int notRunningFrames = 0;
  int verifyCountdown = 0;
  int propCheckCountdown = 0;
  UnityApi::Ref cachedProcess;
  int32_t cachedTeamId = -1;
};
struct Chain {
  UnityApi::Ref component;
  std::vector<UnityApi::Ref> roots, ignored;
  std::optional<Weights> restore;
  bool eligible = false;
  bool authored = false;
  bool affected = false;
  bool isGlobalCloth = false;
  Backend backend = Backend::Beyond;
  std::vector<UnityApi::Ref> moving;
  std::optional<StageOverride> stageOverride;
};
struct ChainDiag {
  bool running = false;
  bool processEnabled = true;
  bool behaviourEnabled = true;
  bool camCulled = false;
  bool lodCulled = false;
  bool distCulled = false;
  bool skipWrite = false;
  bool hasTeamData = false;
  int32_t updateMode = -1;
  float simulate = 1.f;
  float blend = 1.f;
  float tdSimulate = -1.f;
  float tdLodFade = -1.f;
  float tdBlend = -1.f;
  uint64_t tdFlag = 0;
};
struct StandInConfigResult {
  size_t total = 0;
  size_t vanilla = 0;
  size_t modeChanged = 0;
  size_t cullChanged = 0;
  size_t lodChanged = 0;
  size_t rebuilt = 0;
  size_t runningAlready = 0;
};
struct Input {
  UnityApi::Ref transform;
  EiemAuthorBoneAnimation::TransformSample pose;
};
struct Projection {
  std::vector<Input> inputs;
  std::map<void*, EiemAuthorBoneAnimation::TransformSample> outputs;
  std::unordered_set<void*> writtenOutputs;
  std::map<void*, EiemAuthorBoneAnimation::TransformSample> segmentInputs;
  struct WeightOverride { UnityApi::Ref component; Weights weights; Backend backend; };
  std::vector<WeightOverride> weights;
  void* array = nullptr;
  bool reading = false, writing = false, failed = false;
  bool wrote = false;
  Backend backend = Backend::Beyond;
  void* magicaManager = nullptr;
  void CompleteMagicaJobs() const;
  ~Projection();
};
#define EIEM_GAME_ANIMATION_CLOTH_TYPES_DEFINED 1

using FindAnimator = std::function<bool(void*)>;
extern bool (*needSpawnWriteSample)() noexcept;
extern void (*onSpawnWriteSample)() noexcept;
std::vector<Chain> Collect(void* owner, void* ownerTransform, const FindAnimator& findAnimator, bool nativeMagica = false);
bool MayMove(const Chain& chain, void* bone);
bool IsClothRoot(const Chain& chain, void* bone, bool includeMagica = false);
bool ReadsPose(const Chain& chain, void* bone);
bool IsGlobalClothComponent(void* component) noexcept;
void ApplyStageOverride(Chain& chain, bool isSpawned, int32_t targetUpdateMode = 0);
void Restore(const UnityApi::Ref& reference, Weights previous, Backend backend = Backend::Beyond);
void Restore(Chain& chain);
bool Running(const Chain& chain);
ChainDiag InspectChain(const Chain& chain) noexcept;
void RestoreStageOverride(Chain& chain) noexcept;
StandInConfigResult ConfigureStandInCloth(void* owner, bool enableCloth = true, int32_t targetUpdateMode = 0) noexcept;
int32_t UnscaledUpdateMode() noexcept;
bool CanProject();
void RecordMagicaManager(void* mgr) noexcept;
void CompleteMagicaMasterJob() noexcept;
}  // namespace GameAnimationCloth

namespace GameFaceAnimation {
struct DynamicDirectFacePose;
// Opaque handle so TU8 Stage slots hold direct face state without parsing the 1,500-line face solver.
struct DirectFacePoseBox {
  std::shared_ptr<DynamicDirectFacePose> impl;
  void Clear() noexcept;
  bool HasDirty() const noexcept;
  void Restore(void* core) noexcept;
};
#define EIEM_DIRECT_FACE_BOX_DEFINED 1
}

namespace RuntimeGameBones {
struct Api {
  UnityApi::Ref animatorType, ikType, skinType;
  void *parentComponent = nullptr, *componentTransform = nullptr, *active = nullptr;
  void *initialized = nullptr, *layers = nullptr, *state = nullptr, *next = nullptr, *transition = nullptr, *inTransition = nullptr;
  void *hash = nullptr, *phase = nullptr, *loop = nullptr, *transitionPhase = nullptr;
  void *position = nullptr, *rotation = nullptr, *scale = nullptr, *worldPosition = nullptr, *lossyScale = nullptr;
  void *animatorEnabled = nullptr, *setAnimatorEnabled = nullptr;
  void *keepAnimatorState = nullptr, *setKeepAnimatorState = nullptr;
  void *updateWhenOffscreen = nullptr, *setUpdateWhenOffscreen = nullptr;
  void *localComponents = nullptr;
  bool includeInactive = false;
};
#define EIEM_RUNTIME_GAME_BONES_API_DEFINED 1
extern Api api;
using Dispatch = void (*)(void*, void*);
extern Dispatch originalMagicaCloth;

namespace DisplayPose {
struct Api {
  void *transformClass = nullptr, *setArrayItem = nullptr, *cloneArray = nullptr;
  void *culling = nullptr, *setCulling = nullptr, *setActive = nullptr;
  void *getLocalPos = nullptr, *getLocalRot = nullptr, *getLocalScale = nullptr;
  void *hasTransformHierarchy = nullptr, *deoptimizeHierarchy = nullptr;
  void (*setTransformHierarchyInternalIcall)(void*, unsigned char) = nullptr;
  void (*setOptimizedAvatarDataSetIcall)(void*, unsigned char) = nullptr;
};
enum RootSlot { RootBone, SkinningRoot, RootCount };
struct Palette {
  struct Weight { float native, applied; };
  struct Root { UnityApi::Ref native, display; bool installed = false; };
  UnityApi::Ref renderer, native, display, mesh;
  bool installed = false;
  std::map<int, Weight> weights;
  std::array<Root, RootCount> roots;
  bool dirty = false;
};
struct Node { UnityApi::Ref source, display; };
struct Binding {
  UnityApi::Ref animator, animatorRoot, root;
  std::map<void*, Node> nodes;
  std::map<void*, Palette> palettes;
  std::optional<int> previousCulling;
  bool published = false;
  mutable int verifiedFrame = -2;
  mutable bool verifiedResult = false;
  mutable std::vector<void*> liveDrivenSources;
  mutable uint64_t liveDrivenRev = ~uint64_t(0);
  mutable std::vector<void*> passiveAuthorSources;
  mutable uint64_t passiveAuthorRev = ~uint64_t(0);
  ~Binding();
  Binding() = default;
  Binding(const Binding&) = delete;
  Binding& operator=(const Binding&) = delete;
  void Reset() noexcept;
  void Publish();
  bool IsPublished() const noexcept;
  bool ReadyOrPrepared() const;
  bool Current() const;
  void* Target(void* source) const;
  void SetShape(void* renderer, int index, float value);
  void* CopyBranch(void* source, void* animatorRoot, void* displayRoot,
                   const std::function<EiemAuthorBoneAnimation::TransformSample(void*)>& readPose);
  void Prepare(void* ownerAnimator, void* ownerAnimatorRoot, const std::vector<void*>& renderers,
               const std::function<EiemAuthorBoneAnimation::TransformSample(void*)>& readPose);
  void CopyUnkeyed(const std::set<void*>& keyed,
                   const std::function<EiemAuthorBoneAnimation::TransformSample(void*)>& readPose);
};
#define EIEM_DISPLAY_POSE_TYPES_DEFINED 1
extern Api api;
extern bool enabled;
uint64_t TopologyRevision() noexcept;
void* InstalledNativeBones(void* renderer) noexcept;
void* InstalledNativeRootBone(void* renderer) noexcept;
void* ActiveTarget(void* source) noexcept;
void* EnsureBoneForSource(void* source) noexcept;
bool EnsureDeoptimizedHierarchy(void* rootGo, void* animator) noexcept;
}  // namespace DisplayPose

namespace PreviewFace {
std::string CharacterName(const std::string& path);
}
namespace PreviewAnimationEffects {
void ClearEffectsForRoot(void* rootGo) noexcept;
}
namespace NativeSpecialIdle {
void ForceStopForAnimator(void* rootGo, void* animator) noexcept;
}

void Install(void** assemblies, size_t count);
bool HasAnyRigs() noexcept;
bool HasAnyCustomAnimated() noexcept;
void RegisterSkin(void* renderer) noexcept;
void RegisterAnchors(void* renderer, void* mesh);
bool OwnsShape(void* renderer, int index, bool sourceOnly = false);
bool RetainsShapeControl(void* renderer,void* mesh,int index,const std::string& package,const std::string& variable);
void SyncRigProfiles() noexcept;
void OnControlsSwapped() noexcept;
void Tail() noexcept;
void YieldToGame() noexcept;
void OwnerReleasing(void* root) noexcept;
void ReleaseDisplayForAnimator(void* animator) noexcept;
EiemAuthorBoneAnimation::TransformSample ReadPose(void* transform);
void* SkinAnimator(void* renderer);
std::string CharacterFromObjectName(std::string_view raw);
void RecordBodyType(std::string_view code, std::string_view bodyType) noexcept;
std::string ResolveBodyType(std::string_view code) noexcept;
EiemRigProfile::Metrics MeasureTransformHierarchy(void* rootTr, const std::string& code,
                                                  const std::string& authorId) noexcept;
EiemRigProfile::Metrics MeasureFromLeafBones(void* rootTr,
                                             const std::map<std::string, UnityApi::Ref>& leafBones,
                                             const std::string& code,
                                             const std::string& authorId) noexcept;
bool ApplyClipFaceDirectBox(GameFaceAnimation::DirectFacePoseBox& facePose,
                            UnityApi::Ref& faceAvatar, std::string& faceCode,
                            const std::string& charCode,
                            const std::map<std::string, UnityApi::Ref>& exactBones,
                            void (*collectExcluded)(void* ctx, std::set<void*>& out), void* ctx,
                            const EiemDirectory::ShapeAnimation& clip,
                            const EiemAnimationSamples::Data* data,
                            double phase, int frame,
                            const char* logPrefix, const std::string& logMod, const std::string& logSlot);
bool ResolveCameraAnchorRig(const std::string& packageId, float heightRef,
                            void* componentTransformFn, void* getPositionFn, void* getRotationFn,
                            std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                            float& outHeightScale);
}  // namespace RuntimeGameBones

namespace AnimPipeline {
enum class ActorRole : uint8_t {
  SingleActorLive,
  StageReplaceLive,
  StageSpawnedStandIn,
  AuthorProp,
};
struct DisplayActorConfig {
  ActorRole role = ActorRole::SingleActorLive;
  bool usesDisplayPose = true;
  bool replaceBody = true;
  bool stageActive = false;
  bool forceOffscreen = true;
  bool applyStageClothOverride = false;
  bool holdBeyondExternally = true;
  bool clothEnabled = true;
};
struct SavedSkinBounds {
  UnityApi::Ref renderer;
  bool origOffscreen = false;
  bool touchedOffscreen = false;
  bool hasOrigBounds = false;
  std::array<float, 6> origBounds{};
};
struct DisplayBindResult {
  std::unique_ptr<RuntimeGameBones::DisplayPose::Binding> display;
  std::vector<SavedSkinBounds> savedOffscreen;
  size_t bindPoseHits = 0;
};
struct ClothBindingStats {
  size_t beyondTotal = 0;
  size_t beyondVanilla = 0;
  size_t beyondEligible = 0;
  size_t beyondRunning = 0;
  size_t magicaTotal = 0;
};
struct FaceCallback {
  void (*fn)(void*) = nullptr;
  void* ctx = nullptr;
  void Invoke() const { if (fn) fn(ctx); }
};
#define EIEM_ANIM_PIPELINE_TYPES_DEFINED 1

namespace ActorBinder {
bool IsOwnedByHigherPriority(void* animator, ActorRole requester) noexcept;
void RestoreOffscreenRenderers(std::vector<SavedSkinBounds>& savedOffscreen) noexcept;
DisplayBindResult PrepareDisplay(
    void* rootGo, void* animator, const DisplayActorConfig& cfg,
    void* faceCore = nullptr,
    const std::map<void*, const EiemAuthorBoneAnimation::TransformSample*>* extraRestPoses = nullptr);
void ReleaseDisplay(
    std::unique_ptr<RuntimeGameBones::DisplayPose::Binding>& display,
    std::vector<SavedSkinBounds>& savedOffscreen,
    std::vector<GameAnimationCloth::Chain>& cloth,
    void* boundRootPtr, bool restoreCloth = true) noexcept;
}
namespace CanonicalPosePipeline {
ClothBindingStats SyncDisplayClothBinding(
    void* rootGo, void* animator,
    const RuntimeGameBones::DisplayPose::Binding& display,
    const DisplayActorConfig& cfg,
    const std::set<void*>& effectiveKeyedSources,
    std::vector<GameAnimationCloth::Chain>& cloth,
    bool& clothBound,
    std::set<void*>& lastKeyedSources,
    std::map<void*, std::vector<size_t>>& displayClothBones,
    std::map<void*, std::vector<size_t>>& displayClothOutputs,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& displaySolved,
    bool forceRebind = false);
void CaptureClothInputSnapshot(
    const RuntimeGameBones::DisplayPose::Binding& display,
    void* animator,
    const std::set<void*>& effectiveKeyedSources,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& lastSourcePoses);
bool FinishDisplayPoseFrame(
    void* rootGo, void* animator,
    RuntimeGameBones::DisplayPose::Binding& display,
    const DisplayActorConfig& cfg,
    std::set<void*>& keyedSources,
    std::vector<GameAnimationCloth::Chain>& cloth,
    bool& clothBound,
    std::set<void*>& lastKeyedSources,
    std::map<void*, std::vector<size_t>>& displayClothBones,
    std::map<void*, std::vector<size_t>>& displayClothOutputs,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& lastSourcePoses,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& displaySolved,
    FaceCallback applyFace = {},
    ClothBindingStats* outClothStats = nullptr,
    bool forceClothRebind = false);
void PrepareDisplayClothProjection(
    void* animator,
    const RuntimeGameBones::DisplayPose::Binding* display,
    const DisplayActorConfig& cfg,
    std::vector<GameAnimationCloth::Chain>& cloth,
    const std::map<void*, std::vector<size_t>>& displayClothBones,
    const std::map<void*, std::vector<size_t>>& displayClothOutputs,
    const std::map<void*, EiemAuthorBoneAnimation::TransformSample>& lastSourcePoses,
    GameAnimationCloth::Projection& next,
    std::optional<bool>& project,
    std::set<void*>& alreadyProjected);
size_t PublishDisplayClothOutputs(
    void* rootGo,
    const RuntimeGameBones::DisplayPose::Binding* display,
    bool writeToDisplay,
    const DisplayActorConfig& cfg,
    const GameAnimationCloth::Projection& finished,
    std::map<void*, EiemAuthorBoneAnimation::TransformSample>& displaySolved,
    const std::map<void*, std::vector<size_t>>& displayClothBones,
    const std::map<void*, std::vector<size_t>>& displayClothOutputs);
}
}  // namespace AnimPipeline

namespace RuntimeGlobalCloth {
enum class OwnerKind { Helper, Standalone, Performance, World, Preview, Timeline };
struct ModelSource {
  UnityApi::Ref root, owner;
  std::string path;
  OwnerKind kind = OwnerKind::Standalone;
};
#define EIEM_GLOBAL_CLOTH_TYPES_DEFINED 1
extern std::map<void*, ModelSource> performance;
void Bind(void** assemblies, size_t count) noexcept;
void OwnerReleasing(void* rootGo) noexcept;
void PruneDeadState() noexcept;
void Frame() noexcept;
void CompleteMasterJob() noexcept;
void SetTimelineActors(std::map<void*, UnityApi::Ref> next);
bool IsDrivenBone(void* bone) noexcept;
void TelemetryCounts(size_t& outRoots, size_t& outBindings) noexcept;
bool StripFixedRootWriteFlagsForComponent(void* component, const char* tag, int32_t* ioLastStrippedTeam = nullptr) noexcept;
void RunMagicaWithPreviewGuard(void* manager, void* info, void (*update)(void*, void*)) noexcept;
}

namespace RuntimeGlobalBonePoses {
struct PreScannedBone {
  void* tr = nullptr;
  void* parentTr = nullptr;
  std::string fullLower;
  std::string leafLower;
};
#define EIEM_GLOBAL_BONE_POSE_TYPES_DEFINED 1
void Bind(void** assemblies, size_t count) noexcept;
void OwnerReleasing(void* rootGo) noexcept;
void PruneDeadRoots() noexcept;
void RestoreAll() noexcept;
void Apply(int frame, bool postPose = false, bool isMagica = false) noexcept;
void NotifySpawnedRoot(void* rootGo, const std::string& rawCode,
                       const std::vector<PreScannedBone>* preScanned = nullptr,
                       const std::map<void*, EiemAuthorBoneAnimation::TransformSample>* preRestPoses = nullptr) noexcept;
bool OwnsTransform(void* transform) noexcept;
void CollectRootBindLocalPoses(void* rootGo, std::map<void*, EiemAuthorBoneAnimation::TransformSample>& out) noexcept;
void ApplyToDisplay(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                    std::set<void*>& keyedSources, bool stageActive = true) noexcept;
bool IsDisplayDrivenChainRoot(void* rootGo, void* srcBone) noexcept;
void ClampDisplayPostCloth(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                           bool stageActive = true,
                           std::map<void*, EiemAuthorBoneAnimation::TransformSample>* displaySolved = nullptr) noexcept;
void ClearDisplayForRoot(void* rootGo) noexcept;
}

}  // namespace Entry

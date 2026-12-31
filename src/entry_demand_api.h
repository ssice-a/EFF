#pragma once
// Cross-TU contract for TU5 (src/eff_runtime_demand.cpp).
// Exposes demand-loading, NativeBundle, PrefabOwnerRegistry/FullResourceReload,
// EffectDebug, RuntimeAuthorTransforms, RuntimeAttachments and observations.
#include "entry_core_context.h"
#include "eiem_mesh_target_directory.h"
#include "eiem_demand_generation_diff.h"
#include "eiem_demand_native_assembly.h"

namespace Entry {
namespace RuntimeControls { struct Spec; }
namespace RuntimeShapes { struct SwitchMaterial; struct SwitchMaterialLease; }

namespace SkinningObservation {
void ArrayElementSize(void* array, int expected);
}

namespace CaptureObservation {
using FinishedFn = bool (*)(void*, void*);
extern FinishedFn originalFinished;
using FinishedObserver = void (*)(void*, bool);
extern FinishedObserver afterFinished;
void InstallOptional(void** assemblies, size_t count);
}

namespace ReloadObservation {
uint64_t Clock();
void Asset(void*, void*, void*, uint64_t);
void Frame(int);
bool ShareMaterialInit();
void Material(void*, void*, void*, void*, bool, void*);
}

namespace LoadingObservation {
bool Active();
bool NativeStringObserved();
void Submitted(void*, const std::string&, unsigned, bool, const std::string&);
void Completed(void*, void*, const char*);
void Asset(void*, void*, const char*, void*, int64_t, void*, uint64_t);
void Unloaded(void*);
void Frame(int);
}

namespace NativeBundle {
struct Api {
  void *load = nullptr, *done = nullptr, *bundle = nullptr, *assetLoad = nullptr;
  void *result = nullptr, *unload = nullptr;
  void *stream = nullptr, *streamAsync = nullptr, *byteClass = nullptr;
  void *streamClass = nullptr, *streamCtor = nullptr;
  void *nativeStreamClass = nullptr, *nativeStreamCtor = nullptr;
  using StreamFn = void* (*)(void*, uint32_t, uint32_t);
  using DoneFn = unsigned char (*)(void*);
  StreamFn streamIcall = nullptr, streamAsyncIcall = nullptr;
  DoneFn doneIcall = nullptr;
};
#define EIEM_NATIVE_BUNDLE_API_DEFINED 1
extern Api api;
extern std::atomic<bool> enabled;
extern bool viewCallbacksReady;
using UnloadAsyncFn = void* (*)(void*, bool);
using Handoff = std::function<bool(void* request, void* bundle)>;
extern UnloadAsyncFn originalUnloadAsync;
uint64_t Clock();
void* LoadView(const std::shared_ptr<const EiemInputSpanView::View>& view, uint32_t crc, bool asynchronous,
               std::function<void(void*)> completed = {}, std::string fileIdentity = {}, Handoff handoff = {});
void CompleteMemory(void* request, void* bundle, bool fromGetter = false);
void Unload(void* bundle, bool destroy);
void* UnloadAsync(void* bundle, bool destroy);
void Install(void** assemblies, size_t count);
}

namespace StartupDependencies {
extern std::atomic<bool> enabled;
bool IsProxyIdle(void* proxy) noexcept;
bool ProxyMatchesHash(void* proxy, uint64_t hash) noexcept;
bool RetireIdleProxy(void* proxy, bool unloadAllLoadedObjects = false);
void Install(void** assemblies, size_t count);
}

namespace FullResourceReload {
using UnityApi::Ref;
struct Lease {
  Ref pathHash, handle, source;
  bool done = false, disposed = false, shared = false, verified = false;
};
struct NativeEnum { uint64_t bits = 0; size_t width = 0; void* Data() { return &bits; } };
struct ObjectField { void* field = nullptr; bool isStatic = false; };
struct Api {
  void *pathClass = nullptr, *handleClass = nullptr, *toPath = nullptr, *load = nullptr, *done = nullptr,
       *error = nullptr, *get = nullptr, *dispose = nullptr, *handlePath = nullptr, *assetSync = nullptr;
  NativeEnum rootCategory, priority;
  void *prefabType = nullptr, *rendererType = nullptr;
  void *components = nullptr, *materials = nullptr, *texture = nullptr, *textureIds = nullptr,
       *textureById = nullptr, *shader = nullptr, *width = nullptr, *height = nullptr, *mips = nullptr;
  void *shaderSupported = nullptr, *materialPassCount = nullptr, *materialKeywords = nullptr;
  void *getModel = nullptr, *getPath = nullptr, *modelCom = nullptr, *modelEntity = nullptr,
       *delegateTarget = nullptr, *released = nullptr, *entityIsHide = nullptr;
  void *compIsPaused = nullptr, *compIsHidden = nullptr;
  void *entityNpcCrowd = nullptr, *npcCrowdId = nullptr, *npcCrowdAvatarField = nullptr;
  void *npcCrowdOnRelease = nullptr, *npcCrowdOnPreInit = nullptr, *npcCrowdInitSelf = nullptr;
  void *npcAvatarGetModel = nullptr, *npcAvatarStart = nullptr;
  void *gameInstancePlayer = nullptr;
  ObjectField npcProxyMgr, npcProxyPoolMgr;
  void *npcProxyGetByNpcId = nullptr, *npcProxySpaceShipActive = nullptr, *npcProxySpaceShipDeactive = nullptr;
  void *npcProxyIsSpaceShip = nullptr, *npcProxyGetEntity = nullptr, *npcProxyMaxPotField = nullptr;
  size_t npcNullableBoolSize = 0;
  void *npcProxyPoolRemove = nullptr;
  void *instance = nullptr, *discard = nullptr, *remove = nullptr, *loadModel = nullptr, *follow = nullptr;
  bool discardHasUnloadImmediately = false;
  ObjectField modelManager, effectManager, world, performManager;
  void* performExit = nullptr;
  void *animationCom = nullptr, *animationData = nullptr, *animationChange = nullptr,
       *animationAnimator = nullptr, *animationValid = nullptr;
  void *animationIdlePreload = nullptr, *animationDashPreload = nullptr;
  void *weaponCom = nullptr, *weaponUnload = nullptr, *weaponReload = nullptr,
       *weaponMounts = nullptr, *weaponValid = nullptr, *componentLookup = nullptr, *audioInvalidate = nullptr;
  void *instanceId = nullptr, *parent = nullptr, *isChild = nullptr, *goTransform = nullptr;
  void *helperInited = nullptr;
  void *cloneDone = nullptr, *cloneResults = nullptr;
  void *childCount = nullptr, *getChild = nullptr, *componentGo = nullptr, *directComponents = nullptr;
  void *partRelease = nullptr, *partLoad = nullptr, *partSetup = nullptr;
  void *uiLoad = nullptr, *uiAsyncLoad = nullptr, *uiUnload = nullptr, *uiCancel = nullptr, *uiDictionaryContains = nullptr,
       *uiCallbackInvoke = nullptr, *uiUntrackedGet = nullptr, *uiActiveHierarchy = nullptr;
  void *uiLuaInstance = nullptr, *uiLuaDo = nullptr, *uiLuaCall = nullptr, *uiArraySet = nullptr,
       *uiObjectClass = nullptr;
  void *uiLuaKey = nullptr, *uiLuaEncode = nullptr, *uiLuaDecode = nullptr, *uiLuaCodeEquals = nullptr;
  void *uiLuaExceptionMessage = nullptr;
  void *proxyAsset = nullptr, *proxyHash = nullptr, *proxyGet = nullptr, *proxyPath = nullptr,
       *proxyInfoClass = nullptr, *proxyInfo = nullptr, *proxyAssetPath = nullptr,
       *proxyTryUnloadImmediately = nullptr, *proxyUnloaded = nullptr, *proxyGameObject = nullptr,
       *proxyWaitingUnload = nullptr, *pathHashField = nullptr;
  void *handleUntrackedField = nullptr, *handleUntrackedClass = nullptr, *untrackedAssetGet = nullptr;
  void *rawAssetUnloaded = nullptr, *rawAssetRefCount = nullptr;
  void *gameObjectClass = nullptr;
  void *componentParent = nullptr, *objectMonoEntityField = nullptr;
};
#define EIEM_FULL_RELOAD_API_DEFINED 1
extern Api api;
extern std::atomic<bool> configured, enabled, busy;
extern Ref prefabType, rendererType, characterAudioType, objectMonoType;
void* EntityFromComponentParent(void* comp) noexcept;

using PrefabOwnerRegistry::RawPrefab;
using PrefabOwnerRegistry::ControlledCloneOwner;
using PrefabOwnerRegistry::LivePart;
using PrefabOwnerRegistry::LiveHelperModel;
using PrefabOwnerRegistry::UIRequestKey;
using PrefabOwnerRegistry::LiveUIModel;
using PrefabOwnerRegistry::prefabProxiesByPath;
using PrefabOwnerRegistry::prefabProxySourcesByPath;
using PrefabOwnerRegistry::rawPrefabsByPath;
using PrefabOwnerRegistry::controlledPrefabSources;
using PrefabOwnerRegistry::pendingControlledClones;
using PrefabOwnerRegistry::controlledPrefabPaths;
using PrefabOwnerRegistry::pendingControlledClonePaths;
using PrefabOwnerRegistry::liveControlledClones;
using PrefabOwnerRegistry::liveMaterialClones;
using PrefabOwnerRegistry::pendingMaterialClones;
using PrefabOwnerRegistry::liveParts;
using PrefabOwnerRegistry::liveHelperModels;
using PrefabOwnerRegistry::liveUIModels;
using PrefabOwnerRegistry::pendingUIModels;
using PrefabOwnerRegistry::ownerRevision;
using PrefabOwnerRegistry::materialCloneRevision;
using PrefabOwnerRegistry::ForgetControlledClone;
using PrefabOwnerRegistry::PruneExpiredCaches;

inline std::string NormalizeAssetPath(std::string value) {
  std::replace(value.begin(), value.end(), '\\', '/');
  while (value.size() > 1 && value.front() == '/') value.erase(value.begin());
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return char(std::tolower(c)); });
  return value;
}
inline bool SameAssetPath(const std::string& a, const std::string& b) {
  return NormalizeAssetPath(a) == NormalizeAssetPath(b);
}

void* Call(void* method, void* self = nullptr, void** args = nullptr);
bool EnterSourceReadScope() noexcept;
void LeaveSourceReadScope(bool previous) noexcept;
struct SourceReadScope {
  bool previous;
  SourceReadScope() noexcept : previous(EnterSourceReadScope()) {}
  ~SourceReadScope() noexcept { LeaveSourceReadScope(previous); }
};
int Id(void* p);
void* Self(const Ref& value, void* expected);
Ref Path(const std::string& path);
Ref Type(void* klass);
void* Field(void* klass, const char* name, const char* expected, bool isStatic = false);
void* Method(void* klass, const char* name, std::initializer_list<const char*> args,
             const char* ret, bool isStatic);
std::vector<void*> ReferenceArray(void* array, size_t expected = SIZE_MAX);
std::vector<Ref> Components(void* root);
template <class Fn>
inline void ForEachRenderer(void* root, const Fn& fn) {
  if (!UnityApi::Alive(root) || !api.components || !rendererType.Get()) return;
  unsigned char inactive = 1;
  void* args[] = {rendererType.Get(), &inactive};
  auto array = Ref::Make(Call(api.components, root, args), false);
  for (auto item : ReferenceArray(array.Get()))
    if (UnityApi::Alive(item)) fn(item);
}
bool InheritsClass(void* klass, const char* ns, const char* name);
bool Inherits(void* object, const char* ns, const char* name);
bool RootContains(void* parentRoot, void* childRoot);
void* ReadBoundObject(const ObjectField& field, void* receiver);
ObjectField BindObjectField(void* klass, const char* name, const char* expected);
void* ReadManager(const ObjectField& field);
NativeEnum Enum(void* klass, const char* name);
void Dispose(Lease& lease);
const RuntimeControls::Spec* PrimaryRendererPart(void* owner, void* mesh, const std::string& meshName,
                                                 uint64_t* materialScope = nullptr, void** outgoingRenderer = nullptr,
                                                 bool* isLazyMaterial = nullptr);
void HelperReady(void* helper, bool hasModRenderers = false);
void ForgetHelperModels(void* root);
void ObservePrefabSource(void* source, const std::string& path = {}) noexcept;
void Install(void** assemblies, size_t count);
}  // namespace FullResourceReload

namespace DemandLoadingProbe {
struct Manifest;
struct InstalledGeneration {
  uint64_t serial = 0;
  uint64_t comparedWith = 0;
  bool legacyLuaPanels = false;
  std::map<std::string, std::shared_ptr<EiemDemandNativeAssembly::Author>> authors;
  std::vector<EiemMeshTargetDirectory::Target> declaredTargets;
  std::vector<EiemMeshTargetDirectory::Target> targets;
  std::shared_ptr<const std::vector<Package>> packages;
  std::shared_ptr<const std::vector<Package>> standalone;
  EiemDemandGenerationDiff::Snapshot snapshot;
  EiemCharacterMods::Choices appearanceChoices, appearance;
  std::set<std::string> disabledAppearanceMods;
  EiemDemandGenerationDiff::Delta delta;
  std::set<std::string> deltaBundles;
  std::map<EiemDirectory::Identity, std::set<std::string>> deltaRoutes;
  std::set<EiemDirectory::Identity> observedMeshTargets;
  std::set<std::string> dissolveShaders;
  std::set<EiemDirectory::Identity> restorationTargets;
};
#define EIEM_DEMAND_INSTALLED_GEN_DEFINED 1
extern std::atomic<bool> enabled;
extern std::atomic<bool> sharedInputsEnabled;
std::shared_ptr<const InstalledGeneration> CurrentInstalledGeneration();
uint64_t CurrentInstalledGenerationSerial() noexcept;
std::shared_ptr<const std::vector<Package>> StandalonePackages(const std::shared_ptr<const InstalledGeneration>&);
std::set<std::string> DisabledAppearanceMods(const std::shared_ptr<const InstalledGeneration>&);
void MaterialSwitchFrame() noexcept;
void Report(int frame) noexcept;
void Watchdog() noexcept;
void PumpSharedRetirements() noexcept;
void PruneRefreshedPrefabCachePaths(uint64_t currentGeneration,
                                    const std::unordered_set<uint64_t>* keepHashes = nullptr) noexcept;
void PruneDeadVersionedProxies() noexcept;
void PruneDeadState() noexcept;
bool HasObservedMeshTargets() noexcept;
bool IsProvenanceMissHash(uint64_t pathHash) noexcept;
bool HasActiveTargets() noexcept;
void FlushDeferredCaches(bool force = false) noexcept;
bool MayBeTrackedClearKey(uint64_t hash) noexcept;
void RecordObservedPrefab(uint64_t pathHash, uint64_t bundle, const std::string& path) noexcept;
bool ResolveTargetsForLogicalPathHashes(const std::vector<uint64_t>& pathHashes,
                                        std::set<EiemDirectory::Identity>& outTargets) noexcept;
bool SampleTextureStreamingMemory(uint64_t& curBytes, uint64_t& desiredBytes,
                                  uint64_t& targetBytes, uint64_t& nonStreamBytes,
                                  bool& hasNonStream, float& budgetMb,
                                  bool& streamingActive) noexcept;
EiemPerf::AuthorTelemetryStatus CollectAuthorTelemetry(
    const std::string& modId, EiemPerf::AuthorTelemetry& out,
    std::unordered_set<std::string>* seenInstalledTexKeys = nullptr,
    std::unordered_set<std::string>* seenActiveTexKeys = nullptr) noexcept;
}

namespace DemandGenerationReload {
bool RequestAppearance(const std::string& character, const std::string& mod, bool automatic);
bool RequestAllCharactersAppearance(bool disableAll);
void RequestComparisonVisibility(bool hidden) noexcept;
void Frame();
void FlushAppearance();
bool HasAppearanceRequest();
bool IsReloadInFlight() noexcept;
bool IsPathReloading(const std::string& path) noexcept;
}

namespace EffectDebug {
bool HasReplacements() noexcept;
void OwnerReleasing(void* root) noexcept;
void* SetParentMethod() noexcept;
void* RouteReplacement(const std::string&, void*) noexcept;
bool IsReplacementPrefab(void*) noexcept;
}

namespace RuntimeAuthorTransforms {
struct Api {
  void *go = nullptr, *ctor = nullptr, *add = nullptr, *sample = nullptr, *length = nullptr, *destroy = nullptr;
  void *setParent = nullptr, *setLocalPos = nullptr, *setLocalRot = nullptr, *setLocalScale = nullptr;
  UnityApi::Ref animator, clip;
};
#define EIEM_AUTHOR_TRANSFORMS_API_DEFINED 1
extern Api api;
void Bind();
void Destroy(const UnityApi::Ref& object);
std::pair<UnityApi::Ref, UnityApi::Ref> Create(const std::string& name, void* parent);
void Frame();
}

namespace RuntimeAttachments {
void CommitResourceGeneration(const std::shared_ptr<const DemandLoadingProbe::InstalledGeneration>&) noexcept;
void OwnerReleasing(void* root) noexcept;
void ModelReady(void* root);
void QueueOwnerReady(void* root);
bool NeedsAllHelpers() noexcept;
void Frame();
void CollectEffectBones(void* animatorRoot, std::vector<void*>& out) noexcept;
void SyncDisplayParents() noexcept;
}

namespace NativeAuthorResources {
inline void* InheritedMethod(void* klass, const char* name,
                             std::initializer_list<const char*> parameters, const char* returns) {
  for (auto current = klass; current; current = il2cpp_class_get_parent(current))
    if (auto method = Exact(current, name, parameters, returns, false)) return method;
  return nullptr;
}
inline void* LocalBoundsSetter(void* klass) {
  auto method = InheritedMethod(klass, "set_localBounds", {"UnityEngine.Bounds"}, "System.Void");
  return method ? method : InheritedMethod(klass, "set_localBounds_Injected", {"UnityEngine.Bounds&"}, "System.Void");
}
#define EIEM_NATIVE_AUTHOR_BOUNDS_DEFINED 1
}

}  // namespace Entry

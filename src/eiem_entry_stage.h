#pragma once
namespace Entry {

// Unified runtime for script_version=3 multi-actor staging:
//   - Stage 3: [Stage...] + [ActorSlot...] + squad:0..3 (SquadManager / liveParts fallback)
//              + standalone [ActorPrefab...] (author:<PrefabId>)
//   - Stage 4: Cross-body-type anti-clipping (slot.offset/yaw, [StageRule...] local bone
//              override/additive overlays, and runtime 2-Bone Analytic IK [Contact...])
//   - Stage 5: Cross-squad arbitrary game character stand-ins (game:<char_id>) loaded via
//              native ResourceManager.LoadAssetAsync so EFF DemandNativeAssembly automatically
//              applies each character's installed EFF skin/material/physics Mods!
#ifndef EIEM_GLOBAL_BONE_POSE_TYPES_DEFINED
namespace RuntimeGlobalBonePoses {
struct PreScannedBone {
  void* tr = nullptr;
  void* parentTr = nullptr;
  std::string fullLower;
  std::string leafLower;
};
bool OwnsTransform(void* tr) noexcept;
void ApplyToDisplay(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                    std::set<void*>& keyedSources, bool stageActive) noexcept;
void NotifySpawnedRoot(void* rootGo, const std::string& rawCode,
                       const std::vector<PreScannedBone>* preScanned = nullptr,
                       const std::map<void*, EiemAuthorBoneAnimation::TransformSample>* preRestPoses = nullptr) noexcept;
void CollectRootBindLocalPoses(void* rootGo,
                               std::map<void*, EiemAuthorBoneAnimation::TransformSample>& out) noexcept;
void ClearDisplayForRoot(void* rootGo) noexcept;
}
#endif
namespace RuntimeStory {
void CollectLiveStoryAnimators(std::vector<void*>& out) noexcept;
uint64_t ActorRevision() noexcept;
bool TryCachedWorldPresent(bool& outPresent) noexcept;
}
namespace RuntimeCamera {
bool IsLeasingCamera() noexcept;
}
namespace RuntimeCharacterSurface {
bool IsWeatherSurfaceRenderer(void* renderer) noexcept;
bool ReadNativePerDraw(void* sourceRenderer, std::array<uint32_t, 4>& outNative) noexcept;
bool SyncNativePerDraw(void* targetRenderer, const std::array<uint32_t, 4>& nativeValue, bool fullInit) noexcept;
}
namespace DemandGenerationReload {
bool IsPathReloading(const std::string& path) noexcept;
}

namespace RuntimeStage {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

struct Api {
  void* getPos = nullptr;
  void* setPos = nullptr;
  void* getRot = nullptr;
  void* setRot = nullptr;
  void* setLocalPos = nullptr;
  void* setLocalRot = nullptr;
  void* getLossyScale = nullptr;
  void* setLocalScale = nullptr;
  void* setParent = nullptr;
  void* transformClass = nullptr;
  void* setArrayItem = nullptr;
  Ref meshType;
  Ref meshFilterType;
  void* setFilterMesh = nullptr;
  Ref meshRendererType;
  void* setSkinMesh = nullptr;
  void* getSkinMesh = nullptr;
  void* setSkinBones = nullptr;
  void* setSkinRootBone = nullptr;
  void* setSkinningRoot = nullptr;
  void (*setSkinningRootIcall)(void*, void*) = nullptr;
  void* getMeshBounds = nullptr;
  void* setSkinBounds = nullptr;
  void* materialClass = nullptr;
  void* setSharedMaterial = nullptr;
  void* setSharedMaterials = nullptr;
  void* setAnimatorCulling = nullptr;
  void* setActive = nullptr;
  void* getLayer = nullptr;
  void* setLayer = nullptr;
  void* getRenderingLayerMask = nullptr;
  void* setRenderingLayerMask = nullptr;
  void* setForceRenderingOff = nullptr;
  void* setRendererEnabled = nullptr;
  void* setObjectName = nullptr;
  void* setBehaviourEnabled = nullptr;
  Ref colliderType;
  void* setColliderEnabled = nullptr;
  std::vector<Ref> standInSolverTypes;
  void* getRuntimeController = nullptr;
  void* setRuntimeController = nullptr;
  void* cloneSingle = nullptr;
  void* getGamePlayer = nullptr;
  void* playerSquadManagerField = nullptr;
  void* getSquadManager = nullptr;
  void* squadManagerField = nullptr;
  void* getMemberBySlot = nullptr;
  void* squadMemberEntity = nullptr;
  void* checkExists = nullptr;
  void* getMainCamera = nullptr;
  void (*getActiveSceneIcall)(int32_t*) = nullptr;
  void* getCharacterTable = nullptr;
  void* characterTableField = nullptr;
  void* getForesightCharTable = nullptr;
  void* foresightCharTableField = nullptr;
  void* getGachaCharTable = nullptr;
  void* gachaCharTableField = nullptr;
  void* getNpcTable = nullptr;
  void* npcTableField = nullptr;
  void* getNpcInfoTable = nullptr;
  void* npcInfoTableField = nullptr;
  void* getNpcCorrCharTable = nullptr;
  void* npcCorrCharTableField = nullptr;
  void* getNpcTemplateGroupTable = nullptr;
  void* npcTemplateGroupTableField = nullptr;
  void* npcGlobalAvatarParamsField = nullptr;
  void* npcGetAvatarGenericParams = nullptr;
  void* npcAvatarGenericParamsClass = nullptr;
  size_t npcAvatarGenericParamsSize = 0;
  size_t npcParamsMeshNameOff = SIZE_MAX;
  size_t npcParamsCpuAnimOff = SIZE_MAX;
  size_t npcParamsIdOff = SIZE_MAX;
  size_t npcParamsCorrCharOff = SIZE_MAX;
  size_t npcParamsTplTypeOff = SIZE_MAX;
  void* npcAvatarClass = nullptr;
  size_t npcAvatarParamsOff = SIZE_MAX;
  bool npcAvatarParamsIsVal = false;
  size_t npcAvatarGoRefOff = SIZE_MAX;
  bool npcAvatarGoRefIsVal = false;
  size_t npcGoRefAnimatorOff = SIZE_MAX;
  size_t npcGoRefGoOff = SIZE_MAX;
  void* npcAvatarGetModelGo = nullptr;
  void* npcAvatarMeshConfigField = nullptr;
  void* npcAvatarForceSetLod = nullptr;
  void* npcAvatarGetRenderVisible = nullptr;
  void* npcAvatarStartNpc = nullptr;
  void* npcAvatarReset = nullptr;
  void* npcCrowdForceSetLod = nullptr;
  void* npcGetTempletPath = nullptr;
  void* npcGetMeshPath = nullptr;
  void* npcGetCpuAnimPath = nullptr;
  void* npcShouldCreateByPostModel = nullptr;
  void* npcMeshGetAllSlots = nullptr;
  void* npcSlotListItemsField = nullptr;
  void* npcSlotListSizeField = nullptr;
  std::array<void*, 4> npcLodSubMeshes{};
  void* npcSubMeshPathHashField = nullptr;
  Ref npcTempletSoType;
  Ref npcMeshSoType;
  Ref npcCpuAnimSoType;
  void* simpleAssetLoaderClass = nullptr;
  void* simpleAssetLoaderCtor = nullptr;
  void* simpleAssetLoaderDispose = nullptr;
  FullResourceReload::NativeEnum simpleAssetLoaderChannel{};
  void* npcDowngradeConfigClass = nullptr;
  void* npcDowngradeConfigCtor = nullptr;
  void* npcDowngradeDowngradeField = nullptr;
  void* npcDowngradeEnableMorphField = nullptr;
  void* npcDowngradeForceEnableMorphField = nullptr;
  void* npcDowngradeEnableLookAtField = nullptr;
  void* npcDowngradeEnableDialogLookAtField = nullptr;
  void* npcDowngradeEnableEyeLookAtField = nullptr;
  void* npcDowngradeEnableClothField = nullptr;
  void* npcDowngradeIsTimelineNpcField = nullptr;
  void* npcCreateComponent = nullptr;
  void* getItemTable = nullptr;
  void* itemTableField = nullptr;
  FullResourceReload::ObjectField dataManager;
  void* getModelTable = nullptr;
  void* modelTableField = nullptr;
  void* i18nGetTextStruct = nullptr;
  void* i18nGetTextId = nullptr;
  void* i18nGetTextStr = nullptr;
} api;

bool installed = false;
unsigned errorBudget = 0;

struct SquadEntry {
  int slotIndex = -1;
  std::string code;
  std::string path;
  Ref root;
  Ref animator;
  bool visible = true;
};

inline thread_local bool spawningStandIn = false;
struct SpawnStandInScope {
  bool prev = false;
  SpawnStandInScope() noexcept : prev(spawningStandIn) { spawningStandIn = true; }
  ~SpawnStandInScope() noexcept { spawningStandIn = prev; }
};
bool IsSpawningStandIn() noexcept { return spawningStandIn; }

// In-flight or recently-detached ResourceManager leases deferred until both api.done turns
// true AND Unity finishes end-of-frame Object.Destroy teardown of any spawned GameObject
// (preventing DEMAND-LIFETIME-RECLAIM from evicting meshes while SkinnedMeshRenderers still draw).
struct PendingLeaseDisposal {
  FullResourceReload::Lease lease;
  int readyAfterFrame = 0;
  std::string logicalPath;
  int enqueuedFrame = 0;
  Ref npcAssetLoader;
};
std::vector<PendingLeaseDisposal> pendingLeaseDisposals;
bool HasPendingLeaseForPath(const std::string& logicalPath) noexcept {
  if (logicalPath.empty() || pendingLeaseDisposals.empty()) return false;
  for (const auto& item : pendingLeaseDisposals) {
    if (!item.logicalPath.empty() && FullResourceReload::SameAssetPath(item.logicalPath, logicalPath))
      return true;
  }
  return false;
}
// Spawned GameObjects queued for deferred Object.Destroy so FindLiveWorldActor /
// ResolveStageOrigin / RefreshSquadAndDiscovery never adopt a dying stand-in.
std::map<void*, Ref> retiredSpawnedRoots;
uint64_t spawnRevision = 0;

void PruneRetiredSpawnedRoots() noexcept {
  for (auto it = retiredSpawnedRoots.begin(); it != retiredSpawnedRoots.end();) {
    if (!Alive(it->second.Get())) it = retiredSpawnedRoots.erase(it);
    else ++it;
  }
}

bool IsRetiredSpawnedRoot(void* go) noexcept {
  if (!go || retiredSpawnedRoots.empty()) return false;
  auto it = retiredSpawnedRoots.find(go);
  return it != retiredSpawnedRoots.end() && it->second.Get() == go;
}

void DetachChildrenOfObject(void* dyingGo) noexcept;

void SetTransformParent(void* childTr, void* parentTr, bool keepWorld = false) {
  if (!Alive(childTr)) return;
  void* fn = api.setParent ? api.setParent : EffectDebug::SetParentMethod();
  if (!fn) return;
  unsigned char kw = (keepWorld || parentTr == nullptr) ? 1 : 0;
  void* args[] = {parentTr, &kw};
  Call(fn, childTr, args);
}

void SafeDestroySpawnedObject(Ref& instance, bool retireRenderers, const char* tag,
                              const std::string& label) noexcept {
  auto inst = instance.Get();
  if (!inst) return;
  (void)retireRenderers;
  bool destroyed = false;
  try {
    // 0. ALWAYS run unified owner teardown even if Unity already destroyed `inst` during scene unload
    //    so GlobalBonePoses/GlobalCloth/Attachments/CharacterSurface/Shapes never leak stale pointers!
    RuntimeMaterials::ReleaseScope materialRelease;
    Entry::NotifyOwnerReleasing(inst, Entry::ReleaseKind::StageDespawn);
    if (Alive(inst)) {
      // 1. Deactivate FIRST so Unity immediately invokes OnDisable() -> BeyondBoneCloth.EndUse()
      //    and stops rendering all SkinnedMeshRenderers on this exact frame!
      if (api.setActive) {
        unsigned char off = 0;
        void* actArgs[] = {&off};
        Call(api.setActive, inst, actArgs);
      }
      retiredSpawnedRoots.insert_or_assign(inst, Ref::Make(inst, true));
      // 2. Use UnityEngine.Object.Destroy (always bound in RuntimeShapes::api.destroy,
      //    deferred end-of-frame safe teardown with active Cross-Frame cloth jobs!).
      if (RuntimeShapes::api.destroy) {
        void* dArgs[] = {inst};
        Call(RuntimeShapes::api.destroy, nullptr, dArgs);
        destroyed = true;
      } else {
        RuntimeAuthorTransforms::Bind();
        RuntimeAuthorTransforms::Destroy(instance);
        destroyed = true;
      }
    }
  } catch (const std::exception& error) {
    Log("[%s-GAP] target=%s ptr=%p reason=%s", tag, label.c_str(), inst, error.what());
  } catch (...) {
    Log("[%s-GAP] target=%s ptr=%p reason=unknown", tag, label.c_str(), inst);
  }
  if (destroyed) {
    Log("[%s] target=%s ptr=%p", tag, label.c_str(), inst);
  }
}

void AdvanceAuthorBundles() noexcept;
void ObserveNpcForModOverlay(void* rootGo, const std::string& charId, bool isStage,
                             const std::vector<uint64_t>& meshPathHashes = {}) noexcept;
void ReleaseNpcModOverlay(void* rootGo, bool hadInstance) noexcept;
void RestoreAndReleaseNpcModOverlay(void* rootGo) noexcept;
void PumpNpcModOverlays() noexcept;
uint64_t npcOverlayRevision = 0;
uint64_t NpcOverlayRevision() noexcept { return npcOverlayRevision; }

struct LiveWorldNpc {
  Ref root;
  Ref animator;
  Ref npcAvatar;
  Ref npcCrowd;
  std::string stem;
  std::string shortCode;
  std::string templateId;
  std::string bodyType;
  std::vector<uint64_t> npcMeshPathHashes;
  uint64_t overlayCheckedGenSerial = ~uint64_t(0);
  bool overlayCheckedModsHidden = false;
  uint8_t overlayEmptySmrRetries = 0;
  int overlayNextRetryFrame = 0;
};
bool npcHasPendingSmrRetries = false;
int npcNextSmrRetryFrame = -1;
std::map<void*, LiveWorldNpc> liveWorldNpcRoots;
uint64_t worldNpcRevision = 0;

std::string StripNpcPrefix(const std::string& raw) noexcept {
  auto s = EiemRigProfile::NormalizeKey(raw);
  for (const char* pfx : {"npc_major_", "npc_spl_", "npc_chr_", "npc_"}) {
    const size_t n = std::strlen(pfx);
    if (s.size() > n && s.compare(0, n, pfx) == 0) {
      s = s.substr(n);
      break;
    }
  }
  if (s.size() > 5 && s[4] == '_' &&
      std::all_of(s.begin(), s.begin() + 4, [](unsigned char c) { return std::isdigit(c); })) {
    s = s.substr(5);
  }
  if (const auto under = s.rfind('_'); under != std::string::npos && under + 1 < s.size()) {
    const std::string tail = s.substr(under + 1);
    if (std::all_of(tail.begin(), tail.end(), [](unsigned char c) { return std::isdigit(c); }) ||
        (tail.size() == 1 && tail[0] >= 'a' && tail[0] <= 'z')) {
      if (under >= 3) s.resize(under);
    }
  }
  size_t cut = s.size();
  while (cut > 3 && std::isdigit(static_cast<unsigned char>(s[cut - 1]))) --cut;
  s.resize(cut);
  return s;
}

bool InspectAndRecordNpcAvatar(void* avatarObj, void* crowdComp, bool runModOverlay,
                               void** outRootGo = nullptr) noexcept;

void PumpPendingLeaseDisposals() noexcept {
  if (!RuntimeShapes::enabled || !RuntimeShapes::managedAlive || !RuntimeShapes::Main()) return;
  PruneRetiredSpawnedRoots();
  AdvanceAuthorBundles();
  if (pendingLeaseDisposals.empty()) return;
  const int curFrame = RuntimeShapes::lastFrame;
  for (auto it = pendingLeaseDisposals.begin(); it != pendingLeaseDisposals.end();) {
    auto& item = *it;
    auto& lease = item.lease;
    if (!item.npcAssetLoader.Get() && (!lease.handle.Get() || lease.disposed)) {
      it = pendingLeaseDisposals.erase(it);
      continue;
    }
    if (curFrame < item.readyAfterFrame) {
      ++it;
      continue;
    }
    try {
      if (item.npcAssetLoader.Get()) {
        if (api.simpleAssetLoaderDispose) {
          try { Call(api.simpleAssetLoaderDispose, item.npcAssetLoader.Get()); } catch (...) {}
        }
        item.npcAssetLoader = {};
        if (!lease.handle.Get() || lease.disposed) {
          it = pendingLeaseDisposals.erase(it);
          continue;
        }
      }
      auto self = FullResourceReload::Self(lease.handle, FullResourceReload::api.handleClass);
      if (lease.done || Scalar<unsigned char>(FullResourceReload::api.done, self)) {
        lease.done = true;
        FullResourceReload::Dispose(lease);
        it = pendingLeaseDisposals.erase(it);
        continue;
      }
      if (curFrame - item.enqueuedFrame > 300) {
        Log("[STAGE-LEASE-TIMEOUT] path=%s ageFrames=%d forceDisposingStuckLease=1",
            item.logicalPath.c_str(), curFrame - item.enqueuedFrame);
        try { FullResourceReload::Dispose(lease); } catch (...) {}
        it = pendingLeaseDisposals.erase(it);
        continue;
      }
    } catch (...) {
      it = pendingLeaseDisposals.erase(it);
      continue;
    }
    ++it;
  }
}

struct AuthorPrefabSource {
  std::string sourceMod;
  std::filesystem::path path;
  std::string stamp, skeleton, asset, name;
  bool operator==(const AuthorPrefabSource& other) const {
    return std::tie(sourceMod, path, stamp, skeleton, asset, name) ==
           std::tie(other.sourceMod, other.path, other.stamp, other.skeleton, other.asset, other.name);
  }
};

AuthorPrefabSource ResolveAuthorPrefabSource(const DemandLoadingProbe::InstalledGeneration& generation,
    const std::string& mod, const EiemControlProgram::Program::ActorPrefab& prefab) {
  const std::string& resMod = prefab.sourcePackage.empty() ? mod : prefab.sourcePackage;
  const auto& catalog = *generation.authors.at(resMod)->catalog;
  const auto& manifest = catalog.Manifest();
  const auto& fingerprint = generation.snapshot.at(resMod);
  if (!prefab.bundleResource.empty()) {
    const auto& resource = manifest.resources.at(prefab.bundleResource);
    Require(resource.type == "actor-prefab", "ActorPrefab bundle resource type differs");
    return {resMod, (catalog.Root() / std::filesystem::u8path(resource.path)).lexically_normal(),
            fingerprint.files.at(resource.path), prefab.skeleton, prefab.bundleAsset, prefab.name};
  }
  std::string combinedStamp;
  auto appendFileStamp = [&](const std::string& relPath) {
    if (relPath.empty()) return;
    combinedStamp += relPath;
    combinedStamp += '=';
    if (auto it = fingerprint.files.find(relPath); it != fingerprint.files.end())
      combinedStamp += it->second;
    combinedStamp += ';';
  };
  if (!prefab.skeleton.empty()) {
    const auto& skRes = manifest.resources.at(prefab.skeleton);
    appendFileStamp(skRes.path);
  }
  auto appendSectionStamp = [&](const std::string& secId) {
    if (secId.empty()) return;
    for (const auto& sec : manifest.sections) {
      if (sec.id != secId) continue;
      combinedStamp += "sec:";
      combinedStamp += sec.id;
      combinedStamp += '{';
      for (const auto& [k, v] : sec.values) {
        combinedStamp += k;
        combinedStamp += '=';
        combinedStamp += v;
        combinedStamp += ',';
      }
      combinedStamp += "};";
      break;
    }
  };
  for (const auto& partId : prefab.parts) {
    combinedStamp += "part:";
    combinedStamp += partId;
    combinedStamp += ';';
    const auto& part = manifest.parts.at(partId);
    combinedStamp += "mesh=" + part.mesh + ";mat=" + part.material +
                     ";slot=" + std::to_string(part.materialSlot) + ';';
    if (!part.mesh.empty()) {
      const auto& meshRes = manifest.resources.at(part.mesh);
      appendFileStamp(meshRes.path);
    }
    if (!part.material.empty()) {
      const auto& matRes = manifest.resources.at(part.material);
      appendFileStamp(matRes.path);
      combinedStamp += "matSrc=" + matRes.sourcePrefab + ';';
      appendSectionStamp(part.material);
      for (const auto& [slotName, texId] : matRes.textureBindings) {
        combinedStamp += "tb:" + slotName + '=' + texId + ';';
        if (auto tIt = manifest.resources.find(texId); tIt != manifest.resources.end()) {
          appendFileStamp(tIt->second.path);
          appendFileStamp(tIt->second.dds);
          appendSectionStamp(texId);
        }
      }
    }
  }
  return {resMod, (catalog.Root() / ("actor-prefab:" + prefab.id)).lexically_normal(),
          std::move(combinedStamp), prefab.skeleton, prefab.bundleAsset, prefab.name};
}

struct AuthorBundleInput {
  std::filesystem::path path;
  std::string stamp, error;
  std::shared_ptr<const EiemInputSpanView::View> view;
  std::atomic_bool ready{false};
};
struct AuthorPartMeshLoad {
  std::shared_ptr<EiemDemandAuthorResources::Catalog> catalog;
  std::string partId;
  std::shared_ptr<const EiemDemandAuthorResources::Mesh> mesh;
  std::string error;
  std::atomic_bool ready{false};
};
std::mutex authorInputMutex;
std::deque<std::weak_ptr<AuthorBundleInput>> authorInputQueue;
std::deque<std::weak_ptr<AuthorPartMeshLoad>> authorPartMeshQueue;

void ProcessAuthorBundleInput() {
  std::shared_ptr<AuthorBundleInput> input;
  std::shared_ptr<AuthorPartMeshLoad> partJob;
  {
    std::lock_guard<std::mutex> lock(authorInputMutex);
    while (!authorInputQueue.empty() && !input) {
      input = authorInputQueue.front().lock();
      authorInputQueue.pop_front();
    }
    if (!input) {
      while (!authorPartMeshQueue.empty() && !partJob) {
        partJob = authorPartMeshQueue.front().lock();
        authorPartMeshQueue.pop_front();
      }
    }
    if (!authorInputQueue.empty() || !authorPartMeshQueue.empty()) SetEvent(queueEvent);
  }
  if (input) {
    try {
      using EiemDemandGenerationDiff::FileFingerprint;
      Require(FileFingerprint(input->path) == input->stamp, "ActorPrefab bundle changed after publication");
      auto file = std::make_shared<EiemNativeRandomAccess::File>(input->path, 0);
      Require(file->Size() >= 48 && file->Size() <= 256ull * 1024 * 1024, "ActorPrefab bundle size out of range");
      file->Freeze();
      Require(FileFingerprint(input->path) == input->stamp, "ActorPrefab bundle changed during snapshot");
      input->view = std::make_shared<const EiemInputSpanView::View>(
          std::vector<EiemInputSpanView::Span>{{0, 0, file->Size(), {}}},
          std::vector<size_t>{file->Size()},
          [file](size_t, size_t at, unsigned char* out, size_t n) { file->ReadAt(at, out, n); });
    } catch (const std::exception& error) { input->error = error.what(); }
    input->ready.store(true, std::memory_order_release);
    return;
  }
  if (partJob) {
    try {
      Require(bool(partJob->catalog), "ActorPrefab part catalog absent");
      partJob->mesh = partJob->catalog->GetMesh(partJob->partId);
      Require(bool(partJob->mesh) && bool(partJob->mesh->input),
              "ActorPrefab part native mesh input absent: " + partJob->partId);
    } catch (const std::exception& error) { partJob->error = error.what(); }
    partJob->ready.store(true, std::memory_order_release);
  }
}

struct AuthorBundle {
  struct Asset { Ref request, object, label, assetType; std::string error; };
  std::shared_ptr<AuthorBundleInput> input;
  Ref request, bundle, unload;
  std::string error;
  std::map<std::string, Asset> assets;
  int retireAfterFrame = 0;
};
using AuthorBundleKey = std::pair<std::filesystem::path, std::string>;
std::map<AuthorBundleKey, std::shared_ptr<AuthorBundle>> authorBundles;

std::shared_ptr<AuthorBundle> RequestAuthorBundle(const AuthorPrefabSource& source) {
  const AuthorBundleKey key{source.path, source.stamp};
  if (auto it = authorBundles.find(key); it != authorBundles.end()) {
    if (it->second->unload.Get()) return {};
    return it->second;
  }
  auto load = std::make_shared<AuthorBundle>();
  load->input = std::make_shared<AuthorBundleInput>();
  load->input->path = source.path;
  load->input->stamp = source.stamp;
  Require(queueEvent, "ActorPrefab snapshot worker unavailable");
  {
    std::lock_guard<std::mutex> lock(authorInputMutex);
    authorInputQueue.emplace_back(load->input);
  }
  SetEvent(queueEvent);
  authorBundles.emplace(key, load);
  return load;
}

std::shared_ptr<AuthorBundle> RequestAuthorMemoryBundle(
    const std::string& cabKey, const std::string& stamp,
    const std::shared_ptr<const EiemInputSpanView::View>& view) {
  const AuthorBundleKey key{std::filesystem::path(cabKey), stamp};
  if (auto it = authorBundles.find(key); it != authorBundles.end()) {
    if (it->second->unload.Get()) return {};
    return it->second;
  }
  auto load = std::make_shared<AuthorBundle>();
  load->input = std::make_shared<AuthorBundleInput>();
  load->input->path = key.first;
  load->input->stamp = stamp;
  load->input->view = view;
  load->input->ready.store(true, std::memory_order_release);
  authorBundles.emplace(key, load);
  return load;
}

bool AuthorRequestDone(const Ref& request) {
  return Scalar<unsigned char>(NativeBundle::api.done, request.Get()) != 0;
}

void AdvanceAuthorBundles() noexcept {
  if (authorBundles.empty()) return;
  static int last = -1;
  const auto frame = RuntimeShapes::lastFrame;
  if (last == frame) return;
  last = frame;
  bool retiredAny = false;
  for (auto it = authorBundles.begin(); it != authorBundles.end();) {
    const auto current = it++;
    auto& load = *current->second;
    const bool used = current->second.use_count() > 1;
    try {
      if (load.unload.Get()) {
        if (AuthorRequestDone(load.unload)) { authorBundles.erase(current); retiredAny = true; }
        continue;
      }
      if (!used && !load.bundle.Get() && !load.request.Get()) {
        authorBundles.erase(current);
        retiredAny = true;
        continue;
      }
      if (load.request.Get()) {
        if (!AuthorRequestDone(load.request)) continue;
        load.bundle = Ref::Make(Call(NativeBundle::api.bundle, load.request.Get()), false);
        NativeBundle::CompleteMemory(load.request.Get(), load.bundle.Get());
        load.request = {};
        if (!Alive(load.bundle.Get())) {
          load.bundle = {};
          throw std::runtime_error("ActorPrefab AssetBundle async load failed");
        }
      } else if (load.input && used && load.input->ready.load(std::memory_order_acquire)) {
        bool earlierBundle = false;
        for (auto other = authorBundles.lower_bound({current->first.first, {}}); other != authorBundles.end() &&
             other->first.first == current->first.first; ++other) {
          if (other != current && (other->second->request.Get() || other->second->bundle.Get() ||
                                  other->second->unload.Get())) { earlierBundle = true; break; }
        }
        if (earlierBundle) continue; // Unity cannot load the same CAB while its old version is live.
        Require(load.input->error.empty(), load.input->error);
        load.request = Ref::Make(NativeBundle::LoadView(load.input->view, 0, true), false);
        load.input.reset();
        Require(load.request.Get(), "ActorPrefab AssetBundle request absent");
        continue;
      }
      if (!load.bundle.Get()) continue;
      bool pending = false;
      for (auto& [name, asset] : load.assets) try {
        if (asset.request.Get()) {
          if (!AuthorRequestDone(asset.request)) { pending = true; continue; }
          auto request = std::exchange(asset.request, {});
          asset.object = Ref::Make(Call(NativeBundle::api.result, request.Get()), false);
          asset.label = {};
          Require(Alive(asset.object.Get()), "ActorPrefab asset absent in bundle: " + name);
        } else if (used && !asset.object.Get() && asset.error.empty()) {
          void* targetType = asset.assetType.Get() ? asset.assetType.Get() : FullResourceReload::prefabType.Get();
          Require(NativeBundle::api.assetLoad && targetType,
                  "ActorPrefab Unity async asset API unavailable");
          asset.label = Ref::Make(il2cpp_string_new(name.c_str()), false);
          void* args[] = {asset.label.Get(), targetType};
          asset.request = Ref::Make(Call(NativeBundle::api.assetLoad, load.bundle.Get(), args), false);
          Require(asset.request.Get(), "ActorPrefab asset request absent");
        }
      } catch (const std::exception& error) { asset.error = error.what(); }
      if (!used && !pending && frame >= load.retireAfterFrame) {
        if (NativeBundle::originalUnloadAsync) {
          load.unload = Ref::Make(NativeBundle::UnloadAsync(load.bundle.Get(), true), false);
        } else {
          NativeBundle::Unload(load.bundle.Get(), true);
        }
        load.bundle = {};
        if (!load.unload.Get()) { authorBundles.erase(current); retiredAny = true; }
      }
    } catch (const std::exception& error) {
      load.error = error.what();
      load.input.reset();
      Log("[STAGE-AUTHOR-BUNDLE-GAP] path=%s error=%s", current->first.first.u8string().c_str(), error.what());
      // Terminal cleanup: if unloading failed or no live consumer holds this entry,
      // drop strong Refs and erase so it cannot throw in an infinite per-frame loop.
      if (load.unload.Get() || !used) {
        load.unload = {};
        load.request = {};
        load.bundle = {};
        load.assets.clear();
        authorBundles.erase(current);
        retiredAny = true;
      }
    }
  }
  if (retiredAny) {
    if (auto gen = DemandLoadingProbe::CurrentInstalledGeneration()) {
      for (const auto& [modId, author] : gen->authors) {
        if (author && author->catalog) author->catalog->TrimUnusedAssetCaches();
      }
    }
  }
}

struct SpawnedGamePrefab {
  std::string charId;
  std::string logicalPath;
  uint64_t generation = 0;
  FullResourceReload::Lease lease;
  bool isNpcAvatar = false;
  std::string npcTemplateId;
  std::string npcTempletPath, npcMeshPath, npcCpuAnimPath;
  std::vector<uint64_t> npcMeshPathHashes;
  FullResourceReload::Lease npcTempletLease, npcMeshLease, npcCpuAnimLease;
  Ref npcAssetLoader;
  bool loading = false;
  bool failed = false;
  Ref instance;
  Ref animator;
  std::string error;

  void Reset() noexcept {
    bool hadInstance = false;
    if (RuntimeShapes::managedAlive) {
      if (void* instPtr = instance.Get()) {
        hadInstance = true;
        if (isNpcAvatar) ReleaseNpcModOverlay(instPtr, true);
        SafeDestroySpawnedObject(instance, true, "STAGE-GAME-DESPAWN", charId);
      }
      auto disposeOrDefer = [&](FullResourceReload::Lease& l, const std::string& p) {
        if (!l.handle.Get() || l.disposed) return;
        try {
          if (hadInstance) {
            pendingLeaseDisposals.push_back(
                {std::move(l), RuntimeShapes::lastFrame + 4, p, RuntimeShapes::lastFrame, {}});
          } else {
            auto self = FullResourceReload::Self(l.handle, FullResourceReload::api.handleClass);
            if (l.done || Scalar<unsigned char>(FullResourceReload::api.done, self)) {
              l.done = true;
              FullResourceReload::Dispose(l);
            } else {
              pendingLeaseDisposals.push_back(
                  {std::move(l), RuntimeShapes::lastFrame, p, RuntimeShapes::lastFrame, {}});
            }
          }
        } catch (...) {}
      };
      disposeOrDefer(lease, logicalPath);
      disposeOrDefer(npcTempletLease, npcTempletPath);
      disposeOrDefer(npcMeshLease, npcMeshPath);
      disposeOrDefer(npcCpuAnimLease, npcCpuAnimPath);
      if (npcAssetLoader.Get()) {
        if (hadInstance) {
          pendingLeaseDisposals.push_back(
              {{}, RuntimeShapes::lastFrame + 4, logicalPath, RuntimeShapes::lastFrame, std::move(npcAssetLoader)});
        } else {
          if (api.simpleAssetLoaderDispose) {
            try { Call(api.simpleAssetLoaderDispose, npcAssetLoader.Get()); } catch (...) {}
          }
          npcAssetLoader = {};
        }
      }
    }
    if (hadInstance) ++spawnRevision;
    instance = {};
    animator = {};
    npcAssetLoader = {};
    loading = false;
    failed = false;
    isNpcAvatar = false;
    lease = {};
    npcTempletLease = {};
    npcMeshLease = {};
    npcCpuAnimLease = {};
    generation = 0;
    charId.clear();
    logicalPath.clear();
    npcTemplateId.clear();
    npcTempletPath.clear();
    npcMeshPath.clear();
    npcCpuAnimPath.clear();
    npcMeshPathHashes.clear();
    error.clear();
  }
  ~SpawnedGamePrefab() { Reset(); }
};

struct SpawnedAuthorPrefab {
  struct PartLoad {
    std::string partId;
    std::string materialId;
    std::shared_ptr<AuthorPartMeshLoad> diskJob;
    std::shared_ptr<AuthorBundle> meshBundle;
    std::string meshAssetPath;
    RuntimeShapes::SwitchMaterialLease materialSwitch;
  };
  std::string prefabId;
  AuthorPrefabSource source;
  uint64_t generation = 0;
  std::shared_ptr<AuthorBundle> load;
  std::vector<PartLoad> partLoads;
  bool partsPrepared = false;
  bool hasSpawnedInstance = false;
  Ref instance;
  Ref animator;
  std::map<std::string, Ref> boneNodes;  // path -> Transform (for Skeleton / parts mode)
  bool failed = false;
  std::string error;

  void Reset() noexcept {
    bool hadInstance = false;
    if (RuntimeShapes::managedAlive) {
      if (instance.Get()) {
        hadInstance = true;
        SafeDestroySpawnedObject(instance, false, "STAGE-AUTHOR-DESPAWN", prefabId);
      }
      if (hadInstance && load) load->retireAfterFrame = RuntimeShapes::lastFrame + 4;
      if (hadInstance) {
        for (auto& pl : partLoads) {
          if (pl.meshBundle) pl.meshBundle->retireAfterFrame = RuntimeShapes::lastFrame + 4;
        }
      }
    }
    if (hadInstance) ++spawnRevision;
    boneNodes.clear();
    partLoads.clear();
    partsPrepared = false;
    hasSpawnedInstance = false;
    instance = {};
    animator = {};
    load.reset();
    failed = false;
    prefabId.clear();
    error.clear();
  }
  ~SpawnedAuthorPrefab() { Reset(); }
};

void ForgetOwnedAnimator(void* anim) noexcept;
void InvalidateActiveRootIndex() noexcept;

struct SlotInstance {
  std::string source;  // "none", "squad:k", "author:<id>", "game:<char_id>"
  Ref root;
  Ref animator;
  std::unique_ptr<RuntimeGameBones::DisplayPose::Binding> display;
  std::unique_ptr<SpawnedAuthorPrefab> authorSpawn;
  std::unique_ptr<SpawnedGamePrefab> gameSpawn;
  std::map<std::string, Ref> leafBones;   // normalized leaf bone name -> display/actor Transform
  std::map<std::string, Ref> pathBones;   // exact relative bone path -> display/actor Transform
  std::map<std::string, Ref> exactBones;  // case-sensitive unique leaf bone name -> Transform (for facial Avatar)
  std::map<void*, void*> displayToSource; // display Transform -> original source Transform
  struct SpawnClothBone {
    Ref tr;
    EiemAuthorBoneAnimation::TransformSample rest{};
    bool authored = false;
    uint64_t chainMask = 0;
    std::vector<size_t> chains;
  };
  std::map<std::string, EiemAuthorBoneAnimation::TransformSample> restPoses;
  std::map<void*, EiemAuthorBoneAnimation::TransformSample> restPosesByTransform;
  std::vector<AnimPipeline::SavedSkinBounds> offscreenRenderers;  // borrowed renderers whose localBounds/offscreen we padded
  std::vector<GameAnimationCloth::Chain> cloth;
  std::vector<SpawnClothBone> spawnClothBones;
  bool clothBound = false;
  bool clothLogged = false;
  bool standInClothDisabled[2] = {false, false};
  int clothDiagFrames = 0;
  bool clothDiagLogged = false;
  std::map<void*, std::vector<size_t>> displayClothBones;    // unkeyed source Transform -> cloth chain indices
  std::map<void*, std::vector<size_t>> displayClothOutputs;  // keyed source Transform also moved by cloth -> chain indices
  std::map<void*, EiemAuthorBoneAnimation::TransformSample> lastSourcePoses;  // source Transform -> animated local TRS
  std::map<void*, EiemAuthorBoneAnimation::TransformSample> displaySolved;    // source Transform -> latest cloth-solved local TRS
  std::set<void*> lastKeyedSources;
  int lastPoseFrame = -1;
  bool displayClothReported[2] = {false, false};
  GameFaceAnimation::DirectFacePoseBox facePose;
  Ref faceAvatar;
  std::string faceCode;
  std::array<float, 3> lastWorldPos{0.f, 0.f, 0.f};
  std::array<float, 4> lastWorldRot{0.f, 0.f, 0.f, 1.f};
  std::array<float, 3> lastTotalOffset{0.f, 0.f, 0.f};
  std::array<float, 3> lastWorldScale{1.f, 1.f, 1.f};
  float lastTotalYaw = 0.f;
  std::vector<Ref> renderLayerRenderers;
  std::vector<Ref> weatherRenderers;
  int appliedLayer = -1;
  uint32_t appliedRenderingMask = 0;
  std::array<float, 3> appliedScale{1.f, 1.f, 1.f};
  bool scaleInitialized = false;
  std::array<uint32_t, 4> appliedNativePerDraw{0u, 0u, 0u, 0u};
  bool perDrawInitialized = false;
  uint32_t perDrawVerifyTick = 0;
  uint64_t perDrawOwnerRev = ~uint64_t(0);
  uint64_t perDrawControlRev = ~uint64_t(0);
  Ref ownAnimRoot;
  Ref followTargetTransform;
  Ref placementTr;
  void* placementOwnerGo = nullptr;
  bool followingTarget = false;
  bool followIsUi = false;
  bool hasWorldPlacement = false;
  bool hasAppliedWorldPose = false;
  std::array<float, 3> appliedWorldPos{0.f, 0.f, 0.f};
  std::array<float, 4> appliedWorldRot{0.f, 0.f, 0.f, 1.f};
  void* appliedWorldTr = nullptr;
  bool isParentAttached = false;
  bool unityParented = false;
  bool hasDynamicParentBone = false;
  std::string dynamicParentBone;
  Ref unityParentTr;
  Ref parentBoneTr;
  std::array<float, 4> parentBoneInvRestRot{0.f, 0.f, 0.f, 1.f};
  std::string parentBoneSkeletonId;
  std::string activeSkeletonId;
  std::array<float, 3> parentLocalOffset{0.f, 0.f, 0.f};
  float parentLocalYaw = 0.f;
  std::array<float, 3> resolvedSlotOffset{0.f, 0.f, 0.f};
  std::array<float, 3> resolvedSlotScale{1.f, 1.f, 1.f};
  float resolvedSlotYaw = 0.f;
  bool hasAppliedParentLocal = false;
  int lastSlotVisible = -1;
  uint64_t lastVisCheckRevision = ~uint64_t(0);
  std::string ownerPackage;
  EiemRigProfile::Metrics metrics;
  std::string profile;
  uint64_t profileEvalControlRev = ~uint64_t(0);
  const void* profileEvalProgramPtr = nullptr;
  std::string profileEvalCode;
  std::string profileEvalBodyType;
  double profileEvalHeight = -1.0;
  struct CachedTrackBone {
    Ref tr;
    bool hasScale = false;
    bool hasPos = true;
    bool constantApplied = false;
  };
  std::map<std::string, std::vector<CachedTrackBone>> clipBoneCache; // active clipId(s) -> resolved bone Transform per track
  const void* clipBoneCacheProgramPtr = nullptr;
  uint64_t clipBoneCacheControlRev = ~uint64_t(0);
  const void* clipBoneCacheRootPtr = nullptr;
  size_t clipBoneCacheBoneCount = 0;
  const void* clipBoneCacheDataPtr = nullptr;
  std::string lastAppliedClipId;
  double lastAppliedPhase = -1.0;
  size_t lastOverlaySig = 0;
  std::string clothBoundClip;
  bool active = false;
  bool isSpawned = false;  // true for author:* and game:*, false for borrowed squad:*
  bool isStoryActor = false;
  bool isUiActor = false;
  bool isMirrorInstance = false;
  void* boundRootPtr = nullptr;
  void* boundAnimatorPtr = nullptr;
  Ref npcLodAvatar;
  Ref npcLodCrowd;
  // Additional live scene instances (e.g. foreground UI preview + overworld/NPC actors)
  // matched by the same Replace-Mode lead slot, each with completely isolated DisplayPose/cloth/face state.
  std::map<void*, std::unique_ptr<SlotInstance>> mirrorInstances;

  void ReleaseNpcLodLock() noexcept {
    if (RuntimeShapes::managedAlive) {
      if (auto av = npcLodAvatar.Get(); av && api.npcAvatarForceSetLod) {
        try { EntryForceLod::SetStageNpcLod(api.npcAvatarForceSetLod, av, false); } catch (...) {}
      }
      if (auto cr = npcLodCrowd.Get(); cr && api.npcCrowdForceSetLod) {
        try { EntryForceLod::SetStageNpcLod(api.npcCrowdForceSetLod, cr, false); } catch (...) {}
      }
    }
    npcLodAvatar = {};
    npcLodCrowd = {};
  }

  void ReleaseDisplay() noexcept {
    if (display) {
      if (lastSlotVisible == 0 && RuntimeShapes::managedAlive && api.setForceRenderingOff) {
        unsigned char forceOff = 0;
        void* args[] = {&forceOff};
        for (const auto& [ren, _pal] : display->palettes) {
          if (Alive(ren)) {
            try { Call(api.setForceRenderingOff, ren, args); } catch (...) {}
          }
        }
      }
      if (display->root.Get()) DetachChildrenOfObject(display->root.Get());
      if (boundAnimatorPtr) ForgetOwnedAnimator(boundAnimatorPtr);
      if (auto a = animator.Get()) ForgetOwnedAnimator(a);
    }
    AnimPipeline::ActorBinder::ReleaseDisplay(display, offscreenRenderers, cloth, boundRootPtr, /*restoreCloth=*/true);
    ReleaseNpcLodLock();
    cloth.clear();
    spawnClothBones.clear();
    clothBound = false;
    clothLogged = false;
    standInClothDisabled[0] = false;
    standInClothDisabled[1] = false;
    clothDiagFrames = 0;
    clothDiagLogged = false;
    displayToSource.clear();
    displayClothBones.clear();
    displayClothOutputs.clear();
    lastSourcePoses.clear();
    displaySolved.clear();
    lastKeyedSources.clear();
    lastPoseFrame = -1;
    displayClothReported[0] = false;
    displayClothReported[1] = false;
    lastSlotVisible = -1;
    lastVisCheckRevision = ~uint64_t(0);
    facePose.Clear();
    faceAvatar = {};
    faceCode.clear();
    leafBones.clear();
    pathBones.clear();
    exactBones.clear();
    restPoses.clear();
    restPosesByTransform.clear();
    clipBoneCache.clear();
    clipBoneCacheProgramPtr = nullptr;
    clipBoneCacheControlRev = ~uint64_t(0);
    clipBoneCacheRootPtr = nullptr;
    clipBoneCacheBoneCount = 0;
    clipBoneCacheDataPtr = nullptr;
    lastOverlaySig = 0;
    clothBoundClip.clear();
    ownAnimRoot = {};
    followTargetTransform = {};
    placementTr = {};
    placementOwnerGo = nullptr;
    followingTarget = false;
    followIsUi = false;
    hasWorldPlacement = false;
    hasAppliedWorldPose = false;
    appliedWorldTr = nullptr;
    profileEvalControlRev = ~uint64_t(0);
    profileEvalProgramPtr = nullptr;
    profileEvalCode.clear();
    profileEvalBodyType.clear();
    profileEvalHeight = -1.0;
    isParentAttached = false;
    hasDynamicParentBone = false;
    dynamicParentBone.clear();
    parentBoneTr = {};
    parentBoneInvRestRot = {0.f, 0.f, 0.f, 1.f};
    parentBoneSkeletonId.clear();
    activeSkeletonId.clear();
    parentLocalOffset = {0.f, 0.f, 0.f};
    parentLocalYaw = 0.f;
    resolvedSlotOffset = {0.f, 0.f, 0.f};
    resolvedSlotYaw = 0.f;
    hasAppliedParentLocal = false;
    lastSlotVisible = -1;
    lastVisCheckRevision = ~uint64_t(0);
    lastAppliedClipId.clear();
    lastAppliedPhase = -1.0;
    isStoryActor = false;
    isUiActor = false;
    boundRootPtr = nullptr;
    boundAnimatorPtr = nullptr;
  }

  void ReleaseMirrors() noexcept {
    if (mirrorInstances.empty()) return;
    for (auto& [ptr, m] : mirrorInstances) {
      if (m) m->ReleaseAll();
    }
    mirrorInstances.clear();
    InvalidateActiveRootIndex();
    ++spawnRevision;
  }

  void ReleaseAll() noexcept {
    ReleaseMirrors();
    if (unityParented && RuntimeShapes::managedAlive && FullResourceReload::api.goTransform) {
      if (auto r = root.Get(); Alive(r)) {
        try {
          if (auto tr = Call(FullResourceReload::api.goTransform, r); Alive(tr))
            SetTransformParent(tr, nullptr);
        } catch (...) {}
      }
    }
    unityParented = false;
    unityParentTr = {};
    ReleaseDisplay();
    if (authorSpawn) authorSpawn.reset();
    if (gameSpawn) gameSpawn.reset();
    renderLayerRenderers.clear();
    weatherRenderers.clear();
    appliedLayer = -1;
    appliedRenderingMask = 0;
    appliedScale = {1.f, 1.f, 1.f};
    lastWorldScale = {1.f, 1.f, 1.f};
    scaleInitialized = false;
    appliedNativePerDraw = {0u, 0u, 0u, 0u};
    perDrawInitialized = false;
    perDrawVerifyTick = 0;
    perDrawOwnerRev = ~uint64_t(0);
    perDrawControlRev = ~uint64_t(0);
    root = {};
    animator = {};
    placementTr = {};
    placementOwnerGo = nullptr;
    active = false;
    isSpawned = false;
    isMirrorInstance = false;
    InvalidateActiveRootIndex();
  }

  ~SlotInstance() noexcept { InvalidateActiveRootIndex(); }
};

struct NpcLodTakeoverGuard {
  Ref avatar;
  Ref crowd;
  bool locked = false;

  void Acquire(void* rootGo) noexcept {
    if (!rootGo) return;
    auto it = liveWorldNpcRoots.find(rootGo);
    if (it == liveWorldNpcRoots.end()) return;
    if (auto av = it->second.npcAvatar.Get(); av && api.npcAvatarForceSetLod) {
      try {
        EntryForceLod::SetStageNpcLod(api.npcAvatarForceSetLod, av, true);
        avatar = it->second.npcAvatar;
        locked = true;
      } catch (...) {}
    }
    if (auto cr = it->second.npcCrowd.Get(); cr && api.npcCrowdForceSetLod) {
      try {
        EntryForceLod::SetStageNpcLod(api.npcCrowdForceSetLod, cr, true);
        crowd = it->second.npcCrowd;
        locked = true;
      } catch (...) {}
    }
  }

  void CommitTo(SlotInstance& inst) noexcept {
    inst.npcLodAvatar = std::move(avatar);
    inst.npcLodCrowd = std::move(crowd);
    locked = false;
  }

  void Rollback() noexcept {
    if (!locked) return;
    locked = false;
    if (RuntimeShapes::managedAlive) {
      if (auto av = avatar.Get(); av && api.npcAvatarForceSetLod) {
        try { EntryForceLod::SetStageNpcLod(api.npcAvatarForceSetLod, av, false); } catch (...) {}
      }
      if (auto cr = crowd.Get(); cr && api.npcCrowdForceSetLod) {
        try { EntryForceLod::SetStageNpcLod(api.npcCrowdForceSetLod, cr, false); } catch (...) {}
      }
    }
    avatar = {};
    crowd = {};
  }

  ~NpcLodTakeoverGuard() noexcept { Rollback(); }
};

template <typename Fn>
void ForEachSlotInstance(SlotInstance& primary, Fn&& fn) {
  fn(primary);
  for (auto& [ptr, mirror] : primary.mirrorInstances) {
    if (mirror) fn(*mirror);
  }
}

template <typename Fn>
void ForEachSlotInstanceConst(const SlotInstance& primary, Fn&& fn) {
  fn(primary);
  for (const auto& [ptr, mirror] : primary.mirrorInstances) {
    if (mirror) fn(*mirror);
  }
}

struct StageAnchorState {
  std::string timelineId;
  std::array<float, 3> pos{0.f, 0.f, 0.f};
  std::array<float, 4> rot{0.f, 0.f, 0.f, 1.f};
  bool latched = false;
  bool isUiOnly = false;
  Ref anchorRoot;
  int anchorLayer = -1;
  uint32_t anchorRenderMask = 0;
  std::array<float, 3> anchorScale{1.f, 1.f, 1.f};
  std::string packageId;
};

struct FollowingStageAnchor {
  std::string timelineId;
  Ref targetTransform;
  std::array<float, 3> groupLocalOffset{0.f, 0.f, 0.f};
  float manualYaw = 0.f;
  std::string packageId;
};

using SlotKey = EiemAnim::StageSlotKey;  // (AnimSessionId, base slotId)
struct ClipTrackFlags {
  bool hasPos = true;
  bool nonUnitScale = false;
};
struct ClipTrackFlagsEntry {
  const void* dataPtr = nullptr;
  uint64_t controlRev = ~uint64_t(0);
  std::vector<ClipTrackFlags> flags;
};
std::map<std::tuple<const void*, std::string, size_t>, ClipTrackFlagsEntry> clipTrackFlagsCache;
std::map<EiemAnim::StageSlotKey, SlotInstance> slots;

// A global LOD override must not release a primary or mirrored Stage actor.
// Called only during main-thread restoration, never from the per-object hot path.
bool OwnsNpcLod(void* target) noexcept {
  if (!target) return false;
  for (const auto& pair : slots) {
    bool owned = false;
    ForEachSlotInstanceConst(pair.second, [&](const SlotInstance& slot) {
      owned = owned || slot.npcLodAvatar.Get() == target || slot.npcLodCrowd.Get() == target;
    });
    if (owned) return true;
  }
  return false;
}

std::map<EiemAnim::AnimSessionId, StageAnchorState> stageAnchors;          // session -> base anchor
std::map<EiemAnim::AnimSessionId, StageAnchorState> stageEffectiveAnchors; // session -> post-transform live anchor
std::map<EiemAnim::AnimSessionId, FollowingStageAnchor> followingStageAnchors; // session -> live follow anchor target
Ref weatherSrcRoot;
Ref weatherSrcRenderer;
Ref weatherSrcRendererGo;
std::vector<SquadEntry> cachedSquad;
std::map<std::string, std::string> discoveredGamePrefabs;    // canonical stem (e.g. chr_0005_chen) -> verified logical .prefab path
std::map<std::string, std::string> discoveredShortToStem;    // short codename (e.g. chen) -> canonical stem (chr_0005_chen)
std::set<std::string> probedShortCodes;                      // short codenames already probed via CheckExists
std::map<void*,Ref> liveOwnedAnimators;                       // weak identities for Animators currently driven by RuntimeStage
void ForgetOwnedAnimator(void* anim) noexcept {
  if (anim) liveOwnedAnimators.erase(anim);
}
void DetachChildrenOfObject(void* dyingGo) noexcept {
  if (!dyingGo || !RuntimeShapes::managedAlive || slots.empty() || !FullResourceReload::api.goTransform) return;
  void* dyingTr = nullptr;
  try {
    if (Alive(dyingGo)) dyingTr = Call(FullResourceReload::api.goTransform, dyingGo);
  } catch (...) {}
  for (auto& [k, primaryInst] : slots) {
    ForEachSlotInstance(primaryInst, [&](SlotInstance& child) {
      if (!child.unityParented) return;
      auto parentTr = child.unityParentTr.Get();
      bool match = !Alive(parentTr);
      if (!match && Alive(dyingTr)) {
        if (parentTr == dyingTr) {
          match = true;
        } else if (FullResourceReload::api.isChild) {
          try {
            void* args[] = {dyingTr};
            match = Scalar<unsigned char>(FullResourceReload::api.isChild, parentTr, args) != 0;
          } catch (...) {}
        }
      }
      if (!match) return;
      if (auto childRoot = child.root.Get(); Alive(childRoot)) {
        try {
          if (auto childTr = Call(FullResourceReload::api.goTransform, childRoot); Alive(childTr))
            SetTransformParent(childTr, nullptr);
        } catch (...) {}
      }
      child.unityParented = false;
      child.unityParentTr = {};
      child.isParentAttached = false;
      child.hasAppliedParentLocal = false;
      child.parentBoneTr = {};
      child.scaleInitialized = false;
    });
  }
}
void EnsureActiveRootIndex() noexcept;
bool IsOtherSlotRoot(void* candidateGo, void* selfRootGo) noexcept;
bool IsTransformUnderOtherSlotRoot(void* tr, void* selfRootGo) noexcept;
struct MajorNpcDescriptor {
  std::string templateId;
  std::string codename;
  std::string avatarTempletName;
  std::string avatarMeshName;
  std::string cpuAnimName;
  std::string templetPath;
  std::string meshPath;
  std::string cpuAnimPath;
  int templateType = 1;
};
bool tableOperatorsDiscovered = false;
bool foresightOperatorsDiscovered = false;
bool npcTablesDiscovered = false;
bool npcPrefabsDiscovered = false;
bool modelTableDiscovered = false;
bool iniPoolProbed = false;
bool tableWeaponsDiscovered = false;
std::set<std::string> majorNpcTemplates;
std::set<std::string> npcCorrCharTemplates;
std::map<std::string, MajorNpcDescriptor> discoveredMajorNpcs;
std::map<std::string, int> discoveredBestVariant;
inline bool HasPendingTableDiscovery() noexcept {
  return !tableOperatorsDiscovered || !foresightOperatorsDiscovered || !npcTablesDiscovered ||
         !modelTableDiscovered || !npcPrefabsDiscovered || !iniPoolProbed || !tableWeaponsDiscovered;
}
uint64_t discoveryOwnerRevision = ~uint64_t(0);
uint64_t discoveryGraphRevision = ~uint64_t(0);
int lastSquadRefreshFrame = -100;
uint64_t lastSquadOwnerRev = ~uint64_t(0);
uint64_t lastSquadMaterialCloneRev = ~uint64_t(0);
uint64_t lastSquadStoryRev = ~uint64_t(0);
uint64_t lastSquadGraphRev = ~uint64_t(0);
uint64_t lastSquadWorldNpcRev = ~uint64_t(0);
uint64_t choicesRevision = 1;
uint64_t publishedGlobalChoicesRev = ~uint64_t(0);
std::map<EiemAnim::BaseSlotKey, uint64_t> slotChoicesRevision;
int freeMovePublishCooldown = 0;
bool freeMoveDirtySave = false;
Ref lastMainCameraRef;
std::array<float, 3> lastCameraPos{0.f, 0.f, 0.f};
bool hasLastCameraPos = false;
int lastCameraPosSampledFrame = -1000;
int nullMainCamStreak = 0;
int32_t lastActiveSceneHandle = 0;
bool hasActiveSceneHandle = false;
Ref preUiWorldCamRef;
std::array<float, 3> preUiWorldCamPos{0.f, 0.f, 0.f};
bool hasPreUiWorldCamPos = false;
int32_t preUiSceneHandle = 0;
bool hasPreUiSceneHandle = false;
uint64_t sceneTransitionRevision = 0;
uint64_t seenNativeSceneEventRev = 0;
int lastSceneStateFrame = -1;
bool wasInLoadingTransition = false;
bool sceneTransitionActive = false;
bool wasUiActive = false;
void* ReadFieldPtr(void* obj, void* field) noexcept;

void* GetSquadManager() noexcept {
  try {
    if (api.getGamePlayer && api.playerSquadManagerField) {
      if (auto player = Call(api.getGamePlayer)) {
        if (auto sm = ReadFieldPtr(player, api.playerSquadManagerField)) return sm;
      }
    }
    if (FullResourceReload::api.world.field && (api.squadManagerField || api.getSquadManager)) {
      if (auto world = FullResourceReload::ReadManager(FullResourceReload::api.world)) {
        if (api.squadManagerField) return ReadFieldPtr(world, api.squadManagerField);
        if (api.getSquadManager) return Call(api.getSquadManager, world);
      }
    }
  } catch (...) {}
  return nullptr;
}
std::set<std::string> visibleSceneStems;
std::set<std::string> visibleSceneShortCodes;
std::vector<std::string> visibleSceneOrdered;

// Event-driven live actor registry (zero per-frame GetComponentsInChildren scene polling!).
// Populated incrementally ONLY when FullResourceReload::ownerRevision, RuntimeStory::ActorRevision,
// or cachedSquad changes; pruned immediately on OwnerReleasing / ForgetUIModel.
enum class ActorDomain { World, UI, NPC, Story };
struct CachedSkinEntry {
  Ref renderer;
  Ref go;
};
struct CachedSceneActor {
  Ref root;
  Ref animator;
  Ref anchorTransform;
  Ref npcAvatar;
  std::vector<CachedSkinEntry> skins;
  bool skinsScanned = false;
  int lastEmptySkinsScanFrame = -1000;
  uint64_t skinsOwnerRevision = ~uint64_t(0), skinsControlRevision = ~uint64_t(0);
  std::string path;
  std::string stem;
  std::string shortCode;
  std::string altKey;
  ActorDomain domain = ActorDomain::World;
  bool fromSquad = false;
};
std::map<void*, CachedSceneActor> actorRegistry;
std::map<std::string, std::vector<void*>> actorsByShortCode;
std::vector<void*> uiActorRoots;

void RebuildActorIndices() noexcept {
  actorsByShortCode.clear();
  uiActorRoots.clear();
  auto addIndex = [](const std::string& key, void* ptr) {
    if (key.empty() || !ptr) return;
    auto& vec = actorsByShortCode[key];
    if (std::find(vec.begin(), vec.end(), ptr) == vec.end()) vec.push_back(ptr);
  };
  for (const auto& [ptr, entry] : actorRegistry) {
    addIndex(entry.shortCode, ptr);
    addIndex(entry.stem, ptr);
    addIndex(entry.altKey, ptr);
    const auto strippedStem = StripNpcPrefix(entry.stem);
    if (!strippedStem.empty() && strippedStem != entry.stem) addIndex(strippedStem, ptr);
    if (!entry.altKey.empty()) {
      const auto strippedAlt = StripNpcPrefix(entry.altKey);
      if (!strippedAlt.empty() && strippedAlt != entry.altKey) addIndex(strippedAlt, ptr);
    }
    if (entry.domain == ActorDomain::UI) uiActorRoots.push_back(ptr);
  }
}
std::unordered_set<void*> nonCharacterRoots;
uint64_t nonCharSceneRev = ~uint64_t(0);
std::array<void*, 4> lastSquadEntities{nullptr, nullptr, nullptr, nullptr};
uint64_t actorRegistryOwnerRev = ~uint64_t(0);
uint64_t actorRegistryMaterialCloneRev = ~uint64_t(0);
uint64_t actorRegistryStoryRev = ~uint64_t(0);
uint64_t actorRegistrySquadRev = ~uint64_t(0);
uint64_t actorRegistryWorldNpcRev = ~uint64_t(0);
uint64_t squadSigRevision = 1;

bool IsInLoadingOrTransition() noexcept { return sceneTransitionActive; }
uint64_t SceneTransitionRevision() noexcept { return sceneTransitionRevision; }
bool HasVisibleSkinRenderer(void* rootGo) noexcept;
bool IsGameObjectActive(void* go) noexcept;
void RefreshActorRegistry(bool force = false) noexcept;
bool IsActorVisible(CachedSceneActor& actor) noexcept;

// Cached lightweight UI model probes (decoupled from actorRegistry so HasActiveUIModel()
// never populates actorRegistry and triggers 60Hz YieldToGame()/++spawnRevision storms).
struct CachedUiModelProbe {
  Ref root;
  bool classified = false;
  bool isCharacter = false;
  bool skinsScanned = false;
  uint64_t skinsOwnerRev = ~uint64_t(0);
  uint64_t skinsCtrlRev = ~uint64_t(0);
  int lastEmptySkinsFrame = -1000;
  std::vector<CachedSkinEntry> skins;
};
std::unordered_map<void*, CachedUiModelProbe> uiModelProbeCache;
uint64_t uiModelProbeOwnerRev = ~uint64_t(0);
uint64_t uiModelProbeSceneRev = ~uint64_t(0);
int lastHasAnyUiFrame = -1;
uint64_t lastHasAnyUiOwnerRev = ~uint64_t(0);
bool lastHasAnyUiResult = false;
int lastHasActiveUiFrame = -1;
uint64_t lastHasActiveUiOwnerRev = ~uint64_t(0);
uint64_t lastHasActiveUiCtrlRev = ~uint64_t(0);
bool lastHasActiveUiResult = false;

// True when ANY UI preview model (Character, Weapon, Enemy, Item, etc.) is active,
// so non-character UI screens that hide/swap Camera.main never false-trigger loading or map change.
bool HasAnyActiveUIModel() noexcept {
  if (!RuntimeShapes::managedAlive || FullResourceReload::liveUIModels.empty()) {
    lastHasAnyUiFrame = -1;
    lastHasAnyUiResult = false;
    return false;
  }
  const int curFrame = RuntimeShapes::lastFrame;
  const uint64_t curOwnerRev = FullResourceReload::ownerRevision;
  if (curFrame >= 0 && curFrame == lastHasAnyUiFrame && curOwnerRev == lastHasAnyUiOwnerRev)
    return lastHasAnyUiResult;
  bool result = false;
  for (const auto& [rootPtr, ui] : FullResourceReload::liveUIModels) {
    auto r = ui.root.Get();
    if (Alive(r) && IsGameObjectActive(r)) { result = true; break; }
  }
  lastHasAnyUiFrame = curFrame;
  lastHasAnyUiOwnerRev = curOwnerRev;
  lastHasAnyUiResult = result;
  return result;
}

bool HasActiveUIModel() noexcept;
bool HasActiveUIPlayback(const std::string& packageId) noexcept {
  if (packageId.empty() || slots.empty()) return false;
  for (const auto& [k, inst] : slots) {
    if (inst.ownerPackage != packageId) continue;
    bool found = false;
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.active && si.isUiActor && si.display && Alive(si.root.Get())) found = true;
    });
    if (found) return true;
  }
  return false;
}
bool IsSpawnedOrRetiredRoot(void* go) noexcept;

bool HasLiveAnimators() noexcept {
  while(!liveOwnedAnimators.empty()) {
    const auto it=liveOwnedAnimators.begin();
    if(it->second.Get()==it->first)return true;
    liveOwnedAnimators.erase(it);
  }
  return false;
}
bool OwnsLiveAnimator(void* animator) noexcept {
  const auto it=liveOwnedAnimators.find(animator);
  if(it==liveOwnedAnimators.end())return false;
  if(it->second.Get()==animator)return true;
  liveOwnedAnimators.erase(it);
  return false;
}
bool HasAnyActiveStage() noexcept {
  if (slots.empty()) return false;
  for (const auto& [k, inst] : slots) {
    bool found = false;
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.active) found = true;
    });
    if (found) return true;
  }
  return false;
}
// Per-frame O(1) root & animator indices for IsRootStageActive / IsRootDisplayActive /
// AnimatedBonesForRoot / IsOtherSlotRoot / IsSpawnedOrRetiredRoot / IsAnimatorSpawned
// (eliminates O(Roots * Slots) scans and O(Groups * Slots) RootContains storms).
std::unordered_map<void*, const SlotInstance*> activeRootIndex;
std::unordered_set<void*> activeSlotRootSet;
std::unordered_map<void*, void*> activeSlotTrToGo;
std::unordered_set<void*> spawnedRootSet;
std::unordered_set<void*> spawnedRootTrSet;
std::unordered_set<void*> spawnedAnimatorSet;
int activeRootIndexFrame = -1;
uint64_t activeRootIndexSpawnRev = ~uint64_t(0);
size_t activeRootIndexSlotsCount = 0;
int lastPosePinnedFrame = -1;

void InvalidateActiveRootIndex() noexcept {
  activeRootIndex.clear();
  activeSlotRootSet.clear();
  activeSlotTrToGo.clear();
  spawnedRootSet.clear();
  spawnedRootTrSet.clear();
  spawnedAnimatorSet.clear();
  activeRootIndexFrame = -1;
}

void EnsureActiveRootIndex() noexcept {
  const int curFrame = RuntimeShapes::lastFrame;
  if (activeRootIndexFrame == curFrame &&
      activeRootIndexSpawnRev == spawnRevision &&
      activeRootIndexSlotsCount == slots.size()) {
    return;
  }
  activeRootIndex.clear();
  activeSlotRootSet.clear();
  activeSlotTrToGo.clear();
  spawnedRootSet.clear();
  spawnedRootTrSet.clear();
  spawnedAnimatorSet.clear();
  activeRootIndexFrame = curFrame;
  activeRootIndexSpawnRev = spawnRevision;
  activeRootIndexSlotsCount = slots.size();
  auto recordRootTr = [](void* go, void* cachedTr, std::unordered_map<void*, void*>* trMap,
                         std::unordered_set<void*>* trSet) noexcept {
    void* tr = Alive(cachedTr) ? cachedTr : nullptr;
    if (!tr && Alive(go) && FullResourceReload::api.goTransform) {
      try { tr = Call(FullResourceReload::api.goTransform, go); } catch (...) {}
    }
    if (Alive(tr)) {
      if (trMap) trMap->try_emplace(tr, go);
      if (trSet) trSet->insert(tr);
    }
  };
  for (const auto& [k, inst] : slots) {
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.isSpawned) {
        if (void* r = si.root.Get(); Alive(r)) {
          spawnedRootSet.insert(r);
          void* cachedTr = (si.placementOwnerGo == r) ? si.placementTr.Get() : nullptr;
          recordRootTr(r, cachedTr, nullptr, &spawnedRootTrSet);
        }
        if (si.active) {
          if (void* a = si.animator.Get()) spawnedAnimatorSet.insert(a);
        }
      }
      if (!si.active) return;
      if (void* r = si.root.Get(); Alive(r)) {
        activeRootIndex.try_emplace(r, &si);
        activeSlotRootSet.insert(r);
        void* cachedTr = (si.placementOwnerGo == r) ? si.placementTr.Get() : nullptr;
        recordRootTr(r, cachedTr, &activeSlotTrToGo, nullptr);
      }
      if (si.display) {
        if (void* dr = si.display->root.Get(); Alive(dr)) {
          activeSlotRootSet.insert(dr);
          void* cachedTr = (si.placementOwnerGo == dr) ? si.placementTr.Get() : nullptr;
          recordRootTr(dr, cachedTr, &activeSlotTrToGo, nullptr);
        }
      }
    });
  }
}

bool IsOtherSlotRoot(void* candidateGo, void* selfRootGo) noexcept {
  if (!candidateGo || candidateGo == selfRootGo || slots.empty()) return false;
  EnsureActiveRootIndex();
  return activeSlotRootSet.count(candidateGo) != 0;
}

bool IsTransformUnderOtherSlotRoot(void* tr, void* selfRootGo) noexcept {
  if (!Alive(tr) || !selfRootGo || slots.size() <= 1) return false;
  EnsureActiveRootIndex();
  if (activeSlotRootSet.size() <= 1) return false;
  if (UnityApi::trGetParentIcall && !activeSlotTrToGo.empty()) {
    void* cur = tr;
    for (int depth = 0; depth < 64 && cur; ++depth) {
      if (auto it = activeSlotTrToGo.find(cur); it != activeSlotTrToGo.end()) {
        return it->second != selfRootGo;
      }
      cur = UnityApi::trGetParentIcall(cur);
    }
    return false;
  }
  if (!FullResourceReload::api.parent || !FullResourceReload::api.componentGo) return false;
  try {
    void* cur = tr;
    for (int depth = 0; depth < 64 && Alive(cur); ++depth) {
      void* go = Call(FullResourceReload::api.componentGo, cur);
      if (go == selfRootGo) return false;
      if (IsOtherSlotRoot(go, selfRootGo)) return true;
      cur = Call(FullResourceReload::api.parent, cur);
    }
  } catch (...) {}
  return false;
}

bool IsSpawnedOrRetiredRoot(void* go) noexcept {
  if (!go) return false;
  if (IsRetiredSpawnedRoot(go)) return true;
  if (slots.empty()) return false;
  EnsureActiveRootIndex();
  if (spawnedRootSet.empty()) return false;
  if (spawnedRootSet.count(go)) return true;
  if (UnityApi::trGetParentIcall && FullResourceReload::api.goTransform && !spawnedRootTrSet.empty()) {
    try {
      void* tr = Call(FullResourceReload::api.goTransform, go);
      for (int depth = 0; tr && depth < 16; ++depth) {
        if (spawnedRootTrSet.count(tr)) return true;
        tr = UnityApi::trGetParentIcall(tr);
      }
    } catch (...) {}
    return false;
  }
  for (void* r : spawnedRootSet) {
    if (Alive(r) && Alive(go) && FullResourceReload::api.isChild && FullResourceReload::api.goTransform) {
      try {
        if (FullResourceReload::RootContains(r, go)) return true;
      } catch (...) {}
    }
  }
  return false;
}

bool IsRootStageActive(void* rootGo) noexcept {
  if (!rootGo || slots.empty()) return false;
  EnsureActiveRootIndex();
  auto it = activeRootIndex.find(rootGo);
  return it != activeRootIndex.end() && it->second && it->second->active;
}
bool IsRootDisplayActive(void* rootGo) noexcept {
  if (!rootGo || slots.empty()) return false;
  EnsureActiveRootIndex();
  auto it = activeRootIndex.find(rootGo);
  if (it == activeRootIndex.end()) return false;
  const auto& si = *it->second;
  return si.active && !si.isSpawned && si.display && si.display->ReadyOrPrepared();
}
const std::set<void*>* AnimatedBonesForRoot(void* rootGo) noexcept {
  if (!rootGo || slots.empty()) return nullptr;
  EnsureActiveRootIndex();
  auto it = activeRootIndex.find(rootGo);
  if (it == activeRootIndex.end()) return nullptr;
  const auto& si = *it->second;
  return (si.active && !si.lastKeyedSources.empty()) ? &si.lastKeyedSources : nullptr;
}
bool IsAnimatorSpawned(void* animator) noexcept {
  if (!animator || slots.empty()) return false;
  EnsureActiveRootIndex();
  return spawnedAnimatorSet.count(animator) != 0;
}
inline uint64_t SpawnedGamePrefabHash(const SpawnedGamePrefab& spawn) noexcept {
  uint64_t hash = 0;
  void* pathHashObj = spawn.isNpcAvatar ? spawn.npcMeshLease.pathHash.Get() : spawn.lease.pathHash.Get();
  if (pathHashObj && FullResourceReload::api.pathHashField)
    il2cpp_field_get_value(pathHashObj, FullResourceReload::api.pathHashField, &hash);
  return hash;
}
inline const std::string& SpawnedGamePrefabReloadPath(const SpawnedGamePrefab& spawn) noexcept {
  return (spawn.isNpcAvatar && !spawn.npcMeshPath.empty()) ? spawn.npcMeshPath : spawn.logicalPath;
}
void CollectCachedSquadCharacters(std::set<std::string>& out) {
  for (const auto& sq : cachedSquad) {
    if (Alive(sq.root.Get()) && !sq.code.empty())
      out.insert(EiemCharacterMods::ShortCharacterCode(sq.code));
  }
}
void CollectActiveSquadShortCodes(std::array<std::string, 4>& out) noexcept {
  out.fill({});
  for (const auto& sq : cachedSquad) {
    if (sq.slotIndex < 0 || sq.slotIndex >= 4) continue;
    if (!Alive(sq.root.Get()) || sq.code.empty()) continue;
    out[size_t(sq.slotIndex)] = EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(sq.code));
  }
}
void ForEachActiveSlotRoot(void (*cb)(void* ctx, void* root, const char* code), void* ctx) noexcept {
  if (!cb || slots.empty()) return;
  for (const auto& [k, inst] : slots) {
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.active) cb(ctx, si.root.Get(), si.metrics.code.c_str());
    });
  }
}
void ForEachSpawnedSlotClothSource(
    void (*cb)(void* ctx, const Ref& root, const Ref& animator, const std::string& stagePath),
    void* ctx) {
  if (!cb || slots.empty()) return;
  for (const auto& [key, primary] : slots) {
    ForEachSlotInstanceConst(primary, [&](const SlotInstance& inst) {
      if (!inst.active || !inst.isSpawned || !Alive(inst.root.Get())) return;
      std::string stagePath;
      if (inst.gameSpawn && inst.gameSpawn->isNpcAvatar && !inst.gameSpawn->charId.empty()) {
        stagePath = "assets/beyond/dynamicassets/gameplay/actors/postmodels/npc/" + inst.gameSpawn->charId + "_postmodel.prefab";
      } else if (inst.gameSpawn && !inst.gameSpawn->logicalPath.empty()) stagePath = inst.gameSpawn->logicalPath;
      else if (!inst.metrics.code.empty()) {
        const auto shortCode = EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(inst.metrics.code));
        if (!shortCode.empty())
          stagePath = "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0000_" + shortCode + "_postmodel.prefab";
      } else if (!inst.metrics.authorId.empty()) {
        std::string safeAuthor;
        for (unsigned char ch : inst.metrics.authorId) {
          if (std::isalnum(ch)) safeAuthor.push_back(char(std::tolower(ch)));
        }
        if (!safeAuthor.empty())
          stagePath = "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/chr_0000_" + safeAuthor + "_postmodel.prefab";
      }
      if (!stagePath.empty()) cb(ctx, inst.root, inst.animator, stagePath);
    });
  }
}
void ForEachGameSpawnForReload(
    void (*cb)(void* ctx, uint64_t hash, void* instance, const std::string& logicalPath),
    void* ctx) {
  if (!cb || slots.empty()) return;
  for (const auto& [key, primary] : slots) {
    ForEachSlotInstanceConst(primary, [&](const SlotInstance& slot) {
      if (!slot.gameSpawn) return;
      const auto& spawn = *slot.gameSpawn;
      const auto& reloadPath = SpawnedGamePrefabReloadPath(spawn);
      // Only emit true .prefab paths for Prefab reload (NPC avatar .asset mesh descriptors
      // are reloaded via NpcModOverlay, not PrefabProxy cache invalidation!).
      if (reloadPath.size() < 7) return;
      const auto tail = EiemCharacterMods::LowerAscii(reloadPath.substr(reloadPath.size() - 7));
      if (tail != ".prefab") return;
      cb(ctx, SpawnedGamePrefabHash(spawn), spawn.instance.Get(), reloadPath);
    });
  }
}
void ReleaseSpawnedForReloadIf(
    const DemandLoadingProbe::InstalledGeneration& candidate,
    bool (*gameAffected)(void* ctx, uint64_t hash, const std::string& logicalPath),
    void* ctx) {
  bool released = false;
  auto checkSlotAffected = [&](SlotInstance& inst) -> bool {
    bool affected = inst.gameSpawn && gameAffected &&
                    gameAffected(ctx, SpawnedGamePrefabHash(*inst.gameSpawn), SpawnedGamePrefabReloadPath(*inst.gameSpawn));
    if (auto& sp = inst.authorSpawn) {
      try {
        const std::string& ownerMod = sp->source.sourceMod.empty() ? inst.ownerPackage : sp->source.sourceMod;
        const auto& program = candidate.authors.at(ownerMod)->package.program;
        Require(bool(program), "author stage program removed");
        auto pfIt = program->actorPrefabs.find(sp->prefabId);
        Require(pfIt != program->actorPrefabs.end(), "author prefab removed");
        auto prefabCopy = pfIt->second;
        if (prefabCopy.sourcePackage.empty()) prefabCopy.sourcePackage = ownerMod;
        if (ResolveAuthorPrefabSource(candidate, inst.ownerPackage, prefabCopy) == sp->source)
          sp->generation = candidate.serial;
        else affected = true;
      } catch (const std::exception&) { affected = true; }
    }
    return affected;
  };
  for (auto& [k, inst] : slots) {
    if (checkSlotAffected(inst)) {
      inst.ReleaseAll();
      inst.metrics = {};
      released = true;
      continue;
    }
    for (auto mit = inst.mirrorInstances.begin(); mit != inst.mirrorInstances.end();) {
      if (mit->second && checkSlotAffected(*mit->second)) {
        mit->second->ReleaseAll();
        mit = inst.mirrorInstances.erase(mit);
        released = true;
      } else {
        ++mit;
      }
    }
  }
  if (released) ++spawnRevision;
  PumpPendingLeaseDisposals();
}
bool HasStagePackage(const std::string& packageId) noexcept {
  if (packageId.empty()) return false;
  for (const auto& [sid, a] : stageEffectiveAnchors) {
    if (a.packageId == packageId && a.latched && !a.isUiOnly) return true;
  }
  for (const auto& [sid, a] : stageAnchors) {
    if (a.packageId == packageId && a.latched && !a.isUiOnly) return true;
  }
  return false;
}
bool HasAnyStagePackage(const std::string& packageId) noexcept {
  if (packageId.empty()) return false;
  if (HasActiveUIPlayback(packageId)) return true;
  for (const auto& [sid, a] : stageEffectiveAnchors) {
    if (a.packageId == packageId && a.latched) return true;
  }
  for (const auto& [sid, a] : stageAnchors) {
    if (a.packageId == packageId && a.latched) return true;
  }
  return false;
}
bool HasFollowingStage(const std::string& packageId) noexcept {
  if (packageId.empty() || followingStageAnchors.empty()) return false;
  for (const auto& [sid, a] : followingStageAnchors) {
    if (a.packageId == packageId && Alive(a.targetTransform.Get())) return true;
  }
  return false;
}
bool HasFollowingStage(EiemAnim::AnimSessionId sessionId) noexcept {
  if (!sessionId || followingStageAnchors.empty()) return false;
  auto it = followingStageAnchors.find(sessionId);
  return it != followingStageAnchors.end() && Alive(it->second.targetTransform.Get());
}
struct FrameCameraCache {
  int frame = -2;
  bool hasCam = false;
  bool hasPos = false;
  void* cam = nullptr;
  std::array<float, 3> pos{0.f, 0.f, 0.f};
  std::array<float, 3> fwd{0.f, 0.f, 1.f};
  std::array<float, 3> fwdFlat{0.f, 0.f, 1.f};
  std::array<float, 3> rightFlat{1.f, 0.f, 0.f};
} frameCam;
Ref cachedCamObjRef;
Ref cachedCamTrRef;

const FrameCameraCache& EnsureFrameCamera() noexcept {
  const int curFrame = RuntimeShapes::lastFrame;
  if (curFrame >= 0 && frameCam.frame == curFrame) return frameCam;
  frameCam = FrameCameraCache{};
  frameCam.frame = curFrame;
  if (!api.getMainCamera) return frameCam;
  try {
    auto cam = Call(api.getMainCamera, nullptr);
    if (!Alive(cam)) return frameCam;
    frameCam.cam = cam;
    frameCam.hasCam = true;
    void* camTr = nullptr;
    if (cachedCamObjRef.Get() == cam) {
      camTr = cachedCamTrRef.Get();
      if (!Alive(camTr)) camTr = nullptr;
    }
    if (!camTr && RuntimeGameBones::api.componentTransform) {
      camTr = Call(RuntimeGameBones::api.componentTransform, cam);
      if (Alive(camTr)) {
        cachedCamObjRef = Ref::Make(cam, true);
        cachedCamTrRef = Ref::Make(camTr, true);
      }
    }
    if (Alive(camTr)) {
      std::array<float, 3> pos{0.f, 0.f, 0.f};
      bool gotPos = false;
      if (UnityApi::trWorldPosGetIcall) {
        ::Vector3 v{};
        UnityApi::trWorldPosGetIcall(camTr, &v);
        pos = {v.x, v.y, v.z};
        gotPos = true;
      } else if (api.getPos) {
        pos = RuntimeBones::ReadWorldPos(camTr, api.getPos);
        gotPos = true;
      }
      if (gotPos && std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2])) {
        frameCam.pos = pos;
        frameCam.hasPos = true;
      }
      if (UnityApi::trWorldRotGetIcall || api.getRot) {
        std::array<float, 4> rawRot{0.f, 0.f, 0.f, 1.f};
        if (UnityApi::trWorldRotGetIcall) {
          ::Quaternion rq{};
          UnityApi::trWorldRotGetIcall(camTr, &rq);
          rawRot = {rq.x, rq.y, rq.z, rq.w};
        } else {
          rawRot = RuntimeBones::ReadWorldRot(camTr, api.getRot);
        }
        const auto q = EiemContactIk::QuatNormalize(rawRot);
        frameCam.fwd = EiemContactIk::QuatRotate(q, {0.f, 0.f, 1.f});
        auto fwdFlat = frameCam.fwd;
        fwdFlat[1] = 0.f;
        const float fl = std::sqrt(fwdFlat[0] * fwdFlat[0] + fwdFlat[2] * fwdFlat[2]);
        if (fl > 1e-4f) {
          frameCam.fwdFlat = {fwdFlat[0] / fl, 0.f, fwdFlat[2] / fl};
          frameCam.rightFlat = {frameCam.fwdFlat[2], 0.f, -frameCam.fwdFlat[0]};
        }
      }
    }
  } catch (...) {}
  return frameCam;
}

void* CachedPlacementTransform(SlotInstance& inst) noexcept {
  void* ownerGo = nullptr;
  if (inst.display && Alive(inst.display->root.Get())) ownerGo = inst.display->root.Get();
  else if (inst.isSpawned && Alive(inst.root.Get())) ownerGo = inst.root.Get();
  if (!ownerGo) return nullptr;
  if (inst.placementOwnerGo == ownerGo) {
    if (auto tr = inst.placementTr.Get(); Alive(tr)) return tr;
  }
  if (!FullResourceReload::api.goTransform) return nullptr;
  try {
    auto tr = Call(FullResourceReload::api.goTransform, ownerGo);
    if (Alive(tr)) {
      inst.placementOwnerGo = ownerGo;
      inst.placementTr = Ref::Make(tr, false);
      return tr;
    }
  } catch (...) {}
  return nullptr;
}

bool TryGetCameraTransform(std::array<float, 3>& outPos,
                           std::array<float, 3>& outFwdFlat,
                           std::array<float, 3>& outRightFlat) noexcept {
  outPos = {0.f, 0.f, 0.f};
  outFwdFlat = {0.f, 0.f, 1.f};
  outRightFlat = {1.f, 0.f, 0.f};
  const auto& fc = EnsureFrameCamera();
  if (!fc.hasPos) return false;
  outPos = fc.pos;
  outFwdFlat = fc.fwdFlat;
  outRightFlat = fc.rightFlat;
  return true;
}
bool TryGetSessionAnchorPos(EiemAnim::AnimSessionId sessionId, std::array<float, 3>& outPos) noexcept {
  if (!sessionId) return false;
  if (auto it = stageEffectiveAnchors.find(sessionId);
      it != stageEffectiveAnchors.end() && it->second.latched && !it->second.isUiOnly) {
    outPos = it->second.pos;
    return true;
  }
  if (auto it = stageAnchors.find(sessionId);
      it != stageAnchors.end() && it->second.latched && !it->second.isUiOnly) {
    outPos = it->second.pos;
    return true;
  }
  return false;
}
bool TryGetPackageNearestAnchorPos(const std::string& pkgId, const std::array<float, 3>& refPos,
                                   std::array<float, 3>& outPos) noexcept {
  bool found = false;
  float bestD2 = FLT_MAX;
  auto scan = [&](const std::map<EiemAnim::AnimSessionId, StageAnchorState>& map) {
    for (const auto& [sid, a] : map) {
      if (a.packageId != pkgId || !a.latched || a.isUiOnly) continue;
      const float dx = a.pos[0] - refPos[0];
      const float dy = a.pos[1] - refPos[1];
      const float dz = a.pos[2] - refPos[2];
      const float d2 = dx * dx + dy * dy + dz * dz;
      if (d2 < bestD2) {
        bestD2 = d2;
        outPos = a.pos;
        found = true;
      }
    }
  };
  scan(stageEffectiveAnchors);
  if (!found) scan(stageAnchors);
  return found;
}
float WrapYawDeg(float deg) noexcept {
  if (!std::isfinite(deg)) return 0.f;
  deg = std::fmod(deg, 360.f);
  if (deg > 180.f) deg -= 360.f;
  if (deg < -180.f) deg += 360.f;
  return deg;
}
std::vector<void*> CollectExcludedGroundTransforms() noexcept {
  std::vector<void*> excluded;
  if (!FullResourceReload::api.goTransform) return excluded;
  std::set<void*> seen;
  auto pushHierarchy = [&](void* go) {
    if (!Alive(go)) return;
    try {
      void* tr = Call(FullResourceReload::api.goTransform, go);
      if (!Alive(tr)) return;
      if (seen.insert(tr).second) excluded.push_back(tr);
      // Walk up to the actor's parent Entity / CharacterController wrapper (up to 3 hops,
      // stopping before scene-wide containers with > 16 direct children) so raycasts never
      // hit the character's own capsule collider.
      if (FullResourceReload::api.parent && FullResourceReload::api.childCount) {
        void* cur = tr;
        for (int hop = 0; hop < 3; ++hop) {
          void* parent = Call(FullResourceReload::api.parent, cur);
          if (!Alive(parent)) break;
          const int siblings = Scalar<int>(FullResourceReload::api.childCount, parent);
          if (siblings <= 0 || siblings > 16) break;
          if (seen.insert(parent).second) excluded.push_back(parent);
          cur = parent;
        }
      }
    } catch (...) {}
  };
  for (const auto& [k, inst] : slots) {
    if (inst.active) pushHierarchy(inst.root.Get());
  }
  for (const auto& sq : cachedSquad) pushHierarchy(sq.root.Get());
  return excluded;
}

bool StageGroundSnapEnabled(const std::string& pkgId, const std::string& stageId) noexcept {
  if (const auto* st = RuntimeControls::FindStageDef(pkgId, stageId)) return st->groundSnap;
  return true;
}

bool ApplyTransformCommand(EiemAnim::AnimSessionId sessionId,
                           EiemAnim::StageTransformOp op, double value) noexcept {
  auto* session = RuntimeControls::stageEngine.FindSession(sessionId);
  if (!session || !session->stage || !RuntimeControls::StageAllowTransform(*session)) return false;
  auto& tf = session->stage->transform;
  const auto before = tf;
  const bool groupFollow = RuntimeControls::FollowMainActorForSession(*session);
  const bool groundSnap = StageGroundSnapEnabled(session->package, session->stage->stageId);
  using Op = EiemAnim::StageTransformOp;
  switch (op) {
    case Op::Reset:
      tf = {};
      break;
    case Op::SnapGround:
      if (auto aIt = stageAnchors.find(sessionId); aIt != stageAnchors.end() && aIt->second.latched) {
        const auto off = groupFollow
                             ? EiemContactIk::QuatRotate(aIt->second.rot, {tf.dx, 0.f, tf.dz})
                             : std::array<float, 3>{tf.dx, 0.f, tf.dz};
        const float wx = aIt->second.pos[0] + off[0];
        const float wz = aIt->second.pos[2] + off[2];
        const float refY = aIt->second.pos[1] + tf.dy;
        float snappedY = refY;
        if (RuntimeStageGizmo::SampleGroundY(wx, refY, wz, CollectExcludedGroundTransforms(), snappedY)) {
          tf.dy = std::clamp(snappedY - aIt->second.pos[1], -10.f, 20.f);
        }
      }
      break;
    case Op::SetDx:
      if (!std::isfinite(value)) return false;
      tf.dx = float(std::clamp(value, -50.0, 50.0));
      break;
    case Op::SetDy:
      if (!std::isfinite(value)) return false;
      tf.dy = float(std::clamp(value, -10.0, 20.0));
      break;
    case Op::SetDz:
      if (!std::isfinite(value)) return false;
      tf.dz = float(std::clamp(value, -50.0, 50.0));
      break;
    case Op::SetYaw:
      if (!std::isfinite(value)) return false;
      tf.yawDeg = WrapYawDeg(float(value));
      break;
    case Op::NudgeForward:
    case Op::NudgeRight: {
      if (!std::isfinite(value)) return false;
      std::array<float, 3> camPos{}, camFwd{0.f, 0.f, 1.f}, camRight{1.f, 0.f, 0.f};
      TryGetCameraTransform(camPos, camFwd, camRight);
      const auto& dir = (op == Op::NudgeForward) ? camFwd : camRight;
      const float step = float(std::clamp(value, -10.0, 10.0));
      std::array<float, 3> delta{dir[0] * step, 0.f, dir[2] * step};
      if (groupFollow) {
        if (auto aIt = stageAnchors.find(sessionId); aIt != stageAnchors.end() && aIt->second.latched)
          delta = EiemContactIk::QuatRotate(EiemContactIk::QuatConj(aIt->second.rot), delta);
      }
      tf.dx = std::clamp(tf.dx + delta[0], -50.f, 50.f);
      tf.dz = std::clamp(tf.dz + delta[2], -50.f, 50.f);
      if (groundSnap) {
        if (auto aIt = stageAnchors.find(sessionId); aIt != stageAnchors.end() && aIt->second.latched) {
          const auto off = groupFollow
                               ? EiemContactIk::QuatRotate(aIt->second.rot, {tf.dx, 0.f, tf.dz})
                               : std::array<float, 3>{tf.dx, 0.f, tf.dz};
          const float wx = aIt->second.pos[0] + off[0];
          const float wz = aIt->second.pos[2] + off[2];
          const float refY = aIt->second.pos[1] + tf.dy;
          float snappedY = refY;
          if (RuntimeStageGizmo::SampleGroundY(wx, refY, wz, CollectExcludedGroundTransforms(), snappedY)) {
            tf.dy = std::clamp(snappedY - aIt->second.pos[1], -10.f, 20.f);
          }
        }
      }
      break;
    }
    case Op::SnapFront: {
      std::array<float, 3> camPos{}, camFwd{0.f, 0.f, 1.f}, camRight{1.f, 0.f, 0.f};
      if (TryGetCameraTransform(camPos, camFwd, camRight)) {
        auto aIt = stageAnchors.find(sessionId);
        if (aIt != stageAnchors.end() && aIt->second.latched) {
          const float dist = (std::isfinite(value) && value > 0.5 && value <= 10.0) ? float(value) : 2.6f;
          const std::array<float, 3> targetPos{camPos[0] + camFwd[0] * dist, aIt->second.pos[1],
                                               camPos[2] + camFwd[2] * dist};
          std::array<float, 3> delta{targetPos[0] - aIt->second.pos[0], 0.f, targetPos[2] - aIt->second.pos[2]};
          if (groupFollow)
            delta = EiemContactIk::QuatRotate(EiemContactIk::QuatConj(aIt->second.rot), delta);
          tf.dx = std::clamp(delta[0], -50.f, 50.f);
          tf.dz = std::clamp(delta[2], -50.f, 50.f);
          if (groundSnap) {
            float snappedY = aIt->second.pos[1] + tf.dy;
            if (RuntimeStageGizmo::SampleGroundY(targetPos[0], snappedY, targetPos[2],
                                                 CollectExcludedGroundTransforms(), snappedY)) {
              tf.dy = std::clamp(snappedY - aIt->second.pos[1], -10.f, 20.f);
            }
          }
          const auto baseFwd = EiemContactIk::QuatRotate(aIt->second.rot, {0.f, 0.f, 1.f});
          const float baseYaw = std::atan2(baseFwd[0], baseFwd[2]) * (180.f / 3.14159265358979323846f);
          const float wantYaw = std::atan2(-camFwd[0], -camFwd[2]) * (180.f / 3.14159265358979323846f);
          tf.yawDeg = WrapYawDeg(wantYaw - baseYaw);
        }
      }
      break;
    }
    default:
      return false;
  }
  return tf != before;
}

void* ReadFieldPtr(void* obj, void* field) noexcept {
  void* out = nullptr;
  if (obj && field) il2cpp_field_get_value(obj, field, &out);
  return out;
}

bool CheckGameResourceExists(const std::string& path) noexcept {
  if (path.empty()) return false;
  if (api.checkExists && FullResourceReload::api.rootCategory.Data()) {
    try {
      auto s = Ref::Make(il2cpp_string_new(path.c_str()), false);
      void* args[] = {s.Get(), FullResourceReload::api.rootCategory.Data()};
      if (Scalar<unsigned char>(api.checkExists, nullptr, args) != 0) return true;
    } catch (...) {}
  }
  return false;
}

} } // namespace Entry::RuntimeStage
#include "eiem_entry_stage_catalog.h"
namespace Entry { namespace RuntimeStage {
std::vector<uint64_t> CollectNpcSubMeshPathHashes(void* meshSo) noexcept {
  std::vector<uint64_t> out;
  if (!Alive(meshSo) || !api.npcMeshGetAllSlots || !api.npcSlotListItemsField ||
      !api.npcSlotListSizeField || !api.npcSubMeshPathHashField) {
    return out;
  }
  struct CachedNpcMeshHashes {
    Ref so;
    std::vector<uint64_t> hashes;
  };
  static std::unordered_map<void*, CachedNpcMeshHashes> cache;
  if (auto it = cache.find(meshSo); it != cache.end()) {
    if (it->second.so.Get() == meshSo) return it->second.hashes;
    cache.erase(it);
  }
  try {
    auto slotList = Ref::Make(Call(api.npcMeshGetAllSlots, meshSo), false);
    if (!slotList.Get()) return out;
    int32_t slotCount = 0;
    il2cpp_field_get_value(slotList.Get(), api.npcSlotListSizeField, &slotCount);
    if (slotCount <= 0) return out;
    void* itemsArr = ReadFieldPtr(slotList.Get(), api.npcSlotListItemsField);
    auto slotsVec = FullResourceReload::ReferenceArray(itemsArr);
    const size_t nSlots = (std::min)(size_t(slotCount), slotsVec.size());
    for (size_t si = 0; si < nSlots; ++si) {
      void* lodAsset = slotsVec[si];
      if (!lodAsset) continue;
      for (void* subField : api.npcLodSubMeshes) {
        if (!subField) continue;
        void* subArr = ReadFieldPtr(lodAsset, subField);
        if (!subArr) continue;
        for (void* subInfo : FullResourceReload::ReferenceArray(subArr)) {
          if (!subInfo) continue;
          uint64_t h = 0;
          il2cpp_field_get_value(subInfo, api.npcSubMeshPathHashField, &h);
          if (h != 0) out.push_back(h);
        }
      }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    if (cache.size() >= 2048) {
      for (auto it = cache.begin(); it != cache.end();) {
        if (!Alive(it->second.so.Get())) it = cache.erase(it);
        else ++it;
      }
      if (cache.size() >= 2048) cache.clear();
    }
    cache.emplace(meshSo, CachedNpcMeshHashes{Ref::Make(meshSo, true), out});
  } catch (...) {
    out.clear();
  }
  return out;
}
bool BaseBlocked() noexcept {
  return !active.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.stopping.load(std::memory_order_relaxed) ||
         RuntimeControls::SuspendForVideoCg();
}

bool Blocked() noexcept {
  return BaseBlocked() || RuntimeControls::ProtectNativeCamera();
}

void ResetModeBindings(const std::string& pkgId) noexcept {
  bool released = false;
  for (auto it = slots.begin(); it != slots.end();) {
    if (it->second.ownerPackage == pkgId) {
      it->second.ReleaseAll();
      it = slots.erase(it);
      released = true;
    } else {
      ++it;
    }
  }
  for (auto it = stageAnchors.begin(); it != stageAnchors.end();) {
    if (it->second.packageId == pkgId) it = stageAnchors.erase(it);
    else ++it;
  }
  for (auto it = stageEffectiveAnchors.begin(); it != stageEffectiveAnchors.end();) {
    if (it->second.packageId == pkgId) it = stageEffectiveAnchors.erase(it);
    else ++it;
  }
  for (auto it = followingStageAnchors.begin(); it != followingStageAnchors.end();) {
    if (it->second.packageId == pkgId) it = followingStageAnchors.erase(it);
    else ++it;
  }
  auto& eng = RuntimeControls::stageEngine;
  if (eng.global.gizmoTarget) {
    const auto* s = eng.FindSession(*eng.global.gizmoTarget);
    if (!s || s->package == pkgId) {
      RuntimeStageGizmo::Hide();
      eng.global.gizmoTarget.reset();
    }
  }
  if (released) ++spawnRevision;
  PumpPendingLeaseDisposals();
}

// A stalled/paused clock does not trigger AdvanceStageSessions' scalar invalidation.
void StageScalarGateChanged(const std::string& package) noexcept {
  try {
    const auto player = RuntimeControls::animations.find(package);
    if (player != RuntimeControls::animations.end() && !player->second.trackOwners.empty())
      RuntimeControls::Changed(package);
  } catch (...) {
    // Story/scene cleanup must not unwind through a noexcept boundary.
  }
}

void ClearPendingPlacementOnSurvivingSessions() noexcept {
  auto& eng = RuntimeControls::stageEngine;
  eng.global.gizmoTarget.reset();
  for (auto& [sid, s] : eng.sessions) {
    if (s.stage && s.stage->pendingPlacement) {
      s.stage->pendingPlacement = false;
      s.clock.paused = false;
      if (!s.stage->waitingForLead) StageScalarGateChanged(s.package);
    }
  }
}

void YieldForStory() noexcept {
  // Always hide gizmo, clear gizmoTarget, and stop/release any session whose effective in_story
  // policy is Yield (default for Free Mode) plus any spawned stand-ins, so cutscenes/dialogs are
  // never obstructed. Pure-visual KeepLive Replace-mode sessions stay allowed to match live cutscene actors.
  RuntimeStageGizmo::Hide();
  auto& eng = RuntimeControls::stageEngine;
  ClearPendingPlacementOnSurvivingSessions();
  bool released = false;
  bool stoppedAny = false;
  std::set<EiemAnim::AnimSessionId> yieldedSessions;
  std::vector<EiemAnim::AnimSessionId> toRemove;
  for (const auto& [sid, s] : eng.sessions) {
    if (s.kind != EiemAnim::SessionKind::StageGroup || !s.stage) continue;
    const bool yields = RuntimeControls::StageYieldsInStory(s);
    const bool syncedToYielding = s.syncMaster && eng.FindSession(*s.syncMaster) &&
                                  RuntimeControls::StageYieldsInStory(*eng.FindSession(*s.syncMaster));
    if (yields || syncedToYielding) {
      yieldedSessions.insert(sid);
      toRemove.push_back(sid);
    }
  }
  for (auto sid : toRemove) {
    const auto* s = eng.FindSession(sid);
    const std::string pkgId = s ? s->package : std::string{};
    if (eng.RemoveStageSession(sid)) {
      if (!pkgId.empty()) RuntimeControls::Changed(pkgId);
      stoppedAny = true;
    }
  }
  for (auto it = slots.begin(); it != slots.end();) {
    const bool slotYields = yieldedSessions.count(it->first.session) != 0;
    if (slotYields || it->second.isSpawned || it->second.gameSpawn || it->second.authorSpawn) {
      it->second.ReleaseAll();
      it = slots.erase(it);
      released = true;
    } else {
      ++it;
    }
  }
  stageAnchors.clear();
  stageEffectiveAnchors.clear();
  followingStageAnchors.clear();
  weatherSrcRoot = {};
  weatherSrcRenderer = {};
  weatherSrcRendererGo = {};
  if (released) ++spawnRevision;
  PumpPendingLeaseDisposals();
  if (stoppedAny) RuntimeControls::PublishPanel();
}

void OnStoryExit() noexcept {
  if (!RuntimeShapes::managedAlive) return;
  RuntimeStageGizmo::Hide();
  ClearPendingPlacementOnSurvivingSessions();
  stageAnchors.clear();
  stageEffectiveAnchors.clear();
  followingStageAnchors.clear();
  weatherSrcRoot = {};
  weatherSrcRenderer = {};
  weatherSrcRendererGo = {};
  lastSquadRefreshFrame = -100;
  actorRegistryStoryRev = ~uint64_t(0);
  auto shouldRelease = [](const SlotInstance& si) noexcept {
    auto r = si.root.Get();
    return si.isStoryActor || !Alive(r) || !IsGameObjectActive(r);
  };
  bool anyMirrorReleased = false;
  std::set<std::pair<EiemAnim::AnimSessionId, void*>> releasedMirrorKeys;
  for (auto& [key, inst] : slots) {
    if (inst.isSpawned) continue;
    for (auto mit = inst.mirrorInstances.begin(); mit != inst.mirrorInstances.end();) {
      if (!mit->second || shouldRelease(*mit->second)) {
        releasedMirrorKeys.insert({key.session, mit->first});
        if (mit->second) {
          if (auto a = mit->second->animator.Get()) liveOwnedAnimators.erase(a);
          mit->second->ReleaseAll();
        }
        mit = inst.mirrorInstances.erase(mit);
        anyMirrorReleased = true;
      } else {
        ++mit;
      }
    }
    if (shouldRelease(inst)) {
      if (auto a = inst.animator.Get()) liveOwnedAnimators.erase(a);
      inst.ReleaseDisplay();
      inst.root = {};
      inst.animator = {};
      inst.active = false;
      anyMirrorReleased = true;
    }
  }
  if (!releasedMirrorKeys.empty()) {
    for (auto& [key, inst] : slots) {
      for (auto mit = inst.mirrorInstances.begin(); mit != inst.mirrorInstances.end();) {
        if (releasedMirrorKeys.count({key.session, mit->first})) {
          if (mit->second) mit->second->ReleaseAll();
          mit = inst.mirrorInstances.erase(mit);
          anyMirrorReleased = true;
        } else {
          ++mit;
        }
      }
    }
  }
  if (anyMirrorReleased) {
    InvalidateActiveRootIndex();
    ++spawnRevision;
  }
}

void OwnerReleasing(void* rootGo, bool skipSlots) noexcept {
  if (!rootGo) return;
  const bool deadKey = UnityApi::IsDeadReleasingKey(rootGo);
  // Unconditionally detach any Unity-parented child stage props under rootGo FIRST
  // so subsequent renderer walks on rootGo never retire a sibling prop's renderers.
  if (!deadKey) DetachChildrenOfObject(rootGo);
  if (weatherSrcRoot.Get() == rootGo) {
    weatherSrcRoot = {};
    weatherSrcRenderer = {};
    weatherSrcRendererGo = {};
  }
  nonCharacterRoots.erase(rootGo);
  if (!deadKey && !skipSlots && Alive(rootGo)) RestoreAndReleaseNpcModOverlay(rootGo);
  else ReleaseNpcModOverlay(rootGo, true);
  if (liveWorldNpcRoots.erase(rootGo) > 0) ++worldNpcRevision;
  if (!actorRegistry.empty()) {
    bool erasedReg = false;
    for (auto it = actorRegistry.begin(); it != actorRegistry.end();) {
      auto r = it->second.root.Get();
      bool match = (it->first == rootGo || r == rootGo || !Alive(r));
      if (!match && !deadKey && Alive(rootGo) && Alive(r) && FullResourceReload::api.isChild && FullResourceReload::api.goTransform) {
        try { match = FullResourceReload::RootContains(rootGo, r); } catch (...) {}
      }
      if (match) {
        it = actorRegistry.erase(it);
        erasedReg = true;
      } else {
        ++it;
      }
    }
    if (erasedReg) {
      RebuildActorIndices();
    }
  }
  if (skipSlots || slots.empty()) return;
  std::set<EiemAnim::AnimSessionId> touchedSessions;
  std::set<EiemAnim::AnimSessionId> touchedUiSessions;
  auto matchesRoot = [&](void* r) noexcept -> bool {
    if (!r) return false;
    if (r == rootGo) return true;
    if (!deadKey && Alive(rootGo) && Alive(r) && FullResourceReload::api.isChild && FullResourceReload::api.goTransform) {
      try { return FullResourceReload::RootContains(rootGo, r); } catch (...) {}
    }
    return false;
  };
  std::set<std::pair<EiemAnim::AnimSessionId, void*>> releasedMirrorKeys;
  for (auto& [key, inst] : slots) {
    for (auto mit = inst.mirrorInstances.begin(); mit != inst.mirrorInstances.end();) {
      if (mit->second &&
          (mit->first == rootGo || mit->second->boundRootPtr == rootGo || matchesRoot(mit->second->root.Get()))) {
        if (!mit->second->isSpawned) releasedMirrorKeys.insert({key.session, mit->first});
        if (mit->second->boundAnimatorPtr) liveOwnedAnimators.erase(mit->second->boundAnimatorPtr);
        if (auto a = mit->second->animator.Get()) liveOwnedAnimators.erase(a);
        const bool mirrorWasUi = mit->second->isUiActor;
        mit->second->ReleaseAll();
        mit = inst.mirrorInstances.erase(mit);
        InvalidateActiveRootIndex();
        ++spawnRevision;
        if (mirrorWasUi) touchedUiSessions.insert(key.session);
      } else {
        ++mit;
      }
    }
    if (inst.isSpawned) continue;
    if (inst.boundRootPtr != rootGo && !matchesRoot(inst.root.Get())) continue;
    if (inst.boundAnimatorPtr) liveOwnedAnimators.erase(inst.boundAnimatorPtr);
    if (auto a = inst.animator.Get()) liveOwnedAnimators.erase(a);
    const bool wasUi = inst.isUiActor;
    inst.ReleaseDisplay();
    inst.root = {};
    inst.animator = {};
    inst.active = false;
    InvalidateActiveRootIndex();
    ++spawnRevision;
    if (wasUi) touchedUiSessions.insert(key.session);
    else touchedSessions.insert(key.session);
  }
  if (!releasedMirrorKeys.empty()) {
    for (auto& [key, inst] : slots) {
      for (auto mit = inst.mirrorInstances.begin(); mit != inst.mirrorInstances.end();) {
        if (releasedMirrorKeys.count({key.session, mit->first})) {
          if (mit->second) mit->second->ReleaseAll();
          mit = inst.mirrorInstances.erase(mit);
          InvalidateActiveRootIndex();
          ++spawnRevision;
        } else {
          ++mit;
        }
      }
    }
  }
  for (auto it = stageAnchors.begin(); it != stageAnchors.end();) {
    if (it->second.isUiOnly &&
        (touchedUiSessions.count(it->first) || it->second.anchorRoot.Get() == rootGo))
      it = stageAnchors.erase(it);
    else ++it;
  }
  for (auto it = stageEffectiveAnchors.begin(); it != stageEffectiveAnchors.end();) {
    if (it->second.isUiOnly &&
        (touchedUiSessions.count(it->first) || it->second.anchorRoot.Get() == rootGo))
      it = stageEffectiveAnchors.erase(it);
    else ++it;
  }
  if (!touchedSessions.empty()) {
    for (auto it = stageAnchors.begin(); it != stageAnchors.end();) {
      if (touchedSessions.count(it->first)) it = stageAnchors.erase(it);
      else ++it;
    }
    for (auto it = stageEffectiveAnchors.begin(); it != stageEffectiveAnchors.end();) {
      if (touchedSessions.count(it->first)) it = stageEffectiveAnchors.erase(it);
      else ++it;
    }
    for (auto it = followingStageAnchors.begin(); it != followingStageAnchors.end();) {
      if (touchedSessions.count(it->first)) it = followingStageAnchors.erase(it);
      else ++it;
    }
    lastSquadRefreshFrame = -100;
  }
}

void HandleSceneChange(bool stopFreeMode, const char* reason) noexcept {
  ++sceneTransitionRevision;
  RuntimeStageGizmo::Hide();
  auto& eng = RuntimeControls::stageEngine;
  ClearPendingPlacementOnSurvivingSessions();
  stageAnchors.clear();
  stageEffectiveAnchors.clear();
  followingStageAnchors.clear();
  weatherSrcRoot = {};
  weatherSrcRenderer = {};
  weatherSrcRendererGo = {};
  cachedSquad.clear();
  lastSquadEntities = {nullptr, nullptr, nullptr, nullptr};
  nonCharacterRoots.clear();
  lastSquadRefreshFrame = -100;
  actorRegistryOwnerRev = ~uint64_t(0);
  bool released = false;
  bool stoppedAny = false;
  std::set<EiemAnim::AnimSessionId> stoppedFreeSessions;
  if (stopFreeMode) {
    std::vector<EiemAnim::AnimSessionId> freeIds;
    for (const auto& [sid, s] : eng.sessions) {
      if (s.kind == EiemAnim::SessionKind::StageGroup && s.stage && s.stage->mode == EiemAnim::StageMode::Free) {
        freeIds.push_back(sid);
        stoppedFreeSessions.insert(sid);
      }
    }
    for (auto sid : freeIds) {
      const auto* s = eng.FindSession(sid);
      const std::string pkgId = s ? s->package : std::string{};
      if (eng.RemoveStageSession(sid)) {
        if (!pkgId.empty()) RuntimeControls::Changed(pkgId);
        stoppedAny = true;
      }
    }
  }
  for (auto& [key, inst] : slots) {
    const bool pkgFreeStopped = stopFreeMode && stoppedFreeSessions.count(key.session) != 0;
    if (!inst.isSpawned && !inst.gameSpawn && !inst.authorSpawn) {
      if (!inst.mirrorInstances.empty()) {
        for (const auto& [mp, m] : inst.mirrorInstances) {
          if (m) {
            if (auto a = m->animator.Get()) liveOwnedAnimators.erase(a);
          }
        }
        inst.ReleaseMirrors();
        released = true;
      }
      if (inst.display || inst.active) {
        if (auto a = inst.animator.Get()) liveOwnedAnimators.erase(a);
        inst.ReleaseDisplay();
        inst.root = {};
        inst.animator = {};
        inst.active = false;
        released = true;
      }
    } else if (stopFreeMode || pkgFreeStopped || !Alive(inst.root.Get())) {
      // On real map/scene changes, release ALL spawned stand-ins/props (including Replace-mode
      // companions & in-flight async loads) so they respawn cleanly in the new scene without stale
      // layers, PerDraw, or aborted ResourceManager handles.
      inst.ReleaseAll();
      released = true;
    } else {
      // Same-map teleport: allow transient failed spawns to retry cleanly.
      if (inst.gameSpawn && inst.gameSpawn->failed) inst.gameSpawn->failed = false;
      if (inst.authorSpawn && inst.authorSpawn->failed) inst.authorSpawn->failed = false;
    }
  }
  if (released) {
    InvalidateActiveRootIndex();
    ++spawnRevision;
  }
  PumpPendingLeaseDisposals();
  Log("[STAGE-SCENE-CHANGE] reason=%s stopFree=%d released=%d stoppedFree=%d",
      reason ? reason : "unknown", int(stopFreeMode), int(released), int(stoppedAny));
  if (stoppedAny) RuntimeControls::PublishPanel();
}

void WriteVec3(void* setter, void* target, const std::array<float, 3>& v) {
  void* args[] = {const_cast<float*>(v.data())};
  Call(setter, target, args);
}
void WriteQuat(void* setter, void* target, const std::array<float, 4>& q) {
  void* args[] = {const_cast<float*>(q.data())};
  Call(setter, target, args);
}

void YieldToGame() noexcept {
  auto& eng = RuntimeControls::stageEngine;
  const bool hadSlotsOrAnimators = !liveOwnedAnimators.empty() || !slots.empty();
  const bool hadLiveState =
      hadSlotsOrAnimators || !actorRegistry.empty() ||
      !actorsByShortCode.empty() || !uiActorRoots.empty() ||
      !stageAnchors.empty() || !stageEffectiveAnchors.empty() ||
      !followingStageAnchors.empty() || !slotChoicesRevision.empty() ||
      eng.global.gizmoTarget.has_value();
  if (!hadLiveState) {
    if (RuntimeStageGizmo::overlay.hwnd) RuntimeStageGizmo::Release();
    PumpPendingLeaseDisposals();
    return;
  }
  RuntimeStageGizmo::Release();
  liveOwnedAnimators.clear();
  for (auto& [key, inst] : slots) inst.ReleaseAll();
  if (hadSlotsOrAnimators) PhysicsRuntime::ClearStageLocks();
  slots.clear();
  clipTrackFlagsCache.clear();
  actorRegistry.clear();
  actorsByShortCode.clear();
  uiActorRoots.clear();
  nonCharacterRoots.clear();
  cachedSquad.clear();
  lastSquadEntities = {nullptr, nullptr, nullptr, nullptr};
  lastSquadRefreshFrame = -100;
  actorRegistryOwnerRev = ~uint64_t(0);
  actorRegistryStoryRev = ~uint64_t(0);
  actorRegistrySquadRev = ~uint64_t(0);
  stageAnchors.clear();
  stageEffectiveAnchors.clear();
  followingStageAnchors.clear();
  weatherSrcRoot = {};
  weatherSrcRenderer = {};
  weatherSrcRendererGo = {};
  slotChoicesRevision.clear();
  eng.global.gizmoTarget.reset();
  for (auto& [sid, s] : eng.sessions) {
    if (s.stage && (s.stage->waitingForLead || s.stage->pendingPlacement)) {
      s.stage->waitingForLead = false;
      s.stage->pendingPlacement = false;
      StageScalarGateChanged(s.package);
    }
  }
  // Never clear always-on scene/camera transition monitor fields (sceneTransitionActive,
  // wasInLoadingTransition, wasUiActive, lastActiveSceneHandle, hasActiveSceneHandle,
  // lastMainCameraRef, hasLastCameraPos, preUiWorldCamRef, hasPreUiWorldCamPos,
  // preUiSceneHandle, hasPreUiSceneHandle) here — UpdateSceneTransitionState() owns them
  // exclusively; clearing them causes a 60Hz fight while BaseBlocked() (F11 / CG video).
  nullMainCamStreak = 0;
  if (hadSlotsOrAnimators) {
    InvalidateActiveRootIndex();
    ++spawnRevision;
  }
  PumpPendingLeaseDisposals();
}

void EnableOffscreenSkinning(void* rootGo) noexcept {
  if (!Alive(rootGo) || !FullResourceReload::api.components ||
      !RuntimeGameBones::api.skinType.Get()) return;
  try {
    unsigned char inactive = 1;
    void* args[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
    auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
    const bool useLocalBounds = UnityApi::CanSetSmrLocalBounds() || api.setSkinBounds != nullptr;
    unsigned char off = 0, on = 1;
    void* offArgs[] = {&off};
    void* onArgs[] = {&on};
    for (auto r : FullResourceReload::ReferenceArray(arr.Get())) {
      if (!Alive(r)) continue;
      if (useLocalBounds) {
        // Expand localBounds instead of forcing updateWhenOffscreen=true on all 4 LODs + shadowProxy!
        // Preserves Unity LODGroup + frustum culling and prevents GPU temp skin buffer OOM crashes.
        if (!UnityApi::ExpandSmrLocalBounds(r, 2.0f, 3.0f) && api.setSkinBounds) {
          std::array<float, 6> b{0.f, 0.9f, 0.f, 3.0f, 3.0f, 3.0f};
          void* bdArgs[] = {b.data()};
          try { Call(api.setSkinBounds, r, bdArgs); } catch (...) {}
        }
        if (RuntimeGameBones::api.setUpdateWhenOffscreen) {
          try { Call(RuntimeGameBones::api.setUpdateWhenOffscreen, r, offArgs); } catch (...) {}
        }
      } else if (RuntimeGameBones::api.setUpdateWhenOffscreen && UnityApi::IsPrimaryLodSmr(r)) {
        try { Call(RuntimeGameBones::api.setUpdateWhenOffscreen, r, onArgs); } catch (...) {}
      }
    }
  } catch (...) {}
}

size_t DisableStandInColliders(void* rootGo) noexcept {
  size_t disabled = 0;
  if (!Alive(rootGo) || !FullResourceReload::api.components ||
      !api.colliderType.Get() || !api.setColliderEnabled)
    return disabled;
  try {
    unsigned char inactive = 1;
    void* args[] = {api.colliderType.Get(), &inactive};
    auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
    unsigned char off = 0;
    void* offArgs[] = {&off};
    for (auto c : FullResourceReload::ReferenceArray(arr.Get())) {
      if (!Alive(c)) continue;
      Call(api.setColliderEnabled, c, offArgs);
      ++disabled;
    }
  } catch (...) {}
  return disabled;
}

size_t DisableStandInSolvers(void* rootGo) noexcept {
  size_t disabled = 0;
  if (!Alive(rootGo) || !api.setBehaviourEnabled || !FullResourceReload::api.components) return disabled;
  std::vector<void*> typeObjs;
  typeObjs.reserve(api.standInSolverTypes.size() + 1);
  for (const auto& tRef : api.standInSolverTypes) {
    if (void* t = tRef.Get(); Alive(t)) typeObjs.push_back(t);
  }
  if (typeObjs.empty()) {
    if (void* fb = RuntimeGameBones::api.ikType.Get(); Alive(fb)) typeObjs.push_back(fb);
  }
  if (typeObjs.empty()) return disabled;
  std::set<void*> seen;
  unsigned char inactive = 1;
  unsigned char off = 0;
  void* offArgs[] = {&off};
  for (void* tObj : typeObjs) {
    try {
      void* args[] = {tObj, &inactive};
      auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
      for (auto comp : FullResourceReload::ReferenceArray(arr.Get())) {
        if (!Alive(comp) || !seen.insert(comp).second) continue;
        Call(api.setBehaviourEnabled, comp, offArgs);
        ++disabled;
      }
    } catch (...) {}
  }
  return disabled;
}

void PrepareStandInAnimator(void* anim, bool& outHadCtrl, bool& outEnabled) noexcept {
  outHadCtrl = false;
  outEnabled = false;
  if (!Alive(anim)) return;
  try {
    void* ctrl = api.getRuntimeController ? Call(api.getRuntimeController, anim) : nullptr;
    outHadCtrl = Alive(ctrl);
    if (outHadCtrl && api.setRuntimeController) {
      void* nullArgs[] = {nullptr};
      Call(api.setRuntimeController, anim, nullArgs);
      ctrl = api.getRuntimeController ? Call(api.getRuntimeController, anim) : nullptr;
    }
    if (!Alive(ctrl)) {
      // Keep the stand-in Animator enabled (with no RuntimeAnimatorController and AlwaysAnimate
      // culling) so BeyondBoneCloth binds interlockingAnimator and never LOD-culls cloth chains.
      if (RuntimeGameBones::DisplayPose::api.setCulling) {
        int alwaysAnimate = 0;
        void* cullArgs[] = {&alwaysAnimate};
        Call(RuntimeGameBones::DisplayPose::api.setCulling, anim, cullArgs);
      }
      if (api.setBehaviourEnabled) {
        unsigned char on = 1;
        void* enArgs[] = {&on};
        Call(api.setBehaviourEnabled, anim, enArgs);
      }
      outEnabled = true;
    } else if (api.setBehaviourEnabled) {
      unsigned char off = 0;
      void* enArgs[] = {&off};
      Call(api.setBehaviourEnabled, anim, enArgs);
      outEnabled = false;
    }
  } catch (...) {
    if (api.setBehaviourEnabled) {
      try {
        unsigned char off = 0;
        void* enArgs[] = {&off};
        Call(api.setBehaviourEnabled, anim, enArgs);
      } catch (...) {}
    }
    outEnabled = false;
  }
}

void CollectBoneIndex(void* rootTr, std::map<std::string, Ref>& leafBones,
                      std::map<std::string, Ref>& pathBones,
                      std::map<std::string, Ref>& exactBones,
                      std::map<std::string, EiemAuthorBoneAnimation::TransformSample>& restPoses,
                      std::map<void*, EiemAuthorBoneAnimation::TransformSample>* restByTransform = nullptr,
                      std::vector<RuntimeGlobalBonePoses::PreScannedBone>* outPreScanned = nullptr) noexcept {
  leafBones.clear();
  pathBones.clear();
  exactBones.clear();
  restPoses.clear();
  if (restByTransform) restByTransform->clear();
  if (outPreScanned) outPreScanned->clear();
  if (!Alive(rootTr) || !RuntimeShapes::api.name ||
      !FullResourceReload::api.childCount || !FullResourceReload::api.getChild) return;
  try {
    struct Entry { void* tr; void* parentTr; std::string path; std::string pathLower; int depth; };
    std::vector<Entry> queue;
    queue.reserve(256);
    queue.push_back({rootTr, nullptr, "", "", 0});
    if (outPreScanned) outPreScanned->reserve(256);
    std::map<std::string, int> exactDepth;
    constexpr size_t kMaxBones = 2048;
    for (size_t head = 0; head < queue.size() && head < kMaxBones; ++head) {
      auto node = queue[head].tr;
      auto parentTr = queue[head].parentTr;
      const auto prefix = queue[head].path;
      const auto prefixLower = queue[head].pathLower;
      const int depth = queue[head].depth;
      if (!Alive(node)) continue;
      if (head > 0) {
        auto rawName = String(Call(RuntimeShapes::api.name, node));
        // Never traverse into independent mod companion rigs (__EFF_AnimationRig_*): their
        // duplicated facial/body bone names would otherwise collide with the host character's
        // primary skeleton (e.g. erasing 78 of sweetpie's 129 facial bones and tearing her mouth!).
        if (rawName.rfind("__EFF_AnimationRig_", 0) == 0) continue;
        auto fullPath = prefix.empty() ? rawName : (prefix + "/" + rawName);
        auto leafLower = EiemRigProfile::NormalizeKey(rawName);
        auto fullLower = prefixLower.empty() ? leafLower : (prefixLower + "/" + leafLower);
        if (outPreScanned) {
          outPreScanned->push_back({node, parentTr, fullLower, leafLower});
        }
        auto ref = Ref::Make(node, true);
        pathBones.emplace(fullPath, ref);
        leafBones.try_emplace(leafLower, ref);
        if (!rawName.empty()) {
          auto dIt = exactDepth.find(rawName);
          if (dIt == exactDepth.end()) {
            exactBones.emplace(rawName, ref);
            exactDepth.emplace(rawName, depth);
          } else if (depth < dIt->second) {
            exactBones.insert_or_assign(rawName, ref);
            dIt->second = depth;
          }
        }
        if (RuntimeGameBones::api.position && RuntimeGameBones::api.rotation && RuntimeGameBones::api.scale) {
          const auto restPose = RuntimeGameBones::ReadPose(node);
          restPoses.emplace(leafLower, restPose);
          if (restByTransform) restByTransform->emplace(node, restPose);
        }
        const auto count = Scalar<int>(FullResourceReload::api.childCount, node);
        for (int i = 0; i < count && queue.size() < kMaxBones; ++i) {
          void* args[] = {&i};
          auto child = Call(FullResourceReload::api.getChild, node, args);
          if (Alive(child)) queue.push_back({child, node, fullPath, fullLower, depth + 1});
        }
      } else {
        const auto count = Scalar<int>(FullResourceReload::api.childCount, node);
        for (int i = 0; i < count && queue.size() < kMaxBones; ++i) {
          void* args[] = {&i};
          auto child = Call(FullResourceReload::api.getChild, node, args);
          if (Alive(child)) queue.push_back({child, rootTr, "", "", 1});
        }
      }
    }
  } catch (const std::exception& error) {
    if (errorBudget++ < 16) Log("[STAGE-BONE-INDEX-GAP] reason=%s", error.what());
  }
}

// DisplayPose::Binding::CopyBranch creates display bones named "EFF display bone",
// so index directly from binding.nodes using each source Transform's real name & path!
void CollectDisplayBoneIndex(void* animRoot,
                             const RuntimeGameBones::DisplayPose::Binding& binding,
                             SlotInstance& inst) noexcept {
  inst.leafBones.clear();
  inst.pathBones.clear();
  inst.exactBones.clear();
  inst.displayToSource.clear();
  inst.restPoses.clear();
  inst.restPosesByTransform.clear();
  if (!Alive(animRoot) || !RuntimeShapes::api.name || !FullResourceReload::api.parent) return;
  try {
    std::map<std::string, int> exactDepth;
    for (const auto& [source, node] : binding.nodes) {
      auto displayTr = node.display.Get();
      if (!Alive(source) || !Alive(displayTr)) continue;
      inst.displayToSource.emplace(displayTr, source);
      auto rawName = String(Call(RuntimeShapes::api.name, source));
      if (rawName.empty() || rawName.rfind("__EFF_AnimationRig_", 0) == 0) continue;
      std::vector<std::string> parts;
      parts.push_back(rawName);
      bool underCompanionRig = false;
      void* cur = Call(FullResourceReload::api.parent, source);
      for (int depth = 0; depth < 64 && Alive(cur) && cur != animRoot; ++depth) {
        auto seg = String(Call(RuntimeShapes::api.name, cur));
        if (seg.rfind("__EFF_AnimationRig_", 0) == 0) {
          underCompanionRig = true;
          break;
        }
        if (!seg.empty()) parts.push_back(std::move(seg));
        cur = Call(FullResourceReload::api.parent, cur);
      }
      if (underCompanionRig) continue;
      const int pathDepth = int(parts.size());
      std::string fullPath;
      for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
        if (!fullPath.empty()) fullPath.push_back('/');
        fullPath += *it;
      }
      auto leafLower = EiemRigProfile::NormalizeKey(rawName);
      auto ref = Ref::Make(displayTr, true);
      inst.pathBones.emplace(std::move(fullPath), ref);
      inst.leafBones.try_emplace(leafLower, ref);
      auto dIt = exactDepth.find(rawName);
      if (dIt == exactDepth.end()) {
        inst.exactBones.emplace(rawName, ref);
        exactDepth.emplace(rawName, pathDepth);
      } else if (pathDepth < dIt->second) {
        inst.exactBones.insert_or_assign(rawName, ref);
        dIt->second = pathDepth;
      }
      if (RuntimeGameBones::api.position && RuntimeGameBones::api.rotation && RuntimeGameBones::api.scale) {
        const auto pose = RuntimeGameBones::ReadPose(displayTr);
        inst.restPoses.emplace(std::move(leafLower), pose);
        inst.restPosesByTransform.emplace(displayTr, pose);
      }
    }
  } catch (const std::exception& error) {
    if (errorBudget++ < 16) Log("[STAGE-DISPLAY-INDEX-GAP] reason=%s", error.what());
  }
}

void* FindSlotBone(const SlotInstance& inst, const std::string& bonePathOrName) noexcept {
  if (auto it = inst.pathBones.find(bonePathOrName); it != inst.pathBones.end()) {
    if (auto p = it->second.Get(); Alive(p)) return p;
  }
  const auto slash = bonePathOrName.find_last_of('/');
  const auto leaf = EiemRigProfile::NormalizeKey(
      slash == std::string::npos ? bonePathOrName : bonePathOrName.substr(slash + 1));
  if (auto it = inst.leafBones.find(leaf); it != inst.leafBones.end()) {
    if (auto p = it->second.Get(); Alive(p)) return p;
  }
  return nullptr;
}

EiemContactIk::Quat ComputeSkeletonBoneInvRestWorldRot(
    const EiemAuthorBoneAnimation::Skeleton& skel, const std::string& bonePathOrName) noexcept {
  const auto slash = bonePathOrName.find_last_of('/');
  const auto targetLeaf = EiemRigProfile::NormalizeKey(
      slash == std::string::npos ? bonePathOrName : bonePathOrName.substr(slash + 1));
  int found = -1;
  for (size_t i = 0; i < skel.nodes.size(); ++i) {
    if (skel.nodes[i].path == bonePathOrName) { found = int(i); break; }
  }
  if (found < 0) {
    for (size_t i = 0; i < skel.nodes.size(); ++i) {
      const auto s = skel.nodes[i].path.find_last_of('/');
      const auto lf = EiemRigProfile::NormalizeKey(
          s == std::string::npos ? skel.nodes[i].path : skel.nodes[i].path.substr(s + 1));
      if (lf == targetLeaf) { found = int(i); break; }
    }
  }
  if (found < 0) return {0.f, 0.f, 0.f, 1.f};
  std::vector<int> chain;
  for (int cur = found; cur >= 0 && chain.size() < 256; cur = skel.nodes[size_t(cur)].parent)
    chain.push_back(cur);
  EiemContactIk::Quat worldRot{0.f, 0.f, 0.f, 1.f};
  for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
    const auto& r = skel.nodes[size_t(*it)].rotation;
    worldRot = EiemContactIk::QuatMul(worldRot, EiemContactIk::QuatNormalize({r[0], r[1], r[2], r[3]}));
  }
  return EiemContactIk::QuatConj(worldRot);
}

bool IsGameObjectActive(void* go) noexcept {
  if (!Alive(go)) return false;
  try { return RuntimeShapes::ActiveInHierarchy(go); }
  catch (...) { return true; }
}

bool HasVisibleSkinRenderer(void* rootGo) noexcept {
  if (!Alive(rootGo) || !FullResourceReload::api.components || !RuntimeGameBones::api.skinType.Get())
    return true;
  try {
    unsigned char includeInactive = 0;
    void* args[] = {RuntimeGameBones::api.skinType.Get(), &includeInactive};
    auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
    for (auto r : FullResourceReload::ReferenceArray(arr.Get())) {
      if (Alive(r) && RuntimeShapes::ActualEnabled(r)) return true;
    }
    return false;
  } catch (...) {
    return true;
  }
}

void* ResolveLiveAnchorTransform(void* rootGo, void* animator) noexcept {
  if (Alive(animator) && RuntimeGameBones::api.componentTransform) {
    try {
      if (auto tr = Call(RuntimeGameBones::api.componentTransform, animator); Alive(tr)) return tr;
    } catch (...) {}
  }
  if (Alive(rootGo) && FullResourceReload::api.goTransform) {
    try {
      if (auto tr = Call(FullResourceReload::api.goTransform, rootGo); Alive(tr)) return tr;
    } catch (...) {}
  }
  return nullptr;
}

} } // namespace Entry::RuntimeStage
#include "eiem_entry_stage_registry.h"
namespace Entry { namespace RuntimeStage {

bool HasActiveUIModel() noexcept {
  if (!RuntimeShapes::managedAlive || FullResourceReload::liveUIModels.empty()) {
    if (!uiModelProbeCache.empty()) uiModelProbeCache.clear();
    lastHasActiveUiFrame = -1;
    lastHasActiveUiResult = false;
    return false;
  }
  const int curFrame = RuntimeShapes::lastFrame;
  const uint64_t curOwnerRev = FullResourceReload::ownerRevision;
  const uint64_t curCtrlRev = RuntimeControls::revision;
  const uint64_t curSceneRev = SceneTransitionRevision();
  if (curFrame >= 0 && curFrame == lastHasActiveUiFrame &&
      curOwnerRev == lastHasActiveUiOwnerRev && curCtrlRev == lastHasActiveUiCtrlRev)
    return lastHasActiveUiResult;

  if (uiModelProbeSceneRev != curSceneRev) {
    uiModelProbeCache.clear();
    uiModelProbeSceneRev = curSceneRev;
    uiModelProbeOwnerRev = ~uint64_t(0);
  }
  if (uiModelProbeOwnerRev != curOwnerRev) {
    for (auto it = uiModelProbeCache.begin(); it != uiModelProbeCache.end();) {
      if (!FullResourceReload::liveUIModels.count(it->first) || it->second.root.Get() != it->first)
        it = uiModelProbeCache.erase(it);
      else
        ++it;
    }
    uiModelProbeOwnerRev = curOwnerRev;
  }

  auto scanProbeSkins = [&](CachedUiModelProbe& p, void* rootGo) {
    p.skins.clear();
    p.skinsScanned = true;
    p.skinsOwnerRev = curOwnerRev;
    p.skinsCtrlRev = RuntimeControls::revision;
    p.lastEmptySkinsFrame = curFrame;
    if (!Alive(rootGo) || !FullResourceReload::api.components || !RuntimeGameBones::api.skinType.Get()) return;
    try {
      unsigned char includeInactive = 1;
      void* args[] = {RuntimeGameBones::api.skinType.Get(), &includeInactive};
      auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
      for (auto r : FullResourceReload::ReferenceArray(arr.Get())) {
        if (!Alive(r)) continue;
        auto bound = RuntimeShapes::bound.find(r);
        if (bound != RuntimeShapes::bound.end() && bound->second.animationCompanion) continue;
        void* rgo = nullptr;
        if (FullResourceReload::api.componentGo) {
          try { rgo = Call(FullResourceReload::api.componentGo, r); } catch (...) {}
        }
        p.skins.push_back({Ref::Make(r, true), Alive(rgo) ? Ref::Make(rgo, true) : Ref{}});
      }
    } catch (...) {}
  };

  bool active = false;
  for (const auto& [rootPtr, ui] : FullResourceReload::liveUIModels) {
    auto r = ui.root.Get();
    if (!Alive(r) || !IsGameObjectActive(r)) continue;
    // Fast passive reuse when Stage actorRegistry already tracks this UI root.
    if (auto aIt = actorRegistry.find(rootPtr); aIt != actorRegistry.end()) {
      if (IsActorVisible(aIt->second)) { active = true; break; }
      continue;
    }
    auto& probe = uiModelProbeCache[rootPtr];
    if (probe.root.Get() != r) {
      probe = {};
      probe.root = Ref::Make(r, true);
    }
    if (!probe.classified || (!probe.isCharacter && probe.skinsOwnerRev != curOwnerRev)) {
      std::string stem, shortCode, tag;
      bool isChar = ExtractCharacterTokenFromText(ui.path, stem, shortCode) ||
                    ExtractCharacterFromGameObject(r, nullptr, stem, shortCode, tag, true);
      if (!isChar) {
        if (!probe.skinsScanned || probe.skinsOwnerRev != curOwnerRev ||
            (probe.skins.empty() && curFrame - probe.lastEmptySkinsFrame >= 15)) {
          scanProbeSkins(probe, r);
        }
        for (const auto& sk : probe.skins) {
          void* ren = sk.renderer.Get();
          void* rgo = sk.go.Get();
          if (Alive(rgo) && RuntimeShapes::api.name) {
            try {
              if (ExtractCharacterTokenFromText(String(Call(RuntimeShapes::api.name, rgo)), stem, shortCode)) {
                isChar = true;
                break;
              }
            } catch (...) {}
          }
          if (Alive(ren) && RuntimeShapes::api.name) {
            try {
              void* mesh = RuntimeShapes::SourceMesh(ren);
              if (Alive(mesh) &&
                  ExtractCharacterTokenFromText(String(Call(RuntimeShapes::api.name, mesh)), stem, shortCode)) {
                isChar = true;
                break;
              }
            } catch (...) {}
          }
        }
      }
      if (isChar) {
        probe.isCharacter = true;
        probe.classified = true;
      } else if (!probe.skins.empty()) {
        probe.isCharacter = false;
        probe.classified = true;
      }
    }
    if (!probe.isCharacter) continue;
    if (!probe.skinsScanned) scanProbeSkins(probe, r);
    auto checkVisible = [&]() -> std::pair<bool, bool> {
      bool anyAlive = false;
      for (const auto& sk : probe.skins) {
        void* ren = sk.renderer.Get();
        if (!Alive(ren)) continue;
        anyAlive = true;
        void* rgo = sk.go.Get();
        if (rgo && !IsGameObjectActive(rgo)) continue;
        if (RuntimeShapes::ActualEnabled(ren)) return {true, true};
      }
      return {false, anyAlive};
    };
    auto [vis, anyAlive] = checkVisible();
    if (!vis && (probe.skinsOwnerRev != curOwnerRev || probe.skinsCtrlRev != curCtrlRev ||
                 (!anyAlive && !probe.skins.empty()) ||
                 (probe.skins.empty() && curFrame - probe.lastEmptySkinsFrame >= 15))) {
      scanProbeSkins(probe, r);
      vis = checkVisible().first;
    }
    if (vis) { active = true; break; }
  }

  lastHasActiveUiFrame = curFrame;
  lastHasActiveUiOwnerRev = curOwnerRev;
  lastHasActiveUiCtrlRev = curCtrlRev;
  lastHasActiveUiResult = active;
  return active;
}

} } // namespace Entry::RuntimeStage
#include "eiem_entry_stage_spawn.h"
namespace Entry { namespace RuntimeStage {
// Always-on lightweight scene / loading / teleport monitor (runs every frame even when
// no Stage mods or sessions are active, so RuntimeCamera, RuntimeAudio, RuntimeGameBones,
// DemandGenerationReload, and newly started Free-Mode sessions never see stale state).
bool UpdateSceneTransitionState() noexcept {
  if (!RuntimeShapes::managedAlive || !RuntimeShapes::Main()) return sceneTransitionActive;
  const int curFrame = RuntimeShapes::lastFrame;
  if (curFrame >= 0 && curFrame == lastSceneStateFrame) return sceneTransitionActive;
  lastSceneStateFrame = curFrame;

  const uint64_t curNativeSceneRev = RuntimeControls::nativeSceneEventRevision.load(std::memory_order_acquire);
  const bool nativeSceneEventTriggered = (curNativeSceneRev != seenNativeSceneEventRev);
  seenNativeSceneEventRev = curNativeSceneRev;
  const bool nativeLoading = RuntimeControls::nativeSceneLoading;

  auto& eng = RuntimeControls::stageEngine;
  const bool hadActiveStageState = !slots.empty() || !stageAnchors.empty() ||
                                   !stageEffectiveAnchors.empty() || eng.HasAnyStageSessions();
  const bool anyUiActiveNow = hadActiveStageState ? HasAnyActiveUIModel() : false;
  bool worldPresent = true;
  if (FullResourceReload::api.world.field) {
    bool cachedPresent = true;
    if (!nativeLoading && !nativeSceneEventTriggered && !sceneTransitionActive &&
        RuntimeStory::TryCachedWorldPresent(cachedPresent)) {
      worldPresent = cachedPresent;
    } else {
      void* curWorld = nullptr;
      try { curWorld = FullResourceReload::ReadManager(FullResourceReload::api.world); } catch (...) {}
      worldPresent = (curWorld != nullptr);
    }
  }
  int32_t curSceneHandle = 0;
  bool hasCurScene = false;
  if (api.getActiveSceneIcall) {
    try {
      api.getActiveSceneIcall(&curSceneHandle);
      hasCurScene = (curSceneHandle != 0);
    } catch (...) {}
  }
  // Rely strictly on authoritative engine loading signals (GameLevelLoader / missing GameWorld).
  // Never infer loading from a momentarily null Camera.main during ultimate/skill camera cut-ins!
  nullMainCamStreak = 0;
  const bool loadingNow = nativeLoading ||
                          (FullResourceReload::api.world.field && !worldPresent);
  if (loadingNow) {
    if (!sceneTransitionActive) {
      ++sceneTransitionRevision;
      liveOwnedAnimators.clear();
      sceneTransitionActive = true;
      wasInLoadingTransition = true;
      wasUiActive = false;
      RuntimeStageGizmo::Hide();
      ClearPendingPlacementOnSurvivingSessions();
      stageAnchors.clear();
      stageEffectiveAnchors.clear();
      followingStageAnchors.clear();
      // Proactively stop Free-mode sessions and release ALL spawned stand-ins/in-flight leases
      // while objects are still alive so NotifyOwnerReleasing cleans every subsystem before scene unload!
      std::vector<EiemAnim::AnimSessionId> freeIds;
      for (const auto& [sid, s] : eng.sessions) {
        if (s.kind == EiemAnim::SessionKind::StageGroup && s.stage && s.stage->mode == EiemAnim::StageMode::Free)
          freeIds.push_back(sid);
      }
      bool stoppedAny = false;
      for (auto sid : freeIds) {
        const auto* s = eng.FindSession(sid);
        const std::string pkgId = s ? s->package : std::string{};
        if (eng.RemoveStageSession(sid)) {
          if (!pkgId.empty()) RuntimeControls::Changed(pkgId);
          stoppedAny = true;
        }
      }
      bool releasedAny = false;
      for (auto& [k, inst] : slots) {
        if (inst.isSpawned || inst.gameSpawn || inst.authorSpawn) {
          inst.ReleaseAll();
          releasedAny = true;
        } else if (inst.display || inst.active || !inst.mirrorInstances.empty()) {
          inst.ReleaseMirrors();
          inst.ReleaseDisplay();
          inst.root = {};
          inst.animator = {};
          inst.active = false;
          releasedAny = true;
        }
      }
      if (releasedAny) {
        InvalidateActiveRootIndex();
        ++spawnRevision;
      }
      if (stoppedAny) RuntimeControls::PublishPanel();
    }
    return true;
  }

  sceneTransitionActive = false;
  const bool leavingUi = wasUiActive && !anyUiActiveNow;
  const bool enteringUi = !wasUiActive && anyUiActiveNow;

  // When no Stage slots/anchors/sessions are active, skip Camera.main polling and camera-jump
  // heuristics completely (zero false sceneTransitionRevision bumps during combat/ultimates!).
  if (!hadActiveStageState) {
    const bool sceneHandleChanged = hasCurScene && hasActiveSceneHandle && curSceneHandle != lastActiveSceneHandle;
    const bool realSceneChange = wasInLoadingTransition || nativeSceneEventTriggered || sceneHandleChanged;
    if (hasCurScene) { lastActiveSceneHandle = curSceneHandle; hasActiveSceneHandle = true; }
    if (realSceneChange) {
      wasInLoadingTransition = false;
      ++sceneTransitionRevision;
      lastSquadRefreshFrame = -100;
      actorRegistryOwnerRev = ~uint64_t(0);
    }
    // Reset camera baseline while idle so a future Stage session starts fresh without stale distance deltas.
    lastMainCameraRef = {};
    preUiWorldCamRef = {};
    hasLastCameraPos = false;
    hasPreUiWorldCamPos = false;
    wasUiActive = anyUiActiveNow;
    return false;
  }

  void* curCam = nullptr;
  bool hasCurCamPos = false;
  bool sampledFreshCamPos = false;
  std::array<float, 3> curCamPos{0.f, 0.f, 0.f};
  {
    const auto& fc = EnsureFrameCamera();
    curCam = fc.cam;
    hasCurCamPos = fc.hasPos;
    curCamPos = fc.pos;
    sampledFreshCamPos = fc.hasPos;
  }

  if (enteringUi) {
    preUiWorldCamRef = lastMainCameraRef;
    preUiWorldCamPos = lastCameraPos;
    hasPreUiWorldCamPos = hasLastCameraPos;
    preUiSceneHandle = lastActiveSceneHandle;
    hasPreUiSceneHandle = hasActiveSceneHandle;
  }

  void* refCam = leavingUi ? preUiWorldCamRef.Get() : lastMainCameraRef.Get();
  const bool refHasScene = leavingUi ? hasPreUiSceneHandle : hasActiveSceneHandle;
  const int32_t refScene = leavingUi ? preUiSceneHandle : lastActiveSceneHandle;
  const bool refHasPos = leavingUi ? hasPreUiWorldCamPos : hasLastCameraPos;
  const std::array<float, 3> refPos = leavingUi ? preUiWorldCamPos : lastCameraPos;

  const bool sceneHandleChanged = hasCurScene && refHasScene && curSceneHandle != refScene;
  const bool worldCameraSwap = !anyUiActiveNow && Alive(curCam) &&
                               (leavingUi ? (preUiWorldCamRef.handle != 0 && refCam != curCam)
                                          : (lastMainCameraRef.handle != 0 && refCam != curCam));
  // If Unity SceneManager handle is available, distinguish real cross-scene map loads
  // from in-scene gameplay sub-cameras (AIC Factory / Photo Mode / Ultimate cut-ins).
  const bool realSceneChange = wasInLoadingTransition || nativeSceneEventTriggered || sceneHandleChanged ||
                               (worldCameraSwap && (!hasCurScene || !Alive(refCam)));

  auto updateLastMainCam = [&](void* cam) {
    if (Alive(cam)) {
      if (lastMainCameraRef.Get() != cam) lastMainCameraRef = Ref::Make(cam, true);
    } else if (lastMainCameraRef.handle != 0) {
      lastMainCameraRef = {};
    }
  };
  if (realSceneChange) {
    const char* reason = wasInLoadingTransition
                             ? "loading-complete"
                             : (nativeSceneEventTriggered ? "native-world-scene-event"
                                                          : (sceneHandleChanged ? "scene-handle-changed" : "camera-changed"));
    wasInLoadingTransition = false;
    updateLastMainCam(curCam);
    lastCameraPos = curCamPos;
    hasLastCameraPos = hasCurCamPos;
    if (sampledFreshCamPos) lastCameraPosSampledFrame = RuntimeShapes::lastFrame;
    if (hasCurScene) { lastActiveSceneHandle = curSceneHandle; hasActiveSceneHandle = true; }
    HandleSceneChange(true, reason);
  } else if (!anyUiActiveNow && hasCurCamPos && refHasPos && !RuntimeCamera::IsLeasingCamera()) {
    if (sampledFreshCamPos) {
      const float dx = curCamPos[0] - refPos[0];
      const float dy = curCamPos[1] - refPos[1];
      const float dz = curCamPos[2] - refPos[2];
      const float jumpDist = std::sqrt(dx * dx + dy * dy + dz * dz);
      const int deltaFrames = (std::max)(1, RuntimeShapes::lastFrame - lastCameraPosSampledFrame);
      const float jumpThreshold = (leavingUi || deltaFrames <= 4) ? 80.f : (80.f + 2.0f * float(deltaFrames));
      if (jumpDist > jumpThreshold) {
        Log("[STAGE-TELEPORT] dist=%.1fm%s", jumpDist, leavingUi ? " fromUi=1" : "");
        HandleSceneChange(false, "teleport");
      }
      lastCameraPosSampledFrame = RuntimeShapes::lastFrame;
    }
    updateLastMainCam(curCam);
    lastCameraPos = curCamPos;
    hasLastCameraPos = true;
    if (hasCurScene) { lastActiveSceneHandle = curSceneHandle; hasActiveSceneHandle = true; }
  } else if (!anyUiActiveNow && Alive(curCam)) {
    updateLastMainCam(curCam);
    if (hasCurCamPos && !RuntimeCamera::IsLeasingCamera()) {
      lastCameraPos = curCamPos;
      hasLastCameraPos = true;
      if (sampledFreshCamPos) lastCameraPosSampledFrame = RuntimeShapes::lastFrame;
    }
    if (hasCurScene) { lastActiveSceneHandle = curSceneHandle; hasActiveSceneHandle = true; }
  }
  wasUiActive = anyUiActiveNow;
  return false;
}

void SyncSlotsAndProfiles() noexcept {
  if (!RuntimeShapes::Main() || !RuntimeControls::controlGraph) return;
  PumpPendingLeaseDisposals();
  PumpNpcModOverlays();
  if (BaseBlocked()) {
    YieldToGame();
    return;
  }
  // Always keep loading / scene / teleport state fresh BEFORE any idle/no-stage early returns!
  if (UpdateSceneTransitionState()) return;

  // The ordinary Ins character list also needs live names, even with zero Stage Mods.
  if (RuntimeControls::panel.open.load(std::memory_order_relaxed)) RefreshOperatorNames();

  const bool trackPerf = !slots.empty() && settings.DetailedDiagnostics();
  const uint64_t perfStart = trackPerf ? StagePerfTracker::Now() : 0;
  if (trackPerf) stagePerf.BeginFrame(RuntimeShapes::lastFrame);
  const bool storyActive = RuntimeControls::ProtectNativeAnimation();
  static uint64_t cachedAnyStageModsRev = ~uint64_t(0);
  static bool cachedAnyStageMods = false;
  if (cachedAnyStageModsRev != RuntimeControls::revision) {
    cachedAnyStageModsRev = RuntimeControls::revision;
    cachedAnyStageMods = false;
    for (const auto& p : *RuntimeControls::controlGraph) {
      if (!p.program) continue;
      for (const auto& [sid, st] : p.program->stages) if (!st.global) { cachedAnyStageMods = true; break; }
      if (cachedAnyStageMods) break;
      for (const auto& [slid, sl] : p.program->actorSlots) if (!sl.global) { cachedAnyStageMods = true; break; }
      if (cachedAnyStageMods) break;
    }
  }
  if (!cachedAnyStageMods) {
    if (!slots.empty() || !stageAnchors.empty() || !followingStageAnchors.empty() || !actorRegistry.empty()) {
      YieldToGame();
    }
    return;
  }

  // Idle fast-path: when no stage sessions are active and no slots/anchors exist,
  // skip heavy slot reconciliation and run only lightweight registry & choice refreshes!
  auto& eng = RuntimeControls::stageEngine;
  const bool anyStageActiveNow = !slots.empty() || !stageAnchors.empty() || !stageEffectiveAnchors.empty() ||
                                 !followingStageAnchors.empty() || eng.HasAnyStageSessions();
  auto refreshPerSlotCustomChoices = [&](bool& outPublish) {
    static uint64_t lastPerSlotChoicesRev = ~uint64_t(0);
    static uint64_t lastPerSlotControlsRev = ~uint64_t(0);
    if (lastPerSlotChoicesRev == choicesRevision &&
        lastPerSlotControlsRev == RuntimeControls::revision) return;
    lastPerSlotChoicesRev = choicesRevision;
    lastPerSlotControlsRev = RuntimeControls::revision;
    for (const auto& p : *RuntimeControls::controlGraph) {
      if (!p.program) continue;
      for (const auto& [slotId, slotDef] : p.program->actorSlots) {
        if (slotDef.global) continue;
        const EiemAnim::BaseSlotKey baseKey{p.id, slotId};
        if (!SlotNeedsPerSlotChoices(slotDef)) {
          if (eng.choices.perSlotOverrides.erase(baseKey) > 0) outPublish = true;
          continue;
        }
        auto& seenRev = slotChoicesRevision[baseKey];
        if (seenRev != choicesRevision || !eng.choices.perSlotOverrides.count(baseKey)) {
          std::vector<EiemControlPanel::StageActorChoice> choices;
          BuildChoicesForSlot(*p.program, slotDef, choices);
          seenRev = choicesRevision;
          auto& storedChoices = eng.choices.perSlotOverrides[baseKey];
          if (storedChoices != choices) {
            storedChoices = std::move(choices);
            outPublish = true;
          }
        }
      }
    }
  };
  if (!anyStageActiveNow) {
    // Hit-only / on-demand principle: while 0 stage sessions are active and the Ins panel is
    // closed, skip game table discovery (characterTable/modelTable/itemTable/NPCPrefabTable),
    // VFS short-code probes, SquadManager polling, and liveHelperModels scanning completely.
    if (!RuntimeControls::panel.open.load(std::memory_order_relaxed)) return;
    RefreshSquadAndDiscovery();
    RefreshActorRegistry();
    bool publish = PublishGlobalStageChoices();
    refreshPerSlotCustomChoices(publish);
    if (publish) RuntimeControls::PublishPanel(false);
    return;
  }

  const auto& fc = EnsureFrameCamera();
  const bool hasCurCamPos = fc.hasPos;
  const std::array<float, 3> curCamPos = fc.pos;

  RefreshSquadAndDiscovery();
  RefreshActorRegistry();
  bool publish = PublishGlobalStageChoices();
  refreshPerSlotCustomChoices(publish);
  int clonesThisFrame = 0;
  std::set<EiemAnim::StageSlotKey> aliveSlotKeys;
  std::set<EiemAnim::AnimSessionId> aliveAnchorSessions;

  auto actorDistToCam = [&](void* rootGo, void* anim) noexcept -> float {
    if (!hasCurCamPos || !api.getPos) return 0.f;
    try {
      if (auto tr = ResolveLiveAnchorTransform(rootGo, anim); Alive(tr)) {
        const auto pos = RuntimeBones::ReadWorldPos(tr, api.getPos);
        if (std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2])) {
          const float dx = pos[0] - curCamPos[0], dy = pos[1] - curCamPos[1], dz = pos[2] - curCamPos[2];
          return std::sqrt(dx * dx + dy * dy + dz * dz);
        }
      }
    } catch (...) {}
    return 0.f;
  };

  // Pre-prune stopped/unrequested SlotInstances BEFORE any checkLeadInScene lookup!
  // Otherwise switching Replace Mode from SessionA -> SessionB sees the live character still
  // claimed by old SessionA's slot, falsely sets waitingForLead=true, erases transferred
  // anchors, kills the 3D Gizmo, and drops to idle for 1 frame.
  if (!slots.empty()) {
    std::set<EiemAnim::StageSlotKey> requestedSlotKeys;
    for (const auto& [sid, session] : eng.sessions) {
      if (session.kind != EiemAnim::SessionKind::StageGroup || !session.stage) continue;
      auto oIt = RuntimeControls::controlOwners.find(session.package);
      if (oIt == RuntimeControls::controlOwners.end() || !oIt->second || !oIt->second->program) continue;
      const auto& prog = *oIt->second->program;
      auto stIt = prog.stages.find(session.stage->stageId);
      if (stIt == prog.stages.end() || stIt->second.global) continue;
      const bool gReplace = (session.stage->mode == EiemAnim::StageMode::Replace);
      const auto storyPolicy = stIt->second.EffectiveInStory(gReplace);
      if (storyActive && storyPolicy == EiemControlProgram::Program::Stage::StoryPolicy::Yield) continue;
      for (const auto& sId : stIt->second.slots) requestedSlotKeys.insert({sid, sId});
    }
    bool prePruned = false;
    for (auto it = slots.begin(); it != slots.end();) {
      if (!requestedSlotKeys.count(it->first)) {
        it->second.ReleaseAll();
        it = slots.erase(it);
        prePruned = true;
      } else {
        ++it;
      }
    }
    if (prePruned) ++spawnRevision;
  }

  // Helper: collect all root pointers currently claimed by OTHER active slots (primary + mirrors).
  auto collectClaimedExcept = [&](const EiemAnim::StageSlotKey& selfKey, std::set<void*>& outClaimed) {
    outClaimed.clear();
    for (const auto& [ok, oi] : slots) {
      if (ok == selfKey) continue;
      ForEachSlotInstanceConst(oi, [&](const SlotInstance& si) {
        if (si.active) {
          if (auto r = si.root.Get()) outClaimed.insert(r);
        }
      });
    }
  };

  // Helper: resolve ALL matching active visible live scene instances (World + UI + NPC + Story)
  // for a Replace-Mode lead source using O(1) event-driven actorRegistry (ZERO scene polling!).
  auto collectLeadMatches = [&](const std::string& src, const EiemAnim::StageSlotKey& selfKey,
                                std::vector<LiveSceneActor>& outMatches, std::string& outCharCode) {
    outMatches.clear();
    outCharCode.clear();
    if (src.empty() || src == "none" || src == "hidden" || src.rfind("author:", 0) == 0) return;
    std::set<void*> claimed;
    collectClaimedExcept(selfKey, claimed);
    if (src.rfind("squad:", 0) == 0) {
      const int idx = std::atoi(src.c_str() + 6);
      std::set<void*> seen;
      for (const auto& sq : cachedSquad) {
        if (sq.slotIndex != idx) continue;
        outCharCode = sq.code;
        auto r = sq.root.Get();
        auto a = sq.animator.Get();
        if (Alive(r) && Alive(a) && !claimed.count(r)) {
          auto regIt = actorRegistry.find(r);
          const bool vis = (regIt != actorRegistry.end())
                               ? IsActorVisible(regIt->second)
                               : (IsGameObjectActive(r) && HasVisibleSkinRenderer(r));
          if (vis && seen.insert(r).second) {
            outMatches.push_back({r, a, sq.path, sq.code, EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(sq.code)),
                                  -10.f, actorDistToCam(r, a), true, true, false, false});
          }
        }
        break;
      }
      // Also mirror onto EVERY other matching visible live instance of this same operator
      // (hub/open-world NPCs, story/cutscene actors, UI showcases, and extra world clones)!
      if (!outCharCode.empty()) {
        std::vector<LiveSceneActor> extraCands;
        FindMatchingSceneActors(outCharCode, claimed, true, extraCands);
        for (auto& c : extraCands) {
          if (seen.insert(c.root).second) outMatches.push_back(std::move(c));
        }
      }
      return;
    }
    if (src.rfind("game:", 0) == 0) {
      outCharCode = src.substr(5);
      FindMatchingSceneActors(outCharCode, claimed, true, outMatches);
    }
  };

  bool leadClaimMutated = false;

  // Unified StageSession sync loop: zero Group 0 vs extra group branches!
  for (auto& [sid, session] : eng.sessions) {
    if (session.kind != EiemAnim::SessionKind::StageGroup || !session.stage) continue;
    auto oIt = RuntimeControls::controlOwners.find(session.package);
    if (oIt == RuntimeControls::controlOwners.end() || !oIt->second || !oIt->second->program) continue;
    const auto& p = *oIt->second;
    auto stIt = p.program->stages.find(session.stage->stageId);
    if (stIt == p.program->stages.end() || stIt->second.global) continue;
    const auto& stage = stIt->second;

    const bool gReplace = (session.stage->mode == EiemAnim::StageMode::Replace);
    const auto storyPolicy = stage.EffectiveInStory(gReplace);
    const auto missingLeadPolicy = stage.EffectiveMissingLead(gReplace);

    const bool wasWaitingForLead = session.stage->waitingForLead;
    bool sessionAllowed = true;
    if (storyActive && storyPolicy == EiemControlProgram::Program::Stage::StoryPolicy::Yield) {
      sessionAllowed = false;
    }

    // Cache lead lookup for this session so the per-slot loop below reuses it without calling FindMatchingSceneActors twice.
    bool hasCachedLead = false;
    std::string cachedLeadSrc;
    std::string cachedLeadCode;
    std::vector<LiveSceneActor> cachedLeadMatches;
    if (sessionAllowed && missingLeadPolicy != EiemControlProgram::Program::Stage::MissingLead::Spawn) {
      bool leadHit = false;
      if (!stage.slots.empty()) {
        const auto& leadSlotId = stage.slots.front();
        const EiemAnim::StageSlotKey leadKey{sid, leadSlotId};
        std::string src;
        if (auto slIt = session.stage->slots.find(leadSlotId);
            slIt != session.stage->slots.end() && !slIt->second.source.empty()) {
          src = slIt->second.source;
        } else if (auto defIt = p.program->actorSlots.find(leadSlotId); defIt != p.program->actorSlots.end()) {
          src = defIt->second.defaultSource;
        }
        cachedLeadSrc = src;
        collectLeadMatches(src, leadKey, cachedLeadMatches, cachedLeadCode);
        hasCachedLead = true;
        leadHit = !cachedLeadMatches.empty();
      }
      if (missingLeadPolicy == EiemControlProgram::Program::Stage::MissingLead::Wait) {
        const bool wasWaiting = session.stage->waitingForLead;
        const bool nowWaiting = !leadHit;
        if (wasWaiting != nowWaiting) {
          session.stage->waitingForLead = nowWaiting;
          publish = true;
          if (nowWaiting) {
            std::string visList;
            size_t visCount = 0;
            for (const auto& s : visibleSceneOrdered) {
              if (visCount++ >= 12) { visList += ",..."; break; }
              if (!visList.empty()) visList += ',';
              visList += s.size() > 5 ? s.substr(5) : s;
            }
            Log("[STAGE-LEAD-WAIT] mod=%s session=%llu source=%s registry=%zu worldNpcs=%zu visible=(%s)",
                p.id.c_str(), static_cast<unsigned long long>(sid.value), cachedLeadSrc.c_str(),
                actorRegistry.size(), liveWorldNpcRoots.size(), visList.empty() ? "-" : visList.c_str());
          }
          // When a Replace Mode session transitions from waiting (lead absent) -> active (lead hit),
          // restart its timeline from t=0 so animation, camera, and audio start cleanly in sync!
          if (wasWaiting && !nowWaiting && !session.syncMaster) {
            session.clock.time = 0.0;
            session.clock.seekPending = true;
            session.clock.audioSynced = false;
            ++session.clock.resetGeneration;
            session.controlsRev = ~uint64_t(0);
          }
        }
      } else if (session.stage->waitingForLead) {
        session.stage->waitingForLead = false;
        publish = true;
      }
      if (!leadHit) sessionAllowed = false;
    } else if (session.stage->waitingForLead) {
      session.stage->waitingForLead = false;
      publish = true;
    }

    if (wasWaitingForLead != session.stage->waitingForLead && !session.stage->pendingPlacement)
      StageScalarGateChanged(session.package);
    if (!sessionAllowed) {
      stageAnchors.erase(sid);
      stageEffectiveAnchors.erase(sid);
      followingStageAnchors.erase(sid);
      continue;
    }

    const bool leadCanSpawn =
        !stage.slots.empty() && missingLeadPolicy == EiemControlProgram::Program::Stage::MissingLead::Spawn;
    aliveAnchorSessions.insert(sid);

    // Bind primary + all additional matching live instances (e.g. World + UI preview + NPC) with
    // completely independent DisplayPose, cloth, facial, and RigProfile states!
    auto syncLeadLiveInstances = [&](SlotInstance& inst, const std::string& slotLabel,
                                     const std::string& source, const std::string& charCode,
                                     const std::vector<LiveSceneActor>& matched) -> bool {
      if (matched.empty()) {
        inst.ReleaseMirrors();
        // Preserve Replace-mode spawned stand-ins (missing_lead = spawn) across frames while lead is absent!
        if (!inst.isSpawned) {
          inst.ReleaseDisplay();
          inst.root = {};
          inst.animator = {};
          inst.active = false;
        }
        return false;
      }
      size_t primaryIdx = 0;
      if (!inst.isSpawned && inst.display && Alive(inst.root.Get()) && inst.display->ReadyOrPrepared()) {
        void* curRoot = inst.root.Get();
        for (size_t i = 0; i < matched.size(); ++i) {
          if (matched[i].root == curRoot) {
            // Stay pinned to current primary if it remains in the same World-vs-UI tier and within 45m.
            if (matched[i].isUi == matched[0].isUi &&
                (matched[i].isUi || !hasCurCamPos || matched[i].dist <= 45.f)) {
              primaryIdx = i;
            }
            break;
          }
        }
      }
      const auto& prim = matched[primaryIdx];
      std::set<void*> nextMirrorRoots;
      for (size_t i = 0; i < matched.size(); ++i) {
        if (i != primaryIdx) nextMirrorRoots.insert(matched[i].root);
      }
      // Step 1: Release mirrors that disappeared or are being promoted to primary (prevents DisplayPose conflict).
      for (auto mit = inst.mirrorInstances.begin(); mit != inst.mirrorInstances.end();) {
        if (!nextMirrorRoots.count(mit->first) || !mit->second) {
          if (mit->second) {
            if (auto a = mit->second->animator.Get()) liveOwnedAnimators.erase(a);
            mit->second->ReleaseAll();
          }
          mit = inst.mirrorInstances.erase(mit);
          leadClaimMutated = true;
          InvalidateActiveRootIndex();
        } else {
          ++mit;
        }
      }
      // Step 2: Bind primary instance.
      const void* prevPrimRoot = inst.root.Get();
      const bool primNeedsBind =
          inst.isSpawned || !inst.display || !inst.display->ReadyOrPrepared() ||
          prevPrimRoot != prim.root || inst.animator.Get() != prim.animator;
      if (primNeedsBind) {
        leadClaimMutated = true;
        if (prevPrimRoot && prevPrimRoot != prim.root) {
          stageAnchors.erase(sid);
          stageEffectiveAnchors.erase(sid);
          followingStageAnchors.erase(sid);
        }
        if (inst.isSpawned || inst.authorSpawn || inst.gameSpawn) {
          inst.ReleaseAll();
          inst.ownerPackage = p.id;
          inst.source = source;
        } else {
          inst.ReleaseDisplay();
        }
        NpcLodTakeoverGuard lodGuard;
        try {
          lodGuard.Acquire(prim.root);
          const bool deopt = RuntimeGameBones::DisplayPose::EnsureDeoptimizedHierarchy(prim.root, prim.animator);
          if (deopt) {
            if (auto regIt = actorRegistry.find(prim.root); regIt != actorRegistry.end())
              CacheActorSkinsOnce(regIt->second, prim.root);
          }
          inst.root = Ref::Make(prim.root, true);
          inst.animator = Ref::Make(prim.animator, true);
          inst.isSpawned = false;
          auto rootTr = Call(RuntimeGameBones::api.componentTransform, prim.animator);
          inst.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charCode, {});
          BindDisplayForSlot(inst, prim.root, prim.animator);
          if (inst.display && (!inst.metrics.valid || inst.metrics.height <= 0.1) && !inst.leafBones.empty()) {
            const auto fromLeaves = RuntimeGameBones::MeasureFromLeafBones(rootTr, inst.leafBones, charCode, {});
            if (fromLeaves.valid && fromLeaves.height > 0.1) inst.metrics = fromLeaves;
          }
          // IMPORTANT: Set domain flags & commit LOD lock AFTER BindDisplayForSlot (which calls ReleaseDisplay internally)!
          inst.isStoryActor = prim.isStory;
          inst.isUiActor = prim.isUi;
          inst.isMirrorInstance = false;
          inst.active = (inst.display != nullptr);
          if (inst.active) {
            lodGuard.CommitTo(inst);
            InvalidateActiveRootIndex();
            Log("[STAGE-LIVE-TAKEOVER] mod=%s session=%llu slot=%s char=%s path=%s height=%.3f ui=%d story=%d",
                p.id.c_str(), static_cast<unsigned long long>(sid.value), slotLabel.c_str(),
                charCode.c_str(), prim.path.c_str(), inst.metrics.height, int(prim.isUi),
                int(storyActive || prim.isStory));
          } else {
            lodGuard.Rollback();
            inst.root = {};
            inst.animator = {};
            inst.metrics = {};
          }
        } catch (const std::exception& error) {
          lodGuard.Rollback();
          inst.ReleaseDisplay();
          inst.root = {};
          inst.animator = {};
          inst.metrics = {};
          inst.active = false;
          if (errorBudget++ < 16)
            Log("[STAGE-LIVE-TAKEOVER-GAP] mod=%s session=%llu slot=%s char=%s reason=%s",
                p.id.c_str(), static_cast<unsigned long long>(sid.value), slotLabel.c_str(),
                charCode.c_str(), error.what());
        }
      } else {
        inst.isStoryActor = prim.isStory;
        inst.isUiActor = prim.isUi;
        inst.isMirrorInstance = false;
        inst.active = true;
        if ((!inst.metrics.valid || inst.metrics.height <= 0.1) && Alive(inst.animator.Get())) {
          try {
            auto rootTr = Call(RuntimeGameBones::api.componentTransform, inst.animator.Get());
            if (Alive(rootTr)) inst.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charCode, {});
          } catch (...) {}
        }
      }
      // Step 3: Bind every additional matched live instance (UI preview, extra NPC/world copy) independently!
      for (size_t i = 0; i < matched.size(); ++i) {
        if (i == primaryIdx) continue;
        const auto& ma = matched[i];
        auto& mp = inst.mirrorInstances[ma.root];
        if (!mp) mp = std::make_unique<SlotInstance>();
        SlotInstance& m = *mp;
        m.ownerPackage = p.id;
        m.source = source;
        const bool mNeedsBind =
            !m.display || !m.display->ReadyOrPrepared() || m.root.Get() != ma.root || m.animator.Get() != ma.animator;
        if (mNeedsBind) {
          leadClaimMutated = true;
          m.ReleaseDisplay();
          NpcLodTakeoverGuard mLodGuard;
          try {
            mLodGuard.Acquire(ma.root);
            const bool deopt = RuntimeGameBones::DisplayPose::EnsureDeoptimizedHierarchy(ma.root, ma.animator);
            if (deopt) {
              if (auto regIt = actorRegistry.find(ma.root); regIt != actorRegistry.end())
                CacheActorSkinsOnce(regIt->second, ma.root);
            }
            m.root = Ref::Make(ma.root, true);
            m.animator = Ref::Make(ma.animator, true);
            m.isSpawned = false;
            auto rootTr = Call(RuntimeGameBones::api.componentTransform, ma.animator);
            m.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charCode, {});
            if (!p.program->rigProfiles.empty())
              m.profile = EiemRigProfile::Evaluate(p.program->rigProfiles, m.metrics);
            BindDisplayForSlot(m, ma.root, ma.animator);
            if (m.display && (!m.metrics.valid || m.metrics.height <= 0.1) && !m.leafBones.empty()) {
              const auto fromLeaves = RuntimeGameBones::MeasureFromLeafBones(rootTr, m.leafBones, charCode, {});
              if (fromLeaves.valid && fromLeaves.height > 0.1) m.metrics = fromLeaves;
            }
            if (!p.program->rigProfiles.empty())
              m.profile = EiemRigProfile::Evaluate(p.program->rigProfiles, m.metrics);
            // Set domain flags & commit LOD lock AFTER BindDisplayForSlot!
            m.isStoryActor = ma.isStory;
            m.isUiActor = ma.isUi;
            m.isMirrorInstance = true;
            m.active = (m.display != nullptr);
            if (m.active) {
              mLodGuard.CommitTo(m);
              InvalidateActiveRootIndex();
              Log("[STAGE-LIVE-MIRROR] mod=%s session=%llu slot=%s char=%s path=%s height=%.3f ui=%d story=%d",
                  p.id.c_str(), static_cast<unsigned long long>(sid.value), slotLabel.c_str(),
                  charCode.c_str(), ma.path.c_str(), m.metrics.height, int(ma.isUi),
                  int(storyActive || ma.isStory));
            } else {
              mLodGuard.Rollback();
              m.root = {};
              m.animator = {};
              m.metrics = {};
            }
          } catch (const std::exception& error) {
            mLodGuard.Rollback();
            m.ReleaseDisplay();
            m.root = {};
            m.animator = {};
            m.metrics = {};
            m.active = false;
            if (errorBudget++ < 16)
              Log("[STAGE-LIVE-MIRROR-GAP] mod=%s session=%llu slot=%s char=%s reason=%s",
                  p.id.c_str(), static_cast<unsigned long long>(sid.value), slotLabel.c_str(),
                  charCode.c_str(), error.what());
          }
        } else {
          m.isStoryActor = ma.isStory;
          m.isUiActor = ma.isUi;
          m.isMirrorInstance = true;
          m.active = true;
          if ((!m.metrics.valid || m.metrics.height <= 0.1) && Alive(m.animator.Get())) {
            try {
              auto rootTr = Call(RuntimeGameBones::api.componentTransform, m.animator.Get());
              if (Alive(rootTr)) m.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charCode, {});
            } catch (...) {}
          }
          if (!p.program->rigProfiles.empty())
            m.profile = EiemRigProfile::Evaluate(p.program->rigProfiles, m.metrics);
          else
            m.profile.clear();
        }
      }
      return inst.active;
    };

    const EiemShapeAnimation::Player* playerPtr = nullptr;
    if (auto pIt = RuntimeControls::animations.find(p.id); pIt != RuntimeControls::animations.end())
      playerPtr = &pIt->second;

    std::vector<void*> activeMirrorLeadRoots;
    auto syncSpawnedSingle = [&](SlotInstance& target, const EiemControlProgram::Program::ActorSlot& slotDef,
                                 const std::string& source, bool targetSourceChanged) {
      if (source.empty() || source == "none" || source == "hidden") {
        if (target.active || target.isSpawned || target.root.Get() || !target.mirrorInstances.empty()) {
          target.ReleaseAll();
          target.ownerPackage = p.id;
          ++spawnRevision;
        }
        target.metrics = {};
        return;
      }
      if (source.rfind("squad:", 0) == 0) {
        const int idx = std::atoi(source.c_str() + 6);
        const SquadEntry* found = nullptr;
        for (const auto& sq : cachedSquad) {
          if (sq.slotIndex == idx && Alive(sq.root.Get()) && Alive(sq.animator.Get())) {
            found = &sq;
            break;
          }
        }
        if (!target.isSpawned && target.display) target.ReleaseDisplay();
        std::string charCode;
        if (found && !found->code.empty()) {
          charCode = found->code;
        } else if (cachedSquad.empty() && !targetSourceChanged && target.isSpawned && target.gameSpawn &&
                   Alive(target.root.Get()) && !target.gameSpawn->charId.empty()) {
          charCode = target.gameSpawn->charId;
        }
        if (!storyActive && !charCode.empty()) {
          EnsureGameStandInSpawned(p, slotDef, charCode, target, clonesThisFrame);
          target.active = Alive(target.root.Get());
          if (target.active && (!target.metrics.valid || target.metrics.height <= 0.1) && FullResourceReload::api.goTransform) {
            try {
              auto rootTr = Call(FullResourceReload::api.goTransform, target.root.Get());
              if (Alive(rootTr)) target.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charCode, {});
            } catch (...) {}
          }
        } else {
          if (target.active || target.isSpawned || target.gameSpawn || target.root.Get()) {
            target.ReleaseAll();
            target.ownerPackage = p.id;
            target.source = source;
            ++spawnRevision;
          }
          target.metrics = {};
          target.metrics.code = charCode;
          target.active = false;
        }
        return;
      }
      if (source.rfind("author:", 0) == 0) {
        const auto ref = source.substr(7);
        const std::string prefabId = p.program->actorPrefabs.count(ref) ? ref : ("ActorPrefab" + ref);
        auto pfIt = p.program->actorPrefabs.find(prefabId);
        if (pfIt != p.program->actorPrefabs.end()) {
          if (!storyActive) {
            EnsureAuthorPrefabSpawned(p, pfIt->second, target, clonesThisFrame);
            target.active = Alive(target.root.Get());
          } else {
            target.ReleaseAll();
            target.ownerPackage = p.id;
            target.metrics = {};
            target.metrics.authorId = pfIt->second.name;
            target.active = false;
          }
        }
        return;
      }
      if (source.rfind("game:", 0) == 0) {
        const auto charId = source.substr(5);
        if (!storyActive) {
          if (!target.isSpawned && target.display) target.ReleaseDisplay();
          EnsureGameStandInSpawned(p, slotDef, charId, target, clonesThisFrame);
          target.active = Alive(target.root.Get());
          if (target.active && (!target.metrics.valid || target.metrics.height <= 0.1) && FullResourceReload::api.goTransform) {
            try {
              auto rootTr = Call(FullResourceReload::api.goTransform, target.root.Get());
              if (Alive(rootTr)) target.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charId, {});
            } catch (...) {}
          }
        } else {
          target.ReleaseAll();
          target.ownerPackage = p.id;
          target.metrics = {};
          target.metrics.code = charId;
          target.active = false;
        }
      }
    };

    for (size_t sIdx = 0; sIdx < stage.slots.size(); ++sIdx) {
      const auto& slotId = stage.slots[sIdx];
      auto defIt = p.program->actorSlots.find(slotId);
      if (defIt == p.program->actorSlots.end()) continue;
      const auto& slotDef = defIt->second;
      const bool isLead = (sIdx == 0);
      const EiemAnim::StageSlotKey key{sid, slotId};

      auto& slState = session.stage->slots[slotId];
      if (slState.source.empty()) {
        slState.source = slotDef.defaultSource;
        publish = true;
      }
      const std::string& source = slState.source;

      aliveSlotKeys.insert(key);
      auto& inst = slots[key];
      inst.ownerPackage = p.id;
      const bool sourceChanged = inst.source != source;
      if (sourceChanged) {
        inst.ReleaseAll();
        inst.ownerPackage = p.id;
        inst.source = source;
        inst.metrics = {};
        if (isLead && gReplace) {
          stageAnchors.erase(sid);
          stageEffectiveAnchors.erase(sid);
        }
      }

      // In Replace Mode, ONLY the lead slot (first slot of a stage) takes over matching live scene actor(s)
      // via DisplayPose (with per-instance isolated mirrors across World / UI / NPC / Story!).
      const bool allowLiveTakeover = gReplace && isLead;
      if (!allowLiveTakeover) {
        if (!inst.isSpawned && inst.display) {
          inst.ReleaseMirrors();
          inst.ReleaseDisplay();
        }
        syncSpawnedSingle(inst, slotDef, source, sourceChanged);
        // Mirror companion/prop/attachment slots onto every active mirrored Lead instance
        // (e.g. when both Main Squad Wulfa and NPC Wulfa are in-scene, BOTH get full partners/beds/props!).
        if (!isLead) {
          if (activeMirrorLeadRoots.empty()) {
            if (!inst.mirrorInstances.empty()) inst.ReleaseMirrors();
          } else {
            for (auto mit = inst.mirrorInstances.begin(); mit != inst.mirrorInstances.end();) {
              const bool keep = std::find(activeMirrorLeadRoots.begin(), activeMirrorLeadRoots.end(), mit->first) !=
                                activeMirrorLeadRoots.end();
              if (!keep || !mit->second) {
                if (mit->second) mit->second->ReleaseAll();
                mit = inst.mirrorInstances.erase(mit);
                InvalidateActiveRootIndex();
                ++spawnRevision;
              } else {
                ++mit;
              }
            }
            for (void* mRoot : activeMirrorLeadRoots) {
              auto& mp = inst.mirrorInstances[mRoot];
              if (!mp) mp = std::make_unique<SlotInstance>();
              SlotInstance& m = *mp;
              m.ownerPackage = p.id;
              const bool mSourceChanged = (m.source != source);
              if (mSourceChanged) {
                m.ReleaseAll();
                m.ownerPackage = p.id;
                m.source = source;
                m.metrics = {};
              }
              m.isMirrorInstance = true;
              syncSpawnedSingle(m, slotDef, source, mSourceChanged);
              m.isMirrorInstance = true;
              if (!p.program->rigProfiles.empty()) {
                const bool mNeedEval =
                    m.profileEvalProgramPtr != p.program.get() ||
                    m.profileEvalControlRev != RuntimeControls::revision ||
                    m.profileEvalCode != m.metrics.code ||
                    m.profileEvalBodyType != m.metrics.bodyType ||
                    std::abs(m.profileEvalHeight - m.metrics.height) > 1e-4;
                if (mNeedEval) {
                  m.profile = EiemRigProfile::Evaluate(p.program->rigProfiles, m.metrics);
                  m.profileEvalProgramPtr = p.program.get();
                  m.profileEvalControlRev = RuntimeControls::revision;
                  m.profileEvalCode = m.metrics.code;
                  m.profileEvalBodyType = m.metrics.bodyType;
                  m.profileEvalHeight = m.metrics.height;
                }
              } else {
                m.profile.clear();
              }
            }
          }
        }
      } else if (source.empty() || source == "none" || source == "hidden") {
        if (inst.active || inst.isSpawned || inst.root.Get() || !inst.mirrorInstances.empty()) {
          inst.ReleaseAll();
          inst.ownerPackage = p.id;
          ++spawnRevision;
        }
        inst.metrics = {};
      } else if (source.rfind("squad:", 0) == 0) {
        if (hasCachedLead && !leadClaimMutated && cachedLeadSrc == source) {
          syncLeadLiveInstances(inst, slotId, source, cachedLeadCode, cachedLeadMatches);
        } else {
          std::vector<LiveSceneActor> matched;
          std::string sqCode;
          collectLeadMatches(source, key, matched, sqCode);
          syncLeadLiveInstances(inst, slotId, source, sqCode, matched);
        }
      } else if (source.rfind("author:", 0) == 0) {
        syncSpawnedSingle(inst, slotDef, source, sourceChanged);
      } else if (source.rfind("game:", 0) == 0) {
        const auto charId = source.substr(5);
        bool boundLive = false;
        if (hasCachedLead && !leadClaimMutated && cachedLeadSrc == source) {
          boundLive = syncLeadLiveInstances(inst, slotId, source, charId, cachedLeadMatches);
        } else {
          std::vector<LiveSceneActor> matched;
          std::string code;
          collectLeadMatches(source, key, matched, code);
          boundLive = syncLeadLiveInstances(inst, slotId, source, charId, matched);
        }
        if (!boundLive && leadCanSpawn && !storyActive) {
          EnsureGameStandInSpawned(p, slotDef, charId, inst, clonesThisFrame);
          inst.active = Alive(inst.root.Get());
          if (inst.active && (!inst.metrics.valid || inst.metrics.height <= 0.1) && FullResourceReload::api.goTransform) {
            try {
              auto rootTr = Call(FullResourceReload::api.goTransform, inst.root.Get());
              if (Alive(rootTr)) inst.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charId, {});
            } catch (...) {}
          }
        } else if (!boundLive) {
          inst.ReleaseAll();
          inst.ownerPackage = p.id;
          inst.active = false;
        }
      }
      if (isLead && allowLiveTakeover && !inst.isSpawned && inst.active) {
        for (const auto& [mRoot, mPtr] : inst.mirrorInstances) {
          if (mPtr && mPtr->active && Alive(mPtr->root.Get()) && activeMirrorLeadRoots.size() < 4)
            activeMirrorLeadRoots.push_back(mRoot);
        }
      }

      if (!p.program->rigProfiles.empty()) {
        const bool needProfileEval =
            inst.profileEvalProgramPtr != p.program.get() ||
            inst.profileEvalControlRev != RuntimeControls::revision ||
            inst.profileEvalCode != inst.metrics.code ||
            inst.profileEvalBodyType != inst.metrics.bodyType ||
            std::abs(inst.profileEvalHeight - inst.metrics.height) > 1e-4;
        if (needProfileEval) {
          inst.profile = EiemRigProfile::Evaluate(p.program->rigProfiles, inst.metrics);
          inst.profileEvalProgramPtr = p.program.get();
          inst.profileEvalControlRev = RuntimeControls::revision;
          inst.profileEvalCode = inst.metrics.code;
          inst.profileEvalBodyType = inst.metrics.bodyType;
          inst.profileEvalHeight = inst.metrics.height;
        }
        const auto& nextProfile = inst.profile;
        if (slState.rigProfile != nextProfile) {
          slState.rigProfile = nextProfile;
          if (!session.syncMaster) {
            const double newDur = eng.ComputeTimelineDuration(p, playerPtr, session, session.timelineId);
            session.clock.duration = newDur;
            if (newDur > 0.0 && session.clock.time > newDur) {
              session.clock.time = session.clock.loop ? std::fmod(session.clock.time, newDur) : newDur;
            }
          }
          RuntimeControls::Changed(p.id);
          publish = true;
          Log("[STAGE-SLOT-PROFILE] mod=%s session=%llu slot=%s source=%s bodyType=%s profile=%s",
              p.id.c_str(), static_cast<unsigned long long>(sid.value), slotId.c_str(),
              source.c_str(), inst.metrics.bodyType.empty() ? "-" : inst.metrics.bodyType.c_str(),
              nextProfile.empty() ? "(default)" : nextProfile.c_str());
        }
      } else if (!inst.profile.empty() || !slState.rigProfile.empty()) {
        inst.profile.clear();
        inst.profileEvalProgramPtr = nullptr;
        inst.profileEvalControlRev = ~uint64_t(0);
        slState.rigProfile.clear();
      }
    }
  }
  if (leadClaimMutated) ++spawnRevision;

  bool slotsPruned = false;
  for (auto it = slots.begin(); it != slots.end();) {
    if (!aliveSlotKeys.count(it->first)) {
      it->second.ReleaseAll();
      it = slots.erase(it);
      slotsPruned = true;
    } else {
      ++it;
    }
  }
  if (slotsPruned) ++spawnRevision;
  for (auto it = stageAnchors.begin(); it != stageAnchors.end();) {
    if (!aliveAnchorSessions.count(it->first)) it = stageAnchors.erase(it);
    else ++it;
  }
  for (auto it = stageEffectiveAnchors.begin(); it != stageEffectiveAnchors.end();) {
    if (!aliveAnchorSessions.count(it->first)) it = stageEffectiveAnchors.erase(it);
    else ++it;
  }
  for (auto it = followingStageAnchors.begin(); it != followingStageAnchors.end();) {
    if (!aliveAnchorSessions.count(it->first)) it = followingStageAnchors.erase(it);
    else ++it;
  }
  static thread_local std::unordered_set<void*> nextOwnedAnims;
  nextOwnedAnims.clear();
  for (const auto& [k, inst] : slots) {
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.active && !si.isSpawned && si.display) {
        if (auto anim = si.animator.Get(); Alive(anim)) {
          nextOwnedAnims.insert(anim);
          if (!liveOwnedAnimators.count(anim)) liveOwnedAnimators.emplace(anim, si.animator);
        }
      }
    });
  }
  for (auto it = liveOwnedAnimators.begin(); it != liveOwnedAnimators.end();) {
    if (!nextOwnedAnims.count(it->first)) it = liveOwnedAnimators.erase(it);
    else ++it;
  }
  if (publish) RuntimeControls::PublishPanel(false);
  if (trackPerf) stagePerf.Add(stagePerf.syncTicks, perfStart);
}

} } // namespace Entry::RuntimeStage
#include "eiem_entry_stage_placement.h"
namespace Entry { namespace RuntimeStage {
} } // namespace Entry::RuntimeStage
#include "eiem_entry_stage_cloth.h"
namespace Entry { namespace RuntimeStage {
} } // namespace Entry::RuntimeStage
#include "eiem_entry_stage_groups.h"
namespace Entry { namespace RuntimeStage {
} } // namespace Entry::RuntimeStage
#include "eiem_entry_stage_pose.h"
namespace Entry { namespace RuntimeStage {
void* ReadNpcAvatarModelGo(void* avatarObj) noexcept {
  if (!avatarObj) return nullptr;
  if (api.npcAvatarGoRefOff != SIZE_MAX && api.npcGoRefGoOff != SIZE_MAX) {
    const char* refBase = nullptr;
    if (api.npcAvatarGoRefIsVal) {
      refBase = static_cast<const char*>(avatarObj) + api.npcAvatarGoRefOff;
    } else {
      void* refObj = nullptr;
      if (CopyRaw(static_cast<const char*>(avatarObj) + api.npcAvatarGoRefOff, &refObj, sizeof(refObj)) && refObj)
        refBase = static_cast<const char*>(refObj);
    }
    if (refBase) {
      void* go = nullptr;
      if (CopyRaw(refBase + api.npcGoRefGoOff, &go, sizeof(go)) && go) return go;
    }
  }
  void* getModelFn = api.npcAvatarGetModelGo ? api.npcAvatarGetModelGo : FullResourceReload::api.npcAvatarGetModel;
  if (getModelFn) {
    try { return Call(getModelFn, avatarObj); } catch (...) {}
  }
  return nullptr;
}

void* ReadNpcAvatarAnimator(void* avatarObj) noexcept {
  if (!avatarObj || api.npcAvatarGoRefOff == SIZE_MAX || api.npcGoRefAnimatorOff == SIZE_MAX) return nullptr;
  const char* refBase = nullptr;
  if (api.npcAvatarGoRefIsVal) {
    refBase = static_cast<const char*>(avatarObj) + api.npcAvatarGoRefOff;
  } else {
    void* refObj = nullptr;
    if (CopyRaw(static_cast<const char*>(avatarObj) + api.npcAvatarGoRefOff, &refObj, sizeof(refObj)) && refObj)
      refBase = static_cast<const char*>(refObj);
  }
  if (!refBase) return nullptr;
  void* anim = nullptr;
  if (CopyRaw(refBase + api.npcGoRefAnimatorOff, &anim, sizeof(anim)) && Alive(anim)) return anim;
  return nullptr;
}

bool InspectAndRecordNpcAvatar(void* avatarObj, void* crowdComp, bool runModOverlay,
                               void** outRootGo) noexcept {
  if (outRootGo) *outRootGo = nullptr;
  if (!avatarObj || !RuntimeShapes::managedAlive) return false;
  void* rootGo = ReadNpcAvatarModelGo(avatarObj);
  if (!Alive(rootGo) || IsSpawnedOrRetiredRoot(rootGo)) return false;
  if (outRootGo) *outRootGo = rootGo;
  void* bodyAnim = ReadNpcAvatarAnimator(avatarObj);

  std::string rawId, corrChar, meshName, cpuAnim;
  int tplType = 0;
  if (api.npcAvatarParamsOff != SIZE_MAX) {
    const char* paramsBase = nullptr;
    if (api.npcAvatarParamsIsVal) {
      paramsBase = static_cast<const char*>(avatarObj) + api.npcAvatarParamsOff;
    } else {
      void* paramsObj = nullptr;
      if (CopyRaw(static_cast<const char*>(avatarObj) + api.npcAvatarParamsOff, &paramsObj, sizeof(paramsObj)) && paramsObj)
        paramsBase = static_cast<const char*>(paramsObj) + 2 * sizeof(void*);
    }
    if (paramsBase) {
      auto readParamStr = [&](size_t off) -> std::string {
        if (off == SIZE_MAX) return {};
        void* strObj = nullptr;
        if (!CopyRaw(paramsBase + off, &strObj, sizeof(strObj))) return {};
        if (!IsSystemStringObject(strObj)) return {};
        auto s = String(strObj);
        return s == "<unreadable-string>" ? std::string{} : s;
      };
      rawId = readParamStr(api.npcParamsIdOff);
      corrChar = readParamStr(api.npcParamsCorrCharOff);
      meshName = readParamStr(api.npcParamsMeshNameOff);
      cpuAnim = readParamStr(api.npcParamsCpuAnimOff);
      if (api.npcParamsTplTypeOff != SIZE_MAX) {
        int32_t tv = 0;
        if (CopyRaw(paramsBase + api.npcParamsTplTypeOff, &tv, sizeof(tv))) tplType = int(tv);
      }
    }
  }

  std::string stem;
  std::string shortCode;
  std::string templateId = EiemRigProfile::NormalizeKey(rawId);

  // 1. Playable operator standing as a hub/spaceship NPC (correspondingCharId = chr_DDDD_name).
  if (!corrChar.empty()) {
    if (!ExtractCharacterTokenFromText(corrChar, stem, shortCode)) {
      stem = EiemRigProfile::NormalizeKey(corrChar);
      shortCode = EiemRigProfile::ShortCharacter(stem);
    }
  }
  // 2. Actor-grade NPC mesh path (AvatarMesh/Actor/<codename>...).
  if (stem.empty() && !meshName.empty()) {
    std::string slashMesh = FullResourceReload::NormalizeAssetPath(meshName);
    std::replace(slashMesh.begin(), slashMesh.end(), '.', '/');
    if (const auto actorPos = slashMesh.find("avatarmesh/actor/"); actorPos != std::string::npos) {
      std::string rawCode = slashMesh.substr(actorPos + 17);
      if (const auto cut = rawCode.find_first_of("/."); cut != std::string::npos) rawCode.resize(cut);
      rawCode = EiemRigProfile::NormalizeKey(rawCode);
      size_t digitCut = rawCode.size();
      while (digitCut > 0 && std::isdigit(static_cast<unsigned char>(rawCode[digitCut - 1]))) --digitCut;
      if (digitCut >= 3 && digitCut < rawCode.size()) rawCode.resize(digitCut);
      if (rawCode.size() >= 3) {
        // Collapse suffix-extended actor variants (e.g. ruanyihq -> ruanyi, andrewhq -> andrew)
        // to their canonical discoveredMajorNpcs base whenever available.
        std::string resolvedCode = rawCode;
        if (!discoveredMajorNpcs.count("npc_major_" + rawCode)) {
          for (const auto& [candBase, _] : discoveredMajorNpcs) {
            if (candBase.rfind("npc_major_", 0) == 0 && candBase.size() > 14) {
              const std::string shorter = candBase.substr(10);
              if (rawCode.size() > shorter.size() && rawCode.rfind(shorter, 0) == 0) {
                resolvedCode = shorter;
                break;
              }
            }
          }
        }
        std::string tmpStem, tmpShort;
        if (!rawId.empty() && ExtractCharacterTokenFromText(rawId, tmpStem, tmpShort) &&
            tmpStem.rfind("chr_", 0) == 0) {
          stem = std::move(tmpStem);
          shortCode = std::move(tmpShort);
        } else if (auto opIt = discoveredShortToStem.find(resolvedCode);
                   opIt != discoveredShortToStem.end() && opIt->second.rfind("chr_", 0) == 0) {
          stem = opIt->second;
          shortCode = resolvedCode;
        } else {
          stem = "npc_major_" + resolvedCode;
          shortCode = resolvedCode;
        }
      }
    }
  }
  // 3. Fallback via avatarParams.id ONLY for explicit character/major/special tokens (chr_DDDD_*,
  //    npc_major_*, npc_spl_*); never record crowd pedestrians or world objects (npc_tpl_*, npc_obj_*)!
  if (stem.empty() && !templateId.empty() && !HasExcludedVariantToken(templateId)) {
    if (ExtractCharacterTokenFromText(templateId, stem, shortCode)) {
      if (stem.rfind("npc_major_", 0) == 0 && stem.size() > 10) shortCode = stem.substr(10);
    }
  }

  // Match NPCAvatarManager.ShouldCreateByPostModel(templateType) when bound (falls back to
  // ENPCTemplateType::Character == 2). PostModel NPCs instantiate a Prefab natively handled at
  // load time by DemandNativeAssembly and never need runtime overlay.
  bool isPostModelNpc = (tplType == 2);
  if (api.npcShouldCreateByPostModel) {
    static std::unordered_map<int, bool> postModelTypeCache;
    if (auto it = postModelTypeCache.find(tplType); it != postModelTypeCache.end()) {
      isPostModelNpc = it->second;
    } else {
      try {
        int32_t tv = int32_t(tplType);
        void* pmArgs[] = {&tv};
        isPostModelNpc = (Scalar<unsigned char>(api.npcShouldCreateByPostModel, nullptr, pmArgs) != 0);
        if (postModelTypeCache.size() < 64) postModelTypeCache.emplace(tplType, isPostModelNpc);
      } catch (...) {}
    }
  }
  if (!stem.empty() && shortCode.empty()) shortCode = StripNpcPrefix(stem);
  const bool anyActiveTargets = DemandLoadingProbe::HasActiveTargets();
  std::vector<uint64_t> npcMeshPathHashes;
  if (!isPostModelNpc && api.npcAvatarMeshConfigField && (!stem.empty() || anyActiveTargets)) {
    void* meshSo = ReadFieldPtr(avatarObj, api.npcAvatarMeshConfigField);
    if (Alive(meshSo)) npcMeshPathHashes = CollectNpcSubMeshPathHashes(meshSo);
  }

  bool recorded = false;
  if (!stem.empty()) {
    const std::string bt = EiemCharacterMods::BodyType(cpuAnim);
    if (!bt.empty()) {
      RuntimeGameBones::RecordBodyType(stem, bt);
      if (!shortCode.empty()) RuntimeGameBones::RecordBodyType(shortCode, bt);
    }
    nonCharacterRoots.erase(rootGo);
    if (liveWorldNpcRoots.size() > 128) {
      for (auto it = liveWorldNpcRoots.begin(); it != liveWorldNpcRoots.end();) {
        if (!Alive(it->second.root.Get())) it = liveWorldNpcRoots.erase(it);
        else ++it;
      }
    }
    auto curIt = liveWorldNpcRoots.find(rootGo);
    const bool changed = (curIt == liveWorldNpcRoots.end() ||
                          curIt->second.stem != stem ||
                          curIt->second.shortCode != shortCode ||
                          curIt->second.templateId != templateId ||
                          curIt->second.npcMeshPathHashes != npcMeshPathHashes ||
                          curIt->second.animator.Get() != bodyAnim ||
                          curIt->second.npcAvatar.Get() != avatarObj ||
                          curIt->second.npcCrowd.Get() != crowdComp);
    if (changed) {
      LiveWorldNpc rec;
      rec.root = Ref::Make(rootGo, true);
      rec.animator = Alive(bodyAnim) ? Ref::Make(bodyAnim, true) : Ref{};
      rec.npcAvatar = Ref::Make(avatarObj, true);
      rec.npcCrowd = crowdComp ? Ref::Make(crowdComp, true) : Ref{};
      rec.stem = stem;
      rec.shortCode = shortCode;
      rec.templateId = templateId;
      rec.bodyType = bt;
      rec.npcMeshPathHashes = npcMeshPathHashes;
      liveWorldNpcRoots[rootGo] = std::move(rec);
      ++worldNpcRevision;
    }
    recorded = true;
  }

  // Strictly logical-path-matched overlay for CreateNpcComponent NPCs (Common/VIP).
  // Hits ONLY when a Format-3 Mod target's exact logical resource path matches one of the
  // SubMeshInfo.meshPathHash entries directly loaded by this NPC's NPCAvatarMeshAssetsSO.
  if (runModOverlay && anyActiveTargets && !isPostModelNpc && !npcMeshPathHashes.empty()) {
    ObserveNpcForModOverlay(rootGo, stem, false, npcMeshPathHashes);
  }
  return recorded;
}

using NpcAvatarStartFn = void (*)(void*, void*, void*);
using NpcAvatarResetFn = void (*)(void*, void*);
NpcAvatarStartFn originalNpcAvatarStart = nullptr;
NpcAvatarResetFn originalNpcAvatarReset = nullptr;

void NpcAvatarStartHook(void* self, void* crowdComp, void* methodInfo) {
  if (self && RuntimeShapes::managedAlive && RuntimeShapes::Main())
    EntryForceLod::NpcStarting(self, crowdComp);
  originalNpcAvatarStart(self, crowdComp, methodInfo);
  if (IsSpawningStandIn() || !RuntimeShapes::enabled || !RuntimeShapes::managedAlive || !RuntimeShapes::Main()) {
    return;
  }
  try {
    InspectAndRecordNpcAvatar(self, crowdComp, true);
  } catch (...) {}
}

void ForgetNpcLodOwner(void* avatar, void*& crowd) {
  // Drop old slot ownership without sending -1 into a recycled instance.
  for (auto& pair : slots) {
    ForEachSlotInstance(pair.second, [&](SlotInstance& slot) {
      if (slot.npcLodAvatar.Get() == avatar) {
        if (!crowd) crowd = slot.npcLodCrowd.Get();
        slot.npcLodAvatar = {};
        slot.npcLodCrowd = {};
      } else if (crowd && slot.npcLodCrowd.Get() == crowd && !slot.npcLodAvatar.Get()) {
        slot.npcLodCrowd = {};
      }
    });
  }
}

void NpcAvatarResetHook(void* self, void* methodInfo) {
  if (!self || !RuntimeShapes::managedAlive || !RuntimeShapes::Main())
    return originalNpcAvatarReset(self, methodInfo);

  void* crowd = nullptr;
  try {
    void* root = ReadNpcAvatarModelGo(self);
    auto it = liveWorldNpcRoots.find(root);
    // A late Reset must not evict a replacement avatar already using this root.
    if (root && (it == liveWorldNpcRoots.end() || it->second.npcAvatar.Get() == self)) {
      if (it != liveWorldNpcRoots.end()) crowd = it->second.npcCrowd.Get();
      RestoreAndReleaseNpcModOverlay(root);
      nonCharacterRoots.erase(root);
      if (liveWorldNpcRoots.erase(root)) ++worldNpcRevision;
    }
    ForgetNpcLodOwner(self, crowd);
  } catch (...) {}
  EntryForceLod::ResetNpc(self, crowd, methodInfo, originalNpcAvatarReset);
}

void InstallOptional(void** assemblies, size_t count) noexcept {
  try {
    auto transform = FindClass("UnityEngine", "Transform", assemblies, count);
    auto go = FindClass("UnityEngine", "GameObject", assemblies, count);
    auto obj = FindClass("UnityEngine", "Object", assemblies, count);
    if (!transform || !go || !obj) return;
    Api next;
    next.getPos = Exact(transform, "get_position", {}, "UnityEngine.Vector3", false);
    next.setPos = Exact(transform, "set_position", {"UnityEngine.Vector3"}, "System.Void", false);
    next.getRot = Exact(transform, "get_rotation", {}, "UnityEngine.Quaternion", false);
    next.setRot = Exact(transform, "set_rotation", {"UnityEngine.Quaternion"}, "System.Void", false);
    next.setLocalPos = Exact(transform, "set_localPosition", {"UnityEngine.Vector3"}, "System.Void", false);
    next.setLocalRot = Exact(transform, "set_localRotation", {"UnityEngine.Quaternion"}, "System.Void", false);
    next.getLossyScale = Exact(transform, "get_lossyScale", {}, "UnityEngine.Vector3", false);
    next.setLocalScale = Exact(transform, "set_localScale", {"UnityEngine.Vector3"}, "System.Void", false);
    next.setParent = Exact(transform, "SetParent", {"UnityEngine.Transform", "System.Boolean"}, "System.Void", false);
    next.transformClass = transform;
    if (auto arr = FindClass("System", "Array", assemblies, count))
      next.setArrayItem = Exact(arr, "SetValue", {"System.Object", "System.Int32"}, "System.Void", false);
    next.setActive = Exact(go, "SetActive", {"System.Boolean"}, "System.Void", false);
    if (il2cpp_resolve_icall) {
      next.getActiveSceneIcall = reinterpret_cast<void (*)(int32_t*)>(
          il2cpp_resolve_icall("UnityEngine.SceneManagement.SceneManager::GetActiveScene_Injected(UnityEngine.SceneManagement.Scene&)"));
    }
    next.getLayer = Exact(go, "get_layer", {}, "System.Int32", false);
    next.setLayer = Exact(go, "set_layer", {"System.Int32"}, "System.Void", false);
    if (auto renderer = FindClass("UnityEngine", "Renderer", assemblies, count)) {
      next.getRenderingLayerMask = Exact(renderer, "get_renderingLayerMask", {}, "System.UInt32", false);
      next.setRenderingLayerMask = Exact(renderer, "set_renderingLayerMask", {"System.UInt32"}, "System.Void", false);
      next.setForceRenderingOff = Exact(renderer, "set_forceRenderingOff", {"System.Boolean"}, "System.Void", false);
      next.setRendererEnabled = Exact(renderer, "set_enabled", {"System.Boolean"}, "System.Void", false);
      next.setSharedMaterial = Exact(renderer, "set_sharedMaterial", {"UnityEngine.Material"}, "System.Void", false);
      next.setSharedMaterials = Exact(renderer, "set_sharedMaterials", {"UnityEngine.Material[]"}, "System.Void", false);
    }
    next.setObjectName = Exact(obj, "set_name", {"System.String"}, "System.Void", false);
    next.materialClass = FindClass("UnityEngine", "Material", assemblies, count);
    if (auto behaviour = FindClass("UnityEngine", "Behaviour", assemblies, count))
      next.setBehaviourEnabled = Exact(behaviour, "set_enabled", {"System.Boolean"}, "System.Void", false);
    auto makeType = [](void* klass) -> Ref {
      if (!klass) return {};
      auto t = il2cpp_class_get_type(klass);
      auto obj = t ? il2cpp_type_get_object(t) : nullptr;
      return obj ? Ref::Make(obj, false) : Ref{};
    };
    if (auto mesh = FindClass("UnityEngine", "Mesh", assemblies, count)) {
      next.meshType = makeType(mesh);
      next.getMeshBounds = Exact(mesh, "get_bounds", {}, "UnityEngine.Bounds", false);
    }
    if (auto mf = FindClass("UnityEngine", "MeshFilter", assemblies, count)) {
      next.meshFilterType = makeType(mf);
      next.setFilterMesh = Exact(mf, "set_sharedMesh", {"UnityEngine.Mesh"}, "System.Void", false);
    }
    if (auto mr = FindClass("UnityEngine", "MeshRenderer", assemblies, count))
      next.meshRendererType = makeType(mr);
    if (auto smr = FindClass("UnityEngine", "SkinnedMeshRenderer", assemblies, count)) {
      next.setSkinMesh = Exact(smr, "set_sharedMesh", {"UnityEngine.Mesh"}, "System.Void", false);
      next.getSkinMesh = Exact(smr, "get_sharedMesh", {}, "UnityEngine.Mesh", false);
      next.setSkinBones = Exact(smr, "set_bones", {"UnityEngine.Transform[]"}, "System.Void", false);
      next.setSkinRootBone = Exact(smr, "set_rootBone", {"UnityEngine.Transform"}, "System.Void", false);
      next.setSkinningRoot = Exact(smr, "set_skinningRoot", {"UnityEngine.Transform"}, "System.Void", false);
      if (!next.setSkinningRoot && il2cpp_resolve_icall) {
        next.setSkinningRootIcall = reinterpret_cast<void (*)(void*, void*)>(
            il2cpp_resolve_icall("UnityEngine.SkinnedMeshRenderer::set_skinningRoot(UnityEngine.Transform)"));
      }
      next.setSkinBounds = NativeAuthorResources::LocalBoundsSetter(smr);
    }
    if (auto col = FindClass("UnityEngine", "Collider", assemblies, count)) {
      next.colliderType = makeType(col);
      next.setColliderEnabled = Exact(col, "set_enabled", {"System.Boolean"}, "System.Void", false);
    }
    {
      // Disable all FinalIK solvers and Grounders on spawned stand-ins using only base classes:
      // BipedIK & IK inherit from RootMotion.SolverManager, GrounderBipedIK inherits from Grounder.
      static constexpr std::pair<const char*, const char*> kSolverClasses[] = {
          {"RootMotion", "SolverManager"},
          {"RootMotion.FinalIK", "Grounder"},
          {"Beyond.Gameplay.Core", "SkeletalMorphCore"},
      };
      std::set<void*> addedClasses;
      for (const auto& [ns, clsName] : kSolverClasses) {
        if (auto k = FindClass(ns, clsName, assemblies, count); k && addedClasses.insert(k).second) {
          if (auto t = makeType(k); t.Get()) next.standInSolverTypes.push_back(std::move(t));
        }
      }
    }
    if (auto animator = FindClass("UnityEngine", "Animator", assemblies, count)) {
      next.getRuntimeController = Exact(animator, "get_runtimeAnimatorController", {},
                                        "UnityEngine.RuntimeAnimatorController", false);
      next.setRuntimeController = Exact(animator, "set_runtimeAnimatorController",
                                        {"UnityEngine.RuntimeAnimatorController"}, "System.Void", false);
      next.setAnimatorCulling = Exact(animator, "set_cullingMode",
                                      {"UnityEngine.AnimatorCullingMode"}, "System.Void", false);
    }
    next.cloneSingle = Exact(obj, "Internal_CloneSingle", {"UnityEngine.Object"}, "UnityEngine.Object", true);

    if (auto resMgr = FindClass("Beyond.Resource", "ResourceManager", assemblies, count)) {
      next.checkExists = Exact(resMgr, "CheckExists", {"System.String", "Beyond.Resource.RootCategory"}, "System.Boolean", true);
    }
    if (auto camera = FindClass("UnityEngine", "Camera", assemblies, count)) {
      next.getMainCamera = Exact(camera, "get_main", {}, "UnityEngine.Camera", true);
    }

    // Bind Beyond.Cfg.Tables (character, foresight, gacha, NPC, item) to auto-discover actors + official names.
    for (const char* ns : {"Beyond.Cfg", "Cfg", "Beyond.Gameplay", ""}) {
      auto tbl = FindClass(ns, "Tables", assemblies, count);
      if (!tbl) continue;
      void* mit = nullptr;
      while (auto m = il2cpp_class_get_methods(tbl, &mit)) {
        const char* mname = il2cpp_method_get_name(m);
        uint32_t impl = 0;
        if (!mname || il2cpp_method_get_param_count(m) != 0 ||
            !(il2cpp_method_get_flags(m, &impl) & 0x10) || !((MInfo*)m)->mp)
          continue;
        if (std::strcmp(mname, "get_characterTable") == 0) next.getCharacterTable = m;
        else if (std::strcmp(mname, "get_foresightCharGrowthTable") == 0) next.getForesightCharTable = m;
        else if (std::strcmp(mname, "get_gachaCharInfoTable") == 0) next.getGachaCharTable = m;
        else if (std::strcmp(mname, "get_npcTable") == 0) next.getNpcTable = m;
        else if (std::strcmp(mname, "get_npcInfoTable") == 0) next.getNpcInfoTable = m;
        else if (std::strcmp(mname, "get_npcPrefabCorrespondingCharTable") == 0) next.getNpcCorrCharTable = m;
        else if (std::strcmp(mname, "get_npcTemplateGroupTable") == 0) next.getNpcTemplateGroupTable = m;
        else if (std::strcmp(mname, "get_itemTable") == 0) next.getItemTable = m;
      }
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(tbl, &fit)) {
        const char* fname = il2cpp_field_get_name(f);
        if (!fname || !(il2cpp_field_get_flags(f) & 0x10)) continue;
        if (std::strcmp(fname, "s_characterTable") == 0) next.characterTableField = f;
        else if (std::strcmp(fname, "s_foresightCharGrowthTable") == 0) next.foresightCharTableField = f;
        else if (std::strcmp(fname, "s_gachaCharInfoTable") == 0) next.gachaCharTableField = f;
        else if (std::strcmp(fname, "s_npcTable") == 0) next.npcTableField = f;
        else if (std::strcmp(fname, "s_npcInfoTable") == 0) next.npcInfoTableField = f;
        else if (std::strcmp(fname, "s_npcPrefabCorrespondingCharTable") == 0) next.npcCorrCharTableField = f;
        else if (std::strcmp(fname, "s_npcTemplateGroupTable") == 0) next.npcTemplateGroupTableField = f;
        else if (std::strcmp(fname, "s_itemTable") == 0) next.itemTableField = f;
      }
      if (next.getCharacterTable || next.characterTableField || next.getItemTable || next.itemTableField) break;
    }

    // Bind native major NPC Avatar discovery & assembly APIs:
    //   - Beyond.NPC.NPCCrowdGlobalConfig.s_globalConfigAllAvatarParams (in-RAM, zero JSON disk I/O!)
    //   - Beyond.NPC.Avatar.NPCAvatarDefine / Beyond.NPC.Animation.NPCAnimDefine asset path resolvers
    //   - Beyond.Resource.SimpleAssetLoader + Beyond.NPC.NPCDowngradeConfig + NPCAvatarManager.CreateNpcComponent
    try {
      if (auto cfgCls = FindClass("Beyond.NPC", "NPCCrowdGlobalConfig", assemblies, count)) {
        void* fit = nullptr;
        while (auto f = il2cpp_class_get_fields(cfgCls, &fit)) {
          const char* fname = il2cpp_field_get_name(f);
          if (fname && std::strcmp(fname, "s_globalConfigAllAvatarParams") == 0 &&
              (il2cpp_field_get_flags(f) & 0x10)) {
            next.npcGlobalAvatarParamsField = f;
            break;
          }
        }
        next.npcGetAvatarGenericParams = Exact(
            cfgCls, "GetNPCAvatarGenericParams",
            {"System.String", "Beyond.NPC.Avatar.FNpcAvatarGenericParams&"},
            "System.Boolean", true);
      }
      if (auto paramCls = FindClass("Beyond.NPC.Avatar", "FNpcAvatarGenericParams", assemblies, count)) {
        uint32_t align = 0;
        const int32_t sz = il2cpp_class_value_size(paramCls, &align);
        if (sz > 0 && sz <= 4096) {
          next.npcAvatarGenericParamsClass = paramCls;
          next.npcAvatarGenericParamsSize = size_t(sz);
          void* fit = nullptr;
          while (auto f = il2cpp_class_get_fields(paramCls, &fit)) {
            if (il2cpp_field_get_flags(f) & 0x10) continue;
            const char* fn = il2cpp_field_get_name(f);
            if (!fn) continue;
            const size_t rawOff = il2cpp_field_get_offset(f);
            if (rawOff < 2 * sizeof(void*)) continue;
            const size_t unboxedOff = rawOff - 2 * sizeof(void*);
            if (std::strcmp(fn, "templateType") == 0 && unboxedOff + sizeof(int32_t) <= size_t(sz)) {
              next.npcParamsTplTypeOff = unboxedOff;
              continue;
            }
            if (unboxedOff + sizeof(void*) > size_t(sz)) continue;
            if (std::strcmp(fn, "avatarMeshName") == 0) next.npcParamsMeshNameOff = unboxedOff;
            else if (std::strcmp(fn, "cpuAnimationTempletName") == 0) next.npcParamsCpuAnimOff = unboxedOff;
            else if (std::strcmp(fn, "id") == 0) next.npcParamsIdOff = unboxedOff;
            else if (std::strcmp(fn, "correspondingCharId") == 0) next.npcParamsCorrCharOff = unboxedOff;
          }
        }
      }
      if (auto goRefCls = FindClass("Beyond.NPC.Avatar", "FNPCAvatarGOReference", assemblies, count)) {
        const bool goRefVal = FullResourceReload::InheritsClass(goRefCls, "System", "ValueType");
        const size_t hdr = goRefVal ? (2 * sizeof(void*)) : 0;
        void* fit = nullptr;
        while (auto f = il2cpp_class_get_fields(goRefCls, &fit)) {
          if (il2cpp_field_get_flags(f) & 0x10) continue;
          const char* fn = il2cpp_field_get_name(f);
          if (!fn) continue;
          const size_t rawOff = il2cpp_field_get_offset(f);
          if (rawOff < hdr) continue;
          const size_t off = rawOff - hdr;
          if (std::strcmp(fn, "animator") == 0) next.npcGoRefAnimatorOff = off;
          else if (std::strcmp(fn, "go") == 0) next.npcGoRefGoOff = off;
        }
      }
      if (auto avatarCls = FindClass("Beyond.NPC.Avatar", "NPCAvatar", assemblies, count)) {
        next.npcAvatarClass = avatarCls;
        next.npcAvatarGetModelGo = Exact(avatarCls, "GetModelGo", {}, "UnityEngine.GameObject", false);
        next.npcAvatarForceSetLod = EntryForceLod::ResolveForceSetLod(avatarCls);
        next.npcAvatarGetRenderVisible = Exact(avatarCls, "GetRenderVisible", {}, "System.Boolean", false);
        next.npcAvatarStartNpc = Exact(avatarCls, "StartNPC", {"Beyond.NPC.NPCCrowdEntityComponent"}, "System.Void", false);
        next.npcAvatarReset = Exact(avatarCls, "Reset", {}, "System.Void", false);
        void* fit = nullptr;
        while (auto f = il2cpp_class_get_fields(avatarCls, &fit)) {
          if (il2cpp_field_get_flags(f) & 0x10) continue;
          const char* fn = il2cpp_field_get_name(f);
          if (!fn) continue;
          auto ft = il2cpp_field_get_type(f);
          auto fc = ft ? il2cpp_class_from_type(ft) : nullptr;
          if (std::strcmp(fn, "avatarParams") == 0) {
            next.npcAvatarParamsOff = il2cpp_field_get_offset(f);
            next.npcAvatarParamsIsVal = fc && FullResourceReload::InheritsClass(fc, "System", "ValueType");
          } else if (std::strcmp(fn, "avatarGoRef") == 0) {
            next.npcAvatarGoRefOff = il2cpp_field_get_offset(f);
            next.npcAvatarGoRefIsVal = fc && FullResourceReload::InheritsClass(fc, "System", "ValueType");
          } else if (std::strcmp(fn, "avatarMeshConfig") == 0) {
            next.npcAvatarMeshConfigField = f;
          }
        }
      }
      if (auto crowdCls = FindClass("Beyond.NPC", "NPCCrowdEntityComponent", assemblies, count)) {
        next.npcCrowdForceSetLod = EntryForceLod::ResolveForceSetLod(crowdCls);
      }
      if (auto defCls = FindClass("Beyond.NPC.Avatar", "NPCAvatarDefine", assemblies, count)) {
        next.npcGetTempletPath = Exact(defCls, "GetAvatarTempletDataPathByName", {"System.String"}, "System.String", true);
        next.npcGetMeshPath = Exact(defCls, "GetAvatarMeshDataPathByName", {"System.String", "System.Boolean"}, "System.String", true);
      }
      if (auto animDefCls = FindClass("Beyond.NPC.Animation", "NPCAnimDefine", assemblies, count)) {
        next.npcGetCpuAnimPath = Exact(animDefCls, "GetAnimationAssetsPath", {"System.String"}, "System.String", true);
      }
      if (auto tSo = FindClass("Beyond.NPC.Avatar", "NPCAvatarTempletAssetsSO", assemblies, count))
        next.npcTempletSoType = makeType(tSo);
      if (auto mSo = FindClass("Beyond.NPC.Avatar", "NPCAvatarMeshAssetsSO", assemblies, count)) {
        next.npcMeshSoType = makeType(mSo);
        void* mit = nullptr;
        while (auto m = il2cpp_class_get_methods(mSo, &mit)) {
          const char* mname = il2cpp_method_get_name(m);
          uint32_t impl = 0;
          if (!mname || std::strcmp(mname, "GetAllAvatarSlotMeshAssets") != 0 ||
              il2cpp_method_get_param_count(m) != 0 ||
              (il2cpp_method_get_flags(m, &impl) & 0x10) || !((MInfo*)m)->mp)
            continue;
          next.npcMeshGetAllSlots = m;
          auto rt = il2cpp_method_get_return_type ? il2cpp_method_get_return_type(m) : nullptr;
          auto rc = (rt && il2cpp_type_get_type(rt) == 0x15) ? il2cpp_class_from_type(rt) : nullptr;
          if (rc) {
            void* fit = nullptr;
            while (auto f = il2cpp_class_get_fields(rc, &fit)) {
              if (il2cpp_field_get_flags(f) & 0x10) continue;
              const char* fn = il2cpp_field_get_name(f);
              if (!fn) continue;
              if (std::strcmp(fn, "_items") == 0) next.npcSlotListItemsField = f;
              else if (std::strcmp(fn, "_size") == 0) next.npcSlotListSizeField = f;
            }
          }
          break;
        }
      }
      if (auto lodCls = FindClass("Beyond.NPC.Avatar", "NPCAvatarLodMeshAssets", assemblies, count)) {
        if (!FullResourceReload::InheritsClass(lodCls, "System", "ValueType")) {
          void* fit = nullptr;
          while (auto f = il2cpp_class_get_fields(lodCls, &fit)) {
            if (il2cpp_field_get_flags(f) & 0x10) continue;
            const char* fn = il2cpp_field_get_name(f);
            if (!fn) continue;
            if (std::strcmp(fn, "partSubMeshsLOD0") == 0) next.npcLodSubMeshes[0] = f;
            else if (std::strcmp(fn, "partSubMeshsLOD1") == 0) next.npcLodSubMeshes[1] = f;
            else if (std::strcmp(fn, "partSubMeshsLOD2") == 0) next.npcLodSubMeshes[2] = f;
            else if (std::strcmp(fn, "partSubMeshsLOD3") == 0) next.npcLodSubMeshes[3] = f;
          }
        }
      }
      if (auto subCls = FindClass("Beyond.NPC.Avatar", "SubMeshInfo", assemblies, count)) {
        if (!FullResourceReload::InheritsClass(subCls, "System", "ValueType")) {
          void* fit = nullptr;
          while (auto f = il2cpp_class_get_fields(subCls, &fit)) {
            if (il2cpp_field_get_flags(f) & 0x10) continue;
            const char* fn = il2cpp_field_get_name(f);
            if (!fn || std::strcmp(fn, "meshPathHash") != 0) continue;
            auto ft = il2cpp_field_get_type(f);
            auto fc = ft ? il2cpp_class_from_type(ft) : nullptr;
            uint32_t align = 0;
            if (fc && il2cpp_class_value_size(fc, &align) == sizeof(uint64_t)) {
              next.npcSubMeshPathHashField = f;
            }
            break;
          }
        }
      }
      if (auto aSo = FindClass("Beyond.NPC.Animation", "NPCCPUAnimationAssetsSO", assemblies, count))
        next.npcCpuAnimSoType = makeType(aSo);
      if (auto ldrCls = FindClass("Beyond.Resource", "SimpleAssetLoader", assemblies, count)) {
        next.simpleAssetLoaderClass = ldrCls;
        next.simpleAssetLoaderDispose = Exact(ldrCls, "Dispose", {}, "System.Void", false);
        void* mit = nullptr;
        while (auto m = il2cpp_class_get_methods(ldrCls, &mit)) {
          const char* mname = il2cpp_method_get_name(m);
          uint32_t impl = 0;
          if (!mname || std::strcmp(mname, ".ctor") != 0 || il2cpp_method_get_param_count(m) != 3 ||
              (il2cpp_method_get_flags(m, &impl) & 0x10) || !((MInfo*)m)->mp)
            continue;
          next.simpleAssetLoaderCtor = m;
          auto p0 = il2cpp_method_get_param(m, 0);
          auto p0Cls = p0 ? il2cpp_class_from_type(p0) : nullptr;
          if (p0Cls) {
            uint32_t align = 0;
            const int32_t w = il2cpp_class_value_size(p0Cls, &align);
            if (w > 0 && w <= 8) {
              next.simpleAssetLoaderChannel.width = size_t(w);
              next.simpleAssetLoaderChannel.bits = 0x1d;  // Matches NPCAvatarManager.get_simpleAssetLoader()
            }
          }
          break;
        }
      }
      if (auto dgCls = FindClass("Beyond.NPC", "NPCDowngradeConfig", assemblies, count)) {
        next.npcDowngradeConfigClass = dgCls;
        next.npcDowngradeConfigCtor = Exact(dgCls, ".ctor", {}, "System.Void", false);
        void* fit = nullptr;
        while (auto f = il2cpp_class_get_fields(dgCls, &fit)) {
          const char* fn = il2cpp_field_get_name(f);
          if (!fn || (il2cpp_field_get_flags(f) & 0x10)) continue;
          if (std::strcmp(fn, "downgrade") == 0) next.npcDowngradeDowngradeField = f;
          else if (std::strcmp(fn, "enableMorph") == 0) next.npcDowngradeEnableMorphField = f;
          else if (std::strcmp(fn, "forceEnableMorph") == 0) next.npcDowngradeForceEnableMorphField = f;
          else if (std::strcmp(fn, "enableLookAt") == 0) next.npcDowngradeEnableLookAtField = f;
          else if (std::strcmp(fn, "enableDialogLookAtCapability") == 0) next.npcDowngradeEnableDialogLookAtField = f;
          else if (std::strcmp(fn, "enableEyeLookAt") == 0) next.npcDowngradeEnableEyeLookAtField = f;
          else if (std::strcmp(fn, "enableCloth") == 0) next.npcDowngradeEnableClothField = f;
          else if (std::strcmp(fn, "isTimelineNpc") == 0) next.npcDowngradeIsTimelineNpcField = f;
        }
      }
      if (auto npcMgr = FindClass("Beyond.NPC.Avatar", "NPCAvatarManager", assemblies, count)) {
        void* mit = nullptr;
        while (auto m = il2cpp_class_get_methods(npcMgr, &mit)) {
          const char* mname = il2cpp_method_get_name(m);
          uint32_t impl = 0;
          if (!mname || !(il2cpp_method_get_flags(m, &impl) & 0x10) || !((MInfo*)m)->mp)
            continue;
          if (!next.npcCreateComponent && std::strcmp(mname, "CreateNpcComponent") == 0 &&
              il2cpp_method_get_param_count(m) == 11) {
            next.npcCreateComponent = m;
          } else if (!next.npcShouldCreateByPostModel &&
                     std::strcmp(mname, "ShouldCreateByPostModel") == 0 &&
                     il2cpp_method_get_param_count(m) == 1) {
            auto p0 = il2cpp_method_get_param(m, 0);
            auto p0Cls = p0 ? il2cpp_class_from_type(p0) : nullptr;
            uint32_t align = 0;
            if (p0Cls && il2cpp_class_value_size(p0Cls, &align) == sizeof(int32_t)) {
              next.npcShouldCreateByPostModel = m;
            }
          }
        }
      }
    } catch (...) {}

    // Bind GameInstance.dataManager -> Beyond.Gameplay.View.ModelTable
    if (auto gi = FindClass("Beyond.Gameplay", "GameInstance", assemblies, count)) {
      if (auto dm = FindClass("Beyond.Gameplay", "DataManager", assemblies, count)) {
        try {
          next.dataManager = FullResourceReload::BindObjectField(gi, "dataManager", "Beyond.Gameplay.DataManager");
          void* mit = nullptr;
          while (auto m = il2cpp_class_get_methods(dm, &mit)) {
            const char* mname = il2cpp_method_get_name(m);
            uint32_t impl = 0;
            if (mname && std::strcmp(mname, "get_modelTable") == 0 &&
                il2cpp_method_get_param_count(m) == 0 &&
                !(il2cpp_method_get_flags(m, &impl) & 0x10) && ((MInfo*)m)->mp) {
              next.getModelTable = m;
              break;
            }
          }
          void* fit = nullptr;
          while (auto f = il2cpp_class_get_fields(dm, &fit)) {
            const char* fname = il2cpp_field_get_name(f);
            if (!fname || (il2cpp_field_get_flags(f) & 0x10)) continue;
            if (!next.modelTableField &&
                (std::strcmp(fname, "<modelTable>k__BackingField") == 0 ||
                 std::strcmp(fname, "modelTable") == 0 ||
                 std::strcmp(fname, "m_modelTable") == 0)) {
              next.modelTableField = f;
              break;
            }
          }
        } catch (...) {}
      }
    }

    // Bind static Beyond.I18n.I18nUtils / I18nSystem GetText helpers for localized operator/weapon names.
    for (const char* ns : {"Beyond.I18n", "Beyond.Cfg", "Beyond.Gameplay", ""}) {
      for (const char* cn : {"I18nUtils", "I18nSystem", "I18nTextUtils", "I18nText"}) {
        auto ic = FindClass(ns, cn, assemblies, count);
        if (!ic) continue;
        void* mit = nullptr;
        while (auto m = il2cpp_class_get_methods(ic, &mit)) {
          const char* mname = il2cpp_method_get_name(m);
          uint32_t impl = 0;
          if (!mname || std::strcmp(mname, "GetText") != 0 ||
              il2cpp_method_get_param_count(m) != 1 ||
              !(il2cpp_method_get_flags(m, &impl) & 0x10) || !((MInfo*)m)->mp)
            continue;
          auto rt = il2cpp_method_get_return_type(m);
          if (!rt || il2cpp_type_get_type(rt) != 0x0e) continue;
          auto pt = il2cpp_method_get_param(m, 0);
          if (!pt) continue;
          const int pc = il2cpp_type_get_type(pt);
          if (pc == 0x11 && !next.i18nGetTextStruct) {
            auto pk = il2cpp_class_from_type(pt);
            const char* pkn = pk ? il2cpp_class_get_name(pk) : nullptr;
            if (pkn && std::strstr(pkn, "I18nText")) next.i18nGetTextStruct = m;
          } else if ((pc == 0x0a || pc == 0x0b) && !next.i18nGetTextId) {
            next.i18nGetTextId = m;
          } else if (pc == 0x0e && !next.i18nGetTextStr) {
            next.i18nGetTextStr = m;
          }
        }
      }
    }

    // Optional SquadManager metadata binding: in Endfield SquadManager lives on GameInstance.get_player().squadManager
    // (keep GameWorld.squadManager as legacy fallback).
    if (auto squad = FindClass("Beyond.Gameplay.Core", "SquadManager", assemblies, count)) {
      if (auto gi = FindClass("Beyond.Gameplay", "GameInstance", assemblies, count)) {
        if (auto gp = FindClass("Beyond.Gameplay", "GamePlayer", assemblies, count)) {
          next.getGamePlayer = Exact(gi, "get_player", {}, "Beyond.Gameplay.GamePlayer", true);
          try { next.playerSquadManagerField = FullResourceReload::Field(gp, "squadManager", "Beyond.Gameplay.Core.SquadManager"); }
          catch (...) {}
        }
      }
      if (auto world = FindClass("Beyond.Gameplay.Core", "GameWorld", assemblies, count)) {
        try { next.squadManagerField = FullResourceReload::Field(world, "squadManager", "Beyond.Gameplay.Core.SquadManager"); }
        catch (...) {
          next.getSquadManager = Exact(world, "get_squadManager", {}, "Beyond.Gameplay.Core.SquadManager", false);
        }
      }
      next.getMemberBySlot = Exact(squad, "GetMemberBySlot", {"System.Int32"}, "Beyond.Gameplay.Core.Entity", false);
      if (!next.getMemberBySlot) {
        // Some builds return a wrapper slot object containing an Entity field.
        void* iter = nullptr;
        while (auto m = il2cpp_class_get_methods(squad, &iter)) {
          const char* name = il2cpp_method_get_name(m);
          if (!name || std::strcmp(name, "GetMemberBySlot") != 0 || il2cpp_method_get_param_count(m) != 1) continue;
          auto retClass = il2cpp_class_from_type(il2cpp_method_get_return_type(m));
          if (retClass) {
            try {
              next.squadMemberEntity = FullResourceReload::Field(retClass, "entity", "Beyond.Gameplay.Core.Entity");
              next.getMemberBySlot = m;
              break;
            } catch (...) {}
          }
        }
      }
    }

    api = std::move(next);
    installed = api.getPos && api.setPos && api.getRot && api.setRot && api.setLocalRot;
    {
      bool startHooked = originalNpcAvatarStart != nullptr;
      bool resetHooked = originalNpcAvatarReset != nullptr;
      if (api.npcAvatarStartNpc && !originalNpcAvatarStart) {
        startHooked = Entry::InstallAddress(
            Entry::Address(api.npcAvatarStartNpc), "NPCAvatar.StartNPC",
            (void*)NpcAvatarStartHook, (void**)&originalNpcAvatarStart);
      }
      if (api.npcAvatarReset && !originalNpcAvatarReset) {
        resetHooked = Entry::InstallAddress(
            Entry::Address(api.npcAvatarReset), "NPCAvatar.Reset",
            (void*)NpcAvatarResetHook, (void**)&originalNpcAvatarReset);
      }
      Log("[STAGE-NPC-AVATAR-HOOK] startInstalled=%d resetInstalled=%d paramsOff=%zu(val=%d) goRefOff=%zu(val=%d) animOff=%zu goOff=%zu forceLod=%d/%d renderVis=%d",
          int(startHooked), int(resetHooked),
          api.npcAvatarParamsOff == SIZE_MAX ? size_t(0) : api.npcAvatarParamsOff, int(api.npcAvatarParamsIsVal),
          api.npcAvatarGoRefOff == SIZE_MAX ? size_t(0) : api.npcAvatarGoRefOff, int(api.npcAvatarGoRefIsVal),
          api.npcGoRefAnimatorOff == SIZE_MAX ? size_t(0) : api.npcGoRefAnimatorOff,
          api.npcGoRefGoOff == SIZE_MAX ? size_t(0) : api.npcGoRefGoOff,
          int(api.npcAvatarForceSetLod != nullptr), int(api.npcCrowdForceSetLod != nullptr),
          int(api.npcAvatarGetRenderVisible != nullptr));
    }
    GameAnimationCloth::needSpawnWriteSample = NeedSpawnClothDiag;
    GameAnimationCloth::onSpawnWriteSample = SampleSpawnClothDiag;
    Log("[STAGE-RUNTIME-READY] installed=%d squadApi=%d gameSpawnApi=%d authorPartsApi=%d tablesApi=%d modelTableApi=%d npcTableApi=%d npcAvatarApi=%d(params=%d,paths=%d,loader=%d,create=%d,soTypes=%d) animCtrlApi=%d colliderOffApi=%d solverTypes=%zu",
        int(installed), int(api.getMemberBySlot != nullptr),
        int(api.cloneSingle != nullptr && FullResourceReload::api.load != nullptr),
        int(api.meshType.Get() != nullptr && api.setFilterMesh != nullptr && api.setSkinMesh != nullptr && api.setSharedMaterial != nullptr),
        int(api.getCharacterTable != nullptr || api.characterTableField != nullptr),
        int(api.dataManager.field != nullptr &&
            (api.getModelTable != nullptr || api.modelTableField != nullptr)),
        int(api.getNpcTable != nullptr || api.npcTableField != nullptr ||
            api.getNpcInfoTable != nullptr || api.npcInfoTableField != nullptr),
        int(api.npcGlobalAvatarParamsField != nullptr && api.npcCreateComponent != nullptr),
        int(api.npcGlobalAvatarParamsField != nullptr && api.npcGetAvatarGenericParams != nullptr && api.npcAvatarGenericParamsSize > 0),
        int(api.npcGetTempletPath != nullptr && api.npcGetMeshPath != nullptr && api.npcGetCpuAnimPath != nullptr),
        int(api.simpleAssetLoaderClass != nullptr && api.simpleAssetLoaderCtor != nullptr && api.simpleAssetLoaderDispose != nullptr),
        int(api.npcCreateComponent != nullptr && api.npcDowngradeConfigClass != nullptr && api.npcDowngradeConfigCtor != nullptr),
        int(api.npcTempletSoType.Get() != nullptr && api.npcMeshSoType.Get() != nullptr && api.npcCpuAnimSoType.Get() != nullptr),
        int(api.getRuntimeController != nullptr && api.setRuntimeController != nullptr),
        int(api.colliderType.Get() != nullptr && api.setColliderEnabled != nullptr),
        api.standInSolverTypes.size());
  } catch (const std::exception& error) {
    Log("[STAGE-RUNTIME-GAP] install=%s", error.what());
  }
}

#ifndef EIEM_STAGE_SURFACE_ROOT_DEFINED
struct StageSurfaceRoot {
  Ref root;
  std::string source;      // "stage_game", "stage_author", "stage_squad"
  std::string entityType;  // "Character", "AuthorPrefab"
  std::string entityCode;
  bool isStageSpawn = false;
};
#endif

std::string ResolveWorldNpcCode(void* rootGo) noexcept {
  if (!rootGo) return {};
  if (auto it = liveWorldNpcRoots.find(rootGo); it != liveWorldNpcRoots.end()) {
    return !it->second.shortCode.empty() ? it->second.shortCode : it->second.stem;
  }
  return {};
}

void CollectSurfaceRoots(std::unordered_map<void*, StageSurfaceRoot>& out) noexcept {
  for (auto& [key, primary] : slots) {
    ForEachSlotInstance(primary, [&](SlotInstance& inst) {
      if (!inst.active) return;
      auto root = inst.root.Get();
      if (!Alive(root)) return;
      StageSurfaceRoot info;
      info.root = inst.root;
      info.isStageSpawn = inst.isSpawned;
      if (inst.authorSpawn) {
        info.source = "stage_author";
        info.entityType = "AuthorPrefab";
        info.entityCode = !inst.authorSpawn->prefabId.empty() ? inst.authorSpawn->prefabId : inst.metrics.code;
      } else if (inst.gameSpawn || inst.source.rfind("game:", 0) == 0) {
        info.source = "stage_game";
        info.entityType = "Character";
        info.entityCode = !inst.metrics.code.empty()
                              ? inst.metrics.code
                              : (inst.source.size() > 5 ? inst.source.substr(5) : std::string{});
      } else {
        info.source = "stage_squad";
        info.entityType = "Character";
        info.entityCode = inst.metrics.code;
      }
      auto it = out.find(root);
      if (it == out.end() || info.isStageSpawn) out.insert_or_assign(root, std::move(info));
    });
  }
}

}  // namespace RuntimeStage
} // namespace Entry

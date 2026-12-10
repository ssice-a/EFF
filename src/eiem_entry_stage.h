#pragma once

// Unified runtime for script_version=3 multi-actor staging:
//   - Stage 3: [Stage...] + [ActorSlot...] + squad:0..3 (SquadManager / liveParts fallback)
//              + standalone [ActorPrefab...] (author:<PrefabId>)
//   - Stage 4: Cross-body-type anti-clipping (slot.offset/yaw, [StageRule...] local bone
//              override/additive overlays, and runtime 2-Bone Analytic IK [Contact...])
//   - Stage 5: Cross-squad arbitrary game character stand-ins (game:<char_id>) loaded via
//              native ResourceManager.LoadAssetAsync so EFF DemandNativeAssembly automatically
//              applies each character's installed EFF skin/material/physics Mods!
namespace RuntimeGlobalBonePoses {
bool OwnsTransform(void* tr) noexcept;
void ApplyToDisplay(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                    std::set<void*>& keyedSources, bool stageActive) noexcept;
void NotifySpawnedRoot(void* rootGo, const std::string& rawCode) noexcept;
void ClearDisplayForRoot(void* rootGo) noexcept;
}
namespace RuntimeStory {
void CollectLiveStoryAnimators(std::vector<void*>& out) noexcept;
uint64_t ActorRevision() noexcept;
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
  void* setActive = nullptr;
  void* getLayer = nullptr;
  void* setLayer = nullptr;
  void* getRenderingLayerMask = nullptr;
  void* setRenderingLayerMask = nullptr;
  void* setBehaviourEnabled = nullptr;
  void* getRuntimeController = nullptr;
  void* setRuntimeController = nullptr;
  void* cloneSingle = nullptr;
  void* getSquadManager = nullptr;
  void* squadManagerField = nullptr;
  void* getMemberBySlot = nullptr;
  void* squadMemberEntity = nullptr;
  void* checkExists = nullptr;
  void* getMainCamera = nullptr;
  void* getCharacterTable = nullptr;
  void* characterTableField = nullptr;
  void* getItemTable = nullptr;
  void* itemTableField = nullptr;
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
};
std::vector<PendingLeaseDisposal> pendingLeaseDisposals;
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

void SafeDestroySpawnedObject(Ref& instance, bool retireRenderers, const char* tag,
                              const std::string& label) noexcept {
  auto inst = instance.Get();
  if (!inst) return;
  bool destroyed = false;
  try {
    if (Alive(inst)) {
      // 1. Deactivate FIRST so Unity immediately invokes OnDisable() -> BeyondBoneCloth.EndUse()
      //    and stops rendering all SkinnedMeshRenderers on this exact frame!
      if (api.setActive) {
        unsigned char off = 0;
        void* actArgs[] = {&off};
        Call(api.setActive, inst, actArgs);
      }
      if (retireRenderers) {
        if (!RuntimeShapes::bound.empty()) {
          for (const auto& r : FullResourceReload::Components(inst))
            RuntimeShapes::RetireRenderer(r.Get());
        }
        FullResourceReload::ForgetControlledClone(inst);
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

void PumpPendingLeaseDisposals() noexcept {
  if (!RuntimeShapes::managedAlive || !RuntimeShapes::Main()) return;
  PruneRetiredSpawnedRoots();
  AdvanceAuthorBundles();
  if (pendingLeaseDisposals.empty()) return;
  const int curFrame = RuntimeShapes::lastFrame;
  for (auto it = pendingLeaseDisposals.begin(); it != pendingLeaseDisposals.end();) {
    auto& item = *it;
    auto& lease = item.lease;
    if (!lease.handle.Get() || lease.disposed) {
      it = pendingLeaseDisposals.erase(it);
      continue;
    }
    if (curFrame < item.readyAfterFrame) {
      ++it;
      continue;
    }
    try {
      auto self = FullResourceReload::Self(lease.handle, FullResourceReload::api.handleClass);
      if (lease.done || Scalar<unsigned char>(FullResourceReload::api.done, self)) {
        lease.done = true;
        FullResourceReload::Dispose(lease);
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

struct SpawnedGamePrefab {
  std::string charId;
  std::string logicalPath;
  FullResourceReload::Lease lease;
  bool loading = false;
  bool failed = false;
  Ref instance;
  Ref animator;
  std::string error;

  void Reset() noexcept {
    bool hadInstance = false;
    if (RuntimeShapes::managedAlive) {
      if (instance.Get()) {
        hadInstance = true;
        SafeDestroySpawnedObject(instance, true, "STAGE-GAME-DESPAWN", charId);
      }
      if (lease.handle.Get() && !lease.disposed) {
        try {
          if (hadInstance) {
            // Defer asset lease release by 4 frames after Object.Destroy so Unity finishes
            // tearing down SkinnedMeshRenderers & GPU buffers before DEMAND-LIFETIME-RECLAIM runs!
            pendingLeaseDisposals.push_back({std::move(lease), RuntimeShapes::lastFrame + 4});
          } else {
            auto self = FullResourceReload::Self(lease.handle, FullResourceReload::api.handleClass);
            if (lease.done || Scalar<unsigned char>(FullResourceReload::api.done, self)) {
              lease.done = true;
              FullResourceReload::Dispose(lease);
            } else {
              pendingLeaseDisposals.push_back({std::move(lease), RuntimeShapes::lastFrame});
            }
          }
        } catch (...) {}
      }
    }
    if (hadInstance) ++spawnRevision;
    instance = {};
    animator = {};
    loading = false;
    failed = false;
    lease = {};
    charId.clear();
    logicalPath.clear();
    error.clear();
  }
  ~SpawnedGamePrefab() { Reset(); }
};

struct AuthorPrefabSource {
  std::filesystem::path path;
  std::string stamp, skeleton, asset, name;
  bool operator==(const AuthorPrefabSource& other) const {
    return std::tie(path, stamp, skeleton, asset, name) ==
           std::tie(other.path, other.stamp, other.skeleton, other.asset, other.name);
  }
};

AuthorPrefabSource ResolveAuthorPrefabSource(const DemandLoadingProbe::InstalledGeneration& generation,
    const std::string& mod, const EiemControlProgram::Program::ActorPrefab& prefab) {
  const std::string& resMod = prefab.sourcePackage.empty() ? mod : prefab.sourcePackage;
  const auto& catalog = *generation.authors.at(resMod)->catalog;
  const bool bundle = !prefab.bundleResource.empty();
  const auto& resource = catalog.Manifest().resources.at(bundle ? prefab.bundleResource : prefab.skeleton);
  Require(!bundle || resource.type == "actor-prefab", "ActorPrefab bundle resource type differs");
  const auto& fingerprint = generation.snapshot.at(resMod);
  return {(catalog.Root() / std::filesystem::u8path(resource.path)).lexically_normal(),
          fingerprint.files.at(resource.path), prefab.skeleton, prefab.bundleAsset, prefab.name};
}

struct AuthorBundleInput {
  std::filesystem::path path;
  std::string stamp, error;
  std::shared_ptr<const EiemInputSpanView::View> view;
  std::atomic_bool ready{false};
};
std::mutex authorInputMutex;
std::deque<std::weak_ptr<AuthorBundleInput>> authorInputQueue;

void ProcessAuthorBundleInput() {
  std::shared_ptr<AuthorBundleInput> input;
  {
    std::lock_guard<std::mutex> lock(authorInputMutex);
    while (!authorInputQueue.empty() && !input) {
      input = authorInputQueue.front().lock();
      authorInputQueue.pop_front();
    }
    if (!authorInputQueue.empty()) SetEvent(queueEvent);
  }
  if (!input) return;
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
}

struct AuthorBundle {
  struct Asset { Ref request, object, label; std::string error; };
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

bool AuthorRequestDone(const Ref& request) {
  return Scalar<unsigned char>(NativeBundle::api.done, request.Get()) != 0;
}

void AdvanceAuthorBundles() noexcept {
  if (authorBundles.empty()) return;
  static int last = -1;
  const auto frame = RuntimeShapes::lastFrame;
  if (last == frame) return;
  last = frame;
  for (auto it = authorBundles.begin(); it != authorBundles.end();) {
    const auto current = it++;
    auto& load = *current->second;
    const bool used = current->second.use_count() > 1;
    try {
      if (load.unload.Get()) {
        if (AuthorRequestDone(load.unload)) authorBundles.erase(current);
        continue;
      }
      if (!used && !load.bundle.Get() && !load.request.Get()) {
        authorBundles.erase(current);
        continue;
      }
      if (load.request.Get()) {
        if (!AuthorRequestDone(load.request)) continue;
        load.bundle = Ref::Make(Call(NativeBundle::api.bundle, load.request.Get()), false);
        NativeBundle::CompleteMemory(load.request.Get(), load.bundle.Get());
        load.request = {};
        Require(Alive(load.bundle.Get()), "ActorPrefab AssetBundle async load failed");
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
          Require(NativeBundle::api.assetLoad && FullResourceReload::prefabType.Get(),
                  "ActorPrefab Unity async asset API unavailable");
          asset.label = Ref::Make(il2cpp_string_new(name.c_str()), false);
          void* args[] = {asset.label.Get(), FullResourceReload::prefabType.Get()};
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
        if (!load.unload.Get()) authorBundles.erase(current);
      }
    } catch (const std::exception& error) {
      load.error = error.what();
      load.input.reset();
    }
  }
}

struct SpawnedAuthorPrefab {
  std::string prefabId;
  AuthorPrefabSource source;
  uint64_t generation = 0;
  std::shared_ptr<AuthorBundle> load;
  Ref bundle;
  Ref instance;
  Ref animator;
  std::map<std::string, Ref> boneNodes;  // path -> Transform (for pure Format 3 Skeleton mode)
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
    }
    if (hadInstance) ++spawnRevision;
    boneNodes.clear();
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
  std::vector<std::pair<Ref, bool>> offscreenRenderers;  // borrowed renderers whose updateWhenOffscreen we forced true
  std::vector<GameAnimationCloth::Chain> cloth;
  std::vector<SpawnClothBone> spawnClothBones;
  bool clothBound = false;
  bool clothLogged = false;
  bool standInClothDisabled = false;
  int clothDiagFrames = 0;
  bool clothDiagLogged = false;
  std::map<void*, std::vector<size_t>> displayClothBones;    // unkeyed source Transform -> cloth chain indices
  std::map<void*, std::vector<size_t>> displayClothOutputs;  // keyed source Transform also moved by cloth -> chain indices
  std::map<void*, EiemAuthorBoneAnimation::TransformSample> lastSourcePoses;  // source Transform -> animated local TRS
  std::map<void*, EiemAuthorBoneAnimation::TransformSample> displaySolved;    // source Transform -> latest cloth-solved local TRS
  std::set<void*> lastKeyedSources;
  int lastPoseFrame = -1;
  bool displayClothReported[2] = {false, false};
  GameFaceAnimation::DynamicDirectFacePose facePose;
  Ref faceAvatar;
  std::string faceCode;
  std::array<float, 3> lastWorldPos{0.f, 0.f, 0.f};
  std::array<float, 4> lastWorldRot{0.f, 0.f, 0.f, 1.f};
  std::array<float, 3> lastTotalOffset{0.f, 0.f, 0.f};
  std::array<float, 3> lastWorldScale{1.f, 1.f, 1.f};
  float lastTotalYaw = 0.f;
  std::vector<Ref> layerObjects;
  std::vector<Ref> renderLayerRenderers;
  int appliedLayer = -1;
  uint32_t appliedRenderingMask = 0;
  std::array<float, 3> appliedScale{1.f, 1.f, 1.f};
  bool scaleInitialized = false;
  Ref ownAnimRoot;
  Ref followTargetTransform;
  Ref placementTr;
  void* placementOwnerGo = nullptr;
  bool followingTarget = false;
  bool hasWorldPlacement = false;
  EiemRigProfile::Metrics metrics;
  std::string profile;
  struct CachedTrackBone {
    Ref tr;
    bool hasScale = false;
  };
  std::map<std::string, std::vector<CachedTrackBone>> clipBoneCache; // clipId -> resolved bone Transform per track
  uint64_t clipBoneCacheRevision = ~uint64_t(0);
  size_t lastOverlaySig = 0;
  std::string clothBoundClip;
  bool active = false;
  bool isSpawned = false;  // true for author:* and game:*, false for borrowed squad:*
  bool isStoryActor = false;
  bool isUiActor = false;
  bool isMirrorInstance = false;
  void* boundRootPtr = nullptr;
  void* boundAnimatorPtr = nullptr;
  // Additional live scene instances (e.g. foreground UI preview + overworld/NPC actors)
  // matched by the same Replace-Mode lead slot, each with completely isolated DisplayPose/cloth/face state.
  std::map<void*, std::unique_ptr<SlotInstance>> mirrorInstances;

  void ReleaseDisplay() noexcept {
    if (RuntimeShapes::managedAlive && RuntimeGameBones::api.setUpdateWhenOffscreen) {
      for (const auto& [rRef, origOffscreen] : offscreenRenderers) {
        if (auto r = rRef.Get(); Alive(r)) {
          try {
            unsigned char val = origOffscreen ? 1 : 0;
            void* args[] = {&val};
            Call(RuntimeGameBones::api.setUpdateWhenOffscreen, r, args);
          } catch (...) {}
        }
      }
    }
    offscreenRenderers.clear();
    if (RuntimeShapes::managedAlive) {
      for (auto& chain : cloth) {
        try { GameAnimationCloth::RestoreStageOverride(chain); } catch (...) {}
        try { GameAnimationCloth::Restore(chain); } catch (...) {}
      }
    }
    cloth.clear();
    spawnClothBones.clear();
    clothBound = false;
    clothLogged = false;
    standInClothDisabled = false;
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
    if (display) {
      if (boundRootPtr) RuntimeGlobalBonePoses::ClearDisplayForRoot(boundRootPtr);
      if (boundAnimatorPtr) ForgetOwnedAnimator(boundAnimatorPtr);
      if (auto a = animator.Get()) ForgetOwnedAnimator(a);
      display->Reset();
      display.reset();
    }
    facePose.Clear();
    faceAvatar = {};
    faceCode.clear();
    leafBones.clear();
    pathBones.clear();
    exactBones.clear();
    restPoses.clear();
    restPosesByTransform.clear();
    clipBoneCache.clear();
    clipBoneCacheRevision = ~uint64_t(0);
    lastOverlaySig = 0;
    clothBoundClip.clear();
    ownAnimRoot = {};
    followTargetTransform = {};
    placementTr = {};
    placementOwnerGo = nullptr;
    followingTarget = false;
    hasWorldPlacement = false;
    isStoryActor = false;
    isUiActor = false;
    boundRootPtr = nullptr;
    boundAnimatorPtr = nullptr;
  }

  void ReleaseMirrors() noexcept {
    for (auto& [ptr, m] : mirrorInstances) {
      if (m) m->ReleaseAll();
    }
    mirrorInstances.clear();
  }

  void ReleaseAll() noexcept {
    ReleaseMirrors();
    ReleaseDisplay();
    if (authorSpawn) authorSpawn.reset();
    if (gameSpawn) gameSpawn.reset();
    layerObjects.clear();
    renderLayerRenderers.clear();
    appliedLayer = -1;
    appliedRenderingMask = 0;
    appliedScale = {1.f, 1.f, 1.f};
    lastWorldScale = {1.f, 1.f, 1.f};
    scaleInitialized = false;
    root = {};
    animator = {};
    placementTr = {};
    placementOwnerGo = nullptr;
    active = false;
    isSpawned = false;
    isMirrorInstance = false;
  }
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
};

struct FollowingStageAnchor {
  std::string timelineId;
  Ref targetTransform;
  std::array<float, 3> groupLocalOffset{0.f, 0.f, 0.f};
  float manualYaw = 0.f;
};

struct ExtraGroupClock {
  std::string timelineId;
  double time = 0.0;
  double duration = 0.0;
  bool paused = false;
  bool audioSynced = false;
  bool seekPending = false;
  uint64_t controlsRev = ~uint64_t(0);
};

using SlotKey = std::pair<std::string, std::string>;  // (packageId, slotId)
std::map<SlotKey, SlotInstance> slots;
std::map<SlotKey, StageAnchorState> stageAnchors;          // (packageId, stageId[#gN]) -> base anchor
std::map<SlotKey, StageAnchorState> stageEffectiveAnchors; // (packageId, stageId[#gN]) -> post-transform live anchor
std::map<SlotKey, FollowingStageAnchor> followingStageAnchors; // (packageId, stageId[#gN]) -> live follow anchor target
std::map<SlotKey, ExtraGroupClock> extraGroupClocks;       // (packageId, stageId#gN) -> independent timeline clock
std::vector<SquadEntry> cachedSquad;
std::map<std::string, std::string> discoveredGamePrefabs;    // canonical stem (e.g. chr_0005_chen) -> verified logical .prefab path
std::map<std::string, std::string> discoveredShortToStem;    // short codename (e.g. chen) -> canonical stem (chr_0005_chen)
std::set<std::string> probedShortCodes;                      // short codenames already probed via CheckExists
std::map<void*,Ref> liveOwnedAnimators;                       // weak identities for Animators currently driven by RuntimeStage
void ForgetOwnedAnimator(void* anim) noexcept {
  if (anim) liveOwnedAnimators.erase(anim);
}
bool tableOperatorsDiscovered = false;
bool tableWeaponsDiscovered = false;
uint64_t discoveryOwnerRevision = ~uint64_t(0);
uint64_t discoveryGraphRevision = ~uint64_t(0);
int lastSquadRefreshFrame = -100;
uint64_t lastSquadOwnerRev = ~uint64_t(0);
uint64_t lastSquadGraphRev = ~uint64_t(0);
uint64_t choicesRevision = 1;
uint64_t publishedGlobalChoicesRev = ~uint64_t(0);
std::map<SlotKey, uint64_t> slotChoicesRevision;
bool freeMoveHomeHeld = false;
bool freeMoveEndHeld = false;
int freeMovePublishCooldown = 0;
void* lastMainCameraPtr = nullptr;
std::array<float, 3> lastCameraPos{0.f, 0.f, 0.f};
bool hasLastCameraPos = false;
bool wasInLoadingTransition = false;
bool sceneTransitionActive = false;
bool wasUiActive = false;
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
  std::vector<CachedSkinEntry> skins;
  bool skinsScanned = false;
  uint64_t skinsOwnerRevision = ~uint64_t(0), skinsControlRevision = ~uint64_t(0);
  std::string path;
  std::string stem;
  std::string shortCode;
  ActorDomain domain = ActorDomain::World;
  bool fromSquad = false;
};
std::map<void*, CachedSceneActor> actorRegistry;
std::map<std::string, std::vector<void*>> actorsByShortCode;
std::vector<void*> uiActorRoots;
uint64_t actorRegistryOwnerRev = ~uint64_t(0);
uint64_t actorRegistryStoryRev = ~uint64_t(0);
uint64_t actorRegistrySquadRev = ~uint64_t(0);
uint64_t squadSigRevision = 1;

bool IsInLoadingOrTransition() noexcept { return sceneTransitionActive; }
bool HasVisibleSkinRenderer(void* rootGo) noexcept;
bool IsGameObjectActive(void* go) noexcept;
void RefreshActorRegistry(bool force = false) noexcept;
bool IsActorVisible(CachedSceneActor& actor) noexcept;

bool HasActiveUIModel() noexcept {
  if (!RuntimeShapes::managedAlive || FullResourceReload::liveUIModels.empty()) return false;
  RefreshActorRegistry();
  for (void* rootPtr : uiActorRoots) {
    auto it = actorRegistry.find(rootPtr);
    if (it != actorRegistry.end() && IsActorVisible(it->second)) return true;
  }
  return false;
}
bool HasActiveUIPlayback(const std::string& packageId) noexcept {
  if (packageId.empty() || slots.empty()) return false;
  for (const auto& [k, inst] : slots) {
    if (k.first != packageId) continue;
    bool found = false;
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.active && si.isUiActor && si.display && Alive(si.root.Get())) found = true;
    });
    if (found) return true;
  }
  return false;
}
bool IsSpawnedOrRetiredRoot(void* go) noexcept {
  if (!go) return false;
  if (IsRetiredSpawnedRoot(go)) return true;
  for (const auto& [k, inst] : slots) {
    if (!inst.isSpawned) continue;
    auto r = inst.root.Get();
    if (!r) continue;
    if (r == go) return true;
    if (Alive(r) && Alive(go) && FullResourceReload::api.isChild && FullResourceReload::api.goTransform) {
      try {
        if (FullResourceReload::RootContains(r, go)) return true;
      } catch (...) {}
    }
  }
  return false;
}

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
bool IsRootStageActive(void* rootGo) noexcept {
  if (!rootGo || slots.empty()) return false;
  for (const auto& [k, inst] : slots) {
    bool found = false;
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.active && si.root.Get() == rootGo) found = true;
    });
    if (found) return true;
  }
  return false;
}
bool IsRootDisplayActive(void* rootGo) noexcept {
  if (!rootGo || slots.empty()) return false;
  for (const auto& [k, inst] : slots) {
    bool found = false;
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.active && !si.isSpawned && si.display && si.display->Current() && si.root.Get() == rootGo)
        found = true;
    });
    if (found) return true;
  }
  return false;
}
bool IsAnimatorSpawned(void* animator) noexcept {
  if (!animator || slots.empty()) return false;
  for (const auto& [k, inst] : slots) {
    if (inst.active && inst.isSpawned && inst.animator.Get() == animator) return true;
  }
  return false;
}
template <class GameAffected>
void ReleaseSpawnedForReload(const DemandLoadingProbe::InstalledGeneration& candidate, GameAffected gameAffected) {
  bool released = false;
  for (auto& [k, inst] : slots) {
    bool affected = inst.gameSpawn && gameAffected(*inst.gameSpawn);
    if (auto& sp = inst.authorSpawn) {
      try {
        const auto& program = candidate.authors.at(k.first)->package.program;
        Require(bool(program), "author stage program removed");
        const auto& prefab = program->actorPrefabs.at(sp->prefabId);
        if (ResolveAuthorPrefabSource(candidate, k.first, prefab) == sp->source)
          sp->generation = candidate.serial;
        else affected = true;
      } catch (const std::exception&) { affected = true; }
    }
    if (affected) {
      inst.ReleaseAll();
      inst.metrics = {};
      released = true;
    }
  }
  if (released) ++spawnRevision;
  PumpPendingLeaseDisposals();
}
bool HasStagePackage(const std::string& packageId) noexcept {
  if (packageId.empty()) return false;
  for (const auto& [k, a] : stageEffectiveAnchors) {
    if (k.first == packageId && a.latched && !a.isUiOnly) return true;
  }
  for (const auto& [k, a] : stageAnchors) {
    if (k.first == packageId && a.latched && !a.isUiOnly) return true;
  }
  return false;
}
bool HasAnyStagePackage(const std::string& packageId) noexcept {
  if (packageId.empty()) return false;
  if (HasActiveUIPlayback(packageId)) return true;
  for (const auto& [k, a] : stageEffectiveAnchors) {
    if (k.first == packageId && a.latched) return true;
  }
  for (const auto& [k, a] : stageAnchors) {
    if (k.first == packageId && a.latched) return true;
  }
  return false;
}
bool HasFollowingStage(const std::string& packageId) noexcept {
  if (packageId.empty() || followingStageAnchors.empty()) return false;
  for (const auto& [k, a] : followingStageAnchors) {
    if (k.first == packageId && Alive(a.targetTransform.Get())) return true;
  }
  return false;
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
    if (api.getPos && RuntimeGameBones::api.componentTransform) {
      auto camTr = Call(RuntimeGameBones::api.componentTransform, cam);
      if (Alive(camTr)) {
        const auto pos = RuntimeBones::ReadWorldPos(camTr, api.getPos);
        if (std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2])) {
          frameCam.pos = pos;
          frameCam.hasPos = true;
        }
        if (api.getRot) {
          const auto q = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(camTr, api.getRot));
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
bool TryGetStageGroupAnchorPos(const std::string& pkgId, const std::string& vStageKey,
                               std::array<float, 3>& outPos) noexcept {
  if (auto it = stageEffectiveAnchors.find({pkgId, vStageKey});
      it != stageEffectiveAnchors.end() && it->second.latched && !it->second.isUiOnly) {
    outPos = it->second.pos;
    return true;
  }
  if (auto it = stageAnchors.find({pkgId, vStageKey});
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
  auto scan = [&](const std::map<SlotKey, StageAnchorState>& map) {
    for (const auto& [k, a] : map) {
      if (k.first != pkgId || !a.latched || a.isUiOnly) continue;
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

bool StageGroundSnapEnabled(const std::string& pkgId, const std::string& vStageKey) noexcept {
  if (!RuntimeControls::controlGraph) return true;
  const auto hashPos = vStageKey.find('#');
  const auto baseStage = hashPos == std::string::npos ? vStageKey : vStageKey.substr(0, hashPos);
  for (const auto& p : *RuntimeControls::controlGraph) {
    if (p.id != pkgId || !p.program) continue;
    if (auto it = p.program->stages.find(baseStage); it != p.program->stages.end())
      return it->second.groundSnap;
  }
  return true;
}

bool ApplyTransformCommand(const std::string& pkgId, const std::string& vStageKey,
                           const std::string& field, double value) noexcept {
  if (!RuntimeControls::StageAllowTransform(pkgId, vStageKey)) return false;
  const SlotKey key{pkgId, vStageKey};
  auto& tf = RuntimeControls::stageGroupTransforms[key];
  const auto before = tf;
  if (field == "reset") {
    tf = {};
  } else if (field == "dx" && std::isfinite(value)) {
    tf.dx = float(std::clamp(value, -50.0, 50.0));
  } else if (field == "dy" && std::isfinite(value)) {
    tf.dy = float(std::clamp(value, -10.0, 20.0));
  } else if (field == "dz" && std::isfinite(value)) {
    tf.dz = float(std::clamp(value, -50.0, 50.0));
  } else if (field == "yaw" && std::isfinite(value)) {
    tf.yawDeg = WrapYawDeg(float(value));
  } else if ((field == "nudge_fwd" || field == "nudge_right") && std::isfinite(value)) {
    std::array<float, 3> camPos{}, camFwd{0.f, 0.f, 1.f}, camRight{1.f, 0.f, 0.f};
    TryGetCameraTransform(camPos, camFwd, camRight);
    const auto& dir = (field == "nudge_fwd") ? camFwd : camRight;
    const float step = float(std::clamp(value, -10.0, 10.0));
    std::array<float, 3> delta{dir[0] * step, 0.f, dir[2] * step};
    if (RuntimeControls::FollowMainActor(pkgId)) {
      if (auto aIt = stageAnchors.find(key); aIt != stageAnchors.end() && aIt->second.latched)
        delta = EiemContactIk::QuatRotate(EiemContactIk::QuatConj(aIt->second.rot), delta);
    }
    tf.dx = std::clamp(tf.dx + delta[0], -50.f, 50.f);
    tf.dz = std::clamp(tf.dz + delta[2], -50.f, 50.f);
    if (StageGroundSnapEnabled(pkgId, vStageKey)) {
      if (auto aIt = stageAnchors.find(key); aIt != stageAnchors.end() && aIt->second.latched) {
        const auto off = RuntimeControls::FollowMainActor(pkgId)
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
  } else if (field == "front") {
    std::array<float, 3> camPos{}, camFwd{0.f, 0.f, 1.f}, camRight{1.f, 0.f, 0.f};
    if (TryGetCameraTransform(camPos, camFwd, camRight)) {
      auto aIt = stageAnchors.find(key);
      if (aIt != stageAnchors.end() && aIt->second.latched) {
        const float dist = (std::isfinite(value) && value > 0.5 && value <= 10.0) ? float(value) : 2.6f;
        const std::array<float, 3> targetPos{camPos[0] + camFwd[0] * dist, aIt->second.pos[1],
                                             camPos[2] + camFwd[2] * dist};
        std::array<float, 3> delta{targetPos[0] - aIt->second.pos[0], 0.f, targetPos[2] - aIt->second.pos[2]};
        if (RuntimeControls::FollowMainActor(pkgId))
          delta = EiemContactIk::QuatRotate(EiemContactIk::QuatConj(aIt->second.rot), delta);
        tf.dx = std::clamp(delta[0], -50.f, 50.f);
        tf.dz = std::clamp(delta[2], -50.f, 50.f);
        if (StageGroundSnapEnabled(pkgId, vStageKey)) {
          float snappedY = aIt->second.pos[1] + tf.dy;
          if (RuntimeStageGizmo::SampleGroundY(targetPos[0], snappedY, targetPos[2],
                                               CollectExcludedGroundTransforms(), snappedY)) {
            tf.dy = std::clamp(snappedY - aIt->second.pos[1], -10.f, 20.f);
          }
        }
        // Face toward the camera.
        const auto baseFwd = EiemContactIk::QuatRotate(aIt->second.rot, {0.f, 0.f, 1.f});
        const float baseYaw = std::atan2(baseFwd[0], baseFwd[2]) * (180.f / 3.14159265358979323846f);
        const float wantYaw = std::atan2(-camFwd[0], -camFwd[2]) * (180.f / 3.14159265358979323846f);
        tf.yawDeg = WrapYawDeg(wantYaw - baseYaw);
      }
    }
  } else {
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

bool IsPreferredPostModelPath(const std::string& path) noexcept {
  return path.find("/actors/postmodels/characters/") != std::string::npos;
}

void RecordDiscoveredGamePrefab(const std::string& rawStem, const std::string& rawPath) {
  if (rawPath.size() <= 7) return;
  auto path = FullResourceReload::NormalizeAssetPath(rawPath);
  if (path.compare(path.size() - 7, 7, ".prefab") != 0) return;
  auto stem = EiemRigProfile::NormalizeKey(rawStem);
  if (stem.empty()) {
    const auto slash = path.find_last_of('/');
    std::string base = slash == std::string::npos ? path : path.substr(slash + 1);
    if (base.size() > 7) base.resize(base.size() - 7);
    for (const char* suffix : {"_postmodel", "_uimodel", "_model"}) {
      const size_t slen = std::strlen(suffix);
      if (base.size() > slen && base.compare(base.size() - slen, slen, suffix) == 0) {
        base.resize(base.size() - slen);
        break;
      }
    }
    stem = base;
  }
  if (stem.empty()) return;
  auto it = discoveredGamePrefabs.find(stem);
  if (it == discoveredGamePrefabs.end() ||
      (!IsPreferredPostModelPath(it->second) && IsPreferredPostModelPath(path))) {
    discoveredGamePrefabs[stem] = path;
  }
  const auto shortCode = EiemRigProfile::ShortCharacter(stem);
  if (!shortCode.empty() && shortCode != stem) {
    auto sIt = discoveredShortToStem.find(shortCode);
    if (sIt == discoveredShortToStem.end() ||
        (!IsPreferredPostModelPath(discoveredGamePrefabs[sIt->second]) && IsPreferredPostModelPath(path))) {
      discoveredShortToStem[shortCode] = stem;
    }
  }
}

void ProbeAndRegisterCharacterStem(const std::string& rawStem) noexcept {
  auto stem = EiemRigProfile::NormalizeKey(rawStem);
  if (stem.size() < 7 || stem.compare(0, 4, "chr_") != 0) return;
  for (const char* suffix : {"_postmodel", "_uimodel", "_model"}) {
    const size_t slen = std::strlen(suffix);
    if (stem.size() > slen && stem.compare(stem.size() - slen, slen, suffix) == 0) {
      stem.resize(stem.size() - slen);
      break;
    }
  }
  if (discoveredGamePrefabs.count(stem) && IsPreferredPostModelPath(discoveredGamePrefabs[stem])) return;
  const std::string candidates[] = {
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + stem + "_postmodel.prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + stem + ".prefab",
      "assets/beyond/dynamicassets/gameplay/prefabs/uimodels/" + stem + "_uimodel.prefab",
      "assets/beyond/dynamicassets/gameplay/prefabs/uimodels/" + stem + ".prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/npc/" + stem + "_postmodel.prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/npc/" + stem + ".prefab",
  };
  for (const auto& candidate : candidates) {
    if (CheckGameResourceExists(candidate)) {
      RecordDiscoveredGamePrefab(stem, candidate);
      return;
    }
  }
}

void ProbeShortCodeToStem(const std::string& rawShort) noexcept {
  if (!api.checkExists) return;
  const auto shortCode = EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(rawShort));
  if (shortCode.size() < 2 || shortCode.size() > 32) return;
  if (discoveredShortToStem.count(shortCode) || !probedShortCodes.insert(shortCode).second) return;
  for (int id = 1; id <= 120; ++id) {
    char stemBuf[64];
    std::snprintf(stemBuf, sizeof(stemBuf), "chr_%04d_%s", id, shortCode.c_str());
    const std::string postPath =
        std::string("assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/") +
        stemBuf + "_postmodel.prefab";
    if (CheckGameResourceExists(postPath)) {
      RecordDiscoveredGamePrefab(stemBuf, postPath);
      return;
    }
  }
  for (int id = 1; id <= 120; ++id) {
    char stemBuf[64];
    std::snprintf(stemBuf, sizeof(stemBuf), "chr_%04d_%s", id, shortCode.c_str());
    const std::string uiPath =
        std::string("assets/beyond/dynamicassets/gameplay/prefabs/uimodels/") +
        stemBuf + "_uimodel.prefab";
    if (CheckGameResourceExists(uiPath)) {
      RecordDiscoveredGamePrefab(stemBuf, uiPath);
      return;
    }
  }
}

void* FindZeroInstanceMethod(void* klass, const char* name) noexcept {
  for (; klass; klass = il2cpp_class_get_parent(klass)) {
    void* it = nullptr;
    void* found = nullptr;
    while (auto m = il2cpp_class_get_methods(klass, &it)) {
      const char* mname = il2cpp_method_get_name(m);
      uint32_t impl = 0;
      if (mname && std::strcmp(mname, name) == 0 &&
          il2cpp_method_get_param_count(m) == 0 &&
          !(il2cpp_method_get_flags(m, &impl) & 0x10) &&
          ((MInfo*)m)->mp) {
        if (found) return nullptr;
        found = m;
      }
    }
    if (found) return found;
  }
  return nullptr;
}

bool IsSystemStringObject(void* obj) noexcept {
  if (!obj) return false;
  auto k = il2cpp_object_get_class(obj);
  if (!k) return false;
  const char* n = il2cpp_class_get_name(k);
  const char* ns = il2cpp_class_get_namespace(k);
  return n && std::strcmp(n, "String") == 0 && ns && std::strcmp(ns, "System") == 0;
}

std::string ExtractTableLocalizedName(void* dataObj, std::string* diag = nullptr) noexcept {
  if (!dataObj) return {};
  try {
    auto dk = il2cpp_object_get_class(dataObj);
    if (!dk) return {};
    auto invokeI18nStruct = [](void* rawStruct, size_t rawSize, void* structClass) -> std::string {
      if (!rawStruct || !structClass) return {};
      // 1. Static I18nUtils.GetText(I18nText)
      if (api.i18nGetTextStruct) {
        try {
          void* args[] = {rawStruct};
          auto res = Ref::Make(Call(api.i18nGetTextStruct, nullptr, args), false);
          if (IsSystemStringObject(res.Get())) {
            auto s = String(res.Get());
            if (!s.empty()) return s;
          }
        } catch (...) {}
      }
      // 2. Instance GetText() / ToString() on struct
      for (const char* mname : {"GetText", "get_text", "get_Text", "ToString"}) {
        auto m = FindZeroInstanceMethod(structClass, mname);
        if (!m) continue;
        try {
          auto res = Ref::Make(Call(m, rawStruct), false);
          if (!IsSystemStringObject(res.Get())) continue;
          auto s = String(res.Get());
          if (s.empty()) continue;
          if (std::strcmp(mname, "ToString") == 0 &&
              (s.find("I18nText") != std::string::npos || s.find("Beyond.") != std::string::npos))
            continue;
          return s;
        } catch (...) {}
      }
      // 3. Read inner id/key field from I18nText struct -> static I18nUtils.GetText(long/string)
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(structClass, &fit)) {
        if (il2cpp_field_get_flags(f) & 0x10) continue;
        auto ft = il2cpp_field_get_type(f);
        if (!ft) continue;
        const int fc = il2cpp_type_get_type(ft);
        const size_t off = il2cpp_field_get_offset(f);
        // Boxed field offset includes 16-byte Il2CppObject header; raw struct buffer does not.
        const size_t rel = off >= 16 ? (off - 16) : off;
        if ((fc == 0x0a || fc == 0x0b) && api.i18nGetTextId && rel + sizeof(int64_t) <= rawSize) {
          int64_t idVal = 0;
          std::memcpy(&idVal, reinterpret_cast<const uint8_t*>(rawStruct) + rel, sizeof(idVal));
          if (idVal != 0) {
            try {
              void* args[] = {&idVal};
              auto res = Ref::Make(Call(api.i18nGetTextId, nullptr, args), false);
              if (IsSystemStringObject(res.Get())) {
                auto s = String(res.Get());
                if (!s.empty()) return s;
              }
            } catch (...) {}
          }
        } else if (fc == 0x0e && api.i18nGetTextStr && rel + sizeof(void*) <= rawSize) {
          void* strPtr = nullptr;
          std::memcpy(&strPtr, reinterpret_cast<const uint8_t*>(rawStruct) + rel, sizeof(strPtr));
          if (IsSystemStringObject(strPtr)) {
            try {
              void* args[] = {strPtr};
              auto res = Ref::Make(Call(api.i18nGetTextStr, nullptr, args), false);
              if (IsSystemStringObject(res.Get())) {
                auto s = String(res.Get());
                if (!s.empty()) return s;
              }
            } catch (...) {}
          }
        }
      }
      return {};
    };
    auto readFromObject = [&](void* obj) -> std::string {
      if (!obj) return {};
      if (IsSystemStringObject(obj)) return String(obj);
      auto k = il2cpp_object_get_class(obj);
      if (!k) return {};
      const bool isVal = FullResourceReload::InheritsClass(k, "System", "ValueType");
      if (isVal) {
        uint32_t align = 0;
        const int32_t sz = il2cpp_class_value_size(k, &align);
        return invokeI18nStruct(il2cpp_object_unbox(obj), sz > 0 ? size_t(sz) : 0, k);
      }
      for (const char* mname : {"GetText", "get_text", "get_Text", "ToString"}) {
        auto m = FindZeroInstanceMethod(k, mname);
        if (!m) continue;
        try {
          auto res = Ref::Make(Call(m, obj), false);
          if (!IsSystemStringObject(res.Get())) continue;
          auto s = String(res.Get());
          if (s.empty()) continue;
          if (std::strcmp(mname, "ToString") == 0 &&
              (s.find("I18nText") != std::string::npos || s.find("Beyond.") != std::string::npos))
            continue;
          return s;
        } catch (...) {}
      }
      return {};
    };
    for (const char* gn : {"get_name", "get_Name", "get_showName", "get_ShowName"}) {
      if (auto gm = FindZeroInstanceMethod(dk, gn)) {
        auto res = Ref::Make(Call(gm, dataObj), false);
        auto txt = readFromObject(res.Get());
        if (!txt.empty()) return txt;
      }
    }
    std::string fieldList;
    for (void* k = dk; k; k = il2cpp_class_get_parent(k)) {
      const char* kn = il2cpp_class_get_name(k);
      if (kn && std::strcmp(kn, "Object") == 0) break;
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(k, &fit)) {
        if (il2cpp_field_get_flags(f) & 0x10) continue;
        const char* fn = il2cpp_field_get_name(f);
        if (!fn) continue;
        auto ft = il2cpp_field_get_type(f);
        const int fc = ft ? il2cpp_type_get_type(ft) : 0;
        if (diag && diag->empty() && fieldList.size() < 180) {
          if (!fieldList.empty()) fieldList += ",";
          fieldList += fn;
          fieldList += ":";
          fieldList += std::to_string(fc);
        }
        if (std::strcmp(fn, "name") != 0 && std::strcmp(fn, "Name") != 0 &&
            std::strcmp(fn, "m_name") != 0 && std::strcmp(fn, "showName") != 0 &&
            std::strcmp(fn, "i18nName") != 0 && std::strcmp(fn, "<name>k__BackingField") != 0)
          continue;
        if (!ft) continue;
        if (fc == 0x0e) {
          void* ptr = ReadFieldPtr(dataObj, f);
          if (IsSystemStringObject(ptr)) {
            auto s = String(ptr);
            if (!s.empty()) return s;
          }
        } else if (fc == 0x11) {
          auto fk = il2cpp_class_from_type(ft);
          if (!fk) continue;
          uint32_t align = 0;
          const int32_t sz = il2cpp_class_value_size(fk, &align);
          if (sz > 0 && sz <= 256) {
            std::vector<uint8_t> buf(size_t(sz), 0);
            il2cpp_field_get_value(dataObj, f, buf.data());
            auto txt = invokeI18nStruct(buf.data(), size_t(sz), fk);
            if (!txt.empty()) return txt;
          }
        } else if (fc == 0x12 || fc == 0x15 || fc == 0x1c) {
          void* ptr = ReadFieldPtr(dataObj, f);
          auto txt = readFromObject(ptr);
          if (!txt.empty()) return txt;
        }
      }
    }
    if (diag && diag->empty()) {
      const char* dkn = il2cpp_class_get_name(dk);
      *diag = std::string(dkn ? dkn : "?") + "{" + fieldList + "}";
    }
  } catch (...) {}
  return {};
}

void CollectTableStringKeys(void* obj, std::set<std::string>& out,
                            std::set<void*>& visited, int depth = 0,
                            std::map<std::string, std::string>* outNames = nullptr,
                            const char* nameKeyPrefix = nullptr,
                            std::string* diagOut = nullptr) noexcept {
  if (!obj || depth > 3 || !visited.insert(obj).second) return;
  try {
    auto klass = il2cpp_object_get_class(obj);
    if (!klass) return;
    const int typeCode = il2cpp_type_get_type(il2cpp_class_get_type(klass));
    if (typeCode == 0x14 || typeCode == 0x1d) {
      auto elem = il2cpp_class_get_element_class(klass);
      const char* en = elem ? il2cpp_class_get_name(elem) : nullptr;
      if (en && std::strcmp(en, "String") == 0) {
        for (auto item : FullResourceReload::ReferenceArray(obj)) {
          if (IsSystemStringObject(item)) {
            auto s = String(item);
            if (!s.empty()) out.insert(std::move(s));
          }
        }
      }
      return;
    }

    auto tryEnumerate = [&](void* collection) -> bool {
      if (!collection) return false;
      auto ck = il2cpp_object_get_class(collection);
      if (!ck) return false;
      auto getEnum = FindZeroInstanceMethod(ck, "GetEnumerator");
      if (!getEnum) return false;
      auto enumerator = Ref::Make(Call(getEnum, collection), false);
      if (!enumerator.Get()) return false;
      auto ek = il2cpp_object_get_class(enumerator.Get());
      if (!ek) return false;
      const bool isVal = FullResourceReload::InheritsClass(ek, "System", "ValueType");
      void* self = isVal ? il2cpp_object_unbox(enumerator.Get()) : enumerator.Get();
      auto moveNext = Exact(ek, "MoveNext", {}, "System.Boolean", false);
      auto getCur = FindZeroInstanceMethod(ek, "get_Current");
      auto dispose = FindZeroInstanceMethod(ek, "Dispose");
      if (!moveNext || !getCur) return false;
      size_t added = 0;
      size_t guard = 0;
      const size_t prefixLen = nameKeyPrefix ? std::strlen(nameKeyPrefix) : 0;
      try {
        while (guard++ < 32768 && Scalar<unsigned char>(moveNext, self)) {
          auto cur = Ref::Make(Call(getCur, self), false);
          if (!cur.Get()) continue;
          if (IsSystemStringObject(cur.Get())) {
            auto s = String(cur.Get());
            if (!s.empty()) {
              out.insert(std::move(s));
              ++added;
            }
          } else {
            // Handle KeyValuePair<string, T> boxed struct enumerators!
            auto curK = il2cpp_object_get_class(cur.Get());
            void* keyField = nullptr;
            void* valField = nullptr;
            for (void* k = curK; k && (!keyField || (outNames && !valField)); k = il2cpp_class_get_parent(k)) {
              void* fit = nullptr;
              while (auto f = il2cpp_class_get_fields(k, &fit)) {
                const char* fn = il2cpp_field_get_name(f);
                if (!fn || (il2cpp_field_get_flags(f) & 0x10)) continue;
                if (!keyField && (std::strcmp(fn, "key") == 0 || std::strcmp(fn, "Key") == 0))
                  keyField = f;
                else if (outNames && !valField && (std::strcmp(fn, "value") == 0 || std::strcmp(fn, "Value") == 0))
                  valField = f;
              }
            }
            if (keyField) {
              void* keyObj = ReadFieldPtr(cur.Get(), keyField);
              if (IsSystemStringObject(keyObj)) {
                auto s = String(keyObj);
                if (!s.empty()) {
                  if (outNames && valField &&
                      (prefixLen == 0 || (s.size() >= prefixLen && s.compare(0, prefixLen, nameKeyPrefix) == 0))) {
                    auto vt = il2cpp_field_get_type(valField);
                    const int vc = vt ? il2cpp_type_get_type(vt) : 0;
                    if (vc == 0x12 || vc == 0x15 || vc == 0x1c || vc == 0x1e || vc == 0x1f) {
                      if (void* valObj = ReadFieldPtr(cur.Get(), valField)) {
                        auto localized = ExtractTableLocalizedName(valObj, diagOut);
                        if (!localized.empty()) (*outNames)[EiemRigProfile::NormalizeKey(s)] = std::move(localized);
                      }
                    }
                  }
                  out.insert(std::move(s));
                  ++added;
                }
              }
            } else if (guard == 1) {
              break;
            }
          }
        }
      } catch (...) {
        if (dispose) try { Call(dispose, self); } catch (...) {}
        return added > 0;
      }
      if (dispose) try { Call(dispose, self); } catch (...) {}
      return added > 0;
    };

    if (outNames && tryEnumerate(obj)) return;
    if (!outNames) {
      for (const char* km : {"get_Keys", "GetKeys"}) {
        if (auto keysMethod = FindZeroInstanceMethod(klass, km)) {
          auto keysObj = Ref::Make(Call(keysMethod, obj), false);
          if (keysObj.Get() && tryEnumerate(keysObj.Get())) return;
        }
      }
      if (tryEnumerate(obj)) return;
    }

    // Wrapper table (e.g. TBTable / ReadOnlyDictionary): recurse into instance reference fields.
    for (void* k = klass; k; k = il2cpp_class_get_parent(k)) {
      const char* kn = il2cpp_class_get_name(k);
      if (kn && std::strcmp(kn, "Object") == 0) break;
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(k, &fit)) {
        if (il2cpp_field_get_flags(f) & 0x10) continue;  // skip static fields
        auto ft = il2cpp_field_get_type(f);
        if (!ft) continue;
        const int fc = il2cpp_type_get_type(ft);
        if (fc != 0x12 && fc != 0x14 && fc != 0x15 && fc != 0x1c && fc != 0x1d) continue;
        auto fcClass = il2cpp_class_from_type(ft);
        if (!fcClass || FullResourceReload::InheritsClass(fcClass, "System", "ValueType")) continue;
        void* child = ReadFieldPtr(obj, f);
        if (child && !IsSystemStringObject(child)) {
          CollectTableStringKeys(child, out, visited, depth + 1, outNames, nameKeyPrefix, diagOut);
          if (!out.empty()) break;
        }
      }
      if (!out.empty()) break;
    }
    if (out.empty() && outNames) {
      for (const char* km : {"get_Keys", "GetKeys"}) {
        if (auto keysMethod = FindZeroInstanceMethod(klass, km)) {
          auto keysObj = Ref::Make(Call(keysMethod, obj), false);
          if (keysObj.Get() && tryEnumerate(keysObj.Get())) break;
        }
      }
    }
    if (outNames && outNames->empty() && !out.empty()) {
      auto findStringGetter = [](void* c) -> void* {
        for (void* k = c; k; k = il2cpp_class_get_parent(k)) {
          for (const char* mn : {"get_Item", "GetValue", "Get", "GetData", "GetOrDefault"}) {
            void* mit = nullptr;
            while (auto m = il2cpp_class_get_methods(k, &mit)) {
              const char* mname = il2cpp_method_get_name(m);
              uint32_t impl = 0;
              if (!mname || std::strcmp(mname, mn) != 0 ||
                  il2cpp_method_get_param_count(m) != 1 ||
                  (il2cpp_method_get_flags(m, &impl) & 0x10) || !((MInfo*)m)->mp)
                continue;
              auto pt = il2cpp_method_get_param(m, 0);
              auto rt = il2cpp_method_get_return_type(m);
              if (!pt || !rt || il2cpp_type_get_type(pt) != 0x0e) continue;
              const int rc = il2cpp_type_get_type(rt);
              if (rc == 0x01) continue;  // skip void
              return m;
            }
          }
        }
        return nullptr;
      };
      if (auto getter = findStringGetter(klass)) {
        const size_t prefixLen = nameKeyPrefix ? std::strlen(nameKeyPrefix) : 0;
        size_t tried = 0, nullVals = 0, exceptions = 0;
        std::string firstErr;
        for (const auto& rawKey : out) {
          if (prefixLen > 0 && (rawKey.size() < prefixLen || rawKey.compare(0, prefixLen, nameKeyPrefix) != 0))
            continue;
          ++tried;
          try {
            auto ks = Ref::Make(il2cpp_string_new(rawKey.c_str()), false);
            void* args[] = {ks.Get()};
            auto valObj = Ref::Make(Call(getter, obj, args), false);
            if (valObj.Get()) {
              auto localized = ExtractTableLocalizedName(valObj.Get(), diagOut);
              if (!localized.empty()) (*outNames)[EiemRigProfile::NormalizeKey(rawKey)] = std::move(localized);
            } else {
              ++nullVals;
            }
          } catch (const std::exception& ex) {
            ++exceptions;
            if (firstErr.empty()) firstErr = ex.what();
          } catch (...) {
            ++exceptions;
          }
        }
        if (depth == 0 && outNames->empty() && diagOut && diagOut->empty()) {
          const char* kn = il2cpp_class_get_name(klass);
          const char* gm = il2cpp_method_get_name(getter);
          *diagOut = std::string(kn ? kn : "?") + "." + (gm ? gm : "?") +
                     "(tried=" + std::to_string(tried) + ",null=" + std::to_string(nullVals) +
                     ",err=" + std::to_string(exceptions) +
                     (firstErr.empty() ? "" : (":" + firstErr)) + ")";
        }
      } else if (depth == 0 && diagOut && diagOut->empty()) {
        const char* kn = il2cpp_class_get_name(klass);
        std::string mlist;
        void* mit = nullptr;
        while (auto m = il2cpp_class_get_methods(klass, &mit)) {
          const char* mname = il2cpp_method_get_name(m);
          if (!mname || mlist.size() >= 180) continue;
          if (!mlist.empty()) mlist += ",";
          mlist += mname;
          mlist += "/";
          mlist += std::to_string(il2cpp_method_get_param_count(m));
        }
        *diagOut = std::string(kn ? kn : "?") + " methods={" + mlist + "}";
      }
    }
  } catch (...) {}
}

// Enumerate EVERY playable operator and localized weapon name directly from live Beyond.Cfg.Tables
// (characterTable + itemTable) so newly released operators and weapons get official names automatically!
void DiscoverTableOperators() noexcept {
  bool namesAdded = false;
  if (!tableOperatorsDiscovered && api.checkExists && (api.characterTableField || api.getCharacterTable)) {
    try {
      void* tableObj = nullptr;
      if (api.characterTableField) il2cpp_field_static_get_value(api.characterTableField, &tableObj);
      if (!tableObj && api.getCharacterTable &&
          (!FullResourceReload::liveParts.empty() || !FullResourceReload::liveUIModels.empty())) {
        tableObj = Call(api.getCharacterTable, nullptr);
      }
      if (tableObj) {
        std::set<std::string> keys;
        std::map<std::string, std::string> names;
        std::set<void*> visited;
        std::string valDiag;
        CollectTableStringKeys(tableObj, keys, visited, 0, &names, "chr_", &valDiag);
        if (!keys.empty()) {
          tableOperatorsDiscovered = true;
          const size_t before = discoveredGamePrefabs.size();
          for (const auto& rawKey : keys) {
            const auto low = EiemRigProfile::NormalizeKey(rawKey);
            if (low.rfind("chr_", 0) == 0) ProbeAndRegisterCharacterStem(low);
          }
          for (const auto& [stem, displayName] : names) {
            if (displayName.empty()) continue;
            if (RuntimeControls::liveDisplayNames[stem] != displayName) {
              RuntimeControls::liveDisplayNames[stem] = displayName;
              namesAdded = true;
            }
            const auto shortCode = EiemRigProfile::ShortCharacter(stem);
            if (!shortCode.empty() && shortCode != stem &&
                RuntimeControls::liveDisplayNames.find(shortCode) == RuntimeControls::liveDisplayNames.end()) {
              RuntimeControls::liveDisplayNames[shortCode] = displayName;
              namesAdded = true;
            }
          }
          const char* tblName = il2cpp_object_get_class(tableObj) ? il2cpp_class_get_name(il2cpp_object_get_class(tableObj)) : "?";
          Log("[STAGE-TABLE-CATALOG] tableClass=%s keys=%zu localizedNames=%zu verifiedPostModels=%zu added=%zu%s%s",
              tblName ? tblName : "?", keys.size(), names.size(), discoveredGamePrefabs.size(),
              discoveredGamePrefabs.size() - before,
              (names.empty() && !valDiag.empty()) ? " valShape=" : "",
              (names.empty() && !valDiag.empty()) ? valDiag.c_str() : "");
        }
      }
    } catch (const std::exception& error) {
      if (errorBudget++ < 8) Log("[STAGE-TABLE-CATALOG-GAP] reason=%s", error.what());
    }
  }
  if (!tableWeaponsDiscovered && (api.itemTableField || api.getItemTable)) {
    try {
      void* itemObj = nullptr;
      if (api.itemTableField) il2cpp_field_static_get_value(api.itemTableField, &itemObj);
      if (!itemObj && api.getItemTable &&
          (!FullResourceReload::liveParts.empty() || !FullResourceReload::liveUIModels.empty())) {
        itemObj = Call(api.getItemTable, nullptr);
      }
      if (itemObj) {
        std::set<std::string> itemKeys;
        std::map<std::string, std::string> wpnNames;
        std::set<void*> visited;
        std::string wpnDiag;
        CollectTableStringKeys(itemObj, itemKeys, visited, 0, &wpnNames, "wpn_", &wpnDiag);
        if (!itemKeys.empty()) {
          tableWeaponsDiscovered = true;
          for (const auto& [wpnKey, displayName] : wpnNames) {
            if (displayName.empty()) continue;
            if (RuntimeControls::liveDisplayNames[wpnKey] != displayName) {
              RuntimeControls::liveDisplayNames[wpnKey] = displayName;
              namesAdded = true;
            }
          }
          Log("[PANEL-WEAPON-CATALOG] items=%zu localizedWeapons=%zu%s%s", itemKeys.size(), wpnNames.size(),
              (wpnNames.empty() && !wpnDiag.empty()) ? " valShape=" : "",
              (wpnNames.empty() && !wpnDiag.empty()) ? wpnDiag.c_str() : "");
        }
      }
    } catch (const std::exception& error) {
      if (errorBudget++ < 8) Log("[PANEL-WEAPON-CATALOG-GAP] reason=%s", error.what());
    }
  }
  if (namesAdded) {
    RuntimeControls::liveDisplayNamesDirty = true;
    ++choicesRevision;
    RuntimeControls::PublishPanel();
  }
}

bool BaseBlocked() noexcept {
  return !active.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.stopping.load(std::memory_order_relaxed);
}

bool Blocked() noexcept {
  return BaseBlocked() || RuntimeControls::ProtectNativeAnimation();
}

bool IsPackageWaitingForLead(const std::string& pkgId) noexcept {
  if (pkgId.empty()) return false;
  bool anyStage = false;
  bool anyReady = false;
  for (const auto& [k, waiting] : RuntimeControls::stageWaitingForLead) {
    if (k.first != pkgId) continue;
    anyStage = true;
    if (!waiting) anyReady = true;
  }
  return anyStage && !anyReady;
}

void ResetModeBindings(const std::string& pkgId) noexcept {
  bool released = false;
  for (auto it = slots.begin(); it != slots.end();) {
    if (it->first.first == pkgId) {
      it->second.ReleaseAll();
      it = slots.erase(it);
      released = true;
    } else {
      ++it;
    }
  }
  for (auto it = stageAnchors.begin(); it != stageAnchors.end();) {
    if (it->first.first == pkgId) it = stageAnchors.erase(it);
    else ++it;
  }
  for (auto it = stageEffectiveAnchors.begin(); it != stageEffectiveAnchors.end();) {
    if (it->first.first == pkgId) it = stageEffectiveAnchors.erase(it);
    else ++it;
  }
  for (auto it = followingStageAnchors.begin(); it != followingStageAnchors.end();) {
    if (it->first.first == pkgId) it = followingStageAnchors.erase(it);
    else ++it;
  }
  for (auto it = RuntimeControls::stageWaitingForLead.begin(); it != RuntimeControls::stageWaitingForLead.end();) {
    if (it->first.first == pkgId) it = RuntimeControls::stageWaitingForLead.erase(it);
    else ++it;
  }
  for (auto it = extraGroupClocks.begin(); it != extraGroupClocks.end();) {
    if (it->first.first == pkgId) it = extraGroupClocks.erase(it);
    else ++it;
  }
  if (RuntimeControls::stageFreeMoveTarget.first == pkgId) {
    RuntimeStageGizmo::Hide();
    RuntimeControls::stageFreeMoveTarget = {};
  }
  if (released) ++spawnRevision;
  PumpPendingLeaseDisposals();
}

void YieldForStory() noexcept {
  // Always hide gizmo, clear free-move target, and stop/release any stage whose effective in_story
  // policy is Yield (default for Free Mode) plus any spawned stand-ins, so cutscenes/dialogs are
  // never obstructed. Pure-visual KeepLive stages (default for Replace Mode) stay allowed to match
  // live cutscene/NPC models via DisplayPose without touching Animator/PlayableDirector/Camera!
  RuntimeStageGizmo::Hide();
  RuntimeControls::stageFreeMoveTarget = {};
  bool released = false;
  bool stoppedAny = false;
  std::set<SlotKey> yieldedStages;
  std::set<SlotKey> yieldedBaseSlots;
  std::set<SlotKey> keptBaseSlots;
  if (RuntimeControls::controlGraph) {
    for (const auto& p : *RuntimeControls::controlGraph) {
      if (!p.program) continue;
      const bool isReplace = RuntimeControls::StageIsReplaceMode(p.id);
      auto playerIt = RuntimeControls::animations.find(p.id);
      for (const auto& [stageId, stage] : p.program->stages) {
        if (stage.global) continue;
        const bool yields =
            stage.EffectiveInStory(isReplace) == EiemControlProgram::Program::Stage::StoryPolicy::Yield;
        if (!yields) {
          for (const auto& sId : stage.slots) keptBaseSlots.insert({p.id, sId});
          continue;
        }
        yieldedStages.insert({p.id, stageId});
        for (const auto& sId : stage.slots) yieldedBaseSlots.insert({p.id, sId});
        if (playerIt != RuntimeControls::animations.end() &&
            !playerIt->second.ActiveStageTimeline(p, stageId).empty()) {
          playerIt->second.StopStage(p, stageId);
          RuntimeControls::Changed(p.id);
          stoppedAny = true;
        }
      }
      for (auto it = RuntimeControls::stageGroupTimeline.begin(); it != RuntimeControls::stageGroupTimeline.end();) {
        if (it->first.first == p.id) {
          const auto hashPos = it->first.second.find('#');
          const auto baseStage = hashPos == std::string::npos ? it->first.second : it->first.second.substr(0, hashPos);
          if (yieldedStages.count({p.id, baseStage})) {
            it = RuntimeControls::stageGroupTimeline.erase(it);
            stoppedAny = true;
            continue;
          }
        }
        ++it;
      }
    }
  }
  auto isYieldedStageKey = [&](const SlotKey& k) -> bool {
    const auto hashPos = k.second.find('#');
    const auto baseStage = hashPos == std::string::npos ? k.second : k.second.substr(0, hashPos);
    if (yieldedStages.count({k.first, baseStage})) return true;
    return RuntimeControls::StageYieldsInStory(k.first, k.second);
  };
  for (auto it = slots.begin(); it != slots.end();) {
    const auto hashPos = it->first.second.find('#');
    const auto baseSlot = hashPos == std::string::npos ? it->first.second : it->first.second.substr(0, hashPos);
    const SlotKey baseKey{it->first.first, baseSlot};
    const bool slotYields = yieldedBaseSlots.count(baseKey) != 0 && keptBaseSlots.count(baseKey) == 0;
    if (slotYields || it->second.isSpawned || it->second.gameSpawn || it->second.authorSpawn) {
      it->second.ReleaseAll();
      it = slots.erase(it);
      released = true;
    } else {
      ++it;
    }
  }
  // Clear anchors for ALL stages (including kept Replace Mode stages) so cutscene takeovers
  // anchor directly at the cutscene actor instead of stale pre-cutscene overworld coordinates.
  stageAnchors.clear();
  stageEffectiveAnchors.clear();
  followingStageAnchors.clear();
  for (auto it = extraGroupClocks.begin(); it != extraGroupClocks.end();) {
    if (isYieldedStageKey(it->first)) it = extraGroupClocks.erase(it);
    else ++it;
  }
  if (released) ++spawnRevision;
  PumpPendingLeaseDisposals();
  if (stoppedAny) RuntimeControls::PublishPanel();
}

void OnStoryExit() noexcept {
  if (!RuntimeShapes::managedAlive) return;
  RuntimeStageGizmo::Hide();
  RuntimeControls::stageFreeMoveTarget = {};
  stageAnchors.clear();
  stageEffectiveAnchors.clear();
  followingStageAnchors.clear();
  lastSquadRefreshFrame = -100;
  actorRegistryStoryRev = ~uint64_t(0);
  auto shouldRelease = [](const SlotInstance& si) noexcept {
    auto r = si.root.Get();
    return si.isStoryActor || !Alive(r) || !IsGameObjectActive(r);
  };
  for (auto& [key, inst] : slots) {
    if (inst.isSpawned) continue;
    for (auto mit = inst.mirrorInstances.begin(); mit != inst.mirrorInstances.end();) {
      if (!mit->second || shouldRelease(*mit->second)) {
        if (mit->second) {
          if (auto a = mit->second->animator.Get()) liveOwnedAnimators.erase(a);
          mit->second->ReleaseAll();
        }
        mit = inst.mirrorInstances.erase(mit);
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
    }
  }
}

void OwnerReleasing(void* rootGo) noexcept {
  if (!rootGo) return;
  // Event-driven eviction from actorRegistry (zero polling needed!).
  if (!actorRegistry.empty()) {
    bool erasedReg = false;
    for (auto it = actorRegistry.begin(); it != actorRegistry.end();) {
      auto r = it->second.root.Get();
      bool match = (it->first == rootGo || r == rootGo);
      if (!match && Alive(rootGo) && Alive(r) && FullResourceReload::api.isChild && FullResourceReload::api.goTransform) {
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
      actorsByShortCode.clear();
      uiActorRoots.clear();
      for (const auto& [ptr, entry] : actorRegistry) {
        if (!entry.shortCode.empty()) actorsByShortCode[entry.shortCode].push_back(ptr);
        if (entry.domain == ActorDomain::UI) uiActorRoots.push_back(ptr);
      }
      // NOTE: Do NOT invalidate actorRegistryOwnerRev here — OwnerReleasing runs BEFORE
      // FullResourceReload erases the dying root and bumps ownerRevision, so re-scanning early
      // would re-add the dying root!
    }
  }
  if (slots.empty()) return;
  std::set<std::string> touchedPackages;
  std::set<std::string> touchedUiPackages;
  auto matchesRoot = [&](void* r) noexcept -> bool {
    if (!r) return false;
    if (r == rootGo) return true;
    if (Alive(rootGo) && Alive(r) && FullResourceReload::api.isChild && FullResourceReload::api.goTransform) {
      try { return FullResourceReload::RootContains(rootGo, r); } catch (...) {}
    }
    return false;
  };
  for (auto& [key, inst] : slots) {
    if (inst.isSpawned) continue;
    for (auto mit = inst.mirrorInstances.begin(); mit != inst.mirrorInstances.end();) {
      if (mit->second &&
          (mit->first == rootGo || mit->second->boundRootPtr == rootGo || matchesRoot(mit->second->root.Get()))) {
        if (mit->second->boundAnimatorPtr) liveOwnedAnimators.erase(mit->second->boundAnimatorPtr);
        if (auto a = mit->second->animator.Get()) liveOwnedAnimators.erase(a);
        const bool mirrorWasUi = mit->second->isUiActor;
        mit->second->ReleaseAll();
        mit = inst.mirrorInstances.erase(mit);
        if (mirrorWasUi) touchedUiPackages.insert(key.first);
      } else {
        ++mit;
      }
    }
    if (inst.boundRootPtr != rootGo && !matchesRoot(inst.root.Get())) continue;
    if (inst.boundAnimatorPtr) liveOwnedAnimators.erase(inst.boundAnimatorPtr);
    if (auto a = inst.animator.Get()) liveOwnedAnimators.erase(a);
    const bool wasUi = inst.isUiActor;
    inst.ReleaseDisplay();
    inst.root = {};
    inst.animator = {};
    inst.active = false;
    if (wasUi) touchedUiPackages.insert(key.first);
    else touchedPackages.insert(key.first);
  }
  for (auto it = stageAnchors.begin(); it != stageAnchors.end();) {
    if (it->second.isUiOnly &&
        (touchedUiPackages.count(it->first.first) || it->second.anchorRoot.Get() == rootGo))
      it = stageAnchors.erase(it);
    else ++it;
  }
  for (auto it = stageEffectiveAnchors.begin(); it != stageEffectiveAnchors.end();) {
    if (it->second.isUiOnly &&
        (touchedUiPackages.count(it->first.first) || it->second.anchorRoot.Get() == rootGo))
      it = stageEffectiveAnchors.erase(it);
    else ++it;
  }
  if (!touchedPackages.empty()) {
    for (auto it = stageAnchors.begin(); it != stageAnchors.end();) {
      if (touchedPackages.count(it->first.first)) it = stageAnchors.erase(it);
      else ++it;
    }
    for (auto it = stageEffectiveAnchors.begin(); it != stageEffectiveAnchors.end();) {
      if (touchedPackages.count(it->first.first)) it = stageEffectiveAnchors.erase(it);
      else ++it;
    }
    for (auto it = followingStageAnchors.begin(); it != followingStageAnchors.end();) {
      if (touchedPackages.count(it->first.first)) it = followingStageAnchors.erase(it);
      else ++it;
    }
    lastSquadRefreshFrame = -100;
  }
}

void HandleSceneChange(bool stopFreeMode, const char* reason) noexcept {
  RuntimeStageGizmo::Hide();
  RuntimeControls::stageFreeMoveTarget = {};
  stageAnchors.clear();
  stageEffectiveAnchors.clear();
  followingStageAnchors.clear();
  lastSquadRefreshFrame = -100;
  actorRegistryOwnerRev = ~uint64_t(0);
  bool released = false;
  bool stoppedAny = false;
  if (stopFreeMode && RuntimeControls::controlGraph) {
    for (const auto& p : *RuntimeControls::controlGraph) {
      if (!p.program || RuntimeControls::StageIsReplaceMode(p.id)) continue;
      auto playerIt = RuntimeControls::animations.find(p.id);
      for (const auto& [stageId, stage] : p.program->stages) {
        if (stage.global) continue;
        if (playerIt != RuntimeControls::animations.end() &&
            !playerIt->second.ActiveStageTimeline(p, stageId).empty()) {
          playerIt->second.StopStage(p, stageId);
          RuntimeControls::Changed(p.id);
          stoppedAny = true;
        }
      }
      for (auto it = RuntimeControls::stageGroupTimeline.begin(); it != RuntimeControls::stageGroupTimeline.end();) {
        if (it->first.first == p.id) {
          it = RuntimeControls::stageGroupTimeline.erase(it);
          stoppedAny = true;
        } else {
          ++it;
        }
      }
      for (auto it = extraGroupClocks.begin(); it != extraGroupClocks.end();) {
        if (it->first.first == p.id) it = extraGroupClocks.erase(it);
        else ++it;
      }
    }
  }
  for (auto& [key, inst] : slots) {
    const bool pkgFreeStopped = stopFreeMode && !RuntimeControls::StageIsReplaceMode(key.first);
    if (!inst.isSpawned) {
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
    } else if (pkgFreeStopped || !Alive(inst.root.Get())) {
      inst.ReleaseAll();
      released = true;
    }
  }
  if (released) ++spawnRevision;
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
  RuntimeStageGizmo::Release();
  const bool hadLiveState =
      !liveOwnedAnimators.empty() || !slots.empty() || !actorRegistry.empty() ||
      !actorsByShortCode.empty() || !uiActorRoots.empty() ||
      !stageAnchors.empty() || !stageEffectiveAnchors.empty() ||
      !followingStageAnchors.empty() || !extraGroupClocks.empty() ||
      !slotChoicesRevision.empty() || !RuntimeControls::stageWaitingForLead.empty() ||
      !RuntimeControls::stageFreeMoveTarget.first.empty() ||
      !RuntimeControls::stageFreeMoveTarget.second.empty() ||
      sceneTransitionActive || wasInLoadingTransition || wasUiActive ||
      lastMainCameraPtr != nullptr || hasLastCameraPos;
  if (!hadLiveState) {
    PumpPendingLeaseDisposals();
    return;
  }
  liveOwnedAnimators.clear();
  for (auto& [key, inst] : slots) inst.ReleaseAll();
  PhysicsRuntime::ClearStageLocks();
  slots.clear();
  actorRegistry.clear();
  actorsByShortCode.clear();
  uiActorRoots.clear();
  actorRegistryOwnerRev = ~uint64_t(0);
  actorRegistryStoryRev = ~uint64_t(0);
  actorRegistrySquadRev = ~uint64_t(0);
  stageAnchors.clear();
  stageEffectiveAnchors.clear();
  followingStageAnchors.clear();
  extraGroupClocks.clear();
  slotChoicesRevision.clear();
  RuntimeControls::stageWaitingForLead.clear();
  RuntimeControls::stageFreeMoveTarget = {};
  sceneTransitionActive = false;
  wasInLoadingTransition = false;
  wasUiActive = false;
  lastMainCameraPtr = nullptr;
  hasLastCameraPos = false;
  ++spawnRevision;
  PumpPendingLeaseDisposals();
}

void EnableOffscreenSkinning(void* rootGo) noexcept {
  if (!Alive(rootGo) || !FullResourceReload::api.components ||
      !RuntimeGameBones::api.skinType.Get() || !RuntimeGameBones::api.setUpdateWhenOffscreen) return;
  try {
    unsigned char inactive = 1;
    void* args[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
    auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
    unsigned char on = 1;
    void* onArgs[] = {&on};
    for (auto r : FullResourceReload::ReferenceArray(arr.Get())) {
      if (Alive(r)) Call(RuntimeGameBones::api.setUpdateWhenOffscreen, r, onArgs);
    }
  } catch (...) {}
}

void DisableStandInSolvers(void* rootGo) noexcept {
  if (!Alive(rootGo) || !api.setBehaviourEnabled || !FullResourceReload::api.components ||
      !RuntimeGameBones::api.ikType.Get()) return;
  try {
    unsigned char inactive = 1;
    void* args[] = {RuntimeGameBones::api.ikType.Get(), &inactive};
    auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
    unsigned char off = 0;
    void* offArgs[] = {&off};
    for (auto ik : FullResourceReload::ReferenceArray(arr.Get())) {
      if (Alive(ik)) Call(api.setBehaviourEnabled, ik, offArgs);
    }
  } catch (...) {}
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
                      std::map<void*, EiemAuthorBoneAnimation::TransformSample>* restByTransform = nullptr) noexcept {
  leafBones.clear();
  pathBones.clear();
  exactBones.clear();
  restPoses.clear();
  if (restByTransform) restByTransform->clear();
  if (!Alive(rootTr) || !RuntimeShapes::api.name ||
      !FullResourceReload::api.childCount || !FullResourceReload::api.getChild) return;
  try {
    struct Entry { void* tr; std::string path; };
    std::vector<Entry> queue;
    queue.reserve(256);
    queue.push_back({rootTr, ""});
    std::set<std::string> ambiguousExact;
    constexpr size_t kMaxBones = 2048;
    for (size_t head = 0; head < queue.size() && head < kMaxBones; ++head) {
      auto node = queue[head].tr;
      const auto prefix = queue[head].path;
      if (!Alive(node)) continue;
      if (head > 0) {
        auto rawName = String(Call(RuntimeShapes::api.name, node));
        auto fullPath = prefix.empty() ? rawName : (prefix + "/" + rawName);
        auto leafLower = EiemRigProfile::NormalizeKey(rawName);
        auto ref = Ref::Make(node, true);
        pathBones.emplace(fullPath, ref);
        leafBones.try_emplace(leafLower, ref);
        if (!rawName.empty() && !ambiguousExact.count(rawName)) {
          auto [exIt, inserted] = exactBones.try_emplace(rawName, ref);
          if (!inserted) {
            exactBones.erase(exIt);
            ambiguousExact.insert(rawName);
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
          if (Alive(child)) queue.push_back({child, fullPath});
        }
      } else {
        const auto count = Scalar<int>(FullResourceReload::api.childCount, node);
        for (int i = 0; i < count && queue.size() < kMaxBones; ++i) {
          void* args[] = {&i};
          auto child = Call(FullResourceReload::api.getChild, node, args);
          if (Alive(child)) queue.push_back({child, ""});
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
  if (!Alive(animRoot) || !RuntimeShapes::api.name || !FullResourceReload::api.parent) return;
  try {
    std::set<std::string> ambiguousExact;
    for (const auto& [source, node] : binding.nodes) {
      auto displayTr = node.display.Get();
      if (!Alive(source) || !Alive(displayTr)) continue;
      inst.displayToSource.emplace(displayTr, source);
      auto rawName = String(Call(RuntimeShapes::api.name, source));
      if (rawName.empty()) continue;
      std::vector<std::string> parts;
      parts.push_back(rawName);
      void* cur = Call(FullResourceReload::api.parent, source);
      for (int depth = 0; depth < 64 && Alive(cur) && cur != animRoot; ++depth) {
        auto seg = String(Call(RuntimeShapes::api.name, cur));
        if (!seg.empty()) parts.push_back(std::move(seg));
        cur = Call(FullResourceReload::api.parent, cur);
      }
      std::string fullPath;
      for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
        if (!fullPath.empty()) fullPath.push_back('/');
        fullPath += *it;
      }
      auto leafLower = EiemRigProfile::NormalizeKey(rawName);
      auto ref = Ref::Make(displayTr, true);
      inst.pathBones.emplace(std::move(fullPath), ref);
      inst.leafBones.try_emplace(leafLower, ref);
      if (!ambiguousExact.count(rawName)) {
        auto [exIt, inserted] = inst.exactBones.try_emplace(rawName, ref);
        if (!inserted) {
          inst.exactBones.erase(exIt);
          ambiguousExact.insert(rawName);
        }
      }
      if (RuntimeGameBones::api.position && RuntimeGameBones::api.rotation && RuntimeGameBones::api.scale) {
        inst.restPoses.emplace(std::move(leafLower), RuntimeGameBones::ReadPose(displayTr));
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

struct LiveSceneActor {
  void* root = nullptr;
  void* animator = nullptr;
  std::string path;
  std::string stem;       // canonical key e.g. chr_0017_yvonne (or shortCode if stem unknown)
  std::string shortCode;  // e.g. yvonne
  float score = 0.f;
  float dist = 0.f;
  bool visible = false;
  bool fromSquad = false;
  bool isStory = false;
  bool isUi = false;
};

bool ExtractCharacterTokenFromText(const std::string& raw, std::string& outStem, std::string& outShort) noexcept {
  const auto low = EiemRigProfile::NormalizeKey(raw);
  if (low.empty()) return false;
  // 1. Exact chr_DDDD_name token anywhere in the name/path.
  size_t pos = 0;
  while ((pos = low.find("chr_", pos)) != std::string::npos) {
    if (pos + 9 < low.size() &&
        low[pos + 4] >= '0' && low[pos + 4] <= '9' &&
        low[pos + 5] >= '0' && low[pos + 5] <= '9' &&
        low[pos + 6] >= '0' && low[pos + 6] <= '9' &&
        low[pos + 7] >= '0' && low[pos + 7] <= '9' &&
        low[pos + 8] == '_') {
      size_t end = pos + 9;
      while (end < low.size() &&
             ((low[end] >= 'a' && low[end] <= 'z') || (low[end] >= '0' && low[end] <= '9'))) {
        ++end;
      }
      if (end > pos + 9) {
        outStem = low.substr(pos, end - pos);
        outShort = low.substr(pos + 9, end - (pos + 9));
        return true;
      }
    }
    pos += 4;
  }
  // 2. CharacterFromObjectName fallback (e.g. "S_actor_yvonne_..." or "Entity_yvonne")
  auto code = EiemRigProfile::NormalizeKey(RuntimeGameBones::CharacterFromObjectName(raw));
  if (!code.empty()) {
    outShort = EiemRigProfile::ShortCharacter(code);
    if (auto sIt = discoveredShortToStem.find(outShort); sIt != discoveredShortToStem.end())
      outStem = sIt->second;
    else
      outStem = code;
    return !outShort.empty();
  }
  return false;
}

bool ExtractCharacterFromGameObject(void* rootGo, void* animator,
                                    std::string& outStem, std::string& outShort,
                                    std::string& outTag, bool allowUi = false) noexcept {
  outStem.clear();
  outShort.clear();
  outTag.clear();
  if (!Alive(rootGo) || !RuntimeShapes::api.name) return false;
  auto tryName = [&](void* obj) -> bool {
    if (!Alive(obj)) return false;
    try {
      const auto nm = String(Call(RuntimeShapes::api.name, obj));
      const auto low = EiemRigProfile::NormalizeKey(nm);
      if (!allowUi && low.find("_uimodel") != std::string::npos) return false;
      if (ExtractCharacterTokenFromText(nm, outStem, outShort)) {
        outTag = nm;
        return true;
      }
    } catch (...) {}
    return false;
  };
  if (tryName(rootGo)) return true;
  if (Alive(animator) && FullResourceReload::api.componentGo) {
    try {
      void* animGo = Call(FullResourceReload::api.componentGo, animator);
      if (Alive(animGo) && animGo != rootGo && tryName(animGo)) return true;
    } catch (...) {}
  }
  if (FullResourceReload::api.goTransform && FullResourceReload::api.parent) {
    try {
      void* tr = Call(FullResourceReload::api.goTransform, rootGo);
      for (int hop = 0; hop < 2 && Alive(tr); ++hop) {
        tr = Call(FullResourceReload::api.parent, tr);
        if (Alive(tr) && tryName(tr)) return true;
      }
    } catch (...) {}
  }
  return false;
}

void CacheActorSkinsOnce(CachedSceneActor& entry, void* rootGo) noexcept {
  entry.skins.clear();
  entry.skinsScanned = true;
  entry.skinsOwnerRevision = FullResourceReload::ownerRevision;
  entry.skinsControlRevision = RuntimeControls::revision;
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
      entry.skins.push_back({Ref::Make(r, true), Alive(rgo) ? Ref::Make(rgo, true) : Ref{}});
    }
  } catch (...) {}
}

bool IsActorVisible(CachedSceneActor& actor) noexcept {
  auto rootGo = actor.root.Get();
  if (!Alive(rootGo) || !IsGameObjectActive(rootGo)) return false;
  if (!actor.skinsScanned) {
    CacheActorSkinsOnce(actor, rootGo);
  }
  bool anyAlive=false;
  auto anyVisible=[&](){
    for (const auto& sk : actor.skins) {
      auto ren = sk.renderer.Get();
      if (!Alive(ren)) continue;
      anyAlive=true;
      auto rgo = sk.go.Get();
      if (rgo && !IsGameObjectActive(rgo)) continue;
      if (RuntimeShapes::ActualEnabled(ren)) return true;
    }
    return false;
  };
  if(anyVisible())return true;
  // A part swap can leave the old disabled renderers alive alongside new ones.
  if((!anyAlive&&!actor.skins.empty())||actor.skinsOwnerRevision!=FullResourceReload::ownerRevision||
     actor.skinsControlRevision!=RuntimeControls::revision){
    CacheActorSkinsOnce(actor,rootGo);
    return anyVisible();
  }
  return false;
}

// Event-driven registry reconciliation: executes ONLY when FullResourceReload::ownerRevision,
// RuntimeStory::ActorRevision(), or squadSigRevision changes. Existing live entries are reused
// without re-running GetComponentsInChildren, keeping steady-state per-frame cost at O(1).
void RefreshActorRegistry(bool force) noexcept {
  if (!RuntimeShapes::managedAlive) return;
  const uint64_t curOwnerRev = FullResourceReload::ownerRevision;
  const uint64_t curStoryRev = RuntimeStory::ActorRevision();
  const uint64_t curSquadRev = squadSigRevision;
  if (!force && actorRegistryOwnerRev == curOwnerRev &&
      actorRegistryStoryRev == curStoryRev &&
      actorRegistrySquadRev == curSquadRev) {
    return;
  }
  actorRegistryOwnerRev = curOwnerRev;
  actorRegistryStoryRev = curStoryRev;
  actorRegistrySquadRev = curSquadRev;

  std::set<void*> uiRootSet;
  for (const auto& [k, ui] : FullResourceReload::liveUIModels) {
    if (auto r = ui.root.Get(); Alive(r)) uiRootSet.insert(r);
  }
  auto isUnderUiRoot = [&](void* go) -> bool {
    if (uiRootSet.empty()) return false;
    if (uiRootSet.count(go)) return true;
    if (FullResourceReload::api.isChild && FullResourceReload::api.goTransform) {
      for (void* ur : uiRootSet) {
        try { if (FullResourceReload::RootContains(ur, go)) return true; } catch (...) {}
      }
    }
    return false;
  };
  auto resolvePrimaryAnimator = [&](void* rootGo, void* knownAnim,
                                    const std::vector<CachedSkinEntry>& skins) noexcept -> void* {
    if (Alive(knownAnim)) return knownAnim;
    // Match the exact Animator owning this model's SkinnedMeshRenderers (same invariant as RuntimeGameBones / BindDisplayForSlot).
    for (const auto& sk : skins) {
      if (auto ren = sk.renderer.Get(); Alive(ren)) {
        try {
          if (auto anim = RuntimeGameBones::SkinAnimator(ren); Alive(anim)) return anim;
        } catch (...) {}
      }
    }
    if (!Alive(rootGo) || !FullResourceReload::api.components || !RuntimeGameBones::api.animatorType.Get())
      return nullptr;
    try {
      unsigned char inactive = 1;
      void* args[] = {RuntimeGameBones::api.animatorType.Get(), &inactive};
      auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
      auto items = FullResourceReload::ReferenceArray(arr.Get());
      if (!items.empty() && Alive(items.front())) return items.front();
    } catch (...) {}
    return nullptr;
  };

  std::set<void*> aliveNow;
  auto registerRoot = [&](void* rootGo, const std::string& rawPath, void* knownAnim,
                          ActorDomain domain, bool fromSquad) {
    if (!Alive(rootGo) || IsSpawnedOrRetiredRoot(rootGo)) return;
    if (domain != ActorDomain::UI && isUnderUiRoot(rootGo)) return;
    if (!aliveNow.insert(rootGo).second) return;

    // Fast path: already registered and still alive -> update metadata only, zero GetComponentsInChildren!
    if (auto existing = actorRegistry.find(rootGo);
        existing != actorRegistry.end() && existing->second.root.Get() == rootGo &&
        Alive(existing->second.animator.Get())) {
      existing->second.domain = domain;
      existing->second.fromSquad = fromSquad;
      if (existing->second.skins.empty()) CacheActorSkinsOnce(existing->second, rootGo);
      return;
    }

    std::string norm;
    std::string stem;
    std::string shortCode;
    if (domain == ActorDomain::Story) {
      std::string tag;
      if (!ExtractCharacterFromGameObject(rootGo, knownAnim, stem, shortCode, tag, false)) return;
      norm = "story:" + tag;
    } else if (domain == ActorDomain::NPC) {
      std::string tag;
      if (!ExtractCharacterFromGameObject(rootGo, knownAnim, stem, shortCode, tag, false)) return;
      norm = "helper:" + tag;
    } else if (domain == ActorDomain::UI) {
      norm = FullResourceReload::NormalizeAssetPath(rawPath);
      if (!ExtractCharacterTokenFromText(norm, stem, shortCode)) {
        auto code = EiemRigProfile::NormalizeKey(RuntimeGameBones::PreviewFace::CharacterName(norm));
        if (code.empty()) code = EiemRigProfile::NormalizeKey(EiemCharacterMods::Character(norm));
        if (!code.empty()) {
          shortCode = EiemRigProfile::ShortCharacter(code);
          stem = code;
        } else {
          std::string tag;
          if (!ExtractCharacterFromGameObject(rootGo, knownAnim, stem, shortCode, tag, true)) return;
        }
      }
    } else {
      norm = FullResourceReload::NormalizeAssetPath(rawPath);
      if (norm.find("/uimodels/") != std::string::npos) return;
      const bool isChar = norm.find("/actors/postmodels/characters/") != std::string::npos;
      const bool isNpc = norm.find("/actors/postmodels/npc/") != std::string::npos;
      const bool isActor = norm.find("/entity/actor/") != std::string::npos ||
                           norm.find("/actors/") != std::string::npos;
      if (!isChar && !isNpc && !isActor) return;
      if (!ExtractCharacterTokenFromText(norm, stem, shortCode)) {
        const auto code = EiemRigProfile::NormalizeKey(EiemCharacterMods::Character(norm));
        if (code.empty()) return;
        shortCode = EiemRigProfile::ShortCharacter(code);
        stem = code;
      }
    }
    if (shortCode.empty()) return;
    if (stem.rfind("chr_", 0) != 0) {
      if (auto sIt = discoveredShortToStem.find(shortCode); sIt != discoveredShortToStem.end())
        stem = sIt->second;
    }

    CachedSceneActor entry;
    entry.root = Ref::Make(rootGo, true);
    entry.path = std::move(norm);
    entry.stem = std::move(stem);
    entry.shortCode = std::move(shortCode);
    entry.domain = domain;
    entry.fromSquad = fromSquad;
    CacheActorSkinsOnce(entry, rootGo);
    void* anim = resolvePrimaryAnimator(rootGo, knownAnim, entry.skins);
    if (!Alive(anim)) return;
    entry.animator = Ref::Make(anim, true);
    if (auto anchorTr = ResolveLiveAnchorTransform(rootGo, anim); Alive(anchorTr)) {
      entry.anchorTransform = Ref::Make(anchorTr, true);
    }
    actorRegistry[rootGo] = std::move(entry);
  };

  // Register UI preview models first (authoritative for UI roots), then Squad / World / NPC / Story.
  for (const auto& [k, ui] : FullResourceReload::liveUIModels)
    registerRoot(ui.root.Get(), ui.path, nullptr, ActorDomain::UI, false);
  for (const auto& sq : cachedSquad)
    registerRoot(sq.root.Get(), sq.path, sq.animator.Get(), ActorDomain::World, true);
  for (const auto& [k, live] : FullResourceReload::liveParts)
    registerRoot(live.root.Get(), live.path, nullptr, ActorDomain::World, false);
  for (const auto& [k, cl] : FullResourceReload::liveControlledClones)
    registerRoot(cl.root.Get(), cl.path, nullptr, ActorDomain::World, false);
  for (const auto& [k, mt] : FullResourceReload::liveMaterialClones)
    registerRoot(mt.root.Get(), mt.path, nullptr, ActorDomain::World, false);
  for (const auto& [k, hl] : FullResourceReload::liveHelperModels)
    registerRoot(hl.root.Get(), {}, nullptr, ActorDomain::NPC, false);
  if (FullResourceReload::api.componentGo) {
    std::vector<void*> storyAnims;
    RuntimeStory::CollectLiveStoryAnimators(storyAnims);
    for (void* anim : storyAnims) {
      if (!Alive(anim)) continue;
      void* rootGo = nullptr;
      try { rootGo = Call(FullResourceReload::api.componentGo, anim); } catch (...) {}
      registerRoot(rootGo, {}, anim, ActorDomain::Story, false);
    }
  }

  for (auto it = actorRegistry.begin(); it != actorRegistry.end();) {
    if (!aliveNow.count(it->first) || !Alive(it->second.root.Get()) || !Alive(it->second.animator.Get())) {
      it = actorRegistry.erase(it);
    } else {
      ++it;
    }
  }
  actorsByShortCode.clear();
  uiActorRoots.clear();
  for (const auto& [ptr, entry] : actorRegistry) {
    if (!entry.shortCode.empty()) actorsByShortCode[entry.shortCode].push_back(ptr);
    if (entry.domain == ActorDomain::UI) uiActorRoots.push_back(ptr);
  }
}

void ScoreAndAppendActor(CachedSceneActor& entry, bool hasCam,
                         const std::array<float, 3>& camPos, const std::array<float, 3>& camFwd,
                         std::vector<LiveSceneActor>& out) noexcept {
  auto rootGo = entry.root.Get();
  auto anim = entry.animator.Get();
  if (!Alive(rootGo) || !Alive(anim)) return;
  const bool isUi = (entry.domain == ActorDomain::UI);
  const bool vis = IsActorVisible(entry);
  if (!vis && isUi) return;  // Pooled hidden UI models are never active candidates.
  float score = vis ? 0.f : 10000.f;
  float dist = 0.f;
  if (!isUi && hasCam && api.getPos) {
    try {
      auto tr = entry.anchorTransform.Get();
      if (!Alive(tr)) {
        tr = ResolveLiveAnchorTransform(rootGo, anim);
        if (Alive(tr)) entry.anchorTransform = Ref::Make(tr, true);
      }
      if (Alive(tr)) {
        const auto pos = Scalar<std::array<float, 3>>(api.getPos, tr);
        if (!std::isfinite(pos[0]) || !std::isfinite(pos[1]) || !std::isfinite(pos[2])) return;
        const float dx = pos[0] - camPos[0], dy = pos[1] - camPos[1], dz = pos[2] - camPos[2];
        dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float inv = dist > 1e-4f ? (1.f / dist) : 0.f;
        const float align = (dx * camFwd[0] + dy * camFwd[1] + dz * camFwd[2]) * inv;
        score += dist - 4.0f * (std::max)(0.f, align);
      }
    } catch (...) {}
  }
  if (!vis && !isUi && hasCam && dist > 20.f) return;
  if (entry.fromSquad && vis) score -= 2.5f;
  if (isUi && vis) score += 200.f;  // Prefer live World/Story as primary anchor when both World + UI exist; UI mirrors smoothly!
  out.push_back({rootGo, anim, entry.path, entry.stem, entry.shortCode,
                 score, dist, vis, entry.fromSquad, entry.domain == ActorDomain::Story, isUi});
}

void CollectLiveSceneActors(std::vector<LiveSceneActor>& out,
                            const std::set<void*>& excludedRoots = {},
                            bool includeUi = false) noexcept {
  out.clear();
  if (!RuntimeShapes::managedAlive) return;
  RefreshActorRegistry();

  bool hasCam = false;
  std::array<float, 3> camPos{0.f, 0.f, 0.f};
  std::array<float, 3> camFwd{0.f, 0.f, 1.f};
  if (api.getMainCamera && api.getPos && api.getRot && RuntimeGameBones::api.componentTransform) {
    try {
      if (auto cam = Call(api.getMainCamera, nullptr); Alive(cam)) {
        if (auto camTr = Call(RuntimeGameBones::api.componentTransform, cam); Alive(camTr)) {
          camPos = Scalar<std::array<float, 3>>(api.getPos, camTr);
          const auto camRot = EiemContactIk::QuatNormalize(Scalar<std::array<float, 4>>(api.getRot, camTr));
          camFwd = EiemContactIk::QuatRotate(camRot, {0.f, 0.f, 1.f});
          hasCam = true;
        }
      }
    } catch (...) {}
  }

  for (auto& [ptr, entry] : actorRegistry) {
    if (excludedRoots.count(ptr)) continue;
    if (!includeUi && entry.domain == ActorDomain::UI) continue;
    ScoreAndAppendActor(entry, hasCam, camPos, camFwd, out);
  }
  std::sort(out.begin(), out.end(), [](const LiveSceneActor& a, const LiveSceneActor& b) {
    return a.score < b.score;
  });
}

// O(1) shortCode lookup against event-driven actorRegistry (ZERO scene scan, ZERO GetComponentsInChildren!).
void FindMatchingSceneActors(const std::string& rawCharId, const std::set<void*>& excludedRoots,
                             bool includeUi, std::vector<LiveSceneActor>& out) noexcept {
  out.clear();
  if (!RuntimeShapes::managedAlive) return;
  const auto wantKey = EiemRigProfile::NormalizeKey(rawCharId);
  const auto wantShort = EiemRigProfile::ShortCharacter(wantKey);
  if (wantShort.empty()) return;
  RefreshActorRegistry();
  auto idxIt = actorsByShortCode.find(wantShort);
  if (idxIt == actorsByShortCode.end() || idxIt->second.empty()) return;

  bool hasCam = false;
  std::array<float, 3> camPos{0.f, 0.f, 0.f};
  std::array<float, 3> camFwd{0.f, 0.f, 1.f};
  if (api.getMainCamera && api.getPos && api.getRot && RuntimeGameBones::api.componentTransform) {
    try {
      if (auto cam = Call(api.getMainCamera, nullptr); Alive(cam)) {
        if (auto camTr = Call(RuntimeGameBones::api.componentTransform, cam); Alive(camTr)) {
          camPos = Scalar<std::array<float, 3>>(api.getPos, camTr);
          const auto camRot = EiemContactIk::QuatNormalize(Scalar<std::array<float, 4>>(api.getRot, camTr));
          camFwd = EiemContactIk::QuatRotate(camRot, {0.f, 0.f, 1.f});
          hasCam = true;
        }
      }
    } catch (...) {}
  }

  for (void* rootPtr : idxIt->second) {
    if (excludedRoots.count(rootPtr)) continue;
    auto regIt = actorRegistry.find(rootPtr);
    if (regIt == actorRegistry.end()) continue;
    auto& entry = regIt->second;
    if (!includeUi && entry.domain == ActorDomain::UI) continue;
    const bool match = (entry.stem == wantKey || entry.shortCode == wantShort || entry.stem == wantShort ||
                        entry.shortCode == wantKey);
    if (!match) continue;
    ScoreAndAppendActor(entry, hasCam, camPos, camFwd, out);
  }
  // Keep only actively visible instances (never hijack disabled/off-screen pooled ghosts).
  out.erase(std::remove_if(out.begin(), out.end(), [](const LiveSceneActor& a) { return !a.visible; }), out.end());
  std::sort(out.begin(), out.end(), [](const LiveSceneActor& a, const LiveSceneActor& b) {
    return a.score < b.score;
  });
}

void CollectVisibleSceneLeadChoices(std::vector<std::string>& outSources) noexcept {
  outSources.clear();
  if (!RuntimeShapes::managedAlive) return;
  std::set<void*> claimedLiveRoots;
  for (const auto& [k, inst] : slots) {
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.active && !si.isSpawned) {
        if (auto r = si.root.Get()) claimedLiveRoots.insert(r);
      }
    });
  }
  std::vector<LiveSceneActor> actors;
  CollectLiveSceneActors(actors, claimedLiveRoots, true);
  std::set<std::string> seenShort;
  for (const auto& a : actors) {
    if (!a.visible || a.shortCode.empty()) continue;
    if (!seenShort.insert(a.shortCode).second) continue;
    const std::string key = !a.stem.empty() ? a.stem : a.shortCode;
    outSources.push_back("game:" + key);
  }
}

void RefreshSquadAndDiscovery() noexcept {
  const int curFrame = RuntimeShapes::lastFrame;
  const bool revChanged = lastSquadOwnerRev != FullResourceReload::ownerRevision ||
                          lastSquadGraphRev != RuntimeControls::revision;
  const bool panelOpen = RuntimeControls::panel.open.load(std::memory_order_relaxed);
  if (!revChanged) {
    if (!cachedSquad.empty() && !panelOpen) return;
    if ((curFrame - lastSquadRefreshFrame) < 60) return;
  }
  lastSquadRefreshFrame = curFrame;
  lastSquadOwnerRev = FullResourceReload::ownerRevision;
  lastSquadGraphRev = RuntimeControls::revision;

  std::vector<std::pair<int, std::string>> prevSquadSig;
  prevSquadSig.reserve(cachedSquad.size());
  for (const auto& sq : cachedSquad) prevSquadSig.emplace_back(sq.slotIndex, sq.code);
  const size_t prevDiscoveredCount = discoveredGamePrefabs.size();

  cachedSquad.clear();
  std::set<void*> seenRoots;
  // Never treat our own spawned (or retiring) stage stand-ins as native squad members.
  for (const auto& [k, inst] : slots) {
    if (inst.isSpawned) {
      if (auto r = inst.root.Get()) seenRoots.insert(r);
    }
  }
  for (const auto& [ptr, ref] : retiredSpawnedRoots) {
    if (ref.Get() == ptr) seenRoots.insert(ptr);
  }

  auto isGameObjectActive = [](void* go) noexcept -> bool {
    if (!Alive(go)) return false;
    if (!RuntimeShapes::api.activeInHierarchy) return true;
    try { return Scalar<unsigned char>(RuntimeShapes::api.activeInHierarchy, go) != 0; }
    catch (...) { return true; }
  };

  auto appendEntity = [&](void* entity, int slotIdx) {
    if (!entity || !FullResourceReload::api.modelCom || !FullResourceReload::api.getModel) return;
    if (FullResourceReload::api.released && Scalar<unsigned char>(FullResourceReload::api.released, entity)) return;
    auto modelCom = Call(FullResourceReload::api.modelCom, entity);
    if (!Alive(modelCom)) return;
    auto go = Call(FullResourceReload::api.getModel, modelCom);
    if (!Alive(go) || !seenRoots.insert(go).second) return;
    std::string path;
    if (FullResourceReload::api.getPath) {
      if (auto s = Call(FullResourceReload::api.getPath, modelCom))
        path = FullResourceReload::NormalizeAssetPath(String(s));
    }
    void* animator = nullptr;
    if (FullResourceReload::api.animationCom && FullResourceReload::api.animationAnimator) {
      auto animCom = Call(FullResourceReload::api.animationCom, entity);
      if (Alive(animCom)) animator = Call(FullResourceReload::api.animationAnimator, animCom);
    }
    if (!Alive(animator) && FullResourceReload::api.components && RuntimeGameBones::api.animatorType.Get()) {
      unsigned char inactive = 1;
      void* args[] = {RuntimeGameBones::api.animatorType.Get(), &inactive};
      auto arr = Ref::Make(Call(FullResourceReload::api.components, go, args), false);
      auto items = FullResourceReload::ReferenceArray(arr.Get());
      if (!items.empty() && Alive(items.front())) animator = items.front();
    }
    if (!Alive(animator)) return;
    std::string code = EiemCharacterMods::Character(path);
    if (code.empty() && RuntimeShapes::api.name)
      code = RuntimeGameBones::CharacterFromObjectName(String(Call(RuntimeShapes::api.name, go)));
    const bool vis = IsGameObjectActive(go) && HasVisibleSkinRenderer(go);
    cachedSquad.push_back({slotIdx, code, path, Ref::Make(go, true), Ref::Make(animator, true), vis});
    if (!code.empty() && !path.empty() && path.size() > 7 && path.compare(path.size() - 7, 7, ".prefab") == 0) {
      RecordDiscoveredGamePrefab({}, path);
    }
  };

  // Path 1: Query SquadManager.GetMemberBySlot(0..3) when GameWorld is active in-world.
  if (api.getMemberBySlot && FullResourceReload::api.world.field) {
    try {
      auto world = FullResourceReload::ReadManager(FullResourceReload::api.world);
      void* squadMgr = nullptr;
      if (world && api.squadManagerField) squadMgr = ReadFieldPtr(world, api.squadManagerField);
      else if (world && api.getSquadManager) squadMgr = Call(api.getSquadManager, world);
      if (squadMgr) {
        for (int slotIdx = 0; slotIdx < 4; ++slotIdx) {
          void* args[] = {&slotIdx};
          auto member = Call(api.getMemberBySlot, squadMgr, args);
          if (!member) continue;
          void* entity = api.squadMemberEntity ? ReadFieldPtr(member, api.squadMemberEntity) : member;
          appendEntity(entity, slotIdx);
        }
      }
    } catch (...) {
      // Title screen / loading transitions have no live GameWorld yet; fall back cleanly.
    }
  }

  // Path 2: Update-proof fallback via live active playable characters in liveParts / liveControlledClones,
  // prioritizing visibly rendered actors nearest to Camera.main (so pooled/off-map ghosts never steal squad:0!).
  if (cachedSquad.empty()) {
    bool hasCam = false;
    std::array<float, 3> camPos{0.f, 0.f, 0.f};
    std::array<float, 3> camFwd{0.f, 0.f, 1.f};
    if (api.getMainCamera && api.getPos && api.getRot && RuntimeGameBones::api.componentTransform) {
      try {
        if (auto cam = Call(api.getMainCamera, nullptr); Alive(cam)) {
          if (auto camTr = Call(RuntimeGameBones::api.componentTransform, cam); Alive(camTr)) {
            camPos = Scalar<std::array<float, 3>>(api.getPos, camTr);
            const auto camRot = EiemContactIk::QuatNormalize(Scalar<std::array<float, 4>>(api.getRot, camTr));
            camFwd = EiemContactIk::QuatRotate(camRot, {0.f, 0.f, 1.f});
            hasCam = true;
          }
        }
      } catch (...) {}
    }
    struct FallbackCand {
      float score = 0.f;
      std::string code;
      std::string path;
      void* root = nullptr;
      void* anim = nullptr;
    };
    std::vector<FallbackCand> cands;
    auto collectCandidate = [&](void* rootGo, const std::string& rawPath) {
      if (!Alive(rootGo) || !isGameObjectActive(rootGo)) return;
      const auto normPath = FullResourceReload::NormalizeAssetPath(rawPath);
      if (normPath.find("/actors/postmodels/characters/chr_") == std::string::npos) return;
      if (!seenRoots.insert(rootGo).second) return;
      const auto code = EiemCharacterMods::Character(normPath);
      if (code.empty()) return;
      void* animator = nullptr;
      if (FullResourceReload::api.components && RuntimeGameBones::api.animatorType.Get()) {
        try {
          unsigned char inactive = 1;
          void* args[] = {RuntimeGameBones::api.animatorType.Get(), &inactive};
          auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
          auto items = FullResourceReload::ReferenceArray(arr.Get());
          if (!items.empty() && Alive(items.front())) animator = items.front();
        } catch (...) {}
      }
      if (!Alive(animator)) return;
      const bool vis = HasVisibleSkinRenderer(rootGo);
      float score = vis ? 0.f : 10000.f;
      if (hasCam && api.getPos) {
        try {
          if (auto tr = ResolveLiveAnchorTransform(rootGo, animator); Alive(tr)) {
            const auto pos = Scalar<std::array<float, 3>>(api.getPos, tr);
            if (std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2])) {
              const float dx = pos[0] - camPos[0], dy = pos[1] - camPos[1], dz = pos[2] - camPos[2];
              const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
              const float inv = dist > 1e-4f ? (1.f / dist) : 0.f;
              const float align = (dx * camFwd[0] + dy * camFwd[1] + dz * camFwd[2]) * inv;
              score += dist - 4.0f * (std::max)(0.f, align);
            }
          }
        } catch (...) {}
      }
      cands.push_back({score, code, normPath, rootGo, animator});
    };
    for (const auto& [partPtr, live] : FullResourceReload::liveParts)
      collectCandidate(live.root.Get(), live.path);
    for (const auto& [k, cl] : FullResourceReload::liveControlledClones)
      collectCandidate(cl.root.Get(), cl.path);
    std::sort(cands.begin(), cands.end(), [](const FallbackCand& a, const FallbackCand& b) {
      return a.score < b.score;
    });
    for (size_t i = 0; i < cands.size() && i < 4; ++i) {
      try {
        const bool vis = IsGameObjectActive(cands[i].root) && HasVisibleSkinRenderer(cands[i].root);
        cachedSquad.push_back({int(i), cands[i].code, cands[i].path,
                               Ref::Make(cands[i].root, true), Ref::Make(cands[i].anim, true), vis});
      } catch (...) {}
    }
  }

  // Discover operators from Beyond.Cfg.Tables.characterTable (all game postmodels!),
  // live sessions, installed EFF Mods, and declared slot defaults.
  DiscoverTableOperators();

  const bool ownerRevChanged = (discoveryOwnerRevision != FullResourceReload::ownerRevision);
  const bool graphRevChanged = (discoveryGraphRevision != RuntimeControls::revision);
  if (ownerRevChanged || graphRevChanged) {
    discoveryOwnerRevision = FullResourceReload::ownerRevision;
    discoveryGraphRevision = RuntimeControls::revision;
    auto rememberPath = [&](const std::string& path) {
      if (path.size() <= 7) return;
      auto low = FullResourceReload::NormalizeAssetPath(path);
      if (low.compare(low.size() - 7, 7, ".prefab") == 0) {
        auto code = EiemCharacterMods::Character(low);
        if (code.empty()) code = RuntimeGameBones::PreviewFace::CharacterName(low);
        if (!code.empty()) RecordDiscoveredGamePrefab({}, low);
      } else {
        auto code = EiemCharacterMods::Character(low);
        if (!code.empty()) ProbeShortCodeToStem(code);
      }
    };
    if (ownerRevChanged) {
      for (const auto& [k, live] : FullResourceReload::liveParts) rememberPath(live.path);
      for (const auto& [k, ui] : FullResourceReload::liveUIModels) rememberPath(ui.path);
      for (const auto& [k, cl] : FullResourceReload::liveControlledClones) rememberPath(cl.path);
      for (const auto& [k, mt] : FullResourceReload::liveMaterialClones) rememberPath(mt.path);
    }
    if (graphRevChanged) {
      if (RuntimeControls::characterGroups) {
        for (const auto& [charCode, group] : *RuntimeControls::characterGroups) {
          if (!EiemCharacterMods::IsSpecialGroup(charCode))
            ProbeShortCodeToStem(charCode);
        }
      }
      if (RuntimeControls::controlGraph) {
        for (const auto& pkg : *RuntimeControls::controlGraph) {
          for (const auto& [id, rule] : pkg.targetIndex) rememberPath(id.path);
          if (pkg.program) {
            for (const auto& [slotId, slot] : pkg.program->actorSlots) {
              for (const auto& [code, path] : slot.gamePrefabs)
                RecordDiscoveredGamePrefab(code, path);
              if (slot.defaultSource.rfind("game:", 0) == 0) {
                const auto defChar = slot.defaultSource.substr(5);
                ProbeAndRegisterCharacterStem(defChar);
                ProbeShortCodeToStem(defChar);
              }
            }
          }
        }
      }
    }
    static size_t lastLoggedDiscoveredCount = SIZE_MAX;
    if (discoveredGamePrefabs.size() != lastLoggedDiscoveredCount) {
      lastLoggedDiscoveredCount = discoveredGamePrefabs.size();
      Log("[STAGE-GAME-CATALOG] discoveredOperators=%zu", discoveredGamePrefabs.size());
    }
  }
  // Refresh visible scene actor set (squadmates + UI previews + NPCs + EntityRenderHelper + story actors)
  // using zero-allocation event-driven actorRegistry so the panel dropdown highlights [在场] actors!
  bool squadListChanged = (prevSquadSig.size() != cachedSquad.size());
  if (!squadListChanged) {
    for (size_t i = 0; i < cachedSquad.size(); ++i) {
      if (prevSquadSig[i].first != cachedSquad[i].slotIndex ||
          prevSquadSig[i].second != cachedSquad[i].code) {
        squadListChanged = true;
        break;
      }
    }
  }
  if (squadListChanged) ++squadSigRevision;
  RefreshActorRegistry();

  std::set<std::string> nextVisibleStems;
  std::set<std::string> nextVisibleShorts;
  std::vector<std::string> nextVisibleOrdered;
  {
    std::vector<LiveSceneActor> sceneActors;
    CollectLiveSceneActors(sceneActors, {}, true);
    std::set<std::string> seenShort;
    for (const auto& a : sceneActors) {
      if (!a.visible || a.shortCode.empty()) continue;
      if (!a.stem.empty()) nextVisibleStems.insert(a.stem);
      nextVisibleShorts.insert(a.shortCode);
      if (seenShort.insert(a.shortCode).second)
        nextVisibleOrdered.push_back("game:" + (!a.stem.empty() ? a.stem : a.shortCode));
    }
  }
  const bool visibleSceneChanged = (nextVisibleShorts != visibleSceneShortCodes);
  if (visibleSceneChanged) {
    visibleSceneStems = std::move(nextVisibleStems);
    visibleSceneShortCodes = std::move(nextVisibleShorts);
    visibleSceneOrdered = std::move(nextVisibleOrdered);
    std::string summary;
    for (size_t i = 0; i < visibleSceneOrdered.size() && i < 12; ++i) {
      if (!summary.empty()) summary += ",";
      summary += visibleSceneOrdered[i].size() > 5 ? visibleSceneOrdered[i].substr(5) : visibleSceneOrdered[i];
    }
    Log("[STAGE-SCENE-ACTORS] squad=%zu visible=%zu actors=%s",
        cachedSquad.size(), visibleSceneOrdered.size(), summary.empty() ? "(none)" : summary.c_str());
  } else {
    visibleSceneStems = std::move(nextVisibleStems);
    visibleSceneOrdered = std::move(nextVisibleOrdered);
  }
  const bool squadChanged = squadListChanged ||
                            (prevDiscoveredCount != discoveredGamePrefabs.size()) ||
                            visibleSceneChanged || revChanged;
  if (squadChanged) ++choicesRevision;
}

std::string ResolveGamePrefabPath(const EiemControlProgram::Program::ActorSlot& slot,
                                  const std::string& rawCharId) noexcept {
  if (rawCharId.rfind("assets/", 0) == 0 && rawCharId.size() > 7 &&
      rawCharId.compare(rawCharId.size() - 7, 7, ".prefab") == 0) {
    return rawCharId;
  }
  const auto key = EiemRigProfile::NormalizeKey(rawCharId);
  const auto shortKey = EiemRigProfile::ShortCharacter(key);
  if (auto it = slot.gamePrefabs.find(key); it != slot.gamePrefabs.end()) return it->second;
  if (auto it = slot.gamePrefabs.find(shortKey); it != slot.gamePrefabs.end()) return it->second;
  if (auto it = discoveredGamePrefabs.find(key); it != discoveredGamePrefabs.end()) return it->second;
  if (auto sIt = discoveredShortToStem.find(shortKey); sIt != discoveredShortToStem.end()) {
    if (auto it = discoveredGamePrefabs.find(sIt->second); it != discoveredGamePrefabs.end()) return it->second;
  }
  if (auto it = discoveredGamePrefabs.find(shortKey); it != discoveredGamePrefabs.end()) return it->second;
  // Probe native ResourceManager.CheckExists for full chr_DDDD_name stems OR short codenames!
  ProbeAndRegisterCharacterStem(key);
  if (auto it = discoveredGamePrefabs.find(key); it != discoveredGamePrefabs.end()) return it->second;
  ProbeShortCodeToStem(shortKey);
  if (auto sIt = discoveredShortToStem.find(shortKey); sIt != discoveredShortToStem.end()) {
    if (auto it = discoveredGamePrefabs.find(sIt->second); it != discoveredGamePrefabs.end()) return it->second;
  }
  const std::string candidates[] = {
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + key + "_postmodel.prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + key + ".prefab",
      "assets/beyond/dynamicassets/gameplay/prefabs/uimodels/" + key + "_uimodel.prefab",
      "assets/beyond/dynamicassets/gameplay/prefabs/uimodels/" + key + ".prefab",
  };
  for (const auto& path : candidates) {
    if (CheckGameResourceExists(path)) {
      RecordDiscoveredGamePrefab(key, path);
      return path;
    }
  }
  return {};
}

void BindDisplayForSlot(SlotInstance& inst, void* rootGo, void* animator) {
  if (inst.display && inst.boundRootPtr == rootGo && Alive(inst.animator.Get()) && inst.display->Current()) return;
  inst.ReleaseDisplay();
  if (!Alive(rootGo) || !Alive(animator) || !RuntimeGameBones::DisplayPose::enabled) return;
  if (!FullResourceReload::api.components || !RuntimeGameBones::api.skinType.Get() ||
      !RuntimeGameBones::api.componentTransform) return;
  // Yield any single-character RuntimeGameBones DisplayPose on this actor cleanly so Stage takes over
  // without palette conflict or spawning a duplicate clone.
  RuntimeGameBones::ReleaseDisplayForAnimator(animator);
  unsigned char inactive = 1;
  void* args[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
  auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
  std::vector<void*> renderers;
  for (auto r : FullResourceReload::ReferenceArray(arr.Get())) {
    if (!Alive(r)) continue;
    auto bound = RuntimeShapes::bound.find(r);
    if (bound != RuntimeShapes::bound.end() && bound->second.animationCompanion) continue;
    if (RuntimeGameBones::SkinAnimator(r) != animator) continue;
    // Skip renderers already claimed by another DisplayPose binding.
    if (RuntimeGameBones::DisplayPose::installed.count(r)) continue;
    renderers.push_back(r);
  }
  if (renderers.empty()) return;
  auto animRoot = Call(RuntimeGameBones::api.componentTransform, animator);
  if (!Alive(animRoot)) return;
  auto binding = std::make_unique<RuntimeGameBones::DisplayPose::Binding>();
  binding->Prepare(animator, animRoot, renderers, RuntimeGameBones::ReadPose);
  binding->Publish();
  if (RuntimeGameBones::api.updateWhenOffscreen && RuntimeGameBones::api.setUpdateWhenOffscreen) {
    unsigned char on = 1;
    void* onArgs[] = {&on};
    for (const auto& [r, pal] : binding->palettes) {
      if (!Alive(r)) continue;
      try {
        const bool orig = Scalar<unsigned char>(RuntimeGameBones::api.updateWhenOffscreen, r) != 0;
        inst.offscreenRenderers.emplace_back(Ref::Make(r, true), orig);
        if (!orig) Call(RuntimeGameBones::api.setUpdateWhenOffscreen, r, onArgs);
      } catch (...) {}
    }
  }
  CollectDisplayBoneIndex(animRoot, *binding, inst);
  const size_t skinCount = binding->palettes.size();
  inst.display = std::move(binding);
  inst.ownAnimRoot = Ref::Make(animRoot, true);
  inst.boundRootPtr = rootGo;
  inst.boundAnimatorPtr = animator;
  liveOwnedAnimators.insert_or_assign(animator,inst.animator);
  const bool storyActive = RuntimeControls::storyOwnsAnimation;
  if (!storyActive) {
    RuntimeGameBones::NativeSpecialIdle::ForceStopForAnimator(rootGo, animator);
    RuntimeGameBones::PreviewAnimationEffects::ClearEffectsForRoot(rootGo);
  }
  Log("[STAGE-DISPLAY-BIND] root=%p skins=%zu bones=%zu exact=%zu",
      rootGo, skinCount, inst.leafBones.size(), inst.exactBones.size());
}

int ReadGameObjectLayer(void* go) noexcept {
  if (!Alive(go) || !api.getLayer) return -1;
  try {
    const int layer = Scalar<int>(api.getLayer, go);
    return (layer >= 0 && layer < 32) ? layer : -1;
  } catch (...) {
    return -1;
  }
}

void CacheSpawnedRenderObjects(SlotInstance& inst, void* rootGo) noexcept {
  inst.layerObjects.clear();
  inst.renderLayerRenderers.clear();
  inst.appliedLayer = -1;
  inst.appliedRenderingMask = 0;
  inst.appliedScale = {1.f, 1.f, 1.f};
  inst.scaleInitialized = false;
  if (!Alive(rootGo)) return;
  inst.appliedLayer = ReadGameObjectLayer(rootGo);
  if (FullResourceReload::api.goTransform && FullResourceReload::api.childCount &&
      FullResourceReload::api.getChild && FullResourceReload::api.componentGo) {
    try {
      void* rootTr = Call(FullResourceReload::api.goTransform, rootGo);
      if (Alive(rootTr)) {
        std::vector<void*> queue;
        queue.reserve(128);
        queue.push_back(rootTr);
        constexpr size_t kMaxNodes = 2048;
        for (size_t head = 0; head < queue.size() && head < kMaxNodes; ++head) {
          void* tr = queue[head];
          if (!Alive(tr)) continue;
          if (void* go = Call(FullResourceReload::api.componentGo, tr); Alive(go))
            inst.layerObjects.push_back(Ref::Make(go, true));
          const int count = Scalar<int>(FullResourceReload::api.childCount, tr);
          for (int i = 0; i < count && queue.size() < kMaxNodes; ++i) {
            int idx = i;
            void* args[] = {&idx};
            if (void* child = Call(FullResourceReload::api.getChild, tr, args); Alive(child))
              queue.push_back(child);
          }
        }
      }
    } catch (...) {}
  }
  if (inst.layerObjects.empty()) inst.layerObjects.push_back(Ref::Make(rootGo, true));
  try {
    for (const auto& ren : FullResourceReload::Components(rootGo)) {
      if (Alive(ren.Get())) inst.renderLayerRenderers.push_back(Ref::Make(ren.Get(), true));
    }
  } catch (...) {}
}

void ResolveActorRenderContext(void* actorRoot, void* actorTr, int& outLayer, uint32_t& outRenderMask,
                               std::array<float, 3>& outScale) noexcept {
  outLayer = -1;
  outRenderMask = 0;
  outScale = {1.f, 1.f, 1.f};
  if (Alive(actorRoot)) {
    auto regIt = actorRegistry.find(actorRoot);
    if (regIt != actorRegistry.end()) {
      if (!regIt->second.skinsScanned) CacheActorSkinsOnce(regIt->second, actorRoot);
      void* fallbackSkin = nullptr;
      void* fallbackSkinGo = nullptr;
      for (const auto& sk : regIt->second.skins) {
        auto ren = sk.renderer.Get();
        if (!Alive(ren)) continue;
        auto rgo = sk.go.Get();
        if (!fallbackSkin) {
          fallbackSkin = ren;
          fallbackSkinGo = rgo;
        }
        if (rgo && !IsGameObjectActive(rgo)) continue;
        if (!RuntimeShapes::ActualEnabled(ren)) continue;
        if (outLayer < 0 && Alive(rgo)) outLayer = ReadGameObjectLayer(rgo);
        if (outRenderMask == 0 && api.getRenderingLayerMask) {
          try { outRenderMask = Scalar<uint32_t>(api.getRenderingLayerMask, ren); } catch (...) {}
        }
        if (outLayer >= 0 && (outRenderMask != 0 || !api.getRenderingLayerMask)) break;
      }
      if (outLayer < 0 && Alive(fallbackSkinGo)) outLayer = ReadGameObjectLayer(fallbackSkinGo);
      if (outRenderMask == 0 && Alive(fallbackSkin) && api.getRenderingLayerMask) {
        try { outRenderMask = Scalar<uint32_t>(api.getRenderingLayerMask, fallbackSkin); } catch (...) {}
      }
    }
    if (outLayer < 0) outLayer = ReadGameObjectLayer(actorRoot);
  }
  if (Alive(actorTr) && api.getLossyScale) {
    try {
      const auto sc = Scalar<std::array<float, 3>>(api.getLossyScale, actorTr);
      if (std::isfinite(sc[0]) && std::isfinite(sc[1]) && std::isfinite(sc[2]) &&
          sc[0] >= 0.05f && sc[0] <= 10.f && sc[1] >= 0.05f && sc[1] <= 10.f && sc[2] >= 0.05f && sc[2] <= 10.f) {
        outScale = sc;
      }
    } catch (...) {}
  }
}

void SyncSpawnedVisualContext(SlotInstance& inst, int targetLayer, uint32_t targetRenderMask,
                              const std::array<float, 3>& targetScale) noexcept {
  if (!inst.isSpawned) return;
  auto rootGo = inst.root.Get();
  if (!Alive(rootGo)) return;
  if (targetLayer >= 0 && targetLayer < 32 && api.setLayer && inst.appliedLayer != targetLayer) {
    if (inst.layerObjects.empty()) CacheSpawnedRenderObjects(inst, rootGo);
    size_t updated = 0;
    for (const auto& objRef : inst.layerObjects) {
      if (auto go = objRef.Get(); Alive(go)) {
        try {
          int lv = targetLayer;
          void* args[] = {&lv};
          Call(api.setLayer, go, args);
          ++updated;
        } catch (...) {}
      }
    }
    inst.appliedLayer = targetLayer;
    Log("[STAGE-LAYER-SYNC] root=%p layer=%d objs=%zu renderMask=0x%X",
        rootGo, targetLayer, updated, targetRenderMask);
  }
  if (targetRenderMask != 0 && api.setRenderingLayerMask && inst.appliedRenderingMask != targetRenderMask) {
    if (inst.renderLayerRenderers.empty()) {
      try {
        for (const auto& ren : FullResourceReload::Components(rootGo)) {
          if (Alive(ren.Get())) inst.renderLayerRenderers.push_back(Ref::Make(ren.Get(), true));
        }
      } catch (...) {}
    }
    for (const auto& rRef : inst.renderLayerRenderers) {
      if (auto ren = rRef.Get(); Alive(ren)) {
        try {
          uint32_t mask = targetRenderMask;
          void* args[] = {&mask};
          Call(api.setRenderingLayerMask, ren, args);
        } catch (...) {}
      }
    }
    inst.appliedRenderingMask = targetRenderMask;
  }
  if (api.setLocalScale && FullResourceReload::api.goTransform) {
    const float ds = std::abs(targetScale[0] - inst.appliedScale[0]) +
                     std::abs(targetScale[1] - inst.appliedScale[1]) +
                     std::abs(targetScale[2] - inst.appliedScale[2]);
    if (!inst.scaleInitialized || ds > 1e-3f) {
      try {
        if (auto rootTr = Call(FullResourceReload::api.goTransform, rootGo); Alive(rootTr)) {
          WriteVec3(api.setLocalScale, rootTr, targetScale);
          inst.appliedScale = targetScale;
          inst.scaleInitialized = true;
        }
      } catch (...) {}
    }
  }
}

SlotInstance* PickActiveLeadInstance(SlotInstance& leadSlot) noexcept {
  // Prefer an active UI preview instance (primary or mirror) whenever the player is viewing
  // that operator in a UI showcase, so companions immediately render in the UI showcase too!
  if (!leadSlot.isSpawned && leadSlot.isUiActor && leadSlot.active && Alive(leadSlot.root.Get()))
    return &leadSlot;
  for (auto& [ptr, m] : leadSlot.mirrorInstances) {
    if (m && !m->isSpawned && m->isUiActor && m->active && Alive(m->root.Get()))
      return m.get();
  }
  if (!leadSlot.isSpawned && leadSlot.active && Alive(leadSlot.root.Get()))
    return &leadSlot;
  return nullptr;
}

void EnsureAuthorPrefabSpawned(const Package& pkg,
                               const EiemControlProgram::Program::ActorPrefab& prefab,
                               SlotInstance& inst,
                               int& clonesThisFrame) noexcept {
  auto generation = DemandLoadingProbe::CurrentInstalledGeneration();
  const auto serial = generation ? generation->serial : 0;
  if (generation && inst.authorSpawn && inst.authorSpawn->prefabId == prefab.id &&
      inst.authorSpawn->generation != serial) {
    try {
      if (ResolveAuthorPrefabSource(*generation, pkg.id, prefab) == inst.authorSpawn->source)
        inst.authorSpawn->generation = serial;
    } catch (const std::exception&) {}
  }
  if (!inst.authorSpawn || inst.authorSpawn->generation != serial ||
      inst.authorSpawn->prefabId != prefab.id ||
      (inst.authorSpawn->instance.Get() && !Alive(inst.authorSpawn->instance.Get()))) {
    inst.ReleaseAll();
    inst.authorSpawn = std::make_unique<SpawnedAuthorPrefab>();
    inst.authorSpawn->prefabId = prefab.id;
    inst.authorSpawn->generation = serial;
  }
  auto& spawn = inst.authorSpawn;
  if (spawn->failed || Alive(spawn->instance.Get())) return;
  try {
    Require(bool(generation), "author prefab Mod generation absent");
    if (spawn->source.path.empty())
      spawn->source = ResolveAuthorPrefabSource(*generation, pkg.id, prefab);
    if (!prefab.bundleResource.empty()) {
      if (!spawn->load) spawn->load = RequestAuthorBundle(spawn->source);
      if (!spawn->load) return;
      Require(spawn->load->error.empty(), spawn->load->error);
      const auto& asset = spawn->load->assets.try_emplace(prefab.bundleAsset).first->second;
      Require(asset.error.empty(), asset.error);
      if (!Alive(asset.object.Get()) || clonesThisFrame >= 2) return;
      ++clonesThisFrame;
      Require(api.cloneSingle, "ActorPrefab Unity instantiate API unavailable");
      void* cloneArgs[] = {asset.object.Get()};
      Ref cloned;
      {
        SpawnStandInScope spawnGuard;
        cloned = Ref::Make(Call(api.cloneSingle, nullptr, cloneArgs), true);
      }
      Require(Alive(cloned.Get()), "ActorPrefab Instantiate failed");
      if (api.setActive) {
        unsigned char on = 1;
        void* actArgs[] = {&on};
        Call(api.setActive, cloned.Get(), actArgs);
      }
      spawn->instance = std::move(cloned);
      // Locate Animator if present, otherwise drive Transform hierarchy directly.
      if (FullResourceReload::api.components && RuntimeGameBones::api.animatorType.Get()) {
        unsigned char inactive = 1;
        void* compArgs[] = {RuntimeGameBones::api.animatorType.Get(), &inactive};
        auto arr = Ref::Make(Call(FullResourceReload::api.components, spawn->instance.Get(), compArgs), false);
        auto items = FullResourceReload::ReferenceArray(arr.Get());
        if (!items.empty() && Alive(items.front())) {
          spawn->animator = Ref::Make(items.front(), true);
          bool hadCtrl = false, animEnabled = false;
          PrepareStandInAnimator(items.front(), hadCtrl, animEnabled);
        }
      }
      EnableOffscreenSkinning(spawn->instance.Get());
      GameAnimationCloth::ConfigureStandInCloth(spawn->instance.Get());
      auto rootTr = Call(FullResourceReload::api.goTransform, spawn->instance.Get());
      CollectBoneIndex(rootTr, inst.leafBones, inst.pathBones, inst.exactBones, inst.restPoses, &inst.restPosesByTransform);
      inst.root = spawn->instance;
      inst.animator = spawn->animator;
      inst.isSpawned = true;
      CacheSpawnedRenderObjects(inst, spawn->instance.Get());
      inst.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, {}, prefab.name);
      RuntimeGlobalBonePoses::NotifySpawnedRoot(spawn->instance.Get(), prefab.name);
      ++spawnRevision;
      Log("[STAGE-AUTHOR-SPAWN] mod=%s prefab=%s bones=%zu height=%.3f",
          pkg.id.c_str(), prefab.id.c_str(), inst.leafBones.size(), inst.metrics.height);
    } else if (!prefab.skeleton.empty()) {
      // Pure Format 3 Skeleton hierarchy spawn (bone Transforms created from Skeleton resource).
      if (clonesThisFrame >= 2) return;
      ++clonesThisFrame;
      RuntimeAuthorTransforms::Bind();
      const std::string& resMod = prefab.sourcePackage.empty() ? pkg.id : prefab.sourcePackage;
      auto& catalog = *generation->authors.at(resMod)->catalog;
      const auto skelId = prefab.skeleton.substr(8);
      auto skel = catalog.GetSkeleton(skelId);
      auto rootPair = RuntimeAuthorTransforms::Create("EFF_ActorPrefab_" + prefab.name, nullptr);
      spawn->instance = rootPair.first;
      for (const auto& node : skel->nodes) {
        void* parentTr = rootPair.second.Get();
        if (node.parent >= 0) {
          auto pIt = spawn->boneNodes.find(skel->nodes[size_t(node.parent)].path);
          if (pIt != spawn->boneNodes.end()) parentTr = pIt->second.Get();
        }
        const auto slash = node.path.find_last_of('/');
        const auto leaf = slash == std::string::npos ? node.path : node.path.substr(slash + 1);
        auto created = RuntimeAuthorTransforms::Create(leaf.empty() ? "Root" : leaf, parentTr);
        EiemAuthorBoneAnimation::TransformSample rest{};
        std::copy(node.position.begin(), node.position.end(), rest.begin());
        std::copy(node.rotation.begin(), node.rotation.end(), rest.begin() + 3);
        std::copy(node.scale.begin(), node.scale.end(), rest.begin() + 7);
        RuntimeBones::BindMethods();
        RuntimeBones::Write(created.second.Get(), rest);
        spawn->boneNodes.emplace(node.path, created.second);
      }
      CollectBoneIndex(rootPair.second.Get(), inst.leafBones, inst.pathBones, inst.exactBones, inst.restPoses);
      inst.root = spawn->instance;
      inst.isSpawned = true;
      inst.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootPair.second.Get(), {}, prefab.name);
      Log("[STAGE-AUTHOR-SKELETON] mod=%s prefab=%s nodes=%zu height=%.3f",
          pkg.id.c_str(), prefab.id.c_str(), skel->nodes.size(), inst.metrics.height);
    }
  } catch (const std::exception& error) {
    spawn->failed = true;
    spawn->error = error.what();
    Log("[STAGE-AUTHOR-GAP] mod=%s prefab=%s reason=%s", pkg.id.c_str(), prefab.id.c_str(), error.what());
  }
}

// Stage 5: Cross-squad arbitrary game character Prefab stand-in loaded via native ResourceManager
// so EFF DemandNativeAssembly automatically applies the character's installed skin/material Mods!
void EnsureGameStandInSpawned(const Package& pkg,
                              const EiemControlProgram::Program::ActorSlot& slot,
                              const std::string& charId,
                              SlotInstance& inst,
                              int& clonesThisFrame) noexcept {
  if (inst.gameSpawn && inst.gameSpawn->charId == charId) {
    auto& sp = *inst.gameSpawn;
    if (sp.failed || Alive(sp.instance.Get())) return;
    if (sp.loading && sp.lease.handle.Get()) {
      try {
        auto self = FullResourceReload::Self(sp.lease.handle, FullResourceReload::api.handleClass);
        if (!Scalar<unsigned char>(FullResourceReload::api.done, self)) return;
        // Stagger heavy Unity Prefab instantiations (max 2 clones per frame) so 4-7+ actor
        // group dances spawn smoothly across 2-4 frames without a single-frame stutter!
        if (clonesThisFrame >= 2) return;
        ++clonesThisFrame;
        sp.lease.done = true;
        sp.loading = false;
        Require(!Scalar<unsigned char>(FullResourceReload::api.error, self),
                "native character Prefab request failed: " + sp.logicalPath);
        auto prefab = Ref::Make(Call(FullResourceReload::api.get, self), false);
        Require(Alive(prefab.Get()) && api.cloneSingle, "native character Prefab asset or Clone API absent");
        void* cloneArgs[] = {prefab.Get()};
        Ref clone;
        {
          SpawnStandInScope spawnGuard;
          clone = Ref::Make(Call(api.cloneSingle, nullptr, cloneArgs), true);
        }
        Require(Alive(clone.Get()), "native character Prefab Instantiate failed");
        if (api.setActive) {
          unsigned char on = 1;
          void* actArgs[] = {&on};
          Call(api.setActive, clone.Get(), actArgs);
        }
        sp.instance = clone;
        void* anim = nullptr;
        if (FullResourceReload::api.components && RuntimeGameBones::api.animatorType.Get()) {
          unsigned char inactive = 1;
          void* compArgs[] = {RuntimeGameBones::api.animatorType.Get(), &inactive};
          auto arr = Ref::Make(Call(FullResourceReload::api.components, clone.Get(), compArgs), false);
          auto items = FullResourceReload::ReferenceArray(arr.Get());
          if (!items.empty() && Alive(items.front())) anim = items.front();
        }
        bool hadCtrl = false, animEnabled = false;
        if (Alive(anim)) {
          sp.animator = Ref::Make(anim, true);
          PrepareStandInAnimator(anim, hadCtrl, animEnabled);
        }
        DisableStandInSolvers(clone.Get());
        RuntimeGameBones::PreviewAnimationEffects::ClearEffectsForRoot(clone.Get());
        EnableOffscreenSkinning(clone.Get());
        const auto clothCfg = GameAnimationCloth::ConfigureStandInCloth(clone.Get());
        inst.root = sp.instance;
        inst.animator = sp.animator;
        inst.isSpawned = true;
        CacheSpawnedRenderObjects(inst, clone.Get());
        auto rootTr = Call(FullResourceReload::api.goTransform, clone.Get());
        CollectBoneIndex(rootTr, inst.leafBones, inst.pathBones, inst.exactBones, inst.restPoses, &inst.restPosesByTransform);
        inst.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charId, {});
        RuntimeGlobalBonePoses::NotifySpawnedRoot(clone.Get(), charId);
        ++spawnRevision;
        Log("[STAGE-GAME-SPAWN] mod=%s slot=%s char=%s path=%s bones=%zu height=%.3f animEnabled=%d hadCtrl=%d clothTotal=%zu clothVanilla=%zu modeFixed=%zu cullFixed=%zu lodFixed=%zu rebuilt=%zu running=%zu",
            pkg.id.c_str(), slot.id.c_str(), charId.c_str(), sp.logicalPath.c_str(),
            inst.leafBones.size(), inst.metrics.height, int(animEnabled), int(hadCtrl),
            clothCfg.total, clothCfg.vanilla, clothCfg.modeChanged, clothCfg.cullChanged,
            clothCfg.lodChanged, clothCfg.rebuilt, clothCfg.runningAlready);
      } catch (const std::exception& error) {
        sp.failed = true;
        sp.loading = false;
        sp.error = error.what();
        Log("[STAGE-GAME-SPAWN-GAP] mod=%s slot=%s char=%s reason=%s",
            pkg.id.c_str(), slot.id.c_str(), charId.c_str(), error.what());
      }
      return;
    }
    // If Unity destroyed sp.instance (e.g. during a map/scene change) while !loading && !failed,
    // fall through to ReleaseAll() and cleanly re-request the stand-in prefab!
    Log("[STAGE-GAME-RESPAWN] mod=%s slot=%s char=%s", pkg.id.c_str(), slot.id.c_str(), charId.c_str());
  }

  inst.ReleaseAll();
  auto sp = std::make_unique<SpawnedGamePrefab>();
  sp->charId = charId;
  sp->logicalPath = ResolveGamePrefabPath(slot, charId);
  if (sp->logicalPath.empty() || !FullResourceReload::enabled ||
      !FullResourceReload::api.load || !FullResourceReload::prefabType.Get()) {
    sp->failed = true;
    sp->error = "game character Prefab logical path unavailable: " + charId;
    Log("[STAGE-GAME-SPAWN-GAP] mod=%s slot=%s char=%s reason=%s",
        pkg.id.c_str(), slot.id.c_str(), charId.c_str(), sp->error.c_str());
    inst.gameSpawn = std::move(sp);
    return;
  }
  try {
    sp->lease.pathHash = FullResourceReload::Path(sp->logicalPath);
    void* args[] = {
        FullResourceReload::Self(sp->lease.pathHash, FullResourceReload::api.pathClass),
        FullResourceReload::prefabType.Get(),
        FullResourceReload::api.rootCategory.Data(),
        FullResourceReload::api.priority.Data(),
    };
    sp->lease.handle = Ref::Make(Call(FullResourceReload::api.load, nullptr, args), false);
    Require(sp->lease.handle.Get(), "ResourceManager.LoadAssetAsync returned null handle");
    sp->loading = true;
    Log("[STAGE-GAME-SPAWN-REQ] mod=%s slot=%s char=%s path=%s",
        pkg.id.c_str(), slot.id.c_str(), charId.c_str(), sp->logicalPath.c_str());
  } catch (const std::exception& error) {
    sp->failed = true;
    sp->error = error.what();
    Log("[STAGE-GAME-SPAWN-GAP] mod=%s slot=%s char=%s reason=%s",
        pkg.id.c_str(), slot.id.c_str(), charId.c_str(), error.what());
  }
  inst.gameSpawn = std::move(sp);
}

bool PublishGlobalStageChoices() noexcept {
  if (publishedGlobalChoicesRev == choicesRevision &&
      RuntimeControls::globalStageSquadChoices &&
      RuntimeControls::globalStageGameChoices) {
    return false;
  }
  auto squadList = std::make_shared<std::vector<EiemControlPanel::StageActorChoice>>();
  for (const auto& sq : cachedSquad) {
    if (sq.slotIndex < 0 || sq.slotIndex >= 4 || sq.code.empty()) continue;
    const auto squadLbl = EiemCharacterMods::TargetDisplayLabel(sq.code, false, &RuntimeControls::liveDisplayNames);
    squadList->push_back({"squad:" + std::to_string(sq.slotIndex),
                          std::string(sq.visible ? u8"[在场小队] " : u8"[小队·暂离] ") + squadLbl});
  }
  auto gameList = std::make_shared<std::vector<EiemControlPanel::StageActorChoice>>();
  std::map<std::string, std::string> allGame = discoveredGamePrefabs;
  for (const auto& liveStem : visibleSceneStems) {
    if (!liveStem.empty() && !allGame.count(liveStem)) allGame[liveStem] = {};
  }
  std::vector<EiemControlPanel::StageActorChoice> liveChoices;
  std::vector<EiemControlPanel::StageActorChoice> moddedChoices;
  std::vector<EiemControlPanel::StageActorChoice> stockChoices;
  for (const auto& [stem, path] : allGame) {
    const auto shortCode = EiemRigProfile::ShortCharacter(stem);
    const bool hasMod = RuntimeControls::characterGroups &&
                        !shortCode.empty() &&
                        RuntimeControls::characterGroups->count(shortCode) != 0;
    const bool inScene = visibleSceneStems.count(stem) != 0 ||
                         (!shortCode.empty() && visibleSceneShortCodes.count(shortCode) != 0);
    std::string label = EiemCharacterMods::TargetDisplayLabel(stem, false, &RuntimeControls::liveDisplayNames);
    if (!shortCode.empty() && shortCode != stem && label == stem) label = shortCode + " (" + stem + ")";
    if (hasMod) label += " [Mod]";
    if (inScene) liveChoices.push_back({"game:" + stem, std::string(u8"[在场] ") + label});
    else if (hasMod) moddedChoices.push_back({"game:" + stem, std::move(label)});
    else stockChoices.push_back({"game:" + stem, std::move(label)});
  }
  auto byLabel = [](const EiemControlPanel::StageActorChoice& a, const EiemControlPanel::StageActorChoice& b) {
    return a.label < b.label;
  };
  std::sort(liveChoices.begin(), liveChoices.end(), byLabel);
  std::sort(moddedChoices.begin(), moddedChoices.end(), byLabel);
  std::sort(stockChoices.begin(), stockChoices.end(), byLabel);
  gameList->reserve(liveChoices.size() + moddedChoices.size() + stockChoices.size());
  gameList->insert(gameList->end(), liveChoices.begin(), liveChoices.end());
  gameList->insert(gameList->end(), moddedChoices.begin(), moddedChoices.end());
  gameList->insert(gameList->end(), stockChoices.begin(), stockChoices.end());

  RuntimeControls::globalStageSquadChoices = std::move(squadList);
  RuntimeControls::globalStageGameChoices = std::move(gameList);
  publishedGlobalChoicesRev = choicesRevision;
  return true;
}

bool SlotNeedsPerSlotChoices(const EiemControlProgram::Program::ActorSlot& slot) noexcept {
  return !slot.allowAuthor.empty() || !slot.gamePrefabs.empty();
}

void BuildChoicesForSlot(const EiemControlProgram::Program& prog,
                         const EiemControlProgram::Program::ActorSlot& slot,
                         std::vector<EiemControlPanel::StageActorChoice>& out) {
  out.clear();
  out.push_back({"none", u8"隐藏"});
  if (slot.allowSquad) {
    for (const auto& sq : cachedSquad) {
      if (sq.slotIndex < 0 || sq.slotIndex >= 4 || sq.code.empty()) continue;
      const auto squadLbl = EiemCharacterMods::TargetDisplayLabel(sq.code, false, &RuntimeControls::liveDisplayNames);
      out.push_back({"squad:" + std::to_string(sq.slotIndex),
                     std::string(sq.visible ? u8"[在场小队] " : u8"[小队·暂离] ") + squadLbl});
    }
  }
  for (const auto& prefabId : slot.allowAuthor) {
    auto it = prog.actorPrefabs.find(prefabId);
    if (it == prog.actorPrefabs.end()) continue;
    out.push_back({"author:" + prefabId, "[Mod] " + it->second.label});
  }
  if (slot.allowGame) {
    std::map<std::string, std::string> allGame = discoveredGamePrefabs;
    for (const auto& [code, path] : slot.gamePrefabs) allGame[code] = path;
    if (slot.defaultSource.rfind("game:", 0) == 0) {
      const auto defStem = EiemRigProfile::NormalizeKey(slot.defaultSource.substr(5));
      if (!defStem.empty() && !allGame.count(defStem)) allGame[defStem] = {};
    }
    for (const auto& liveStem : visibleSceneStems) {
      if (!liveStem.empty() && !allGame.count(liveStem)) allGame[liveStem] = {};
    }
    std::vector<EiemControlPanel::StageActorChoice> liveChoices;
    std::vector<EiemControlPanel::StageActorChoice> moddedChoices;
    std::vector<EiemControlPanel::StageActorChoice> stockChoices;
    for (const auto& [stem, path] : allGame) {
      const auto shortCode = EiemRigProfile::ShortCharacter(stem);
      const bool hasMod = RuntimeControls::characterGroups &&
                          !shortCode.empty() &&
                          RuntimeControls::characterGroups->count(shortCode) != 0;
      const bool inScene = visibleSceneStems.count(stem) != 0 ||
                           (!shortCode.empty() && visibleSceneShortCodes.count(shortCode) != 0);
      std::string label = EiemCharacterMods::TargetDisplayLabel(stem, false, &RuntimeControls::liveDisplayNames);
      if (!shortCode.empty() && shortCode != stem && label == stem) label = shortCode + " (" + stem + ")";
      if (hasMod) label += " [Mod]";
      if (inScene) {
        liveChoices.push_back({"game:" + stem, std::string(u8"[在场] ") + label});
      } else if (hasMod) {
        moddedChoices.push_back({"game:" + stem, std::move(label)});
      } else {
        stockChoices.push_back({"game:" + stem, std::move(label)});
      }
    }
    auto byLabel = [](const EiemControlPanel::StageActorChoice& a, const EiemControlPanel::StageActorChoice& b) {
      return a.label < b.label;
    };
    std::sort(liveChoices.begin(), liveChoices.end(), byLabel);
    std::sort(moddedChoices.begin(), moddedChoices.end(), byLabel);
    std::sort(stockChoices.begin(), stockChoices.end(), byLabel);
    out.insert(out.end(), liveChoices.begin(), liveChoices.end());
    out.insert(out.end(), moddedChoices.begin(), moddedChoices.end());
    out.insert(out.end(), stockChoices.begin(), stockChoices.end());
  }
}

bool FindLiveWorldActor(const std::string& rawCharId, const std::set<void*>& excludedRoots,
                        void*& outRoot, void*& outAnimator, std::string& outPath,
                        bool* outIsStory = nullptr, bool includeUi = false, bool* outIsUi = nullptr) noexcept {
  outRoot = nullptr;
  outAnimator = nullptr;
  outPath.clear();
  if (outIsStory) *outIsStory = false;
  if (outIsUi) *outIsUi = false;
  std::vector<LiveSceneActor> actors;
  FindMatchingSceneActors(rawCharId, excludedRoots, includeUi, actors);
  if (actors.empty()) return false;
  const auto& a = actors.front();
  outRoot = a.root;
  outAnimator = a.animator;
  outPath = a.path;
  if (outIsStory) *outIsStory = a.isStory;
  if (outIsUi) *outIsUi = a.isUi;
  return true;
}

inline std::string VirtualSlotKey(const std::string& slotId, int groupId) {
  return groupId <= 0 ? slotId : (slotId + "#g" + std::to_string(groupId));
}
inline std::string VirtualStageKey(const std::string& stageId, int groupId) {
  return groupId <= 0 ? stageId : (stageId + "#g" + std::to_string(groupId));
}
inline std::vector<int> StageGroupIds(const std::string& pkgId, const std::string& stageId) {
  std::vector<int> ids{0};
  if (auto it = RuntimeControls::stageExtraGroups.find({pkgId, stageId});
      it != RuntimeControls::stageExtraGroups.end()) {
    ids.insert(ids.end(), it->second.begin(), it->second.end());
  }
  return ids;
}

struct StagePerfTracker {
  uint64_t freq = 0;
  uint64_t syncTicks = 0, poseTicks = 0, clothTicks = 0, pinTicks = 0;
  uint64_t curFrameTicks = 0, maxFrameTicks = 0;
  int lastFrame = -1;
  unsigned activeFrames = 0;
  static uint64_t Now() noexcept {
    LARGE_INTEGER li{};
    QueryPerformanceCounter(&li);
    return uint64_t(li.QuadPart);
  }
  void EnsureFreq() noexcept {
    if (!freq) {
      LARGE_INTEGER f{};
      QueryPerformanceFrequency(&f);
      freq = f.QuadPart > 0 ? uint64_t(f.QuadPart) : 1;
    }
  }
  void BeginFrame(int frame) noexcept {
    if (lastFrame != frame) {
      if (lastFrame >= 0 && curFrameTicks > maxFrameTicks) maxFrameTicks = curFrameTicks;
      curFrameTicks = 0;
      lastFrame = frame;
      ++activeFrames;
    }
  }
  void Add(uint64_t& bucket, uint64_t start) noexcept {
    if (!start || !settings.DetailedDiagnostics()) return;
    const uint64_t d = Now() - start;
    bucket += d;
    curFrameTicks += d;
  }
  void MaybeFlush(size_t totalSlots, size_t spawnedSlots, size_t clothChains, size_t clothBones) noexcept {
    if (!settings.DetailedDiagnostics()) {
      syncTicks = poseTicks = clothTicks = pinTicks = curFrameTicks = maxFrameTicks = 0;
      activeFrames = 0;
      return;
    }
    if (activeFrames < 300) return;
    EnsureFreq();
    if (curFrameTicks > maxFrameTicks) maxFrameTicks = curFrameTicks;
    const double toMs = 1000.0 / (double(freq) * double(activeFrames));
    const double maxMs = 1000.0 * double(maxFrameTicks) / double(freq);
    const double sMs = double(syncTicks) * toMs;
    const double pMs = double(poseTicks) * toMs;
    const double cMs = double(clothTicks) * toMs;
    const double kMs = double(pinTicks) * toMs;
    Log("[STAGE-PERF] slots=%zu spawned=%zu clothChains=%zu clothBones=%zu syncMs=%.3f poseMs=%.3f clothMs=%.3f pinMs=%.3f totalMs=%.3f maxMs=%.3f",
        totalSlots, spawnedSlots, clothChains, clothBones, sMs, pMs, cMs, kMs, sMs + pMs + cMs + kMs, maxMs);
    syncTicks = poseTicks = clothTicks = pinTicks = curFrameTicks = maxFrameTicks = 0;
    activeFrames = 0;
  }
} stagePerf;

void SyncSlotsAndProfiles() noexcept {
  if (!RuntimeShapes::Main() || !RuntimeControls::controlGraph) return;
  PumpPendingLeaseDisposals();
  if (BaseBlocked()) {
    YieldToGame();
    return;
  }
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
    if (!slots.empty()) YieldToGame();
    return;
  }

  // Idle fast-path: when no stage Mod is playing and no slots/anchors/extra groups exist,
  // skip Camera.main / ReadManager(world) / getPos IL2CPP invokes completely and run only
  // O(1) event-driven registry & choice refreshes!
  bool anyStageActiveNow = !slots.empty() || !stageAnchors.empty() || !stageEffectiveAnchors.empty() ||
                           !extraGroupClocks.empty() || !RuntimeControls::stageExtraGroups.empty() ||
                           wasInLoadingTransition || sceneTransitionActive;
  if (!anyStageActiveNow) {
    for (auto index : RuntimeControls::animationPackages) {
      const auto& pkg = RuntimeControls::controlGraph->at(index);
      if (!pkg.program || pkg.program->stages.empty()) continue;
      if (auto it = RuntimeControls::animations.find(pkg.id);
          it != RuntimeControls::animations.end() && it->second.HasActivePlayback()) {
        anyStageActiveNow = true;
        break;
      }
    }
  }
  if (!anyStageActiveNow) {
    RefreshSquadAndDiscovery();
    RefreshActorRegistry();
    bool publish = PublishGlobalStageChoices();
    static uint64_t lastIdleChoicesRev = ~uint64_t(0);
    if (lastIdleChoicesRev != choicesRevision) {
      lastIdleChoicesRev = choicesRevision;
      for (const auto& p : *RuntimeControls::controlGraph) {
        if (!p.program) continue;
        for (const auto& [slotId, slotDef] : p.program->actorSlots) {
          if (slotDef.global || !SlotNeedsPerSlotChoices(slotDef)) continue;
          const SlotKey key{p.id, slotId};
          auto& seenRev = slotChoicesRevision[key];
          if (seenRev != choicesRevision) {
            std::vector<EiemControlPanel::StageActorChoice> choices;
            BuildChoicesForSlot(*p.program, slotDef, choices);
            seenRev = choicesRevision;
            auto& storedChoices = RuntimeControls::stageSlotChoices[key];
            if (storedChoices != choices) { storedChoices = std::move(choices); publish = true; }
          }
        }
      }
    }
    if (!RuntimeControls::stageWaitingForLead.empty()) {
      RuntimeControls::stageWaitingForLead.clear();
      publish = true;
    }
    if (publish) RuntimeControls::PublishPanel();
    return;
  }

  // Detect loading screens, map/scene changes, and fast-travel teleports so spawned stand-ins,
  // latched anchors, 3D gizmos, camera leases, and audio never leak across maps!
  // NOTE: While a Character UI model is actively displayed, Endfield may disable or swap Camera.main;
  // never misclassify an active UI screen as a loading screen or scene-change camera swap!
  const bool uiActiveNow = HasActiveUIModel();
  const auto& fc = EnsureFrameCamera();
  void* curCam = fc.cam;
  void* curWorld = nullptr;
  const bool hasCurCamPos = fc.hasPos;
  const std::array<float, 3> curCamPos = fc.pos;
  if (FullResourceReload::api.world.field) {
    try { curWorld = FullResourceReload::ReadManager(FullResourceReload::api.world); } catch (...) {}
  }
  const bool loadingNow = !uiActiveNow && (!Alive(curCam) || (FullResourceReload::api.world.field && !curWorld));
  if (loadingNow) {
    if (!sceneTransitionActive) {
      liveOwnedAnimators.clear();
      sceneTransitionActive = true;
      wasInLoadingTransition = true;
      wasUiActive = false;
      RuntimeStageGizmo::Hide();
      RuntimeControls::stageFreeMoveTarget = {};
      stageAnchors.clear();
      stageEffectiveAnchors.clear();
      followingStageAnchors.clear();
      for (auto& [k, inst] : slots) {
        if (!inst.isSpawned && (inst.display || inst.active || !inst.mirrorInstances.empty())) {
          inst.ReleaseMirrors();
          inst.ReleaseDisplay();
          inst.root = {};
          inst.animator = {};
          inst.active = false;
        } else if (inst.isSpawned && !Alive(inst.root.Get())) {
          inst.ReleaseAll();
        }
      }
    }
    return;
  }
  sceneTransitionActive = false;
  const bool worldCameraChanged = !uiActiveNow && !wasUiActive && Alive(curCam) &&
                                  lastMainCameraPtr && lastMainCameraPtr != curCam;
  if (wasInLoadingTransition || worldCameraChanged) {
    const char* reason = wasInLoadingTransition ? "loading-complete" : "camera-changed";
    wasInLoadingTransition = false;
    lastMainCameraPtr = curCam;
    lastCameraPos = curCamPos;
    hasLastCameraPos = hasCurCamPos;
    HandleSceneChange(true, reason);
  } else if (!uiActiveNow && !wasUiActive && hasCurCamPos && hasLastCameraPos) {
    const float dx = curCamPos[0] - lastCameraPos[0];
    const float dy = curCamPos[1] - lastCameraPos[1];
    const float dz = curCamPos[2] - lastCameraPos[2];
    const float jumpDist = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (jumpDist > 80.f) {
      Log("[STAGE-TELEPORT] dist=%.1fm", jumpDist);
      HandleSceneChange(false, "teleport");
    }
    lastMainCameraPtr = curCam;
    lastCameraPos = curCamPos;
  } else if (!uiActiveNow && Alive(curCam)) {
    lastMainCameraPtr = curCam;
    if (hasCurCamPos) {
      lastCameraPos = curCamPos;
      hasLastCameraPos = true;
    }
  }
  wasUiActive = uiActiveNow;

  RefreshSquadAndDiscovery();
  RefreshActorRegistry();
  bool publish = PublishGlobalStageChoices();
  int clonesThisFrame = 0;
  std::set<SlotKey> aliveSlotKeys;
  std::set<SlotKey> aliveAnchorKeys;
  std::map<SlotKey, bool> nextWaitingForLead;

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

  for (const auto& p : *RuntimeControls::controlGraph) {
    if (!p.program) continue;
    const bool hasLocalStages = std::any_of(p.program->stages.begin(), p.program->stages.end(),
                                            [](const auto& kv) { return !kv.second.global; });
    const bool hasLocalSlots = std::any_of(p.program->actorSlots.begin(), p.program->actorSlots.end(),
                                           [](const auto& kv) { return !kv.second.global; });
    if (!hasLocalStages && !hasLocalSlots) continue;
    auto playerIt = RuntimeControls::animations.find(p.id);
    if (playerIt == RuntimeControls::animations.end()) continue;
    auto& player = playerIt->second;

    // Fast-skip completely inactive stage Mods in O(1) so 100+ installed action Mods cost ~0 CPU/frame!
    bool pkgHasActivity = false;
    for (const auto& [stId, stDef] : p.program->stages) {
      if (stDef.global) continue;
      if (!player.ActiveStageTimeline(p, stId).empty()) { pkgHasActivity = true; break; }
      if (RuntimeControls::stageExtraGroups.count({p.id, stId}) != 0) { pkgHasActivity = true; break; }
    }
    if (!pkgHasActivity) {
      for (const auto& [sk, si] : slots) {
        if (sk.first == p.id) { pkgHasActivity = true; break; }
      }
    }
    if (!pkgHasActivity) {
      // Only update per-slot custom choices (author:* / custom gamePrefabs) when choicesRevision changed.
      for (const auto& [slotId, slotDef] : p.program->actorSlots) {
        if (slotDef.global || !SlotNeedsPerSlotChoices(slotDef)) continue;
        const SlotKey key{p.id, slotId};
        auto& seenRev = slotChoicesRevision[key];
        if (seenRev != choicesRevision) {
          std::vector<EiemControlPanel::StageActorChoice> choices;
          BuildChoicesForSlot(*p.program, slotDef, choices);
          seenRev = choicesRevision;
          auto& storedChoices = RuntimeControls::stageSlotChoices[key];
          if (storedChoices != choices) { storedChoices = std::move(choices); publish = true; }
        }
      }
      continue;
    }

    const bool isReplaceMode = RuntimeControls::StageIsReplaceMode(p.id);

    // Helper: collect all root pointers currently claimed by OTHER active slots (primary + mirrors).
    auto collectClaimedExcept = [&](const SlotKey& selfKey, std::set<void*>& outClaimed) {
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
    auto collectLeadMatches = [&](const std::string& src, const SlotKey& selfKey,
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
        // Also mirror onto any active UI preview model of this same squad operator!
        if (!outCharCode.empty() && !uiActorRoots.empty()) {
          std::vector<LiveSceneActor> uiCands;
          FindMatchingSceneActors(outCharCode, claimed, true, uiCands);
          for (auto& c : uiCands) {
            if (c.isUi && seen.insert(c.root).second) outMatches.push_back(std::move(c));
          }
        }
        return;
      }
      if (src.rfind("game:", 0) == 0) {
        outCharCode = src.substr(5);
        FindMatchingSceneActors(outCharCode, claimed, true, outMatches);
      }
    };

    // Helper: check if a Replace-Mode stage group's lead actor matches ANY active visible World/UI/Story instance.
    // Cache matched lists so the per-slot loop below reuses them without calling FindMatchingSceneActors twice!
    struct CachedLeadResult {
      std::string src;
      std::string code;
      std::vector<LiveSceneActor> matches;
    };
    std::map<SlotKey, CachedLeadResult> cachedLeadResults;
    bool leadClaimMutated = false;
    auto checkLeadInScene = [&](const EiemControlProgram::Program::Stage& stage, int groupId,
                                bool& outHasWorldLead) -> bool {
      outHasWorldLead = false;
      if (stage.slots.empty()) return false;
      const auto& leadSlotId = stage.slots.front();
      const auto vLeadId = VirtualSlotKey(leadSlotId, groupId);
      const SlotKey leadKey{p.id, vLeadId};
      std::string src;
      if (auto sIt = RuntimeControls::stageSlotSelection.find(leadKey);
          sIt != RuntimeControls::stageSlotSelection.end()) {
        src = sIt->second;
      } else if (auto defIt = p.program->actorSlots.find(leadSlotId); defIt != p.program->actorSlots.end()) {
        src = defIt->second.defaultSource;
      }
      auto& entry = cachedLeadResults[leadKey];
      entry.src = src;
      collectLeadMatches(src, leadKey, entry.matches, entry.code);
      for (const auto& a : entry.matches) {
        if (!a.isUi) { outHasWorldLead = true; break; }
      }
      return !entry.matches.empty();
    };

    // Determine which virtual slots belong to an actively playing stage timeline (including extra groups!).
    std::set<std::string> activeVirtualSlots;
    struct VirtualSlotSpec {
      std::string baseSlotId;
      std::string vSlotId;
      int groupId = 0;
      bool isLead = false;
    };
    std::vector<VirtualSlotSpec> specs;
    std::set<std::string> seenVirtual;
    std::set<std::string> leadVirtualSlots;
    std::set<std::string> leadCanSpawnSlots;

    for (const auto& [stageId, stage] : p.program->stages) {
      if (stage.global) continue;
      if (!stage.slots.empty()) leadVirtualSlots.insert(stage.slots.front());
    }
    for (const auto& [slotId, slotDef] : p.program->actorSlots) {
      if (slotDef.global) continue;
      if (seenVirtual.insert(slotId).second)
        specs.push_back({slotId, slotId, 0, leadVirtualSlots.count(slotId) != 0});
    }
    for (const auto& [stageId, stage] : p.program->stages) {
      if (stage.global) continue;
      const bool stagePlaying = !player.ActiveStageTimeline(p, stageId).empty();
      const auto groupIds = StageGroupIds(p.id, stageId);
      const auto storyPolicy = stage.EffectiveInStory(isReplaceMode);
      const auto missingLeadPolicy = stage.EffectiveMissingLead(isReplaceMode);
      bool anyGroupActive = false;
      bool group0Allowed = false;
      for (int g : groupIds) {
        const auto vStageKey = VirtualStageKey(stageId, g);
        const SlotKey aKey{p.id, vStageKey};
        const std::string gIndepTl = g > 0 ? RuntimeControls::StageGroupTimelineId(p.id, vStageKey) : std::string{};
        const bool gHasIndep = !gIndepTl.empty() && p.program->timelines.count(gIndepTl) != 0;
        const bool groupRequested = (g == 0 ? stagePlaying : (stagePlaying || gHasIndep));
        // Enforce composable atomic stage policies (in_story, missing_lead).
        bool groupAllowed = groupRequested;
        if (groupAllowed && storyActive &&
            storyPolicy == EiemControlProgram::Program::Stage::StoryPolicy::Yield) {
          groupAllowed = false;
        }
        if (groupAllowed &&
            missingLeadPolicy != EiemControlProgram::Program::Stage::MissingLead::Spawn) {
          bool hasWorldLead = false;
          const bool leadHit = checkLeadInScene(stage, g, hasWorldLead);
          if (missingLeadPolicy == EiemControlProgram::Program::Stage::MissingLead::Wait)
            nextWaitingForLead[aKey] = !leadHit;
          if (!leadHit) groupAllowed = false;
        } else if (groupAllowed && !stage.slots.empty() &&
                   missingLeadPolicy == EiemControlProgram::Program::Stage::MissingLead::Spawn) {
          leadCanSpawnSlots.insert(VirtualSlotKey(stage.slots.front(), g));
        }
        if (groupAllowed) {
          anyGroupActive = true;
          if (g == 0) group0Allowed = true;
          aliveAnchorKeys.insert(aKey);
          for (size_t sIdx = 0; sIdx < stage.slots.size(); ++sIdx) {
            activeVirtualSlots.insert(VirtualSlotKey(stage.slots[sIdx], g));
          }
        } else {
          if (g != 0) stageAnchors.erase(aKey);
          stageEffectiveAnchors.erase(aKey);
          if (!groupRequested) extraGroupClocks.erase(aKey);
        }
        if (g > 0) {
          for (size_t sIdx = 0; sIdx < stage.slots.size(); ++sIdx) {
            const auto& slotId = stage.slots[sIdx];
            if (!p.program->actorSlots.count(slotId)) continue;
            const auto vId = VirtualSlotKey(slotId, g);
            if (seenVirtual.insert(vId).second) specs.push_back({slotId, vId, g, sIdx == 0});
          }
        }
      }
      if (!group0Allowed) {
        const SlotKey aKey0{p.id, stageId};
        if (anyGroupActive) aliveAnchorKeys.insert(aKey0);
        else stageAnchors.erase(aKey0);
      }
    }

    // Bind primary + all additional matching live instances (e.g. World + UI preview + NPC) with
    // completely independent DisplayPose, cloth, facial, and RigProfile states!
    auto syncLeadLiveInstances = [&](SlotInstance& inst, const std::string& vSlotId,
                                     const std::string& source, const std::string& charCode,
                                     const std::vector<LiveSceneActor>& matched) -> bool {
      if (matched.empty()) {
        inst.ReleaseMirrors();
        inst.ReleaseDisplay();
        inst.root = {};
        inst.animator = {};
        inst.active = false;
        return false;
      }
      size_t primaryIdx = 0;
      if (!inst.isSpawned && inst.display && Alive(inst.root.Get()) && inst.display->Current()) {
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
        } else {
          ++mit;
        }
      }
      // Step 2: Bind primary instance.
      const bool primNeedsBind =
          inst.isSpawned || !inst.display || !inst.display->Current() ||
          inst.root.Get() != prim.root || inst.animator.Get() != prim.animator;
      if (primNeedsBind) {
        leadClaimMutated = true;
        if (inst.isSpawned) {
          if (inst.authorSpawn) inst.authorSpawn.reset();
          if (inst.gameSpawn) inst.gameSpawn.reset();
        }
        inst.ReleaseDisplay();
        try {
          inst.root = Ref::Make(prim.root, true);
          inst.animator = Ref::Make(prim.animator, true);
          inst.isSpawned = false;
          inst.isStoryActor = prim.isStory;
          inst.isUiActor = prim.isUi;
          inst.isMirrorInstance = false;
          auto rootTr = Call(RuntimeGameBones::api.componentTransform, prim.animator);
          inst.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charCode, {});
          BindDisplayForSlot(inst, prim.root, prim.animator);
          inst.active = (inst.display != nullptr);
          if (inst.active) {
            Log("[STAGE-LIVE-TAKEOVER] mod=%s slot=%s char=%s path=%s height=%.3f ui=%d story=%d",
                p.id.c_str(), vSlotId.c_str(), charCode.c_str(), prim.path.c_str(),
                inst.metrics.height, int(prim.isUi), int(storyActive || prim.isStory));
          } else {
            inst.root = {};
            inst.animator = {};
          }
        } catch (const std::exception& error) {
          inst.ReleaseDisplay();
          inst.root = {};
          inst.animator = {};
          inst.active = false;
          if (errorBudget++ < 16)
            Log("[STAGE-LIVE-TAKEOVER-GAP] mod=%s slot=%s char=%s reason=%s",
                p.id.c_str(), vSlotId.c_str(), charCode.c_str(), error.what());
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
        m.source = source;
        const bool mNeedsBind =
            !m.display || !m.display->Current() || m.root.Get() != ma.root || m.animator.Get() != ma.animator;
        if (mNeedsBind) {
          leadClaimMutated = true;
          m.ReleaseDisplay();
          try {
            m.root = Ref::Make(ma.root, true);
            m.animator = Ref::Make(ma.animator, true);
            m.isSpawned = false;
            m.isStoryActor = ma.isStory;
            m.isUiActor = ma.isUi;
            m.isMirrorInstance = true;
            auto rootTr = Call(RuntimeGameBones::api.componentTransform, ma.animator);
            m.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charCode, {});
            if (!p.program->rigProfiles.empty())
              m.profile = EiemRigProfile::Evaluate(p.program->rigProfiles, m.metrics);
            BindDisplayForSlot(m, ma.root, ma.animator);
            m.active = (m.display != nullptr);
            if (m.active) {
              Log("[STAGE-LIVE-MIRROR] mod=%s slot=%s char=%s path=%s height=%.3f ui=%d story=%d",
                  p.id.c_str(), vSlotId.c_str(), charCode.c_str(), ma.path.c_str(),
                  m.metrics.height, int(ma.isUi), int(storyActive || ma.isStory));
            } else {
              m.root = {};
              m.animator = {};
            }
          } catch (const std::exception& error) {
            m.ReleaseDisplay();
            m.root = {};
            m.animator = {};
            m.active = false;
            if (errorBudget++ < 16)
              Log("[STAGE-LIVE-MIRROR-GAP] mod=%s slot=%s char=%s reason=%s",
                  p.id.c_str(), vSlotId.c_str(), charCode.c_str(), error.what());
          }
        } else {
          m.isStoryActor = ma.isStory;
          m.isUiActor = ma.isUi;
          m.isMirrorInstance = true;
          m.active = true;
          if (!p.program->rigProfiles.empty() && m.profile.empty())
            m.profile = EiemRigProfile::Evaluate(p.program->rigProfiles, m.metrics);
        }
      }
      return inst.active;
    };

    for (const auto& spec : specs) {
      const auto& slotId = spec.baseSlotId;
      const auto& vSlotId = spec.vSlotId;
      const auto& slotDef = p.program->actorSlots.at(slotId);
      const SlotKey key{p.id, vSlotId};

      // Only populate per-slot stageSlotChoices when a slot declares custom author:* or gamePrefabs.
      // Standard allow_squad + allow_game slots read the shared zero-copy global choices in O(1)!
      if (SlotNeedsPerSlotChoices(slotDef)) {
        auto& storedChoices = RuntimeControls::stageSlotChoices[key];
        auto& seenRev = slotChoicesRevision[key];
        if (seenRev != choicesRevision || storedChoices.empty()) {
          std::vector<EiemControlPanel::StageActorChoice> choices;
          BuildChoicesForSlot(*p.program, slotDef, choices);
          seenRev = choicesRevision;
          if (storedChoices != choices) {
            storedChoices = std::move(choices);
            publish = true;
          }
        }
      } else {
        RuntimeControls::stageSlotChoices.erase(key);
      }

      auto selIt = RuntimeControls::stageSlotSelection.find(key);
      if (selIt == RuntimeControls::stageSlotSelection.end()) {
        selIt = RuntimeControls::stageSlotSelection.emplace(key, slotDef.defaultSource).first;
        publish = true;
      }
      const std::string& source = selIt->second;
      const bool wantLive = activeVirtualSlots.count(vSlotId) != 0;
      // Do NOT retain dead inactive SlotInstances in `slots` after a stage stops;
      // letting `slots` return to empty preserves the O(1) idle fast-path across all hooks!
      if (!wantLive) {
        if (auto existIt = slots.find(key); existIt != slots.end()) {
          existIt->second.ReleaseAll();
        }
        continue;
      }
      aliveSlotKeys.insert(key);
      auto& inst = slots[key];
      const bool sourceChanged = inst.source != source;
      if (sourceChanged) {
        inst.ReleaseAll();
        inst.source = source;
        inst.metrics = {};
        if (spec.isLead) {
          for (const auto& [stId, stDef] : p.program->stages) {
            if (stDef.global || stDef.slots.empty() || stDef.slots.front() != slotId) continue;
            const SlotKey aKey{p.id, VirtualStageKey(stId, spec.groupId)};
            stageAnchors.erase(aKey);
            stageEffectiveAnchors.erase(aKey);
          }
        }
      }

      // In Replace Mode, ONLY the lead slot (first slot of a stage) takes over matching live scene actor(s)
      // via DisplayPose (with per-instance isolated mirrors across World / UI / NPC / Story!).
      const bool allowLiveTakeover = isReplaceMode && spec.isLead;
      if (source.empty() || source == "none" || source == "hidden") {
        inst.ReleaseAll();
        inst.metrics = {};
      } else if (source.rfind("squad:", 0) == 0) {
        const int idx = std::atoi(source.c_str() + 6);
        const SquadEntry* found = nullptr;
        for (const auto& sq : cachedSquad) {
          if (sq.slotIndex == idx && Alive(sq.root.Get()) && Alive(sq.animator.Get())) {
            found = &sq;
            break;
          }
        }
        if (!allowLiveTakeover) {
          if (!inst.isSpawned && (inst.display || !inst.mirrorInstances.empty())) {
            inst.ReleaseMirrors();
            inst.ReleaseDisplay();
          }
          // In Free Mode / companion slots, once a squad:k stand-in has spawned, keep its resolved
          // character stable so switching active operators (1/2/3/4) never triggers 100ms despawn/respawn hitches!
          std::string charCode;
          if (!sourceChanged && inst.isSpawned && inst.gameSpawn && Alive(inst.root.Get()) &&
              !inst.gameSpawn->charId.empty()) {
            charCode = inst.gameSpawn->charId;
          } else {
            charCode = (found && !found->code.empty()) ? found->code : std::string{};
            if (charCode.empty() && !cachedSquad.empty()) charCode = cachedSquad.front().code;
          }
          if (wantLive && !storyActive && !charCode.empty()) {
            EnsureGameStandInSpawned(p, slotDef, charCode, inst, clonesThisFrame);
            inst.active = Alive(inst.root.Get());
            if (inst.active && (!inst.metrics.valid || inst.metrics.height <= 0.1) && FullResourceReload::api.goTransform) {
              try {
                auto rootTr = Call(FullResourceReload::api.goTransform, inst.root.Get());
                if (Alive(rootTr)) inst.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charCode, {});
              } catch (...) {}
            }
          } else {
            inst.ReleaseAll();
            inst.metrics = {};
            inst.metrics.code = charCode;
            inst.active = false;
          }
        } else if (wantLive) {
          auto cIt = !leadClaimMutated ? cachedLeadResults.find(key) : cachedLeadResults.end();
          if (cIt != cachedLeadResults.end() && cIt->second.src == source) {
            syncLeadLiveInstances(inst, vSlotId, source, cIt->second.code, cIt->second.matches);
          } else {
            std::vector<LiveSceneActor> matched;
            std::string sqCode;
            collectLeadMatches(source, key, matched, sqCode);
            syncLeadLiveInstances(inst, vSlotId, source, sqCode, matched);
          }
        } else {
          inst.ReleaseMirrors();
          inst.ReleaseDisplay();
          inst.root = {};
          inst.animator = {};
          inst.active = false;
        }
      } else if (source.rfind("author:", 0) == 0) {
        const auto ref = source.substr(7);
        const std::string prefabId = p.program->actorPrefabs.count(ref) ? ref : ("ActorPrefab" + ref);
        auto pfIt = p.program->actorPrefabs.find(prefabId);
        if (pfIt != p.program->actorPrefabs.end()) {
          if (wantLive && !storyActive) {
            EnsureAuthorPrefabSpawned(p, pfIt->second, inst, clonesThisFrame);
            inst.active = Alive(inst.root.Get());
          } else {
            inst.ReleaseAll();
            inst.metrics = {};
            inst.metrics.authorId = pfIt->second.name;
            inst.active = false;
          }
        }
      } else if (source.rfind("game:", 0) == 0) {
        const auto charId = source.substr(5);
        if (wantLive) {
          if (allowLiveTakeover) {
            bool boundLive = false;
            auto cIt = !leadClaimMutated ? cachedLeadResults.find(key) : cachedLeadResults.end();
            if (cIt != cachedLeadResults.end() && cIt->second.src == source) {
              boundLive = syncLeadLiveInstances(inst, vSlotId, source, charId, cIt->second.matches);
            } else {
              std::vector<LiveSceneActor> matched;
              std::string code;
              collectLeadMatches(source, key, matched, code);
              boundLive = syncLeadLiveInstances(inst, vSlotId, source, charId, matched);
            }
            if (!boundLive && leadCanSpawnSlots.count(vSlotId) != 0 && !storyActive) {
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
              inst.active = false;
            }
          } else if (!storyActive) {
            if (!inst.isSpawned && (inst.display || !inst.mirrorInstances.empty())) {
              inst.ReleaseMirrors();
              inst.ReleaseDisplay();
            }
            EnsureGameStandInSpawned(p, slotDef, charId, inst, clonesThisFrame);
            inst.active = Alive(inst.root.Get());
            if (inst.active && (!inst.metrics.valid || inst.metrics.height <= 0.1) && FullResourceReload::api.goTransform) {
              try {
                auto rootTr = Call(FullResourceReload::api.goTransform, inst.root.Get());
                if (Alive(rootTr)) inst.metrics = RuntimeGameBones::MeasureTransformHierarchy(rootTr, charId, {});
              } catch (...) {}
            }
          } else {
            inst.ReleaseAll();
            inst.metrics = {};
            inst.metrics.code = charId;
            inst.active = false;
          }
        } else {
          inst.ReleaseAll();
          inst.metrics = {};
          inst.metrics.code = charId;
          inst.active = false;
        }
      }

      if (!p.program->rigProfiles.empty()) {
        const auto nextProfile = EiemRigProfile::Evaluate(p.program->rigProfiles, inst.metrics);
        inst.profile = nextProfile;
        if (spec.groupId == 0) {
          if (player.SetSlotProfile(p, slotId, nextProfile)) {
            RuntimeControls::Changed(p.id);
            publish = true;
            Log("[STAGE-SLOT-PROFILE] mod=%s slot=%s source=%s profile=%s",
                p.id.c_str(), vSlotId.c_str(), source.c_str(),
                nextProfile.empty() ? "(default)" : nextProfile.c_str());
          }
        } else {
          auto& storedProf = RuntimeControls::stageExtraSlotProfiles[key];
          if (storedProf != nextProfile) {
            storedProf = nextProfile;
            publish = true;
            Log("[STAGE-SLOT-PROFILE] mod=%s slot=%s source=%s profile=%s",
                p.id.c_str(), vSlotId.c_str(), source.c_str(),
                nextProfile.empty() ? "(default)" : nextProfile.c_str());
          }
        }
      }
    }
  }

  if (RuntimeControls::stageWaitingForLead != nextWaitingForLead) {
    // When a Replace Mode group transitions from waiting (lead absent) -> active (lead hit),
    // restart its timeline from t=0 so animation, camera, and audio start cleanly in sync!
    for (const auto& [aKey, nowWaiting] : nextWaitingForLead) {
      if (nowWaiting) continue;
      auto prevIt = RuntimeControls::stageWaitingForLead.find(aKey);
      if (prevIt == RuntimeControls::stageWaitingForLead.end() || !prevIt->second) continue;
      const auto hashPos = aKey.second.find('#');
      if (hashPos != std::string::npos) {
        extraGroupClocks.erase(aKey);
      } else if (RuntimeControls::controlGraph) {
        for (const auto& pkg : *RuntimeControls::controlGraph) {
          if (pkg.id != aKey.first || !pkg.program) continue;
          auto pIt = RuntimeControls::animations.find(pkg.id);
          if (pIt == RuntimeControls::animations.end()) continue;
          const auto activeTl = pIt->second.ActiveStageTimeline(pkg, aKey.second);
          if (!activeTl.empty()) {
            pIt->second.PlayTimeline(pkg, activeTl);
            RuntimeControls::Changed(pkg.id);
          }
        }
      }
    }
    RuntimeControls::stageWaitingForLead = std::move(nextWaitingForLead);
    publish = true;
  }

  for (auto it = slots.begin(); it != slots.end();) {
    if (!aliveSlotKeys.count(it->first)) {
      it->second.ReleaseAll();
      it = slots.erase(it);
    } else {
      ++it;
    }
  }
  for (auto it = stageAnchors.begin(); it != stageAnchors.end();) {
    if (!aliveAnchorKeys.count(it->first)) it = stageAnchors.erase(it);
    else ++it;
  }
  for (auto it = stageEffectiveAnchors.begin(); it != stageEffectiveAnchors.end();) {
    if (!aliveAnchorKeys.count(it->first)) it = stageEffectiveAnchors.erase(it);
    else ++it;
  }
  liveOwnedAnimators.clear();
  for (const auto& [k, inst] : slots) {
    ForEachSlotInstanceConst(inst, [&](const SlotInstance& si) {
      if (si.active && !si.isSpawned && si.display) {
        if (auto anim = si.animator.Get(); Alive(anim)) {
          liveOwnedAnimators.insert_or_assign(anim,si.animator);
        }
      }
    });
  }
  if (publish) RuntimeControls::PublishPanel();
  if (trackPerf) stagePerf.Add(stagePerf.syncTicks, perfStart);
}

std::array<float, 4> HorizontalYawQuat(const std::array<float, 4>& q) noexcept {
  const auto nq = EiemContactIk::QuatNormalize(q);
  const auto fwd = EiemContactIk::QuatRotate(nq, {0.f, 0.f, 1.f});
  const float len2 = fwd[0] * fwd[0] + fwd[2] * fwd[2];
  if (len2 < 1e-6f) return {0.f, 0.f, 0.f, 1.f};
  const float yawDeg = std::atan2(fwd[0], fwd[2]) * (180.f / 3.14159265358979323846f);
  return EiemContactIk::YawQuat(yawDeg);
}

bool ShouldUseLeadLocalIdentity(const SlotInstance& inst) noexcept {
  if (inst.isSpawned || !inst.display || !api.setLocalPos || !api.setLocalRot) return false;
  // UI preview actors and multi-instance mirrors ALWAYS inherit their own Animator root's
  // position & rotation directly so UI turntable rotation & multi-NPC placement stay exact!
  if (inst.isUiActor || inst.isMirrorInstance) return true;
  return inst.followingTarget &&
         Alive(inst.ownAnimRoot.Get()) &&
         inst.followTargetTransform.Get() == inst.ownAnimRoot.Get() &&
         std::abs(inst.lastTotalOffset[0]) < 1e-4f &&
         std::abs(inst.lastTotalOffset[1]) < 1e-4f &&
         std::abs(inst.lastTotalOffset[2]) < 1e-4f &&
         std::abs(inst.lastTotalYaw) < 1e-3f;
}

bool ResolveStageOrigin(const Package& p, const EiemControlProgram::Program::Stage& stage,
                        const std::string& activeTimelineId, bool followLive,
                        std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                        void*& outFollowTr) noexcept {
  outPos = {0.f, 0.f, 0.f};
  outRot = {0.f, 0.f, 0.f, 1.f};
  outFollowTr = nullptr;
  if (!api.getPos || !api.getRot || !FullResourceReload::api.goTransform) return false;
  const SlotKey stageKey{p.id, stage.id};
  auto& anchorState = stageAnchors[stageKey];
  const bool isReplaceMode = RuntimeControls::StageIsReplaceMode(p.id);
  SlotInstance* activeLeadInst = nullptr;
  if (!stage.slots.empty()) {
    if (auto mainIt = slots.find({p.id, stage.slots.front()}); mainIt != slots.end())
      activeLeadInst = PickActiveLeadInstance(mainIt->second);
  }
  const bool leadIsLiveUi = activeLeadInst && activeLeadInst->isUiActor;
  const bool wantLatched = !followLive && (stage.anchor == "latched" || !isReplaceMode);
  const bool uiLatchStillAlive =
      anchorState.isUiOnly && !isReplaceMode && Alive(anchorState.anchorRoot.Get()) &&
      IsGameObjectActive(anchorState.anchorRoot.Get());
  if (wantLatched && anchorState.latched && !leadIsLiveUi &&
      (!anchorState.isUiOnly || uiLatchStillAlive) && anchorState.timelineId == activeTimelineId) {
    outPos = anchorState.pos;
    outRot = anchorState.rot;
    return true;
  }

  std::set<void*> ownClones;
  for (const auto& [k, inst] : slots) {
    if (inst.isSpawned) {
      if (auto r = inst.root.Get()) ownClones.insert(r);
    }
  }
  for (const auto& [ptr, ref] : retiredSpawnedRoots) {
    if (ref.Get() == ptr) ownClones.insert(ptr);
  }
  auto isActiveGo = [](void* go) noexcept -> bool {
    return RuntimeShapes::ActiveInHierarchy(go);
  };

  bool hasCam = false;
  std::array<float, 3> camPos{0.f, 0.f, 0.f};
  std::array<float, 3> camFwd{0.f, 0.f, 1.f};

  void* targetRoot = nullptr;
  void* targetTr = nullptr;
  void* targetDisplayRootBone = nullptr;
  std::string chosenPath;
  size_t candidateCount = 0;
  bool anchorIsUiOnly = false;

  if (stage.anchor.rfind("ActorSlot", 0) == 0) {
    if (auto it = slots.find({p.id, stage.anchor}); it != slots.end()) {
      if (auto* picked = PickActiveLeadInstance(it->second)) {
        targetRoot = picked->root.Get();
        targetTr = ResolveLiveAnchorTransform(targetRoot, picked->animator.Get());
        anchorIsUiOnly = picked->isUiActor;
        chosenPath = "slot:" + stage.anchor;
      }
    }
  }

  // Priority 0: Anchor directly at the active lead instance (preferring active UI showcase mirror over background World).
  if (!Alive(targetTr) && !stage.slots.empty()) {
    const auto& mainSlotId = stage.slots.front();
    auto mainIt = slots.find({p.id, mainSlotId});
    if (mainIt != slots.end()) {
      if (activeLeadInst && Alive(activeLeadInst->root.Get())) {
        targetRoot = activeLeadInst->root.Get();
        targetTr = ResolveLiveAnchorTransform(targetRoot, activeLeadInst->animator.Get());
        anchorIsUiOnly = activeLeadInst->isUiActor;
        if (activeLeadInst->display) {
          if (auto rIt = activeLeadInst->pathBones.find("Root"); rIt != activeLeadInst->pathBones.end()) {
            if (auto sIt = activeLeadInst->displayToSource.find(rIt->second.Get());
                sIt != activeLeadInst->displayToSource.end())
              targetDisplayRootBone = sIt->second;
          }
        }
        chosenPath = (anchorIsUiOnly ? "main-ui:" : "main-live:") + mainIt->second.source;
      } else if (isReplaceMode && mainIt->second.source.rfind("game:", 0) == 0) {
        void* liveRoot = nullptr;
        void* liveAnim = nullptr;
        std::string livePath;
        bool liveIsUi = false;
        if (FindLiveWorldActor(mainIt->second.source.substr(5), ownClones, liveRoot, liveAnim, livePath,
                               nullptr, true, &liveIsUi)) {
          targetRoot = liveRoot;
          targetTr = ResolveLiveAnchorTransform(liveRoot, liveAnim);
          anchorIsUiOnly = liveIsUi;
          chosenPath = (liveIsUi ? "main-ui:" : "main-live:") + livePath;
        }
      }
    }
  }
  // In Replace Mode, if lead character is NOT in the scene (and policy isn't spawn), never fall back to a random character.
  if (isReplaceMode && !Alive(targetTr) &&
      stage.EffectiveMissingLead(isReplaceMode) != EiemControlProgram::Program::Stage::MissingLead::Spawn)
    return false;

  // Priority 1: Active characters (Overworld + UI showcase) nearest to Camera.main!
  if (!Alive(targetTr)) {
    const auto& fc = EnsureFrameCamera();
    if (fc.hasPos) {
      camPos = fc.pos;
      camFwd = fc.fwd;
      hasCam = true;
    }
    std::set<void*> seen;
    float bestScore = 1e30f;
    auto considerChar = [&](void* rootGo, const std::string& rawPath, bool isUi) {
      if (!Alive(rootGo) || ownClones.count(rootGo) || !seen.insert(rootGo).second) return;
      if (!isActiveGo(rootGo)) return;
      const auto norm = FullResourceReload::NormalizeAssetPath(rawPath);
      if (!isUi && norm.find("/actors/postmodels/characters/chr_") == std::string::npos) return;
      try {
        auto tr = Call(FullResourceReload::api.goTransform, rootGo);
        if (!Alive(tr)) return;
        const auto pos = RuntimeBones::ReadWorldPos(tr, api.getPos);
        if (!std::isfinite(pos[0]) || !std::isfinite(pos[1]) || !std::isfinite(pos[2])) return;
        ++candidateCount;
        const bool vis = HasVisibleSkinRenderer(rootGo);
        float score = vis ? 0.f : 10000.f;
        if (hasCam) {
          const float dx = pos[0] - camPos[0], dy = pos[1] - camPos[1], dz = pos[2] - camPos[2];
          const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
          const float inv = dist > 1e-4f ? (1.f / dist) : 0.f;
          const float align = (dx * camFwd[0] + dy * camFwd[1] + dz * camFwd[2]) * inv;
          score += dist - 4.0f * (std::max)(0.f, align);
        } else if (isUi) {
          score += 500.f;
        }
        if (!Alive(targetTr) || score < bestScore) {
          bestScore = score;
          targetRoot = rootGo;
          targetTr = tr;
          chosenPath = norm;
          anchorIsUiOnly = isUi;
        }
      } catch (...) {}
    };
    for (const auto& sq : cachedSquad) considerChar(sq.root.Get(), sq.path, false);
    for (const auto& [k, live] : FullResourceReload::liveParts) considerChar(live.root.Get(), live.path, false);
    for (const auto& [k, cl] : FullResourceReload::liveControlledClones) considerChar(cl.root.Get(), cl.path, false);
    for (const auto& [k, mt] : FullResourceReload::liveMaterialClones) considerChar(mt.root.Get(), mt.path, false);
    for (const auto& [k, ui] : FullResourceReload::liveUIModels) considerChar(ui.root.Get(), ui.path, true);
  }

  if (!Alive(targetTr)) return false;
  try {
    const bool firstLatch = !anchorState.latched || anchorState.timelineId != activeTimelineId ||
                            anchorState.isUiOnly != anchorIsUiOnly;
    outPos = RuntimeBones::ReadWorldPos(targetTr, api.getPos);
    outRot = HorizontalYawQuat(RuntimeBones::ReadWorldRot(targetTr, api.getRot));
    int anchorLayer = anchorState.anchorLayer;
    uint32_t anchorRenderMask = anchorState.anchorRenderMask;
    std::array<float, 3> anchorScale = anchorState.anchorScale;
    const bool sameRoot = !firstLatch && anchorState.anchorRoot.Get() == targetRoot && anchorLayer >= 0;
    if (!sameRoot) {
      anchorLayer = -1;
      anchorRenderMask = 0;
      anchorScale = {1.f, 1.f, 1.f};
      ResolveActorRenderContext(targetRoot, targetTr, anchorLayer, anchorRenderMask, anchorScale);
    }
    outFollowTr = (followLive || (isReplaceMode && anchorIsUiOnly)) ? targetTr : nullptr;
    anchorState.timelineId = activeTimelineId;
    anchorState.pos = outPos;
    anchorState.rot = outRot;
    anchorState.latched = true;
    anchorState.isUiOnly = anchorIsUiOnly;
    if (anchorState.anchorRoot.Get() != targetRoot)
      anchorState.anchorRoot = Alive(targetRoot) ? Ref::Make(targetRoot, true) : Ref{};
    anchorState.anchorLayer = anchorLayer;
    anchorState.anchorRenderMask = anchorRenderMask;
    anchorState.anchorScale = anchorScale;
    if (firstLatch) {
      auto yawOf = [](const std::array<float, 4>& q) {
        const auto fwd = EiemContactIk::QuatRotate(EiemContactIk::QuatNormalize(q), {0.f, 0.f, 1.f});
        return std::atan2(fwd[0], fwd[2]) * (180.f / 3.14159265358979323846f);
      };
      const float yawDeg = yawOf(outRot);
      float goYawDeg = yawDeg;
      bool sameAsGo = true;
      if (Alive(targetRoot)) {
        try {
          if (auto goTr = Call(FullResourceReload::api.goTransform, targetRoot); Alive(goTr)) {
            sameAsGo = (goTr == targetTr);
            if (!sameAsGo) goYawDeg = yawOf(HorizontalYawQuat(Scalar<std::array<float, 4>>(api.getRot, goTr)));
          }
        } catch (...) {}
      }
      float rootBoneYawDeg = 0.f;
      if (Alive(targetDisplayRootBone) && RuntimeGameBones::api.rotation) {
        try {
          rootBoneYawDeg = yawOf(Scalar<std::array<float, 4>>(RuntimeGameBones::api.rotation, targetDisplayRootBone));
        } catch (...) {}
      }
      Log("[STAGE-ANCHOR] path=%s pos=(%.2f,%.2f,%.2f) yaw=%.1f goYaw=%.1f sameTr=%d rootLocalYaw=%.1f follow=%d ui=%d layer=%d mask=0x%X scale=%.2f candidates=%zu hasCam=%d",
          chosenPath.c_str(), outPos[0], outPos[1], outPos[2], yawDeg, goYawDeg, int(sameAsGo),
          rootBoneYawDeg, int(followLive), int(anchorIsUiOnly), anchorLayer, anchorRenderMask,
          anchorScale[0], candidateCount, int(hasCam));
    }
    return true;
  } catch (...) {
    return false;
  }
}

void PinStagePlacement() noexcept {
  if (!RuntimeShapes::Main() || !api.setPos || !api.setRot || !FullResourceReload::api.goTransform ||
      BaseBlocked() || IsInLoadingOrTransition() || slots.empty()) return;
  const uint64_t perfStart = StagePerfTracker::Now();
  stagePerf.BeginFrame(RuntimeShapes::lastFrame);
  // Refresh live following stage anchors first so companion stand-ins AND stage camera read
  // the lead character's exact post-locomotion world position & heading with zero frame lag.
  if (api.getPos && api.getRot && !followingStageAnchors.empty()) {
    for (const auto& [stageKey, fa] : followingStageAnchors) {
      auto targetTr = fa.targetTransform.Get();
      if (!Alive(targetTr)) continue;
      try {
        const auto livePos = RuntimeBones::ReadWorldPos(targetTr, api.getPos);
        const auto liveRot = HorizontalYawQuat(RuntimeBones::ReadWorldRot(targetTr, api.getRot));
        const auto effPos = EiemContactIk::Add(livePos, EiemContactIk::QuatRotate(liveRot, fa.groupLocalOffset));
        const auto effRot = EiemContactIk::QuatMul(liveRot, EiemContactIk::YawQuat(fa.manualYaw));
        auto& baseA = stageAnchors[stageKey];
        baseA.timelineId = fa.timelineId;
        baseA.pos = livePos;
        baseA.rot = liveRot;
        baseA.latched = true;
        auto& effA = stageEffectiveAnchors[stageKey];
        effA.timelineId = fa.timelineId;
        effA.pos = effPos;
        effA.rot = effRot;
        effA.latched = true;
      } catch (...) {}
    }
  }
  for (auto& [key, primaryInst] : slots) {
    ForEachSlotInstance(primaryInst, [&](SlotInstance& inst) {
      if (!inst.active || !inst.hasWorldPlacement) return;
      void* placementTr = CachedPlacementTransform(inst);
      if (!Alive(placementTr)) return;
      try {
        if (ShouldUseLeadLocalIdentity(inst)) {
          // Lead / UI / Mirror DisplayPose root is a direct child of its own animRoot: keeping local TRS
          // at exact identity guarantees 1:1 zero-lag position & heading inheritance from animRoot.
          const float zeroPos[3]{0.f, 0.f, 0.f};
          const float identRot[4]{0.f, 0.f, 0.f, 1.f};
          RuntimeBones::WriteLocalPosRot(placementTr, zeroPos, identRot);
          return;
        }
        if (inst.followingTarget && api.getPos && api.getRot && Alive(inst.followTargetTransform.Get())) {
          auto targetTr = inst.followTargetTransform.Get();
          const auto livePos = RuntimeBones::ReadWorldPos(targetTr, api.getPos);
          const auto liveRot = HorizontalYawQuat(RuntimeBones::ReadWorldRot(targetTr, api.getRot));
          const std::array<float, 3> scaledOff{
              inst.lastTotalOffset[0] * inst.lastWorldScale[0],
              inst.lastTotalOffset[1] * inst.lastWorldScale[1],
              inst.lastTotalOffset[2] * inst.lastWorldScale[2]};
          const auto worldPos = EiemContactIk::Add(livePos, EiemContactIk::QuatRotate(liveRot, scaledOff));
          const auto worldRot = EiemContactIk::QuatMul(liveRot, EiemContactIk::YawQuat(inst.lastTotalYaw));
          RuntimeBones::WriteWorldPosRot(placementTr, worldPos, worldRot, api.setPos, api.setRot);
          return;
        }
        // Skip redundant Transform writes on stationary stand-ins so cloth inertia stays clean.
        if (api.getPos && api.getRot) {
          const auto curP = RuntimeBones::ReadWorldPos(placementTr, api.getPos);
          const auto curR = RuntimeBones::ReadWorldRot(placementTr, api.getRot);
          const float dp = std::abs(curP[0] - inst.lastWorldPos[0]) +
                           std::abs(curP[1] - inst.lastWorldPos[1]) +
                           std::abs(curP[2] - inst.lastWorldPos[2]);
          const float dot = std::abs(curR[0] * inst.lastWorldRot[0] + curR[1] * inst.lastWorldRot[1] +
                                     curR[2] * inst.lastWorldRot[2] + curR[3] * inst.lastWorldRot[3]);
          if (dp < 1e-4f && dot > 0.99999f) return;
        }
        RuntimeBones::WriteWorldPosRot(placementTr, inst.lastWorldPos, inst.lastWorldRot, api.setPos, api.setRot);
      } catch (...) {}
    });
  }
  stagePerf.Add(stagePerf.pinTicks, perfStart);
  if (stagePerf.activeFrames >= 300) {
    size_t spawnedCnt = 0, totalChains = 0, totalBones = 0;
    for (const auto& [k, si] : slots) {
      if (si.isSpawned) ++spawnedCnt;
      totalChains += si.cloth.size();
      totalBones += si.spawnClothBones.size();
    }
    stagePerf.MaybeFlush(slots.size(), spawnedCnt, totalChains, totalBones);
  }
}

bool ResolveExtraGroupOrigin(const Package& p, const EiemControlProgram::Program::Stage& stage,
                             const std::string& activeTimelineId, int groupId, int ordinal,
                             bool isReplaceMode, bool followLive, bool hasGroup0Origin, void* group0FollowTr,
                             const std::array<float, 3>& group0Pos, const std::array<float, 4>& group0Rot,
                             std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                             void*& outFollowTr, std::array<float, 3>& outGroupLocalOffset) noexcept {
  outFollowTr = nullptr;
  outGroupLocalOffset = {0.f, 0.f, 0.f};
  const SlotKey stageKey{p.id, VirtualStageKey(stage.id, groupId)};
  auto& anchorState = stageAnchors[stageKey];
  SlotInstance* activeLeadInst = nullptr;
  if (!stage.slots.empty()) {
    const auto vMain = VirtualSlotKey(stage.slots.front(), groupId);
    if (auto mainIt = slots.find({p.id, vMain}); mainIt != slots.end())
      activeLeadInst = PickActiveLeadInstance(mainIt->second);
  }
  const bool leadIsLiveUi = activeLeadInst && activeLeadInst->isUiActor;
  const bool wantLatched = !followLive && (stage.anchor == "latched" || !isReplaceMode);
  const bool uiLatchStillAlive =
      anchorState.isUiOnly && !isReplaceMode && Alive(anchorState.anchorRoot.Get()) &&
      IsGameObjectActive(anchorState.anchorRoot.Get());
  if (wantLatched && anchorState.latched && !leadIsLiveUi &&
      (!anchorState.isUiOnly || uiLatchStillAlive) && anchorState.timelineId == activeTimelineId) {
    outPos = anchorState.pos;
    outRot = anchorState.rot;
    return true;
  }
  const bool firstLatch = !anchorState.latched || anchorState.timelineId != activeTimelineId ||
                          anchorState.isUiOnly != leadIsLiveUi;
  // Priority 1: If this extra group's own primary/main character is live in the scene (World or UI), anchor right at her feet!
  if (activeLeadInst && Alive(activeLeadInst->root.Get())) {
    try {
      auto targetRoot = activeLeadInst->root.Get();
      auto tr = ResolveLiveAnchorTransform(targetRoot, activeLeadInst->animator.Get());
      if (Alive(tr)) {
        outPos = RuntimeBones::ReadWorldPos(tr, api.getPos);
        outRot = HorizontalYawQuat(RuntimeBones::ReadWorldRot(tr, api.getRot));
        const bool uiOnly = activeLeadInst->isUiActor;
        int anchorLayer = anchorState.anchorLayer;
        uint32_t anchorRenderMask = anchorState.anchorRenderMask;
        std::array<float, 3> anchorScale = anchorState.anchorScale;
        const bool sameRoot = !firstLatch && anchorState.anchorRoot.Get() == targetRoot && anchorLayer >= 0;
        if (!sameRoot) {
          anchorLayer = -1;
          anchorRenderMask = 0;
          anchorScale = {1.f, 1.f, 1.f};
          ResolveActorRenderContext(targetRoot, tr, anchorLayer, anchorRenderMask, anchorScale);
        }
        outFollowTr = (followLive || (isReplaceMode && uiOnly)) ? tr : nullptr;
        anchorState.timelineId = activeTimelineId;
        anchorState.pos = outPos;
        anchorState.rot = outRot;
        anchorState.latched = true;
        anchorState.isUiOnly = uiOnly;
        if (anchorState.anchorRoot.Get() != targetRoot)
          anchorState.anchorRoot = Ref::Make(targetRoot, true);
        anchorState.anchorLayer = anchorLayer;
        anchorState.anchorRenderMask = anchorRenderMask;
        anchorState.anchorScale = anchorScale;
        if (firstLatch) {
          Log("[STAGE-ANCHOR-GROUP] group=%d mode=%s source=%s pos=(%.2f,%.2f,%.2f)",
              groupId, uiOnly ? "live-ui" : "live-main", activeLeadInst->source.c_str(),
              outPos[0], outPos[1], outPos[2]);
        }
        return true;
      }
    } catch (...) {}
  }
  // In Replace Mode (when missing_lead != Spawn), NEVER place an extra group side-by-side next to Group 0!
  if (isReplaceMode &&
      stage.EffectiveMissingLead(isReplaceMode) != EiemControlProgram::Program::Stage::MissingLead::Spawn) {
    return false;
  }
  if (!hasGroup0Origin) {
    // Independent Free-Mode extra group while Group 0 is stopped: anchor in front of Camera.main.
    std::array<float, 3> camPos{}, camFwd{0.f, 0.f, 1.f}, camRight{1.f, 0.f, 0.f};
    if (!TryGetCameraTransform(camPos, camFwd, camRight)) return false;
    outPos = {camPos[0] + camFwd[0] * 3.0f, camPos[1] - 1.2f, camPos[2] + camFwd[2] * 3.0f};
    float snappedY = outPos[1];
    if (RuntimeStageGizmo::SampleGroundY(outPos[0], camPos[1], outPos[2], CollectExcludedGroundTransforms(), snappedY))
      outPos[1] = snappedY;
    const float faceYaw = std::atan2(-camFwd[0], -camFwd[2]) * (180.f / 3.14159265358979323846f);
    outRot = EiemContactIk::YawQuat(faceYaw);
    anchorState = {activeTimelineId, outPos, outRot, true};
    if (firstLatch) {
      Log("[STAGE-ANCHOR-GROUP] group=%d mode=camera-front pos=(%.2f,%.2f,%.2f)",
          groupId, outPos[0], outPos[1], outPos[2]);
    }
    return true;
  }
  // Otherwise place side-by-side along Group 0's local X axis with formation-width spacing!
  float minX = 0.f, maxX = 0.f;
  for (const auto& sId : stage.slots) {
    if (auto sIt = p.program->actorSlots.find(sId); sIt != p.program->actorSlots.end()) {
      minX = (std::min)(minX, sIt->second.offset[0]);
      maxX = (std::max)(maxX, sIt->second.offset[0]);
    }
  }
  const float minByCount = stage.slots.size() <= 1 ? 1.8f : (1.2f * float(stage.slots.size()));
  const float spacing = std::clamp((std::max)(minByCount, (maxX - minX) + 1.4f), 1.8f, 12.0f);
  const float sideSign = (ordinal % 2 == 1) ? 1.0f : -1.0f;
  const float sideDist = float((ordinal + 1) / 2) * spacing;
  outGroupLocalOffset = {sideSign * sideDist, 0.f, 0.f};
  outPos = EiemContactIk::Add(group0Pos, EiemContactIk::QuatRotate(group0Rot, outGroupLocalOffset));
  outRot = group0Rot;
  outFollowTr = followLive ? group0FollowTr : nullptr;
  StageAnchorState nextAnchor{activeTimelineId, outPos, outRot, true};
  if (auto g0It = stageAnchors.find({p.id, stage.id}); g0It != stageAnchors.end()) {
    nextAnchor.isUiOnly = g0It->second.isUiOnly;
    nextAnchor.anchorRoot = g0It->second.anchorRoot;
    nextAnchor.anchorLayer = g0It->second.anchorLayer;
    nextAnchor.anchorRenderMask = g0It->second.anchorRenderMask;
    nextAnchor.anchorScale = g0It->second.anchorScale;
  }
  anchorState = std::move(nextAnchor);
  if (firstLatch) {
    Log("[STAGE-ANCHOR-GROUP] group=%d mode=side-by-side offset=%.2fm pos=(%.2f,%.2f,%.2f)",
        groupId, sideSign * sideDist, outPos[0], outPos[1], outPos[2]);
  }
  return true;
}

void EnsureSlotClothBound(SlotInstance& inst, const std::set<void*>& keyedSources) noexcept {
  if (!inst.active) return;
  try {
    if (!inst.isSpawned && inst.display && inst.display->Current()) {
      auto rootGo = inst.root.Get();
      auto anim = inst.animator.Get();
      if (!Alive(rootGo) || !Alive(anim) || !RuntimeGameBones::api.componentTransform) return;
      if (!inst.clothBound) {
        auto animRoot = Call(RuntimeGameBones::api.componentTransform, anim);
        if (!Alive(animRoot)) return;
        inst.cloth = GameAnimationCloth::Collect(
            rootGo, animRoot,
            [anim](void* bone) {
              return RuntimeGameBones::ParentComponent(bone, RuntimeGameBones::api.animatorType.Get()) == anim;
            },
            RuntimeGameBones::originalMagicaCloth != nullptr);
        inst.clothBound = true;
        inst.clothLogged = false;
        inst.lastKeyedSources.clear();
      }
      if (!inst.clothLogged || inst.lastKeyedSources != keyedSources) {
        inst.lastKeyedSources = keyedSources;
        inst.displayClothBones.clear();
        inst.displayClothOutputs.clear();
        inst.displaySolved.clear();
        size_t beyondTotal = 0, beyondVanilla = 0, beyondEligible = 0, beyondRunning = 0, magicaTotal = 0;
        for (size_t i = 0; i < inst.cloth.size(); ++i) {
          auto& chain = inst.cloth[i];
          // A DisplayPose stage slot drives the whole actor rig; include every cloth chain on
          // the actor (even vanilla hair/cape/lantern roots attached above keyed bones).
          chain.affected = true;
          bool hasKeys = false;
          for (void* src : keyedSources) {
            if (!GameAnimationCloth::MayMove(chain, src)) continue;
            hasKeys = true;
            inst.displayClothOutputs[src].push_back(i);
          }
          chain.eligible = !hasKeys;
          if (!chain.eligible) {
            GameAnimationCloth::RestoreStageOverride(chain);
            GameAnimationCloth::Restore(chain);
          }
          if (chain.backend == GameAnimationCloth::Backend::Beyond) {
            ++beyondTotal;
            if (!chain.authored) ++beyondVanilla;
            if (chain.eligible) ++beyondEligible;
            if (GameAnimationCloth::Running(chain)) ++beyondRunning;
          } else {
            ++magicaTotal;
          }
        }
        for (const auto& [source, node] : inst.display->nodes) {
          if (keyedSources.count(source)) continue;
          const bool ownedByAuthorRule = RuntimeBones::bones.count(source) != 0;
          for (size_t i = 0; i < inst.cloth.size(); ++i) {
            if (!inst.cloth[i].affected) continue;
            if (GameAnimationCloth::MayMove(inst.cloth[i], source) ||
                (!ownedByAuthorRule && GameAnimationCloth::IsClothRoot(inst.cloth[i], source)))
              inst.displayClothBones[source].push_back(i);
          }
        }
        if (!inst.clothLogged) {
          inst.clothLogged = true;
          Log("[STAGE-CLOTH-BIND] mode=display source=%s chains=%zu beyond=%zu vanilla=%zu eligible=%zu running=%zu magica=%zu displayBones=%zu displayOutputs=%zu canProject=%d",
              inst.source.c_str(), inst.cloth.size(), beyondTotal, beyondVanilla, beyondEligible, beyondRunning,
              magicaTotal, inst.displayClothBones.size(), inst.displayClothOutputs.size(),
              int(GameAnimationCloth::CanProject()));
        }
      }
    } else if (inst.isSpawned) {
      auto rootGo = inst.root.Get();
      if (!Alive(rootGo) || !FullResourceReload::api.goTransform) return;
      if (!inst.clothBound) {
        auto rootTr = Call(FullResourceReload::api.goTransform, rootGo);
        if (!Alive(rootTr)) return;
        inst.cloth = GameAnimationCloth::Collect(
            rootGo, rootTr, [](void*) { return true; },
            RuntimeGameBones::originalMagicaCloth != nullptr);
        inst.clothBound = true;
        inst.clothLogged = false;
        inst.lastKeyedSources.clear();
      }
      if (!inst.clothLogged || inst.lastKeyedSources != keyedSources) {
        inst.lastKeyedSources = keyedSources;
        inst.spawnClothBones.clear();
        size_t beyondTotal = 0, beyondVanilla = 0, beyondEligible = 0, beyondRunning = 0, magicaTotal = 0;
        for (auto& chain : inst.cloth) {
          const bool hasKeys = std::any_of(keyedSources.begin(), keyedSources.end(), [&](void* tr) {
            return GameAnimationCloth::MayMove(chain, tr);
          });
          chain.affected = true;
          chain.eligible = !hasKeys;
          if (!chain.eligible) {
            GameAnimationCloth::RestoreStageOverride(chain);
            GameAnimationCloth::Restore(chain);
          }
          if (chain.backend == GameAnimationCloth::Backend::Beyond) {
            ++beyondTotal;
            if (!chain.authored) ++beyondVanilla;
            if (chain.eligible) ++beyondEligible;
            if (GameAnimationCloth::Running(chain)) ++beyondRunning;
          } else {
            ++magicaTotal;
          }
        }
        for (const auto& [tr, restPose] : inst.restPosesByTransform) {
          if (!Alive(tr) || keyedSources.count(tr) || RuntimeBones::bones.count(tr)) continue;
          std::vector<size_t> chains;
          uint64_t chainMask = 0;
          bool hasVanilla = false;
          for (size_t i = 0; i < inst.cloth.size(); ++i) {
            if (GameAnimationCloth::MayMove(inst.cloth[i], tr) ||
                GameAnimationCloth::IsClothRoot(inst.cloth[i], tr)) {
              chains.push_back(i);
              if (i < 64) chainMask |= (1ull << i);
              if (!inst.cloth[i].authored) hasVanilla = true;
            }
          }
          if (!chains.empty()) {
            inst.spawnClothBones.push_back({Ref::Make(tr, false), restPose, !hasVanilla, chainMask, std::move(chains)});
          }
        }
        if (!inst.clothLogged) {
          inst.clothLogged = true;
          Log("[STAGE-CLOTH-BIND] mode=spawned source=%s chains=%zu beyond=%zu vanilla=%zu eligible=%zu running=%zu magica=%zu spawnBones=%zu",
              inst.source.c_str(), inst.cloth.size(), beyondTotal, beyondVanilla, beyondEligible,
              beyondRunning, magicaTotal, inst.spawnClothBones.size());
        }
      }
    }
  } catch (const std::exception& error) {
    if (errorBudget++ < 16)
      Log("[STAGE-CLOTH-GAP] bind source=%s reason=%s", inst.source.c_str(), error.what());
  }
}

bool HasActiveClothSlots() noexcept {
  if (BaseBlocked() || slots.empty()) return false;
  for (const auto& [key, primaryInst] : slots) {
    bool found = false;
    ForEachSlotInstanceConst(primaryInst, [&](const SlotInstance& inst) {
      if (inst.active && !inst.cloth.empty()) found = true;
    });
    if (found) return true;
  }
  return false;
}

void InvalidateClothForAnimator(void* animator) noexcept {
  if (!animator) return;
  for (auto& [key, primaryInst] : slots) {
    ForEachSlotInstance(primaryInst, [&](SlotInstance& inst) {
      if (inst.animator.Get() != animator) return;
      if (RuntimeShapes::managedAlive) {
        for (auto& chain : inst.cloth) {
          try { GameAnimationCloth::RestoreStageOverride(chain); } catch (...) {}
          try { GameAnimationCloth::Restore(chain); } catch (...) {}
        }
        if (inst.isSpawned && Alive(inst.root.Get())) {
          try { GameAnimationCloth::ConfigureStandInCloth(inst.root.Get()); } catch (...) {}
        }
      }
      inst.cloth.clear();
      inst.spawnClothBones.clear();
      inst.clothBound = false;
      inst.clothLogged = false;
      inst.clothDiagFrames = 0;
      inst.clothDiagLogged = false;
      inst.displayClothBones.clear();
      inst.displayClothOutputs.clear();
      inst.lastKeyedSources.clear();
      inst.displaySolved.clear();
      inst.clothBoundClip.clear();
      inst.displayClothReported[0] = false;
      inst.displayClothReported[1] = false;
    });
  }
}

void PrepareSlotClothProjection(SlotInstance& inst,
                                GameAnimationCloth::Projection& projection,
                                std::set<void*>& alreadyProjected) {
  if (!inst.display || !inst.display->Current() || inst.lastSourcePoses.empty()) return;
  RuntimeGameBones::ProjectDisplayCloth(
      inst.animator.Get(), inst.display.get(), inst.cloth, inst.displayClothBones, inst.displayClothOutputs, projection,
      [&](void* /*animRoot*/, const auto& emit) {
        for (const auto& [source, pose] : inst.lastSourcePoses) {
          auto nodeIt = inst.display->nodes.find(source);
          if (nodeIt != inst.display->nodes.end() && nodeIt->second.source.Get() == source)
            emit(source, nodeIt->second.source, pose);
        }
      },
      true, &alreadyProjected);
}

double SampleRotDeltaDeg(const EiemAuthorBoneAnimation::TransformSample& a,
                         const EiemAuthorBoneAnimation::TransformSample& b) noexcept {
  auto norm = [](double x, double y, double z, double w, std::array<double, 4>& out) -> bool {
    const double len = std::sqrt(x * x + y * y + z * z + w * w);
    if (!(len > 1e-9) || !std::isfinite(len)) return false;
    out = {x / len, y / len, z / len, w / len};
    return true;
  };
  std::array<double, 4> qa{}, qb{};
  if (!norm(a[3], a[4], a[5], a[6], qa) || !norm(b[3], b[4], b[5], b[6], qb)) return 0.0;
  const double dot = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3];
  return 2.0 * std::acos(std::clamp(std::abs(dot), 0.0, 1.0)) * (180.0 / 3.14159265358979323846);
}

void LogStageClothDiag(const char* mode, const std::string& slotId, const SlotInstance& inst,
                       size_t vanillaBones, size_t vanillaMoved, double vanillaMaxDeg,
                       size_t authoredBones, size_t authoredMoved, double authoredMaxDeg) noexcept {
  size_t vanillaTot = 0, vanillaRun = 0, vanillaProcEn = 0, vanillaBehEn = 0;
  size_t authoredTot = 0, authoredRun = 0;
  size_t camCull = 0, lodCull = 0, distCull = 0, skipWrite = 0;
  int32_t maxUpdateMode = -1;
  float minSim = 1.f, minBlend = 1.f;
  float minTdSim = 1.f, minTdFade = 1.f, minTdBlend = 1.f;
  bool anyVanilla = false, anyTd = false;
  for (const auto& chain : inst.cloth) {
    if (chain.backend != GameAnimationCloth::Backend::Beyond) continue;
    const auto d = GameAnimationCloth::InspectChain(chain);
    if (chain.authored) {
      ++authoredTot;
      if (d.running) ++authoredRun;
    } else {
      ++vanillaTot;
      if (d.running) ++vanillaRun;
      if (d.processEnabled) ++vanillaProcEn;
      if (d.behaviourEnabled) ++vanillaBehEn;
      if (d.updateMode > maxUpdateMode) maxUpdateMode = d.updateMode;
      if (!anyVanilla || d.simulate < minSim) minSim = d.simulate;
      if (!anyVanilla || d.blend < minBlend) minBlend = d.blend;
      anyVanilla = true;
      if (d.hasTeamData) {
        if (!anyTd || d.tdSimulate < minTdSim) minTdSim = d.tdSimulate;
        if (!anyTd || d.tdLodFade < minTdFade) minTdFade = d.tdLodFade;
        if (!anyTd || d.tdBlend < minTdBlend) minTdBlend = d.tdBlend;
        anyTd = true;
      }
    }
    if (d.camCulled) ++camCull;
    if (d.lodCulled) ++lodCull;
    if (d.distCulled) ++distCull;
    if (d.skipWrite) ++skipWrite;
  }
  Log("[STAGE-CLOTH-DIAG] mode=%s slot=%s source=%s vanilla=%zu/%zu(en=%zu,beh=%zu,uMode=%d) authored=%zu/%zu camCull=%zu lodCull=%zu distCull=%zu skipWrite=%zu minSim=%.3f minBlend=%.3f tdSim=%.3f tdFade=%.3f tdBlend=%.3f vMove=%zu/%zu(%.2fdeg) aMove=%zu/%zu(%.2fdeg)",
      mode, slotId.c_str(), inst.source.c_str(),
      vanillaRun, vanillaTot, vanillaProcEn, vanillaBehEn, int(maxUpdateMode),
      authoredRun, authoredTot,
      camCull, lodCull, distCull, skipWrite,
      anyVanilla ? minSim : -1.f, anyVanilla ? minBlend : -1.f,
      anyTd ? minTdSim : -1.f, anyTd ? minTdFade : -1.f, anyTd ? minTdBlend : -1.f,
      vanillaMoved, vanillaBones, vanillaMaxDeg,
      authoredMoved, authoredBones, authoredMaxDeg);
}

bool spawnDiagPending = false;

bool NeedSpawnClothDiag() noexcept { return spawnDiagPending && settings.DetailedDiagnostics(); }

// Runs immediately after BeyondDynamicBone WriteDoubleBufferTransform / WriteTransform completes
// on the single diagnostic frame (frame 60) BEFORE OnEarlyClothUpdate RestoreTransformJob!
void SampleSpawnClothDiag() noexcept {
  if (!spawnDiagPending) return;
  spawnDiagPending = false;
  if (!RuntimeShapes::managedAlive || slots.empty()) return;
  for (auto& [key, inst] : slots) {
    if (!inst.active || !inst.isSpawned || inst.cloth.empty() || inst.clothDiagLogged || inst.clothDiagFrames < 60)
      continue;
    inst.clothDiagLogged = true;
    size_t vBones = 0, vMoved = 0, aBones = 0, aMoved = 0;
    double vMaxDeg = 0.0, aMaxDeg = 0.0;
    for (const auto& entry : inst.spawnClothBones) {
      auto tr = entry.tr.Get();
      if (!Alive(tr)) continue;
      try {
        const auto cur = RuntimeGameBones::ReadPose(tr);
        const double deg = SampleRotDeltaDeg(cur, entry.rest);
        if (entry.authored) {
          ++aBones;
          if (deg > 0.25) ++aMoved;
          if (deg > aMaxDeg) aMaxDeg = deg;
        } else {
          ++vBones;
          if (deg > 0.25) ++vMoved;
          if (deg > vMaxDeg) vMaxDeg = deg;
        }
      } catch (...) {}
    }
    LogStageClothDiag("spawned", key.second, inst, vBones, vMoved, vMaxDeg, aBones, aMoved, aMaxDeg);
  }
}

void PrepareClothFrame(GameAnimationCloth::Projection& next, std::optional<bool>& project, int frame) noexcept {
  using namespace GameAnimationCloth;
  if (BaseBlocked() || slots.empty()) return;
  const uint64_t perfStart = StagePerfTracker::Now();
  stagePerf.BeginFrame(frame);
  std::set<void*> alreadyProjected;
  for (const auto& input : next.inputs) {
    if (auto tr = input.transform.Get()) alreadyProjected.insert(tr);
  }
  for (auto& [key, primaryInst] : slots) {
    ForEachSlotInstance(primaryInst, [&](SlotInstance& inst) {
    if (!inst.active || inst.cloth.empty()) return;
    const bool fresh = inst.lastPoseFrame >= 0 && (frame - inst.lastPoseFrame) <= 2;
    if (!inst.isSpawned && inst.display) {
      if (!fresh || !inst.display->Current() || inst.lastSourcePoses.empty()) {
        for (auto& chain : inst.cloth) {
          if (chain.backend == next.backend) RestoreStageOverride(chain);
        }
        return;
      }
      bool hasAffected = false;
      for (auto& chain : inst.cloth) {
        if (chain.backend != next.backend || !chain.affected) continue;
        hasAffected = true;
        try { ApplyStageOverride(chain, false); } catch (const std::exception& error) {
          if (errorBudget++ < 16)
            Log("[STAGE-CLOTH-GAP] override display slot=%s reason=%s", key.second.c_str(), error.what());
        }
      }
      if (!hasAffected) return;
      try {
        if (!project) project = next.backend == Backend::Beyond ? CanProject() : magicaProjectionReady;
        if (*project) PrepareSlotClothProjection(inst, next, alreadyProjected);
      } catch (const std::exception& error) {
        if (errorBudget++ < 16)
          Log("[STAGE-CLOTH-GAP] prepare display slot=%s reason=%s", key.second.c_str(), error.what());
      }
      return;
    }
    if (inst.isSpawned) {
      if (!RuntimeControls::stageStandInClothEnabled) {
        for (auto& chain : inst.cloth) {
          if (chain.backend != next.backend) continue;
          try { RestoreStageOverride(chain); } catch (...) {}
          if (api.setBehaviourEnabled && Alive(chain.component.Get())) {
            try {
              unsigned char off = 0;
              void* args[] = {&off};
              Call(api.setBehaviourEnabled, chain.component.Get(), args);
            } catch (...) {}
          }
        }
        inst.standInClothDisabled = true;
        return;
      }
      if (inst.standInClothDisabled) {
        inst.standInClothDisabled = false;
        if (api.setBehaviourEnabled) {
          unsigned char on = 1;
          void* args[] = {&on};
          for (auto& chain : inst.cloth) {
            if (Alive(chain.component.Get())) {
              try { Call(api.setBehaviourEnabled, chain.component.Get(), args); } catch (...) {}
            }
          }
        }
      }
      // Arm post-WriteDoubleBufferTransform diagnostic sampling on frame 60 (measured AFTER
      // BeyondDynamicBone writes solved physics, BEFORE OnEarlyClothUpdate RestoreTransformJob!).
      if (settings.DetailedDiagnostics() && fresh && next.backend == Backend::Beyond &&
          !inst.clothDiagLogged && ++inst.clothDiagFrames >= 60) {
        spawnDiagPending = true;
      }
      for (auto& chain : inst.cloth) {
        if (chain.backend != next.backend) continue;
        try {
          if (fresh) ApplyStageOverride(chain, true);
          else RestoreStageOverride(chain);
        } catch (const std::exception& error) {
          chain.eligible = false;
          try { RestoreStageOverride(chain); Restore(chain); } catch (...) {}
          if (errorBudget++ < 16)
            Log("[STAGE-CLOTH-GAP] update spawned slot=%s reason=%s", key.second.c_str(), error.what());
        }
      }
      // Spawned stand-ins have no AnimatorController resetting unkeyed cloth bones each frame.
      // Restore unkeyed running-chain cloth bones to prefab rest pose right before ReadTransform
      // using zero-boxing WriteLocalPosRot (cloth physics never modifies scale!).
      if (fresh && next.backend == Backend::Beyond && !inst.spawnClothBones.empty()) {
        uint64_t runningMask = 0;
        bool anyHighRunning = false;
        for (size_t cIdx = 0; cIdx < inst.cloth.size(); ++cIdx) {
          if (inst.cloth[cIdx].backend == Backend::Beyond &&
              inst.cloth[cIdx].stageOverride && inst.cloth[cIdx].stageOverride->runningSynced) {
            if (cIdx < 64) runningMask |= (1ull << cIdx);
            else anyHighRunning = true;
          }
        }
        if (runningMask != 0 || anyHighRunning) {
          try {
            RuntimeBones::BindMethods();
            const bool hasAuthorBones = !RuntimeBones::bones.empty();
            for (const auto& entry : inst.spawnClothBones) {
              bool anyRunning = (entry.chainMask & runningMask) != 0;
              if (!anyRunning && anyHighRunning) {
                for (size_t cIdx : entry.chains) {
                  if (cIdx >= 64 && cIdx < inst.cloth.size() && inst.cloth[cIdx].backend == Backend::Beyond &&
                      inst.cloth[cIdx].stageOverride && inst.cloth[cIdx].stageOverride->runningSynced) {
                    anyRunning = true;
                    break;
                  }
                }
              }
              if (!anyRunning) continue;
              auto tr = entry.tr.Get();
              if (!Alive(tr)) continue;
              if (hasAuthorBones && RuntimeBones::bones.count(tr)) continue;
              if (RuntimeGlobalBonePoses::OwnsTransform(tr)) continue;
              RuntimeBones::WriteLocalPosRot(tr, entry.rest.data(), entry.rest.data() + 3);
            }
          } catch (...) {}
        }
      }
    }
    });
  }
  stagePerf.Add(stagePerf.clothTicks, perfStart);
}

void PublishClothFrame(const GameAnimationCloth::Projection& next, int frame) noexcept {
  (void)frame;
  if (!next.wrote || next.failed || slots.empty()) return;
  const int bIdx = next.backend == GameAnimationCloth::Backend::Beyond ? 0 : 1;
  for (auto& [key, primaryInst] : slots) {
    ForEachSlotInstance(primaryInst, [&](SlotInstance& inst) {
    if (!inst.active || inst.isSpawned || !inst.display || !inst.display->Current()) return;
    try {
      const size_t copied = RuntimeGameBones::CopyDisplayClothOutputs(
          inst.display.get(), true, next.outputs, inst.displaySolved,
          inst.displayClothBones, &inst.displayClothOutputs);
      if (copied > 0 && !inst.displayClothReported[bIdx]) {
        inst.displayClothReported[bIdx] = true;
        Log("[STAGE-CLOTH-DISPLAY] slot=%s source=%s backend=%s solvedCopied=%zu inputs=%zu outputs=%zu weights=%zu",
            key.second.c_str(), inst.source.c_str(),
            bIdx == 0 ? "BeyondDynamicBone" : "MagicaCloth",
            copied, next.inputs.size(), next.outputs.size(), next.weights.size());
      }
      if (settings.DetailedDiagnostics() && bIdx == 0 && !inst.clothDiagLogged && ++inst.clothDiagFrames == 60) {
        inst.clothDiagLogged = true;
        std::map<void*, const EiemAuthorBoneAnimation::TransformSample*> inputMap;
        for (const auto& in : next.inputs) {
          if (auto tr = in.transform.Get()) inputMap.emplace(tr, &in.pose);
        }
        size_t vBones = 0, vMoved = 0, aBones = 0, aMoved = 0;
        double vMaxDeg = 0.0, aMaxDeg = 0.0;
        auto accumBone = [&](void* source, const std::vector<size_t>& chains) {
          auto sIt = inst.displaySolved.find(source);
          auto iIt = inputMap.find(source);
          if (sIt == inst.displaySolved.end() || iIt == inputMap.end()) return;
          bool hasVanilla = false;
          for (size_t cIdx : chains) {
            if (cIdx < inst.cloth.size() && !inst.cloth[cIdx].authored) { hasVanilla = true; break; }
          }
          const double deg = SampleRotDeltaDeg(sIt->second, *iIt->second);
          if (hasVanilla) {
            ++vBones;
            if (deg > 0.25) ++vMoved;
            if (deg > vMaxDeg) vMaxDeg = deg;
          } else {
            ++aBones;
            if (deg > 0.25) ++aMoved;
            if (deg > aMaxDeg) aMaxDeg = deg;
          }
        };
        for (const auto& [source, chains] : inst.displayClothBones) accumBone(source, chains);
        for (const auto& [source, chains] : inst.displayClothOutputs) accumBone(source, chains);
        LogStageClothDiag("display", key.second, inst, vBones, vMoved, vMaxDeg, aBones, aMoved, aMaxDeg);
      }
    } catch (const std::exception& error) {
      if (errorBudget++ < 16)
        Log("[STAGE-CLOTH-GAP] publish display slot=%s reason=%s", key.second.c_str(), error.what());
    }
    });
  }
}

bool ToggleExtraGroupPause(const std::string& pkgId, const std::string& vStageKey) noexcept {
  auto it = extraGroupClocks.find({pkgId, vStageKey});
  if (it == extraGroupClocks.end()) return false;
  it->second.paused = !it->second.paused;
  return true;
}

bool SeekExtraGroup(const std::string& pkgId, const std::string& vStageKey, double seconds) noexcept {
  if (!std::isfinite(seconds)) return false;
  auto it = extraGroupClocks.find({pkgId, vStageKey});
  if (it == extraGroupClocks.end()) return false;
  it->second.time = it->second.duration > 0.0 ? std::clamp(seconds, 0.0, it->second.duration) : 0.0;
  it->second.seekPending = true;
  it->second.audioSynced = false;
  return true;
}

void FillExtraGroupClockSnapshot(
    std::map<std::pair<std::string, std::string>, EiemControlPanel::Snapshot::Timeline>& out) noexcept {
  out.clear();
  for (const auto& [key, clk] : extraGroupClocks) {
    out.emplace(key, EiemControlPanel::Snapshot::Timeline{clk.timelineId, clk.time, clk.duration, clk.paused, {}});
  }
}

void AdvanceExtraGroups(double elapsed) noexcept {
  if (RuntimeControls::stageExtraGroups.empty() && extraGroupClocks.empty()) return;
  if (!RuntimeControls::controlGraph || BaseBlocked()) {
    extraGroupClocks.clear();
    return;
  }
  const bool storyActive = RuntimeControls::ProtectNativeAnimation();
  const bool loadingNow = IsInLoadingOrTransition();
  std::set<SlotKey> aliveClocks;
  bool finishedAny = false;
  bool tickedAny = false;
  for (const auto& p : *RuntimeControls::controlGraph) {
    if (!p.program || p.program->stages.empty()) continue;
    auto playerIt = RuntimeControls::animations.find(p.id);
    if (playerIt == RuntimeControls::animations.end()) continue;
    const auto& player = playerIt->second;
    const auto& values = RuntimeControls::EffectiveValues(p.id);
    const bool isReplace = RuntimeControls::StageIsReplaceMode(p.id);
    for (const auto& [stageId, stage] : p.program->stages) {
      if (storyActive &&
          stage.EffectiveInStory(isReplace) == EiemControlProgram::Program::Stage::StoryPolicy::Yield)
        continue;
      for (int g : StageGroupIds(p.id, stageId)) {
        if (g <= 0) continue;
        const auto vStageKey = VirtualStageKey(stageId, g);
        const auto tlId = RuntimeControls::StageGroupTimelineId(p.id, vStageKey);
        if (tlId.empty()) continue;
        auto tlIt = p.program->timelines.find(tlId);
        if (tlIt == p.program->timelines.end()) continue;
        const SlotKey cKey{p.id, vStageKey};
        const bool waitingLead = [&]() {
          auto wIt = RuntimeControls::stageWaitingForLead.find(cKey);
          return wIt != RuntimeControls::stageWaitingForLead.end() && wIt->second;
        }();
        auto& clock = extraGroupClocks[cKey];
        if (clock.timelineId != tlId || clock.controlsRev != RuntimeControls::revision) {
          const double prevTime = clock.timelineId == tlId ? clock.time : 0.0;
          const bool prevPaused = clock.timelineId == tlId ? clock.paused : false;
          clock = {};
          clock.timelineId = tlId;
          clock.time = prevTime;
          clock.paused = prevPaused;
          clock.controlsRev = RuntimeControls::revision;
          for (const auto& raw : tlIt->second.clips) {
            const auto cid = p.program->ResolvePlaybackId(raw, player.activeProfile);
            if (auto cIt = p.shapeAnimations.find(cid); cIt != p.shapeAnimations.end())
              clock.duration = (std::max)(clock.duration, cIt->second.duration);
          }
          for (const auto& [sId, raw] : tlIt->second.slotClips) {
            const auto vSlot = VirtualSlotKey(sId, g);
            auto prIt = RuntimeControls::stageExtraSlotProfiles.find({p.id, vSlot});
            const std::string prof = prIt != RuntimeControls::stageExtraSlotProfiles.end() ? prIt->second : player.activeProfile;
            const auto cid = p.program->ResolvePlaybackId(raw, prof);
            if (auto cIt = p.shapeAnimations.find(cid); cIt != p.shapeAnimations.end())
              clock.duration = (std::max)(clock.duration, cIt->second.duration);
          }
          if (clock.duration > 0.0) clock.time = std::clamp(clock.time, 0.0, clock.duration);
        }
        bool ended = false;
        const bool synced = std::exchange(clock.audioSynced, false);
        const bool wasSeeking = std::exchange(clock.seekPending, false);
        if (!clock.paused && !waitingLead && !loadingNow && clock.duration > 0.0) {
          if (!synced && !wasSeeking && elapsed > 0.0) {
            double speed = 1.0;
            if (const auto* leader = player.TimelineLeaderClip(p, tlId); leader && !leader->speedVariable.empty()) {
              if (auto vIt = values.find(leader->speedVariable);
                  vIt != values.end() && std::isfinite(vIt->second) && vIt->second > 0.0)
                speed = vIt->second;
            }
            clock.time += elapsed * speed;
            tickedAny = true;
          } else if (synced) {
            tickedAny = true;
          }
          if (tlIt->second.loop) {
            if (clock.time >= clock.duration) clock.time = std::fmod(clock.time, clock.duration);
          } else if (clock.time >= clock.duration) {
            // Cleanly remove finished non-looping independent group so stand-ins, audio, and UI release.
            RuntimeControls::RemoveExtraStageGroup(p, stageId, g);
            finishedAny = true;
            ended = true;
          }
        }
        if (!ended) aliveClocks.insert(cKey);
      }
    }
  }
  for (auto it = extraGroupClocks.begin(); it != extraGroupClocks.end();) {
    if (!aliveClocks.count(it->first)) it = extraGroupClocks.erase(it);
    else ++it;
  }
  if (finishedAny) RuntimeControls::PublishPanel();
  else if (tickedAny) RuntimeControls::PublishPanelPlayback(false, true);
}

void UpdateFreeMove(double elapsed, bool focused) noexcept {
  const auto target = RuntimeControls::stageFreeMoveTarget;
  if (target.first.empty() || target.second.empty() || Blocked() ||
      IsInLoadingOrTransition() || HasActiveUIModel()) {
    RuntimeStageGizmo::Hide();
    freeMoveHomeHeld = false;
    freeMoveEndHeld = false;
    return;
  }
  // Auto-disable free-move & hide 3D ring when its target stage group is no longer actively playing.
  auto effIt = stageEffectiveAnchors.find(target);
  auto baseIt = stageAnchors.find(target);
  if (effIt == stageEffectiveAnchors.end() || !effIt->second.latched ||
      baseIt == stageAnchors.end() || !baseIt->second.latched) {
    RuntimeStageGizmo::Hide();
    RuntimeControls::stageFreeMoveTarget = {};
    freeMoveHomeHeld = false;
    freeMoveEndHeld = false;
    freeMovePublishCooldown = 0;
    RuntimeControls::PublishPanel();
    return;
  }

  // Determine stage INI configuration (ring radius from slot formation, gizmo & ground_snap flags).
  const auto hashPos = target.second.find("#g");
  const auto baseStageId = hashPos == std::string::npos ? target.second : target.second.substr(0, hashPos);
  const int targetGroupId = hashPos == std::string::npos ? 0 : std::atoi(target.second.c_str() + hashPos + 2);
  bool allowGizmo = true;
  bool groundSnap = true;
  float ringRadius = 0.92f;
  std::vector<std::array<float, 3>> groupActorPositions;
  if (RuntimeControls::controlGraph) {
    for (const auto& p : *RuntimeControls::controlGraph) {
      if (p.id != target.first || !p.program) continue;
      auto stIt = p.program->stages.find(baseStageId);
      if (stIt == p.program->stages.end()) continue;
      allowGizmo = stIt->second.gizmo;
      groundSnap = stIt->second.groundSnap;
      float maxOff = 0.f;
      for (const auto& sId : stIt->second.slots) {
        if (auto slDef = p.program->actorSlots.find(sId); slDef != p.program->actorSlots.end()) {
          const float r = std::hypot(slDef->second.offset[0], slDef->second.offset[2]);
          if (r > maxOff) maxOff = r;
        }
        const auto vSlot = VirtualSlotKey(sId, targetGroupId);
        if (auto slInst = slots.find({p.id, vSlot});
            slInst != slots.end() && slInst->second.active && slInst->second.hasWorldPlacement) {
          groupActorPositions.push_back(slInst->second.lastWorldPos);
        }
      }
      ringRadius = std::clamp(maxOff + 0.72f, 0.90f, 5.0f);
      break;
    }
  }

  const auto excludedTrs = CollectExcludedGroundTransforms();
  const bool followLive = RuntimeControls::FollowMainActor(target.first);
  auto& tf = RuntimeControls::stageGroupTransforms[target];
  bool changed = false;

  // 1. Photo-Mode direct mouse drag + 3D ground yaw ring + terrain-adaptive snapping!
  if (allowGizmo) {
    bool requestExit = false;
    changed |= RuntimeStageGizmo::UpdateInteraction(
        target, baseIt->second.pos, baseIt->second.rot,
        effIt->second.pos, effIt->second.rot,
        ringRadius, followLive, groundSnap, focused,
        groupActorPositions, excludedTrs, tf, requestExit);
    if (requestExit) {
      RuntimeControls::stageFreeMoveTarget = {};
      freeMoveHomeHeld = false;
      freeMoveEndHeld = false;
      freeMovePublishCooldown = 0;
      if (target.second.find('#') == std::string::npos) RuntimeControls::CaptureStage(target.first);
      RuntimeControls::PublishPanel();
      return;
    }
  } else {
    RuntimeStageGizmo::Hide();
  }

  if (!focused || RuntimeControls::panel.editingText.load(std::memory_order_relaxed)) {
    // Latch held=true while unfocused so refocusing with Home/End held never triggers a false press.
    freeMoveHomeHeld = true;
    freeMoveEndHeld = true;
    return;
  }
  const float dt = float(std::clamp(elapsed, 0.0, 0.1));
  if (dt <= 0.f) return;

  // 2. Keyboard fine-nudge fallback (Arrows/IJKL move, U/O rotate, PgUp/PgDn height, Home front, End reset).
  const bool homeDown = EiemShortcutInput::Down(VK_HOME);
  const bool endDown = EiemShortcutInput::Down(VK_END);
  const bool homePressed = homeDown && !freeMoveHomeHeld;
  const bool endPressed = endDown && !freeMoveEndHeld;
  freeMoveHomeHeld = homeDown;
  freeMoveEndHeld = endDown;

  if (homePressed) {
    changed |= ApplyTransformCommand(target.first, target.second, "front", 2.6);
  }
  if (endPressed) {
    changed |= ApplyTransformCommand(target.first, target.second, "reset", 0.0);
  }

  float fwdInput = 0.f, rightInput = 0.f, upInput = 0.f, yawInput = 0.f;
  if (EiemShortcutInput::Down(VK_UP) || EiemShortcutInput::Down('I')) fwdInput += 1.f;
  if (EiemShortcutInput::Down(VK_DOWN) || EiemShortcutInput::Down('K')) fwdInput -= 1.f;
  if (EiemShortcutInput::Down(VK_RIGHT) || EiemShortcutInput::Down('L')) rightInput += 1.f;
  if (EiemShortcutInput::Down(VK_LEFT) || EiemShortcutInput::Down('J')) rightInput -= 1.f;
  if (EiemShortcutInput::Down(VK_PRIOR) || EiemShortcutInput::Down(VK_ADD)) upInput += 1.f;
  if (EiemShortcutInput::Down(VK_NEXT) || EiemShortcutInput::Down(VK_SUBTRACT)) upInput -= 1.f;
  if (EiemShortcutInput::Down('O') || EiemShortcutInput::Down(VK_OEM_6) || EiemShortcutInput::Down(VK_NUMPAD9))
    yawInput += 1.f;
  if (EiemShortcutInput::Down('U') || EiemShortcutInput::Down(VK_OEM_4) || EiemShortcutInput::Down(VK_NUMPAD7))
    yawInput -= 1.f;

  if (fwdInput != 0.f || rightInput != 0.f || upInput != 0.f || yawInput != 0.f) {
    float mult = 1.0f;
    if (EiemShortcutInput::Down(VK_SHIFT)) mult = 2.5f;
    else if (EiemShortcutInput::Down(VK_CONTROL)) mult = 0.35f;

    std::array<float, 3> camPos{}, camFwd{0.f, 0.f, 1.f}, camRight{1.f, 0.f, 0.f};
    TryGetCameraTransform(camPos, camFwd, camRight);

    const float moveSpeed = 2.2f * mult * dt;
    const float vertSpeed = 1.4f * mult * dt;
    const float rotSpeed = 90.0f * mult * dt;

    std::array<float, 3> delta{
        (camFwd[0] * fwdInput + camRight[0] * rightInput) * moveSpeed,
        upInput * vertSpeed,
        (camFwd[2] * fwdInput + camRight[2] * rightInput) * moveSpeed,
    };
    if (followLive) {
      const auto localH = EiemContactIk::QuatRotate(EiemContactIk::QuatConj(baseIt->second.rot),
                                                    {delta[0], 0.f, delta[2]});
      delta[0] = localH[0];
      delta[2] = localH[2];
    }
    tf.dx = std::clamp(tf.dx + delta[0], -50.f, 50.f);
    tf.dy = std::clamp(tf.dy + delta[1], -10.f, 20.f);
    tf.dz = std::clamp(tf.dz + delta[2], -50.f, 50.f);
    tf.yawDeg = WrapYawDeg(tf.yawDeg + yawInput * rotSpeed);
    // Auto-adapt to terrain slopes during horizontal keyboard move when user isn't manually lifting Y.
    if (groundSnap && upInput == 0.f && (fwdInput != 0.f || rightInput != 0.f)) {
      const auto worldOff = followLive
                                ? EiemContactIk::QuatRotate(baseIt->second.rot, {tf.dx, 0.f, tf.dz})
                                : std::array<float, 3>{tf.dx, 0.f, tf.dz};
      const float wx = baseIt->second.pos[0] + worldOff[0];
      const float wz = baseIt->second.pos[2] + worldOff[2];
      const float refY = baseIt->second.pos[1] + tf.dy;
      float snappedY = refY;
      if (RuntimeStageGizmo::SampleGroundY(wx, refY, wz, excludedTrs, snappedY)) {
        tf.dy = std::clamp(snappedY - baseIt->second.pos[1], -10.f, 20.f);
      }
    }
    changed = true;
  }

  if (changed) {
    // Update effective anchor & world placement immediately for zero-frame drag latency!
    const std::array<float, 3> manualDelta{tf.dx, tf.dy, tf.dz};
    const std::array<float, 3> nextPos =
        followLive ? EiemContactIk::Add(baseIt->second.pos, EiemContactIk::QuatRotate(baseIt->second.rot, manualDelta))
                   : EiemContactIk::Add(baseIt->second.pos, manualDelta);
    const std::array<float, 4> nextRot = EiemContactIk::QuatMul(baseIt->second.rot, EiemContactIk::YawQuat(tf.yawDeg));
    effIt->second.pos = nextPos;
    effIt->second.rot = nextRot;
    if (RuntimeControls::controlGraph) {
      for (const auto& p : *RuntimeControls::controlGraph) {
        if (p.id != target.first || !p.program) continue;
        auto stIt = p.program->stages.find(baseStageId);
        if (stIt == p.program->stages.end()) break;
        for (const auto& sId : stIt->second.slots) {
          auto slIt = slots.find({p.id, VirtualSlotKey(sId, targetGroupId)});
          if (slIt == slots.end() || !slIt->second.active) continue;
          auto slDefIt = p.program->actorSlots.find(sId);
          const std::array<float, 3> sOff = slDefIt != p.program->actorSlots.end() ? slDefIt->second.offset : std::array<float, 3>{0.f, 0.f, 0.f};
          const float sYaw = slDefIt != p.program->actorSlots.end() ? slDefIt->second.yaw : 0.f;
          slIt->second.lastWorldPos = EiemContactIk::Add(nextPos, EiemContactIk::QuatRotate(nextRot, sOff));
          slIt->second.lastWorldRot = EiemContactIk::QuatMul(nextRot, EiemContactIk::YawQuat(sYaw));
        }
        PinStagePlacement();
        break;
      }
    }
    if (homePressed || endPressed) {
      if (target.second.find('#') == std::string::npos) RuntimeControls::CaptureStage(target.first);
    }
    if (freeMovePublishCooldown <= 0) {
      RuntimeControls::PublishPanel();
      freeMovePublishCooldown = 4;
    } else {
      --freeMovePublishCooldown;
    }
  } else if (freeMovePublishCooldown > 0) {
    freeMovePublishCooldown = 0;
    if (target.second.find('#') == std::string::npos) RuntimeControls::CaptureStage(target.first);
    RuntimeControls::PublishPanel();
  }
}

void ApplyStagePosesAndContacts(int frame = 0) noexcept {
  if (!RuntimeShapes::Main() || !RuntimeControls::controlGraph || BaseBlocked() ||
      IsInLoadingOrTransition() || slots.empty()) return;
  if (!api.getPos || !api.setPos || !api.getRot || !api.setRot || !api.setLocalRot) return;
  if (!RuntimeBones::methods.parent) { try { RuntimeBones::BindMethods(); } catch (...) {} }
  const uint64_t perfStart = StagePerfTracker::Now();
  stagePerf.BeginFrame(frame);
  const bool storyActive = RuntimeControls::ProtectNativeAnimation();
  followingStageAnchors.clear();
  std::map<SlotInstance*, std::set<void*>> touchedKeyedSources;
  auto recordTouchedBone = [&](SlotInstance& inst, void* boneTr) {
    if (!Alive(boneTr)) return;
    if (inst.display && !inst.isSpawned) {
      if (auto it = inst.displayToSource.find(boneTr); it != inst.displayToSource.end() && Alive(it->second))
        touchedKeyedSources[&inst].insert(it->second);
    } else {
      touchedKeyedSources[&inst].insert(boneTr);
    }
  };

  for (const auto& p : *RuntimeControls::controlGraph) {
    if (!p.program || p.program->stages.empty()) continue;
    auto playerIt = RuntimeControls::animations.find(p.id);
    if (playerIt == RuntimeControls::animations.end()) continue;
    auto& player = playerIt->second;
    const auto& effective = RuntimeControls::EffectiveValues(p.id);
    const bool followLive = RuntimeControls::FollowMainActor(p.id);

    std::set<std::string> usedOverlayClips;

    for (const auto& [stageId, stage] : p.program->stages) {
      if (stage.global) continue;
      const bool isReplaceMode = RuntimeControls::StageIsReplaceMode(p.id);
      if (storyActive &&
          stage.EffectiveInStory(isReplaceMode) == EiemControlProgram::Program::Stage::StoryPolicy::Yield)
        continue;
      const auto activeTimelineId = player.ActiveStageTimeline(p, stageId);
      const auto groupIds = StageGroupIds(p.id, stageId);
      std::string anchorTimelineId = activeTimelineId;
      if (anchorTimelineId.empty()) {
        for (int g : groupIds) {
          if (g <= 0) continue;
          auto cIt = extraGroupClocks.find({p.id, VirtualStageKey(stageId, g)});
          if (cIt != extraGroupClocks.end() && !cIt->second.timelineId.empty()) {
            anchorTimelineId = cIt->second.timelineId;
            break;
          }
        }
      }
      if (anchorTimelineId.empty()) continue;
      std::array<float, 3> group0Pos{};
      std::array<float, 4> group0Rot{0.f, 0.f, 0.f, 1.f};
      void* group0FollowTr = nullptr;
      const bool hasGroup0Origin =
          ResolveStageOrigin(p, stage, anchorTimelineId, followLive, group0Pos, group0Rot, group0FollowTr);

      const auto [tlTime0, tlDuration0] = activeTimelineId.empty()
                                              ? std::pair<double, double>{0.0, 0.0}
                                              : player.TimelinePosition(activeTimelineId);
      const auto* group0SlotClips = activeTimelineId.empty()
                                        ? nullptr
                                        : player.TimelineSlotClipsRef(activeTimelineId);

      for (size_t gIdx = 0; gIdx < groupIds.size(); ++gIdx) {
        const int groupId = groupIds[gIdx];
        const auto vStageKey = VirtualStageKey(stageId, groupId);
        std::string effTimelineId = activeTimelineId;
        double tlTime = tlTime0;
        bool usingIndepTimeline = false;
        if (groupId > 0) {
          if (auto cIt = extraGroupClocks.find({p.id, vStageKey});
              cIt != extraGroupClocks.end() && !cIt->second.timelineId.empty() &&
              p.program->timelines.count(cIt->second.timelineId)) {
            effTimelineId = cIt->second.timelineId;
            tlTime = cIt->second.time;
            usingIndepTimeline = true;
          }
        }
        // Check if this stage group is blocked/waiting for its Replace Mode lead character.
        if (auto wIt = RuntimeControls::stageWaitingForLead.find({p.id, vStageKey});
            wIt != RuntimeControls::stageWaitingForLead.end() && wIt->second)
          continue;
        if (effTimelineId.empty()) continue;
        const auto& timelineDef = p.program->timelines.at(effTimelineId);

        std::array<float, 3> stagePos = group0Pos;
        std::array<float, 4> stageRot = group0Rot;
        void* groupFollowTr = group0FollowTr;
        std::array<float, 3> groupLocalOffset{0.f, 0.f, 0.f};
        if (groupId == 0) {
          if (!hasGroup0Origin) continue;
        } else {
          // Use stable groupId (1..4) rather than vector index gIdx so removing #g1 never teleports #g2.
          if (!ResolveExtraGroupOrigin(p, stage, effTimelineId, groupId, groupId,
                                       isReplaceMode, followLive, hasGroup0Origin, group0FollowTr,
                                       group0Pos, group0Rot, stagePos, stageRot,
                                       groupFollowTr, groupLocalOffset)) {
            continue;
          }
        }

        // Apply per-group manual Photo-Mode Move & Rotate transform when allowed by stage policy.
        const auto manualTf = stage.EffectiveAllowTransform(isReplaceMode)
                                  ? RuntimeControls::GetStageGroupTransform(p.id, vStageKey)
                                  : EiemControlPanel::StageGroupTransform{};
        const std::array<float, 3> manualDelta{manualTf.dx, manualTf.dy, manualTf.dz};
        if (followLive) {
          groupLocalOffset = EiemContactIk::Add(groupLocalOffset, manualDelta);
          stagePos = EiemContactIk::Add(stagePos, EiemContactIk::QuatRotate(stageRot, manualDelta));
        } else {
          stagePos = EiemContactIk::Add(stagePos, manualDelta);
        }
        stageRot = EiemContactIk::QuatMul(stageRot, EiemContactIk::YawQuat(manualTf.yawDeg));
        bool anchorIsUiOnly = false;
        Ref anchorRootRef;
        int anchorLayer = -1;
        uint32_t anchorRenderMask = 0;
        std::array<float, 3> anchorScale{1.f, 1.f, 1.f};
        if (auto aIt = stageAnchors.find({p.id, vStageKey}); aIt != stageAnchors.end()) {
          anchorIsUiOnly = aIt->second.isUiOnly;
          anchorRootRef = aIt->second.anchorRoot;
          anchorLayer = aIt->second.anchorLayer;
          anchorRenderMask = aIt->second.anchorRenderMask;
          anchorScale = aIt->second.anchorScale;
        }
        stageEffectiveAnchors[{p.id, vStageKey}] = {
            effTimelineId, stagePos, stageRot, true, anchorIsUiOnly,
            anchorRootRef, anchorLayer, anchorRenderMask, anchorScale};
        if (followLive && !anchorIsUiOnly && Alive(groupFollowTr)) {
          followingStageAnchors[{p.id, vStageKey}] = {
              effTimelineId, Ref::Make(groupFollowTr, true), groupLocalOffset, manualTf.yawDeg};
        }

        // Build live multi-slot StageState only when StageRules or Contacts exist.
        EiemStageCondition::StageState stageState;
        if (!p.program->stageRules.empty() || !p.program->contacts.empty()) {
          for (const auto& slotId : stage.slots) {
            auto it = slots.find({p.id, VirtualSlotKey(slotId, groupId)});
            if (it == slots.end()) continue;
            stageState[slotId] = {it->second.profile, it->second.metrics, it->second.active};
          }
        }

        // 1. Apply root offsets/yaws + base bone tracks + StageRule local bone overlays per slot
        //    (independently for primary AND every matched live mirror instance such as UI preview!).
        for (const auto& slotId : stage.slots) {
          const auto vSlotId = VirtualSlotKey(slotId, groupId);
          auto slotIt = slots.find({p.id, vSlotId});
          if (slotIt == slots.end() || !slotIt->second.active) continue;
          const auto& slotDef = p.program->actorSlots.at(slotId);

          ForEachSlotInstance(slotIt->second, [&](SlotInstance& inst) {
          if (!inst.active) return;

          std::array<float, 3> totalOffset = slotDef.offset;
          float totalYaw = slotDef.yaw;
          struct ActiveOverlay {
            std::string clipId;
            EiemContactIk::BlendMode blend;
            float weight;
          };
          std::vector<ActiveOverlay> overlays;

          for (const auto& rule : p.program->stageRules) {
            if (rule.slot != slotId) continue;
            if (rule.condition && !rule.condition->Evaluate(stageState)) continue;
            double w = 1.0;
            try { if (rule.weight) w = rule.weight->Evaluate(effective); } catch (...) { continue; }
            if (!std::isfinite(w) || w <= 1e-5) continue;
            const float wf = float(std::clamp(w, 0.0, 1.0));
            if (rule.hasOffset) {
              for (size_t i = 0; i < 3; ++i) totalOffset[i] += rule.offset[i] * wf;
            }
            if (rule.hasYaw) totalYaw += rule.yaw * wf;
            if (!rule.overlay.empty()) {
              const auto resolvedOverlay = p.program->ResolvePlaybackId(rule.overlay, inst.profile);
              if (!resolvedOverlay.empty() && p.shapeAnimations.count(resolvedOverlay)) {
                overlays.push_back({resolvedOverlay, rule.blend, wf});
                usedOverlayClips.insert(resolvedOverlay);
              }
            }
          }

          // Position actor display root (or spawned root) in this group's stage coordinates.
          void* placementTr = CachedPlacementTransform(inst);
          if (Alive(placementTr)) {
            if (inst.isSpawned) {
              SyncSpawnedVisualContext(inst, anchorLayer, anchorRenderMask, anchorScale);
            }
            const std::array<float, 3> scaledOffset{
                totalOffset[0] * anchorScale[0],
                totalOffset[1] * anchorScale[1],
                totalOffset[2] * anchorScale[2]};
            const auto worldPos = EiemContactIk::Add(stagePos, EiemContactIk::QuatRotate(stageRot, scaledOffset));
            const auto worldRot = EiemContactIk::QuatMul(stageRot, EiemContactIk::YawQuat(totalYaw));
            inst.lastWorldPos = worldPos;
            inst.lastWorldRot = worldRot;
            inst.lastWorldScale = anchorScale;
            inst.lastTotalOffset = EiemContactIk::Add(
                groupLocalOffset, EiemContactIk::QuatRotate(EiemContactIk::YawQuat(manualTf.yawDeg), totalOffset));
            inst.lastTotalYaw = manualTf.yawDeg + totalYaw;
            inst.followingTarget = (followLive || (isReplaceMode && anchorIsUiOnly)) && Alive(groupFollowTr);
            if (inst.followingTarget) {
              if (inst.followTargetTransform.Get() != groupFollowTr)
                inst.followTargetTransform = Ref::Make(groupFollowTr, true);
            } else {
              inst.followTargetTransform = {};
            }
            inst.hasWorldPlacement = true;
            try {
              if (ShouldUseLeadLocalIdentity(inst)) {
                const float zeroPos[3]{0.f, 0.f, 0.f};
                const float identRot[4]{0.f, 0.f, 0.f, 1.f};
                RuntimeBones::WriteLocalPosRot(placementTr, zeroPos, identRot);
              } else {
                bool needWrite = true;
                if (inst.isSpawned && api.getPos && api.getRot) {
                  const auto curP = RuntimeBones::ReadWorldPos(placementTr, api.getPos);
                  const auto curR = RuntimeBones::ReadWorldRot(placementTr, api.getRot);
                  const float dp = std::abs(curP[0] - worldPos[0]) +
                                   std::abs(curP[1] - worldPos[1]) +
                                   std::abs(curP[2] - worldPos[2]);
                  const float dot = std::abs(curR[0] * worldRot[0] + curR[1] * worldRot[1] +
                                             curR[2] * worldRot[2] + curR[3] * worldRot[3]);
                  if (dp < 1e-4f && dot > 0.99999f) needWrite = false;
                }
                if (needWrite) RuntimeBones::WriteWorldPosRot(placementTr, worldPos, worldRot, api.setPos, api.setRot);
              }
            } catch (...) {}
          }

          // Resolve this instance's own body/face clip (automatically adapting Variant to its RigProfile!).
          std::string baseClipId;
          if (!inst.isMirrorInstance && groupId == 0 && !usingIndepTimeline && group0SlotClips) {
            if (auto cIt = group0SlotClips->find(slotId); cIt != group0SlotClips->end()) baseClipId = cIt->second;
          }
          if (baseClipId.empty()) {
            if (auto rawIt = timelineDef.slotClips.find(slotId); rawIt != timelineDef.slotClips.end()) {
              baseClipId = p.program->ResolvePlaybackId(rawIt->second, inst.profile);
            }
          }
          if (baseClipId.empty()) return;
          auto clipIt = p.shapeAnimations.find(baseClipId);
          if (clipIt == p.shapeAnimations.end()) return;
          const auto& baseClip = clipIt->second;
          if (baseClip.boneTracks.empty() && overlays.empty() && baseClip.faceTracks.empty()) return;

          try {
            RuntimeBones::BindMethods();
            const EiemAnimationSamples::Data* baseData = nullptr;
            const double baseTime = baseClip.loop && baseClip.duration > 0.0
                                        ? std::fmod((std::max)(0.0, tlTime), baseClip.duration)
                                        : std::clamp(tlTime, 0.0, baseClip.duration);
            const double phase = baseClip.duration > 0.0 ? baseTime / baseClip.duration : 0.0;
            if (!baseClip.boneTracks.empty() || !baseClip.faceTracks.empty()) {
              auto pbIt = player.clips.find(baseClip.id);
              if (pbIt != player.clips.end() && pbIt->second.playing) {
                baseData = player.Samples(baseClip);
              } else {
                baseData = player.OverlaySamples(baseClip);
                usedOverlayClips.insert(baseClip.id);
              }
            }
            // Cache resolved bone Transform refs per (instance, clipId) to avoid per-frame
            // string normalization and std::map<std::string> lookups across all dancers.
            if (inst.clipBoneCacheRevision != RuntimeControls::revision) {
              inst.clipBoneCache.clear();
              inst.clipBoneCacheRevision = RuntimeControls::revision;
              inst.clothBoundClip.clear();
            }
            size_t overlaySig = overlays.size() * 1315423911ull;
            for (const auto& ov : overlays) {
              for (char c : ov.clipId) overlaySig = (overlaySig * 131u) ^ unsigned(static_cast<unsigned char>(c));
            }
            auto& cachedBones = inst.clipBoneCache[baseClip.id];
            if (cachedBones.size() != baseClip.boneTracks.size()) {
              cachedBones.clear();
              cachedBones.reserve(baseClip.boneTracks.size());
              for (const auto& track : baseClip.boneTracks) {
                auto* boneTr = FindSlotBone(inst, track.path);
                bool trackHasScale = false;
                if (Alive(boneTr)) {
                  const auto initScale = RuntimeBones::ReadLocalScale(boneTr);
                  const auto& samples = baseClip.BoneSamples(track, baseData);
                  for (const auto& s : samples) {
                    if (std::abs(s[7] - initScale[0]) > 1e-4f ||
                        std::abs(s[8] - initScale[1]) > 1e-4f ||
                        std::abs(s[9] - initScale[2]) > 1e-4f) {
                      trackHasScale = true;
                      break;
                    }
                  }
                }
                cachedBones.push_back({Alive(boneTr) ? Ref::Make(boneTr, false) : Ref{}, trackHasScale});
              }
            }
            const bool needTouchedSet =
                (!inst.isSpawned && inst.display) || !inst.clothBound || !inst.clothLogged ||
                inst.clothBoundClip != baseClip.id || inst.lastOverlaySig != overlaySig;
            std::map<void*, EiemAuthorBoneAnimation::TransformSample> bonePoses;
            if (overlays.empty()) {
              // Fast zero-allocation path (common case: no active StageRule bone overlays).
              for (size_t tIdx = 0; tIdx < baseClip.boneTracks.size(); ++tIdx) {
                const auto& cb = cachedBones[tIdx];
                auto* boneTr = cb.tr.Get();
                if (!Alive(boneTr)) continue;
                const auto pose = EiemAuthorBoneAnimation::Sample(
                    baseClip.BoneSamples(baseClip.boneTracks[tIdx], baseData), phase);
                if (cb.hasScale) RuntimeBones::Write(boneTr, pose);
                else RuntimeBones::WriteLocalPosRot(boneTr, pose);
                if (needTouchedSet) recordTouchedBone(inst, boneTr);
              }
            } else {
              for (size_t tIdx = 0; tIdx < baseClip.boneTracks.size(); ++tIdx) {
                auto* boneTr = cachedBones[tIdx].tr.Get();
                if (!Alive(boneTr)) continue;
                bonePoses[boneTr] = EiemAuthorBoneAnimation::Sample(
                    baseClip.BoneSamples(baseClip.boneTracks[tIdx], baseData), phase);
              }
              for (const auto& ov : overlays) {
                const auto& ovClip = p.shapeAnimations.at(ov.clipId);
                const auto* ovData = player.OverlaySamples(ovClip);
                const double ovTime = ovClip.loop && ovClip.duration > 0.0
                                          ? std::fmod((std::max)(0.0, tlTime), ovClip.duration)
                                          : std::clamp(tlTime, 0.0, ovClip.duration);
                const double ovPhase = ovClip.duration > 0.0 ? ovTime / ovClip.duration : 0.0;
                auto& ovBones = inst.clipBoneCache[ovClip.id];
                if (ovBones.size() != ovClip.boneTracks.size()) {
                  ovBones.clear();
                  ovBones.reserve(ovClip.boneTracks.size());
                  for (const auto& track : ovClip.boneTracks) {
                    auto* boneTr = FindSlotBone(inst, track.path);
                    ovBones.push_back({Alive(boneTr) ? Ref::Make(boneTr, false) : Ref{}, true});
                  }
                }
                for (size_t tIdx = 0; tIdx < ovClip.boneTracks.size(); ++tIdx) {
                  auto* boneTr = ovBones[tIdx].tr.Get();
                  if (!Alive(boneTr)) continue;
                  const auto& track = ovClip.boneTracks[tIdx];
                  const auto ovPose = EiemAuthorBoneAnimation::Sample(ovClip.BoneSamples(track, ovData), ovPhase);
                  const auto slash = track.path.find_last_of('/');
                  const auto leaf = EiemRigProfile::NormalizeKey(
                      slash == std::string::npos ? track.path : track.path.substr(slash + 1));
                  const EiemAuthorBoneAnimation::TransformSample* restPtr = nullptr;
                  if (auto rTrIt = inst.restPosesByTransform.find(boneTr); rTrIt != inst.restPosesByTransform.end())
                    restPtr = &rTrIt->second;
                  else if (auto rLeafIt = inst.restPoses.find(leaf); rLeafIt != inst.restPoses.end())
                    restPtr = &rLeafIt->second;
                  auto baseIt = bonePoses.find(boneTr);
                  // Always compose unkeyed overlay bones against rest pose so Additive / partial-weight
                  // Override overlays never accumulate frame-over-frame.
                  EiemAuthorBoneAnimation::TransformSample basePose =
                      baseIt != bonePoses.end() ? baseIt->second
                                                : (restPtr ? *restPtr : RuntimeGameBones::ReadPose(boneTr));
                  bonePoses[boneTr] = EiemContactIk::ComposeOverlay(basePose, ovPose, ov.blend, ov.weight, restPtr);
                }
              }
              for (const auto& [boneTr, pose] : bonePoses) {
                if (Alive(boneTr)) {
                  RuntimeBones::Write(boneTr, pose);
                  if (needTouchedSet) recordTouchedBone(inst, boneTr);
                }
              }
            }
            inst.lastPoseFrame = frame;
            inst.lastOverlaySig = overlaySig;
            if (needTouchedSet && inst.isSpawned) {
              inst.clothBoundClip = baseClip.id;
            }

            // Drive native Endfield SkeletalMorph facial bones via shared GameBones face binder
            // (lazy excluded-set construction + dense zero-allocation direct clip apply!).
            if (!baseClip.faceTracks.empty() && !inst.metrics.code.empty() && !inst.exactBones.empty()) {
              RuntimeGameBones::ApplyClipFaceDirect(
                  inst.facePose, inst.faceAvatar, inst.faceCode, inst.metrics.code,
                  inst.exactBones,
                  [&](std::set<void*>& excluded) {
                    for (const auto& cb : cachedBones)
                      if (auto boneTr = cb.tr.Get(); Alive(boneTr)) excluded.insert(boneTr);
                    for (const auto& [boneTr, pose] : bonePoses) excluded.insert(boneTr);
                  },
                  baseClip, baseData, phase, frame,
                  "STAGE-FACE-BIND", p.id, vSlotId);
            }
          } catch (const std::exception& error) {
            if (errorBudget++ < 16)
              Log("[STAGE-POSE-GAP] mod=%s slot=%s reason=%s", p.id.c_str(), vSlotId.c_str(), error.what());
          }
          });
        }

        // 2. Run Stage 4 [Contact...] 2-Bone Analytic IK constraints across this group's live slots!
        for (const auto& contact : p.program->contacts) {
          if (std::find(stage.slots.begin(), stage.slots.end(), contact.sourceSlot) == stage.slots.end()) continue;
          if (contact.condition && !contact.condition->Evaluate(stageState)) continue;
          double weight = 1.0;
          try { if (contact.weight) weight = contact.weight->Evaluate(effective); } catch (...) { continue; }
          if (!std::isfinite(weight) || weight <= 1e-4) continue;

          auto srcIt = slots.find({p.id, VirtualSlotKey(contact.sourceSlot, groupId)});
          if (srcIt == slots.end() || !srcIt->second.active) continue;
          auto* endTr = FindSlotBone(srcIt->second, contact.effector);
          if (!Alive(endTr) || !FullResourceReload::api.parent) continue;
          void* midTr = nullptr;
          void* rootTr = nullptr;
          try {
            midTr = RuntimeBones::ReadParent(endTr, FullResourceReload::api.parent);
            rootTr = Alive(midTr) ? RuntimeBones::ReadParent(midTr, FullResourceReload::api.parent) : nullptr;
          } catch (...) { continue; }
          if (!Alive(midTr) || !Alive(rootTr)) continue;

          EiemContactIk::Vec3 targetPos = EiemContactIk::Add(stagePos, EiemContactIk::QuatRotate(stageRot, contact.offset));
          EiemContactIk::Quat targetRot = stageRot;
          if (!contact.targetSlot.empty()) {
            auto tgtIt = slots.find({p.id, VirtualSlotKey(contact.targetSlot, groupId)});
            if (tgtIt == slots.end() || !tgtIt->second.active) continue;
            auto* tgtBone = FindSlotBone(tgtIt->second, contact.targetBone);
            if (!Alive(tgtBone)) continue;
            try {
              const auto tbPos = RuntimeBones::ReadWorldPos(tgtBone, api.getPos);
              const auto tbRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(tgtBone, api.getRot));
              targetPos = EiemContactIk::Add(tbPos, EiemContactIk::QuatRotate(tbRot, contact.offset));
              targetRot = tbRot;
            } catch (...) { continue; }
          }

          try {
            const auto rootPos = RuntimeBones::ReadWorldPos(rootTr, api.getPos);
            const auto midPos = RuntimeBones::ReadWorldPos(midTr, api.getPos);
            const auto endPos = RuntimeBones::ReadWorldPos(endTr, api.getPos);
            const auto rootRot = RuntimeBones::ReadWorldRot(rootTr, api.getRot);
            const auto midRot = RuntimeBones::ReadWorldRot(midTr, api.getRot);
            const auto endRot = RuntimeBones::ReadWorldRot(endTr, api.getRot);
            EiemContactIk::Vec3 poleWorld{};
            const EiemContactIk::Vec3* polePtr = nullptr;
            if (contact.hasPole) {
              poleWorld = EiemContactIk::Add(rootPos, EiemContactIk::QuatRotate(stageRot, contact.poleOffset));
              polePtr = &poleWorld;
            }
            const auto solved = EiemContactIk::SolveTwoBoneIK(
                rootPos, midPos, endPos, rootRot, midRot, endRot,
                targetPos, float(std::clamp(weight, 0.0, 1.0)), polePtr,
                contact.matchRotation, targetRot);
            if (!solved.valid) continue;

            // Write solved rotations back into local space of each bone's parent.
            auto writeWorldRot = [&](void* boneTr, const EiemContactIk::Quat& worldRot) {
              auto* parentTr = RuntimeBones::ReadParent(boneTr, FullResourceReload::api.parent);
              if (Alive(parentTr)) {
                const auto pRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(parentTr, api.getRot));
                const auto localRot = EiemContactIk::QuatMul(EiemContactIk::QuatConj(pRot), worldRot);
                RuntimeBones::WriteRotation(boneTr, localRot);
              } else {
                RuntimeBones::WriteWorldRot(boneTr, worldRot, api.setRot);
              }
            };
            writeWorldRot(rootTr, solved.rootWorldRot);
            writeWorldRot(midTr, solved.midWorldRot);
            const bool recordIk = !srcIt->second.isSpawned || touchedKeyedSources.count(&srcIt->second) != 0;
            if (recordIk) {
              recordTouchedBone(srcIt->second, rootTr);
              recordTouchedBone(srcIt->second, midTr);
            }
            if (contact.matchRotation) {
              writeWorldRot(endTr, solved.endWorldRot);
              if (recordIk) recordTouchedBone(srcIt->second, endTr);
            }
          } catch (const std::exception& error) {
            if (errorBudget++ < 16)
              Log("[STAGE-IK-GAP] mod=%s contact=%s reason=%s", p.id.c_str(), contact.id.c_str(), error.what());
          }
        }
      }
    }

    player.PruneOverlayLeases(usedOverlayClips);
  }

  // Sync DisplayPose live bone retargets (e.g. EFF_L_Foot / EFF_R_Foot), capture post-IK
  // source poses for BeyondDynamicBone/MagicaCloth projection, and apply solved cloth outputs.
  for (auto& [instPtr, keyedSources] : touchedKeyedSources) {
    auto& inst = *instPtr;
    if (!inst.active) continue;
    try {
      if (inst.display && !inst.isSpawned && inst.display->Current()) {
        RuntimeBones::ApplyLiveToDisplay([&](void* src) { return inst.display->Target(src); }, keyedSources);
        // Bind cloth topology on the STABLE body+local-rule keyed set BEFORE transient
        // skirt-lift B_0 roots are inserted (prevents 30-80ms mid-dance rebind storms!).
        EnsureSlotClothBound(inst, keyedSources);
        // Now evaluate global anti-clipping auxiliary bone rules (skipping any bone
        // already owned by a skin Mod's local [Rule...]) so generic skirt helper bones
        // track the dancing DisplayPose and feed their lifted poses into lastSourcePoses.
        RuntimeGlobalBonePoses::ApplyToDisplay(inst.root.Get(), *inst.display, keyedSources);
        inst.lastSourcePoses.clear();
        if (!inst.cloth.empty()) {
          void* animRoot = Alive(inst.animator.Get()) && RuntimeGameBones::api.componentTransform
                               ? Call(RuntimeGameBones::api.componentTransform, inst.animator.Get())
                               : nullptr;
          for (void* source : keyedSources) {
            void* cur = source;
            for (int depth = 0; depth < 32 && Alive(cur) && cur != animRoot; ++depth) {
              if (inst.lastSourcePoses.count(cur)) break;
              if (auto disp = inst.display->Target(cur); Alive(disp)) {
                inst.lastSourcePoses.emplace(cur, RuntimeGameBones::ReadPose(disp));
              }
              if (!FullResourceReload::api.parent) break;
              cur = RuntimeBones::ReadParent(cur, FullResourceReload::api.parent);
            }
          }
          for (const auto& [source, pose] : inst.displaySolved) {
            if (auto target = inst.display->Target(source); Alive(target)) {
              RuntimeBones::WriteLocalPosRot(target, pose);
            }
          }
        }
      } else if (inst.isSpawned) {
        EnsureSlotClothBound(inst, keyedSources);
      }
      inst.lastPoseFrame = frame;
    } catch (const std::exception& error) {
      if (errorBudget++ < 16)
        Log("[STAGE-CLOTH-GAP] post-pose source=%s reason=%s", inst.source.c_str(), error.what());
    }
  }
  stagePerf.Add(stagePerf.poseTicks, perfStart);
}

// Called by RuntimeCamera::ResolveAnchor when a stage Mod is active (supports
// camera.space=stage or camera.space=<ActorSlotId> with slot height scaling).
bool ResolveCameraAnchor(const std::string& packageId, const std::string& space, float heightRef,
                         std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                         float& outHeightScale) noexcept {
  outHeightScale = 1.f;
  if (!RuntimeShapes::Main() || !api.getPos || !api.getRot || !FullResourceReload::api.goTransform) return false;
  if (space.rfind("ActorSlot", 0) == 0) {
    auto it = slots.find({packageId, space});
    if (it == slots.end() || !it->second.active || it->second.isUiActor) return false;
    try {
      void* tr = nullptr;
      if (it->second.display && Alive(it->second.display->root.Get()))
        tr = Call(FullResourceReload::api.goTransform, it->second.display->root.Get());
      else if (Alive(it->second.root.Get()))
        tr = Call(FullResourceReload::api.goTransform, it->second.root.Get());
      if (!Alive(tr)) return false;
      outPos = RuntimeBones::ReadWorldPos(tr, api.getPos);
      outRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(tr, api.getRot));
      if (heightRef > 0.f && it->second.metrics.height > 0.3)
        outHeightScale = std::clamp(float(it->second.metrics.height) / heightRef, 0.5f, 2.0f);
      return true;
    } catch (...) { return false; }
  }
  // Check effective (post-transform) stage anchor first, falling back to latched base anchor (Group 0 preferred).
  auto pickAnchor = [&](const std::map<SlotKey, StageAnchorState>& map) -> bool {
    for (int pass = 0; pass < 2; ++pass) {
      for (const auto& [key, anchor] : map) {
        if (key.first != packageId || !anchor.latched || anchor.isUiOnly) continue;
        const bool isExtra = key.second.find('#') != std::string::npos;
        if ((pass == 0 && isExtra) || (pass == 1 && !isExtra)) continue;
        outPos = anchor.pos;
        outRot = anchor.rot;
        if (heightRef > 0.f) {
          const auto hashPos = key.second.find('#');
          const std::string groupSuffix = hashPos == std::string::npos ? std::string{} : key.second.substr(hashPos);
          for (const auto& [sk, inst] : slots) {
            if (sk.first != packageId || !inst.active || inst.isUiActor || inst.metrics.height <= 0.3) continue;
            const auto sHash = sk.second.find('#');
            const std::string slotSuffix = sHash == std::string::npos ? std::string{} : sk.second.substr(sHash);
            if (slotSuffix != groupSuffix) continue;
            outHeightScale = std::clamp(float(inst.metrics.height) / heightRef, 0.5f, 2.0f);
            break;
          }
        }
        return true;
      }
    }
    return false;
  };
  if (pickAnchor(stageEffectiveAnchors)) return true;
  if (pickAnchor(stageAnchors)) return true;
  return false;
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
    next.setActive = Exact(go, "SetActive", {"System.Boolean"}, "System.Void", false);
    next.getLayer = Exact(go, "get_layer", {}, "System.Int32", false);
    next.setLayer = Exact(go, "set_layer", {"System.Int32"}, "System.Void", false);
    if (auto renderer = FindClass("UnityEngine", "Renderer", assemblies, count)) {
      next.getRenderingLayerMask = Exact(renderer, "get_renderingLayerMask", {}, "System.UInt32", false);
      next.setRenderingLayerMask = Exact(renderer, "set_renderingLayerMask", {"System.UInt32"}, "System.Void", false);
    }
    if (auto behaviour = FindClass("UnityEngine", "Behaviour", assemblies, count))
      next.setBehaviourEnabled = Exact(behaviour, "set_enabled", {"System.Boolean"}, "System.Void", false);
    if (auto animator = FindClass("UnityEngine", "Animator", assemblies, count)) {
      next.getRuntimeController = Exact(animator, "get_runtimeAnimatorController", {},
                                        "UnityEngine.RuntimeAnimatorController", false);
      next.setRuntimeController = Exact(animator, "set_runtimeAnimatorController",
                                        {"UnityEngine.RuntimeAnimatorController"}, "System.Void", false);
    }
    next.cloneSingle = Exact(obj, "Internal_CloneSingle", {"UnityEngine.Object"}, "UnityEngine.Object", true);

    if (auto resMgr = FindClass("Beyond.Resource", "ResourceManager", assemblies, count)) {
      next.checkExists = Exact(resMgr, "CheckExists", {"System.String", "Beyond.Resource.RootCategory"}, "System.Boolean", true);
    }
    if (auto camera = FindClass("UnityEngine", "Camera", assemblies, count)) {
      next.getMainCamera = Exact(camera, "get_main", {}, "UnityEngine.Camera", true);
    }

    // Bind Beyond.Cfg.Tables.characterTable and itemTable to enumerate operators + official localized names!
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
        else if (std::strcmp(mname, "get_itemTable") == 0) next.getItemTable = m;
      }
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(tbl, &fit)) {
        const char* fname = il2cpp_field_get_name(f);
        if (!fname || !(il2cpp_field_get_flags(f) & 0x10)) continue;
        if (std::strcmp(fname, "s_characterTable") == 0) next.characterTableField = f;
        else if (std::strcmp(fname, "s_itemTable") == 0) next.itemTableField = f;
      }
      if (next.getCharacterTable || next.characterTableField || next.getItemTable || next.itemTableField) break;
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

    // Optional SquadManager metadata binding (gracefully falls back to liveParts if renamed in future updates).
    if (auto world = FindClass("Beyond.Gameplay.Core", "GameWorld", assemblies, count)) {
      if (auto squad = FindClass("Beyond.Gameplay.Core", "SquadManager", assemblies, count)) {
        try { next.squadManagerField = FullResourceReload::Field(world, "squadManager", "Beyond.Gameplay.Core.SquadManager"); }
        catch (...) {
          next.getSquadManager = Exact(world, "get_squadManager", {}, "Beyond.Gameplay.Core.SquadManager", false);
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
    }

    api = next;
    installed = api.getPos && api.setPos && api.getRot && api.setRot && api.setLocalRot;
    GameAnimationCloth::needSpawnWriteSample = NeedSpawnClothDiag;
    GameAnimationCloth::onSpawnWriteSample = SampleSpawnClothDiag;
    Log("[STAGE-RUNTIME-READY] installed=%d squadApi=%d gameSpawnApi=%d tablesApi=%d animCtrlApi=%d",
        int(installed), int(api.getMemberBySlot != nullptr),
        int(api.cloneSingle != nullptr && FullResourceReload::api.load != nullptr),
        int(api.getCharacterTable != nullptr || api.characterTableField != nullptr),
        int(api.getRuntimeController != nullptr && api.setRuntimeController != nullptr));
  } catch (const std::exception& error) {
    Log("[STAGE-RUNTIME-GAP] install=%s", error.what());
  }
}

}  // namespace RuntimeStage

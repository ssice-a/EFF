#pragma once
#if !defined(EIEM_SPLIT_TU_BUILD)
namespace Entry { namespace RuntimeCharacterSurface {
void OverlayRenderersReleasing(const std::unordered_set<void*>& renderers) noexcept;
} }
#endif
namespace Entry { namespace RuntimeStage {
// Sub-header of eiem_entry_stage.h (included inside namespace RuntimeStage): prefab spawning, solvers & choices.
std::string ResolveGamePrefabPath(const EiemControlProgram::Program::ActorSlot& slot,
                                  const std::string& rawCharId) noexcept {
  if (rawCharId.rfind("npc-avatar:", 0) == 0) return rawCharId;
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
  if (inst.display && inst.boundRootPtr == rootGo && Alive(inst.animator.Get()) && inst.display->ReadyOrPrepared()) return;
  inst.ReleaseDisplay();
  if (!Alive(rootGo) || !Alive(animator) || !RuntimeGameBones::DisplayPose::enabled) return;
  if (!RuntimeGameBones::api.componentTransform) return;

  AnimPipeline::DisplayActorConfig cfg;
  cfg.role = AnimPipeline::ActorRole::StageReplaceLive;
  cfg.usesDisplayPose = true;
  cfg.replaceBody = true;
  cfg.stageActive = true;
  cfg.forceOffscreen = true;
  cfg.applyStageClothOverride = true;
  cfg.holdBeyondExternally = true;
  cfg.clothEnabled = true;

  auto bound = AnimPipeline::ActorBinder::PrepareDisplay(rootGo, animator, cfg);
  if (!bound.display) {
    int hasHier = -1;
    if (RuntimeGameBones::DisplayPose::api.hasTransformHierarchy && Alive(animator)) {
      try { hasHier = int(Scalar<unsigned char>(RuntimeGameBones::DisplayPose::api.hasTransformHierarchy, animator) != 0); } catch (...) {}
    }
    size_t regSkins = 0;
    if (auto regIt = actorRegistry.find(rootGo); regIt != actorRegistry.end()) regSkins = regIt->second.skins.size();
    Log("[STAGE-DISPLAY-BIND-GAP] root=%p anim=%p hasHierarchy=%d skins=%zu",
        rootGo, animator, hasHier, regSkins);
    return;
  }
  auto animRoot = Call(RuntimeGameBones::api.componentTransform, animator);
  if (!Alive(animRoot)) return;

  // NOTE: Publish() is intentionally DEFERRED until Pass 7a (FinishDisplayPoseFrame) after
  // the first frame's pose is written, eliminating the 1-frame T-pose flash!
  CollectDisplayBoneIndex(animRoot, *bound.display, inst);
  const size_t skinCount = bound.display->palettes.size();
  inst.display = std::move(bound.display);
  inst.offscreenRenderers = std::move(bound.savedOffscreen);
  inst.ownAnimRoot = Ref::Make(animRoot, true);
  inst.boundRootPtr = rootGo;
  inst.boundAnimatorPtr = animator;
  liveOwnedAnimators.insert_or_assign(animator, inst.animator);
  const bool storyActive = RuntimeControls::storyOwnsAnimation;
  if (!storyActive) {
    RuntimeGameBones::NativeSpecialIdle::ForceStopForAnimator(rootGo, animator);
    RuntimeGameBones::PreviewAnimationEffects::ClearEffectsForRoot(rootGo);
  }
  Log("[STAGE-DISPLAY-BIND] root=%p skins=%zu bones=%zu exact=%zu bindPose=%zu deferredPublish=1",
      rootGo, skinCount, inst.leafBones.size(), inst.exactBones.size(), bound.bindPoseHits);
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
  // Clear cached renderer lists + weather flag so SyncSpawnedVisualContext::ensureSpawnRenderers
  // performs ONE authoritative scan that populates BOTH renderLayerRenderers AND weatherRenderers!
  inst.renderLayerRenderers.clear();
  inst.weatherRenderers.clear();
  inst.appliedLayer = -1;
  inst.appliedRenderingMask = 0;
  inst.perDrawInitialized = false;
  inst.appliedScale = {1.f, 1.f, 1.f};
  inst.scaleInitialized = false;
  (void)rootGo;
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
                              const std::array<float, 3>& targetScale,
                              const std::array<uint32_t, 4>* nativePerDraw = nullptr) noexcept {
  if (!inst.isSpawned) return;
  auto rootGo = inst.root.Get();
  if (!Alive(rootGo)) return;
  auto ensureSpawnRenderers = [&](bool forceRescan = false) {
    if (!forceRescan && !inst.renderLayerRenderers.empty()) return;
    inst.renderLayerRenderers.clear();
    inst.weatherRenderers.clear();
    try {
      FullResourceReload::ForEachRenderer(rootGo, [&](void* ren) {
        void* rTr = RuntimeGameBones::api.componentTransform ? Call(RuntimeGameBones::api.componentTransform, ren) : nullptr;
        if (Alive(rTr) && IsTransformUnderOtherSlotRoot(rTr, rootGo)) return;
        inst.renderLayerRenderers.push_back(Ref::Make(ren, true));
        if (UnityApi::ShadowMode(ren) != 3 && RuntimeCharacterSurface::IsWeatherSurfaceRenderer(ren)) {
          inst.weatherRenderers.push_back(Ref::Make(ren, true));
        }
      });
    } catch (...) {}
    inst.perDrawOwnerRev = FullResourceReload::ownerRevision;
    inst.perDrawControlRev = RuntimeControls::revision;
  };
  if (targetLayer >= 0 && targetLayer < 32 && api.setLayer && inst.appliedLayer != targetLayer) {
    size_t updated = 0;
    auto applyLayerToGo = [&](void* go) {
      if (!Alive(go)) return;
      if (UnityApi::goGetLayerIcall && UnityApi::goGetLayerIcall(go) == targetLayer) return;
      try {
        int lv = targetLayer;
        void* args[] = {&lv};
        Call(api.setLayer, go, args);
        ++updated;
      } catch (...) {}
    };
    applyLayerToGo(rootGo);
    ensureSpawnRenderers();
    if (FullResourceReload::api.componentGo) {
      std::unordered_set<void*> seenGos;
      seenGos.insert(rootGo);
      for (const auto& rRef : inst.renderLayerRenderers) {
        if (auto ren = rRef.Get(); Alive(ren)) {
          try {
            void* rgo = Call(FullResourceReload::api.componentGo, ren);
            if (Alive(rgo) && seenGos.insert(rgo).second) applyLayerToGo(rgo);
          } catch (...) {}
        }
      }
    }
    inst.appliedLayer = targetLayer;
    Log("[STAGE-LAYER-SYNC] root=%p layer=%d objs=%zu renderMask=0x%X",
        rootGo, targetLayer, updated, targetRenderMask);
  }
  if (targetRenderMask != 0 && api.setRenderingLayerMask && inst.appliedRenderingMask != targetRenderMask) {
    ensureSpawnRenderers();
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
  // Continuously sync live scene native CustomPerDrawData (rain streaks, wetness, puddle wetness,
  // snow accumulation, indoor/outdoor shelter ramp) onto all spawned stage actors & HG/Character props!
  if (nativePerDraw) {
    static uint32_t nextPerDrawStagger = 0;
    const bool fullInit = !inst.perDrawInitialized;
    if (fullInit) inst.perDrawVerifyTick = (nextPerDrawStagger++ * 7u) % 30u;
    const bool ctrlRevChanged = (inst.perDrawControlRev != RuntimeControls::revision);
    const bool changed = fullInit || ctrlRevChanged || (inst.appliedNativePerDraw != *nativePerDraw);
    const bool periodicCheck = ((++inst.perDrawVerifyTick % 30u) == 0u);
    if (changed || periodicCheck) {
      bool anyDead = false;
      if (!ctrlRevChanged && !inst.renderLayerRenderers.empty()) {
        for (const auto& rRef : inst.renderLayerRenderers) {
          if (!Alive(rRef.Get())) { anyDead = true; break; }
        }
      }
      const bool needRescan = ctrlRevChanged || anyDead || inst.renderLayerRenderers.empty();
      if (needRescan) ensureSpawnRenderers(true);
      for (const auto& rRef : inst.weatherRenderers) {
        if (auto ren = rRef.Get(); Alive(ren)) {
          RuntimeCharacterSurface::SyncNativePerDraw(ren, *nativePerDraw, fullInit || ctrlRevChanged || anyDead);
        }
      }
      if (changed && !inst.renderLayerRenderers.empty()) {
        inst.appliedNativePerDraw = *nativePerDraw;
        inst.perDrawInitialized = true;
      }
    }
  }
  if (api.setLocalScale && FullResourceReload::api.goTransform) {
    // Unity-parented child slots inherit their parent Transform's lossy scale automatically;
    // callers pass childInst.resolvedSlotScale ({1,1,1} by default) for parented children
    // and anchorScale * resolvedSlotScale for independent spawned slots.
    const std::array<float, 3> desiredScale = targetScale;
    const float ds = std::abs(desiredScale[0] - inst.appliedScale[0]) +
                     std::abs(desiredScale[1] - inst.appliedScale[1]) +
                     std::abs(desiredScale[2] - inst.appliedScale[2]);
    if (!inst.scaleInitialized || ds > 1e-3f) {
      try {
        if (auto rootTr = Call(FullResourceReload::api.goTransform, rootGo); Alive(rootTr)) {
          WriteVec3(api.setLocalScale, rootTr, desiredScale);
          inst.appliedScale = desiredScale;
          inst.scaleInitialized = true;
        }
      } catch (...) {}
    }
  }
}

SlotInstance* PickActiveLeadInstance(SlotInstance& leadSlot) noexcept {
  // Primary ensemble stays anchored to &leadSlot when active (mirrors, including UI & NPC,
  // now run their own complete companion/prop ensembles!).
  if (!leadSlot.isSpawned && leadSlot.active && Alive(leadSlot.root.Get()))
    return &leadSlot;
  for (auto& [ptr, m] : leadSlot.mirrorInstances) {
    if (m && !m->isSpawned && m->active && Alive(m->root.Get()))
      return m.get();
  }
  return nullptr;
}

void EnsureAuthorPrefabSpawned(const Package& pkg,
                               const EiemControlProgram::Program::ActorPrefab& prefab,
                               SlotInstance& inst,
                               int& clonesThisFrame) noexcept {
  auto generation = DemandLoadingProbe::CurrentInstalledGeneration();
  const auto serial = generation ? generation->serial : 0;
  if (generation && inst.authorSpawn && !inst.authorSpawn->failed &&
      inst.authorSpawn->prefabId == prefab.id &&
      inst.authorSpawn->generation != serial) {
    try {
      if (ResolveAuthorPrefabSource(*generation, pkg.id, prefab) == inst.authorSpawn->source)
        inst.authorSpawn->generation = serial;
    } catch (const std::exception&) {}
  }
  if (!inst.authorSpawn || inst.authorSpawn->generation != serial ||
      inst.authorSpawn->prefabId != prefab.id ||
      (inst.authorSpawn->hasSpawnedInstance && !Alive(inst.authorSpawn->instance.Get()))) {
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
      const size_t solversOff = DisableStandInSolvers(cloned.Get());
      const size_t colOff = DisableStandInColliders(cloned.Get());
      const bool wantStandInCloth = RuntimeControls::stageEngine.global.standInClothEnabled;
      if (!wantStandInCloth) GameAnimationCloth::ConfigureStandInCloth(cloned.Get(), false);
      if (api.setActive) {
        unsigned char on = 1;
        void* actArgs[] = {&on};
        Call(api.setActive, cloned.Get(), actArgs);
      }
      spawn->instance = std::move(cloned);
      spawn->hasSpawnedInstance = true;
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
      if (wantStandInCloth) {
        const int32_t targetMode = HasActiveUIModel() ? GameAnimationCloth::UnscaledUpdateMode() : 0;
        GameAnimationCloth::ConfigureStandInCloth(spawn->instance.Get(), true, targetMode);
      }
      auto rootTr = Call(FullResourceReload::api.goTransform, spawn->instance.Get());
      std::vector<RuntimeGlobalBonePoses::PreScannedBone> preScanned;
      CollectBoneIndex(rootTr, inst.leafBones, inst.pathBones, inst.exactBones, inst.restPoses, &inst.restPosesByTransform, &preScanned);
      inst.root = spawn->instance;
      spawn->hasSpawnedInstance = true;
      inst.animator = spawn->animator;
      inst.isSpawned = true;
      CacheSpawnedRenderObjects(inst, spawn->instance.Get());
      inst.metrics = RuntimeGameBones::MeasureFromLeafBones(rootTr, inst.leafBones, {}, prefab.name);
      RuntimeGlobalBonePoses::NotifySpawnedRoot(spawn->instance.Get(), prefab.name, &preScanned, &inst.restPosesByTransform);
      ++spawnRevision;
      Log("[STAGE-AUTHOR-SPAWN] mod=%s prefab=%s bones=%zu height=%.3f collidersOff=%zu solversOff=%zu",
          pkg.id.c_str(), prefab.id.c_str(), inst.leafBones.size(), inst.metrics.height, colOff, solversOff);
    } else if (!prefab.parts.empty()) {
      // Pure visual Format 3 sub-model spawn from [Part...] Meshes + native Materials:
      // static props -> MeshFilter + MeshRenderer; skinned attachments -> trimmed bone tree + SkinnedMeshRenderer.
      // Zero donor enemy/NPC prefabs, zero Colliders, zero Animator controllers.
      const std::string& resMod = prefab.sourcePackage.empty() ? pkg.id : prefab.sourcePackage;
      auto authorIt = generation->authors.find(resMod);
      Require(authorIt != generation->authors.end() && authorIt->second && authorIt->second->catalog,
              "ActorPrefab source Mod catalog absent: " + resMod);
      auto catalogPtr = authorIt->second->catalog;
      const auto& manifest = catalogPtr->Manifest();
      if (!spawn->partsPrepared) {
        if (!RuntimeShapes::requestSwitchMaterial) return;
        Require(queueEvent, "ActorPrefab part disk worker unavailable");
        spawn->partLoads.reserve(prefab.parts.size());
        for (const auto& partId : prefab.parts) {
          const auto& partDecl = manifest.parts.at(partId);
          Require(!partDecl.mesh.empty(), "ActorPrefab part requires a Mesh resource: " + partId);
          SpawnedAuthorPrefab::PartLoad pl;
          pl.partId = partId;
          pl.materialId = partDecl.material;
          pl.diskJob = std::make_shared<AuthorPartMeshLoad>();
          pl.diskJob->catalog = catalogPtr;
          pl.diskJob->partId = partId;
          {
            std::lock_guard<std::mutex> lock(authorInputMutex);
            authorPartMeshQueue.emplace_back(pl.diskJob);
          }
          if (!partDecl.material.empty()) {
            pl.materialSwitch = RuntimeShapes::requestSwitchMaterial(nullptr, resMod, partDecl.material, false, false);
            Require(bool(pl.materialSwitch), "ActorPrefab part material switch unavailable: " + partDecl.material);
          }
          spawn->partLoads.push_back(std::move(pl));
        }
        SetEvent(queueEvent);
        spawn->partsPrepared = true;
      }

      bool allReady = true;
      for (auto& pl : spawn->partLoads) {
        if (!pl.diskJob || !pl.diskJob->ready.load(std::memory_order_acquire)) {
          allReady = false;
          continue;
        }
        Require(pl.diskJob->error.empty(), pl.diskJob->error);
        const auto& mesh = *pl.diskJob->mesh;
        if (!pl.meshBundle) {
          pl.meshBundle = RequestAuthorMemoryBundle("eff-mesh:" + mesh.native.first, mesh.declaration.hash, mesh.input);
          if (!pl.meshBundle) {
            allReady = false;
            continue;
          }
          pl.meshAssetPath = mesh.declaration.path;
          auto& asset = pl.meshBundle->assets.try_emplace(pl.meshAssetPath).first->second;
          if (!asset.assetType.Get()) asset.assetType = api.meshType;
        }
        Require(pl.meshBundle->error.empty(), pl.meshBundle->error);
        const auto& asset = pl.meshBundle->assets.at(pl.meshAssetPath);
        Require(asset.error.empty(), asset.error);
        if (!Alive(asset.object.Get())) allReady = false;
        if (pl.materialSwitch) {
          const auto status = pl.materialSwitch->status;
          Require(status != RuntimeShapes::SwitchMaterial::Failed,
                  "ActorPrefab part material load failed: " + pl.materialId);
          if (status == RuntimeShapes::SwitchMaterial::Ready && !Alive(pl.materialSwitch->object.Get())) {
            Require(false, "ActorPrefab part material was destroyed before spawn: " + pl.materialId);
          }
          if (status != RuntimeShapes::SwitchMaterial::Ready) allReady = false;
        }
      }
      if (!allReady || clonesThisFrame >= 2) return;
      ++clonesThisFrame;

      Require(api.meshType.Get() && api.meshFilterType.Get() && api.setFilterMesh &&
                  api.meshRendererType.Get() && api.setSharedMaterial,
              "ActorPrefab Unity Mesh/Renderer API unavailable");
      RuntimeAuthorTransforms::Bind();
      auto rootPair = RuntimeAuthorTransforms::Create("EFF_ActorPrefab_" + prefab.name, nullptr);
      spawn->instance = rootPair.first;
      spawn->hasSpawnedInstance = true;

      size_t skinnedCount = 0;
      for (const auto& pl : spawn->partLoads) {
        if (pl.diskJob && pl.diskJob->mesh && !pl.diskJob->mesh->declaration.bones.empty())
          ++skinnedCount;
      }

      std::string skelId;
      if (!prefab.skeleton.empty()) {
        skelId = prefab.skeleton.substr(8);
        auto skel = catalogPtr->GetSkeleton(skelId);
        const size_t nodeCount = skel->nodes.size();
        std::vector<bool> keep(nodeCount, skinnedCount == 0);
        if (skinnedCount > 0 && nodeCount > 0) {
          std::map<std::string, size_t> byExactPath;
          std::map<std::string, size_t> byLowerPath;
          std::map<std::string, size_t> byLowerLeaf;
          std::vector<std::vector<size_t>> childrenOf(nodeCount);
          for (size_t i = 0; i < nodeCount; ++i) {
            const auto& n = skel->nodes[i];
            byExactPath.try_emplace(n.path, i);
            byLowerPath.try_emplace(EiemRigProfile::NormalizeKey(n.path), i);
            const auto slash = n.path.find_last_of('/');
            const auto leaf = slash == std::string::npos ? n.path : n.path.substr(slash + 1);
            byLowerLeaf.try_emplace(EiemRigProfile::NormalizeKey(leaf), i);
            if (n.parent >= 0 && size_t(n.parent) < nodeCount)
              childrenOf[size_t(n.parent)].push_back(i);
          }
          bool anyMatched = false;
          for (const auto& pl : spawn->partLoads) {
            for (const auto& bPath : pl.diskJob->mesh->declaration.bones) {
              size_t idx = nodeCount;
              if (auto it = byExactPath.find(bPath); it != byExactPath.end()) idx = it->second;
              else if (auto it2 = byLowerPath.find(EiemRigProfile::NormalizeKey(bPath)); it2 != byLowerPath.end())
                idx = it2->second;
              else {
                const auto slash = bPath.find_last_of('/');
                const auto leaf = EiemRigProfile::NormalizeKey(slash == std::string::npos ? bPath : bPath.substr(slash + 1));
                if (auto it3 = byLowerLeaf.find(leaf); it3 != byLowerLeaf.end()) idx = it3->second;
              }
              if (idx >= nodeCount) continue;
              anyMatched = true;
              // Keep bone + all direct children (e.g. Ball_L_End / Ball_R_End cloth tip bones) + all ancestors.
              for (size_t cIdx : childrenOf[idx]) keep[cIdx] = true;
              int cur = int(idx);
              while (cur >= 0 && size_t(cur) < nodeCount) {
                keep[size_t(cur)] = true;
                cur = skel->nodes[size_t(cur)].parent;
              }
            }
          }
          if (!anyMatched) std::fill(keep.begin(), keep.end(), true);
        }
        RuntimeBones::BindMethods();
        for (size_t i = 0; i < nodeCount; ++i) {
          if (!keep[i]) continue;
          const auto& node = skel->nodes[i];
          if (node.path.empty()) {
            spawn->boneNodes.emplace("", rootPair.second);
            continue;
          }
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
          RuntimeBones::Write(created.second.Get(), rest);
          spawn->boneNodes.emplace(node.path, created.second);
        }
        if (skinnedCount > 0 && RuntimeAuthorTransforms::api.animator.Get()) {
          // Attach a lightweight controller-less Animator so RuntimeGlobalCloth can bind
          // spring cloth profiles (e.g. RulePelvisBallPhysics) onto skinned ActorPrefab bones.
          void* addArgs[] = {RuntimeAuthorTransforms::api.animator.Get()};
          void* animComp = Call(RuntimeAuthorTransforms::api.add, rootPair.first.Get(), addArgs);
          if (Alive(animComp)) {
            if (api.setAnimatorCulling) {
              int alwaysAnimate = 0;
              void* cArgs[] = {&alwaysAnimate};
              try { Call(api.setAnimatorCulling, animComp, cArgs); } catch (...) {}
            }
            spawn->animator = Ref::Make(animComp, true);
          }
        }
      }

      std::map<std::string, void*> boneByLowerPath;
      std::map<std::string, void*> boneByLowerLeaf;
      for (const auto& [bPath, bRef] : spawn->boneNodes) {
        if (!Alive(bRef.Get())) continue;
        boneByLowerPath.try_emplace(EiemRigProfile::NormalizeKey(bPath), bRef.Get());
        const auto slash = bPath.find_last_of('/');
        const auto leaf = slash == std::string::npos ? bPath : bPath.substr(slash + 1);
        boneByLowerLeaf.try_emplace(EiemRigProfile::NormalizeKey(leaf), bRef.Get());
      }

      size_t totalVerts = 0;
      size_t totalBonesMatched = 0;
      size_t totalBonesExpected = 0;
      bool anySkinRootSet = false;
      bool anyBoundsSet = false;
      bool anyMeshVerified = false;
      bool anyMatAssigned = false;

      auto assignRendererMaterial = [&](void* ren, void* matObj) {
        if (!Alive(ren) || !Alive(matObj)) return;
        if (api.setSharedMaterials && api.materialClass && api.setArrayItem) {
          auto matArr = Ref::Make(il2cpp_array_new(api.materialClass, 1), false);
          if (matArr.Get()) {
            int idx = 0;
            void* setArgs[] = {matObj, &idx};
            Call(api.setArrayItem, matArr.Get(), setArgs);
            void* mArgs[] = {matArr.Get()};
            Call(api.setSharedMaterials, ren, mArgs);
            anyMatAssigned = true;
            return;
          }
        }
        void* matArgs[] = {matObj};
        Call(api.setSharedMaterial, ren, matArgs);
        anyMatAssigned = true;
      };

      for (const auto& pl : spawn->partLoads) {
        auto partPair = RuntimeAuthorTransforms::Create(pl.partId, rootPair.second.Get());
        void* meshObj = pl.meshBundle->assets.at(pl.meshAssetPath).object.Get();
        void* matObj = pl.materialSwitch ? pl.materialSwitch->object.Get() : nullptr;
        if (Alive(meshObj) && RuntimeShapes::api.vertexCount) {
          try { totalVerts += size_t((std::max)(0, Scalar<int>(RuntimeShapes::api.vertexCount, meshObj))); } catch (...) {}
        }
        const auto& bonePaths = pl.diskJob->mesh->declaration.bones;
        if (bonePaths.empty()) {
          void* mfArgs[] = {api.meshFilterType.Get()};
          void* mf = Call(RuntimeAuthorTransforms::api.add, partPair.first.Get(), mfArgs);
          void* mrArgs[] = {api.meshRendererType.Get()};
          void* mr = Call(RuntimeAuthorTransforms::api.add, partPair.first.Get(), mrArgs);
          Require(Alive(mf) && Alive(mr), "ActorPrefab MeshFilter/MeshRenderer creation failed");
          void* mArgs[] = {meshObj};
          Call(api.setFilterMesh, mf, mArgs);
          assignRendererMaterial(mr, matObj);
          anyMeshVerified = true;
        } else {
          Require(RuntimeGameBones::api.skinType.Get() && api.setSkinMesh && api.setSkinBones &&
                      api.transformClass && api.setArrayItem,
                  "ActorPrefab SkinnedMeshRenderer API unavailable");
          void* smrArgs[] = {RuntimeGameBones::api.skinType.Get()};
          void* smr = Call(RuntimeAuthorTransforms::api.add, partPair.first.Get(), smrArgs);
          Require(Alive(smr), "ActorPrefab SkinnedMeshRenderer creation failed");

          // 1. Build the exact Transform[] bone palette FIRST (Unity requires set_bones BEFORE set_sharedMesh!).
          auto boneArr = Ref::Make(il2cpp_array_new(api.transformClass, bonePaths.size()), false);
          Require(boneArr.Get(), "ActorPrefab bone array allocation failed");
          void* firstBoneTr = nullptr;
          totalBonesExpected += bonePaths.size();
          for (size_t i = 0; i < bonePaths.size(); ++i) {
            const auto& bp = bonePaths[i];
            void* bTr = nullptr;
            if (auto it = spawn->boneNodes.find(bp); it != spawn->boneNodes.end()) bTr = it->second.Get();
            else if (auto it2 = boneByLowerPath.find(EiemRigProfile::NormalizeKey(bp)); it2 != boneByLowerPath.end())
              bTr = it2->second;
            else {
              const auto slash = bp.find_last_of('/');
              const auto leaf = EiemRigProfile::NormalizeKey(slash == std::string::npos ? bp : bp.substr(slash + 1));
              if (auto it3 = boneByLowerLeaf.find(leaf); it3 != boneByLowerLeaf.end()) bTr = it3->second;
              if (!Alive(bTr)) {
                std::string anc = bp;
                while (!Alive(bTr)) {
                  const auto sl = anc.find_last_of('/');
                  if (sl == std::string::npos || sl == 0) break;
                  anc.resize(sl);
                  if (auto itA = spawn->boneNodes.find(anc); itA != spawn->boneNodes.end() && Alive(itA->second.Get())) {
                    bTr = itA->second.Get();
                  } else {
                    const auto lowAnc = EiemRigProfile::NormalizeKey(anc);
                    if (auto itA2 = boneByLowerPath.find(lowAnc); itA2 != boneByLowerPath.end() && Alive(itA2->second)) {
                      bTr = itA2->second;
                    } else {
                      const auto sl2 = anc.find_last_of('/');
                      const auto ancLeaf = EiemRigProfile::NormalizeKey(sl2 == std::string::npos ? anc : anc.substr(sl2 + 1));
                      if (auto itA3 = boneByLowerLeaf.find(ancLeaf); itA3 != boneByLowerLeaf.end() && Alive(itA3->second)) {
                        bTr = itA3->second;
                      }
                    }
                  }
                }
              }
            }
            if (Alive(bTr)) {
              ++totalBonesMatched;
            } else {
              bTr = rootPair.second.Get();
            }
            if (!firstBoneTr) firstBoneTr = bTr;
            int idx = int(i);
            void* setArgs[] = {bTr, &idx};
            Call(api.setArrayItem, boneArr.Get(), setArgs);
          }

          void* rootBoneTr = rootPair.second.Get();
          if (auto rIt = spawn->boneNodes.find("Root"); rIt != spawn->boneNodes.end() && Alive(rIt->second.Get()))
            rootBoneTr = rIt->second.Get();
          else if (Alive(firstBoneTr))
            rootBoneTr = firstBoneTr;

          // 2. Bind rootBone + skinningRoot (Endfield GPU-skinning SRP requires m_SkinningRoot!).
          if (api.setSkinRootBone) {
            void* rbArgs[] = {rootBoneTr};
            Call(api.setSkinRootBone, smr, rbArgs);
          }
          if (api.setSkinningRoot) {
            void* srArgs[] = {rootBoneTr};
            Call(api.setSkinningRoot, smr, srArgs);
            anySkinRootSet = true;
          } else if (api.setSkinningRootIcall) {
            api.setSkinningRootIcall(smr, rootBoneTr);
            anySkinRootSet = true;
          }

          // 3. Apply bones -> sharedMesh -> sharedMaterials -> localBounds -> updateWhenOffscreen
          //    (exact native Unity binding order verified in MeshNativeAcceptance!).
          void* bArgs[] = {boneArr.Get()};
          Call(api.setSkinBones, smr, bArgs);
          void* mArgs[] = {meshObj};
          Call(api.setSkinMesh, smr, mArgs);
          assignRendererMaterial(smr, matObj);

          if (api.setSkinBounds || UnityApi::CanSetSmrLocalBounds()) {
            std::array<float, 6> bounds{0.f, 0.f, 0.10f, 1.0f, 1.0f, 1.0f};
            if (api.getMeshBounds && Alive(meshObj)) {
              try {
                const auto mb = Scalar<std::array<float, 6>>(api.getMeshBounds, meshObj);
                if (std::isfinite(mb[0]) && std::isfinite(mb[1]) && std::isfinite(mb[2]) &&
                    std::isfinite(mb[3]) && std::isfinite(mb[4]) && std::isfinite(mb[5])) {
                  bounds = mb;
                  for (size_t k = 3; k < 6; ++k) bounds[k] = (std::max)(std::fabs(bounds[k]) + 0.75f, 1.0f);
                }
              } catch (...) {}
            }
            if (UnityApi::SetSmrLocalBounds(smr, bounds)) {
              anyBoundsSet = true;
            } else if (api.setSkinBounds) {
              void* bdArgs[] = {bounds.data()};
              try {
                Call(api.setSkinBounds, smr, bdArgs);
                anyBoundsSet = true;
              } catch (...) {}
            }
          }
          if (!anyBoundsSet && RuntimeGameBones::api.setUpdateWhenOffscreen) {
            unsigned char on = 1;
            void* oArgs[] = {&on};
            Call(RuntimeGameBones::api.setUpdateWhenOffscreen, smr, oArgs);
          }
          if (api.getSkinMesh) {
            try { anyMeshVerified = (Call(api.getSkinMesh, smr) == meshObj); } catch (...) {}
          } else {
            anyMeshVerified = true;
          }
        }
      }

      std::vector<RuntimeGlobalBonePoses::PreScannedBone> preScanned;
      CollectBoneIndex(rootPair.second.Get(), inst.leafBones, inst.pathBones, inst.exactBones,
                       inst.restPoses, &inst.restPosesByTransform, &preScanned);
      inst.root = spawn->instance;
      spawn->hasSpawnedInstance = true;
      inst.animator = spawn->animator;
      inst.isSpawned = true;
      inst.activeSkeletonId = skelId;
      CacheSpawnedRenderObjects(inst, spawn->instance.Get());
      inst.metrics = RuntimeGameBones::MeasureFromLeafBones(rootPair.second.Get(), inst.leafBones, {}, prefab.name);
      if (!inst.leafBones.empty())
        RuntimeGlobalBonePoses::NotifySpawnedRoot(spawn->instance.Get(), prefab.name, &preScanned, &inst.restPosesByTransform);
      ++spawnRevision;
      Log("[STAGE-AUTHOR-PARTS-SPAWN] mod=%s sourceMod=%s prefab=%s parts=%zu skinned=%zu bones=%zu verts=%zu matchedBones=%zu/%zu meshOk=%d skinRoot=%d bounds=%d matOk=%d",
          pkg.id.c_str(), resMod.c_str(), prefab.id.c_str(), spawn->partLoads.size(),
          skinnedCount, spawn->boneNodes.size(), totalVerts, totalBonesMatched, totalBonesExpected,
          int(anyMeshVerified), int(anySkinRootSet), int(anyBoundsSet), int(anyMatAssigned));
    } else if (!prefab.skeleton.empty()) {
      // Pure Format 3 bone-only Skeleton spawn (Transform hierarchy; visible custom models use native EFF Format 3 Mods!).
      if (clonesThisFrame >= 2) return;
      ++clonesThisFrame;
      RuntimeAuthorTransforms::Bind();
      const std::string& resMod = prefab.sourcePackage.empty() ? pkg.id : prefab.sourcePackage;
      auto& catalog = *generation->authors.at(resMod)->catalog;
      const auto skelId = prefab.skeleton.substr(8);
      auto skel = catalog.GetSkeleton(skelId);
      auto rootPair = RuntimeAuthorTransforms::Create("EFF_ActorPrefab_" + prefab.name, nullptr);
      spawn->instance = rootPair.first;
      spawn->hasSpawnedInstance = true;
      for (const auto& node : skel->nodes) {
        if (node.path.empty()) {
          spawn->boneNodes.emplace("", rootPair.second);
          continue;
        }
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
      std::vector<RuntimeGlobalBonePoses::PreScannedBone> preScanned;
      CollectBoneIndex(rootPair.second.Get(), inst.leafBones, inst.pathBones, inst.exactBones, inst.restPoses, &inst.restPosesByTransform, &preScanned);
      inst.root = spawn->instance;
      inst.isSpawned = true;
      inst.activeSkeletonId = skelId;
      CacheSpawnedRenderObjects(inst, spawn->instance.Get());
      inst.metrics = RuntimeGameBones::MeasureFromLeafBones(rootPair.second.Get(), inst.leafBones, {}, prefab.name);
      ++spawnRevision;
      Log("[STAGE-AUTHOR-SKELETON] mod=%s prefab=%s nodes=%zu height=%.3f leg=%.3f",
          pkg.id.c_str(), prefab.id.c_str(), skel->nodes.size(),
          inst.metrics.height, inst.metrics.legLength);
    }
  } catch (const std::exception& error) {
    const std::string errText = error.what();
    const std::string savedPrefabId = spawn->prefabId;
    const auto savedSource = spawn->source;
    const auto savedGen = spawn->generation;
    spawn->Reset();
    spawn->prefabId = savedPrefabId;
    spawn->source = savedSource;
    spawn->generation = savedGen;
    spawn->failed = true;
    spawn->error = errText;
    Log("[STAGE-AUTHOR-GAP] mod=%s prefab=%s reason=%s", pkg.id.c_str(), prefab.id.c_str(), errText.c_str());
  }
}

// Unified runtime Format-3 appearance Mod overlay for BOTH Stage-summoned AND Open-World
// templateType=1 NPCs (NPCAvatarManager.CreateNpcComponent loads standalone Mesh/Material bundles
// without serialized SkinnedMeshRenderers, so DemandNativeAssembly skips them).
// Strictly hit-only (O(1) target mesh hash lookup skips all unmodded pedestrians/NPCs with zero work)
// and supports instant in-place F10 / F11 / Ins restore & re-apply!
struct NpcModPartLoad {
  std::string modId;
  std::string partId;
  std::string materialId;
  std::string marker;
  unsigned materialSlot = 0;
  bool additive = false;
  bool scopedMaterial = false;
  std::shared_ptr<AuthorPartMeshLoad> diskJob;
  std::shared_ptr<AuthorBundle> meshBundle;
  std::string meshAssetPath;
  RuntimeShapes::SwitchMaterialLease materialSwitch;
  bool failed = false;
  bool materialFailed = false;
};

struct NpcModTargetPlan {
  std::string modId;
  std::string ruleId;
  EiemDirectory::Identity target;
  bool skip = false;
  bool baseReplace = false;
  std::vector<NpcModPartLoad> parts;
};

struct SavedVanillaSmr {
  Ref smr;
  Ref go;
  Ref mesh;
  Ref bones;
  Ref rootBone;
  Ref skinningRoot;
  Ref sharedMaterials;
  std::string goName;
  bool enabled = true;
  bool forceOff = false;
  bool wroteEnabled = false;
  bool wroteForceOff = false;
};

struct NpcModOverlayEntry {
  Ref root;
  std::string charId;
  std::vector<uint64_t> npcMeshPathHashes;
  bool isStage = false;
  uint64_t generation = 0;
  bool modsHidden = false;
  uint64_t controlRev = 0;
  bool prepared = false;
  bool applied = false;
  bool hadActiveMods = false;
  std::set<std::string> origMeshNames;
  std::vector<NpcModTargetPlan> plans;
  std::map<std::string, EiemDemandGenerationDiff::Mod> modSnapshots;
  std::map<void*, SavedVanillaSmr> savedSmrs;
  std::vector<Ref> createdSiblings;
};

std::map<void*, NpcModOverlayEntry> npcModOverlays;
uint64_t lastNpcWorldRecheckGenSerial = ~uint64_t(0);
bool npcHasUnappliedOverlays = false;
uint64_t lastNpcPumpGenSerial = ~uint64_t(0);
uint64_t lastNpcPumpCtrlRev = ~uint64_t(0);
uint64_t lastNpcPumpSceneRev = ~uint64_t(0);
uint64_t lastNpcPumpWorldRev = ~uint64_t(0);
bool lastNpcPumpModsHidden = false;

struct NpcModRuleMatch {
  std::string modId;
  std::shared_ptr<EiemDemandNativeAssembly::Author> author;
  std::string ruleId;
  EiemDirectory::Identity target;
  bool skip = false;
  bool baseReplace = false;
  std::vector<std::string> partIds;
};

std::vector<NpcModRuleMatch> BuildNpcModMatches(
    const std::set<std::string>& origMeshNames,
    const std::set<EiemDirectory::Identity>& allowedLogicalTargets,
    const std::shared_ptr<const DemandLoadingProbe::InstalledGeneration>& generation,
    bool modsHidden) noexcept {
  std::vector<NpcModRuleMatch> out;
  if (modsHidden || !generation || origMeshNames.empty() || allowedLogicalTargets.empty()) return out;
  std::set<std::pair<std::string, std::string>> allowedNorm;
  for (const auto& id : allowedLogicalTargets) {
    const std::string normPath = FullResourceReload::NormalizeAssetPath(id.path);
    const std::string normAsset = EiemRigProfile::NormalizeKey(id.asset);
    if (!normPath.empty() && !normAsset.empty()) {
      allowedNorm.emplace(normPath, normAsset);
    }
  }
  if (allowedNorm.empty()) return out;
  std::set<std::string> baseClaimed;
  for (const auto& [modId, author] : generation->authors) {
    if (!author || !author->catalog) continue;
    if (RuntimeControls::disabledAppearanceMods.count(modId) ||
        generation->disabledAppearanceMods.count(modId))
      continue;
    for (const auto& [ruleId, rule] : author->package.rules) {
      for (const auto& [lodIdx, targetId] : rule.targets) {
        const std::string normPath = FullResourceReload::NormalizeAssetPath(targetId.path);
        const std::string normAsset = EiemRigProfile::NormalizeKey(targetId.asset);
        if (normPath.empty() || normAsset.empty() || !origMeshNames.count(normAsset) ||
            !allowedNorm.count({normPath, normAsset}))
          continue;
        if (!EiemCharacterMods::AllowsTarget(generation->appearance, targetId, author->package, rule)) continue;
        if (rule.skip) {
          if (!EiemCharacterMods::AllowsBase(generation->appearance, targetId, modId) ||
              baseClaimed.count(normAsset))
            continue;
          baseClaimed.insert(normAsset);
          out.push_back({modId, author, ruleId, targetId, true, true, {}});
          continue;
        }
        const bool allowBase = EiemCharacterMods::AllowsBase(generation->appearance, targetId, modId) &&
                               !baseClaimed.count(normAsset);
        const bool allowAdd = !EiemCharacterMods::ModDisabledByAppearance(generation->appearance, author->package);
        bool hasBasePart = false;
        std::vector<std::string> allowedParts;
        for (const auto& partId : rule.parts) {
          auto pIt = author->package.parts.find(partId);
          if (pIt == author->package.parts.end() || pIt->second.mesh.empty()) continue;
          if (pIt->second.additive ? !allowAdd : !allowBase) continue;
          if (!pIt->second.additive) hasBasePart = true;
          allowedParts.push_back(partId);
        }
        if (!allowedParts.empty()) {
          if (hasBasePart) baseClaimed.insert(normAsset);
          out.push_back({modId, author, ruleId, targetId, false, hasBasePart, std::move(allowedParts)});
        }
      }
    }
  }
  return out;
}

bool DidNpcModOverlayChange(
    const NpcModOverlayEntry& entry,
    const std::shared_ptr<const DemandLoadingProbe::InstalledGeneration>& generation,
    bool curModsHidden) noexcept {
  if (!entry.prepared) return false;
  std::set<EiemDirectory::Identity> allowedTargets;
  if (!entry.npcMeshPathHashes.empty()) {
    DemandLoadingProbe::ResolveTargetsForLogicalPathHashes(entry.npcMeshPathHashes, allowedTargets);
  }
  auto matches = BuildNpcModMatches(entry.origMeshNames, allowedTargets, generation, curModsHidden);
  if (entry.hadActiveMods != !matches.empty()) return true;
  if (!entry.hadActiveMods && matches.empty()) return false;
  if (matches.size() != entry.plans.size()) return true;
  for (size_t i = 0; i < matches.size(); ++i) {
    const auto& m = matches[i];
    const auto& p = entry.plans[i];
    if (m.modId != p.modId || m.ruleId != p.ruleId ||
        FullResourceReload::NormalizeAssetPath(m.target.path) != FullResourceReload::NormalizeAssetPath(p.target.path) ||
        EiemRigProfile::NormalizeKey(m.target.asset) != EiemRigProfile::NormalizeKey(p.target.asset) ||
        m.skip != p.skip || m.partIds.size() != p.parts.size()) {
      return true;
    }
    for (size_t j = 0; j < m.partIds.size(); ++j) {
      if (m.partIds[j] != p.parts[j].partId) return true;
    }
    if (generation) {
      auto curSnap = generation->snapshot.find(m.modId);
      auto oldSnap = entry.modSnapshots.find(m.modId);
      if (curSnap != generation->snapshot.end()) {
        if (oldSnap == entry.modSnapshots.end() || !(oldSnap->second == curSnap->second)) return true;
      } else if (oldSnap != entry.modSnapshots.end()) {
        return true;
      }
    }
  }
  return false;
}

void RetireNpcOverlayPlans(NpcModOverlayEntry& entry, bool deferBundles) noexcept {
  if (deferBundles && RuntimeShapes::managedAlive) {
    for (auto& plan : entry.plans) {
      for (auto& pl : plan.parts) {
        if (pl.meshBundle) {
          pl.meshBundle->retireAfterFrame =
              (std::max)(pl.meshBundle->retireAfterFrame, RuntimeShapes::lastFrame + 4);
        }
      }
    }
  }
  entry.plans.clear();
  entry.modSnapshots.clear();
}

void InvalidateStageSlotWeatherCache(void* rootGo) noexcept {
  if (!rootGo) return;
  for (auto& [k, primary] : slots) {
    ForEachSlotInstance(primary, [&](SlotInstance& inst) {
      if (inst.isSpawned && inst.root.Get() == rootGo) {
        CacheSpawnedRenderObjects(inst, rootGo);
        inst.lastVisCheckRevision = ~uint64_t(0);
      }
    });
  }
}

bool HasNpcModOverlay(void* rootGo) noexcept {
  if (!rootGo || npcModOverlays.empty()) return false;
  if (npcModOverlays.count(rootGo)) return true;
  for (const auto& [ovRoot, ov] : npcModOverlays) {
    void* r = ov.root.Get();
    if (!Alive(r)) continue;
    try {
      if (r == rootGo || FullResourceReload::RootContains(r, rootGo) || FullResourceReload::RootContains(rootGo, r))
        return true;
    } catch (...) {}
  }
  return false;
}

// Recognizes EFF DemandNativeAssembly provenance markers on Mesh names,
// Renderer GameObject names, and AddPartAnchor direct child GameObjects.
// Supports static (uncontrolled) parts, dynamic/shape parts, MaterialSwitch
// (__EFF_SWITCH[_<scope>] / __EFF_OUTGOING), LazyMaterial (__EFF_LAZY[_<scope>]),
// and distinguishes animation-only anchors (which do not replace meshes).
struct ParsedEffMarker {
  bool isNativeMarker = false;
  bool isAnimationAnchor = false;
  std::string normTargetAsset;
};

ParsedEffMarker ParseEffNativeMarker(const std::string& rawMarker) noexcept {
  ParsedEffMarker res;
  if (rawMarker.empty()) return res;

  std::string marker = rawMarker;
  for (;;) {
    constexpr std::string_view kInst = " (Instance)";
    constexpr std::string_view kClone = " (Clone)";
    if (marker.size() > kInst.size() &&
        marker.compare(marker.size() - kInst.size(), kInst.size(), kInst) == 0) {
      marker.resize(marker.size() - kInst.size());
    } else if (marker.size() > kClone.size() &&
               marker.compare(marker.size() - kClone.size(), kClone.size(), kClone) == 0) {
      marker.resize(marker.size() - kClone.size());
    } else {
      break;
    }
  }
  if (marker.empty()) return res;

  bool hadOutgoing = false;
  if (EiemMaterialSwitch::OutgoingMarker(marker)) {
    hadOutgoing = true;
    res.isNativeMarker = true;
    marker.resize(marker.size() - EiemMaterialSwitch::outgoingSuffix.size());
  }

  if (const auto* spec = RuntimeControls::FindPartSpec(marker)) {
    res.isNativeMarker = true;
    res.isAnimationAnchor = !hadOutgoing && spec->animationAnchor;
    res.normTargetAsset = EiemRigProfile::NormalizeKey(spec->target.asset);
    return res;
  }

  std::string base = marker;
  bool hadSwitchOrLazy = false;
  size_t baseSize = base.size();
  uint64_t lazyScope = 0;
  if (EiemMaterialSwitch::HasLazyMarker(base, baseSize, lazyScope)) {
    hadSwitchOrLazy = true;
    base.resize(baseSize);
  } else {
    baseSize = base.size();
    if (EiemMaterialSwitch::MarkerScope(base, baseSize) != 0) {
      hadSwitchOrLazy = true;
      base.resize(baseSize);
    }
    constexpr std::string_view kSwitch = "__EFF_SWITCH";
    if (base.size() >= kSwitch.size() &&
        base.compare(base.size() - kSwitch.size(), kSwitch.size(), kSwitch) == 0) {
      hadSwitchOrLazy = true;
      base.resize(base.size() - kSwitch.size());
    }
  }

  if (hadSwitchOrLazy) {
    if (const auto* spec = RuntimeControls::FindPartSpec(base)) {
      res.isNativeMarker = true;
      res.isAnimationAnchor = !hadOutgoing && spec->animationAnchor;
      res.normTargetAsset = EiemRigProfile::NormalizeKey(spec->target.asset);
      return res;
    }
    res.isNativeMarker = true;
  }

  for (std::string_view tag : {std::string_view{"__EFF_PART_"}, std::string_view{"__EFF_SHAPE_"}}) {
    const size_t pos = base.rfind(tag);
    if (pos != std::string::npos && pos + tag.size() < base.size()) {
      res.isNativeMarker = true;
      res.normTargetAsset = EiemRigProfile::NormalizeKey(base.substr(0, pos));
      return res;
    }
  }
  return res;
}

struct NpcSmrCandidate {
  void* smr = nullptr;
  void* mesh = nullptr;
  void* smrTr = nullptr;
  void* parentTr = nullptr;
  std::string normMeshName;
};

struct NpcNativeCoverage {
  std::vector<NpcSmrCandidate> vanillaCandidates;
  std::unordered_set<void*> nativeSmrs;
  std::set<std::string> nativeTargets;
};

// Classifies every SkinnedMeshRenderer under rootGo as either already covered by
// native DemandNativeAssembly (primary in-place SMR via AddPartAnchor child, appended
// sibling SMR via Mesh.name/GameObject.name, outgoing MaterialSwitch SMR, or detached
// sibling fallback) OR an uncovered vanilla SMR eligible for runtime NPC Mod Overlay.
NpcNativeCoverage ClassifyNpcNativeCoverage(void* rootGo) noexcept {
  NpcNativeCoverage out;
  if (!Alive(rootGo) || !FullResourceReload::api.components ||
      !RuntimeGameBones::api.skinType.Get() || !RuntimeShapes::api.name) {
    return out;
  }

  std::vector<NpcSmrCandidate> pending;
  std::set<std::pair<std::string, void*>> nativeTargetParents;

  auto recordNative = [&](void* smr, void* parentTr, const std::string& normTarget) {
    out.nativeSmrs.insert(smr);
    if (!normTarget.empty()) {
      out.nativeTargets.insert(normTarget);
      if (parentTr) nativeTargetParents.emplace(normTarget, parentTr);
    }
  };

  try {
    unsigned char inactive = 1;
    void* compArgs[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
    auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, compArgs), false);
    for (void* smr : FullResourceReload::ReferenceArray(arr.Get())) {
      if (!Alive(smr)) continue;
      void* mesh = RuntimeShapes::SourceMesh(smr);
      const std::string rawMeshName = Alive(mesh) ? String(Call(RuntimeShapes::api.name, mesh)) : std::string{};
      const std::string normRawMeshName = EiemRigProfile::NormalizeKey(rawMeshName);
      void* smrTr = RuntimeGameBones::api.componentTransform ? Call(RuntimeGameBones::api.componentTransform, smr) : nullptr;
      void* parentTr = (Alive(smrTr) && FullResourceReload::api.parent) ? Call(FullResourceReload::api.parent, smrTr) : nullptr;

      // 1) Mesh.name check (appended/split/additive sibling SMRs whose Mesh carries __EFF_PART_/__EFF_SHAPE_).
      if (!rawMeshName.empty()) {
        const auto parsed = ParseEffNativeMarker(rawMeshName);
        if (parsed.isNativeMarker && !parsed.isAnimationAnchor) {
          recordNative(smr, parentTr, parsed.normTargetAsset);
          continue;
        }
      }

      // 2) GameObject.name check (appended/outgoing sibling SMRs tagged with __EFF_RENDERER_PART__<marker>).
      void* go = FullResourceReload::api.componentGo ? Call(FullResourceReload::api.componentGo, smr) : nullptr;
      if (Alive(go)) {
        const std::string goMarker = EiemDirectory::RendererPartMarker(String(Call(RuntimeShapes::api.name, go)));
        if (!goMarker.empty()) {
          const auto parsed = ParseEffNativeMarker(goMarker);
          if (parsed.isNativeMarker && !parsed.isAnimationAnchor) {
            recordNative(smr, parentTr, parsed.normTargetAsset);
            continue;
          }
        }
      }

      // 3) Direct child AddPartAnchor / appended-child check (primary in-place native replacements
      //    preserve original Mesh.name and GameObject.name and carry identity on a direct child).
      //    Require target match when known so an unrelated nested SMR cannot falsely claim a parent SMR.
      bool matchedByAnchorChild = false;
      if (Alive(smrTr) && FullResourceReload::api.childCount && FullResourceReload::api.getChild) {
        const int childCount = Scalar<int>(FullResourceReload::api.childCount, smrTr);
        for (int ci = 0; ci < childCount; ++ci) {
          void* cArgs[] = {&ci};
          void* childTr = Call(FullResourceReload::api.getChild, smrTr, cArgs);
          if (!Alive(childTr)) continue;
          const std::string childMarker = EiemDirectory::RendererPartMarker(String(Call(RuntimeShapes::api.name, childTr)));
          if (childMarker.empty()) continue;
          const auto parsed = ParseEffNativeMarker(childMarker);
          if (!parsed.isNativeMarker || parsed.isAnimationAnchor) continue;
          if (!parsed.normTargetAsset.empty() && !normRawMeshName.empty() &&
              parsed.normTargetAsset != normRawMeshName) {
            continue;
          }
          const std::string target = !parsed.normTargetAsset.empty() ? parsed.normTargetAsset : normRawMeshName;
          recordNative(smr, parentTr, target);
          matchedByAnchorChild = true;
          break;
        }
      }
      if (matchedByAnchorChild) continue;

      if (!Alive(mesh) || normRawMeshName.empty()) continue;
      pending.push_back({smr, mesh, smrTr, parentTr, normRawMeshName});
    }
  } catch (...) {}

  // Pass 2: Fallback for reparented primary native SMRs whose AddPartAnchor child was stripped
  // while sibling SMRs for the same target still exist on this rootGo.
  if (out.nativeTargets.empty()) {
    out.vanillaCandidates = std::move(pending);
    return out;
  }

  for (auto& cand : pending) {
    bool isDetachedNative = false;
    if (out.nativeTargets.count(cand.normMeshName)) {
      if ((cand.smrTr && nativeTargetParents.count({cand.normMeshName, cand.smrTr})) ||
          (cand.parentTr && nativeTargetParents.count({cand.normMeshName, cand.parentTr}))) {
        isDetachedNative = true;
      } else if (RuntimeShapes::api.vertexCount && Alive(cand.mesh)) {
        try {
          const int vc = Scalar<int>(RuntimeShapes::api.vertexCount, cand.mesh);
          if (vc > 0) {
            for (const auto& [mKey, spec] : RuntimeControls::specs) {
              if (spec.additive || spec.animationAnchor || spec.vertices == 0) continue;
              if (int(spec.vertices) == vc &&
                  EiemRigProfile::NormalizeKey(spec.target.asset) == cand.normMeshName) {
                isDetachedNative = true;
                break;
              }
            }
          }
        } catch (...) {}
      }
    }
    if (isDetachedNative) {
      out.nativeSmrs.insert(cand.smr);
    } else {
      out.vanillaCandidates.push_back(std::move(cand));
    }
  }
  return out;
}

// Safely releases any active Stage Replace DisplayPose before changing the
// hierarchy. A live NPC is not a despawning owner: never retire its entire root.
void ReleaseStageDisplayAndSurfaceForOverlay(
    void* rootGo, const std::unordered_set<void*>& overlaySmrs) noexcept {
  if (!rootGo) return;
  for (auto& [k, primary] : slots) {
    ForEachSlotInstance(primary, [&](SlotInstance& inst) {
      if (inst.root.Get() == rootGo || inst.boundRootPtr == rootGo) {
        if (inst.display) inst.ReleaseDisplay();
      }
    });
  }
  if (!RuntimeShapes::managedAlive || !Alive(rootGo)) return;
  RuntimeCharacterSurface::OverlayRenderersReleasing(overlaySmrs);
  for (void* smr : overlaySmrs) {
    if (!Alive(smr)) continue;
    try { RuntimeShapes::RetireRenderer(smr, false); } catch (...) {}
    try { RuntimeMaterials::Forget(smr); } catch (...) {}
    try { RendererCompositor::RetireRenderer(smr, false, false); } catch (...) {}
  }
}

void* ReadyNpcOverlayMesh(const NpcModPartLoad& part) {
  if (part.failed || !part.meshBundle) return nullptr;
  auto it = part.meshBundle->assets.find(part.meshAssetPath);
  if (it == part.meshBundle->assets.end()) return nullptr;
  void* mesh = it->second.object.Get();
  return Alive(mesh) ? mesh : nullptr;
}

// Additive parts create siblings; their vanilla donor is read-only. Failed
// replacement parts likewise do not transfer ownership of a vanilla renderer.
bool CollectNpcOverlayTargets(const NpcModOverlayEntry& entry,
                              const std::map<std::string, std::vector<void*>>& smrsByMesh,
                              std::unordered_set<void*>& overlaySmrs) {
  bool matched = false;
  for (const auto& plan : entry.plans) {
    auto it = smrsByMesh.find(EiemRigProfile::NormalizeKey(plan.target.asset));
    if (it == smrsByMesh.end() || it->second.empty()) continue;
    bool modifiesSource = plan.skip;
    if (!plan.skip) {
      for (const auto& part : plan.parts) {
        if (!ReadyNpcOverlayMesh(part)) continue;
        matched = true;
        if (!part.additive) { modifiesSource = true; break; }
      }
    }
    if (modifiesSource) {
      matched = true;
      overlaySmrs.insert(it->second.begin(), it->second.end());
    }
  }
  return matched;
}

void ApplyNpcSkip(void* smr, SavedVanillaSmr& saved) noexcept {
  if (api.setRendererEnabled) {
    unsigned char off = 0;
    void* args[] = {&off};
    try { Call(api.setRendererEnabled, smr, args); saved.wroteEnabled = true; } catch (...) {}
  }
  if (api.setForceRenderingOff) {
    unsigned char on = 1;
    void* args[] = {&on};
    try { Call(api.setForceRenderingOff, smr, args); saved.wroteForceOff = true; } catch (...) {}
  }
}

void RestoreNpcSkip(void* smr, const SavedVanillaSmr& saved) noexcept {
  if (saved.wroteForceOff && api.setForceRenderingOff) {
    unsigned char value = saved.forceOff ? 1 : 0;
    void* args[] = {&value};
    try { Call(api.setForceRenderingOff, smr, args); } catch (...) {}
  }
  if (saved.wroteEnabled && api.setRendererEnabled) {
    unsigned char value = saved.enabled ? 1 : 0;
    void* args[] = {&value};
    try { Call(api.setRendererEnabled, smr, args); } catch (...) {}
  }
}

size_t RefreshNpcOverlayBindings(void* rootGo, bool isStage) noexcept {
  ++npcOverlayRevision;
  if (!RuntimeShapes::managedAlive || !Alive(rootGo)) return 0;
  size_t count = 0;
  try { count = RuntimeShapes::RegisterModel(rootGo); } catch (...) {}
  if (isStage) InvalidateStageSlotWeatherCache(rootGo);
  return count;
}

void RestoreNpcModOverlayEntry(NpcModOverlayEntry& entry) noexcept {
  void* rootGo = entry.root.Get();
  const bool rootAlive = RuntimeShapes::managedAlive && Alive(rootGo);
  if (rootAlive) {
    std::unordered_set<void*> overlaySmrs;
    for (const auto& [smrPtr, sv] : entry.savedSmrs) {
      if (void* s = sv.smr.Get(); Alive(s)) overlaySmrs.insert(s);
    }
    if (FullResourceReload::api.components && RuntimeGameBones::api.skinType.Get()) {
      unsigned char inactive = 1;
      void* compArgs[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
      for (auto& sibRef : entry.createdSiblings) {
        if (void* sibGo = sibRef.Get(); Alive(sibGo)) {
          try {
            auto arr = Ref::Make(Call(FullResourceReload::api.components, sibGo, compArgs), false);
            for (void* smr : FullResourceReload::ReferenceArray(arr.Get())) {
              if (Alive(smr)) overlaySmrs.insert(smr);
            }
          } catch (...) {}
        }
      }
    }
    if (!overlaySmrs.empty()) {
      ReleaseStageDisplayAndSurfaceForOverlay(rootGo, overlaySmrs);
    }
    for (auto& sibRef : entry.createdSiblings) {
      if (void* sibGo = sibRef.Get(); Alive(sibGo)) {
        // Detach before deferred end-of-frame Destroy so RuntimeShapes::RegisterModel(rootGo)
        // immediately below never walks or re-registers dying sibling SMRs under rootGo!
        if (FullResourceReload::api.goTransform) {
          try {
            if (void* sibTr = Call(FullResourceReload::api.goTransform, sibGo); Alive(sibTr))
              SetTransformParent(sibTr, nullptr, false);
          } catch (...) {}
        }
        SafeDestroySpawnedObject(sibRef, true, "NPC-MOD-SIB-RESTORE", entry.charId);
      }
    }
    for (auto& [smrPtr, sv] : entry.savedSmrs) {
      void* smr = sv.smr.Get();
      if (!Alive(smr)) continue;
      try {
        void* go = sv.go.Get();
        if (Alive(go) && api.setObjectName && !sv.goName.empty()) {
          auto ns = Ref::Make(il2cpp_string_new(sv.goName.c_str()), false);
          if (ns.Get()) {
            void* na[] = {ns.Get()};
            Call(api.setObjectName, go, na);
          }
        }
        if (api.setSkinRootBone && Alive(sv.rootBone.Get())) {
          void* rb[] = {sv.rootBone.Get()};
          Call(api.setSkinRootBone, smr, rb);
        }
        if (Alive(sv.skinningRoot.Get())) {
          if (api.setSkinningRoot) {
            void* sr[] = {sv.skinningRoot.Get()};
            Call(api.setSkinningRoot, smr, sr);
          } else if (api.setSkinningRootIcall) {
            api.setSkinningRootIcall(smr, sv.skinningRoot.Get());
          }
        }
        if (api.setSkinBones && sv.bones.Get()) {
          void* ba[] = {sv.bones.Get()};
          Call(api.setSkinBones, smr, ba);
        }
        if (api.setSkinMesh && Alive(sv.mesh.Get())) {
          void* ma[] = {sv.mesh.Get()};
          Call(api.setSkinMesh, smr, ma);
        }
        if (api.setSharedMaterials && sv.sharedMaterials.Get()) {
          void* mats[] = {sv.sharedMaterials.Get()};
          Call(api.setSharedMaterials, smr, mats);
        }
      } catch (...) {}
      RestoreNpcSkip(smr, sv);
    }
    RefreshNpcOverlayBindings(rootGo, entry.isStage);
  }
  entry.createdSiblings.clear();
  entry.savedSmrs.clear();
  RetireNpcOverlayPlans(entry, rootAlive);
  entry.applied = false;
  entry.hadActiveMods = false;
}

void PrepareNpcModOverlayEntry(
    NpcModOverlayEntry& entry,
    const std::shared_ptr<const DemandLoadingProbe::InstalledGeneration>& generation) noexcept {
  void* rootGo = entry.root.Get();
  entry.prepared = true;
  entry.applied = false;
  entry.generation = generation ? generation->serial : 0;
  entry.modsHidden = RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed);
  entry.controlRev = RuntimeControls::revision;
  entry.hadActiveMods = false;
  RetireNpcOverlayPlans(entry, Alive(rootGo));

  std::set<EiemDirectory::Identity> allowedTargets;
  if (!entry.npcMeshPathHashes.empty()) {
    DemandLoadingProbe::ResolveTargetsForLogicalPathHashes(entry.npcMeshPathHashes, allowedTargets);
  }
  auto matches = BuildNpcModMatches(entry.origMeshNames, allowedTargets, generation, entry.modsHidden);
  if (matches.empty()) {
    entry.applied = true;
    if (Alive(rootGo)) {
      try { RuntimeShapes::RegisterModel(rootGo); } catch (...) {}
    }
    return;
  }
  if (!queueEvent) {
    entry.applied = true;
    Log("[NPC-MOD-OVERLAY-GAP] scope=%s char=%s reason=author part disk worker unavailable",
        entry.isStage ? "stage" : "world", entry.charId.c_str());
    return;
  }

  size_t totalParts = 0;
  size_t totalSkips = 0;
  bool anyDiskQueued = false;
  for (auto& m : matches) {
    if (generation) {
      if (auto sIt = generation->snapshot.find(m.modId); sIt != generation->snapshot.end()) {
        entry.modSnapshots.try_emplace(m.modId, sIt->second);
      }
    }
    NpcModTargetPlan plan;
    plan.modId = m.modId;
    plan.ruleId = m.ruleId;
    plan.target = m.target;
    plan.skip = m.skip;
    plan.baseReplace = m.baseReplace;
    if (m.skip) {
      ++totalSkips;
    } else {
      plan.parts.reserve(m.partIds.size());
      for (const auto& partId : m.partIds) {
        auto pIt = m.author->package.parts.find(partId);
        if (pIt == m.author->package.parts.end()) continue;
        const auto& part = pIt->second;
        NpcModPartLoad pl;
        pl.modId = m.modId;
        pl.partId = partId;
        pl.materialId = part.material;
        pl.materialSlot = part.materialSlot;
        pl.additive = part.additive;
        pl.scopedMaterial = (part.materialScope == EiemDirectory::MaterialScope::Visible ||
                             part.materialScope == EiemDirectory::MaterialScope::Shadows);
        pl.marker = EiemDirectory::RuntimePartName(m.author->package, partId, m.target);
        pl.diskJob = std::make_shared<AuthorPartMeshLoad>();
        pl.diskJob->catalog = m.author->catalog;
        pl.diskJob->partId = partId;
        {
          std::lock_guard<std::mutex> lock(authorInputMutex);
          authorPartMeshQueue.emplace_back(pl.diskJob);
        }
        anyDiskQueued = true;
        if (!pl.materialId.empty()) {
          if (RuntimeShapes::requestSwitchMaterial) {
            try {
              pl.materialSwitch =
                  RuntimeShapes::requestSwitchMaterial(nullptr, pl.modId, pl.materialId, pl.scopedMaterial, false);
              if (!pl.materialSwitch) pl.materialFailed = true;
            } catch (const std::exception& error) {
              pl.materialFailed = true;
              Log("[NPC-MOD-OVERLAY-GAP] scope=%s char=%s mod=%s part=%s mat=%s reason=%s",
                  entry.isStage ? "stage" : "world", entry.charId.c_str(),
                  pl.modId.c_str(), pl.partId.c_str(), pl.materialId.c_str(), error.what());
            }
          } else {
            pl.materialFailed = true;
          }
        }
        ++totalParts;
        plan.parts.push_back(std::move(pl));
      }
    }
    entry.plans.push_back(std::move(plan));
  }
  if (anyDiskQueued) SetEvent(queueEvent);
  entry.hadActiveMods = true;
  if (!entry.applied) npcHasUnappliedOverlays = true;
  Log("[NPC-MOD-OVERLAY-REQ] scope=%s char=%s origMeshes=%zu plans=%zu parts=%zu skips=%zu",
      entry.isStage ? "stage" : "world", entry.charId.empty() ? "-" : entry.charId.c_str(),
      entry.origMeshNames.size(), entry.plans.size(), totalParts, totalSkips);
}

void ApplyNpcModOverlayEntryIfReady(NpcModOverlayEntry& entry) noexcept {
  if (!entry.prepared || entry.applied) return;
  void* rootGo = entry.root.Get();
  if (!Alive(rootGo)) return;

  bool allReady = true;
  for (auto& plan : entry.plans) {
    if (plan.skip) continue;
    for (auto& pl : plan.parts) {
      if (pl.failed) continue;
      if (!pl.diskJob || !pl.diskJob->ready.load(std::memory_order_acquire)) {
        allReady = false;
        continue;
      }
      if (!pl.diskJob->error.empty() || !pl.diskJob->mesh) {
        pl.failed = true;
        Log("[NPC-MOD-OVERLAY-GAP] scope=%s char=%s mod=%s part=%s reason=%s",
            entry.isStage ? "stage" : "world", entry.charId.c_str(),
            pl.modId.c_str(), pl.partId.c_str(),
            pl.diskJob->error.empty() ? "mesh absent" : pl.diskJob->error.c_str());
        continue;
      }
      if (!pl.meshBundle) {
        try {
          const auto& mesh = *pl.diskJob->mesh;
          pl.meshBundle = RequestAuthorMemoryBundle("eff-mesh:" + mesh.native.first, mesh.declaration.hash, mesh.input);
          if (!pl.meshBundle) {
            allReady = false;
            continue;
          }
          pl.meshAssetPath = mesh.declaration.path;
          auto& asset = pl.meshBundle->assets.try_emplace(pl.meshAssetPath).first->second;
          if (!asset.assetType.Get()) asset.assetType = api.meshType;
        } catch (const std::exception& error) {
          pl.failed = true;
          Log("[NPC-MOD-OVERLAY-GAP] scope=%s char=%s mod=%s part=%s reason=%s",
              entry.isStage ? "stage" : "world", entry.charId.c_str(),
              pl.modId.c_str(), pl.partId.c_str(), error.what());
          continue;
        }
      }
      if (!pl.meshBundle->error.empty()) {
        pl.failed = true;
        Log("[NPC-MOD-OVERLAY-GAP] scope=%s char=%s mod=%s part=%s reason=%s",
            entry.isStage ? "stage" : "world", entry.charId.c_str(),
            pl.modId.c_str(), pl.partId.c_str(), pl.meshBundle->error.c_str());
        continue;
      }
      auto aIt = pl.meshBundle->assets.find(pl.meshAssetPath);
      if (aIt == pl.meshBundle->assets.end()) {
        allReady = false;
        continue;
      }
      if (!aIt->second.error.empty()) {
        pl.failed = true;
        Log("[NPC-MOD-OVERLAY-GAP] scope=%s char=%s mod=%s part=%s reason=%s",
            entry.isStage ? "stage" : "world", entry.charId.c_str(),
            pl.modId.c_str(), pl.partId.c_str(), aIt->second.error.c_str());
        continue;
      }
      if (!Alive(aIt->second.object.Get())) {
        allReady = false;
        continue;
      }
      if (pl.materialSwitch && !pl.materialFailed) {
        const auto status = pl.materialSwitch->status;
        if (status == RuntimeShapes::SwitchMaterial::Failed) {
          pl.materialFailed = true;
          Log("[NPC-MOD-OVERLAY-GAP] scope=%s char=%s mod=%s part=%s mat=%s reason=material load failed (fallback vanilla)",
              entry.isStage ? "stage" : "world", entry.charId.c_str(),
              pl.modId.c_str(), pl.partId.c_str(), pl.materialId.c_str());
        } else if (status == RuntimeShapes::SwitchMaterial::Ready && !Alive(pl.materialSwitch->object.Get())) {
          pl.materialFailed = true;
          Log("[NPC-MOD-OVERLAY-GAP] scope=%s char=%s mod=%s part=%s mat=%s reason=material destroyed before apply (fallback vanilla)",
              entry.isStage ? "stage" : "world", entry.charId.c_str(),
              pl.modId.c_str(), pl.partId.c_str(), pl.materialId.c_str());
        } else if (status != RuntimeShapes::SwitchMaterial::Ready) {
          allReady = false;
        }
      }
    }
  }
  if (!allReady) return;

  if (!FullResourceReload::api.components || !RuntimeGameBones::api.skinType.Get() ||
      !api.setSkinMesh || !api.setSkinBones || !api.transformClass || !api.setArrayItem) {
    entry.applied = true;
    return;
  }

  bool released = false;
  try {
    // Classify native vs uncovered vanilla SMRs BEFORE retiring renderers or mutating anything,
    // so natively-assembled cutscene/NPC meshes (including single-part AddPartAnchor replacements
    // and MaterialSwitch/LazyMaterial renderers) are never overlaid or retired.
    const auto coverage = ClassifyNpcNativeCoverage(rootGo);
    std::map<std::string, std::vector<void*>> smrsByMesh;
    for (const auto& cand : coverage.vanillaCandidates) {
      if (Alive(cand.smr) && !cand.normMeshName.empty()) {
        smrsByMesh[cand.normMeshName].push_back(cand.smr);
      }
    }
    std::unordered_set<void*> overlaySmrs;
    if (!CollectNpcOverlayTargets(entry, smrsByMesh, overlaySmrs)) {
      entry.applied = true;
      if (entry.isStage || !coverage.nativeSmrs.empty()) {
        try { RuntimeShapes::RegisterModel(rootGo); } catch (...) {}
      }
      Log("[NPC-MOD-OVERLAY-SKIP-NATIVE] scope=%s char=%s nativeSmrs=%zu",
          entry.isStage ? "stage" : "world", entry.charId.empty() ? "-" : entry.charId.c_str(),
          coverage.nativeSmrs.size());
      return;
    }

    // Seal against reentrant observation before the first native call that
    // may change this actor. A partial failure still needs one re-registration.
    entry.applied = true;
    released = true;
    ReleaseStageDisplayAndSurfaceForOverlay(rootGo, overlaySmrs);
    void* rootTr = FullResourceReload::api.goTransform ? Call(FullResourceReload::api.goTransform, rootGo) : nullptr;

    // Ensure open-world NPCs hit by a Format-3 NPC Mod have deoptimized bone transforms
    // before CollectBoneIndex maps custom mesh bone palettes!
    if (!entry.isStage) {
      void* npcAnim = nullptr;
      if (auto wIt = liveWorldNpcRoots.find(rootGo); wIt != liveWorldNpcRoots.end())
        npcAnim = wIt->second.animator.Get();
      RuntimeGameBones::DisplayPose::EnsureDeoptimizedHierarchy(rootGo, npcAnim);
    }

    // Index the NPC's live Transform hierarchy once (works identically for Stage & Open-World NPCs!).
    std::map<std::string, Ref> leafBones, pathBones, exactBones;
    std::map<std::string, EiemAuthorBoneAnimation::TransformSample> dummyRest;
    if (Alive(rootTr)) {
      CollectBoneIndex(rootTr, leafBones, pathBones, exactBones, dummyRest);
    }
    std::map<std::string, void*> lowerPathBones;
    for (const auto& [p, ref] : pathBones) {
      if (!Alive(ref.Get())) continue;
      const auto lp = EiemRigProfile::NormalizeKey(p);
      lowerPathBones.try_emplace(lp, ref.Get());
      if (lp.rfind("root/", 0) == 0 && lp.size() > 5) {
        lowerPathBones.try_emplace(lp.substr(5), ref.Get());
      }
    }

    auto saveVanillaSmr = [&](void* origSmr, void* origGo, const std::string& origGoName,
                              void* origRootBone, void* origSkinRoot) {
      if (entry.savedSmrs.count(origSmr)) return;
      SavedVanillaSmr sv;
      sv.smr = Ref::Make(origSmr, true);
      sv.go = Alive(origGo) ? Ref::Make(origGo, true) : Ref{};
      sv.goName = origGoName;
      if (void* curMesh = RuntimeShapes::SourceMesh(origSmr); Alive(curMesh)) sv.mesh = Ref::Make(curMesh, false);
      if (UnityApi::smrBonesGet) {
        try { if (void* bArr = Call(UnityApi::smrBonesGet, origSmr)) sv.bones = Ref::Make(bArr, false); } catch (...) {}
      }
      if (Alive(origRootBone)) sv.rootBone = Ref::Make(origRootBone, true);
      if (Alive(origSkinRoot)) sv.skinningRoot = Ref::Make(origSkinRoot, true);
      if (UnityApi::rendererSharedMaterials) {
        try { if (void* mArr = Call(UnityApi::rendererSharedMaterials, origSmr)) sv.sharedMaterials = Ref::Make(mArr, false); } catch (...) {}
      }
      sv.enabled = RuntimeShapes::ActualEnabled(origSmr);
      if (UnityApi::rendererForceOffGet) {
        try { sv.forceOff = Scalar<unsigned char>(UnityApi::rendererForceOffGet, origSmr) != 0; } catch (...) {}
      }
      entry.savedSmrs.emplace(origSmr, std::move(sv));
    };

    auto assignRendererMaterial = [&](void* ren, void* matObj) -> bool {
      if (!Alive(ren) || !Alive(matObj)) return false;
      if (api.setSharedMaterials && api.materialClass && api.setArrayItem) {
        auto matArr = Ref::Make(il2cpp_array_new(api.materialClass, 1), false);
        if (matArr.Get()) {
          int idx = 0;
          void* setArgs[] = {matObj, &idx};
          Call(api.setArrayItem, matArr.Get(), setArgs);
          void* mArgs[] = {matArr.Get()};
          Call(api.setSharedMaterials, ren, mArgs);
          return true;
        }
      }
      if (api.setSharedMaterial) {
        void* matArgs[] = {matObj};
        Call(api.setSharedMaterial, ren, matArgs);
        return true;
      }
      return false;
    };

    size_t appliedTargets = 0;
    size_t appliedParts = 0;
    size_t skippedTargets = 0;
    size_t matchedBones = 0;
    size_t expectedBones = 0;
    size_t matCustom = 0;
    size_t matVanilla = 0;

    for (const auto& plan : entry.plans) {
      const auto normTarget = EiemRigProfile::NormalizeKey(plan.target.asset);
      auto tIt = smrsByMesh.find(normTarget);
      if (tIt == smrsByMesh.end() || tIt->second.empty()) continue;

      for (void* origSmr : tIt->second) {
        if (!Alive(origSmr)) continue;
        void* origGo = FullResourceReload::api.componentGo ? Call(FullResourceReload::api.componentGo, origSmr) : nullptr;
        std::string origGoName = (Alive(origGo) && RuntimeShapes::api.name) ? String(Call(RuntimeShapes::api.name, origGo)) : std::string{};
        if (const auto tagPos = origGoName.rfind("__EFF_RENDERER_PART__"); tagPos != std::string::npos) {
          origGoName.resize(tagPos);
        }
        void* origRootBone = UnityApi::smrRootBoneGet ? Call(UnityApi::smrRootBoneGet, origSmr) : nullptr;
        void* origSkinRoot = UnityApi::smrSkinningRootGet ? Call(UnityApi::smrSkinningRootGet, origSmr) : nullptr;
        if (overlaySmrs.count(origSmr))
          saveVanillaSmr(origSmr, origGo, origGoName, origRootBone, origSkinRoot);

        if (plan.skip) {
          ApplyNpcSkip(origSmr, entry.savedSmrs.at(origSmr));
          ++skippedTargets;
          continue;
        }

        void* origTr = RuntimeGameBones::api.componentTransform ? Call(RuntimeGameBones::api.componentTransform, origSmr) : nullptr;
        void* origParentTr = (Alive(origTr) && FullResourceReload::api.parent) ? Call(FullResourceReload::api.parent, origTr) : rootTr;
        if (!Alive(origParentTr)) origParentTr = rootTr;
        const int origLayer = ReadGameObjectLayer(origGo);
        uint32_t origMask = 0;
        if (api.getRenderingLayerMask) {
          try { origMask = Scalar<uint32_t>(api.getRenderingLayerMask, origSmr); } catch (...) {}
        }

        // Always read vanilla materials & bone arrays from entry.savedSmrs[origSmr] so Plan 2+
        // (additive mod on the same target mesh) never inherits Plan 1's mutated materials/bones!
        std::vector<Ref> origMats;
        auto savedIt = entry.savedSmrs.find(origSmr);
        if (savedIt != entry.savedSmrs.end() && savedIt->second.sharedMaterials.Get()) {
          try {
            for (void* m : FullResourceReload::ReferenceArray(savedIt->second.sharedMaterials.Get())) {
              origMats.push_back(Alive(m) ? Ref::Make(m, false) : Ref{});
            }
          } catch (...) {}
        } else if (UnityApi::rendererSharedMaterials) {
          try {
            auto mArr = Ref::Make(Call(UnityApi::rendererSharedMaterials, origSmr), false);
            for (void* m : FullResourceReload::ReferenceArray(mArr.Get())) {
              origMats.push_back(Alive(m) ? Ref::Make(m, false) : Ref{});
            }
          } catch (...) {}
        }
        std::map<std::string, void*> origBonesByLeaf;
        if (RuntimeShapes::api.name) {
          if (savedIt != entry.savedSmrs.end() && savedIt->second.bones.Get()) {
            try {
              for (void* b : FullResourceReload::ReferenceArray(savedIt->second.bones.Get())) {
                if (!Alive(b)) continue;
                const auto bn = EiemRigProfile::NormalizeKey(String(Call(RuntimeShapes::api.name, b)));
                if (!bn.empty()) origBonesByLeaf.try_emplace(bn, b);
              }
            } catch (...) {}
          } else if (UnityApi::smrBonesGet) {
            try {
              auto bArr = Ref::Make(Call(UnityApi::smrBonesGet, origSmr), false);
              for (void* b : FullResourceReload::ReferenceArray(bArr.Get())) {
                if (!Alive(b)) continue;
                const auto bn = EiemRigProfile::NormalizeKey(String(Call(RuntimeShapes::api.name, b)));
                if (!bn.empty()) origBonesByLeaf.try_emplace(bn, b);
              }
            } catch (...) {}
          }
        }

        bool usedOrigSmr = false;
        bool anyPartOnTarget = false;
        for (const auto& pl : plan.parts) {
          void* meshObj = ReadyNpcOverlayMesh(pl);
          if (!meshObj) continue;

          void* targetSmr = nullptr;
          void* targetGo = nullptr;
          if (!pl.additive && !usedOrigSmr) {
            targetSmr = origSmr;
            targetGo = origGo;
            usedOrigSmr = true;
            if (Alive(targetGo) && api.setObjectName && !pl.marker.empty()) {
              const auto tagged = EiemDirectory::RendererPartTag(origGoName, pl.marker);
              auto ns = Ref::Make(il2cpp_string_new(tagged.c_str()), false);
              if (ns.Get()) {
                void* na[] = {ns.Get()};
                try { Call(api.setObjectName, targetGo, na); } catch (...) {}
              }
            }
          } else {
            RuntimeAuthorTransforms::Bind();
            const std::string sibName = !pl.marker.empty()
                                            ? EiemDirectory::RendererPartTag(origGoName, pl.marker)
                                            : (origGoName + "_" + pl.partId);
            auto sibPair = RuntimeAuthorTransforms::Create(sibName, origParentTr);
            if (!Alive(sibPair.first.Get())) continue;
            entry.createdSiblings.push_back(Ref::Make(sibPair.first.Get(), true));
            if (origLayer >= 0 && api.setLayer) {
              int lay = origLayer;
              void* lArgs[] = {&lay};
              try { Call(api.setLayer, sibPair.first.Get(), lArgs); } catch (...) {}
            }
            void* smrArgs[] = {RuntimeGameBones::api.skinType.Get()};
            void* sibSmr = Call(RuntimeAuthorTransforms::api.add, sibPair.first.Get(), smrArgs);
            if (!Alive(sibSmr)) continue;
            if (origMask != 0 && api.setRenderingLayerMask) {
              uint32_t mVal = origMask;
              void* mArgs[] = {&mVal};
              try { Call(api.setRenderingLayerMask, sibSmr, mArgs); } catch (...) {}
            }
            targetSmr = sibSmr;
            targetGo = sibPair.first.Get();
          }

          const auto& bonePaths = pl.diskJob->mesh->declaration.bones;
          auto boneArr = Ref::Make(il2cpp_array_new(api.transformClass, bonePaths.size()), false);
          if (!boneArr.Get()) continue;
          void* firstBoneTr = nullptr;
          void* fallbackBoneTr = Alive(origRootBone) ? origRootBone : rootTr;
          expectedBones += bonePaths.size();
          for (size_t bi = 0; bi < bonePaths.size(); ++bi) {
            const auto& bp = bonePaths[bi];
            void* bTr = nullptr;
            if (auto it = pathBones.find(bp); it != pathBones.end() && Alive(it->second.Get())) {
              bTr = it->second.Get();
            } else {
              const auto lowBp = EiemRigProfile::NormalizeKey(bp);
              if (auto it2 = lowerPathBones.find(lowBp); it2 != lowerPathBones.end() && Alive(it2->second)) {
                bTr = it2->second;
              } else if (lowBp.rfind("root/", 0) == 0 && lowBp.size() > 5) {
                if (auto it2b = lowerPathBones.find(lowBp.substr(5)); it2b != lowerPathBones.end() && Alive(it2b->second)) {
                  bTr = it2b->second;
                }
              }
              if (!Alive(bTr)) {
                const auto slash = bp.find_last_of('/');
                const auto rawLeaf = (slash == std::string::npos) ? bp : bp.substr(slash + 1);
                const auto lowLeaf = EiemRigProfile::NormalizeKey(rawLeaf);
                if (auto it3 = origBonesByLeaf.find(lowLeaf); it3 != origBonesByLeaf.end() && Alive(it3->second)) {
                  bTr = it3->second;
                } else if (auto it4 = exactBones.find(rawLeaf); it4 != exactBones.end() && Alive(it4->second.Get())) {
                  bTr = it4->second.Get();
                } else if (auto it5 = leafBones.find(lowLeaf); it5 != leafBones.end() && Alive(it5->second.Get())) {
                  bTr = it5->second.Get();
                }
              }
              if (!Alive(bTr)) {
                // Walk up ancestor path segments before falling back to pelvis root so
                // missing accessory/hair/sleeve bones stay attached to their nearest parent
                // instead of stretching down to origRootBone.
                std::string anc = bp;
                while (!Alive(bTr)) {
                  const auto sl = anc.find_last_of('/');
                  if (sl == std::string::npos || sl == 0) break;
                  anc.resize(sl);
                  if (auto itA = pathBones.find(anc); itA != pathBones.end() && Alive(itA->second.Get())) {
                    bTr = itA->second.Get();
                  } else {
                    const auto lowAnc = EiemRigProfile::NormalizeKey(anc);
                    if (auto itA2 = lowerPathBones.find(lowAnc); itA2 != lowerPathBones.end() && Alive(itA2->second)) {
                      bTr = itA2->second;
                    } else {
                      const auto sl2 = anc.find_last_of('/');
                      const auto ancLeaf = EiemRigProfile::NormalizeKey(sl2 == std::string::npos ? anc : anc.substr(sl2 + 1));
                      if (auto itA3 = origBonesByLeaf.find(ancLeaf); itA3 != origBonesByLeaf.end() && Alive(itA3->second)) {
                        bTr = itA3->second;
                      } else if (auto itA4 = leafBones.find(ancLeaf); itA4 != leafBones.end() && Alive(itA4->second.Get())) {
                        bTr = itA4->second.Get();
                      }
                    }
                  }
                }
              }
            }
            if (Alive(bTr)) {
              ++matchedBones;
            } else {
              bTr = fallbackBoneTr;
            }
            if (!firstBoneTr && Alive(bTr)) firstBoneTr = bTr;
            int idx = int(bi);
            void* setArgs[] = {bTr, &idx};
            Call(api.setArrayItem, boneArr.Get(), setArgs);
          }

          void* rootBoneTr = Alive(origRootBone) ? origRootBone : (Alive(firstBoneTr) ? firstBoneTr : rootTr);
          void* skinRootTr = Alive(origSkinRoot) ? origSkinRoot : rootBoneTr;
          if (api.setSkinRootBone && Alive(rootBoneTr)) {
            void* rbArgs[] = {rootBoneTr};
            Call(api.setSkinRootBone, targetSmr, rbArgs);
          }
          if (Alive(skinRootTr)) {
            if (api.setSkinningRoot) {
              void* srArgs[] = {skinRootTr};
              Call(api.setSkinningRoot, targetSmr, srArgs);
            } else if (api.setSkinningRootIcall) {
              api.setSkinningRootIcall(targetSmr, skinRootTr);
            }
          }
          void* bArgs[] = {boneArr.Get()};
          Call(api.setSkinBones, targetSmr, bArgs);
          void* mArgs[] = {meshObj};
          Call(api.setSkinMesh, targetSmr, mArgs);

          void* customMat = (pl.materialSwitch && !pl.materialFailed) ? pl.materialSwitch->object.Get() : nullptr;
          if (Alive(customMat)) {
            if (assignRendererMaterial(targetSmr, customMat)) ++matCustom;
          } else if (!origMats.empty()) {
            const size_t slotIdx = (std::min)(size_t(pl.materialSlot), origMats.size() - 1);
            void* vanMat = origMats[slotIdx].Get();
            if (Alive(vanMat)) {
              if (targetSmr != origSmr || pl.materialSlot > 0 || origMats.size() > 1) {
                assignRendererMaterial(targetSmr, vanMat);
              }
              ++matVanilla;
            }
          }

          if (api.setSkinBounds || UnityApi::CanSetSmrLocalBounds()) {
            std::array<float, 6> bounds{0.f, 0.f, 0.10f, 1.5f, 1.5f, 1.5f};
            if (api.getMeshBounds && Alive(meshObj)) {
              try {
                const auto mb = Scalar<std::array<float, 6>>(api.getMeshBounds, meshObj);
                if (std::isfinite(mb[0]) && std::isfinite(mb[1]) && std::isfinite(mb[2]) &&
                    std::isfinite(mb[3]) && std::isfinite(mb[4]) && std::isfinite(mb[5])) {
                  bounds = mb;
                  for (size_t k = 3; k < 6; ++k) bounds[k] = (std::max)(std::fabs(bounds[k]) + 0.75f, 1.25f);
                }
              } catch (...) {}
            }
            if (!UnityApi::SetSmrLocalBounds(targetSmr, bounds) && api.setSkinBounds) {
              void* bdArgs[] = {bounds.data()};
              try { Call(api.setSkinBounds, targetSmr, bdArgs); } catch (...) {}
            }
          }
          ++appliedParts;
          anyPartOnTarget = true;
        }
        if (anyPartOnTarget) ++appliedTargets;
      }
    }

    released = false;
    const size_t shapesBound = RefreshNpcOverlayBindings(rootGo, entry.isStage);
    Log("[NPC-MOD-OVERLAY-APPLIED] scope=%s char=%s targets=%zu parts=%zu skips=%zu matchedBones=%zu/%zu matCustom=%zu matVanilla=%zu shapesBound=%zu",
        entry.isStage ? "stage" : "world", entry.charId.empty() ? "-" : entry.charId.c_str(),
        appliedTargets, appliedParts, skippedTargets, matchedBones, expectedBones, matCustom, matVanilla, shapesBound);
  } catch (const std::exception& error) {
    entry.applied = true;
    if (released) RefreshNpcOverlayBindings(rootGo, entry.isStage);
    Log("[NPC-MOD-OVERLAY-GAP] scope=%s char=%s reason=%s",
        entry.isStage ? "stage" : "world", entry.charId.c_str(), error.what());
  }
}

void ObserveNpcForModOverlay(void* rootGo, const std::string& charId, bool isStage,
                             const std::vector<uint64_t>& meshPathHashes) noexcept {
  if (!Alive(rootGo) || !FullResourceReload::api.components || !RuntimeGameBones::api.skinType.Get() ||
      !RuntimeShapes::api.name) {
    return;
  }
  if (auto existing = npcModOverlays.find(rootGo);
      existing != npcModOverlays.end() && existing->second.root.Get() == rootGo && !existing->second.origMeshNames.empty()) {
    return;
  }
  if (meshPathHashes.empty()) {
    if (isStage) {
      try { RuntimeShapes::RegisterModel(rootGo); } catch (...) {}
    }
    return;
  }
  auto generation = DemandLoadingProbe::CurrentInstalledGeneration();
  const uint64_t curSerial = generation ? generation->serial : DemandLoadingProbe::CurrentInstalledGenerationSerial();
  const bool curModsHidden = RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed);
  auto markWorldChecked = [&]() noexcept {
    if (isStage) return;
    if (auto it = liveWorldNpcRoots.find(rootGo); it != liveWorldNpcRoots.end()) {
      it->second.overlayCheckedGenSerial = curSerial;
      it->second.overlayCheckedModsHidden = curModsHidden;
    }
  };
  if (!generation || generation->authors.empty()) {
    if (generation) markWorldChecked();
    if (isStage) {
      try { RuntimeShapes::RegisterModel(rootGo); } catch (...) {}
    }
    return;
  }
  // Strict logical-path matching: match Format-3 Mod targets whose exact RuntimeManifest
  // AssetData.pathHashHead (or bundle-hinted bundle) matches one of this NPC's SubMeshInfo.meshPathHash
  // entries directly loaded by CreateSMSGO. Non-overlapping logical paths never match by mesh name alone.
  std::set<EiemDirectory::Identity> allowedTargets;
  const bool depResolved =
      DemandLoadingProbe::ResolveTargetsForLogicalPathHashes(meshPathHashes, allowedTargets);
  if (!depResolved || allowedTargets.empty()) {
    if (depResolved) markWorldChecked();
    if (isStage) {
      try { RuntimeShapes::RegisterModel(rootGo); } catch (...) {}
    }
    return;
  }
  std::unordered_set<std::string> allowedAssets;
  for (const auto& id : allowedTargets) {
    const std::string norm = EiemRigProfile::NormalizeKey(id.asset);
    if (!norm.empty()) allowedAssets.insert(norm);
  }
  if (allowedAssets.empty()) {
    markWorldChecked();
    if (isStage) {
      try { RuntimeShapes::RegisterModel(rootGo); } catch (...) {}
    }
    return;
  }

  const auto coverage = ClassifyNpcNativeCoverage(rootGo);
  std::set<std::string> origMeshNames;
  bool anyHit = false;
  size_t uncoveredMatches = 0;
  size_t nativeSkipped = 0;
  for (const auto& cand : coverage.vanillaCandidates) {
    if (allowedAssets.count(cand.normMeshName)) {
      if (!coverage.nativeSmrs.empty() && !RuntimeShapes::ActualEnabled(cand.smr)) {
        // DemandNativeAssembly implements pure rule.skip via m_Enabled=0 with no AddPartAnchor.
        // If this root already carries native EFF SMRs and every rule for this disabled SMR is
        // a pure skip, do not spawn a redundant overlay entry.
        const auto skipCheck = BuildNpcModMatches({cand.normMeshName}, allowedTargets, generation, false);
        if (!skipCheck.empty() &&
            std::all_of(skipCheck.begin(), skipCheck.end(), [](const NpcModRuleMatch& m) { return m.skip; })) {
          ++nativeSkipped;
          continue;
        }
      }
      anyHit = true;
      ++uncoveredMatches;
    }
    origMeshNames.insert(cand.normMeshName);
  }

  if (!coverage.nativeSmrs.empty()) {
    Log("[NPC-MOD-OVERLAY-NATIVE] scope=%s char=%s nativeSmrs=%zu nativeSkipped=%zu uncoveredMatches=%zu",
        isStage ? "stage" : "world", charId.empty() ? "-" : charId.c_str(),
        coverage.nativeSmrs.size(), nativeSkipped, uncoveredMatches);
  }

  if (anyHit || !coverage.vanillaCandidates.empty() || !coverage.nativeSmrs.empty()) {
    markWorldChecked();
  } else if (!isStage) {
    // Async CreateSMSGO has not mounted SMRs yet on a logically-matched NPC:
    // retry with a bounded cadence instead of permanently stamping this NPC checked.
    if (auto it = liveWorldNpcRoots.find(rootGo); it != liveWorldNpcRoots.end()) {
      if (it->second.overlayEmptySmrRetries < 12) {
        ++it->second.overlayEmptySmrRetries;
        const int retryFrame = RuntimeShapes::lastFrame + 15;
        it->second.overlayNextRetryFrame = retryFrame;
        if (!npcHasPendingSmrRetries || retryFrame < npcNextSmrRetryFrame)
          npcNextSmrRetryFrame = retryFrame;
        npcHasPendingSmrRetries = true;
      } else {
        markWorldChecked();
      }
    }
  }
  if (!anyHit) {
    if (isStage || !coverage.nativeSmrs.empty()) {
      try { RuntimeShapes::RegisterModel(rootGo); } catch (...) {}
    }
    return;
  }

  auto& entry = npcModOverlays[rootGo];
  if (entry.root.Get() == rootGo && !entry.origMeshNames.empty()) return;
  UnityApi::MarkEngagedObject(rootGo);
  entry = NpcModOverlayEntry{};
  entry.root = Ref::Make(rootGo, true);
  entry.charId = charId;
  entry.npcMeshPathHashes = meshPathHashes;
  entry.isStage = isStage;
  entry.origMeshNames = std::move(origMeshNames);
  PrepareNpcModOverlayEntry(entry, generation);
  if (!entry.applied) ApplyNpcModOverlayEntryIfReady(entry);
  if (!entry.applied) npcHasUnappliedOverlays = true;
}

void ReleaseNpcModOverlay(void* rootGo, bool hadInstance) noexcept {
  if (!rootGo) return;
  auto it = npcModOverlays.find(rootGo);
  if (it == npcModOverlays.end()) return;
  RetireNpcOverlayPlans(it->second, hadInstance);
  npcModOverlays.erase(it);
}

void RestoreAndReleaseNpcModOverlay(void* rootGo) noexcept {
  if (!rootGo) return;
  auto it = npcModOverlays.find(rootGo);
  if (it == npcModOverlays.end()) return;
  if (RuntimeShapes::managedAlive && Alive(it->second.root.Get())) {
    RestoreNpcModOverlayEntry(it->second);
  } else {
    RetireNpcOverlayPlans(it->second, true);
  }
  npcModOverlays.erase(it);
}

void PumpNpcModOverlays() noexcept {
  const uint64_t curSerial = DemandLoadingProbe::CurrentInstalledGenerationSerial();
  const uint64_t curCtrlRev = RuntimeControls::revision;
  const uint64_t curSceneRev = SceneTransitionRevision();
  const uint64_t curWorldRev = worldNpcRevision;
  const bool curModsHidden = RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed);
  const bool genChanged = (lastNpcWorldRecheckGenSerial != curSerial);
  const bool sceneChanged = (lastNpcPumpSceneRev != curSceneRev);
  const bool worldRevChanged = (lastNpcPumpWorldRev != curWorldRev);
  const bool modsUnhidden = (lastNpcPumpModsHidden && !curModsHidden);
  const bool loadingNow = RuntimeControls::nativeSceneLoading || IsInLoadingOrTransition();
  const bool effectiveWorldRevChanged = !loadingNow && worldRevChanged;
  const int curFrame = RuntimeShapes::lastFrame;
  const bool smrRetryDue = !loadingNow && npcHasPendingSmrRetries && curFrame >= npcNextSmrRetryFrame;
  const bool overlayEvent = genChanged || sceneChanged || effectiveWorldRevChanged || smrRetryDue ||
                            (lastNpcPumpGenSerial != curSerial) ||
                            (lastNpcPumpCtrlRev != curCtrlRev) ||
                            (lastNpcPumpModsHidden != curModsHidden);
  // Pure event-driven O(1) steady-state early-out: zero shared_ptr atomic_load, zero map walks,
  // zero Alive() IL2CPP calls when no async overlay is loading and no F10/F11/control/scene/NPC event fired.
  if (!npcHasUnappliedOverlays && !overlayEvent) return;

  lastNpcPumpGenSerial = curSerial;
  lastNpcPumpCtrlRev = curCtrlRev;
  lastNpcPumpSceneRev = curSceneRev;
  if (!loadingNow) lastNpcPumpWorldRev = curWorldRev;
  lastNpcPumpModsHidden = curModsHidden;

  std::shared_ptr<const DemandLoadingProbe::InstalledGeneration> generation;
  auto ensureGen = [&]() -> const std::shared_ptr<const DemandLoadingProbe::InstalledGeneration>& {
    if (!generation) generation = DemandLoadingProbe::CurrentInstalledGeneration();
    return generation;
  };

  // On F10 hot-add of a new NPC Mod, new open-world NPC discovery, or scene
  // transition cleanup, check only unchecked live open-world & Stage NPCs (O(N) per generation).
  if (genChanged || sceneChanged || effectiveWorldRevChanged || modsUnhidden || smrRetryDue) {
    lastNpcWorldRecheckGenSerial = curSerial;
    npcHasPendingSmrRetries = false;
    npcNextSmrRetryFrame = (std::numeric_limits<int>::max)();
    if (!liveWorldNpcRoots.empty()) {
      for (auto it = liveWorldNpcRoots.begin(); it != liveWorldNpcRoots.end();) {
        void* r = it->second.root.Get();
        if (!Alive(r)) {
          it = liveWorldNpcRoots.erase(it);
        } else {
          if (genChanged || modsUnhidden) {
            it->second.overlayEmptySmrRetries = 0;
            it->second.overlayNextRetryFrame = 0;
          }
          const bool needsCheck = (it->second.overlayCheckedGenSerial != curSerial) ||
                                  (it->second.overlayCheckedModsHidden != curModsHidden);
          if (needsCheck && !npcModOverlays.count(r) && !it->second.npcMeshPathHashes.empty()) {
            if (it->second.overlayEmptySmrRetries > 0 && curFrame < it->second.overlayNextRetryFrame) {
              npcHasPendingSmrRetries = true;
              if (it->second.overlayNextRetryFrame < npcNextSmrRetryFrame)
                npcNextSmrRetryFrame = it->second.overlayNextRetryFrame;
            } else if (genChanged || effectiveWorldRevChanged || modsUnhidden || smrRetryDue) {
              ObserveNpcForModOverlay(r, it->second.stem, false, it->second.npcMeshPathHashes);
            }
          }
          ++it;
        }
      }
    }
    if (genChanged || modsUnhidden) {
      for (auto& [k, primary] : slots) {
        ForEachSlotInstance(primary, [&](SlotInstance& inst) {
          if (!inst.isSpawned || !inst.gameSpawn || !inst.gameSpawn->isNpcAvatar) return;
          void* r = inst.root.Get();
          if (Alive(r) && !npcModOverlays.count(r) && !inst.gameSpawn->npcMeshPathHashes.empty()) {
            ObserveNpcForModOverlay(r, inst.gameSpawn->charId, true, inst.gameSpawn->npcMeshPathHashes);
          }
        });
      }
    }
  }
  if (npcModOverlays.empty()) {
    npcHasUnappliedOverlays = false;
    return;
  }
  bool anyUnapplied = false;
  for (auto it = npcModOverlays.begin(); it != npcModOverlays.end();) {
    auto& entry = it->second;
    if (!Alive(entry.root.Get())) {
      RetireNpcOverlayPlans(entry, true);
      it = npcModOverlays.erase(it);
      continue;
    }
    const bool drifted = (entry.generation != curSerial) ||
                         (entry.modsHidden != curModsHidden) ||
                         (entry.controlRev != curCtrlRev);
    if (drifted) {
      const auto& gen = ensureGen();
      if (DidNpcModOverlayChange(entry, gen, curModsHidden)) {
        Log("[NPC-MOD-OVERLAY-REFRESH] scope=%s char=%s gen=%llu->%llu hidden=%d->%d",
            entry.isStage ? "stage" : "world", entry.charId.empty() ? "-" : entry.charId.c_str(),
            (unsigned long long)entry.generation, (unsigned long long)curSerial,
            int(entry.modsHidden), int(curModsHidden));
        RestoreNpcModOverlayEntry(entry);
        PrepareNpcModOverlayEntry(entry, gen);
      } else {
        entry.generation = curSerial;
        entry.modsHidden = curModsHidden;
        entry.controlRev = curCtrlRev;
      }
    }
    if (!entry.applied) ApplyNpcModOverlayEntryIfReady(entry);
    if (!entry.applied) anyUnapplied = true;
    ++it;
  }
  npcHasUnappliedOverlays = anyUnapplied;
}

// Stage 5: Cross-squad arbitrary game character Prefab & major NPC Avatar stand-ins loaded via native
// ResourceManager / NPCAvatarManager so EFF DemandNativeAssembly (and unified runtime Format-3 NPC
// Mod overlay) automatically apply installed skin/material Mods!
void EnsureGameStandInSpawned(const Package& pkg,
                              const EiemControlProgram::Program::ActorSlot& slot,
                              const std::string& charId,
                              SlotInstance& inst,
                              int& clonesThisFrame) noexcept {
  auto generation = DemandLoadingProbe::CurrentInstalledGeneration();
  const uint64_t curSerial = generation ? generation->serial : 0;

  auto finalizeStandIn = [&](SpawnedGamePrefab& sp, void* rootGo, const char* logTag,
                             const std::string& pathLabel, bool isNpcAvatar) {
    sp.instance = Ref::Make(rootGo, true);
    const size_t solversOff = DisableStandInSolvers(rootGo);
    const size_t colOff = DisableStandInColliders(rootGo);
    const bool wantStandInCloth = RuntimeControls::stageEngine.global.standInClothEnabled;
    GameAnimationCloth::StandInConfigResult clothCfg{};
    if (!wantStandInCloth) clothCfg = GameAnimationCloth::ConfigureStandInCloth(rootGo, false);
    if (api.setActive) {
      unsigned char on = 1;
      void* actArgs[] = {&on};
      Call(api.setActive, rootGo, actArgs);
    }
    void* anim = nullptr;
    if (FullResourceReload::api.components && RuntimeGameBones::api.animatorType.Get()) {
      unsigned char inactive = 1;
      void* compArgs[] = {RuntimeGameBones::api.animatorType.Get(), &inactive};
      auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, compArgs), false);
      auto items = FullResourceReload::ReferenceArray(arr.Get());
      if (!items.empty() && Alive(items.front())) anim = items.front();
    }
    bool hadCtrl = false, animEnabled = false;
    if (Alive(anim)) {
      sp.animator = Ref::Make(anim, true);
      PrepareStandInAnimator(anim, hadCtrl, animEnabled);
    }
    RuntimeGameBones::PreviewAnimationEffects::ClearEffectsForRoot(rootGo);
    EnableOffscreenSkinning(rootGo);
    if (wantStandInCloth) {
      const int32_t targetMode = HasActiveUIModel() ? GameAnimationCloth::UnscaledUpdateMode() : 0;
      clothCfg = GameAnimationCloth::ConfigureStandInCloth(rootGo, true, targetMode);
    }
    inst.root = sp.instance;
    inst.animator = sp.animator;
    inst.isSpawned = true;
    CacheSpawnedRenderObjects(inst, rootGo);
    auto rootTr = Call(FullResourceReload::api.goTransform, rootGo);
    std::vector<RuntimeGlobalBonePoses::PreScannedBone> preScanned;
    CollectBoneIndex(rootTr, inst.leafBones, inst.pathBones, inst.exactBones, inst.restPoses, &inst.restPosesByTransform, &preScanned);
    inst.metrics = RuntimeGameBones::MeasureFromLeafBones(rootTr, inst.leafBones, charId, {});
    RuntimeGlobalBonePoses::NotifySpawnedRoot(rootGo, charId, &preScanned, &inst.restPosesByTransform);
    if (isNpcAvatar) {
      sp.generation = curSerial;
      ObserveNpcForModOverlay(rootGo, charId, true, sp.npcMeshPathHashes);
    }
    ++spawnRevision;
    Log("[%s] mod=%s slot=%s char=%s bodyType=%s path=%s bones=%zu height=%.3f animEnabled=%d hadCtrl=%d collidersOff=%zu solversOff=%zu clothTotal=%zu clothVanilla=%zu modeFixed=%zu cullFixed=%zu lodFixed=%zu rebuilt=%zu running=%zu",
        logTag, pkg.id.c_str(), slot.id.c_str(), charId.c_str(),
        inst.metrics.bodyType.empty() ? "-" : inst.metrics.bodyType.c_str(),
        pathLabel.c_str(),
        inst.leafBones.size(), inst.metrics.height, int(animEnabled), int(hadCtrl), colOff, solversOff,
        clothCfg.total, clothCfg.vanilla, clothCfg.modeChanged, clothCfg.cullChanged,
        clothCfg.lodChanged, clothCfg.rebuilt, clothCfg.runningAlready);
  };

  if (inst.gameSpawn && inst.gameSpawn->charId == charId) {
    auto& sp = *inst.gameSpawn;
    if (sp.failed && sp.generation == curSerial) return;
    if (!sp.failed && Alive(sp.instance.Get())) return;
    if (!sp.failed && sp.loading && sp.isNpcAvatar &&
        sp.npcTempletLease.handle.Get() && sp.npcMeshLease.handle.Get() && sp.npcCpuAnimLease.handle.Get()) {
      try {
        auto selfTpl = FullResourceReload::Self(sp.npcTempletLease.handle, FullResourceReload::api.handleClass);
        auto selfMesh = FullResourceReload::Self(sp.npcMeshLease.handle, FullResourceReload::api.handleClass);
        auto selfAnim = FullResourceReload::Self(sp.npcCpuAnimLease.handle, FullResourceReload::api.handleClass);
        if (!Scalar<unsigned char>(FullResourceReload::api.done, selfTpl) ||
            !Scalar<unsigned char>(FullResourceReload::api.done, selfMesh) ||
            !Scalar<unsigned char>(FullResourceReload::api.done, selfAnim)) {
          return;
        }
        if (clonesThisFrame >= 2) return;
        ++clonesThisFrame;
        sp.npcTempletLease.done = true;
        sp.npcMeshLease.done = true;
        sp.npcCpuAnimLease.done = true;
        sp.loading = false;
        Require(!Scalar<unsigned char>(FullResourceReload::api.error, selfTpl),
                "native NPC AvatarTemplet request failed: " + sp.npcTempletPath);
        Require(!Scalar<unsigned char>(FullResourceReload::api.error, selfMesh),
                "native NPC AvatarMesh request failed: " + sp.npcMeshPath);
        Require(!Scalar<unsigned char>(FullResourceReload::api.error, selfAnim),
                "native NPC CPUAnim request failed: " + sp.npcCpuAnimPath);
        auto templetSO = Ref::Make(Call(FullResourceReload::api.get, selfTpl), false);
        auto meshSO = Ref::Make(Call(FullResourceReload::api.get, selfMesh), false);
        auto cpuAnimSO = Ref::Make(Call(FullResourceReload::api.get, selfAnim), false);
        Require(Alive(templetSO.Get()) && Alive(meshSO.Get()) && Alive(cpuAnimSO.Get()),
                "native NPC Avatar ScriptableObject asset absent");
        Require(api.npcGetAvatarGenericParams && api.npcAvatarGenericParamsClass &&
                    api.npcAvatarGenericParamsSize > 0 && api.npcCreateComponent &&
                    api.simpleAssetLoaderClass && api.simpleAssetLoaderCtor &&
                    api.npcDowngradeConfigClass && api.npcDowngradeConfigCtor &&
                    il2cpp_object_new && il2cpp_value_box && il2cpp_field_set_value,
                "native NPC Avatar assembly API unavailable");

        // Box FNpcAvatarGenericParams inside the IL2CPP GC heap so all managed string/list fields
        // written by GetNPCAvatarGenericParams stay GC-tracked and safe across CreateNpcComponent!
        Bytes zeroParams(api.npcAvatarGenericParamsSize, 0);
        auto boxedParams = Ref::Make(il2cpp_value_box(api.npcAvatarGenericParamsClass, zeroParams.data()), false);
        Require(boxedParams.Get(), "FNpcAvatarGenericParams box allocation failed");
        void* paramsPtr = il2cpp_object_unbox(boxedParams.Get());
        auto tplStr = Ref::Make(il2cpp_string_new(sp.npcTemplateId.c_str()), false);
        void* gpArgs[] = {tplStr.Get(), paramsPtr};
        Require(Scalar<unsigned char>(api.npcGetAvatarGenericParams, nullptr, gpArgs) != 0,
                "NPCCrowdGlobalConfig.GetNPCAvatarGenericParams returned false: " + sp.npcTemplateId);

        auto loader = Ref::Make(il2cpp_object_new(api.simpleAssetLoaderClass), false);
        Require(loader.Get(), "SimpleAssetLoader allocation failed");
        void* ldrArgs[] = {
            api.simpleAssetLoaderChannel.Data(),
            FullResourceReload::api.rootCategory.Data(),
            FullResourceReload::api.priority.Data(),
        };
        Call(api.simpleAssetLoaderCtor, loader.Get(), ldrArgs);
        sp.npcAssetLoader = loader;  // strong Ref; disposed 4 frames after despawn!

        auto dgCfg = Ref::Make(il2cpp_object_new(api.npcDowngradeConfigClass), false);
        Require(dgCfg.Get(), "NPCDowngradeConfig allocation failed");
        Call(api.npcDowngradeConfigCtor, dgCfg.Get());
        const bool wantStandInCloth = RuntimeControls::stageEngine.global.standInClothEnabled;
        unsigned char bFalse = 0, bTrue = 1, bCloth = wantStandInCloth ? 1 : 0;
        if (api.npcDowngradeDowngradeField) il2cpp_field_set_value(dgCfg.Get(), api.npcDowngradeDowngradeField, &bFalse);
        if (api.npcDowngradeEnableMorphField) il2cpp_field_set_value(dgCfg.Get(), api.npcDowngradeEnableMorphField, &bTrue);
        if (api.npcDowngradeForceEnableMorphField) il2cpp_field_set_value(dgCfg.Get(), api.npcDowngradeForceEnableMorphField, &bTrue);
        if (api.npcDowngradeEnableLookAtField) il2cpp_field_set_value(dgCfg.Get(), api.npcDowngradeEnableLookAtField, &bFalse);
        if (api.npcDowngradeEnableDialogLookAtField) il2cpp_field_set_value(dgCfg.Get(), api.npcDowngradeEnableDialogLookAtField, &bFalse);
        if (api.npcDowngradeEnableEyeLookAtField) il2cpp_field_set_value(dgCfg.Get(), api.npcDowngradeEnableEyeLookAtField, &bFalse);
        if (api.npcDowngradeEnableClothField) il2cpp_field_set_value(dgCfg.Get(), api.npcDowngradeEnableClothField, &bCloth);
        if (api.npcDowngradeIsTimelineNpcField) il2cpp_field_set_value(dgCfg.Get(), api.npcDowngradeIsTimelineNpcField, &bTrue);

        RuntimeAuthorTransforms::Bind();
        std::pair<Ref, Ref> rootPair;
        {
          SpawnStandInScope spawnGuard;
          rootPair = RuntimeAuthorTransforms::Create("EFF_StageNpc_" + charId, nullptr);
          Require(Alive(rootPair.first.Get()) && Alive(rootPair.second.Get()),
                  "NPC stand-in root GameObject creation failed");
          // Record instance BEFORE CreateNpcComponent so any mid-assembly throw cleanly destroys
          // rootPair.first and defers SimpleAssetLoader disposal by 4 frames inside sp.Reset()!
          sp.instance = Ref::Make(rootPair.first.Get(), true);
          unsigned char createAssem = 0;
          void* createArgs[] = {
              rootPair.first.Get(), loader.Get(), paramsPtr,
              templetSO.Get(), meshSO.Get(), cpuAnimSO.Get(),
              nullptr, rootPair.second.Get(), dgCfg.Get(), &createAssem, nullptr,
          };
          Call(api.npcCreateComponent, nullptr, createArgs);
        }
        sp.npcMeshPathHashes = CollectNpcSubMeshPathHashes(meshSO.Get());
        finalizeStandIn(sp, rootPair.first.Get(), "STAGE-NPC-SPAWN", sp.npcTemplateId, true);
      } catch (const std::exception& error) {
        const std::string errText = error.what();
        const std::string savedCharId = sp.charId;
        const std::string savedPath = sp.logicalPath;
        const uint64_t savedGen = sp.generation;
        sp.Reset();
        sp.charId = savedCharId;
        sp.logicalPath = savedPath;
        sp.generation = savedGen;
        sp.failed = true;
        sp.loading = false;
        sp.error = errText;
        Log("[STAGE-NPC-SPAWN-GAP] mod=%s slot=%s char=%s reason=%s",
            pkg.id.c_str(), slot.id.c_str(), charId.c_str(), errText.c_str());
      }
      return;
    }
    if (!sp.failed && sp.loading && !sp.isNpcAvatar && sp.lease.handle.Get()) {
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
        finalizeStandIn(sp, clone.Get(), "STAGE-GAME-SPAWN", sp.logicalPath, false);
      } catch (const std::exception& error) {
        const std::string errText = error.what();
        const std::string savedCharId = sp.charId;
        const std::string savedPath = sp.logicalPath;
        const uint64_t savedGen = sp.generation;
        sp.Reset();
        sp.charId = savedCharId;
        sp.logicalPath = savedPath;
        sp.generation = savedGen;
        sp.failed = true;
        sp.loading = false;
        sp.error = errText;
        Log("[STAGE-GAME-SPAWN-GAP] mod=%s slot=%s char=%s reason=%s",
            pkg.id.c_str(), slot.id.c_str(), charId.c_str(), errText.c_str());
      }
      return;
    }
    // If Unity destroyed sp.instance (e.g. during a map/scene change) while !loading && !failed,
    // fall through to ReleaseAll() and cleanly re-request the stand-in prefab!
    Log("[STAGE-GAME-RESPAWN] mod=%s slot=%s char=%s", pkg.id.c_str(), slot.id.c_str(), charId.c_str());
  }

  const std::string resolvedPath = ResolveGamePrefabPath(slot, charId);
  const bool isNpcAvatarPath = (resolvedPath.rfind("npc-avatar:", 0) == 0);
  const MajorNpcDescriptor* npcDesc = nullptr;
  if (isNpcAvatarPath) {
    const auto normKey = EiemRigProfile::NormalizeKey(charId);
    if (auto it = discoveredMajorNpcs.find(normKey); it != discoveredMajorNpcs.end()) {
      npcDesc = &it->second;
    } else {
      const std::string tplId = resolvedPath.substr(11);
      for (const auto& [k, d] : discoveredMajorNpcs) {
        if (d.templateId == tplId) { npcDesc = &d; break; }
      }
    }
  }
  // Wait for any deferred disposal of this exact prefab/avatar lease OR active F10 reload of this path
  // before calling ResourceManager.LoadAssetAsync, preventing refcount 1->2 reload deadlocks!
  const bool pendingConflict =
      (!resolvedPath.empty() && (HasPendingLeaseForPath(resolvedPath) || DemandGenerationReload::IsPathReloading(resolvedPath))) ||
      (npcDesc && (HasPendingLeaseForPath(npcDesc->templetPath) ||
                   HasPendingLeaseForPath(npcDesc->meshPath) ||
                   HasPendingLeaseForPath(npcDesc->cpuAnimPath)));
  if (pendingConflict) {
    if (inst.gameSpawn && (!inst.gameSpawn->failed || inst.gameSpawn->generation != curSerial)) {
      inst.ReleaseAll();
    }
    return;
  }

  inst.ReleaseAll();
  auto sp = std::make_unique<SpawnedGamePrefab>();
  sp->charId = charId;
  sp->logicalPath = resolvedPath;
  sp->generation = curSerial;
  if (isNpcAvatarPath) {
    sp->isNpcAvatar = true;
    if (!npcDesc || !FullResourceReload::enabled || !FullResourceReload::api.load ||
        !api.npcTempletSoType.Get() || !api.npcMeshSoType.Get() || !api.npcCpuAnimSoType.Get() ||
        !api.npcCreateComponent) {
      sp->failed = true;
      sp->error = "major NPC Avatar descriptor or native API unavailable: " + charId;
      Log("[STAGE-NPC-SPAWN-GAP] mod=%s slot=%s char=%s reason=%s",
          pkg.id.c_str(), slot.id.c_str(), charId.c_str(), sp->error.c_str());
      inst.gameSpawn = std::move(sp);
      return;
    }
    try {
      sp->npcTemplateId = npcDesc->templateId;
      sp->npcTempletPath = npcDesc->templetPath;
      sp->npcMeshPath = npcDesc->meshPath;
      sp->npcCpuAnimPath = npcDesc->cpuAnimPath;
      auto requestSo = [&](FullResourceReload::Lease& lease, const std::string& p, void* typeObj) {
        lease.pathHash = FullResourceReload::Path(p);
        void* args[] = {
            FullResourceReload::Self(lease.pathHash, FullResourceReload::api.pathClass),
            typeObj,
            FullResourceReload::api.rootCategory.Data(),
            FullResourceReload::api.priority.Data(),
        };
        lease.handle = Ref::Make(Call(FullResourceReload::api.load, nullptr, args), false);
        Require(lease.handle.Get(), "ResourceManager.LoadAsync returned null handle: " + p);
      };
      requestSo(sp->npcTempletLease, sp->npcTempletPath, api.npcTempletSoType.Get());
      requestSo(sp->npcMeshLease, sp->npcMeshPath, api.npcMeshSoType.Get());
      requestSo(sp->npcCpuAnimLease, sp->npcCpuAnimPath, api.npcCpuAnimSoType.Get());
      sp->loading = true;
      Log("[STAGE-NPC-SPAWN-REQ] mod=%s slot=%s char=%s tpl=%s templet=%s mesh=%s anim=%s",
          pkg.id.c_str(), slot.id.c_str(), charId.c_str(), sp->npcTemplateId.c_str(),
          sp->npcTempletPath.c_str(), sp->npcMeshPath.c_str(), sp->npcCpuAnimPath.c_str());
    } catch (const std::exception& error) {
      const std::string errText = error.what();
      sp->Reset();
      sp->charId = charId;
      sp->logicalPath = resolvedPath;
      sp->generation = curSerial;
      sp->isNpcAvatar = true;
      sp->failed = true;
      sp->error = errText;
      Log("[STAGE-NPC-SPAWN-GAP] mod=%s slot=%s char=%s reason=%s",
          pkg.id.c_str(), slot.id.c_str(), charId.c_str(), errText.c_str());
    }
    inst.gameSpawn = std::move(sp);
    return;
  }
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
    if (sp->lease.pathHash.Get() && FullResourceReload::api.pathHashField) {
      uint64_t rawPathHash = 0;
      il2cpp_field_get_value(sp->lease.pathHash.Get(), FullResourceReload::api.pathHashField, &rawPathHash);
      if (rawPathHash) DemandLoadingProbe::RecordObservedPrefab(rawPathHash, 0, sp->logicalPath);
    }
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

void AppendSortedGameChoices(const std::map<std::string, std::string>& allGame,
                             std::vector<EiemControlPanel::StageActorChoice>& out) {
  std::vector<EiemControlPanel::StageActorChoice> charLive;
  std::vector<EiemControlPanel::StageActorChoice> charModded;
  std::vector<EiemControlPanel::StageActorChoice> charStock;
  std::vector<EiemControlPanel::StageActorChoice> npcLive;
  std::vector<EiemControlPanel::StageActorChoice> npcModded;
  std::vector<EiemControlPanel::StageActorChoice> npcStock;
  for (const auto& [stem, path] : allGame) {
    const auto shortCode = EiemRigProfile::ShortCharacter(stem);
    const bool isNpc = EiemCharacterMods::IsNpcId(stem) ||
                       path.rfind("npc-avatar:", 0) == 0 ||
                       discoveredMajorNpcs.count(stem) != 0;
    const auto strippedNpc = isNpc ? StripNpcPrefix(stem) : std::string{};
    const bool hasMod = RuntimeControls::characterGroups &&
                        ((!shortCode.empty() && RuntimeControls::characterGroups->count(shortCode) != 0) ||
                         (!strippedNpc.empty() && RuntimeControls::characterGroups->count(strippedNpc) != 0) ||
                         RuntimeControls::characterGroups->count(stem) != 0);
    const bool inScene = visibleSceneStems.count(stem) != 0 ||
                         (!shortCode.empty() && visibleSceneShortCodes.count(shortCode) != 0) ||
                         (!strippedNpc.empty() && visibleSceneShortCodes.count(strippedNpc) != 0);
    std::string label = EiemCharacterMods::TargetDisplayLabel(stem, false, &RuntimeControls::liveDisplayNames);
    if (!shortCode.empty() && shortCode != stem && label == stem) label = shortCode + " (" + stem + ")";
    if (isNpc && label.rfind("NPC", 0) != 0 && label.rfind("[NPC]", 0) != 0) label = "[NPC] " + label;
    if (hasMod) label += " [Mod]";
    if (isNpc) {
      if (inScene) npcLive.push_back({"game:" + stem, std::string(u8"[在场] ") + label});
      else if (hasMod) npcModded.push_back({"game:" + stem, std::move(label)});
      else npcStock.push_back({"game:" + stem, std::move(label)});
    } else {
      if (inScene) charLive.push_back({"game:" + stem, std::string(u8"[在场] ") + label});
      else if (hasMod) charModded.push_back({"game:" + stem, std::move(label)});
      else charStock.push_back({"game:" + stem, std::move(label)});
    }
  }
  auto byLabel = [](const EiemControlPanel::StageActorChoice& a, const EiemControlPanel::StageActorChoice& b) {
    return a.label < b.label;
  };
  std::sort(charLive.begin(), charLive.end(), byLabel);
  std::sort(charModded.begin(), charModded.end(), byLabel);
  std::sort(charStock.begin(), charStock.end(), byLabel);
  std::sort(npcLive.begin(), npcLive.end(), byLabel);
  std::sort(npcModded.begin(), npcModded.end(), byLabel);
  std::sort(npcStock.begin(), npcStock.end(), byLabel);
  out.reserve(out.size() + charLive.size() + charModded.size() + charStock.size() +
              npcLive.size() + npcModded.size() + npcStock.size());
  out.insert(out.end(), charLive.begin(), charLive.end());
  out.insert(out.end(), charModded.begin(), charModded.end());
  out.insert(out.end(), charStock.begin(), charStock.end());
  out.insert(out.end(), npcLive.begin(), npcLive.end());
  out.insert(out.end(), npcModded.begin(), npcModded.end());
  out.insert(out.end(), npcStock.begin(), npcStock.end());
}

bool PublishGlobalStageChoices() noexcept {
  if (publishedGlobalChoicesRev == choicesRevision &&
      RuntimeControls::stageEngine.choices.squadChoices &&
      RuntimeControls::stageEngine.choices.gameChoices) {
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
  AppendSortedGameChoices(discoveredGamePrefabs, *gameList);

  RuntimeControls::stageEngine.choices.squadChoices = std::move(squadList);
  RuntimeControls::stageEngine.choices.gameChoices = std::move(gameList);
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
    AppendSortedGameChoices(allGame, out);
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

struct StagePerfTracker {
  uint64_t freq = 0;
  uint64_t syncTicks = 0, poseTicks = 0, clothTicks = 0, pinTicks = 0, gizmoTicks = 0;
  uint64_t curFrameTicks = 0, maxFrameTicks = 0;
  int lastFrame = -1;
  unsigned activeFrames = 0;
  static uint64_t Now() noexcept {
    if (!settings.DetailedDiagnostics()) return 0;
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
    if (!settings.DetailedDiagnostics()) return;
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
      syncTicks = poseTicks = clothTicks = pinTicks = gizmoTicks = curFrameTicks = maxFrameTicks = 0;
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
    const double gMs = double(gizmoTicks) * toMs;
    Log("[STAGE-PERF] slots=%zu spawned=%zu clothChains=%zu clothBones=%zu syncMs=%.3f poseMs=%.3f clothMs=%.3f pinMs=%.3f gizmoMs=%.3f totalMs=%.3f maxMs=%.3f",
        totalSlots, spawnedSlots, clothChains, clothBones, sMs, pMs, cMs, kMs, gMs, sMs + pMs + cMs + kMs + gMs, maxMs);
    syncTicks = poseTicks = clothTicks = pinTicks = gizmoTicks = curFrameTicks = maxFrameTicks = 0;
    activeFrames = 0;
  }
} stagePerf;

} } // namespace Entry::RuntimeStage

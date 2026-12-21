#pragma once
namespace Entry { namespace RuntimeCharacterSurface { void* ResolveHelperEntity(void* hlp); } }
namespace Entry { namespace RuntimeStage {
// Sub-header of eiem_entry_stage.h (included inside namespace RuntimeStage): live scene & squad actor discovery.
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
  // 2. Logical asset path parser (e.g. "/entity/actor/loli/wulfa/...", "/entity/npc/major/lady/nefys/...").
  if (low.find('/') != std::string::npos) {
    const auto pathCode = EiemRigProfile::NormalizeKey(EiemCharacterMods::Character(low));
    if (!pathCode.empty()) {
      outShort = EiemRigProfile::ShortCharacter(pathCode);
      if (pathCode.rfind("npc_major_", 0) == 0) {
        outStem = pathCode;
        outShort = pathCode.substr(10);
      } else if (auto sIt = discoveredShortToStem.find(outShort); sIt != discoveredShortToStem.end()) {
        outStem = sIt->second;
      } else {
        outStem = pathCode;
      }
      if (!outShort.empty()) return true;
    }
  }
  // 3. CharacterFromObjectName fallback (e.g. "S_actor_wulfa_body_01_lod0", "S_npc_major_dealer_...")
  auto code = EiemRigProfile::NormalizeKey(RuntimeGameBones::CharacterFromObjectName(raw));
  if (!code.empty()) {
    outShort = (code.rfind("npc_major_", 0) == 0 && code.size() > 10)
                   ? code.substr(10)
                   : EiemRigProfile::ShortCharacter(code);
    if (code.rfind("npc_major_", 0) != 0) {
      if (auto sIt = discoveredShortToStem.find(outShort); sIt != discoveredShortToStem.end())
        outStem = sIt->second;
      else
        outStem = code;
    } else {
      outStem = code;
    }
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
  entry.lastEmptySkinsScanFrame = RuntimeShapes::lastFrame;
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
  bool anyAlive = false;
  auto anyVisible = [&]() {
    for (const auto& sk : actor.skins) {
      auto ren = sk.renderer.Get();
      if (!Alive(ren)) continue;
      anyAlive = true;
      auto rgo = sk.go.Get();
      if (rgo && !IsGameObjectActive(rgo)) continue;
      if (RuntimeShapes::ActualEnabled(ren)) return true;
    }
    return false;
  };
  if (anyVisible()) return true;
  // A part swap or async NPC assembly can leave skins empty or old disabled renderers alive alongside new ones.
  const bool emptyRetryDue = actor.skins.empty() &&
                             (RuntimeShapes::lastFrame - actor.lastEmptySkinsScanFrame) >= 30;
  if (emptyRetryDue ||
      (!anyAlive && !actor.skins.empty()) ||
      actor.skinsOwnerRevision != FullResourceReload::ownerRevision ||
      actor.skinsControlRevision != RuntimeControls::revision) {
    CacheActorSkinsOnce(actor, rootGo);
    if (anyVisible()) return true;
  }
  // Open-world NPCs at medium distance can render via GPU-Anim VAT (SMRs disabled until ForceSetLod(0)).
  // Check NPCAvatar.GetRenderVisible() whenever an NPCAvatar is attached so they stay visible & promotable!
  if (api.npcAvatarGetRenderVisible) {
    if (void* av = actor.npcAvatar.Get()) {
      try {
        if (Scalar<unsigned char>(api.npcAvatarGetRenderVisible, av) != 0) return true;
      } catch (...) {}
    }
  }
  return false;
}

// Event-driven registry reconciliation: executes ONLY when FullResourceReload::ownerRevision,
// materialCloneRevision, RuntimeStory::ActorRevision(), or squadSigRevision changes. Existing
// live entries are reused without re-running GetComponentsInChildren (O(1) steady-state cost).
void RefreshActorRegistry(bool force) noexcept {
  if (!RuntimeShapes::managedAlive) return;
  const uint64_t curOwnerRev = FullResourceReload::ownerRevision;
  const uint64_t curMatCloneRev = FullResourceReload::materialCloneRevision;
  const uint64_t curStoryRev = RuntimeStory::ActorRevision();
  const uint64_t curSquadRev = squadSigRevision;
  const uint64_t curWorldNpcRev = worldNpcRevision;
  if (!force && actorRegistryOwnerRev == curOwnerRev &&
      actorRegistryMaterialCloneRev == curMatCloneRev &&
      actorRegistryStoryRev == curStoryRev &&
      actorRegistrySquadRev == curSquadRev &&
      actorRegistryWorldNpcRev == curWorldNpcRev) {
    return;
  }
  actorRegistryOwnerRev = curOwnerRev;
  actorRegistryMaterialCloneRev = curMatCloneRev;
  actorRegistryStoryRev = curStoryRev;
  actorRegistrySquadRev = curSquadRev;
  actorRegistryWorldNpcRev = curWorldNpcRev;

  if (nonCharSceneRev != sceneTransitionRevision || nonCharacterRoots.size() > 2048) {
    nonCharacterRoots.clear();
    nonCharSceneRev = sceneTransitionRevision;
  }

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
    // Vote across all SkinnedMeshRenderers so the primary body Animator beats child faceAnimator/earAnimator/partAnimator!
    auto depthToRoot = [&](void* anim) noexcept -> int {
      if (!Alive(anim) || !RuntimeGameBones::api.componentTransform || !FullResourceReload::api.goTransform ||
          !FullResourceReload::api.parent)
        return 64;
      try {
        void* rootTr = Call(FullResourceReload::api.goTransform, rootGo);
        void* cur = Call(RuntimeGameBones::api.componentTransform, anim);
        for (int d = 0; d < 32 && Alive(cur); ++d) {
          if (cur == rootTr) return d;
          cur = Call(FullResourceReload::api.parent, cur);
        }
      } catch (...) {}
      return 64;
    };
    std::map<void*, int> votes;
    for (const auto& sk : skins) {
      if (auto ren = sk.renderer.Get(); Alive(ren)) {
        try {
          if (auto anim = RuntimeGameBones::SkinAnimator(ren); Alive(anim)) ++votes[anim];
        } catch (...) {}
      }
    }
    if (!votes.empty()) {
      void* bestAnim = nullptr;
      int bestVotes = -1;
      int bestDepth = 1000;
      for (const auto& [cand, cnt] : votes) {
        const int d = depthToRoot(cand);
        if (cnt > bestVotes || (cnt == bestVotes && d < bestDepth)) {
          bestAnim = cand;
          bestVotes = cnt;
          bestDepth = d;
        }
      }
      if (Alive(bestAnim)) return bestAnim;
    }
    if (!Alive(rootGo) || !FullResourceReload::api.components || !RuntimeGameBones::api.animatorType.Get())
      return nullptr;
    try {
      unsigned char inactive = 1;
      void* args[] = {RuntimeGameBones::api.animatorType.Get(), &inactive};
      auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
      auto items = FullResourceReload::ReferenceArray(arr.Get());
      void* bestAnim = nullptr;
      int bestDepth = 1000;
      for (void* cand : items) {
        if (!Alive(cand)) continue;
        const int d = depthToRoot(cand);
        if (!bestAnim || d < bestDepth) {
          bestAnim = cand;
          bestDepth = d;
        }
      }
      if (Alive(bestAnim)) return bestAnim;
    } catch (...) {}
    return nullptr;
  };

  std::set<void*> aliveNow;
  auto registerRoot = [&](void* rootGo, const std::string& rawPath, void* knownAnim,
                          ActorDomain domain, bool fromSquad,
                          const std::string& extraAltKey = {}, void* npcAvatarObj = nullptr,
                          const std::string& knownShort = {}) {
    if (!Alive(rootGo) || IsSpawnedOrRetiredRoot(rootGo)) return;
    if (domain != ActorDomain::UI && isUnderUiRoot(rootGo)) return;
    const bool isAuthoritativeWorldNpc = (domain == ActorDomain::NPC && rawPath.rfind("npc-world:", 0) == 0);
    if (aliveNow.count(rootGo)) {
      if (auto it = actorRegistry.find(rootGo); it != actorRegistry.end()) {
        if (fromSquad) it->second.fromSquad = true;
        if (domain == ActorDomain::Story) it->second.domain = ActorDomain::Story;
        if (npcAvatarObj && it->second.npcAvatar.Get() != npcAvatarObj)
          it->second.npcAvatar = Ref::Make(npcAvatarObj, true);
        if (!extraAltKey.empty() && it->second.altKey.empty()) it->second.altKey = extraAltKey;
        if (isAuthoritativeWorldNpc) {
          if (it->second.domain == ActorDomain::World && !it->second.fromSquad)
            it->second.domain = ActorDomain::NPC;
          if (Alive(knownAnim) && it->second.animator.Get() != knownAnim)
            it->second.animator = Ref::Make(knownAnim, true);
        }
      }
      return;
    }
    if (!fromSquad && domain != ActorDomain::Story && !isAuthoritativeWorldNpc && nonCharacterRoots.count(rootGo)) return;

    // Fast path: already registered and still alive -> update metadata only, zero GetComponentsInChildren!
    if (auto existing = actorRegistry.find(rootGo);
        existing != actorRegistry.end() && existing->second.root.Get() == rootGo &&
        Alive(existing->second.animator.Get())) {
      aliveNow.insert(rootGo);
      existing->second.domain = domain;
      existing->second.fromSquad = fromSquad;
      if (npcAvatarObj && existing->second.npcAvatar.Get() != npcAvatarObj)
        existing->second.npcAvatar = Ref::Make(npcAvatarObj, true);
      if (!extraAltKey.empty() && existing->second.altKey.empty())
        existing->second.altKey = extraAltKey;
      if (isAuthoritativeWorldNpc) {
        const std::string authStem = EiemRigProfile::NormalizeKey(rawPath.substr(10));
        if (!authStem.empty()) {
          existing->second.stem = authStem;
          existing->second.shortCode = !knownShort.empty() ? knownShort : StripNpcPrefix(authStem);
          existing->second.path = rawPath;
        }
        if (Alive(knownAnim)) existing->second.animator = Ref::Make(knownAnim, true);
      }
      if (!existing->second.skinsScanned) CacheActorSkinsOnce(existing->second, rootGo);
      return;
    }

    std::string norm;
    std::string stem;
    std::string shortCode;
    std::string altKey = extraAltKey;
    bool needSkinNameFallback = false;
    if (domain == ActorDomain::Story) {
      std::string tag;
      if (ExtractCharacterFromGameObject(rootGo, knownAnim, stem, shortCode, tag, false))
        norm = "story:" + tag;
      else
        needSkinNameFallback = true;
    } else if (domain == ActorDomain::NPC) {
      if (isAuthoritativeWorldNpc && rawPath.size() > 10) {
        stem = EiemRigProfile::NormalizeKey(rawPath.substr(10));
        shortCode = !knownShort.empty() ? knownShort : StripNpcPrefix(stem);
        if (shortCode.empty()) shortCode = EiemRigProfile::ShortCharacter(stem);
        // Normalize extended actor variants (e.g. npc_major_ruanyihq -> npc_major_ruanyi) once catalog is populated.
        if (stem.rfind("npc_major_", 0) == 0 && !discoveredMajorNpcs.count(stem) && stem.size() > 14) {
          const std::string rawCode = stem.substr(10);
          for (const auto& [candBase, _] : discoveredMajorNpcs) {
            if (candBase.rfind("npc_major_", 0) == 0 && candBase.size() > 14) {
              const std::string shorter = candBase.substr(10);
              if (rawCode.size() > shorter.size() && rawCode.rfind(shorter, 0) == 0) {
                if (altKey.empty()) altKey = rawCode;
                stem = candBase;
                shortCode = shorter;
                break;
              }
            }
          }
        }
        norm = rawPath;
      } else {
        std::string tag;
        if (ExtractCharacterFromGameObject(rootGo, knownAnim, stem, shortCode, tag, false))
          norm = "helper:" + tag;
        else
          needSkinNameFallback = true;
      }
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
          if (!ExtractCharacterFromGameObject(rootGo, knownAnim, stem, shortCode, tag, true))
            needSkinNameFallback = true;
        }
      }
    } else {
      norm = FullResourceReload::NormalizeAssetPath(rawPath);
      if (norm.find("/uimodels/") != std::string::npos) return;
      const bool isChar = norm.find("/actors/postmodels/characters/") != std::string::npos;
      const bool isNpc = norm.find("/actors/postmodels/npc/") != std::string::npos;
      if (isNpc && domain == ActorDomain::World && !fromSquad) domain = ActorDomain::NPC;
      const bool isActor = norm.find("/entity/actor/") != std::string::npos ||
                           norm.find("/actors/") != std::string::npos;
      if (isChar || isNpc || isActor) {
        if (!ExtractCharacterTokenFromText(norm, stem, shortCode)) {
          const auto code = EiemRigProfile::NormalizeKey(EiemCharacterMods::Character(norm));
          if (!code.empty()) {
            shortCode = EiemRigProfile::ShortCharacter(code);
            stem = code;
          }
        }
      }
      // Hash-loaded modded characters in liveControlledClones (e.g. Dijiang/hub operators loaded
      // via hash-async) have empty rawPath! Fall back to GameObject/Animator/skin names so they
      // are NEVER dropped (and never poison aliveNow before liveHelperModels runs!).
      if (shortCode.empty()) {
        std::string tag;
        if (ExtractCharacterFromGameObject(rootGo, knownAnim, stem, shortCode, tag, false)) {
          if (norm.empty()) norm = "clone:" + tag;
        } else {
          needSkinNameFallback = true;
        }
      }
    }

    CachedSceneActor entry;
    CacheActorSkinsOnce(entry, rootGo);
    if (shortCode.empty() && needSkinNameFallback) {
      for (size_t si = 0; si < entry.skins.size() && si < 24; ++si) {
        void* ren = entry.skins[si].renderer.Get();
        // Priority 1: Original vanilla Mesh logical path from bound Format-3 target (survives custom author mesh names!).
        if (Alive(ren)) {
          if (auto bIt = RuntimeShapes::bound.find(ren);
              bIt != RuntimeShapes::bound.end() && bIt->second.cachedSpec) {
            const auto& tgt = bIt->second.cachedSpec->target;
            if (!tgt.path.empty() && ExtractCharacterTokenFromText(tgt.path, stem, shortCode)) {
              if (norm.empty()) norm = "target:" + tgt.path;
              break;
            }
            if (!tgt.asset.empty() && ExtractCharacterTokenFromText(tgt.asset, stem, shortCode)) {
              if (norm.empty()) norm = "target-asset:" + tgt.asset;
              break;
            }
          }
        }
        if (!RuntimeShapes::api.name) continue;
        void* sgo = entry.skins[si].go.Get();
        if (Alive(sgo)) {
          try {
            const auto snm = String(Call(RuntimeShapes::api.name, sgo));
            if (ExtractCharacterTokenFromText(snm, stem, shortCode)) {
              if (norm.empty()) norm = "skin:" + snm;
              break;
            }
          } catch (...) {}
        }
        if (Alive(ren)) {
          try {
            void* mesh = RuntimeShapes::SourceMesh(ren);
            if (Alive(mesh)) {
              const auto mnm = String(Call(RuntimeShapes::api.name, mesh));
              if (ExtractCharacterTokenFromText(mnm, stem, shortCode)) {
                if (norm.empty()) norm = "mesh:" + mnm;
                break;
              }
            }
          } catch (...) {}
        }
      }
    }
    if (shortCode.empty()) {
      // Never permanently blacklist an object whose skins haven't finished assembling yet,
      // but cap retries on empty-skin static props so 0-SMR helpers aren't rescanned forever.
      if (!fromSquad && domain != ActorDomain::Story && !isAuthoritativeWorldNpc) {
        if (!entry.skins.empty()) {
          nonCharacterRoots.insert(rootGo);
        } else {
          static std::unordered_map<void*, uint8_t> emptySkinRetries;
          if (emptySkinRetries.size() > 4096) emptySkinRetries.clear();
          if (++emptySkinRetries[rootGo] >= 4) {
            emptySkinRetries.erase(rootGo);
            nonCharacterRoots.insert(rootGo);
          }
        }
      }
      return;
    }
    if (stem.rfind("chr_", 0) != 0) {
      if (auto sIt = discoveredShortToStem.find(shortCode); sIt != discoveredShortToStem.end())
        stem = sIt->second;
    }

    void* anim = resolvePrimaryAnimator(rootGo, knownAnim, entry.skins);
    if (!Alive(anim)) {
      if (!fromSquad && domain != ActorDomain::Story && !isAuthoritativeWorldNpc && !entry.skins.empty())
        nonCharacterRoots.insert(rootGo);
      return;
    }
    nonCharacterRoots.erase(rootGo);
    aliveNow.insert(rootGo);
    entry.root = Ref::Make(rootGo, true);
    entry.path = std::move(norm);
    entry.stem = std::move(stem);
    entry.shortCode = std::move(shortCode);
    entry.altKey = std::move(altKey);
    entry.domain = domain;
    entry.fromSquad = fromSquad;
    entry.animator = Ref::Make(anim, true);
    if (npcAvatarObj) entry.npcAvatar = Ref::Make(npcAvatarObj, true);
    if (auto anchorTr = ResolveLiveAnchorTransform(rootGo, anim); Alive(anchorTr)) {
      entry.anchorTransform = Ref::Make(anchorTr, true);
    }
    actorRegistry[rootGo] = std::move(entry);
  };

  // Register UI preview models first (authoritative for UI roots), then Story (so cutscene
  // actors shared with liveParts/liveControlledClones retain ActorDomain::Story), then Squad / World / NPC.
  for (const auto& [k, ui] : FullResourceReload::liveUIModels)
    registerRoot(ui.root.Get(), ui.path, nullptr, ActorDomain::UI, false);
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
  for (const auto& sq : cachedSquad)
    registerRoot(sq.root.Get(), sq.path, sq.animator.Get(), ActorDomain::World, true);
  for (const auto& [k, live] : FullResourceReload::liveParts)
    registerRoot(live.root.Get(), live.path, nullptr, ActorDomain::World, false);
  for (const auto& [k, cl] : FullResourceReload::liveControlledClones)
    registerRoot(cl.root.Get(), cl.path, nullptr, ActorDomain::World, false);
  for (const auto& [k, mt] : FullResourceReload::liveMaterialClones)
    registerRoot(mt.root.Get(), mt.path, nullptr, ActorDomain::World, false);
  for (auto it = liveWorldNpcRoots.begin(); it != liveWorldNpcRoots.end();) {
    void* r = it->second.root.Get();
    if (!Alive(r)) {
      it = liveWorldNpcRoots.erase(it);
    } else {
      registerRoot(r, "npc-world:" + it->second.stem, it->second.animator.Get(), ActorDomain::NPC, false,
                   it->second.templateId, it->second.npcAvatar.Get(), it->second.shortCode);
      ++it;
    }
  }
  for (const auto& [k, hl] : FullResourceReload::liveHelperModels) {
    if (hl.classified && !hl.IsClothOrPoseCandidate()) continue;
    void* r = hl.root.Get();
    if (!Alive(r) || aliveNow.count(r) || IsSpawnedOrRetiredRoot(r) || isUnderUiRoot(r)) continue;
    // Backup NPC discovery: if an NPC was already live before StartNPC fired (or attached via
    // EntityRenderHelper), resolve Entity -> NPCCrowdEntityComponent -> NPCAvatar directly.
    if (!nonCharacterRoots.count(r) && !liveWorldNpcRoots.count(r) &&
        FullResourceReload::api.entityNpcCrowd && FullResourceReload::api.npcCrowdAvatarField) {
      void* helperObj = hl.helper.Get();
      if (Alive(helperObj)) {
        try {
          void* ent = RuntimeCharacterSurface::ResolveHelperEntity(helperObj);
          if (!ent) ent = FullResourceReload::EntityFromComponentParent(helperObj);
          if (ent) {
            void* crowd = Call(FullResourceReload::api.entityNpcCrowd, ent);
            if (crowd) {
              void* avatar = nullptr;
              il2cpp_field_get_value(crowd, FullResourceReload::api.npcCrowdAvatarField, &avatar);
              if (avatar) {
                void* avRoot = nullptr;
                if (InspectAndRecordNpcAvatar(avatar, crowd, false, &avRoot)) {
                  void* useRoot = Alive(avRoot) ? avRoot : r;
                  if (auto wIt = liveWorldNpcRoots.find(useRoot); wIt != liveWorldNpcRoots.end()) {
                    registerRoot(useRoot, "npc-world:" + wIt->second.stem, wIt->second.animator.Get(),
                                 ActorDomain::NPC, false, wIt->second.templateId,
                                 wIt->second.npcAvatar.Get(), wIt->second.shortCode);
                    if (useRoot == r) continue;
                  }
                }
              }
            }
          }
        } catch (...) {}
      }
    }
    registerRoot(r, {}, nullptr, ActorDomain::NPC, false);
  }

  for (auto it = actorRegistry.begin(); it != actorRegistry.end();) {
    if (!aliveNow.count(it->first) || !Alive(it->second.root.Get()) || !Alive(it->second.animator.Get())) {
      it = actorRegistry.erase(it);
    } else {
      ++it;
    }
  }
  RebuildActorIndices();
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
        std::array<float, 3> pos{};
        if (UnityApi::trWorldPosGetIcall) {
          ::Vector3 v{};
          UnityApi::trWorldPosGetIcall(tr, &v);
          pos = {v.x, v.y, v.z};
        } else {
          pos = RuntimeBones::ReadWorldPos(tr, api.getPos);
        }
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
  if ((entry.domain == ActorDomain::NPC || EiemCharacterMods::IsNpcId(entry.stem)) && !entry.fromSquad)
    score += 500.f;  // Always rank playable characters ahead of NPCs in stage auto-fill and scene lead selection.
  out.push_back({rootGo, anim, entry.path, entry.stem, entry.shortCode,
                 score, dist, vis, entry.fromSquad, entry.domain == ActorDomain::Story, isUi});
}

void CollectLiveSceneActors(std::vector<LiveSceneActor>& out,
                            const std::set<void*>& excludedRoots = {},
                            bool includeUi = false) noexcept {
  out.clear();
  if (!RuntimeShapes::managedAlive) return;
  RefreshActorRegistry();

  const auto& fc = EnsureFrameCamera();
  const bool hasCam = fc.hasPos;
  const auto& camPos = fc.pos;
  const auto& camFwd = fc.fwd;

  for (auto& [ptr, entry] : actorRegistry) {
    if (excludedRoots.count(ptr)) continue;
    if (!includeUi && entry.domain == ActorDomain::UI) continue;
    ScoreAndAppendActor(entry, hasCam, camPos, camFwd, out);
  }
  std::sort(out.begin(), out.end(), [](const LiveSceneActor& a, const LiveSceneActor& b) {
    return a.score < b.score;
  });
}

// O(1) shortCode/stem/NPC-alias lookup against event-driven actorRegistry (ZERO scene scan!).
void FindMatchingSceneActors(const std::string& rawCharId, const std::set<void*>& excludedRoots,
                             bool includeUi, std::vector<LiveSceneActor>& out) noexcept {
  out.clear();
  if (!RuntimeShapes::managedAlive) return;
  const auto wantKey = EiemRigProfile::NormalizeKey(rawCharId);
  const auto wantShort = EiemRigProfile::ShortCharacter(wantKey);
  const auto wantStripped = StripNpcPrefix(wantKey);
  if (wantKey.empty() && wantShort.empty() && wantStripped.empty()) return;
  RefreshActorRegistry();

  std::vector<void*> candidateRoots;
  auto gatherKey = [&](const std::string& k) {
    if (k.empty()) return;
    auto idxIt = actorsByShortCode.find(k);
    if (idxIt == actorsByShortCode.end()) return;
    for (void* ptr : idxIt->second) {
      if (std::find(candidateRoots.begin(), candidateRoots.end(), ptr) == candidateRoots.end())
        candidateRoots.push_back(ptr);
    }
  };
  gatherKey(wantShort);
  if (wantKey != wantShort) gatherKey(wantKey);
  if (!wantStripped.empty() && wantStripped != wantShort && wantStripped != wantKey) gatherKey(wantStripped);
  if (candidateRoots.empty()) return;

  const auto& fc = EnsureFrameCamera();
  const bool hasCam = fc.hasPos;
  const auto& camPos = fc.pos;
  const auto& camFwd = fc.fwd;

  auto tokenMatches = [&](const std::string& tok) noexcept -> bool {
    if (tok.empty()) return false;
    return tok == wantKey || tok == wantShort || (!wantStripped.empty() && tok == wantStripped);
  };
  for (void* rootPtr : candidateRoots) {
    if (excludedRoots.count(rootPtr)) continue;
    auto regIt = actorRegistry.find(rootPtr);
    if (regIt == actorRegistry.end()) continue;
    auto& entry = regIt->second;
    if (!includeUi && entry.domain == ActorDomain::UI) continue;
    const bool match = tokenMatches(entry.stem) || tokenMatches(entry.shortCode) ||
                       tokenMatches(entry.altKey) || tokenMatches(StripNpcPrefix(entry.stem)) ||
                       (!entry.altKey.empty() && tokenMatches(StripNpcPrefix(entry.altKey)));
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
  static bool lastSquadPanelOpen = false;
  static uint64_t lastSquadNativeRev = 0;
  const int curFrame = RuntimeShapes::lastFrame;
  const uint64_t curOwnerRev = FullResourceReload::ownerRevision;
  const uint64_t curMatCloneRev = FullResourceReload::materialCloneRevision;
  const uint64_t curStoryRev = RuntimeStory::ActorRevision();
  const uint64_t curWorldNpcRev = worldNpcRevision;
  const uint64_t curNativeSquadRev = RuntimeControls::nativeSquadEventRevision.load(std::memory_order_acquire);
  const bool revChanged = lastSquadOwnerRev != curOwnerRev ||
                          lastSquadMaterialCloneRev != curMatCloneRev ||
                          lastSquadStoryRev != curStoryRev ||
                          lastSquadWorldNpcRev != curWorldNpcRev ||
                          lastSquadNativeRev != curNativeSquadRev ||
                          lastSquadGraphRev != RuntimeControls::revision;
  lastSquadNativeRev = curNativeSquadRev;
  const bool panelOpen = RuntimeControls::panel.open.load(std::memory_order_relaxed);
  const bool panelJustOpened = panelOpen && !lastSquadPanelOpen;
  lastSquadPanelOpen = panelOpen;
  bool anySquadRootDead = false;
  for (const auto& sq : cachedSquad) {
    if (!Alive(sq.root.Get())) { anySquadRootDead = true; break; }
  }
  bool skipSquadRescan = false;
  if (!revChanged && !panelJustOpened && !anySquadRootDead && lastSquadRefreshFrame >= 0) {
    const int pollInterval = panelOpen ? 30 : 120;
    if ((curFrame - lastSquadRefreshFrame) < pollInterval) {
      // Incrementally warm up table discovery (1 tiny stage every 4 frames once in-world)
      // so the catalog is ALREADY ready before the user first presses Ins (zero open freeze!).
      static int lastDiscoveryStepFrame = -100;
      if (HasPendingTableDiscovery() && !RuntimeControls::nativeSceneLoading &&
          (curFrame - lastDiscoveryStepFrame) >= 4 &&
          (!FullResourceReload::liveParts.empty() || !FullResourceReload::liveUIModels.empty())) {
        lastDiscoveryStepFrame = curFrame;
        DiscoverTableOperators();
      }
      return;
    }
    // Fast entity-pointer probe (4 cheap SquadManager reads, zero GetComponentsInChildren<SMR> scan!)
    // Skip rebuilding cachedSquad when squad slots didn't change, while STILL refreshing visibility!
    if (!cachedSquad.empty() && api.getMemberBySlot) {
      try {
        void* squadMgr = GetSquadManager();
        if (squadMgr) {
          std::array<void*, 4> curEntities{nullptr, nullptr, nullptr, nullptr};
          for (int slotIdx = 0; slotIdx < 4; ++slotIdx) {
            void* args[] = {&slotIdx};
            auto member = Call(api.getMemberBySlot, squadMgr, args);
            if (member) curEntities[slotIdx] = api.squadMemberEntity ? ReadFieldPtr(member, api.squadMemberEntity) : member;
          }
          if (curEntities == lastSquadEntities) {
            skipSquadRescan = true;
            for (auto& sq : cachedSquad) {
              auto r = sq.root.Get();
              sq.visible = Alive(r) && IsGameObjectActive(r);
            }
          }
        }
      } catch (...) {}
    }
  }
  lastSquadRefreshFrame = curFrame;
  lastSquadOwnerRev = curOwnerRev;
  lastSquadMaterialCloneRev = curMatCloneRev;
  lastSquadStoryRev = curStoryRev;
  lastSquadWorldNpcRev = curWorldNpcRev;
  lastSquadGraphRev = RuntimeControls::revision;

  std::vector<std::pair<int, std::string>> prevSquadSig;
  prevSquadSig.reserve(cachedSquad.size());
  for (const auto& sq : cachedSquad) prevSquadSig.emplace_back(sq.slotIndex, sq.code);
  const size_t prevDiscoveredCount = discoveredGamePrefabs.size();

  if (!skipSquadRescan) {
  lastSquadEntities = {nullptr, nullptr, nullptr, nullptr};
  cachedSquad.clear();
  std::set<void*> seenRoots;
  // Never treat our own spawned (or retiring) stage stand-ins (primary or mirrored) as native squad members.
  for (const auto& [k, primary] : slots) {
    ForEachSlotInstanceConst(primary, [&](const SlotInstance& inst) {
      if (inst.isSpawned) {
        if (auto r = inst.root.Get()) seenRoots.insert(r);
      }
    });
  }
  for (const auto& [ptr, ref] : retiredSpawnedRoots) {
    if (ref.Get() == ptr) seenRoots.insert(ptr);
  }

  auto isGameObjectActive = [](void* go) noexcept -> bool {
    return RuntimeShapes::ActiveInHierarchy(go);
  };

  auto appendEntity = [&](void* entity, int slotIdx) {
    if (!entity || !FullResourceReload::api.modelCom || !FullResourceReload::api.getModel) return;
    if (FullResourceReload::api.released && Scalar<unsigned char>(FullResourceReload::api.released, entity)) return;
    auto modelCom = Call(FullResourceReload::api.modelCom, entity);
    if (!modelCom) return;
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
      if (animCom) animator = Call(FullResourceReload::api.animationAnimator, animCom);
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

  // Path 1: Query SquadManager.GetMemberBySlot(0..3) when GamePlayer/GameWorld is active in-world.
  if (api.getMemberBySlot) {
    try {
      void* squadMgr = GetSquadManager();
      if (squadMgr) {
        for (int slotIdx = 0; slotIdx < 4; ++slotIdx) {
          void* args[] = {&slotIdx};
          auto member = Call(api.getMemberBySlot, squadMgr, args);
          if (!member) continue;
          void* entity = api.squadMemberEntity ? ReadFieldPtr(member, api.squadMemberEntity) : member;
          lastSquadEntities[slotIdx] = entity;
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
    const auto& fc = EnsureFrameCamera();
    const bool hasCam = fc.hasPos;
    const auto& camPos = fc.pos;
    const auto& camFwd = fc.fwd;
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
            std::array<float, 3> pos{};
            if (UnityApi::trWorldPosGetIcall) {
              ::Vector3 v{};
              UnityApi::trWorldPosGetIcall(tr, &v);
              pos = {v.x, v.y, v.z};
            } else {
              pos = RuntimeBones::ReadWorldPos(tr, api.getPos);
            }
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
  }  // end if (!skipSquadRescan)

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
            if (!discoveredGamePrefabs.empty()) {
              for (const auto& pool : pkg.program->actorPools) {
                for (const auto& src : pool.prefer) {
                  if (src.rfind("game:", 0) == 0)
                    ProbeAndRegisterCharacterStem(src.substr(5));
                }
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

  // Idle fast-path: when panel is closed and no stage slots/sessions exist,
  // defer CollectLiveSceneActors scoring until the panel opens or a stage session starts.
  static bool visibleSceneStale = false;
  if (!panelOpen && slots.empty() && !RuntimeControls::stageEngine.HasAnyStageSessions()) {
    if (revChanged || squadListChanged || prevDiscoveredCount != discoveredGamePrefabs.size()) {
      visibleSceneStale = true;
      ++choicesRevision;
    }
    return;
  }
  if (skipSquadRescan && !panelJustOpened && !visibleSceneStale && !revChanged && !squadListChanged &&
      prevDiscoveredCount == discoveredGamePrefabs.size() && slots.empty()) {
    return;
  }
  visibleSceneStale = false;

  std::set<std::string> nextVisibleStems;
  std::set<std::string> nextVisibleShorts;
  std::vector<std::string> nextVisibleOrdered;
  {
    std::vector<LiveSceneActor> sceneActors;
    CollectLiveSceneActors(sceneActors, {}, true);
    std::set<std::string> seenShort;
    for (const auto& a : sceneActors) {
      if (!a.visible || a.shortCode.empty()) continue;
      if (!a.stem.empty()) {
        nextVisibleStems.insert(a.stem);
        const auto stripped = StripNpcPrefix(a.stem);
        if (!stripped.empty()) nextVisibleShorts.insert(stripped);
      }
      nextVisibleShorts.insert(a.shortCode);
      if (seenShort.insert(a.shortCode).second)
        nextVisibleOrdered.push_back("game:" + (!a.stem.empty() ? a.stem : a.shortCode));
    }
  }
  const bool visibleSceneChanged = (nextVisibleShorts != visibleSceneShortCodes) ||
                                   (nextVisibleStems != visibleSceneStems);
  if (visibleSceneChanged) {
    visibleSceneStems = std::move(nextVisibleStems);
    visibleSceneShortCodes = std::move(nextVisibleShorts);
    visibleSceneOrdered = std::move(nextVisibleOrdered);
    std::string summary;
    for (size_t i = 0; i < visibleSceneOrdered.size() && i < 24; ++i) {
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

} } // namespace Entry::RuntimeStage

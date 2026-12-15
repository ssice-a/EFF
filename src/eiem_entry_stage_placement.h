#pragma once
namespace Entry { namespace RuntimeStage {
// Sub-header of eiem_entry_stage.h (included inside namespace RuntimeStage): anchors & placement pinning.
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

// Keep DisplayPose root locked at localPosition=(0,0,0) under animRoot (zero position lag),
// while canceling any World pitch/roll tilt on animRoot so lead and spawned companions/props
// share the exact same upright HorizontalYawQuat frame (UI actors keep full 3D identity).
void WriteLeadDisplayIdentityOrUpright(const SlotInstance& inst, void* placementTr) {
  const float zeroPos[3]{0.f, 0.f, 0.f};
  std::array<float, 4> localRot{0.f, 0.f, 0.f, 1.f};
  if (!inst.isUiActor && api.getRot && Alive(inst.ownAnimRoot.Get())) {
    const auto animRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(inst.ownAnimRoot.Get(), api.getRot));
    const auto uprightRot = HorizontalYawQuat(animRot);
    const float dot = std::abs(animRot[0] * uprightRot[0] + animRot[1] * uprightRot[1] +
                               animRot[2] * uprightRot[2] + animRot[3] * uprightRot[3]);
    if (dot < 0.99999f) {
      localRot = EiemContactIk::QuatNormalize(EiemContactIk::QuatMul(EiemContactIk::QuatConj(animRot), uprightRot));
    }
  }
  RuntimeBones::WriteLocalPosRot(placementTr, zeroPos, localRot.data());
}

bool ResolveSessionOrigin(const Package& p, const EiemControlProgram::Program::Stage& stage,
                          const EiemAnim::AnimSession& session, const std::string& activeTimelineId,
                          int sideBySideOrdinal, bool hasRefOrigin, EiemAnim::AnimSessionId refSessionId,
                          void* refFollowTr, const std::array<float, 3>& refPos,
                          const std::array<float, 4>& refRot,
                          std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                          void*& outFollowTr, std::array<float, 3>& outGroupLocalOffset) noexcept {
  outPos = {0.f, 0.f, 0.f};
  outRot = {0.f, 0.f, 0.f, 1.f};
  outFollowTr = nullptr;
  outGroupLocalOffset = {0.f, 0.f, 0.f};
  if (!api.getPos || !api.getRot || !FullResourceReload::api.goTransform || !session.stage) return false;

  const EiemAnim::AnimSessionId sid = session.id;
  auto& anchorState = stageAnchors[sid];
  anchorState.packageId = p.id;
  const bool isReplaceMode = (session.stage->mode == EiemAnim::StageMode::Replace);
  const bool followLive = RuntimeControls::FollowMainActorForSession(session);

  SlotInstance* activeLeadInst = nullptr;
  if (!stage.slots.empty()) {
    if (auto mainIt = slots.find({sid, stage.slots.front()}); mainIt != slots.end())
      activeLeadInst = PickActiveLeadInstance(mainIt->second);
  }
  const bool leadIsLiveUi = activeLeadInst && activeLeadInst->isUiActor;
  const bool wantLatched = !followLive && (stage.anchor == "latched" || !isReplaceMode);
  bool uiLatchStillAlive = false;
  if (anchorState.isUiOnly && !isReplaceMode) {
    if (auto ar = anchorState.anchorRoot.Get(); Alive(ar)) {
      auto regIt = actorRegistry.find(ar);
      uiLatchStillAlive = (regIt != actorRegistry.end()) ? IsActorVisible(regIt->second) : IsGameObjectActive(ar);
    }
  }
  if (wantLatched && anchorState.latched && !leadIsLiveUi &&
      (!anchorState.isUiOnly || uiLatchStillAlive)) {
    anchorState.timelineId = activeTimelineId;
    anchorState.packageId = p.id;
    outPos = anchorState.pos;
    outRot = anchorState.rot;
    return true;
  }

  std::set<void*> ownClones;
  for (const auto& [k, primary] : slots) {
    ForEachSlotInstanceConst(primary, [&](const SlotInstance& inst) {
      if (inst.isSpawned) {
        if (auto r = inst.root.Get()) ownClones.insert(r);
      }
    });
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
    if (auto it = slots.find({sid, stage.anchor}); it != slots.end()) {
      if (auto* picked = PickActiveLeadInstance(it->second)) {
        targetRoot = picked->root.Get();
        targetTr = ResolveLiveAnchorTransform(targetRoot, picked->animator.Get());
        anchorIsUiOnly = picked->isUiActor;
        chosenPath = "slot:" + stage.anchor;
      }
    }
  }

  // Priority 0: Anchor directly at this session's own active live lead instance (World or UI).
  if (!Alive(targetTr) && !stage.slots.empty()) {
    const auto& mainSlotId = stage.slots.front();
    auto mainIt = slots.find({sid, mainSlotId});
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

  // In Replace Mode (when missing_lead != Spawn), NEVER fall back to a random character or side-by-side slot.
  if (isReplaceMode && !Alive(targetTr) &&
      stage.EffectiveMissingLead(isReplaceMode) != EiemControlProgram::Program::Stage::MissingLead::Spawn)
    return false;

  // Priority 1 (additional Free-Mode session on the same stage): place side-by-side along refRot's local X axis.
  if (!Alive(targetTr) && sideBySideOrdinal > 0 && hasRefOrigin) {
    const bool firstLatch = !anchorState.latched || anchorState.timelineId != activeTimelineId;
    float minX = 0.f, maxX = 0.f;
    for (const auto& sId : stage.slots) {
      if (auto sIt = p.program->actorSlots.find(sId); sIt != p.program->actorSlots.end()) {
        minX = (std::min)(minX, sIt->second.offset[0]);
        maxX = (std::max)(maxX, sIt->second.offset[0]);
      }
    }
    const float minByCount = stage.slots.size() <= 1 ? 1.8f : (1.2f * float(stage.slots.size()));
    const float spacing = std::clamp((std::max)(minByCount, (maxX - minX) + 1.4f), 1.8f, 12.0f);
    const float sideSign = (sideBySideOrdinal % 2 == 1) ? 1.0f : -1.0f;
    const float sideDist = float((sideBySideOrdinal + 1) / 2) * spacing;
    outGroupLocalOffset = {sideSign * sideDist, 0.f, 0.f};
    outPos = EiemContactIk::Add(refPos, EiemContactIk::QuatRotate(refRot, outGroupLocalOffset));
    outRot = refRot;
    outFollowTr = followLive ? refFollowTr : nullptr;
    StageAnchorState nextAnchor{activeTimelineId, outPos, outRot, true};
    nextAnchor.packageId = p.id;
    if (refSessionId) {
      if (auto rIt = stageAnchors.find(refSessionId); rIt != stageAnchors.end()) {
        nextAnchor.isUiOnly = rIt->second.isUiOnly;
        nextAnchor.anchorRoot = rIt->second.anchorRoot;
        nextAnchor.anchorLayer = rIt->second.anchorLayer;
        nextAnchor.anchorRenderMask = rIt->second.anchorRenderMask;
        nextAnchor.anchorScale = rIt->second.anchorScale;
      }
    }
    anchorState = std::move(nextAnchor);
    if (firstLatch) {
      Log("[STAGE-ANCHOR-SESSION] session=%llu mode=side-by-side offset=%.2fm pos=(%.2f,%.2f,%.2f)",
          static_cast<unsigned long long>(sid.value), sideSign * sideDist, outPos[0], outPos[1], outPos[2]);
    }
    return true;
  }

  // Priority 2: Active characters (Overworld + UI showcase) nearest to Camera.main!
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

  // Priority 3: Camera-front ground fallback if no live actor transform is available (never off a hijacked VMD camera).
  if (!Alive(targetTr)) {
    if (RuntimeCamera::IsLeasingCamera()) return false;
    const bool firstLatch = !anchorState.latched || anchorState.timelineId != activeTimelineId;
    std::array<float, 3> cPos{}, cFwd{0.f, 0.f, 1.f}, cRight{1.f, 0.f, 0.f};
    if (!TryGetCameraTransform(cPos, cFwd, cRight)) return false;
    outPos = {cPos[0] + cFwd[0] * 3.0f, cPos[1] - 1.2f, cPos[2] + cFwd[2] * 3.0f};
    float snappedY = outPos[1];
    if (RuntimeStageGizmo::SampleGroundY(outPos[0], cPos[1] + 1.5f, outPos[2], CollectExcludedGroundTransforms(), snappedY))
      outPos[1] = snappedY;
    const float faceYaw = std::atan2(-cFwd[0], -cFwd[2]) * (180.f / 3.14159265358979323846f);
    outRot = EiemContactIk::YawQuat(faceYaw);
    anchorState = {activeTimelineId, outPos, outRot, true};
    anchorState.packageId = p.id;
    if (firstLatch) {
      Log("[STAGE-ANCHOR-SESSION] session=%llu mode=camera-front pos=(%.2f,%.2f,%.2f)",
          static_cast<unsigned long long>(sid.value), outPos[0], outPos[1], outPos[2]);
    }
    return true;
  }

  try {
    const bool firstLatch = !anchorState.latched || anchorState.timelineId != activeTimelineId ||
                            anchorState.isUiOnly != anchorIsUiOnly;
    outPos = RuntimeBones::ReadWorldPos(targetTr, api.getPos);
    outRot = anchorIsUiOnly
                 ? EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(targetTr, api.getRot))
                 : HorizontalYawQuat(RuntimeBones::ReadWorldRot(targetTr, api.getRot));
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
    anchorState.packageId = p.id;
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
      Log("[STAGE-ANCHOR] session=%llu path=%s pos=(%.2f,%.2f,%.2f) yaw=%.1f goYaw=%.1f sameTr=%d rootLocalYaw=%.1f follow=%d ui=%d layer=%d mask=0x%X scale=%.2f candidates=%zu hasCam=%d",
          static_cast<unsigned long long>(sid.value), chosenPath.c_str(), outPos[0], outPos[1], outPos[2],
          yawDeg, goYawDeg, int(sameAsGo), rootBoneYawDeg, int(followLive), int(anchorIsUiOnly),
          anchorLayer, anchorRenderMask, anchorScale[0], candidateCount, int(hasCam));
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
    for (const auto& [sid, fa] : followingStageAnchors) {
      auto targetTr = fa.targetTransform.Get();
      if (!Alive(targetTr)) continue;
      try {
        const auto livePos = RuntimeBones::ReadWorldPos(targetTr, api.getPos);
        const auto liveRot = HorizontalYawQuat(RuntimeBones::ReadWorldRot(targetTr, api.getRot));
        const auto effPos = EiemContactIk::Add(livePos, EiemContactIk::QuatRotate(liveRot, fa.groupLocalOffset));
        const auto effRot = EiemContactIk::QuatMul(liveRot, EiemContactIk::YawQuat(fa.manualYaw));
        auto& baseA = stageAnchors[sid];
        baseA.timelineId = fa.timelineId;
        baseA.packageId = fa.packageId;
        baseA.pos = livePos;
        baseA.rot = liveRot;
        baseA.latched = true;
        auto& effA = stageEffectiveAnchors[sid];
        effA.timelineId = fa.timelineId;
        effA.packageId = fa.packageId;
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
          // Lead / UI / Mirror DisplayPose root is a direct child of its own animRoot: keeping
          // localPosition at zero gives 1:1 zero-lag tracking while keeping World rotation upright.
          WriteLeadDisplayIdentityOrUpright(inst, placementTr);
          return;
        }
        if (inst.unityParented && Alive(inst.unityParentTr.Get())) {
          // Child slot is mounted directly onto its parent's Transform / bone via Transform.SetParent:
          // Unity propagates the parent's motion natively with 0-frame lag and zero per-frame writes.
          return;
        }
        if (inst.isParentAttached && api.getPos && api.getRot && Alive(inst.parentBoneTr.Get())) {
          auto pbTr = inst.parentBoneTr.Get();
          const auto pbPos = RuntimeBones::ReadWorldPos(pbTr, api.getPos);
          const auto pbRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(pbTr, api.getRot));
          const auto baseRot = EiemContactIk::QuatMul(pbRot, inst.parentBoneInvRestRot);
          const std::array<float, 3> scaledOff{
              inst.parentLocalOffset[0] * inst.lastWorldScale[0],
              inst.parentLocalOffset[1] * inst.lastWorldScale[1],
              inst.parentLocalOffset[2] * inst.lastWorldScale[2]};
          const auto worldPos = EiemContactIk::Add(pbPos, EiemContactIk::QuatRotate(baseRot, scaledOff));
          const auto worldRot = EiemContactIk::QuatMul(baseRot, EiemContactIk::YawQuat(inst.parentLocalYaw));
          inst.lastWorldPos = worldPos;
          inst.lastWorldRot = worldRot;
          RuntimeBones::WriteWorldPosRot(placementTr, worldPos, worldRot, api.setPos, api.setRot);
          return;
        }
        if (inst.followingTarget && api.getPos && api.getRot && Alive(inst.followTargetTransform.Get())) {
          auto targetTr = inst.followTargetTransform.Get();
          const auto livePos = RuntimeBones::ReadWorldPos(targetTr, api.getPos);
          const auto liveRot = inst.followIsUi
                                   ? EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(targetTr, api.getRot))
                                   : HorizontalYawQuat(RuntimeBones::ReadWorldRot(targetTr, api.getRot));
          const std::array<float, 3> scaledOff{
              inst.lastTotalOffset[0] * inst.lastWorldScale[0],
              inst.lastTotalOffset[1] * inst.lastWorldScale[1],
              inst.lastTotalOffset[2] * inst.lastWorldScale[2]};
          const auto worldPos = EiemContactIk::Add(livePos, EiemContactIk::QuatRotate(liveRot, scaledOff));
          const auto worldRot = EiemContactIk::QuatMul(liveRot, EiemContactIk::YawQuat(inst.lastTotalYaw));
          RuntimeBones::WriteWorldPosRot(placementTr, worldPos, worldRot, api.setPos, api.setRot);
          return;
        }
        // Skip redundant Transform readbacks ONLY on stationary spawned stand-ins already verified
        // this frame by ApplyStagePosesAndContacts (never skip live DisplayPose lead actors!).
        if (inst.isSpawned && lastPosePinnedFrame == RuntimeShapes::lastFrame) return;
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
  if (settings.DetailedDiagnostics() && stagePerf.activeFrames >= 300) {
    size_t spawnedCnt = 0, totalChains = 0, totalBones = 0;
    for (const auto& [k, si] : slots) {
      if (si.isSpawned) ++spawnedCnt;
      totalChains += si.cloth.size();
      totalBones += si.spawnClothBones.size();
    }
    stagePerf.MaybeFlush(slots.size(), spawnedCnt, totalChains, totalBones);
  }
}

} } // namespace Entry::RuntimeStage

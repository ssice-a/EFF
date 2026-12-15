#pragma once
namespace Entry { namespace RuntimeStage {
// Sub-header of eiem_entry_stage.h (included inside namespace RuntimeStage):
// Session anchor transfer and 3D FreeMove/Gizmo interaction keyed by typed AnimSessionId.
bool TransferStageAnchor(EiemAnim::AnimSessionId oldSession,
                         EiemAnim::AnimSessionId newSession,
                         const std::string& newTlId) noexcept {
  if (!oldSession || !newSession) return false;
  bool moved = false;
  if (auto it = stageAnchors.find(oldSession); it != stageAnchors.end() && it->second.latched) {
    StageAnchorState copied = it->second;
    copied.timelineId = newTlId;
    stageAnchors[newSession] = std::move(copied);
    moved = true;
  }
  if (auto it = stageEffectiveAnchors.find(oldSession); it != stageEffectiveAnchors.end() && it->second.latched) {
    StageAnchorState copied = it->second;
    copied.timelineId = newTlId;
    stageEffectiveAnchors[newSession] = std::move(copied);
    moved = true;
  }
  return moved;
}

void UpdateFreeMove(double elapsed, bool focused) noexcept {
  auto& eng = RuntimeControls::stageEngine;
  if (!eng.global.gizmoTarget || Blocked() || IsInLoadingOrTransition() || HasActiveUIModel()) {
    RuntimeStageGizmo::Hide();
    freeMoveDirtySave = false;
    return;
  }
  const EiemAnim::AnimSessionId targetId = *eng.global.gizmoTarget;
  auto* session = eng.FindSession(targetId);
  if (!session || !session->stage) {
    RuntimeStageGizmo::Hide();
    eng.global.gizmoTarget.reset();
    freeMovePublishCooldown = 0;
    RuntimeControls::PublishPanel();
    return;
  }
  const bool trackPerf = settings.DetailedDiagnostics();
  const uint64_t gizmoPerfStart = trackPerf ? StagePerfTracker::Now() : 0;
  if (trackPerf) stagePerf.BeginFrame(RuntimeShapes::lastFrame);
  struct GizmoPerfGuard {
    uint64_t start;
    ~GizmoPerfGuard() { if (start) stagePerf.Add(stagePerf.gizmoTicks, start); }
  } gizmoPerfGuard{gizmoPerfStart};

  const bool isPendingPlacement = session->stage->pendingPlacement;
  auto effIt = stageEffectiveAnchors.find(targetId);
  auto baseIt = stageAnchors.find(targetId);
  if (effIt == stageEffectiveAnchors.end() || !effIt->second.latched ||
      baseIt == stageAnchors.end() || !baseIt->second.latched) {
    RuntimeStageGizmo::Hide();
    if (isPendingPlacement) return;  // Wait for newly created session's anchor to latch on first active frame.
    eng.global.gizmoTarget.reset();
    freeMovePublishCooldown = 0;
    RuntimeControls::PublishPanel();
    return;
  }

  const bool allowTransform = RuntimeControls::StageAllowTransform(*session);
  if (!allowTransform) {
    RuntimeStageGizmo::Hide();
    if (isPendingPlacement) RuntimeControls::ConfirmStagePlacement(targetId);
    eng.global.gizmoTarget.reset();
    freeMovePublishCooldown = 0;
    freeMoveDirtySave = false;
    RuntimeControls::PublishPanel();
    return;
  }
  const std::string& pkgId = session->package;
  const std::string& baseStageId = session->stage->stageId;
  bool allowGizmo = true;
  bool allowAxes3d = true;
  bool groundSnap = true;
  float ringRadius = 0.92f;
  std::vector<std::array<float, 3>> groupActorPositions;
  if (auto oIt = RuntimeControls::controlOwners.find(pkgId);
      oIt != RuntimeControls::controlOwners.end() && oIt->second && oIt->second->program) {
    const auto& p = *oIt->second;
    if (auto stIt = p.program->stages.find(baseStageId); stIt != p.program->stages.end()) {
      allowGizmo = stIt->second.gizmo;
      allowAxes3d = stIt->second.gizmoAxes;
      groundSnap = stIt->second.groundSnap;
      float maxOff = 0.f;
      for (const auto& sId : stIt->second.slots) {
        if (auto slDef = p.program->actorSlots.find(sId); slDef != p.program->actorSlots.end()) {
          const float r = std::hypot(slDef->second.offset[0], slDef->second.offset[2]);
          if (r > maxOff) maxOff = r;
        }
        if (auto slInst = slots.find({targetId, sId});
            slInst != slots.end() && slInst->second.active && slInst->second.hasWorldPlacement) {
          groupActorPositions.push_back(slInst->second.lastWorldPos);
        }
      }
      ringRadius = std::clamp(maxOff + 0.72f, 0.90f, 5.0f);
    }
  }

  const bool lmbActive = focused && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
  std::vector<void*> excludedTrs;
  bool excludedCollected = false;
  auto ensureExcludedTrs = [&]() -> const std::vector<void*>& {
    if (!excludedCollected) {
      excludedTrs = CollectExcludedGroundTransforms();
      excludedCollected = true;
    }
    return excludedTrs;
  };
  if (groundSnap && (RuntimeStageGizmo::IsDragging() || (lmbActive && RuntimeStageGizmo::IsHovering())))
    ensureExcludedTrs();
  const bool followLive = RuntimeControls::FollowMainActorForSession(*session);
  auto& tf = session->stage->transform;
  const bool isReplace = (session->stage->mode == EiemAnim::StageMode::Replace);
  bool changed = false;

  if (allowGizmo) {
    bool requestExit = false;
    changed |= RuntimeStageGizmo::UpdateInteraction(
        targetId, baseIt->second.pos, baseIt->second.rot,
        effIt->second.pos, effIt->second.rot,
        ringRadius, followLive, groundSnap, focused,
        groupActorPositions, excludedTrs, tf, requestExit,
        allowAxes3d, isPendingPlacement);
    if (requestExit) {
      if (isPendingPlacement) {
        RuntimeControls::ConfirmStagePlacement(targetId);
      } else {
        eng.global.gizmoTarget.reset();
        if (isReplace) {
          if (tf.IsZero()) eng.draft.defaultTransforms.erase({pkgId, baseStageId});
          else eng.draft.defaultTransforms[{pkgId, baseStageId}] = tf;
          RuntimeControls::CaptureStage(pkgId);
        }
      }
      freeMovePublishCooldown = 0;
      freeMoveDirtySave = false;
      RuntimeControls::PublishPanel();
      return;
    }
  } else {
    RuntimeStageGizmo::Hide();
  }

  if (!focused || RuntimeControls::panel.editingText.load(std::memory_order_relaxed)) return;
  const float dt = float(std::clamp(elapsed, 0.0, 0.1));
  if (dt <= 0.f) return;

  float fwdInput = 0.f, rightInput = 0.f, upInput = 0.f, yawInput = 0.f;
  if (EiemShortcutInput::Down(VK_UP) || EiemShortcutInput::Down('I')) fwdInput += 1.f;
  if (EiemShortcutInput::Down(VK_DOWN) || EiemShortcutInput::Down('K')) fwdInput -= 1.f;
  if (EiemShortcutInput::Down(VK_RIGHT) || EiemShortcutInput::Down('L')) rightInput += 1.f;
  if (EiemShortcutInput::Down(VK_LEFT) || EiemShortcutInput::Down('J')) rightInput -= 1.f;
  if (EiemShortcutInput::Down(VK_ADD)) upInput += 1.f;
  if (EiemShortcutInput::Down(VK_SUBTRACT)) upInput -= 1.f;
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
    if (groundSnap && upInput == 0.f && (fwdInput != 0.f || rightInput != 0.f)) {
      const auto worldOff = followLive
                                ? EiemContactIk::QuatRotate(baseIt->second.rot, {tf.dx, 0.f, tf.dz})
                                : std::array<float, 3>{tf.dx, 0.f, tf.dz};
      const float wx = baseIt->second.pos[0] + worldOff[0];
      const float wz = baseIt->second.pos[2] + worldOff[2];
      const float refY = baseIt->second.pos[1] + tf.dy;
      float snappedY = refY;
      if (RuntimeStageGizmo::SampleGroundY(wx, refY, wz, ensureExcludedTrs(), snappedY)) {
        tf.dy = std::clamp(snappedY - baseIt->second.pos[1], -10.f, 20.f);
      }
    }
    changed = true;
  }

  if (changed) {
    const std::array<float, 3> manualDelta{tf.dx, tf.dy, tf.dz};
    const std::array<float, 3> nextPos =
        followLive ? EiemContactIk::Add(baseIt->second.pos, EiemContactIk::QuatRotate(baseIt->second.rot, manualDelta))
                   : EiemContactIk::Add(baseIt->second.pos, manualDelta);
    const std::array<float, 4> nextRot = EiemContactIk::QuatMul(baseIt->second.rot, EiemContactIk::YawQuat(tf.yawDeg));
    effIt->second.pos = nextPos;
    effIt->second.rot = nextRot;
    if (followLive) {
      if (auto faIt = followingStageAnchors.find(targetId); faIt != followingStageAnchors.end()) {
        faIt->second.groupLocalOffset = manualDelta;
        faIt->second.manualYaw = tf.yawDeg;
      }
    }
    if (auto oIt = RuntimeControls::controlOwners.find(pkgId);
        oIt != RuntimeControls::controlOwners.end() && oIt->second && oIt->second->program) {
      if (auto stIt = oIt->second->program->stages.find(baseStageId); stIt != oIt->second->program->stages.end()) {
        for (const auto& sId : stIt->second.slots) {
          auto slIt = slots.find({targetId, sId});
          if (slIt == slots.end() || !slIt->second.active) continue;
          const std::array<float, 3> sOff = slIt->second.resolvedSlotOffset;
          const float sYaw = slIt->second.resolvedSlotYaw;
          slIt->second.lastWorldPos = EiemContactIk::Add(nextPos, EiemContactIk::QuatRotate(nextRot, sOff));
          slIt->second.lastWorldRot = EiemContactIk::QuatMul(nextRot, EiemContactIk::YawQuat(sYaw));
          if (followLive) {
            slIt->second.lastTotalOffset = EiemContactIk::Add(
                manualDelta, EiemContactIk::QuatRotate(EiemContactIk::YawQuat(tf.yawDeg), sOff));
            slIt->second.lastTotalYaw = tf.yawDeg + sYaw;
          }
        }
        lastPosePinnedFrame = -1;
        PinStagePlacement();
      }
    }
    freeMoveDirtySave = true;
    if (freeMovePublishCooldown <= 0) {
      RuntimeControls::PublishPanel();
      freeMovePublishCooldown = 15;
    } else {
      --freeMovePublishCooldown;
    }
  } else if (!RuntimeStageGizmo::IsDragging() && (freeMoveDirtySave || freeMovePublishCooldown > 0)) {
    freeMovePublishCooldown = 0;
    if (freeMoveDirtySave) {
      freeMoveDirtySave = false;
      if (isReplace) {
        if (tf.IsZero()) eng.draft.defaultTransforms.erase({pkgId, baseStageId});
        else eng.draft.defaultTransforms[{pkgId, baseStageId}] = tf;
        RuntimeControls::CaptureStage(pkgId);
      }
    }
    RuntimeControls::PublishPanel();
  }
}
} } // namespace Entry::RuntimeStage

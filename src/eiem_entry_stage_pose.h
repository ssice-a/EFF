#pragma once
namespace Entry { namespace RuntimeStage {
// Sub-header of eiem_entry_stage.h (included inside namespace RuntimeStage): stage pose sampling & Contact IK.
#ifndef EIEM_STAGE_SURFACE_ROOT_DEFINED
void ApplyStagePosesAndContacts(int frame = 0) noexcept {
#else
void ApplyStagePosesAndContacts(int frame) noexcept {
#endif
  static bool emptyOverlaysPruned = false;
  auto& eng = RuntimeControls::stageEngine;
  if (!RuntimeShapes::Main() || !RuntimeControls::controlGraph || BaseBlocked() ||
      IsInLoadingOrTransition() || slots.empty()) {
    followingStageAnchors.clear();
    if (slots.empty() && RuntimeControls::controlGraph && !emptyOverlaysPruned) {
      emptyOverlaysPruned = true;
      for (const auto& p : *RuntimeControls::controlGraph) {
        if (auto pIt = RuntimeControls::animations.find(p.id); pIt != RuntimeControls::animations.end())
          pIt->second.PruneOverlayLeases({});
      }
    }
    return;
  }
  emptyOverlaysPruned = false;
  if (!api.getPos || !api.setPos || !api.getRot || !api.setRot || !api.setLocalRot) return;
  if (!RuntimeBones::methods.parent) { try { RuntimeBones::BindMethods(); } catch (...) {} }
  const uint64_t perfStart = StagePerfTracker::Now();
  stagePerf.BeginFrame(frame);
  const bool storyActive = RuntimeControls::ProtectNativeAnimation();
  std::set<EiemAnim::AnimSessionId> seenFollowSessions;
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

  // Group active Stage sessions by (package, stageId) so 100+ inactive dance mods cost 0/frame,
  // and multiple sessions on the same stage can share a side-by-side Free-Mode reference origin.
  std::map<std::string, std::map<std::string, std::vector<const EiemAnim::AnimSession*>>> sessionsByPkgStage;
  for (const auto& [sid, session] : eng.sessions) {
    if (session.kind != EiemAnim::SessionKind::StageGroup || !session.stage) continue;
    sessionsByPkgStage[session.package][session.stage->stageId].push_back(&session);
  }
  for (auto& [pkgId, player] : RuntimeControls::animations) {
    if (!sessionsByPkgStage.count(pkgId)) {
      player.PruneOverlayLeases({});
    }
  }

  // Hoist live world scene weather (CustomPerDrawData) sampling ONCE per frame outside all
  // sessions so 9+ concurrent stage groups share 1 read instead of 9x O(Slots) RootContains storms,
  // and weatherSrcRoot never ping-pongs across groups with different anchor roots!
  std::array<uint32_t, 4> worldNativePerDraw{0u, 0u, 0u, 0u};
  bool hasWorldNativePerDraw = false;
  auto isActiveWeatherRenderer = [&](void* r, void* cachedGo, void*& outGo) noexcept -> bool {
    if (!Alive(r) || !RuntimeShapes::RendererKind(r) || !RuntimeShapes::ActualEnabled(r)) return false;
    void* rgo = Alive(cachedGo) ? cachedGo : nullptr;
    if (!rgo && FullResourceReload::api.componentGo) {
      try { rgo = Call(FullResourceReload::api.componentGo, r); } catch (...) {}
    }
    if (rgo && !IsGameObjectActive(rgo)) return false;
    outGo = rgo;
    return true;
  };
  auto trySampleWeatherRoot = [&](void* candRoot, bool allowUi, bool updateGlobalCache,
                                  std::array<uint32_t, 4>& outPerDraw) noexcept -> bool {
    if (!Alive(candRoot) || IsSpawnedOrRetiredRoot(candRoot) || !IsGameObjectActive(candRoot)) return false;
    if (!allowUi && FullResourceReload::liveUIModels.count(candRoot)) return false;
    void* srcRen = nullptr;
    void* srcGo = nullptr;
    if (updateGlobalCache && weatherSrcRoot.Get() == candRoot) {
      void* cr = weatherSrcRenderer.Get();
      if (isActiveWeatherRenderer(cr, weatherSrcRendererGo.Get(), srcGo)) {
        srcRen = cr;
      }
    }
    if (!srcRen) {
      try {
        for (const auto& compRef : FullResourceReload::Components(candRoot)) {
          void* r = compRef.Get();
          void* rgo = nullptr;
          if (isActiveWeatherRenderer(r, nullptr, rgo) &&
              RuntimeCharacterSurface::IsWeatherSurfaceRenderer(r)) {
            srcRen = r;
            srcGo = rgo;
            break;
          }
        }
      } catch (...) {}
      if (srcRen && updateGlobalCache) {
        if (weatherSrcRoot.Get() != candRoot) weatherSrcRoot = Ref::Make(candRoot, true);
        if (weatherSrcRenderer.Get() != srcRen) weatherSrcRenderer = Ref::Make(srcRen, true);
        if (weatherSrcRendererGo.Get() != srcGo) weatherSrcRendererGo = srcGo ? Ref::Make(srcGo, true) : Ref{};
      }
    }
    return srcRen && RuntimeCharacterSurface::ReadNativePerDraw(srcRen, outPerDraw);
  };
  if (!sessionsByPkgStage.empty()) {
    if (auto wr = weatherSrcRoot.Get(); trySampleWeatherRoot(wr, false, true, worldNativePerDraw)) {
      hasWorldNativePerDraw = true;
    }
    if (!hasWorldNativePerDraw) {
      for (const auto& sq : cachedSquad) {
        if (sq.visible && trySampleWeatherRoot(sq.root.Get(), false, true, worldNativePerDraw)) {
          hasWorldNativePerDraw = true;
          break;
        }
      }
    }
    if (!hasWorldNativePerDraw) {
      for (const auto& sq : cachedSquad) {
        if (!sq.visible && trySampleWeatherRoot(sq.root.Get(), false, true, worldNativePerDraw)) {
          hasWorldNativePerDraw = true;
          break;
        }
      }
    }
    if (!hasWorldNativePerDraw) {
      for (const auto& [rPtr, entry] : actorRegistry) {
        if (entry.domain == ActorDomain::World &&
            trySampleWeatherRoot(entry.root.Get(), false, true, worldNativePerDraw)) {
          hasWorldNativePerDraw = true;
          break;
        }
      }
    }
    if (!hasWorldNativePerDraw) {
      for (const auto& [hPtr, hm] : FullResourceReload::liveHelperModels) {
        if (trySampleWeatherRoot(hm.root.Get(), false, true, worldNativePerDraw)) {
          hasWorldNativePerDraw = true;
          break;
        }
      }
    }
  }

  for (auto& [pkgId, stageMap] : sessionsByPkgStage) {
    auto oIt = RuntimeControls::controlOwners.find(pkgId);
    if (oIt == RuntimeControls::controlOwners.end() || !oIt->second || !oIt->second->program) continue;
    const auto& p = *oIt->second;
    auto playerIt = RuntimeControls::animations.find(pkgId);
    if (playerIt == RuntimeControls::animations.end()) continue;
    auto& player = playerIt->second;
    const auto& effective = RuntimeControls::EffectiveValues(p.id);

    static thread_local std::set<std::string> usedOverlayClips;
    usedOverlayClips.clear();

    for (auto& [stageId, sessionList] : stageMap) {
      auto stIt = p.program->stages.find(stageId);
      if (stIt == p.program->stages.end() || stIt->second.global) continue;
      const auto& stage = stIt->second;

      std::sort(sessionList.begin(), sessionList.end(),
                [](const EiemAnim::AnimSession* a, const EiemAnim::AnimSession* b) {
                  const uint32_t da = a->stage ? a->stage->displayIndex : UINT32_MAX;
                  const uint32_t db = b->stage ? b->stage->displayIndex : UINT32_MAX;
                  if (da != db) return da < db;
                  return a->id < b->id;
                });

      bool hasRefOrigin = false;
      EiemAnim::AnimSessionId refSid{};
      void* refFollowTr = nullptr;
      std::array<float, 3> refPos{};
      std::array<float, 4> refRot{0.f, 0.f, 0.f, 1.f};

      for (size_t sListIdx = 0; sListIdx < sessionList.size(); ++sListIdx) {
        const auto& session = *sessionList[sListIdx];
        const EiemAnim::AnimSessionId sid = session.id;
        const bool isReplaceMode = (session.stage->mode == EiemAnim::StageMode::Replace);
        const bool primFollowLive = RuntimeControls::FollowMainActorForSession(session);
        if (storyActive &&
            stage.EffectiveInStory(isReplaceMode) == EiemControlProgram::Program::Stage::StoryPolicy::Yield)
          continue;
        if (session.stage->waitingForLead) continue;

        const std::string effTimelineId = eng.EffectiveTimelineId(session);
        if (effTimelineId.empty()) continue;
        auto tlDefIt = p.program->timelines.find(effTimelineId);
        if (tlDefIt == p.program->timelines.end()) continue;
        const auto& timelineDef = tlDefIt->second;
        const double tlTime = eng.EffectiveClock(session).time;

        // Retain overlay sample leases for all non-slot clips (camera/scalar tracks) belonging
        // to active stage sessions so PruneOverlayLeases never evicts camera or scalar curves!
        for (const auto& rawMember : timelineDef.clips) {
          const auto memberId = p.program->ResolvePlaybackId(rawMember, player.activeProfile);
          if (!memberId.empty() && p.shapeAnimations.count(memberId)) {
            usedOverlayClips.insert(memberId);
          }
        }

        const int sideBySideOrdinal =
            hasRefOrigin
                ? int(session.stage->displayIndex > 1 ? (session.stage->displayIndex - 1) : uint32_t(sListIdx))
                : 0;
        std::array<float, 3> primStagePos{};
        std::array<float, 4> primStageRot{0.f, 0.f, 0.f, 1.f};
        void* primFollowTr = nullptr;
        std::array<float, 3> primLocalOffset{0.f, 0.f, 0.f};
        if (!ResolveSessionOrigin(p, stage, session, effTimelineId, sideBySideOrdinal,
                                  hasRefOrigin, refSid, refFollowTr, refPos, refRot,
                                  primStagePos, primStageRot, primFollowTr, primLocalOffset)) {
          continue;
        }
        if (!hasRefOrigin) {
          hasRefOrigin = true;
          refSid = sid;
          refFollowTr = primFollowTr;
          refPos = primStagePos;
          refRot = primStageRot;
        }

        // Apply per-session manual Photo-Mode Move & Rotate transform when allowed by stage policy.
        const auto manualTf = stage.EffectiveAllowTransform(isReplaceMode)
                                  ? session.stage->transform
                                  : EiemAnim::StageGroupTransform{};
        const std::array<float, 3> manualDelta{manualTf.dx, manualTf.dy, manualTf.dz};
        if (primFollowLive) {
          primLocalOffset = EiemContactIk::Add(primLocalOffset, manualDelta);
          primStagePos = EiemContactIk::Add(primStagePos, EiemContactIk::QuatRotate(primStageRot, manualDelta));
        } else {
          primStagePos = EiemContactIk::Add(primStagePos, manualDelta);
        }
        primStageRot = EiemContactIk::QuatMul(primStageRot, EiemContactIk::YawQuat(manualTf.yawDeg));
        bool primIsUiOnly = false;
        Ref primAnchorRootRef;
        int primLayer = -1;
        uint32_t primRenderMask = 0;
        std::array<float, 3> primScale{1.f, 1.f, 1.f};
        if (auto aIt = stageAnchors.find(sid); aIt != stageAnchors.end()) {
          primIsUiOnly = aIt->second.isUiOnly;
          primAnchorRootRef = aIt->second.anchorRoot;
          primLayer = aIt->second.anchorLayer;
          primRenderMask = aIt->second.anchorRenderMask;
          primScale = aIt->second.anchorScale;
        }
        stageEffectiveAnchors[sid] = {
            effTimelineId, primStagePos, primStageRot, true, primIsUiOnly,
            primAnchorRootRef, primLayer, primRenderMask, primScale, p.id};
        if (primFollowLive && !primIsUiOnly && Alive(primFollowTr)) {
          seenFollowSessions.insert(sid);
          auto& fa = followingStageAnchors[sid];
          fa.timelineId = effTimelineId;
          if (fa.targetTransform.Get() != primFollowTr) fa.targetTransform = Ref::Make(primFollowTr, true);
          fa.groupLocalOffset = primLocalOffset;
          fa.manualYaw = manualTf.yawDeg;
          fa.packageId = p.id;
        }

        // Reuse the hoisted per-frame world CustomPerDrawData; fall back to this session's own
        // anchor root only for UI-only anchors or if world sampling had no candidate yet.
        std::array<uint32_t, 4> primNativePerDraw{0u, 0u, 0u, 0u};
        bool hasPrimNativePerDraw = false;
        if (!primIsUiOnly && hasWorldNativePerDraw) {
          primNativePerDraw = worldNativePerDraw;
          hasPrimNativePerDraw = true;
        } else if (auto ar = primAnchorRootRef.Get();
                   trySampleWeatherRoot(ar, primIsUiOnly, !primIsUiOnly, primNativePerDraw)) {
          hasPrimNativePerDraw = true;
          if (!primIsUiOnly) {
            worldNativePerDraw = primNativePerDraw;
            hasWorldNativePerDraw = true;
          }
        }

        // Execute placement, clip sampling, facial animation, parent mounting, visibility, and Contact IK
        // per ensemble: once for Primary (mirrorLeadKey == nullptr), and once per active Mirror Lead
        // (e.g. NPC Wulfa + Main Wulfa simultaneously in-scene each get their own complete companion/prop set!).
        auto runEnsemble = [&](void* mirrorLeadKey,
                               const std::array<float, 3>& stagePos, const std::array<float, 4>& stageRot,
                               void* groupFollowTr, bool groupFollowLive,
                               const std::array<float, 3>& groupLocalOffset,
                               bool anchorIsUiOnly, int anchorLayer, uint32_t anchorRenderMask,
                               const std::array<float, 3>& anchorScale,
                               const std::array<uint32_t, 4>& groupNativePerDraw, bool hasGroupNativePerDraw) {
        auto resolveSlot = [&](const std::string& slotId) noexcept -> SlotInstance* {
          auto it = slots.find({sid, slotId});
          if (it == slots.end()) return nullptr;
          if (!mirrorLeadKey) return &it->second;
          auto mit = it->second.mirrorInstances.find(mirrorLeadKey);
          return (mit != it->second.mirrorInstances.end()) ? mit->second.get() : nullptr;
        };

        // Build live multi-slot StageState only when StageRules or Contacts exist.
        static thread_local EiemStageCondition::StageState stageState;
        stageState.clear();
        if (!p.program->stageRules.empty() || !p.program->contacts.empty()) {
          for (const auto& slotId : stage.slots) {
            if (auto* si = resolveSlot(slotId)) {
              stageState[slotId] = {si->profile, si->metrics, si->active};
            }
          }
        }

        // 1. Apply root offsets/yaws + base bone tracks + StageRule local bone overlays per slot.
        for (const auto& slotId : stage.slots) {
          SlotInstance* slotInstPtr = resolveSlot(slotId);
          if (!slotInstPtr || !slotInstPtr->active) continue;
          auto slotDefIt = p.program->actorSlots.find(slotId);
          if (slotDefIt == p.program->actorSlots.end()) continue;
          const auto& slotDef = slotDefIt->second;

          [&](SlotInstance& inst) {
          if (!inst.active) return;
          inst.hasDynamicParentBone = false;
          inst.dynamicParentBone.clear();

          std::array<float, 3> totalOffset = slotDef.offset;
          std::array<float, 3> totalScale{1.f, 1.f, 1.f};
          float totalYaw = slotDef.yaw;
          struct ActiveOverlay {
            std::string clipId;
            EiemContactIk::BlendMode blend;
            float weight;
          };
          static thread_local std::vector<ActiveOverlay> overlays;
          overlays.clear();

          for (const auto& rule : p.program->stageRules) {
            if (rule.slot != slotId) continue;
            if (!rule.stages.empty() && !rule.stages.count(stageId)) continue;
            if (!rule.timelines.empty() && !rule.timelines.count(effTimelineId)) continue;
            if (rule.condition && !rule.condition->Evaluate(stageState)) continue;
            double w = 1.0;
            try { if (rule.weight) w = rule.weight->Evaluate(effective); } catch (...) { continue; }
            if (!std::isfinite(w) || w <= 1e-5) continue;
            const float wf = float(std::clamp(w, 0.0, 1.0));
            if (rule.hasOffset) {
              for (size_t i = 0; i < 3; ++i) totalOffset[i] += rule.offset[i] * wf;
            }
            if (rule.hasYaw) totalYaw += rule.yaw * wf;
            if (rule.hasScale) {
              for (size_t i = 0; i < 3; ++i) totalScale[i] *= (1.f + (rule.scale[i] - 1.f) * wf);
            }
            if (!rule.overlay.empty()) {
              const auto resolvedOverlay = p.program->ResolvePlaybackId(rule.overlay, inst.profile);
              if (!resolvedOverlay.empty() && p.shapeAnimations.count(resolvedOverlay)) {
                overlays.push_back({resolvedOverlay, rule.blend, wf});
                usedOverlayClips.insert(resolvedOverlay);
              }
            }
          }

          inst.resolvedSlotOffset = totalOffset;
          inst.resolvedSlotScale = totalScale;
          inst.resolvedSlotYaw = totalYaw;

          // Position actor display root (or spawned root) in this group's stage coordinates.
          void* placementTr = CachedPlacementTransform(inst);
          if (Alive(placementTr)) {
            if (inst.isSpawned && !inst.isParentAttached) {
              int effLayer = anchorLayer;
              uint32_t effMask = anchorRenderMask;
              if ((inst.appliedLayer < 0 || inst.appliedRenderingMask == 0) &&
                  (effLayer < 0 || effMask == 0) && !cachedSquad.empty()) {
                for (const auto& sq : cachedSquad) {
                  if (Alive(sq.root.Get())) {
                    std::array<float, 3> dummyScale{1.f, 1.f, 1.f};
                    ResolveActorRenderContext(sq.root.Get(), nullptr, effLayer, effMask, dummyScale);
                    if (effLayer >= 0) break;
                  }
                }
              }
              const std::array<float, 3> effScale{
                  anchorScale[0] * totalScale[0],
                  anchorScale[1] * totalScale[1],
                  anchorScale[2] * totalScale[2]};
              SyncSpawnedVisualContext(inst, effLayer, effMask, effScale,
                                       hasGroupNativePerDraw ? &groupNativePerDraw : nullptr);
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
            // Isolate World primary from UI mirror: a live World actor must NEVER inherit a
            // UI showcase mirror's world coordinates!
            const bool isBorrowedWorldUnderUiAnchor = !inst.isSpawned && !inst.isUiActor && anchorIsUiOnly;
            void* effectiveFollowTr = isBorrowedWorldUnderUiAnchor ? inst.ownAnimRoot.Get() : groupFollowTr;
            inst.followingTarget = (groupFollowLive || (isReplaceMode && (anchorIsUiOnly || isBorrowedWorldUnderUiAnchor))) &&
                                   Alive(effectiveFollowTr);
            inst.followIsUi = inst.isUiActor ? true : (!isBorrowedWorldUnderUiAnchor && anchorIsUiOnly);
            if (inst.followingTarget) {
              if (inst.followTargetTransform.Get() != effectiveFollowTr)
                inst.followTargetTransform = Ref::Make(effectiveFollowTr, true);
            } else {
              inst.followTargetTransform = {};
            }
            inst.hasWorldPlacement = true;
            bool hasActiveParentSlot = false;
            if (!slotDef.parentSlot.empty()) {
              SlotInstance* pPtr = resolveSlot(slotDef.parentSlot);
              hasActiveParentSlot = (pPtr != nullptr && pPtr->active);
            }
            const bool deferToUnityParent = hasActiveParentSlot && inst.isSpawned &&
                                            (api.setParent != nullptr || EffectDebug::SetParentMethod() != nullptr);
            if (!deferToUnityParent) {
              try {
                if (ShouldUseLeadLocalIdentity(inst)) {
                  WriteLeadDisplayIdentityOrUpright(inst, placementTr);
                  inst.hasAppliedWorldPose = false;
                } else {
                  bool needWrite = true;
                  if (inst.isSpawned) {
                    const bool sameTarget =
                        inst.hasAppliedWorldPose && inst.appliedWorldTr == placementTr &&
                        (std::abs(inst.appliedWorldPos[0] - worldPos[0]) +
                         std::abs(inst.appliedWorldPos[1] - worldPos[1]) +
                         std::abs(inst.appliedWorldPos[2] - worldPos[2])) < 1e-4f &&
                        std::abs(inst.appliedWorldRot[0] * worldRot[0] + inst.appliedWorldRot[1] * worldRot[1] +
                                 inst.appliedWorldRot[2] * worldRot[2] + inst.appliedWorldRot[3] * worldRot[3]) > 0.99999f;
                    // Stationary spawned stand-in: avoid 2 IL2CPP world-pose readbacks/frame!
                    // Re-verify actual Transform every 60 frames in case an external component moved it.
                    if (sameTarget && ((frame + int(sid.value)) % 60) != 0) {
                      needWrite = false;
                    } else if (api.getPos && api.getRot) {
                      const auto curP = RuntimeBones::ReadWorldPos(placementTr, api.getPos);
                      const auto curR = RuntimeBones::ReadWorldRot(placementTr, api.getRot);
                      const float dp = std::abs(curP[0] - worldPos[0]) +
                                       std::abs(curP[1] - worldPos[1]) +
                                       std::abs(curP[2] - worldPos[2]);
                      const float dot = std::abs(curR[0] * worldRot[0] + curR[1] * worldRot[1] +
                                                 curR[2] * worldRot[2] + curR[3] * worldRot[3]);
                      if (dp < 1e-4f && dot > 0.99999f) {
                        needWrite = false;
                        inst.hasAppliedWorldPose = true;
                        inst.appliedWorldPos = worldPos;
                        inst.appliedWorldRot = worldRot;
                        inst.appliedWorldTr = placementTr;
                      }
                    }
                  }
                  if (needWrite) {
                    RuntimeBones::WriteWorldPosRot(placementTr, worldPos, worldRot, api.setPos, api.setRot);
                    if (inst.isSpawned) {
                      inst.hasAppliedWorldPose = true;
                      inst.appliedWorldPos = worldPos;
                      inst.appliedWorldRot = worldRot;
                      inst.appliedWorldTr = placementTr;
                    }
                  }
                }
              } catch (...) {}
            }
          }

          // Resolve this instance's own body/face clip (automatically adapting Variant to its RigProfile!).
          std::string baseClipId;
          if (auto rawIt = timelineDef.slotClips.find(slotId); rawIt != timelineDef.slotClips.end()) {
            baseClipId = p.program->ResolvePlaybackId(rawIt->second, inst.profile);
          }
          if (baseClipId.empty()) {
            if (!inst.lastAppliedClipId.empty()) {
              inst.lastAppliedClipId.clear();
              inst.displaySolved.clear();
              if (inst.facePose.HasDirty()) inst.facePose.Restore(nullptr);
              try {
                RuntimeBones::BindMethods();
                for (const auto& [tr, restPose] : inst.restPosesByTransform) {
                  if (Alive(tr)) RuntimeBones::Write(tr, restPose);
                }
              } catch (...) {}
            }
            return;
          }
          auto clipIt = p.shapeAnimations.find(baseClipId);
          if (clipIt == p.shapeAnimations.end()) {
            if (!inst.lastAppliedClipId.empty()) {
              inst.lastAppliedClipId.clear();
              inst.displaySolved.clear();
              if (inst.facePose.HasDirty()) inst.facePose.Restore(nullptr);
              try {
                RuntimeBones::BindMethods();
                for (const auto& [tr, restPose] : inst.restPosesByTransform) {
                  if (Alive(tr)) RuntimeBones::Write(tr, restPose);
                }
              } catch (...) {}
            }
            return;
          }
          const auto& baseClip = clipIt->second;
          if (!baseClip.boneTracks.empty() && !baseClip.boneTracks[0].skeleton.empty())
            inst.activeSkeletonId = baseClip.boneTracks[0].skeleton;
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
            // Cache resolved bone Transform refs ONLY for active clip(s) per instance so strong
            // IL2CPP GC handles stay strictly bounded, and never stall on UI visibility/slider changes.
            const bool controlRevChanged = (inst.clipBoneCacheControlRev != RuntimeControls::revision);
            const bool programChanged =
                (inst.clipBoneCacheProgramPtr != p.program.get()) || controlRevChanged;
            const bool skeletonChanged =
                (inst.clipBoneCacheRootPtr != inst.boundRootPtr) ||
                (inst.clipBoneCacheBoneCount != inst.exactBones.size());
            if (programChanged || skeletonChanged) {
              if (programChanged && !skeletonChanged && !inst.clipBoneCache.empty()) {
                for (const auto& [oldClip, oldBones] : inst.clipBoneCache) {
                  for (const auto& cb : oldBones) {
                    if (auto tr = cb.tr.Get(); Alive(tr)) {
                      if (auto rIt = inst.restPosesByTransform.find(tr); rIt != inst.restPosesByTransform.end()) {
                        try { RuntimeBones::Write(tr, rIt->second); } catch (...) {}
                      }
                    }
                  }
                }
                inst.displaySolved.clear();
              }
              inst.clipBoneCache.clear();
              inst.clipBoneCacheProgramPtr = p.program.get();
              inst.clipBoneCacheControlRev = RuntimeControls::revision;
              inst.clipBoneCacheRootPtr = inst.boundRootPtr;
              inst.clipBoneCacheBoneCount = inst.exactBones.size();
              inst.clipBoneCacheDataPtr = nullptr;
              if (programChanged) inst.clothBoundClip.clear();
            }
            size_t overlaySig = overlays.size() * 1315423911ull;
            for (const auto& ov : overlays) {
              for (char c : ov.clipId) overlaySig = (overlaySig * 131u) ^ unsigned(static_cast<unsigned char>(c));
            }
            const bool clipChanged = (inst.lastAppliedClipId != baseClip.id);
            const bool overlaySetChanged = (inst.lastOverlaySig != overlaySig);
            if ((clipChanged || overlaySetChanged) && !inst.clipBoneCache.empty()) {
              for (auto cbIt = inst.clipBoneCache.begin(); cbIt != inst.clipBoneCache.end(); ) {
                bool keepKey = (cbIt->first == baseClip.id);
                if (!keepKey) {
                  for (const auto& ov : overlays) {
                    if (cbIt->first == ov.clipId) {
                      keepKey = true;
                      break;
                    }
                  }
                }
                if (!keepKey) {
                  for (const auto& cb : cbIt->second) {
                    if (auto tr = cb.tr.Get(); Alive(tr)) {
                      if (auto rIt = inst.restPosesByTransform.find(tr); rIt != inst.restPosesByTransform.end()) {
                        try { RuntimeBones::Write(tr, rIt->second); } catch (...) {}
                      }
                    }
                  }
                  cbIt = inst.clipBoneCache.erase(cbIt);
                } else ++cbIt;
              }
            }
            auto& cachedBones = inst.clipBoneCache[baseClip.id];
            if (cachedBones.size() != baseClip.boneTracks.size() || inst.clipBoneCacheDataPtr != baseData) {
              const auto flagKey = std::make_tuple(
                  static_cast<const void*>(p.program.get()), baseClip.id, baseClip.boneTracks.size());
              auto flIt = clipTrackFlagsCache.find(flagKey);
              if (flIt == clipTrackFlagsCache.end() ||
                  flIt->second.dataPtr != baseData ||
                  flIt->second.controlRev != RuntimeControls::revision) {
                if (clipTrackFlagsCache.size() >= 64 && flIt == clipTrackFlagsCache.end()) {
                  clipTrackFlagsCache.clear();
                }
                ClipTrackFlagsEntry entry;
                entry.dataPtr = baseData;
                entry.controlRev = RuntimeControls::revision;
                entry.flags.resize(baseClip.boneTracks.size());
                for (size_t tIdx = 0; tIdx < baseClip.boneTracks.size(); ++tIdx) {
                  const auto& track = baseClip.boneTracks[tIdx];
                  // Always enforce localPosition on top-level root/pelvis hierarchy tracks (depth <= 2)
                  // so external solvers or prefab components can never accumulate residual pelvis offsets.
                  bool trackHasPos = (std::count(track.path.begin(), track.path.end(), '/') <= 2);
                  bool trackNonUnitScale = false;
                  const auto& samples = baseClip.BoneSamples(track, baseData);
                  if (!samples.empty()) {
                    const auto& s0 = samples.front();
                    for (const auto& s : samples) {
                      if (!trackNonUnitScale &&
                          (std::abs(s[7] - 1.f) > 1e-4f ||
                           std::abs(s[8] - 1.f) > 1e-4f ||
                           std::abs(s[9] - 1.f) > 1e-4f)) {
                        trackNonUnitScale = true;
                      }
                      if (!trackHasPos &&
                          (std::abs(s[0] - s0[0]) > 1e-5f ||
                           std::abs(s[1] - s0[1]) > 1e-5f ||
                           std::abs(s[2] - s0[2]) > 1e-5f)) {
                        trackHasPos = true;
                      }
                      if (trackNonUnitScale && trackHasPos) break;
                    }
                  }
                  entry.flags[tIdx] = {trackHasPos, trackNonUnitScale};
                }
                flIt = clipTrackFlagsCache.insert_or_assign(flagKey, std::move(entry)).first;
              }
              const auto& flags = flIt->second.flags;
              cachedBones.clear();
              cachedBones.reserve(baseClip.boneTracks.size());
              for (size_t tIdx = 0; tIdx < baseClip.boneTracks.size(); ++tIdx) {
                const auto& track = baseClip.boneTracks[tIdx];
                auto* boneTr = FindSlotBone(inst, track.path);
                bool trackHasScale = flags[tIdx].nonUnitScale;
                if (!trackHasScale && Alive(boneTr)) {
                  const auto initScale = RuntimeBones::ReadLocalScale(boneTr);
                  if (std::abs(initScale[0] - 1.f) > 1e-4f ||
                      std::abs(initScale[1] - 1.f) > 1e-4f ||
                      std::abs(initScale[2] - 1.f) > 1e-4f) {
                    trackHasScale = true;
                  }
                }
                cachedBones.push_back({Alive(boneTr) ? Ref::Make(boneTr, false) : Ref{},
                                       trackHasScale, flags[tIdx].hasPos, false});
              }
              inst.clipBoneCacheDataPtr = baseData;
            }
            if (clipChanged || overlaySetChanged) {
              for (auto& cb : cachedBones) cb.constantApplied = false;
            }
            if (clipChanged) {
              inst.displaySolved.clear();
              try {
                for (const auto& [tr, restPose] : inst.restPosesByTransform) {
                  if (Alive(tr)) RuntimeBones::Write(tr, restPose);
                }
              } catch (...) {}
            }
            const bool needTouchedSet =
                (!inst.isSpawned && inst.display) || !inst.clothBound || !inst.clothLogged ||
                inst.clothBoundClip != baseClip.id || inst.lastOverlaySig != overlaySig;

            // Multi-group performance fast path (distant spawned stand-ins only):
            //   - <25m: full 1x frame rate (butter-smooth up close);
            //   - 25-45m: 2-frame stride (max gap 1 <= 2 keeps cloth fresh);
            //   - >45m: 4-frame stride (cloth already auto-paused >25m).
            // NEVER skip paused frames so Animator/ContactIK/GlobalBonePoses cannot corrupt frozen poses.
            float camDist2 = -1.f;
            if (inst.isSpawned && !inst.isParentAttached && inst.hasWorldPlacement &&
                !anchorIsUiOnly && !inst.isUiActor &&
                !inst.followIsUi && !HasActiveUIModel() &&
                (!eng.global.gizmoTarget || *eng.global.gizmoTarget != sid)) {
              std::array<float, 3> liveCamPos = lastCameraPos;
              bool hasPoseCam = hasLastCameraPos;
              if (RuntimeCamera::IsLeasingCamera()) {
                std::array<float, 3> fwd{}, right{};
                if (TryGetCameraTransform(liveCamPos, fwd, right)) hasPoseCam = true;
              }
              if (hasPoseCam) {
                const float dx = inst.lastWorldPos[0] - liveCamPos[0];
                const float dy = inst.lastWorldPos[1] - liveCamPos[1];
                const float dz = inst.lastWorldPos[2] - liveCamPos[2];
                camDist2 = dx * dx + dy * dy + dz * dz;
              }
            }
            bool skipPoseWrite = false;
            if (camDist2 > 25.f * 25.f && overlays.empty() && !needTouchedSet && !clipChanged &&
                std::abs(inst.lastAppliedPhase - phase) >= 1e-7) {
              const bool hasSlotContact = std::any_of(
                  p.program->contacts.begin(), p.program->contacts.end(),
                  [&](const auto& c) {
                    return c.sourceSlot == slotId || c.targetSlot == slotId;
                  });
              if (!hasSlotContact) {
                if (camDist2 > 45.f * 45.f) {
                  if (((frame + int(sid.value)) & 3) != 0) skipPoseWrite = true;
                } else if (((frame + int(sid.value)) & 1) != 0) {
                  skipPoseWrite = true;
                }
              }
            }
            if (skipPoseWrite) return;

            static const std::map<void*, EiemAuthorBoneAnimation::TransformSample> kEmptyBonePoses;
            static thread_local std::map<void*, EiemAuthorBoneAnimation::TransformSample> overlayBonePoses;
            const std::map<void*, EiemAuthorBoneAnimation::TransformSample>* activeBonePoses = &kEmptyBonePoses;
            bool baseHasParentSeg = false;
            size_t baseMinIdx = 0, baseMaxIdx = 0;
            if (!baseClip.parentBoneSchedule.empty()) {
              const size_t baseSampleCount =
                  !baseClip.boneTracks.empty()
                      ? baseClip.BoneSamples(baseClip.boneTracks.front(), baseData).size()
                      : 0;
              std::string dynBone;
              if (baseClip.ResolveParentBoneSegment(baseTime, baseSampleCount, dynBone, baseMinIdx, baseMaxIdx)) {
                baseHasParentSeg = true;
                inst.hasDynamicParentBone = true;
                inst.dynamicParentBone = std::move(dynBone);
              }
            }
            if (overlays.empty()) {
              // Fast zero-allocation path:
              //   - ALWAYS write EVERY bone track every frame (including constant limbs/feet/clavicles
              //     and paused frames!) so Unity Animator / BeyondDynamicBone / ContactIK / clip switches
              //     can NEVER overwrite static bones back to idle or T-pose!
              //   - Rotation-only tracks (~98% of VMD bones!) write pos once then 1 IL2CPP call/frame (WriteRotation).
              const bool forceLocalPos = (!inst.isSpawned && !inst.display);
              for (size_t tIdx = 0; tIdx < baseClip.boneTracks.size(); ++tIdx) {
                auto& cb = cachedBones[tIdx];
                auto* boneTr = cb.tr.Get();
                if (!Alive(boneTr)) continue;
                const auto& samps = baseClip.BoneSamples(baseClip.boneTracks[tIdx], baseData);
                const auto pose = baseHasParentSeg
                                      ? EiemAuthorBoneAnimation::SampleClamped(samps, phase, baseMinIdx, baseMaxIdx)
                                      : EiemAuthorBoneAnimation::Sample(samps, phase);
                if (cb.hasScale) {
                  RuntimeBones::Write(boneTr, pose);
                } else if (forceLocalPos || cb.hasPos || !cb.constantApplied) {
                  RuntimeBones::WriteLocalPosRot(boneTr, pose);
                } else {
                  RuntimeBones::WriteRotation(boneTr, {pose[3], pose[4], pose[5], pose[6]});
                }
                cb.constantApplied = true;
                if (needTouchedSet) recordTouchedBone(inst, boneTr);
              }
            } else {
              overlayBonePoses.clear();
              auto& bonePoses = overlayBonePoses;
              activeBonePoses = &overlayBonePoses;
              for (size_t tIdx = 0; tIdx < baseClip.boneTracks.size(); ++tIdx) {
                auto* boneTr = cachedBones[tIdx].tr.Get();
                if (!Alive(boneTr)) continue;
                const auto& samps = baseClip.BoneSamples(baseClip.boneTracks[tIdx], baseData);
                bonePoses[boneTr] = baseHasParentSeg
                                        ? EiemAuthorBoneAnimation::SampleClamped(samps, phase, baseMinIdx, baseMaxIdx)
                                        : EiemAuthorBoneAnimation::Sample(samps, phase);
              }
              for (const auto& ov : overlays) {
                const auto& ovClip = p.shapeAnimations.at(ov.clipId);
                const auto* ovData = player.OverlaySamples(ovClip);
                const double ovTime = ovClip.loop && ovClip.duration > 0.0
                                          ? std::fmod((std::max)(0.0, tlTime), ovClip.duration)
                                          : std::clamp(tlTime, 0.0, ovClip.duration);
                const double ovPhase = ovClip.duration > 0.0 ? ovTime / ovClip.duration : 0.0;
                bool ovHasParentSeg = false;
                size_t ovMinIdx = 0, ovMaxIdx = 0;
                if (!ovClip.parentBoneSchedule.empty()) {
                  const size_t ovSampleCount =
                      !ovClip.boneTracks.empty()
                          ? ovClip.BoneSamples(ovClip.boneTracks.front(), ovData).size()
                          : 0;
                  std::string ovDynBone;
                  if (ovClip.ResolveParentBoneSegment(ovTime, ovSampleCount, ovDynBone, ovMinIdx, ovMaxIdx)) {
                    ovHasParentSeg = true;
                    if (ov.blend == EiemContactIk::BlendMode::Override && ov.weight >= 0.5f) {
                      inst.hasDynamicParentBone = true;
                      inst.dynamicParentBone = std::move(ovDynBone);
                    }
                  }
                }
                auto& ovBones = inst.clipBoneCache[ovClip.id];
                if (ovBones.size() != ovClip.boneTracks.size()) {
                  ovBones.clear();
                  ovBones.reserve(ovClip.boneTracks.size());
                  for (const auto& track : ovClip.boneTracks) {
                    auto* boneTr = FindSlotBone(inst, track.path);
                    ovBones.push_back({Alive(boneTr) ? Ref::Make(boneTr, false) : Ref{}, true, true, false});
                  }
                }
                for (size_t tIdx = 0; tIdx < ovClip.boneTracks.size(); ++tIdx) {
                  auto* boneTr = ovBones[tIdx].tr.Get();
                  if (!Alive(boneTr)) continue;
                  const auto& track = ovClip.boneTracks[tIdx];
                  const auto& ovSamps = ovClip.BoneSamples(track, ovData);
                  const auto ovPose = ovHasParentSeg
                                          ? EiemAuthorBoneAnimation::SampleClamped(ovSamps, ovPhase, ovMinIdx, ovMaxIdx)
                                          : EiemAuthorBoneAnimation::Sample(ovSamps, ovPhase);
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
            inst.lastAppliedClipId = baseClip.id;
            inst.lastAppliedPhase = phase;
            inst.lastPoseFrame = frame;
            inst.lastOverlaySig = overlaySig;
            if (needTouchedSet && inst.isSpawned) {
              inst.clothBoundClip = baseClip.id;
            }

            // Drive native Endfield SkeletalMorph facial bones via shared GameBones face binder
            // (skip distant spawned stand-ins >18m where facial micro-bones are sub-pixel).
            if (!baseClip.faceTracks.empty() && !inst.metrics.code.empty() && !inst.exactBones.empty()) {
              if (camDist2 < 0.f || camDist2 <= 18.f * 18.f) {
                struct FaceExcludeCtx {
                  const std::vector<SlotInstance::CachedTrackBone>& cachedBones;
                  const std::map<void*, EiemAuthorBoneAnimation::TransformSample>& bonePoses;
                } excludeCtx{cachedBones, *activeBonePoses};
                RuntimeGameBones::ApplyClipFaceDirectBox(
                    inst.facePose, inst.faceAvatar, inst.faceCode, inst.metrics.code,
                    inst.exactBones,
                    [](void* rawCtx, std::set<void*>& excluded) {
                      const auto& c = *static_cast<const FaceExcludeCtx*>(rawCtx);
                      for (const auto& cb : c.cachedBones)
                        if (auto boneTr = cb.tr.Get(); Alive(boneTr)) excluded.insert(boneTr);
                      for (const auto& [boneTr, pose] : c.bonePoses) excluded.insert(boneTr);
                    },
                    &excludeCtx,
                    baseClip, baseData, phase, frame,
                    "STAGE-FACE-BIND", p.id, slotId);
              }
            } else if (inst.facePose.HasDirty()) {
              inst.facePose.Restore(nullptr);
            }
          } catch (const std::exception& error) {
            if (errorBudget++ < 16)
              Log("[STAGE-POSE-GAP] mod=%s session=%llu slot=%s reason=%s",
                  p.id.c_str(), static_cast<unsigned long long>(sid.value), slotId.c_str(), error.what());
          }
          }(*slotInstPtr);
        }

        // 1.5. Mount parent_slot / parent_bone attached slots directly under their parent's
        // Transform / bone via Unity Transform.SetParent so sub-models (props on Lead's DisplayPose
        // root, pelvis attachments on Bip001_Pelvis, etc.) follow 1:1 with zero frame lag!
        for (const auto& slotId : stage.slots) {
          auto slDefIt = p.program->actorSlots.find(slotId);
          if (slDefIt == p.program->actorSlots.end() || slDefIt->second.parentSlot.empty()) continue;
          const auto& slotDef = slDefIt->second;
          SlotInstance* childPtr = resolveSlot(slotId);
          if (!childPtr || !childPtr->active) continue;
          auto& childInst = *childPtr;
          void* childTr = CachedPlacementTransform(childInst);
          auto detachChild = [&]() {
            if (childInst.unityParented) {
              if (Alive(childTr)) {
                try {
                  SetTransformParent(childTr, nullptr);
                  if (childInst.hasWorldPlacement) {
                    RuntimeBones::WriteWorldPosRot(
                        childTr, childInst.lastWorldPos, childInst.lastWorldRot, api.setPos, api.setRot);
                  }
                } catch (...) {}
              }
              childInst.unityParented = false;
              childInst.unityParentTr = {};
            }
            childInst.isParentAttached = false;
            childInst.hasAppliedParentLocal = false;
            childInst.parentBoneTr = {};
          };
          SlotInstance* parentPtr = resolveSlot(slotDef.parentSlot);
          if (!parentPtr || !parentPtr->active) {
            detachChild();
            continue;
          }
          const std::string& effParentBone =
              childInst.hasDynamicParentBone ? childInst.dynamicParentBone : slotDef.parentBone;
          void* pbTr = !effParentBone.empty()
                           ? FindSlotBone(*parentPtr, effParentBone)
                           : CachedPlacementTransform(*parentPtr);
          if (!Alive(pbTr) || !Alive(childTr)) {
            detachChild();
            continue;
          }
          const bool needRestRefresh =
              !childInst.isParentAttached || childInst.parentBoneTr.Get() != pbTr ||
              childInst.parentBoneSkeletonId != parentPtr->activeSkeletonId;
          if (needRestRefresh) {
            childInst.parentBoneInvRestRot = {0.f, 0.f, 0.f, 1.f};
            childInst.parentBoneSkeletonId = parentPtr->activeSkeletonId;
            if (!effParentBone.empty() && !parentPtr->activeSkeletonId.empty()) {
              try {
                if (auto gen = DemandLoadingProbe::CurrentInstalledGeneration()) {
                  const std::string& skelMod =
                      (parentPtr->authorSpawn && !parentPtr->authorSpawn->source.sourceMod.empty())
                          ? parentPtr->authorSpawn->source.sourceMod
                          : p.id;
                  auto aIt = gen->authors.find(skelMod);
                  if (aIt == gen->authors.end() && skelMod != p.id) aIt = gen->authors.find(p.id);
                  if (aIt != gen->authors.end() && aIt->second && aIt->second->catalog) {
                    if (auto sk = aIt->second->catalog->GetSkeleton(parentPtr->activeSkeletonId)) {
                      childInst.parentBoneInvRestRot =
                          ComputeSkeletonBoneInvRestWorldRot(*sk, effParentBone);
                    }
                  }
                }
              } catch (...) {}
            }
          }
          childInst.isParentAttached = true;
          if (childInst.parentBoneTr.Get() != pbTr) childInst.parentBoneTr = Ref::Make(pbTr, true);
          const auto effOffset = childInst.resolvedSlotOffset;
          const float effYaw = childInst.resolvedSlotYaw;
          const bool localOffsetChanged =
              !childInst.hasAppliedParentLocal ||
              std::abs(childInst.parentLocalOffset[0] - effOffset[0]) > 1e-4f ||
              std::abs(childInst.parentLocalOffset[1] - effOffset[1]) > 1e-4f ||
              std::abs(childInst.parentLocalOffset[2] - effOffset[2]) > 1e-4f ||
              std::abs(childInst.parentLocalYaw - effYaw) > 1e-3f;
          childInst.parentLocalOffset = effOffset;
          childInst.parentLocalYaw = effYaw;
          childInst.lastWorldPos = parentPtr->lastWorldPos;
          childInst.lastWorldScale = parentPtr->lastWorldScale;
          const bool canUnityParent = childInst.isSpawned &&
                                      (api.setParent != nullptr || EffectDebug::SetParentMethod() != nullptr) &&
                                      api.setLocalPos != nullptr && api.setLocalRot != nullptr;
          if (canUnityParent) {
            try {
              const bool wasParented = childInst.unityParented;
              const bool parentChanged = !wasParented || childInst.unityParentTr.Get() != pbTr;
              if (parentChanged) {
                SetTransformParent(childTr, pbTr);
                childInst.unityParented = true;
                childInst.unityParentTr = Ref::Make(pbTr, true);
                childInst.scaleInitialized = false;
                childInst.hasAppliedParentLocal = false;
              }
              if (parentChanged || needRestRefresh || localOffsetChanged) {
                const auto localPos = EiemContactIk::QuatRotate(childInst.parentBoneInvRestRot, effOffset);
                const auto localRot = EiemContactIk::QuatMul(
                    childInst.parentBoneInvRestRot, EiemContactIk::YawQuat(effYaw));
                WriteVec3(api.setLocalPos, childTr, localPos);
                WriteQuat(api.setLocalRot, childTr, localRot);
                childInst.hasAppliedParentLocal = true;
                const auto effScale = childInst.resolvedSlotScale;
                const float ds = std::abs(effScale[0] - childInst.appliedScale[0]) +
                                 std::abs(effScale[1] - childInst.appliedScale[1]) +
                                 std::abs(effScale[2] - childInst.appliedScale[2]);
                if (api.setLocalScale && (parentChanged || !childInst.scaleInitialized || ds > 1e-3f)) {
                  WriteVec3(api.setLocalScale, childTr, effScale);
                  childInst.appliedScale = effScale;
                  childInst.scaleInitialized = true;
                }
              } else if (api.setLocalScale) {
                const auto effScale = childInst.resolvedSlotScale;
                const float ds = std::abs(effScale[0] - childInst.appliedScale[0]) +
                                 std::abs(effScale[1] - childInst.appliedScale[1]) +
                                 std::abs(effScale[2] - childInst.appliedScale[2]);
                if (!childInst.scaleInitialized || ds > 1e-3f) {
                  WriteVec3(api.setLocalScale, childTr, effScale);
                  childInst.appliedScale = effScale;
                  childInst.scaleInitialized = true;
                }
              }
              if (parentChanged && !wasParented) {
                int pLayer = -1;
                uint32_t pMask = 0;
                if (parentPtr->isSpawned) {
                  pLayer = parentPtr->appliedLayer;
                  pMask = parentPtr->appliedRenderingMask;
                } else if (Alive(parentPtr->root.Get())) {
                  std::array<float, 3> dummyScale{1.f, 1.f, 1.f};
                  ResolveActorRenderContext(parentPtr->root.Get(), nullptr, pLayer, pMask, dummyScale);
                }
                SyncSpawnedVisualContext(childInst, pLayer, pMask, childInst.resolvedSlotScale,
                                         hasGroupNativePerDraw ? &groupNativePerDraw : nullptr);
                // Fallback one-shot copy from parent only when no live scene reference PerDraw was available.
                size_t perDrawCopied = 0;
                if (!hasGroupNativePerDraw && !childInst.renderLayerRenderers.empty() && Alive(parentPtr->root.Get())) {
                  void* parentSkin = nullptr;
                  for (const auto& pr : parentPtr->renderLayerRenderers) {
                    if (auto r = pr.Get(); Alive(r) && RuntimeShapes::ActualEnabled(r)) {
                      parentSkin = r;
                      break;
                    }
                  }
                  if (!parentSkin) {
                    try {
                      for (const auto& pr : FullResourceReload::Components(parentPtr->root.Get())) {
                        if (auto r = pr.Get(); Alive(r) && RuntimeShapes::ActualEnabled(r)) {
                          parentSkin = r;
                          break;
                        }
                      }
                    } catch (...) {}
                  }
                  if (Alive(parentSkin)) {
                    for (const auto& cr : childInst.renderLayerRenderers) {
                      if (auto r = cr.Get(); Alive(r) && r != parentSkin) {
                        try {
                          RendererCompositor::CopyPerDraw(parentSkin, r, true);
                          ++perDrawCopied;
                        } catch (...) {}
                      }
                    }
                  }
                }
                Log("[STAGE-PARENT-ATTACH] slot=%s parent=%s bone=%s skel=%s layer=%d mask=0x%X perDraw=%zu",
                    slotId.c_str(), slotDef.parentSlot.c_str(), effParentBone.c_str(),
                    parentPtr->activeSkeletonId.c_str(), pLayer, pMask, perDrawCopied);
              } else if (hasGroupNativePerDraw) {
                // Keep parent-attached props (fans, soft props, accessories) continuously synced with live scene weather!
                SyncSpawnedVisualContext(childInst, childInst.appliedLayer, childInst.appliedRenderingMask,
                                         childInst.resolvedSlotScale, &groupNativePerDraw);
              }
              childInst.hasWorldPlacement = true;
            } catch (...) {}
          } else if (api.getPos && api.getRot && api.setPos && api.setRot) {
            try {
              const auto pbPos = RuntimeBones::ReadWorldPos(pbTr, api.getPos);
              const auto pbRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(pbTr, api.getRot));
              const auto baseRot = EiemContactIk::QuatMul(pbRot, childInst.parentBoneInvRestRot);
              const std::array<float, 3> scaledOff{
                  effOffset[0] * parentPtr->lastWorldScale[0],
                  effOffset[1] * parentPtr->lastWorldScale[1],
                  effOffset[2] * parentPtr->lastWorldScale[2]};
              const auto worldPos = EiemContactIk::Add(pbPos, EiemContactIk::QuatRotate(baseRot, scaledOff));
              const auto worldRot = EiemContactIk::QuatMul(baseRot, EiemContactIk::YawQuat(effYaw));
              childInst.lastWorldPos = worldPos;
              childInst.lastWorldRot = worldRot;
              childInst.hasWorldPlacement = true;
              RuntimeBones::WriteWorldPosRot(childTr, worldPos, worldRot, api.setPos, api.setRot);
              if (childInst.isSpawned && hasGroupNativePerDraw) {
                const std::array<float, 3> effScale{
                    parentPtr->lastWorldScale[0] * childInst.resolvedSlotScale[0],
                    parentPtr->lastWorldScale[1] * childInst.resolvedSlotScale[1],
                    parentPtr->lastWorldScale[2] * childInst.resolvedSlotScale[2]};
                SyncSpawnedVisualContext(childInst, childInst.appliedLayer, childInst.appliedRenderingMask,
                                         effScale, &groupNativePerDraw);
              }
            } catch (...) {}
          }
        }

        // 1.6. Evaluate per-slot visibility (per-session override FIRST, then INI visible= expression) in O(1).
        // Uses Renderer.forceRenderingOff so LODs, handling=skip, and Mod clothing toggles
        // are NEVER disturbed, while the skeleton stays alive for parent_bone children!
        if (api.setForceRenderingOff) {
          for (const auto& slotId : stage.slots) {
            auto slDefIt = p.program->actorSlots.find(slotId);
            if (slDefIt == p.program->actorSlots.end()) continue;
            const auto& slotDef = slDefIt->second;
            SlotInstance* visInstPtr = resolveSlot(slotId);
            if (!visInstPtr || !visInstPtr->active) continue;
            auto applyVisToInst = [&](SlotInstance& inst) {
              if (!inst.active) return;
              if (!inst.isSpawned && !inst.display) return;
              const bool parentMissing = !slotDef.parentSlot.empty() && !inst.isParentAttached;
              const uint64_t visRev =
                  RuntimeControls::revision ^
                  (eng.visibilityRevision * 0x9E3779B97F4A7C15ull) ^
                  (RuntimeControls::StateRevision(p.id) * 0xBF58476D1CE4E5B9ull) ^
                  (npcOverlayRevision * 0x94D049BB133111EBull) ^
                  (parentMissing ? 0xD1B54A32D192ED03ull : 0ull);
              if (inst.lastVisCheckRevision == visRev) return;
              if (inst.isSpawned && inst.renderLayerRenderers.empty() && Alive(inst.root.Get())) {
                CacheSpawnedRenderObjects(inst, inst.root.Get());
              }
              if (inst.isSpawned && inst.renderLayerRenderers.empty()) return;
              inst.lastVisCheckRevision = visRev;
              bool slotVis = !parentMissing;
              bool hasGroupVis = parentMissing;
              if (!parentMissing) {
                if (auto stSlIt = session.stage->slots.find(slotId);
                    stSlIt != session.stage->slots.end() && stSlIt->second.hasVisibilityOverride) {
                  hasGroupVis = true;
                  slotVis = stSlIt->second.visible;
                }
              }
              auto writeForceOff = [&](unsigned char forceOff) {
                void* args[] = {&forceOff};
                if (inst.isSpawned) {
                  for (const auto& rRef : inst.renderLayerRenderers) {
                    if (auto ren = rRef.Get(); Alive(ren)) {
                      try { Call(api.setForceRenderingOff, ren, args); } catch (...) {}
                    }
                  }
                } else if (inst.display) {
                  for (const auto& [ren, _pal] : inst.display->palettes) {
                    if (Alive(ren)) {
                      try { Call(api.setForceRenderingOff, ren, args); } catch (...) {}
                    }
                  }
                }
              };
              if (!hasGroupVis) {
                if (!slotDef.visible) {
                  if (inst.lastSlotVisible == 0) writeForceOff(0);
                  inst.lastSlotVisible = 1;
                  return;
                }
                try { slotVis = slotDef.visible->Evaluate(effective) != 0.0; } catch (...) {}
              }
              const int want = slotVis ? 1 : 0;
              if (inst.lastSlotVisible != want || want == 0) {
                writeForceOff(want ? 0 : 1);
                inst.lastSlotVisible = want;
              }
            };
            applyVisToInst(*visInstPtr);
          }
        }

        // 2. Run Stage 4 [Contact...] constraints (2-Bone Analytic IK & Generic AimChain) across this group's live slots!
        for (const auto& contact : p.program->contacts) {
          if (!contact.stages.empty() && !contact.stages.count(stageId)) continue;
          if (!contact.timelines.empty() && !contact.timelines.count(effTimelineId)) continue;
          if (std::find(stage.slots.begin(), stage.slots.end(), contact.sourceSlot) == stage.slots.end()) continue;
          if (contact.condition && !contact.condition->Evaluate(stageState)) continue;
          double weight = 1.0;
          try { if (contact.weight) weight = contact.weight->Evaluate(effective); } catch (...) { continue; }
          if (!std::isfinite(weight) || weight <= 1e-4) continue;

          SlotInstance* srcInstPtr = resolveSlot(contact.sourceSlot);
          if (!srcInstPtr || !srcInstPtr->active) continue;
          auto& srcInst = *srcInstPtr;
          auto* endTr = FindSlotBone(srcInst, contact.effector);
          if (!Alive(endTr) || !FullResourceReload::api.parent) continue;

          EiemContactIk::Vec3 effOffset = contact.offset;
          try {
            if (contact.offsetX) effOffset[0] += float(contact.offsetX->Evaluate(effective));
            if (contact.offsetY) effOffset[1] += float(contact.offsetY->Evaluate(effective));
            if (contact.offsetZ) effOffset[2] += float(contact.offsetZ->Evaluate(effective));
          } catch (...) {}

          EiemContactIk::Vec3 targetPos = EiemContactIk::Add(stagePos, EiemContactIk::QuatRotate(stageRot, effOffset));
          EiemContactIk::Quat targetRot = stageRot;
          if (!contact.targetSlot.empty()) {
            SlotInstance* tgtInstPtr = resolveSlot(contact.targetSlot);
            if (!tgtInstPtr || !tgtInstPtr->active) continue;
            auto& tgtInst = *tgtInstPtr;
            using AnchorKind = EiemControlProgram::Program::ContactRule::AnchorKind;
            auto findAnchorDef = [&](AnchorKind k, bool left) -> const EiemControlProgram::Program::AnchorDef* {
              for (const auto& [_, def] : p.program->anchors) {
                if (def.kind == k && (k != AnchorKind::Palm || def.leftSide == left)) return &def;
              }
              return nullptr;
            };
            auto anchorBone = [&](const EiemControlProgram::Program::AnchorDef* def, size_t idx, const char* fallback) -> std::string {
              if (def && idx < def->bones.size() && !def->bones[idx].empty()) return def->bones[idx];
              return fallback ? std::string(fallback) : std::string();
            };
            bool resolvedAnchor = false;
            try {
              if (contact.targetAnchor == AnchorKind::Pelvis) {
                const auto* def = findAnchorDef(AnchorKind::Pelvis, false);
                auto* lTh = FindSlotBone(tgtInst, anchorBone(def, 0, "Bip001_L_Thigh"));
                auto* rTh = FindSlotBone(tgtInst, anchorBone(def, 1, "Bip001_R_Thigh"));
                auto* sp = FindSlotBone(tgtInst, anchorBone(def, 2, "Bip001_Spine"));
                if (Alive(lTh) && Alive(rTh) && Alive(sp)) {
                  const auto lPos = RuntimeBones::ReadWorldPos(lTh, api.getPos);
                  const auto rPos = RuntimeBones::ReadWorldPos(rTh, api.getPos);
                  const auto sPos = RuntimeBones::ReadWorldPos(sp, api.getPos);
                  const auto bodyFwd = EiemContactIk::QuatRotate(tgtInst.lastWorldRot, {0.f, 0.f, 1.f});
                  EiemContactIk::Vec3 approachPos{};
                  const EiemContactIk::Vec3* approachPtr = nullptr;
                  void* appTr = (srcInst.isParentAttached && Alive(srcInst.parentBoneTr.Get()))
                                    ? srcInst.parentBoneTr.Get()
                                    : (!contact.chainRoot.empty() ? FindSlotBone(srcInst, contact.chainRoot) : endTr);
                  if (Alive(appTr)) {
                    approachPos = RuntimeBones::ReadWorldPos(appTr, api.getPos);
                    approachPtr = &approachPos;
                  }
                  const auto af = EiemContactIk::ComputePelvicAnchor(lPos, rPos, sPos, bodyFwd, approachPtr);
                  if (af.valid) {
                    targetPos = EiemContactIk::ApplyAnchorOffset(af, effOffset);
                    if (auto* pb = FindSlotBone(tgtInst, anchorBone(def, 3, "Bip001_Pelvis")); Alive(pb))
                      targetRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(pb, api.getRot));
                    resolvedAnchor = true;
                  }
                }
              } else if (contact.targetAnchor == AnchorKind::Mouth) {
                const auto* def = findAnchorDef(AnchorKind::Mouth, false);
                auto* headTr = FindSlotBone(tgtInst, anchorBone(def, 0, "Bip001_Head"));
                auto* neckTr = FindSlotBone(tgtInst, anchorBone(def, 1, "Bip001_Neck"));
                if (Alive(headTr) && Alive(neckTr)) {
                  auto* lipUpTr = FindSlotBone(tgtInst, anchorBone(def, 2, "lipMupJoint"));
                  auto* lipDnTr = FindSlotBone(tgtInst, anchorBone(def, 3, "lipMdnJoint"));
                  const bool hasLips = Alive(lipUpTr) && Alive(lipDnTr);
                  const auto bodyFwd = EiemContactIk::QuatRotate(tgtInst.lastWorldRot, {0.f, 0.f, 1.f});
                  const auto af = EiemContactIk::ComputeMouthAnchor(
                      RuntimeBones::ReadWorldPos(headTr, api.getPos),
                      RuntimeBones::ReadWorldPos(neckTr, api.getPos), bodyFwd, hasLips,
                      hasLips ? RuntimeBones::ReadWorldPos(lipUpTr, api.getPos) : EiemContactIk::Vec3{},
                      hasLips ? RuntimeBones::ReadWorldPos(lipDnTr, api.getPos) : EiemContactIk::Vec3{});
                  if (af.valid) {
                    targetPos = EiemContactIk::ApplyAnchorOffset(af, effOffset);
                    targetRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(headTr, api.getRot));
                    resolvedAnchor = true;
                  }
                }
              } else if (contact.targetAnchor == AnchorKind::Chest) {
                const auto* def = findAnchorDef(AnchorKind::Chest, false);
                auto* lSh = FindSlotBone(tgtInst, anchorBone(def, 0, "Bip001_L_UpperArm"));
                auto* rSh = FindSlotBone(tgtInst, anchorBone(def, 1, "Bip001_R_UpperArm"));
                auto* sp2 = FindSlotBone(tgtInst, anchorBone(def, 2, "Bip001_Spine2"));
                if (Alive(lSh) && Alive(rSh) && Alive(sp2)) {
                  const auto af = EiemContactIk::ComputeChestAnchor(
                      RuntimeBones::ReadWorldPos(lSh, api.getPos),
                      RuntimeBones::ReadWorldPos(rSh, api.getPos),
                      RuntimeBones::ReadWorldPos(sp2, api.getPos));
                  if (af.valid) {
                    targetPos = EiemContactIk::ApplyAnchorOffset(af, effOffset);
                    targetRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(sp2, api.getRot));
                    resolvedAnchor = true;
                  }
                }
              } else if (contact.targetAnchor == AnchorKind::Palm) {
                const bool isLeft = contact.targetBone.find("_L_") != std::string::npos ||
                                    contact.targetBone.find("_l_") != std::string::npos;
                const auto* def = findAnchorDef(AnchorKind::Palm, isLeft);
                const char* pfx = isLeft ? "Bip001_L_" : "Bip001_R_";
                const std::string handName = !contact.targetBone.empty()
                                                 ? contact.targetBone
                                                 : anchorBone(def, 0, (std::string(pfx) + "Hand").c_str());
                auto* haTr = FindSlotBone(tgtInst, handName);
                auto* mfTr = FindSlotBone(tgtInst, anchorBone(def, 1, (std::string(pfx) + "Finger2").c_str()));
                auto* ifTr = FindSlotBone(tgtInst, anchorBone(def, 2, (std::string(pfx) + "Finger1").c_str()));
                auto* lfTr = FindSlotBone(tgtInst, anchorBone(def, 3, (std::string(pfx) + "Finger4").c_str()));
                if (Alive(haTr) && Alive(mfTr)) {
                  const bool hasF = Alive(ifTr) && Alive(lfTr);
                  const auto af = EiemContactIk::ComputePalmAnchor(
                      RuntimeBones::ReadWorldPos(haTr, api.getPos),
                      RuntimeBones::ReadWorldPos(mfTr, api.getPos),
                      hasF ? RuntimeBones::ReadWorldPos(ifTr, api.getPos) : EiemContactIk::Vec3{},
                      hasF ? RuntimeBones::ReadWorldPos(lfTr, api.getPos) : EiemContactIk::Vec3{},
                      isLeft, hasF);
                  if (af.valid) {
                    targetPos = EiemContactIk::ApplyAnchorOffset(af, effOffset);
                    targetRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(haTr, api.getRot));
                    resolvedAnchor = true;
                  }
                }
              }
              if (!resolvedAnchor && !contact.targetBone.empty()) {
                auto* tgtBone = FindSlotBone(tgtInst, contact.targetBone);
                if (!Alive(tgtBone)) continue;
                const auto tbPos = RuntimeBones::ReadWorldPos(tgtBone, api.getPos);
                const auto tbRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(tgtBone, api.getRot));
                targetPos = EiemContactIk::Add(tbPos, EiemContactIk::QuatRotate(tbRot, effOffset));
                targetRot = tbRot;
                resolvedAnchor = true;
              }
            } catch (...) { continue; }
            if (!resolvedAnchor) continue;
          }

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

          try {
            const bool recordIk = !srcInst.isSpawned || touchedKeyedSources.count(&srcInst) != 0;
            if (contact.mode == EiemControlProgram::Program::ContactRule::Mode::AimChain) {
              // Walk parent hierarchy from effector up to chain_root (reusing thread_local buffer -> 0 heap allocs).
              void* rootStopTr = !contact.chainRoot.empty() ? FindSlotBone(srcInst, contact.chainRoot) : nullptr;
              static thread_local std::vector<void*> chain;
              chain.clear();
              void* cur = endTr;
              for (int step = 0; step < 16 && Alive(cur); ++step) {
                chain.push_back(cur);
                if (Alive(rootStopTr) && cur == rootStopTr) break;
                if (!Alive(rootStopTr) && step >= 3) break;
                cur = RuntimeBones::ReadParent(cur, FullResourceReload::api.parent);
              }
              if (chain.size() < 2) continue;
              std::reverse(chain.begin(), chain.end());  // [chain_root, ..., effector]
              // Reset any unkeyed chain bones to their captured rest rotation first so repeated frames never accumulate drift!
              // Check the actual active clip's cached bone list (works on every frame even when needTouchedSet is false).
              auto boneKeyedThisFrame = [&](void* boneTr) -> bool {
                if (srcInst.lastPoseFrame != frame || srcInst.lastAppliedClipId.empty()) return false;
                for (const auto& [_clipKey, cbVec] : srcInst.clipBoneCache) {
                  for (const auto& cb : cbVec)
                    if (cb.tr.Get() == boneTr) return true;
                }
                return false;
              };
              const size_t bendCount = (std::min)(size_t(5), chain.size() - 1);
              for (size_t bi = 0; bi < bendCount; ++bi) {
                if (!boneKeyedThisFrame(chain[bi])) {
                  if (auto rIt = srcInst.restPosesByTransform.find(chain[bi]);
                      rIt != srcInst.restPosesByTransform.end()) {
                    const EiemContactIk::Quat restQ{rIt->second[3], rIt->second[4], rIt->second[5], rIt->second[6]};
                    RuntimeBones::WriteRotation(chain[bi], restQ);
                  }
                }
              }
              const auto basePos0 = RuntimeBones::ReadWorldPos(chain.front(), api.getPos);
              const auto tipPos0 = RuntimeBones::ReadWorldPos(chain.back(), api.getPos);
              const auto curChord = EiemContactIk::Sub(tipPos0, basePos0);
              const auto toTarget = EiemContactIk::Sub(targetPos, basePos0);
              const float shaftLen = EiemContactIk::Length(curChord);
              const float reachDist = EiemContactIk::Length(toTarget);
              if (!(shaftLen > 0.01f) || !(reachDist > 0.015f)) continue;
              float effWeight = float(std::clamp(weight, 0.0, 1.0));
              // Smooth near-root fade (< 4.5 cm) to prevent directional singularity when target sits at root.
              if (reachDist < 0.045f) {
                const float u = std::clamp((reachDist - 0.015f) / 0.030f, 0.f, 1.f);
                effWeight *= u * u * (3.f - 2.f * u);
              }
              if (contact.maxDistance > 0.f) {
                if (reachDist >= contact.maxDistance) continue;
                const float fadeStart = contact.maxDistance * 0.72f;
                if (reachDist > fadeStart) {
                  const float u = std::clamp((contact.maxDistance - reachDist) / (contact.maxDistance - fadeStart), 0.f, 1.f);
                  effWeight *= u * u * (3.f - 2.f * u);
                }
              }
              const auto curDirN = EiemContactIk::NormalizeVec(curChord);
              const auto rayDirN = EiemContactIk::NormalizeVec(toTarget);
              // Anti-fold guard: smoothly fade to 0 if target lies > ~93 deg off the animated shaft chord
              // so AimChain NEVER folds the chain backward into a J/U-hook, while keeping steep ~80-85 deg
              // oral/cowgirl alignments smoothly locked!
              const float alignCos = EiemContactIk::Dot(curDirN, rayDirN);
              if (alignCos <= -0.05f) continue;
              if (alignCos < 0.38f) {
                const float u = std::clamp((alignCos + 0.05f) / 0.43f, 0.f, 1.f);
                effWeight *= u * u * (3.f - 2.f * u);
              }
              if (!(effWeight > 1e-4f)) continue;
              // Single-ray penetration aiming: compute ONE bounded correction from curChord -> rayDirN
              // and distribute smoothly across up to 5 proximal bones (cumulative sum = 1.0).
              // Child bones that penetrate past targetPos continue smoothly along rayDirN instead of flipping 180 deg!
              const float maxRad = contact.maxAngleDeg * (EiemContactIk::kPi / 180.f);
              auto totalDelta = EiemContactIk::QuatFromTo(curDirN, rayDirN);
              totalDelta = EiemContactIk::QuatClampAngle(totalDelta, maxRad);
              totalDelta = EiemContactIk::QuatSlerp({0.f, 0.f, 0.f, 1.f}, totalDelta, effWeight);
              // Cumulative anatomical bend guard: ensure baked bend + AimChain delta NEVER exceeds
              // 85 deg from the attachment root's forward (+Z) axis (zero >90 deg foldback!).
              if (void* hostTr = CachedPlacementTransform(srcInst); Alive(hostTr)) {
                const auto hostRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(hostTr, api.getRot));
                const auto hostFwd = EiemContactIk::QuatRotate(hostRot, {0.f, 0.f, 1.f});
                const auto nextDir = EiemContactIk::NormalizeVec(EiemContactIk::QuatRotate(totalDelta, curDirN));
                const float curBend = std::acos(std::clamp(EiemContactIk::Dot(hostFwd, curDirN), -1.f, 1.f));
                const float nextBend = std::acos(std::clamp(EiemContactIk::Dot(hostFwd, nextDir), -1.f, 1.f));
                constexpr float kMaxTotalBendRad = 85.f * (EiemContactIk::kPi / 180.f);
                if (nextBend > kMaxTotalBendRad && nextBend > curBend + 1e-4f) {
                  const float allowed = (std::max)(0.f, (kMaxTotalBendRad - curBend) / (nextBend - curBend));
                  totalDelta = EiemContactIk::QuatSlerp({0.f, 0.f, 0.f, 1.f}, totalDelta, std::clamp(allowed, 0.f, 1.f));
                }
              }
              static constexpr float kDist5[5] = {0.28f, 0.25f, 0.21f, 0.15f, 0.11f};
              static constexpr float kDist4[4] = {0.32f, 0.28f, 0.22f, 0.18f};
              static constexpr float kDist3[3] = {0.40f, 0.35f, 0.25f};
              static constexpr float kDist2[2] = {0.55f, 0.45f};
              static constexpr float kDist1[1] = {1.00f};
              const float* distW = bendCount >= 5 ? kDist5
                                   : (bendCount == 4 ? kDist4
                                      : (bendCount == 3 ? kDist3
                                         : (bendCount == 2 ? kDist2 : kDist1)));
              // Normalize by effective chord lever sum(w_i * (N - i) / N) so the chord rotates
              // by the full target delta instead of under-rotating by 31-45%!
              float leverSum = 0.f;
              for (size_t bi = 0; bi < bendCount; ++bi) {
                leverSum += distW[bi] * float(bendCount - bi) / float(bendCount);
              }
              const float leverGain = (leverSum > 0.25f) ? std::min(1.8f, 1.f / leverSum) : 1.f;
              // Pre-read chain bone world rotations BEFORE writing any parent, then propagate
              // cumulative solved parent world rotation directly -> ZERO Unity hierarchy matrix flushes!
              EiemContactIk::Quat initWorldRots[5]{};
              for (size_t bi = 0; bi < bendCount; ++bi) {
                initWorldRots[bi] = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(chain[bi], api.getRot));
              }
              EiemContactIk::Quat cumDelta{0.f, 0.f, 0.f, 1.f};
              EiemContactIk::Quat prevSolvedWorldRot{0.f, 0.f, 0.f, 1.f};
              bool hasPrevChainParent = false;
              for (size_t bi = 0; bi < bendCount; ++bi) {
                const auto stepDelta = EiemContactIk::QuatSlerp({0.f, 0.f, 0.f, 1.f}, totalDelta, distW[bi] * leverGain);
                cumDelta = EiemContactIk::QuatNormalize(EiemContactIk::QuatMul(stepDelta, cumDelta));
                const auto targetWorldRot = EiemContactIk::QuatNormalize(EiemContactIk::QuatMul(cumDelta, initWorldRots[bi]));
                if (hasPrevChainParent && RuntimeBones::ReadParent(chain[bi], FullResourceReload::api.parent) == chain[bi - 1]) {
                  const auto localQ = EiemContactIk::QuatNormalize(
                      EiemContactIk::QuatMul(EiemContactIk::QuatConj(prevSolvedWorldRot), targetWorldRot));
                  RuntimeBones::WriteRotation(chain[bi], localQ);
                } else {
                  writeWorldRot(chain[bi], targetWorldRot);
                }
                prevSolvedWorldRot = targetWorldRot;
                hasPrevChainParent = true;
                if (recordIk) recordTouchedBone(srcInst, chain[bi]);
              }
              continue;
            }

            // Standard 2-Bone Analytic IK mode (with optional max_distance smooth proximity fade!)
            void* midTr = RuntimeBones::ReadParent(endTr, FullResourceReload::api.parent);
            void* rootTr = Alive(midTr) ? RuntimeBones::ReadParent(midTr, FullResourceReload::api.parent) : nullptr;
            if (!Alive(midTr) || !Alive(rootTr)) continue;

            const auto rootPos = RuntimeBones::ReadWorldPos(rootTr, api.getPos);
            const auto midPos = RuntimeBones::ReadWorldPos(midTr, api.getPos);
            const auto endPos = RuntimeBones::ReadWorldPos(endTr, api.getPos);
            float effWeight = float(std::clamp(weight, 0.0, 1.0));
            if (contact.maxDistance > 0.f) {
              const float fkDist = EiemContactIk::Length(EiemContactIk::Sub(targetPos, endPos));
              if (fkDist >= contact.maxDistance) continue;
              const float fadeStart = contact.maxDistance * 0.65f;
              if (fkDist > fadeStart) {
                const float u = std::clamp((contact.maxDistance - fkDist) / (contact.maxDistance - fadeStart), 0.f, 1.f);
                effWeight *= u * u * (3.f - 2.f * u);
              }
            }
            if (!(effWeight > 1e-4f)) continue;

            const auto rootRot = RuntimeBones::ReadWorldRot(rootTr, api.getRot);
            const auto midRot = RuntimeBones::ReadWorldRot(midTr, api.getRot);
            const auto endRot = RuntimeBones::ReadWorldRot(endTr, api.getRot);
            EiemContactIk::Vec3 poleWorld{};
            const EiemContactIk::Vec3* polePtr = nullptr;
            if (contact.hasPole) {
              const auto& poleRot = srcInst.hasWorldPlacement ? srcInst.lastWorldRot : stageRot;
              poleWorld = EiemContactIk::Add(rootPos, EiemContactIk::QuatRotate(poleRot, contact.poleOffset));
              polePtr = &poleWorld;
            }
            const auto solved = EiemContactIk::SolveTwoBoneIK(
                rootPos, midPos, endPos, rootRot, midRot, endRot,
                targetPos, effWeight, polePtr,
                contact.matchRotation, targetRot);
            if (!solved.valid) continue;

            writeWorldRot(rootTr, solved.rootWorldRot);
            // Compute midTr and endTr local rotations directly from solved parent world rotations
            // (eliminates cascading Unity Transform hierarchy matrix rebuilds!).
            const auto midLocal = EiemContactIk::QuatNormalize(
                EiemContactIk::QuatMul(EiemContactIk::QuatConj(solved.rootWorldRot), solved.midWorldRot));
            RuntimeBones::WriteRotation(midTr, midLocal);
            if (recordIk) {
              recordTouchedBone(srcInst, rootTr);
              recordTouchedBone(srcInst, midTr);
            }
            if (contact.matchRotation) {
              const auto endLocal = EiemContactIk::QuatNormalize(
                  EiemContactIk::QuatMul(EiemContactIk::QuatConj(solved.midWorldRot), solved.endWorldRot));
              RuntimeBones::WriteRotation(endTr, endLocal);
              if (recordIk) recordTouchedBone(srcInst, endTr);
            }
          } catch (const std::exception& error) {
            if (errorBudget++ < 16)
              Log("[STAGE-IK-GAP] mod=%s contact=%s reason=%s", p.id.c_str(), contact.id.c_str(), error.what());
          }
        }
        };

        // Primary ensemble (World / Squad / Free Mode).
        runEnsemble(nullptr, primStagePos, primStageRot, primFollowTr, primFollowLive, primLocalOffset,
                    primIsUiOnly, primLayer, primRenderMask, primScale, primNativePerDraw, hasPrimNativePerDraw);

        // Mirrored Replace-Mode ensembles (e.g. NPC Wulfa, Story Wulfa, UI Wulfa simultaneously in-scene!):
        // each mirror gets its own anchor transform, layer/scale/weather, companion actors, props, and Contact IK!
        if (isReplaceMode && !stage.slots.empty()) {
          if (auto leadIt = slots.find({sid, stage.slots.front()});
              leadIt != slots.end() && !leadIt->second.isSpawned && !leadIt->second.mirrorInstances.empty()) {
            for (auto& [mRoot, mPtr] : leadIt->second.mirrorInstances) {
              if (!mPtr || !mPtr->active) continue;
              void* mTargetRoot = mPtr->root.Get();
              void* mTargetAnim = mPtr->animator.Get();
              if (!Alive(mTargetRoot) || !Alive(mTargetAnim)) continue;
              void* mTargetTr = ResolveLiveAnchorTransform(mTargetRoot, mTargetAnim);
              if (!Alive(mTargetTr)) continue;
              std::array<float, 3> mPos{};
              std::array<float, 4> mRawRot{0.f, 0.f, 0.f, 1.f};
              try {
                mPos = RuntimeBones::ReadWorldPos(mTargetTr, api.getPos);
                mRawRot = RuntimeBones::ReadWorldRot(mTargetTr, api.getRot);
              } catch (...) { continue; }
              if (!std::isfinite(mPos[0]) || !std::isfinite(mPos[1]) || !std::isfinite(mPos[2])) continue;
              auto mRot = mPtr->isUiActor ? EiemContactIk::QuatNormalize(mRawRot) : HorizontalYawQuat(mRawRot);
              mPos = EiemContactIk::Add(mPos, EiemContactIk::QuatRotate(mRot, manualDelta));
              mRot = EiemContactIk::QuatMul(mRot, EiemContactIk::YawQuat(manualTf.yawDeg));
              int mLayer = -1;
              uint32_t mMask = 0;
              std::array<float, 3> mScale{1.f, 1.f, 1.f};
              ResolveActorRenderContext(mTargetRoot, mTargetTr, mLayer, mMask, mScale);
              std::array<uint32_t, 4> mPerDraw{0u, 0u, 0u, 0u};
              bool hasMPerDraw = false;
              if (!mPtr->isUiActor && hasWorldNativePerDraw) {
                mPerDraw = worldNativePerDraw;
                hasMPerDraw = true;
              } else if (trySampleWeatherRoot(mTargetRoot, mPtr->isUiActor, false, mPerDraw)) {
                hasMPerDraw = true;
              }
              runEnsemble(mRoot, mPos, mRot, mTargetTr, true, manualDelta,
                          mPtr->isUiActor, mLayer, mMask, mScale, mPerDraw, hasMPerDraw);
            }
          }
        }
      }
    }

    player.PruneOverlayLeases(usedOverlayClips);
  }
  for (auto it = followingStageAnchors.begin(); it != followingStageAnchors.end();) {
    if (!seenFollowSessions.count(it->first)) it = followingStageAnchors.erase(it);
    else ++it;
  }

  // Passes 3 + 4 + 7a via CanonicalPosePipeline (shared with single-actor RuntimeGameBones):
  // SyncPassiveAuthorSources -> ApplyLiveToDisplay -> SyncDisplayClothBinding
  // -> GlobalBonePoses::ApplyToDisplay -> CaptureClothInputSnapshot
  // -> WriteLocalPosRot displaySolved + ClampDisplayPostCloth + deferred display->Publish()!
  AnimPipeline::DisplayActorConfig stageDisplayCfg;
  stageDisplayCfg.role = AnimPipeline::ActorRole::StageReplaceLive;
  stageDisplayCfg.usesDisplayPose = true;
  stageDisplayCfg.replaceBody = true;
  stageDisplayCfg.stageActive = true;
  stageDisplayCfg.forceOffscreen = true;
  stageDisplayCfg.applyStageClothOverride = true;
  stageDisplayCfg.holdBeyondExternally = true;
  stageDisplayCfg.clothEnabled = true;
  for (auto& [instPtr, keyedSources] : touchedKeyedSources) {
    auto& inst = *instPtr;
    if (!inst.active) continue;
    try {
      if (inst.display && !inst.isSpawned && inst.display->ReadyOrPrepared()) {
        AnimPipeline::ClothBindingStats clothStats{};
        const bool wasLogged = inst.clothLogged;
        AnimPipeline::CanonicalPosePipeline::FinishDisplayPoseFrame(
            inst.root.Get(), inst.animator.Get(), *inst.display, stageDisplayCfg, keyedSources,
            inst.cloth, inst.clothBound, inst.lastKeyedSources,
            inst.displayClothBones, inst.displayClothOutputs,
            inst.lastSourcePoses, inst.displaySolved, {}, &clothStats, !wasLogged);
        if (inst.clothBound && !wasLogged) {
          inst.clothLogged = true;
          Log("[STAGE-CLOTH-BIND] mode=display source=%s chains=%zu beyond=%zu vanilla=%zu eligible=%zu running=%zu magica=%zu displayBones=%zu displayOutputs=%zu canProject=%d",
              inst.source.c_str(), inst.cloth.size(), clothStats.beyondTotal, clothStats.beyondVanilla,
              clothStats.beyondEligible, clothStats.beyondRunning, clothStats.magicaTotal,
              inst.displayClothBones.size(), inst.displayClothOutputs.size(),
              int(GameAnimationCloth::CanProject()));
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
  lastPosePinnedFrame = frame;
  stagePerf.Add(stagePerf.poseTicks, perfStart);
}

// Called by RuntimeCamera::ResolveAnchor when a stage session is active (supports
// camera.space=stage or camera.space=<ActorSlotId> with slot height scaling).
#ifndef EIEM_STAGE_SURFACE_ROOT_DEFINED
bool ResolveCameraAnchor(EiemAnim::AnimSessionId sessionId,
                         const std::string& packageId, const std::string& space, float heightRef,
                         std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                         float& outHeightScale, const std::string& preferredStage = {}) noexcept {
#else
bool ResolveCameraAnchor(EiemAnim::AnimSessionId sessionId,
                         const std::string& packageId, const std::string& space, float heightRef,
                         std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                         float& outHeightScale, const std::string& preferredStage) noexcept {
#endif
  outHeightScale = 1.f;
  if (!RuntimeShapes::Main() || !api.getPos || !api.getRot || !FullResourceReload::api.goTransform) return false;
  if (space.rfind("ActorSlot", 0) == 0) {
    SlotInstance* foundSlot = nullptr;
    if (sessionId) {
      if (auto it = slots.find({sessionId, space});
          it != slots.end() && it->second.active && !it->second.isUiActor) {
        foundSlot = &it->second;
      }
    } else {
      for (auto& [sk, si] : slots) {
        if (si.ownerPackage != packageId || !si.active || si.isUiActor) continue;
        if (sk.slotId == space) { foundSlot = &si; break; }
      }
    }
    if (!foundSlot) return false;
    try {
      void* tr = nullptr;
      if (foundSlot->display && Alive(foundSlot->display->root.Get()))
        tr = Call(FullResourceReload::api.goTransform, foundSlot->display->root.Get());
      else if (Alive(foundSlot->root.Get()))
        tr = Call(FullResourceReload::api.goTransform, foundSlot->root.Get());
      if (!Alive(tr)) return false;
      outPos = RuntimeBones::ReadWorldPos(tr, api.getPos);
      outRot = EiemContactIk::QuatNormalize(RuntimeBones::ReadWorldRot(tr, api.getRot));
      if (heightRef > 0.f && foundSlot->metrics.height > 0.3)
        outHeightScale = std::clamp(float(foundSlot->metrics.height) / heightRef, 0.5f, 2.0f);
      return true;
    } catch (...) { return false; }
  }

  auto resolveHeightForSession = [&](EiemAnim::AnimSessionId sid) noexcept {
    if (!(heightRef > 0.f)) return;
    bool foundLead = false;
    if (const auto* s = RuntimeControls::stageEngine.FindSession(sid); s && s->stage) {
      if (auto oIt = RuntimeControls::controlOwners.find(s->package);
          oIt != RuntimeControls::controlOwners.end() && oIt->second && oIt->second->program) {
        if (auto stIt = oIt->second->program->stages.find(s->stage->stageId);
            stIt != oIt->second->program->stages.end() && !stIt->second.slots.empty()) {
          if (auto sIt = slots.find({sid, stIt->second.slots.front()}); sIt != slots.end()) {
            const SlotInstance* leadInst = sIt->second.isSpawned
                                               ? (sIt->second.active ? &sIt->second : nullptr)
                                               : PickActiveLeadInstance(sIt->second);
            if (leadInst && !leadInst->isUiActor && leadInst->metrics.height > 0.3) {
              outHeightScale = std::clamp(float(leadInst->metrics.height) / heightRef, 0.5f, 2.0f);
              foundLead = true;
            }
          }
        }
      }
    }
    if (!foundLead) {
      for (const auto& [sk, inst] : slots) {
        if (sk.session != sid || !inst.active || inst.isUiActor || inst.metrics.height <= 0.3) continue;
        outHeightScale = std::clamp(float(inst.metrics.height) / heightRef, 0.5f, 2.0f);
        break;
      }
    }
  };

  auto pickExactSession = [&](const std::map<EiemAnim::AnimSessionId, StageAnchorState>& map) -> bool {
    auto it = map.find(sessionId);
    if (it == map.end() || !it->second.latched || it->second.isUiOnly) return false;
    outPos = it->second.pos;
    outRot = it->second.rot;
    resolveHeightForSession(sessionId);
    return true;
  };
  if (sessionId) {
    if (pickExactSession(stageEffectiveAnchors)) return true;
    if (pickExactSession(stageAnchors)) return true;
    return false;
  }

  auto pickByPackage = [&](const std::map<EiemAnim::AnimSessionId, StageAnchorState>& map) -> bool {
    const int stagePasses = preferredStage.empty() ? 1 : 2;
    for (int sp = 0; sp < stagePasses; ++sp) {
      for (const auto& [sid, anchor] : map) {
        if (anchor.packageId != packageId || !anchor.latched || anchor.isUiOnly) continue;
        if (stagePasses == 2 && sp == 0) {
          const auto* s = RuntimeControls::stageEngine.FindSession(sid);
          if (!s || !s->stage || s->stage->stageId != preferredStage) continue;
        }
        outPos = anchor.pos;
        outRot = anchor.rot;
        resolveHeightForSession(sid);
        return true;
      }
    }
    return false;
  };
  if (pickByPackage(stageEffectiveAnchors)) return true;
  if (pickByPackage(stageAnchors)) return true;
  return false;
}

} } // namespace Entry::RuntimeStage

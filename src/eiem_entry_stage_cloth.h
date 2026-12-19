#pragma once
namespace Entry { namespace RuntimeStage {
// Sub-header of eiem_entry_stage.h (included inside namespace RuntimeStage): stage cloth binding & writeback.
void EnsureSlotClothBound(SlotInstance& inst, const std::set<void*>& keyedSources) noexcept {
  if (!inst.active) return;
  try {
    if (!inst.isSpawned && inst.display && inst.display->ReadyOrPrepared()) {
      AnimPipeline::DisplayActorConfig cfg;
      cfg.role = AnimPipeline::ActorRole::StageReplaceLive;
      cfg.replaceBody = true;
      cfg.stageActive = true;
      cfg.applyStageClothOverride = true;
      cfg.holdBeyondExternally = true;
      const auto stats = AnimPipeline::CanonicalPosePipeline::SyncDisplayClothBinding(
          inst.root.Get(), inst.animator.Get(), *inst.display, cfg, keyedSources,
          inst.cloth, inst.clothBound, inst.lastKeyedSources,
          inst.displayClothBones, inst.displayClothOutputs, inst.displaySolved, !inst.clothLogged);
      if (inst.clothBound && !inst.clothLogged) {
        inst.clothLogged = true;
        Log("[STAGE-CLOTH-BIND] mode=display source=%s chains=%zu beyond=%zu vanilla=%zu eligible=%zu running=%zu magica=%zu displayBones=%zu displayOutputs=%zu canProject=%d",
            inst.source.c_str(), inst.cloth.size(), stats.beyondTotal, stats.beyondVanilla, stats.beyondEligible,
            stats.beyondRunning, stats.magicaTotal, inst.displayClothBones.size(), inst.displayClothOutputs.size(),
            int(GameAnimationCloth::CanProject()));
      }
    } else if (inst.isSpawned) {
      auto rootGo = inst.root.Get();
      if (!Alive(rootGo) || !FullResourceReload::api.goTransform) return;
      if (!inst.clothBound) {
        auto rootTr = Call(FullResourceReload::api.goTransform, rootGo);
        if (!Alive(rootTr)) return;
        inst.cloth = GameAnimationCloth::Collect(
            rootGo, rootTr, [rootGo](void* tr) { return !IsTransformUnderOtherSlotRoot(tr, rootGo); },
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
          if (!Alive(tr) || keyedSources.count(tr) || RuntimeBones::HasBone(tr)) continue;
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
      }
      inst.cloth.clear();
      inst.spawnClothBones.clear();
      inst.clothBound = false;
      inst.clothLogged = false;
      inst.standInClothDisabled[0] = false;
      inst.standInClothDisabled[1] = false;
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
    LogStageClothDiag("spawned", key.slotId, inst, vBones, vMoved, vMaxDeg, aBones, aMoved, aMaxDeg);
  }
}

void PrepareClothFrame(GameAnimationCloth::Projection& next, std::optional<bool>& project,
                       int frame, std::set<void*>& alreadyProjected) noexcept {
  using namespace GameAnimationCloth;
  if (BaseBlocked() || IsInLoadingOrTransition() || slots.empty()) return;
  const uint64_t perfStart = StagePerfTracker::Now();
  stagePerf.BeginFrame(frame);
  // Keep full BeyondDynamicBone simulation active for all spawned stand-ins within 50m
  // Extreme multi-actor cloth budget: cap live stand-in BeyondDynamicBone simulation to the
  // nearest 10 spawned stand-ins within 25m so 15-30+ Free-Mode dancers keep O(1) bounded physics cost
  // (distant/excess stand-ins pause cleanly and auto-resume as the camera approaches).
  constexpr size_t kMaxActiveStandInClothActors = 10;
  constexpr float kStandInClothMaxDist2 = 25.f * 25.f;
  static thread_local std::vector<std::pair<float, const SlotInstance*>> standInClothCandidates;
  static thread_local std::unordered_set<const SlotInstance*> allowedStandInCloth;
  standInClothCandidates.clear();
  allowedStandInCloth.clear();
  const bool standInClothGloballyEnabled = RuntimeControls::stageEngine.global.standInClothEnabled;
  const bool inUiShowcase = HasActiveUIModel();
  std::array<float, 3> clothCamPos = lastCameraPos;
  bool hasClothCam = hasLastCameraPos;
  if (RuntimeCamera::IsLeasingCamera() || inUiShowcase) {
    std::array<float, 3> fwd{}, right{};
    if (TryGetCameraTransform(clothCamPos, fwd, right)) hasClothCam = true;
  }
  if (standInClothGloballyEnabled) {
    for (const auto& [key, primaryInst] : slots) {
      ForEachSlotInstanceConst(primaryInst, [&](const SlotInstance& sInst) {
        if (!sInst.active || !sInst.isSpawned || sInst.cloth.empty()) return;
        float d2 = 0.f;
        const bool isUiSpawn = sInst.isUiActor || sInst.followIsUi || inUiShowcase;
        if (!isUiSpawn && hasClothCam && sInst.hasWorldPlacement) {
          const float dx = sInst.lastWorldPos[0] - clothCamPos[0];
          const float dy = sInst.lastWorldPos[1] - clothCamPos[1];
          const float dz = sInst.lastWorldPos[2] - clothCamPos[2];
          d2 = dx * dx + dy * dy + dz * dz;
          if (d2 > kStandInClothMaxDist2) return;
        }
        standInClothCandidates.emplace_back(d2, &sInst);
      });
    }
    if (standInClothCandidates.size() > kMaxActiveStandInClothActors) {
      std::partial_sort(
          standInClothCandidates.begin(),
          standInClothCandidates.begin() + kMaxActiveStandInClothActors,
          standInClothCandidates.end(),
          [](const auto& a, const auto& b) { return a.first < b.first; });
      standInClothCandidates.resize(kMaxActiveStandInClothActors);
    }
    for (const auto& entry : standInClothCandidates) allowedStandInCloth.insert(entry.second);
  }
  auto standInClothInRange = [&](const SlotInstance& sInst) -> bool {
    return standInClothGloballyEnabled && allowedStandInCloth.count(&sInst) != 0;
  };
  AnimPipeline::DisplayActorConfig stageDisplayCfg;
  stageDisplayCfg.role = AnimPipeline::ActorRole::StageReplaceLive;
  stageDisplayCfg.replaceBody = true;
  stageDisplayCfg.stageActive = true;
  stageDisplayCfg.applyStageClothOverride = true;
  stageDisplayCfg.holdBeyondExternally = true;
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
      try {
        AnimPipeline::CanonicalPosePipeline::PrepareDisplayClothProjection(
            inst.animator.Get(), inst.display.get(), stageDisplayCfg, inst.cloth,
            inst.displayClothBones, inst.displayClothOutputs,
            inst.lastSourcePoses, next, project, alreadyProjected);
      } catch (const std::exception& error) {
        if (errorBudget++ < 16)
          Log("[STAGE-CLOTH-GAP] prepare display slot=%s reason=%s", key.slotId.c_str(), error.what());
      }
      return;
    }
    if (inst.isSpawned) {
      const size_t bi = (next.backend == Backend::Magica) ? 1u : 0u;
      const bool clothAllowed = standInClothInRange(inst);
      if (!clothAllowed) {
        if (!inst.standInClothDisabled[bi]) {
          for (auto& chain : inst.cloth) {
            if (chain.backend != next.backend || chain.isGlobalCloth) continue;
            try { RestoreStageOverride(chain); } catch (...) {}
            if (api.setBehaviourEnabled && Alive(chain.component.Get())) {
              try {
                unsigned char off = 0;
                void* args[] = {&off};
                Call(api.setBehaviourEnabled, chain.component.Get(), args);
              } catch (...) {}
            }
          }
          inst.standInClothDisabled[bi] = true;
        }
        // Keep __EFF_GlobalCloth_* bones reset to rest pose even when vanilla stand-in cloth is
        // disabled or >50m, preventing runaway positive-feedback drift in Normal update mode!
        if (fresh && next.backend == Backend::Beyond && !inst.spawnClothBones.empty()) {
          uint64_t gcMask = 0;
          bool anyHighGc = false;
          for (size_t cIdx = 0; cIdx < inst.cloth.size(); ++cIdx) {
            if (inst.cloth[cIdx].backend == Backend::Beyond && inst.cloth[cIdx].isGlobalCloth) {
              if (cIdx < 64) gcMask |= (1ull << cIdx);
              else anyHighGc = true;
            }
          }
          if (gcMask != 0 || anyHighGc) {
            try {
              RuntimeBones::BindMethods();
              const bool hasAuthorBones = RuntimeBones::HasAnyBones();
              for (const auto& entry : inst.spawnClothBones) {
                bool hitGc = (entry.chainMask & gcMask) != 0;
                if (!hitGc && anyHighGc) {
                  for (size_t cIdx : entry.chains) {
                    if (cIdx >= 64 && cIdx < inst.cloth.size() && inst.cloth[cIdx].backend == Backend::Beyond &&
                        inst.cloth[cIdx].isGlobalCloth) {
                      hitGc = true;
                      break;
                    }
                  }
                }
                if (!hitGc) continue;
                auto tr = entry.tr.Get();
                if (!Alive(tr)) continue;
                if (hasAuthorBones && RuntimeBones::OwnsTransformFast(tr)) continue;
                if (RuntimeGlobalBonePoses::OwnsTransform(tr)) continue;
                RuntimeBones::WriteLocalPosRot(tr, entry.rest.data(), entry.rest.data() + 3);
              }
            } catch (...) {}
          }
        }
        return;
      }
      if (inst.standInClothDisabled[bi]) {
        inst.standInClothDisabled[bi] = false;
        if (api.setBehaviourEnabled) {
          unsigned char on = 1;
          void* args[] = {&on};
          for (auto& chain : inst.cloth) {
            if (chain.backend != next.backend || chain.isGlobalCloth) continue;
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
      const int32_t targetUpdateMode =
          (inst.isUiActor || inst.followIsUi || inUiShowcase) ? UnscaledUpdateMode() : 0;
      for (auto& chain : inst.cloth) {
        if (chain.backend != next.backend) continue;
        try {
          if (fresh) ApplyStageOverride(chain, true, targetUpdateMode);
          else RestoreStageOverride(chain);
        } catch (const std::exception& error) {
          chain.eligible = false;
          try { RestoreStageOverride(chain); Restore(chain); } catch (...) {}
          if (errorBudget++ < 16)
            Log("[STAGE-CLOTH-GAP] update spawned slot=%s reason=%s", key.slotId.c_str(), error.what());
        }
      }
      // Reset stand-in cloth bones (including __EFF_GlobalCloth_* secondary physics chains)
      // to rest pose every active frame BEFORE BeyondDynamicBone runs, preventing runaway
      // positive-feedback oscillation both while playing and while paused!
      if (fresh && next.backend == Backend::Beyond && !inst.spawnClothBones.empty()) {
        uint64_t runningMask = 0;
        bool anyHighRunning = false;
        for (size_t cIdx = 0; cIdx < inst.cloth.size(); ++cIdx) {
          if (inst.cloth[cIdx].backend == Backend::Beyond &&
              ((inst.cloth[cIdx].stageOverride && inst.cloth[cIdx].stageOverride->runningSynced) ||
               inst.cloth[cIdx].isGlobalCloth)) {
            if (cIdx < 64) runningMask |= (1ull << cIdx);
            else anyHighRunning = true;
          }
        }
        if (runningMask != 0 || anyHighRunning) {
          try {
            RuntimeBones::BindMethods();
            const bool hasAuthorBones = RuntimeBones::HasAnyBones();
            for (const auto& entry : inst.spawnClothBones) {
              bool anyRunning = (entry.chainMask & runningMask) != 0;
              if (!anyRunning && anyHighRunning) {
                for (size_t cIdx : entry.chains) {
                  if (cIdx >= 64 && cIdx < inst.cloth.size() && inst.cloth[cIdx].backend == Backend::Beyond &&
                      ((inst.cloth[cIdx].stageOverride && inst.cloth[cIdx].stageOverride->runningSynced) ||
                       inst.cloth[cIdx].isGlobalCloth)) {
                    anyRunning = true;
                    break;
                  }
                }
              }
              if (!anyRunning) continue;
              auto tr = entry.tr.Get();
              if (!Alive(tr)) continue;
              if (hasAuthorBones && RuntimeBones::OwnsTransformFast(tr)) continue;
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
  AnimPipeline::DisplayActorConfig stageDisplayCfg;
  stageDisplayCfg.role = AnimPipeline::ActorRole::StageReplaceLive;
  stageDisplayCfg.stageActive = true;
  for (auto& [key, primaryInst] : slots) {
    ForEachSlotInstance(primaryInst, [&](SlotInstance& inst) {
    if (!inst.active || inst.isSpawned || !inst.display || !inst.display->Current()) return;
    try {
      const size_t copied = AnimPipeline::CanonicalPosePipeline::PublishDisplayClothOutputs(
          inst.root.Get(), inst.display.get(), true, stageDisplayCfg,
          next, inst.displaySolved, inst.displayClothBones, inst.displayClothOutputs);
      if (copied > 0 && !inst.displayClothReported[bIdx]) {
        inst.displayClothReported[bIdx] = true;
        Log("[STAGE-CLOTH-DISPLAY] slot=%s source=%s backend=%s solvedCopied=%zu inputs=%zu outputs=%zu weights=%zu",
            key.slotId.c_str(), inst.source.c_str(),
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
        LogStageClothDiag("display", key.slotId, inst, vBones, vMoved, vMaxDeg, aBones, aMoved, aMaxDeg);
      }
    } catch (const std::exception& error) {
      if (errorBudget++ < 16)
        Log("[STAGE-CLOTH-GAP] publish display slot=%s reason=%s", key.slotId.c_str(), error.what());
    }
    });
  }
}

} } // namespace Entry::RuntimeStage

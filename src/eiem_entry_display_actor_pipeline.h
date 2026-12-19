#pragma once
namespace Entry {
// Included inside namespace Entry right after eiem_entry_game_bone_animation.h
// and before eiem_entry_stage.h.
//
// Unified AnimSystem Layers 2 & 3:
// - ActorBinder: Single-source ownership arbitration (Story > StageReplaceLive > SingleActorLive),
//   DisplayPose preparation (CollectRootBindLocalPoses + updateWhenOffscreen + directFaceApi.complete),
//   deferred Publish() (eliminates 1-frame T-pose flash), and clean teardown.
// - CanonicalPosePipeline: Unified 7-pass post-pose, cloth binding, ancestor-walked cloth snapshot,
//   shared alreadyProjected cloth projection, and scale-preserving WriteLocalPosRot cloth writeback
//   shared by BOTH RuntimeGameBones (Single-Actor) and RuntimeStage (Multi-Actor Replace Mode).

namespace RuntimeGlobalBonePoses {
void CollectRootBindLocalPoses(void* rootGo, std::map<void*, EiemAuthorBoneAnimation::TransformSample>& out) noexcept;
void ApplyToDisplay(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                    std::set<void*>& keyedSources, bool stageActive) noexcept;
bool IsDisplayDrivenChainRoot(void* rootGo, void* srcBone) noexcept;
bool HasExplicitPostClothRules() noexcept;
void ClampDisplayPostCloth(void* rootGo, const RuntimeGameBones::DisplayPose::Binding& display,
                           bool stageActive,
                           std::map<void*, EiemAuthorBoneAnimation::TransformSample>* displaySolved) noexcept;
void ClearDisplayForRoot(void* rootGo) noexcept;
}
namespace RuntimeStage {
bool OwnsLiveAnimator(void* animator) noexcept;
}

namespace AnimPipeline {

using UnityApi::Ref;
using UnityApi::Call;
using UnityApi::Scalar;
using UnityApi::Alive;
using EiemAuthorBoneAnimation::TransformSample;

// ── Layer 2: Unified Actor Ownership & DisplayPose Lifecycle ──
namespace ActorBinder {

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
bool IsOwnedByHigherPriority(void* animator, ActorRole requester) noexcept {
  if (!animator) return false;
  if (requester == ActorRole::SingleActorLive) {
    return RuntimeStage::OwnsLiveAnimator(animator);
  }
  return false;
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void RestoreOffscreenRenderers(std::vector<SavedSkinBounds>& savedOffscreen) noexcept {
  if (UnityApi::managedAlive.load(std::memory_order_relaxed)) {
    for (const auto& entry : savedOffscreen) {
      if (auto r = entry.renderer.Get(); Alive(r)) {
        try {
          if (entry.hasOrigBounds) UnityApi::SetSmrLocalBounds(r, entry.origBounds);
          if (entry.touchedOffscreen && RuntimeGameBones::api.setUpdateWhenOffscreen) {
            unsigned char val = entry.origOffscreen ? 1 : 0;
            void* args[] = {&val};
            Call(RuntimeGameBones::api.setUpdateWhenOffscreen, r, args);
          }
        } catch (...) {}
      }
    }
  }
  savedOffscreen.clear();
}

// Prepares DisplayPose with exact Mesh.bindposes rest initialization + updateWhenOffscreen saving.
// CRITICAL INVARIANT: Does NOT call display->Publish() here — Publish() is deferred until
// Pass 7a (CanonicalPosePipeline::FinishDisplayPoseFrame) after the first pose is written,
// eliminating the 1-frame T-pose flash!
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
DisplayBindResult PrepareDisplay(
    void* rootGo,
    void* animator,
    const DisplayActorConfig& cfg,
    void* faceCore,
    const std::map<void*, const TransformSample*>* extraRestPoses) {
  DisplayBindResult out;
  if (!Alive(rootGo) || !Alive(animator) || !RuntimeGameBones::DisplayPose::enabled) return out;
  if (!FullResourceReload::api.components || !RuntimeGameBones::api.skinType.Get() ||
      !RuntimeGameBones::api.componentTransform) return out;
  if (IsOwnedByHigherPriority(animator, cfg.role)) return out;

  if (cfg.role == ActorRole::StageReplaceLive) {
    RuntimeGameBones::ReleaseDisplayForAnimator(animator);
    RuntimeGameBones::DisplayPose::EnsureDeoptimizedHierarchy(rootGo, animator);
  }

  auto animRoot = Call(RuntimeGameBones::api.componentTransform, animator);
  if (!Alive(animRoot)) return out;

  auto isUnderCompanionRig = [&](void* tr) noexcept -> bool {
    if (!Alive(tr) || !RuntimeShapes::api.name || !FullResourceReload::api.parent) return false;
    void* cur = tr;
    for (int d = 0; d < 48 && Alive(cur) && cur != animRoot; ++d) {
      try {
        auto nm = String(Call(RuntimeShapes::api.name, cur));
        if (nm.rfind("__EFF_AnimationRig_", 0) == 0) return true;
        cur = Call(FullResourceReload::api.parent, cur);
      } catch (...) { break; }
    }
    return false;
  };

  unsigned char inactive = 1;
  void* args[] = {RuntimeGameBones::api.skinType.Get(), &inactive};
  auto arr = Ref::Make(Call(FullResourceReload::api.components, rootGo, args), false);
  std::vector<void*> renderers;
  const bool allowChildAnimators = (cfg.role == ActorRole::StageReplaceLive);
  for (auto r : FullResourceReload::ReferenceArray(arr.Get())) {
    if (!Alive(r)) continue;
    auto bound = RuntimeShapes::bound.find(r);
    if (bound != RuntimeShapes::bound.end() && bound->second.animationCompanion) continue;
    if (RuntimeGameBones::DisplayPose::installed.count(r)) continue;
    bool owned = (RuntimeGameBones::SkinAnimator(r) == animator);
    if (!owned && allowChildAnimators) {
      // NPCAvatar parts (faceAnimator / earAnimator / partAnimator / skinningRoot-bound SMRs)
      // live under the body Animator's hierarchy even when a child sub-Animator sits between them.
      void* rb = nullptr;
      void* sr = nullptr;
      void* rtr = nullptr;
      try { rb = Call(RuntimeShapes::api.rootBone, r); } catch (...) {}
      try { sr = RuntimeGameBones::DisplayPose::rootApis[RuntimeGameBones::DisplayPose::SkinningRoot].get
                     ? RuntimeGameBones::DisplayPose::rootApis[RuntimeGameBones::DisplayPose::SkinningRoot].get(r)
                     : nullptr; } catch (...) {}
      try { rtr = Call(RuntimeGameBones::api.componentTransform, r); } catch (...) {}
      auto underRoot = [&](void* tr) {
        return Alive(tr) && (tr == animRoot || GameAnimationCloth::Descendant(tr, animRoot)) && !isUnderCompanionRig(tr);
      };
      if (underRoot(rb) || underRoot(sr) || underRoot(rtr)) owned = true;
    }
    if (!owned) continue;
    renderers.push_back(r);
  }
  if (renderers.empty()) return out;

  std::map<void*, TransformSample> bindLocalPoses;
  if (cfg.replaceBody) {
    RuntimeGlobalBonePoses::CollectRootBindLocalPoses(rootGo, bindLocalPoses);
  }
  if (faceCore && GameFaceAnimation::directFaceApi.complete) {
    Call(GameFaceAnimation::directFaceApi.complete, faceCore);
  }

  auto binding = std::make_unique<RuntimeGameBones::DisplayPose::Binding>();
  binding->Prepare(animator, animRoot, renderers, [&](void* source) {
    if (extraRestPoses) {
      if (auto it = extraRestPoses->find(source); it != extraRestPoses->end() && it->second) {
        ++out.bindPoseHits;
        return *it->second;
      }
    }
    if (auto it = bindLocalPoses.find(source); it != bindLocalPoses.end()) {
      ++out.bindPoseHits;
      return it->second;
    }
    return RuntimeGameBones::ReadPose(source);
  });

  if (cfg.forceOffscreen) {
    // Expand localBounds instead of forcing updateWhenOffscreen=true across all 4 LODs + shadowProxy
    // so Unity LODGroup & frustum culling stay active and never overflow Unity's GPU temp skin buffer!
    const bool useLocalBounds = UnityApi::CanSetSmrLocalBounds();
    unsigned char on = 1;
    void* onArgs[] = {&on};
    for (const auto& [r, pal] : binding->palettes) {
      if (!Alive(r)) continue;
      try {
        if (useLocalBounds) {
          SavedSkinBounds saved;
          saved.renderer = Ref::Make(r, true);
          std::array<float, 6> origBounds{};
          if (UnityApi::GetSmrLocalBounds(r, origBounds)) {
            saved.hasOrigBounds = true;
            saved.origBounds = origBounds;
          }
          if (UnityApi::ExpandSmrLocalBounds(r, 2.0f, 3.0f)) {
            if (saved.hasOrigBounds) out.savedOffscreen.push_back(std::move(saved));
          }
        } else if (RuntimeGameBones::api.updateWhenOffscreen &&
                   RuntimeGameBones::api.setUpdateWhenOffscreen &&
                   UnityApi::IsPrimaryLodSmr(r)) {
          const bool orig = Scalar<unsigned char>(RuntimeGameBones::api.updateWhenOffscreen, r) != 0;
          SavedSkinBounds saved;
          saved.renderer = Ref::Make(r, true);
          saved.origOffscreen = orig;
          saved.touchedOffscreen = true;
          out.savedOffscreen.push_back(std::move(saved));
          if (!orig) Call(RuntimeGameBones::api.setUpdateWhenOffscreen, r, onArgs);
        }
      } catch (...) {}
    }
  }

  out.display = std::move(binding);
  return out;
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void ReleaseDisplay(
    std::unique_ptr<RuntimeGameBones::DisplayPose::Binding>& display,
    std::vector<SavedSkinBounds>& savedOffscreen,
    std::vector<GameAnimationCloth::Chain>& cloth,
    void* boundRootPtr,
    bool restoreCloth) noexcept {
  RestoreOffscreenRenderers(savedOffscreen);
  if (restoreCloth && UnityApi::managedAlive.load(std::memory_order_relaxed)) {
    for (auto& chain : cloth) {
      try { GameAnimationCloth::RestoreStageOverride(chain); } catch (...) {}
      try { GameAnimationCloth::Restore(chain); } catch (...) {}
    }
  }
  if (boundRootPtr) {
    RuntimeGlobalBonePoses::ClearDisplayForRoot(boundRootPtr);
  }
  if (display) {
    display->Reset();
    display.reset();
  }
}

}  // namespace ActorBinder

// ── Layer 3: Canonical 7-Pass Pose & Cloth Pipeline ──
namespace CanonicalPosePipeline {

// Pass 4a: Unified DisplayPose cloth topology binding (used by BOTH Single-Actor and Stage).
// Fixes Path-A drift: includes authored cloth chains, checks IsClothRoot for unkeyed roots,
// and uses `cfg.replaceBody ? true : ReadsPose` for `chain.affected`.
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
ClothBindingStats SyncDisplayClothBinding(
    void* rootGo,
    void* animator,
    const RuntimeGameBones::DisplayPose::Binding& display,
    const DisplayActorConfig& cfg,
    const std::set<void*>& effectiveKeyedSources,
    std::vector<GameAnimationCloth::Chain>& cloth,
    bool& clothBound,
    std::set<void*>& lastKeyedSources,
    std::map<void*, std::vector<size_t>>& displayClothBones,
    std::map<void*, std::vector<size_t>>& displayClothOutputs,
    std::map<void*, TransformSample>& displaySolved,
    bool forceRebind) {
  ClothBindingStats stats{};
  if (!Alive(rootGo) || !Alive(animator) || !RuntimeGameBones::api.componentTransform) return stats;

  bool newlyCollected = false;
  if (!clothBound) {
    auto animRoot = Call(RuntimeGameBones::api.componentTransform, animator);
    if (!Alive(animRoot)) return stats;
    cloth = GameAnimationCloth::Collect(
        rootGo, animRoot,
        [animator](void* bone) {
          return RuntimeGameBones::ParentComponent(bone, RuntimeGameBones::api.animatorType.Get()) == animator;
        },
        RuntimeGameBones::originalMagicaCloth != nullptr);
    clothBound = true;
    newlyCollected = true;
    lastKeyedSources.clear();
  }

  if (!newlyCollected && !forceRebind && lastKeyedSources == effectiveKeyedSources) {
    return stats;
  }

  lastKeyedSources = effectiveKeyedSources;
  displayClothBones.clear();
  displayClothOutputs.clear();
  if (newlyCollected || forceRebind) displaySolved.clear();

  for (size_t i = 0; i < cloth.size(); ++i) {
    auto& chain = cloth[i];
    chain.affected = cfg.replaceBody
                         ? true
                         : std::any_of(effectiveKeyedSources.begin(), effectiveKeyedSources.end(),
                                       [&](void* src) { return GameAnimationCloth::ReadsPose(chain, src); });
    bool hasKeys = false;
    if (chain.affected) {
      for (void* src : effectiveKeyedSources) {
        if (!GameAnimationCloth::MayMove(chain, src)) continue;
        hasKeys = true;
        displayClothOutputs[src].push_back(i);
      }
    }
    chain.eligible = chain.affected && !hasKeys;
    if (!chain.eligible) {
      GameAnimationCloth::RestoreStageOverride(chain);
      GameAnimationCloth::Restore(chain);
    }
    if (chain.backend == GameAnimationCloth::Backend::Beyond) {
      ++stats.beyondTotal;
      if (!chain.authored) ++stats.beyondVanilla;
      if (chain.eligible) ++stats.beyondEligible;
      if (GameAnimationCloth::Running(chain)) ++stats.beyondRunning;
    } else {
      ++stats.magicaTotal;
    }
  }

  for (const auto& [source, node] : display.nodes) {
    if (effectiveKeyedSources.count(source)) continue;
    const bool ownedByAuthorRule = RuntimeBones::bones.count(source) != 0;
    for (size_t i = 0; i < cloth.size(); ++i) {
      if (!cloth[i].affected) continue;
      if (GameAnimationCloth::MayMove(cloth[i], source) ||
          (!ownedByAuthorRule && GameAnimationCloth::IsClothRoot(cloth[i], source))) {
        displayClothBones[source].push_back(i);
      }
    }
  }
  return stats;
}

// Pass 4c: Capture post-Pass-4 DisplayPose transforms with 32-level ancestor walk to animRoot
// so BeyondDynamicBone / MagicaCloth projections see exact IK, overlays, liveDriven, and
// GlobalBonePoses transforms without re-sampling clip tracks.
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void CaptureClothInputSnapshot(
    const RuntimeGameBones::DisplayPose::Binding& display,
    void* animator,
    const std::set<void*>& effectiveKeyedSources,
    std::map<void*, TransformSample>& lastSourcePoses) {
  lastSourcePoses.clear();
  void* animRoot = (Alive(animator) && RuntimeGameBones::api.componentTransform)
                       ? Call(RuntimeGameBones::api.componentTransform, animator)
                       : nullptr;
  for (void* source : effectiveKeyedSources) {
    void* cur = source;
    for (int depth = 0; depth < 32 && Alive(cur) && cur != animRoot; ++depth) {
      if (lastSourcePoses.count(cur)) break;
      if (auto disp = display.Target(cur); Alive(disp)) {
        lastSourcePoses.emplace(cur, RuntimeGameBones::ReadPose(disp));
      }
      if (!FullResourceReload::api.parent) break;
      cur = RuntimeBones::ReadParent(cur, FullResourceReload::api.parent);
    }
  }
}

// Passes 3 + 4 + 5 + 7a: Canonical per-actor DisplayPose post-pose tail!
// Enforces exact ordering invariant:
//   Pass 3a: SyncPassiveAuthorSources (skipping baseKeyed || displayClothBones)
//   Pass 3b: ApplyLiveToDisplay -> fills effectiveKeyedSources
//   Pass 4a: SyncDisplayClothBinding (on STABLE body+local-rule keyed set BEFORE GlobalBonePoses!)
//   Pass 4b: RuntimeGlobalBonePoses::ApplyToDisplay(..., cfg.stageActive)
//   Pass 4c: CaptureClothInputSnapshot (when !cloth.empty())
//   Pass 5 : Optional FaceCompositor callback
//   Pass 7a: Reapply retained displaySolved via WriteLocalPosRot + ClampDisplayPostCloth
//            + Deferred display.Publish() on first pose frame!
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
bool FinishDisplayPoseFrame(
    void* rootGo,
    void* animator,
    RuntimeGameBones::DisplayPose::Binding& display,
    const DisplayActorConfig& cfg,
    std::set<void*>& keyedSources,
    std::vector<GameAnimationCloth::Chain>& cloth,
    bool& clothBound,
    std::set<void*>& lastKeyedSources,
    std::map<void*, std::vector<size_t>>& displayClothBones,
    std::map<void*, std::vector<size_t>>& displayClothOutputs,
    std::map<void*, TransformSample>& lastSourcePoses,
    std::map<void*, TransformSample>& displaySolved,
    FaceCallback applyFace,
    ClothBindingStats* outClothStats,
    bool forceClothRebind) {
  // Pass 3a: Passive author bones (skipping keyed & cloth-owned bones)
  RuntimeGameBones::DisplayPose::SyncPassiveAuthorSources(
      display,
      [&](void* source) { return keyedSources.count(source) || displayClothBones.count(source); },
      [](void* source) { return RuntimeGameBones::ReadPose(source); });

  // Pass 3b: Live driven bone retargets (e.g. EFF_L_Foot / EFF_R_Foot) -> expands keyedSources
  if (!RuntimeBones::drivenByTransform.empty()) {
    RuntimeBones::ApplyLiveToDisplay(
        [&](void* src) { return display.Target(src); },
        keyedSources,
        &display.liveDrivenSources,
        &display.liveDrivenRev,
        [&](const auto& emit) {
          for (const auto& [src, _node] : display.nodes) emit(src);
        });
  }

  // Pass 4a: Bind cloth on stable body+local-rule keyed set BEFORE GlobalBonePoses skirt-lift roots!
  if (cfg.clothEnabled) {
    const auto stats = SyncDisplayClothBinding(
        rootGo, animator, display, cfg, keyedSources,
        cloth, clothBound, lastKeyedSources,
        displayClothBones, displayClothOutputs, displaySolved, forceClothRebind);
    if (outClothStats) *outClothStats = stats;
  }

  // Pass 4b: Global anti-clipping auxiliary bone rules (skips bones owned by skin Mod local rules)
  if (!RuntimeControls::globalBonePoses.empty() && Alive(rootGo)) {
    RuntimeGlobalBonePoses::ApplyToDisplay(rootGo, display, keyedSources, cfg.stageActive);
    // Re-sync live retargeted skin-mod bones (e.g. custom skirt bones tracking vanilla skirt bones)
    // so they inherit frame-N lifted auxiliary poses before cloth projection snapshot!
    if (!RuntimeBones::drivenByTransform.empty()) {
      RuntimeBones::ApplyLiveToDisplay(
          [&](void* src) { return display.Target(src); },
          keyedSources,
          &display.liveDrivenSources,
          &display.liveDrivenRev,
          [&](const auto& emit) {
            for (const auto& [src, _node] : display.nodes) emit(src);
          });
    }
  }

  // Pass 4c: Capture post-IK / post-GlobalBonePose source snapshot for cloth projection
  if (!cloth.empty()) {
    CaptureClothInputSnapshot(display, animator, keyedSources, lastSourcePoses);
  } else {
    lastSourcePoses.clear();
  }

  // Pass 5: Face layer composition
  applyFace.Invoke();

  // Pass 7a: Reapply retained displaySolved via WriteLocalPosRot (never overwrites scale!).
  // Skip any source bone owned by keyedSources (e.g. GlobalBonePoses skirt roots B_0 written
  // in Pass 4b or RuntimeBones live retargets written in Pass 3b) so retained frame-(N-1) cloth
  // output never overwrites fresh frame-N auxiliary-bone poses!
  if (!displaySolved.empty()) {
    for (const auto& [source, pose] : displaySolved) {
      if (keyedSources.count(source)) continue;
      if (auto target = display.Target(source); Alive(target)) {
        RuntimeBones::WriteLocalPosRot(target, pose);
      }
    }
  }
  if (!RuntimeControls::globalBonePoses.empty() && Alive(rootGo) &&
      (!displaySolved.empty() || RuntimeGlobalBonePoses::HasExplicitPostClothRules())) {
    RuntimeGlobalBonePoses::ClampDisplayPostCloth(
        rootGo, display, cfg.stageActive, displaySolved.empty() ? nullptr : &displaySolved);
  }
  if (!RuntimeBones::drivenByTransform.empty() &&
      (!displaySolved.empty() || RuntimeBones::HasExplicitPostClothPoseBones())) {
    RuntimeBones::ApplyLiveToDisplay(
        [&](void* src) { return display.Target(src); },
        keyedSources,
        &display.liveDrivenSources,
        &display.liveDrivenRev,
        [&](const auto& emit) {
          for (const auto& [src, _node] : display.nodes) emit(src);
        },
        true);
  }

  // Deferred Publish(): guarantees DisplayPose palettes are never published before first pose write!
  const bool firstPublish = !display.IsPublished();
  if (firstPublish) {
    display.Publish();
  }
  return firstPublish;
}

// Pass 6a: Unified DisplayPose cloth projection with shared `alreadyProjected` dedup.
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void PrepareDisplayClothProjection(
    void* animator,
    const RuntimeGameBones::DisplayPose::Binding* display,
    const DisplayActorConfig& cfg,
    std::vector<GameAnimationCloth::Chain>& cloth,
    const std::map<void*, std::vector<size_t>>& displayClothBones,
    const std::map<void*, std::vector<size_t>>& displayClothOutputs,
    const std::map<void*, TransformSample>& lastSourcePoses,
    GameAnimationCloth::Projection& next,
    std::optional<bool>& project,
    std::set<void*>& alreadyProjected) {
  using namespace GameAnimationCloth;
  if (!display || !display->Current() || lastSourcePoses.empty()) return;

  bool hasAffected = false;
  for (auto& chain : cloth) {
    if (chain.backend != next.backend || !chain.affected) continue;
    hasAffected = true;
    // Magica weights belong to ProjectDisplayCloth's job-completed scope.
    // A persistent override here loses the original weights before that scope.
    if (cfg.applyStageClothOverride && chain.backend == Backend::Beyond) {
      ApplyStageOverride(chain, false);
    }
  }
  if (!hasAffected) return;

  if (!project) project = (next.backend == Backend::Beyond) ? CanProject() : magicaProjectionReady;
  if (!*project) return;

  RuntimeGameBones::ProjectDisplayCloth(
      animator, display, cloth, displayClothBones, displayClothOutputs, next,
      [&](void* /*animRoot*/, const auto& emit) {
        for (const auto& [source, pose] : lastSourcePoses) {
          auto nodeIt = display->nodes.find(source);
          if (nodeIt != display->nodes.end() && nodeIt->second.source.Get() == source) {
            emit(source, nodeIt->second.source, pose);
          }
        }
      },
      cfg.holdBeyondExternally, &alreadyProjected);
}

// Pass 6b: Unified DisplayPose cloth output writeback (scale-preserving WriteLocalPosRot + post-cloth clamp).
#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
size_t PublishDisplayClothOutputs(
    void* rootGo,
    const RuntimeGameBones::DisplayPose::Binding* display,
    bool writeToDisplay,
    const DisplayActorConfig& cfg,
    const GameAnimationCloth::Projection& finished,
    std::map<void*, TransformSample>& displaySolved,
    const std::map<void*, std::vector<size_t>>& displayClothBones,
    const std::map<void*, std::vector<size_t>>& displayClothOutputs) {
  if (!finished.wrote || finished.failed || !display || !display->Current()) return 0;
  const size_t copied = RuntimeGameBones::CopyDisplayClothOutputs(
      display, writeToDisplay, finished.outputs, displaySolved,
      displayClothBones, &displayClothOutputs, rootGo);
  if (writeToDisplay && copied > 0 && !RuntimeControls::globalBonePoses.empty() && Alive(rootGo)) {
    RuntimeGlobalBonePoses::ClampDisplayPostCloth(rootGo, *display, cfg.stageActive, &displaySolved);
  }
  if (writeToDisplay && copied > 0 && !RuntimeBones::drivenByTransform.empty()) {
    std::set<void*> postClothKeyed;
    RuntimeBones::ApplyLiveToDisplay(
        [&](void* src) { return display->Target(src); },
        postClothKeyed,
        &display->liveDrivenSources,
        &display->liveDrivenRev,
        [&](const auto& emit) {
          for (const auto& [src, _node] : display->nodes) emit(src);
        },
        true);
  }
  return copied;
}

}  // namespace CanonicalPosePipeline

}  // namespace AnimPipeline
} // namespace Entry

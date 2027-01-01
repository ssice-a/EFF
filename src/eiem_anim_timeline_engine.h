#pragma once
#include "eiem_anim_types.h"
#include "eiem_resource_directory.h"
#include "eiem_rig_profile.h"
#include "eiem_shape_animation_player.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>

// Layer 1 of unified AnimSystem: pure C++17 Stage/Timeline Session Engine.
// Zero Group-0 special cases (every Stage playback group is a first-class
// AnimSession with id >= 1), zero pipe/at/hash string parsing, and zero IL2CPP
// dependencies so it can be unit-tested directly without Unity.
namespace EiemAnim {

class AnimTimelineEngine {
 public:
  StageGlobalSettings global{};
  std::map<std::string, StagePackagePrefs> packagePrefs;
  StageDraftState draft{};
  StageSlotChoiceCache choices{};
  std::map<AnimSessionId, AnimSession> sessions;
  uint64_t nextSessionUid = 1;
  std::map<StageKey, uint32_t> nextDisplayIndex;
  uint64_t nextActivationOrder = 0;
  uint64_t visibilityRevision = 0;
  std::map<std::string, EiemVariables> stageScalarSamples;

  static bool IsValidStageSlotSource(const EiemControlProgram::Program::ActorSlot& slot,
                                     const std::string& rawSource,
                                     std::string& normalized) {
    normalized = rawSource;
    if (rawSource.rfind("author:", 0) == 0) {
      const auto ref = rawSource.substr(7);
      const auto full = ref.rfind("ActorPrefab", 0) == 0 ? ref : ("ActorPrefab" + ref);
      if (std::find(slot.allowAuthor.begin(), slot.allowAuthor.end(), ref) == slot.allowAuthor.end()) {
        if (std::find(slot.allowAuthor.begin(), slot.allowAuthor.end(), full) != slot.allowAuthor.end())
          normalized = "author:" + full;
        else if (slot.defaultSource == "author:" + full)
          normalized = slot.defaultSource;
      }
    }
    return normalized.empty() || normalized == "none" || normalized == "hidden" ||
           (!slot.defaultSource.empty() && normalized == slot.defaultSource) ||
           (slot.allowSquad &&
            (normalized == "squad:0" || normalized == "squad:1" || normalized == "squad:2" || normalized == "squad:3")) ||
           (normalized.rfind("author:", 0) == 0 &&
            std::find(slot.allowAuthor.begin(), slot.allowAuthor.end(), normalized.substr(7)) != slot.allowAuthor.end()) ||
           (slot.allowGame && normalized.rfind("game:", 0) == 0 && normalized.size() > 5 &&
            normalized.size() <= 260 && normalized.find('\\') == std::string::npos &&
            normalized.find("..") == std::string::npos);
  }

  // ── Package & Global Preference Helpers ──
  bool CameraEnabled(const std::string& pkgId) const noexcept {
    if (auto it = packagePrefs.find(pkgId); it != packagePrefs.end() && it->second.hasCameraOverride)
      return it->second.cameraEnabled;
    return global.defaultCameraEnabled;
  }
  StageMode PackageStageMode(const std::string& pkgId) const noexcept {
    if (auto it = packagePrefs.find(pkgId); it != packagePrefs.end() && it->second.hasModeOverride)
      return it->second.nextGroupMode;
    return global.defaultStageMode;
  }
  bool PackageIsReplaceMode(const std::string& pkgId) const noexcept {
    return PackageStageMode(pkgId) == StageMode::Replace;
  }
  bool PackageFollowMainActor(const std::string& pkgId) const noexcept {
    if (!PackageIsReplaceMode(pkgId)) return false;
    if (auto it = packagePrefs.find(pkgId); it != packagePrefs.end()) return it->second.followMainActor;
    return true;
  }
  bool SessionFollowMainActor(const AnimSession& s) const noexcept {
    if (!s.stage || s.stage->mode != StageMode::Replace) return false;
    if (auto it = packagePrefs.find(s.package); it != packagePrefs.end()) return it->second.followMainActor;
    return s.stage->followMainActor;
  }
  bool AudioEnabled(const std::string& pkgId) const noexcept {
    if (auto it = packagePrefs.find(pkgId); it != packagePrefs.end()) return it->second.audioEnabled;
    return true;
  }
  double AudioVolume(const std::string& pkgId) const noexcept {
    if (auto it = packagePrefs.find(pkgId); it != packagePrefs.end())
      return std::clamp(it->second.audioVolume, 0.0, 2.0);
    return 1.0;
  }
  std::string SelectedTimeline(const std::string& pkgId) const {
    if (auto it = packagePrefs.find(pkgId); it != packagePrefs.end()) return it->second.selectedTimeline;
    return {};
  }

  // ── Session Lookup Helpers ──
  AnimSession* FindSession(AnimSessionId id) noexcept {
    auto it = sessions.find(id);
    return it == sessions.end() ? nullptr : &it->second;
  }
  const AnimSession* FindSession(AnimSessionId id) const noexcept {
    auto it = sessions.find(id);
    return it == sessions.end() ? nullptr : &it->second;
  }
  const AnimSession* ResolveMaster(const AnimSession& s) const noexcept {
    if (!s.syncMaster) return &s;
    if (auto* m = FindSession(*s.syncMaster)) {
      return m->syncMaster ? FindSession(*m->syncMaster) : m;
    }
    return &s;
  }
  std::string EffectiveTimelineId(const AnimSession& s) const {
    if (s.syncMaster) {
      if (const auto* m = ResolveMaster(s); m && m != &s) return m->timelineId;
    }
    return s.timelineId;
  }
  const AnimClock& EffectiveClock(const AnimSession& s) const noexcept {
    if (s.syncMaster) {
      if (const auto* m = ResolveMaster(s); m && m != &s) return m->clock;
    }
    return s.clock;
  }
  void TouchActivation(AnimSessionId id) noexcept {
    if (auto* s = FindSession(id)) s->activationOrder = ++nextActivationOrder;
  }
  bool HasAnyStageSessions() const noexcept {
    for (const auto& [id, s] : sessions)
      if (s.kind == SessionKind::StageGroup && s.stage) return true;
    return false;
  }
  bool HasSessionsForPackage(const std::string& pkgId) const noexcept {
    for (const auto& [id, s] : sessions)
      if (s.kind == SessionKind::StageGroup && s.package == pkgId) return true;
    return false;
  }
  size_t CountSessionsForStage(const std::string& pkgId, const std::string& stageId) const noexcept {
    size_t n = 0;
    for (const auto& [id, s] : sessions)
      if (s.kind == SessionKind::StageGroup && s.stage && s.package == pkgId && s.stage->stageId == stageId) ++n;
    return n;
  }
  AnimSessionId FindActiveMasterForStage(const std::string& pkgId, const std::string& stageId) const noexcept {
    AnimSessionId best{};
    uint64_t bestAct = 0;
    for (const auto& [id, s] : sessions) {
      if (s.kind != SessionKind::StageGroup || !s.stage) continue;
      if (s.package != pkgId || s.stage->stageId != stageId) continue;
      if (s.syncMaster.has_value()) continue;
      if (!best || s.activationOrder >= bestAct) {
        best = id;
        bestAct = s.activationOrder;
      }
    }
    return best;
  }
  bool IsSameTimelineAudible(const std::string& pkgId, const std::string& stageId,
                             const std::string& timelineId, AnimSessionId excludeId = {}) const noexcept {
    if (timelineId.empty()) return false;
    for (const auto& [id, s] : sessions) {
      if (id == excludeId || s.kind != SessionKind::StageGroup || !s.stage) continue;
      if (s.package != pkgId || s.stage->stageId != stageId) continue;
      if (s.syncMaster.has_value()) continue;  // synced children don't emit independent audio
      if (s.timelineId == timelineId && s.audioEnabled) return true;
    }
    return false;
  }
  bool IsPackageWaitingForLead(const std::string& pkgId) const noexcept {
    bool anySession = false;
    for (const auto& [id, s] : sessions) {
      if (s.kind != SessionKind::StageGroup || !s.stage || s.package != pkgId) continue;
      anySession = true;
      if (!s.stage->waitingForLead) return false;
    }
    return anySession;
  }

  static double ComputeTimelineDuration(const EiemDirectory::Package& pkg,
                                        const EiemShapeAnimation::Player* player,
                                        const AnimSession& session,
                                        const std::string& timelineId) noexcept {
    if (!pkg.program) return 0.0;
    auto tlIt = pkg.program->timelines.find(timelineId);
    if (tlIt == pkg.program->timelines.end()) return 0.0;
    const std::string defaultProf = player ? player->activeProfile : std::string{};
    double duration = 0.0;
    for (const auto& raw : tlIt->second.clips) {
      const auto cid = pkg.program->ResolvePlaybackId(raw, defaultProf);
      if (auto cIt = pkg.shapeAnimations.find(cid); cIt != pkg.shapeAnimations.end())
        duration = (std::max)(duration, cIt->second.duration);
    }
    for (const auto& [sId, raw] : tlIt->second.slotClips) {
      std::string prof = defaultProf;
      if (session.stage) {
        if (auto slIt = session.stage->slots.find(sId);
            slIt != session.stage->slots.end() && !slIt->second.rigProfile.empty())
          prof = slIt->second.rigProfile;
      }
      const auto cid = pkg.program->ResolvePlaybackId(raw, prof);
      if (auto cIt = pkg.shapeAnimations.find(cid); cIt != pkg.shapeAnimations.end())
        duration = (std::max)(duration, cIt->second.duration);
    }
    return duration;
  }

  // ── Session Creation (Zero Group 0!) ──
  struct CreateStageOptions {
    std::string timelineId;
    bool syncToActive = false;
    StageMode mode = StageMode::Replace;
    bool followMainActor = true;
    bool pendingPlacement = false;
    bool autoGizmo = false;
    bool hasExplicitTransform = false;
    StageGroupTransform explicitTransform{};
    uint64_t controlsRev = 0;
  };

  static std::string ResolveSourceShortCode(const std::string& src,
                                            const std::array<std::string, 4>* squadShortCodes = nullptr) {
    if (src.rfind("game:", 0) == 0) {
      return EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(src.substr(5)));
    }
    if (src.rfind("squad:", 0) == 0) {
      const int idx = std::atoi(src.c_str() + 6);
      if (squadShortCodes && idx >= 0 && idx < 4 && !(*squadShortCodes)[size_t(idx)].empty()) {
        return (*squadShortCodes)[size_t(idx)];
      }
      if (idx >= 0) return "squad:" + std::to_string(idx);
    }
    return {};
  }

  AnimSessionId CreateStageSession(const EiemDirectory::Package& pkg,
                                   const std::string& stageId,
                                   const CreateStageOptions& opts,
                                   const EiemShapeAnimation::Player* player = nullptr,
                                   const std::vector<std::string>& primaryAutoFill = {},
                                   const std::vector<std::string>& fallbackAutoFill = {},
                                   const std::array<std::string, 4>* squadShortCodes = nullptr) {
    if (!pkg.program) return {};
    auto stIt = pkg.program->stages.find(stageId);
    if (stIt == pkg.program->stages.end()) return {};
    const auto& stDef = stIt->second;
    if (stDef.maxGroups > 0 && CountSessionsForStage(pkg.id, stageId) >= size_t(stDef.maxGroups))
      return {};

    std::string tlId = opts.timelineId;
    if (tlId.empty() || !pkg.program->timelines.count(tlId) ||
        pkg.program->timelines.at(tlId).stage != stageId) {
      for (const auto& [tid, tdef] : pkg.program->timelines) {
        if (tdef.stage == stageId) { tlId = tid; break; }
      }
    }
    if (tlId.empty() || !pkg.program->timelines.count(tlId)) return {};

    // Collect currently used character short codes across ALL active StageGroup sessions
    // (resolving both "game:<code/stem>" and "squad:0..3") so Free-Mode Group 2+ automatically
    // populates distinct non-duplicate characters instead of cloning Group 1.
    std::map<std::string, int> activeShortCounts;
    std::set<std::string> usedAllRaw;
    for (const auto& [sid, existing] : sessions) {
      if (existing.kind != SessionKind::StageGroup || !existing.stage) continue;
      for (const auto& [slId, slState] : existing.stage->slots) {
        if (slState.source.empty() || slState.source == "none" || slState.source == "hidden") continue;
        usedAllRaw.insert(slState.source);
        const std::string sc = ResolveSourceShortCode(slState.source, squadShortCodes);
        if (!sc.empty()) ++activeShortCounts[sc];
      }
    }

    auto isShortUsed = [&](const std::string& src, const std::set<std::string>& localShorts) -> bool {
      const std::string sc = ResolveSourceShortCode(src, squadShortCodes);
      if (!sc.empty()) {
        if (localShorts.count(sc)) return true;
        auto it = activeShortCounts.find(sc);
        return it != activeShortCounts.end() && it->second > 0;
      }
      return usedAllRaw.count(src) != 0;
    };

    // Inspect drafted sources. In Free mode, if a drafted character is already active in an
    // existing group, skip the colliding draft so Group 2+ auto-fills a distinct character
    // (while still honoring explicit non-colliding draft picks and preserving Group 1's draft).
    std::vector<std::optional<std::string>> drafted(stDef.slots.size());
    std::vector<std::optional<std::string>> collidingDraftFallback(stDef.slots.size());
    std::set<std::string> sessionReservedShorts;
    for (size_t i = 0; i < stDef.slots.size(); ++i) {
      const auto& sId = stDef.slots[i];
      auto defIt = pkg.program->actorSlots.find(sId);
      if (defIt == pkg.program->actorSlots.end() || !defIt->second.IsHumanActor()) continue;
      const StageDraftSlotKey dk{pkg.id, stageId, sId};
      if (auto dIt = draft.slots.find(dk); dIt != draft.slots.end() && !dIt->second.source.empty()) {
        std::string norm;
        if (IsValidStageSlotSource(defIt->second, dIt->second.source, norm)) {
          const bool allowAutoPick = defIt->second.allowGame && defIt->second.defaultSource.rfind("author:", 0) != 0;
          const bool isBlankChoice = (norm == "none" || norm == "hidden");
          const bool collides = (opts.mode == StageMode::Free) && allowAutoPick && !isBlankChoice &&
                                isShortUsed(norm, sessionReservedShorts);
          if (collides) {
            collidingDraftFallback[i] = norm;
          } else {
            drafted[i] = norm;
            if (!isBlankChoice) {
              usedAllRaw.insert(norm);
              const std::string sc = ResolveSourceShortCode(norm, squadShortCodes);
              if (!sc.empty()) {
                sessionReservedShorts.insert(sc);
                ++activeShortCounts[sc];
              }
            }
          }
        }
      }
    }

    AnimSession session;
    session.id = AnimSessionId{nextSessionUid++};
    session.kind = SessionKind::StageGroup;
    session.package = pkg.id;
    session.controlsRev = opts.controlsRev;

    StageSessionState stState;
    stState.stageId = stageId;
    stState.displayIndex = ++nextDisplayIndex[{pkg.id, stageId}];
    stState.mode = opts.mode;
    stState.followMainActor = opts.followMainActor;
    stState.pendingPlacement = opts.pendingPlacement;
    if (opts.hasExplicitTransform) {
      stState.transform = opts.explicitTransform;
    } else if (opts.mode == StageMode::Replace) {
      if (auto tfIt = draft.defaultTransforms.find({pkg.id, stageId});
          tfIt != draft.defaultTransforms.end()) {
        stState.transform = tfIt->second;
      }
    }

    for (size_t i = 0; i < stDef.slots.size(); ++i) {
      const auto& sId = stDef.slots[i];
      auto defIt = pkg.program->actorSlots.find(sId);
      if (defIt == pkg.program->actorSlots.end()) continue;
      StageSlotRuntimeState slotState;
      slotState.source = defIt->second.defaultSource;
      if (!defIt->second.IsHumanActor()) {
        // Prop / attachment slots always start with their authored default source.
      } else if (drafted[i].has_value()) {
        slotState.source = *drafted[i];
      } else if (defIt->second.allowGame && defIt->second.defaultSource.rfind("author:", 0) != 0) {
        auto tryPickUnused = [&](const std::vector<std::string>& pool) -> bool {
          for (const auto& cand : pool) {
            std::string norm;
            if (!isShortUsed(cand, sessionReservedShorts) && IsValidStageSlotSource(defIt->second, cand, norm)) {
              slotState.source = norm;
              return true;
            }
          }
          return false;
        };
        auto tryPickLeastUsed = [&](const std::vector<std::string>& pool) -> bool {
          std::string bestNorm;
          int bestCount = (std::numeric_limits<int>::max)();
          for (const auto& cand : pool) {
            const std::string sc = ResolveSourceShortCode(cand, squadShortCodes);
            if (!sc.empty() && sessionReservedShorts.count(sc)) continue;
            std::string norm;
            if (!IsValidStageSlotSource(defIt->second, cand, norm)) continue;
            int cnt = 0;
            if (!sc.empty()) {
              if (auto it = activeShortCounts.find(sc); it != activeShortCounts.end()) cnt = it->second;
            }
            if (cnt < bestCount) {
              bestCount = cnt;
              bestNorm = norm;
              if (cnt == 0) break;
            }
          }
          if (!bestNorm.empty()) {
            slotState.source = bestNorm;
            return true;
          }
          return false;
        };
        bool picked = tryPickUnused(primaryAutoFill) || tryPickUnused(fallbackAutoFill);
        if (!picked) picked = tryPickLeastUsed(primaryAutoFill) || tryPickLeastUsed(fallbackAutoFill);
        if (!picked && collidingDraftFallback[i].has_value()) slotState.source = *collidingDraftFallback[i];
        usedAllRaw.insert(slotState.source);
        const std::string sc = ResolveSourceShortCode(slotState.source, squadShortCodes);
        if (!sc.empty()) {
          sessionReservedShorts.insert(sc);
          ++activeShortCounts[sc];
        }
      } else {
        usedAllRaw.insert(slotState.source);
        const std::string sc = ResolveSourceShortCode(slotState.source, squadShortCodes);
        if (!sc.empty()) {
          sessionReservedShorts.insert(sc);
          ++activeShortCounts[sc];
        }
      }
      const StageDraftSlotKey dk{pkg.id, stageId, sId};
      if (auto dIt = draft.slots.find(dk); dIt != draft.slots.end() && dIt->second.visible.has_value()) {
        slotState.visible = *dIt->second.visible;
        slotState.hasVisibilityOverride = true;
      }
      stState.slots.emplace(sId, std::move(slotState));
    }
    stState.visibilityRev = ++visibilityRevision;
    session.stage = std::move(stState);

    const AnimSessionId masterId = opts.syncToActive ? FindActiveMasterForStage(pkg.id, stageId) : AnimSessionId{};
    if (masterId) {
      const auto& master = sessions.at(masterId);
      session.syncMaster = masterId;
      session.timelineId = master.timelineId;
      session.clock = master.clock;
      session.audioEnabled = false;  // Synced child never duplicates master's audio
    } else {
      const auto& tlDef = pkg.program->timelines.at(tlId);
      session.timelineId = tlId;
      session.clock.time = 0.0;
      session.clock.duration = ComputeTimelineDuration(pkg, player, session, tlId);
      session.clock.speed = 1.0;
      session.clock.hasCustomSpeed = false;
      session.clock.paused = opts.pendingPlacement;
      session.clock.loop = tlDef.loop;
      session.clock.seekPending = true;
      session.clock.audioSynced = false;
      session.clock.resetGeneration = 1;
      session.audioEnabled = !IsSameTimelineAudible(pkg.id, stageId, tlId, session.id);
    }
    session.audioVolume = 1.0;
    session.activationOrder = ++nextActivationOrder;

    const AnimSessionId newId = session.id;
    sessions.emplace(newId, std::move(session));
    packagePrefs[pkg.id].selectedTimeline = tlId;
    if (opts.autoGizmo) global.gizmoTarget = newId;
    return newId;
  }

  // ── Session Removal with Automatic Sync-Child Promotion ──
  bool RemoveStageSession(AnimSessionId id) noexcept {
    auto it = sessions.find(id);
    if (it == sessions.end()) return false;
    const AnimSession removed = it->second;
    sessions.erase(it);

    // Promote lowest-displayIndex synced child if this session was a syncMaster!
    AnimSessionId promoted{};
    uint32_t lowestIdx = UINT32_MAX;
    for (auto& [cid, child] : sessions) {
      if (child.syncMaster && *child.syncMaster == id) {
        const uint32_t dIdx = child.stage ? child.stage->displayIndex : UINT32_MAX;
        if (!promoted || dIdx < lowestIdx) {
          promoted = cid;
          lowestIdx = dIdx;
        }
      }
    }
    if (promoted) {
      auto& master = sessions.at(promoted);
      master.syncMaster.reset();
      master.timelineId = removed.timelineId;
      master.clock = removed.clock;
      master.clock.seekPending = true;
      master.clock.audioSynced = false;
      master.controlsRev = ~uint64_t(0);
      master.audioEnabled = removed.audioEnabled;
      for (auto& [cid, child] : sessions) {
        if (cid != promoted && child.syncMaster && *child.syncMaster == id) {
          child.syncMaster = promoted;
        }
      }
    }

    if (global.gizmoTarget && *global.gizmoTarget == id) global.gizmoTarget.reset();
    if (global.cameraSessionOverride && *global.cameraSessionOverride == id) global.cameraSessionOverride.reset();
    ++visibilityRevision;
    return true;
  }

  size_t RemoveSessionsForStage(const std::string& pkgId, const std::string& stageId) noexcept {
    std::vector<AnimSessionId> victims;
    for (const auto& [id, s] : sessions) {
      if (s.kind == SessionKind::StageGroup && s.stage && s.package == pkgId && s.stage->stageId == stageId)
        victims.push_back(id);
    }
    for (auto id : victims) RemoveStageSession(id);
    return victims.size();
  }

  size_t RemoveSessionsForTimeline(const std::string& pkgId, const std::string& timelineId) noexcept {
    std::vector<AnimSessionId> victims;
    for (const auto& [id, s] : sessions) {
      if (s.kind != SessionKind::StageGroup || s.package != pkgId) continue;
      if (EffectiveTimelineId(s) == timelineId) victims.push_back(id);
    }
    for (auto id : victims) RemoveStageSession(id);
    return victims.size();
  }

  void StopAllStageSessions() noexcept {
    stageScalarSamples.clear();
    std::vector<AnimSessionId> victims;
    for (const auto& [id, s] : sessions)
      if (s.kind == SessionKind::StageGroup) victims.push_back(id);
    for (auto id : victims) sessions.erase(id);
    global.gizmoTarget.reset();
    global.cameraSessionOverride.reset();
    ++visibilityRevision;
  }

  // ── Per-Session Playback Operations ──
  bool ConfirmPlacement(AnimSessionId id) noexcept {
    auto* s = FindSession(id);
    if (!s || !s->stage) return false;
    bool changed = false;
    if (s->stage->pendingPlacement) {
      s->stage->pendingPlacement = false;
      s->clock.paused = false;
      s->clock.time = 0.0;
      s->clock.seekPending = true;
      s->clock.audioSynced = false;
      ++s->clock.resetGeneration;
      changed = true;
    }
    if (global.gizmoTarget && *global.gizmoTarget == id) {
      global.gizmoTarget.reset();
      changed = true;
    }
    if (changed) TouchActivation(id);
    return changed;
  }

  bool TogglePause(AnimSessionId id) noexcept {
    auto* s = FindSession(id);
    if (!s || !s->stage) return false;
    if (s->stage->pendingPlacement) return ConfirmPlacement(id);
    AnimSession* target = s;
    if (s->syncMaster) {
      if (auto* m = FindSession(*s->syncMaster)) target = m;
    }
    target->clock.paused = !target->clock.paused;
    TouchActivation(id);
    return true;
  }

  bool SetPaused(AnimSessionId id, bool paused) noexcept {
    auto* s = FindSession(id);
    if (!s || !s->stage) return false;
    if (!paused && s->stage->pendingPlacement) return ConfirmPlacement(id);
    AnimSession* target = s;
    if (s->syncMaster) {
      if (auto* m = FindSession(*s->syncMaster)) target = m;
    }
    if (target->clock.paused == paused) return false;
    target->clock.paused = paused;
    if (!paused) TouchActivation(id);
    return true;
  }

  bool Seek(AnimSessionId id, double seconds) noexcept {
    if (!std::isfinite(seconds)) return false;
    auto* s = FindSession(id);
    if (!s || !s->stage) return false;
    AnimSession* target = s;
    if (s->syncMaster) {
      if (auto* m = FindSession(*s->syncMaster)) target = m;
    }
    target->clock.time = target->clock.duration > 0.0 ? std::clamp(seconds, 0.0, target->clock.duration) : 0.0;
    target->clock.seekPending = true;
    target->clock.audioSynced = false;
    TouchActivation(id);
    return true;
  }

  bool SetSpeed(AnimSessionId id, double speed) noexcept {
    if (!std::isfinite(speed) || speed <= 0.0) return false;
    auto* s = FindSession(id);
    if (!s || !s->stage) return false;
    AnimSession* target = s;
    if (s->syncMaster) {
      if (auto* m = FindSession(*s->syncMaster)) target = m;
    }
    target->clock.speed = std::clamp(speed, 0.1, 4.0);
    target->clock.hasCustomSpeed = true;
    return true;
  }

  bool SelectTimeline(AnimSessionId id, const EiemDirectory::Package& pkg,
                      const std::string& timelineId, const EiemShapeAnimation::Player* player = nullptr) {
    auto* s = FindSession(id);
    if (!s || !s->stage || !pkg.program || s->package != pkg.id) return false;
    const std::string& stageId = s->stage->stageId;
    if (timelineId.empty()) {
      // Sync to another active independent session on the same stage if one exists.
      AnimSessionId best{};
      uint64_t bestAct = 0;
      for (const auto& [oid, other] : sessions) {
        if (oid == id || other.kind != SessionKind::StageGroup || !other.stage) continue;
        if (other.package == pkg.id && other.stage->stageId == stageId && !other.syncMaster.has_value()) {
          if (!best || other.activationOrder >= bestAct) { best = oid; bestAct = other.activationOrder; }
        }
      }
      if (!best) return false;
      if (s->syncMaster && *s->syncMaster == best) return false;
      s->syncMaster = best;
      s->timelineId = sessions.at(best).timelineId;
      s->clock = sessions.at(best).clock;
      s->audioEnabled = false;
      // Flatten any existing children synced to `id` directly onto `best` so sync graphs stay 1-hop.
      for (auto& [cid, child] : sessions) {
        if (cid != id && cid != best && child.syncMaster && *child.syncMaster == id) {
          child.syncMaster = best;
          child.timelineId = s->timelineId;
          child.clock = s->clock;
        }
      }
      return true;
    }
    auto tlIt = pkg.program->timelines.find(timelineId);
    if (tlIt == pkg.program->timelines.end() || tlIt->second.stage != stageId) return false;
    const bool wasPending = s->stage->pendingPlacement;
    const bool changed = s->syncMaster.has_value() || s->timelineId != timelineId || wasPending;
    if (!changed) return false;
    s->syncMaster.reset();
    s->timelineId = timelineId;
    s->stage->pendingPlacement = false;
    if (wasPending && global.gizmoTarget && *global.gizmoTarget == id) global.gizmoTarget.reset();
    s->clock.time = 0.0;
    s->clock.duration = ComputeTimelineDuration(pkg, player, *s, timelineId);
    s->clock.paused = false;
    s->clock.loop = tlIt->second.loop;
    s->clock.seekPending = true;
    s->clock.audioSynced = false;
    ++s->clock.resetGeneration;
    s->audioEnabled = !IsSameTimelineAudible(pkg.id, stageId, timelineId, id);
    s->activationOrder = ++nextActivationOrder;
    packagePrefs[pkg.id].selectedTimeline = timelineId;
    return true;
  }

  // Resolve the active Stage session (gizmo target first, else highest activationOrder).
  AnimSessionId ResolveActiveStageSession(
      bool preferTransformable,
      const std::function<bool(const AnimSession&)>& isTransformableFn = nullptr) const noexcept {
    auto eligible = [&](const AnimSession& s) -> bool {
      if (s.kind != SessionKind::StageGroup || !s.stage) return false;
      if (preferTransformable && isTransformableFn && !isTransformableFn(s)) return false;
      return true;
    };
    if (global.gizmoTarget) {
      if (const auto* s = FindSession(*global.gizmoTarget); s && eligible(*s)) return s->id;
    }
    AnimSessionId best{};
    uint64_t bestAct = 0;
    for (const auto& [id, s] : sessions) {
      if (!eligible(s)) continue;
      if (!best || s.activationOrder >= bestAct) {
        best = id;
        bestAct = s.activationOrder;
      }
    }
    return best;
  }

  // ── Unified Clock Advance (ONE loop for ALL Stage sessions!) ──
  void AdvanceStageSessions(double elapsed,
                            const std::map<std::string, const EiemDirectory::Package*>& owners,
                            const std::map<std::string, EiemShapeAnimation::Player>& players,
                            const std::map<std::string, EiemVariables>& effectiveValues,
                            uint64_t controlsRev,
                            bool storyActive,
                            bool loadingNow,
                            bool& outTicked,
                            bool& outFinished,
                            std::set<std::string>& outScalarChangedPkgs) {
    outTicked = false;
    outFinished = false;
    if (sessions.empty()) return;

    std::vector<AnimSessionId> finishedIds;
    for (auto& [id, s] : sessions) {
      if (s.kind != SessionKind::StageGroup || !s.stage || s.syncMaster.has_value()) continue;
      auto oIt = owners.find(s.package);
      if (oIt == owners.end() || !oIt->second || !oIt->second->program) continue;
      const auto& pkg = *oIt->second;
      auto stIt = pkg.program->stages.find(s.stage->stageId);
      auto tlIt = pkg.program->timelines.find(s.timelineId);
      if (stIt == pkg.program->stages.end() || tlIt == pkg.program->timelines.end()) continue;
      const bool isReplace = (s.stage->mode == StageMode::Replace);
      if (storyActive &&
          stIt->second.EffectiveInStory(isReplace) == EiemControlProgram::Program::Stage::StoryPolicy::Yield)
        continue;

      const EiemShapeAnimation::Player* playerPtr = nullptr;
      if (auto pIt = players.find(pkg.id); pIt != players.end()) playerPtr = &pIt->second;

      if (s.controlsRev != controlsRev || s.clock.duration <= 0.0) {
        s.clock.duration = ComputeTimelineDuration(pkg, playerPtr, s, s.timelineId);
        s.clock.loop = tlIt->second.loop;
        if (s.clock.duration > 0.0) s.clock.time = std::clamp(s.clock.time, 0.0, s.clock.duration);
        s.controlsRev = controlsRev;
      }

      const bool synced = std::exchange(s.clock.audioSynced, false);
      const bool wasSeeking = std::exchange(s.clock.seekPending, false);
      if (!s.clock.paused && !s.stage->waitingForLead && !s.stage->pendingPlacement &&
          !loadingNow && s.clock.duration > 0.0) {
        if (!synced && !wasSeeking && elapsed > 0.0) {
          double speed = s.clock.hasCustomSpeed ? s.clock.speed : 1.0;
          if (!s.clock.hasCustomSpeed && playerPtr) {
            if (const auto* leader = playerPtr->TimelineLeaderClip(pkg, s.timelineId);
                leader && !leader->speedVariable.empty()) {
              if (auto evIt = effectiveValues.find(pkg.id); evIt != effectiveValues.end()) {
                if (auto vIt = evIt->second.find(leader->speedVariable);
                    vIt != evIt->second.end() && std::isfinite(vIt->second) && vIt->second > 0.0)
                  speed = vIt->second;
              }
            }
            s.clock.speed = speed;
          }
          s.clock.time += elapsed * speed;
          outTicked = true;
          outScalarChangedPkgs.insert(pkg.id);
        } else if (synced) {
          outTicked = true;
          outScalarChangedPkgs.insert(pkg.id);
        }
        if (s.clock.loop) {
          if (s.clock.time >= s.clock.duration) s.clock.time = std::fmod(s.clock.time, s.clock.duration);
        } else if (s.clock.time >= s.clock.duration) {
          finishedIds.push_back(id);
          outScalarChangedPkgs.insert(pkg.id);
        }
      }
    }

    // Mirror master clocks onto synced children.
    for (auto& [id, s] : sessions) {
      if (s.kind != SessionKind::StageGroup || !s.syncMaster.has_value()) continue;
      if (const auto* m = FindSession(*s.syncMaster)) {
        s.timelineId = m->timelineId;
        s.clock = m->clock;
      }
    }

    for (auto id : finishedIds) {
      if (RemoveStageSession(id)) outFinished = true;
    }
  }

  // Evaluate scalar tracks ($shape, etc.) across all active Stage sessions for `pkg`
  // ordered ascending by activationOrder (highest-activation wins, zero Group-0 privilege).
  bool EvaluateStageScalars(const EiemDirectory::Package& pkg,
                            EiemShapeAnimation::Player& player,
                            EiemVariables& outValues) const {
    if (!pkg.program || sessions.empty()) return false;
    std::vector<const AnimSession*> active;
    for (const auto& [id, s] : sessions) {
      if (s.kind != SessionKind::StageGroup || !s.stage || s.package != pkg.id) continue;
      if (s.stage->pendingPlacement || s.stage->waitingForLead) continue;
      active.push_back(&s);
    }
    if (active.empty()) return false;
    std::stable_sort(active.begin(), active.end(), [](const AnimSession* a, const AnimSession* b) {
      return a->activationOrder < b->activationOrder;
    });
    bool anySampled = false;
    for (const auto* s : active) {
      const std::string tlId = EffectiveTimelineId(*s);
      auto tlIt = pkg.program->timelines.find(tlId);
      if (tlIt == pkg.program->timelines.end()) continue;
      const auto& clk = EffectiveClock(*s);
      for (const auto& raw : tlIt->second.clips) {
        const auto cid = pkg.program->ResolvePlaybackId(raw, player.activeProfile);
        auto cIt = pkg.shapeAnimations.find(cid);
        if (cIt == pkg.shapeAnimations.end() || cIt->second.tracks.empty()) continue;
        const double clipTime = (cIt->second.loop && cIt->second.duration > 0.0 && cIt->second.duration < clk.duration)
                                    ? std::fmod(clk.time, cIt->second.duration)
                                    : clk.time;
        if (player.SampleScalarsOverlay(cIt->second, clipTime, outValues)) anySampled = true;
      }
    }
    return anySampled;
  }

  // Only keyed tracks, before defaults/program evaluation. Updated with EffectiveValues,
  // never by re-sampling a timeline per material or renderer.
  void OverlayStageScalars(const EiemDirectory::Package& pkg, EiemShapeAnimation::Player& player,
                           EiemVariables& values) {
    if (sessions.empty() || !pkg.program || player.trackOwners.empty()) {
      if (!stageScalarSamples.empty()) stageScalarSamples.erase(pkg.id);
      return;
    }
    EiemVariables samples;
    try {
      if (!EvaluateStageScalars(pkg, player, samples)) {
        stageScalarSamples.erase(pkg.id);
        return;
      }
      for (const auto& [key, value] : samples) values[key] = value;
      stageScalarSamples.insert_or_assign(pkg.id, std::move(samples));
    } catch (...) {
      stageScalarSamples.erase(pkg.id);
      throw;
    }
  }

  void FillClockSnapshot(std::map<AnimSessionId, SessionClockSnapshot>& out) const {
    out.clear();
    for (const auto& [id, s] : sessions) {
      if (s.kind != SessionKind::StageGroup || !s.stage) continue;
      const auto& clk = EffectiveClock(s);
      out.emplace(id, SessionClockSnapshot{EffectiveTimelineId(s), clk.time, clk.duration, clk.speed, clk.paused});
    }
  }

  // ── F10 Hot-Reload Live Retention ──
  void MergeLive(const std::vector<EiemDirectory::Package>& nextGraph,
                 const std::map<std::string, const EiemDirectory::Package*>& prevById) {
    stageScalarSamples.clear();
    std::map<std::string, const EiemDirectory::Package*> nextById;
    for (const auto& p : nextGraph) nextById.emplace(p.id, &p);

    // 1. Prune packagePrefs for removed packages, sync INI defaults (unless user-overridden), and prune stale selectedTimeline.
    for (auto it = packagePrefs.begin(); it != packagePrefs.end();) {
      auto nIt = nextById.find(it->first);
      if (nIt == nextById.end()) {
        it = packagePrefs.erase(it);
        continue;
      }
      if (!it->second.selectedTimeline.empty() &&
          (!nIt->second->program || !nIt->second->program->timelines.count(it->second.selectedTimeline))) {
        it->second.selectedTimeline.clear();
      }
      ++it;
    }
    for (const auto& p : nextGraph) {
      if (!p.program) continue;
      auto& prefs = packagePrefs[p.id];
      if (prefs.selectedTimeline.empty() && !p.program->timelines.empty()) {
        prefs.selectedTimeline = p.program->timelines.begin()->first;
      }
      if (!prefs.modeFromUser) {
        bool foundLocalStage = false;
        for (const auto& [stageId, stage] : p.program->stages) {
          if (!stage.global) {
            prefs.nextGroupMode = (stage.mode == EiemControlProgram::Program::Stage::Mode::Free)
                                      ? StageMode::Free
                                      : StageMode::Replace;
            prefs.hasModeOverride = true;
            foundLocalStage = true;
            break;
          }
        }
        if (!foundLocalStage) {
          prefs.nextGroupMode = global.defaultStageMode;
          prefs.hasModeOverride = false;
        }
      }
    }

    // 2. Prune draft slots/transforms for removed stages/slots and normalize sources.
    for (auto it = draft.slots.begin(); it != draft.slots.end();) {
      auto nIt = nextById.find(it->first.package);
      if (nIt == nextById.end() || !nIt->second->program ||
          !nIt->second->program->stages.count(it->first.stageId)) {
        it = draft.slots.erase(it);
        continue;
      }
      auto slIt = nIt->second->program->actorSlots.find(it->first.slotId);
      if (slIt == nIt->second->program->actorSlots.end()) {
        it = draft.slots.erase(it);
        continue;
      }
      if (!it->second.source.empty()) {
        std::string norm;
        if (IsValidStageSlotSource(slIt->second, it->second.source, norm)) it->second.source = std::move(norm);
        else it->second.source.clear();
      }
      if (it->second.Empty()) it = draft.slots.erase(it);
      else ++it;
    }
    for (auto it = draft.defaultTransforms.begin(); it != draft.defaultTransforms.end();) {
      auto nIt = nextById.find(it->first.package);
      if (nIt == nextById.end() || !nIt->second->program ||
          !nIt->second->program->stages.count(it->first.stageId)) {
        it = draft.defaultTransforms.erase(it);
      } else {
        ++it;
      }
    }

    // 3. Prune per-slot choice overrides for removed packages/slots.
    for (auto it = choices.perSlotOverrides.begin(); it != choices.perSlotOverrides.end();) {
      auto nIt = nextById.find(it->first.package);
      if (nIt == nextById.end() || !nIt->second->program ||
          !nIt->second->program->actorSlots.count(it->first.slotId)) {
        it = choices.perSlotOverrides.erase(it);
      } else {
        ++it;
      }
    }

    // 4. Retain compatible live Stage sessions; remove sessions whose package/stage/timeline vanished
    //    (including synced children whose effective master timeline vanished so promotion never creates zombies).
    std::set<AnimSessionId> invalidSet;
    std::vector<AnimSessionId> invalidSessions;
    auto markInvalid = [&](AnimSessionId sid) {
      if (invalidSet.insert(sid).second) invalidSessions.push_back(sid);
    };
    for (auto& [id, s] : sessions) {
      if (s.kind != SessionKind::StageGroup || !s.stage) continue;
      auto nIt = nextById.find(s.package);
      auto pIt = prevById.find(s.package);
      if (nIt == nextById.end() || !nIt->second->program ||
          (pIt != prevById.end() && pIt->second->root != nIt->second->root)) {
        markInvalid(id);
        continue;
      }
      const auto& prog = *nIt->second->program;
      auto stIt = prog.stages.find(s.stage->stageId);
      if (stIt == prog.stages.end()) {
        markInvalid(id);
        continue;
      }
      const std::string effTl = EffectiveTimelineId(s);
      auto tlIt = prog.timelines.find(effTl);
      if (tlIt == prog.timelines.end() || tlIt->second.stage != s.stage->stageId) {
        markInvalid(id);
        continue;
      }
      // Refresh slot map against updated stage slots and validate rig profiles.
      std::map<std::string, StageSlotRuntimeState> nextSlots;
      for (const auto& sId : stIt->second.slots) {
        auto defIt = prog.actorSlots.find(sId);
        if (defIt == prog.actorSlots.end()) continue;
        StageSlotRuntimeState st;
        st.source = defIt->second.defaultSource;
        if (auto oldIt = s.stage->slots.find(sId); oldIt != s.stage->slots.end()) {
          std::string norm;
          if (IsValidStageSlotSource(defIt->second, oldIt->second.source, norm)) st.source = std::move(norm);
          if (!oldIt->second.rigProfile.empty()) {
            const bool profileValid = std::any_of(
                prog.rigProfiles.begin(), prog.rigProfiles.end(),
                [&](const auto& rp) { return rp.name == oldIt->second.rigProfile; });
            if (profileValid) st.rigProfile = oldIt->second.rigProfile;
          }
          st.visible = oldIt->second.visible;
          st.hasVisibilityOverride = oldIt->second.hasVisibilityOverride;
        }
        nextSlots.emplace(sId, std::move(st));
      }
      s.stage->slots = std::move(nextSlots);
      // Preserve waitingForLead if this Replace session is still configured to Wait for its lead.
      if (s.stage->mode != StageMode::Replace ||
          stIt->second.EffectiveMissingLead(true) != EiemControlProgram::Program::Stage::MissingLead::Wait) {
        s.stage->waitingForLead = false;
      }
      // Clear pendingPlacement / gizmoTarget if INI disabled effective allowTransform or gizmo on F10.
      const bool effAllowTf = stIt->second.EffectiveAllowTransform(s.stage->mode == StageMode::Replace);
      if (!effAllowTf || (!stIt->second.gizmo && s.stage->pendingPlacement)) {
        if (s.stage->pendingPlacement) {
          s.stage->pendingPlacement = false;
          s.clock.paused = false;
        }
        if (global.gizmoTarget && *global.gizmoTarget == id) global.gizmoTarget.reset();
      } else if (!stIt->second.gizmo && global.gizmoTarget && *global.gizmoTarget == id) {
        global.gizmoTarget.reset();
      }
      s.controlsRev = ~uint64_t(0);
    }
    // Enforce updated [Stage] max_groups limits by trimming excess surviving sessions (keep lowest displayIndex).
    std::map<StageKey, std::vector<std::pair<uint32_t, AnimSessionId>>> survivingByStage;
    for (const auto& [id, s] : sessions) {
      if (s.kind != SessionKind::StageGroup || !s.stage || invalidSet.count(id)) continue;
      survivingByStage[{s.package, s.stage->stageId}].push_back({s.stage->displayIndex, id});
    }
    for (auto& [sk, list] : survivingByStage) {
      auto nIt = nextById.find(sk.package);
      if (nIt == nextById.end() || !nIt->second->program) continue;
      auto stIt = nIt->second->program->stages.find(sk.stageId);
      if (stIt == nIt->second->program->stages.end() || stIt->second.maxGroups <= 0) continue;
      const size_t limit = size_t(stIt->second.maxGroups);
      if (list.size() <= limit) continue;
      std::sort(list.begin(), list.end());
      for (size_t i = limit; i < list.size(); ++i) markInvalid(list[i].second);
    }
    for (auto id : invalidSessions) RemoveStageSession(id);
    if (global.gizmoTarget && !sessions.count(*global.gizmoTarget)) global.gizmoTarget.reset();
    if (global.cameraSessionOverride && !sessions.count(*global.cameraSessionOverride))
      global.cameraSessionOverride.reset();
  }
};

}  // namespace EiemAnim

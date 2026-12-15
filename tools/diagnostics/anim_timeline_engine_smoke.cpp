#define NOMINMAX
#include <windows.h>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "eiem_anim_timeline_engine.h"
#include "eiem_control_panel.h"
#include "eiem_demand_generation_diff.h"
#include "eiem_entry_preferences.h"

namespace {

void Check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "[FAIL] " << msg << "\n";
    std::exit(1);
  }
}

EiemDirectory::Package MakeStagePackage(const std::string& id, uint32_t maxGroups = 4) {
  EiemDirectory::Package p;
  p.id = id;
  p.root = std::filesystem::temp_directory_path() / ("eff-anim-engine-" + id);
  p.defaults = {{"$scalar", 0.0}, {"$speed_a", 1.0}, {"$speed_b", 1.0}};

  EiemDirectory::ShapeAnimation clipA;
  clipA.id = "ClipA";
  clipA.duration = 4.0;
  clipA.loop = true;
  clipA.speedVariable = "$speed_a";
  clipA.tracks["$scalar"] = {0.0f, 1.0f};
  p.shapeAnimations.emplace(clipA.id, clipA);

  EiemDirectory::ShapeAnimation clipB;
  clipB.id = "ClipB";
  clipB.duration = 2.0;
  clipB.loop = false;
  clipB.speedVariable = "$speed_b";
  clipB.tracks["$scalar"] = {1.0f, 2.0f};
  p.shapeAnimations.emplace(clipB.id, clipB);

  auto prog = std::make_shared<EiemControlProgram::Program>();
  prog->scriptVersion = 3;
  EiemControlProgram::Program::ActorSlot lead;
  lead.id = "ActorSlotLead";
  lead.defaultSource = "squad:0";
  lead.allowSquad = true;
  lead.allowGame = true;
  EiemControlProgram::Program::ActorSlot comp;
  comp.id = "ActorSlotComp";
  comp.defaultSource = "game:chr_0005_chen";
  comp.allowSquad = true;
  comp.allowGame = true;
  prog->actorSlots.emplace(lead.id, lead);
  prog->actorSlots.emplace(comp.id, comp);

  EiemControlProgram::Program::Stage st;
  st.id = "StageMain";
  st.mode = EiemControlProgram::Program::Stage::Mode::Free;
  st.maxGroups = maxGroups;
  st.slots = {"ActorSlotLead", "ActorSlotComp"};
  prog->stages.emplace(st.id, st);

  EiemControlProgram::Program::Timeline tlA;
  tlA.stage = "StageMain";
  tlA.clips = {"ClipA"};
  tlA.loop = true;
  prog->timelines.emplace("TimelineA", tlA);

  EiemControlProgram::Program::Timeline tlB;
  tlB.stage = "StageMain";
  tlB.clips = {"ClipB"};
  tlB.loop = false;
  prog->timelines.emplace("TimelineB", tlB);

  p.program = prog;
  return p;
}

void TestSessionsAndSyncMasterPromotion() {
  using namespace EiemAnim;
  auto pkg = MakeStagePackage("DancePack", 4);
  EiemShapeAnimation::Player player;
  player.Prepare(pkg);
  AnimTimelineEngine eng;

  // Create master session #1 (displayIndex = 1, id >= 1, zero Group 0!)
  AnimTimelineEngine::CreateStageOptions opts;
  opts.timelineId = "TimelineA";
  opts.mode = StageMode::Free;
  opts.autoGizmo = true;
  const auto s1 = eng.CreateStageSession(pkg, "StageMain", opts, &player,
                                         {"game:chr_0003_endminf", "game:chr_0017_yvonne"});
  Check(bool(s1) && s1.value >= 1, "first stage session has id >= 1");
  Check(eng.sessions.at(s1).stage->displayIndex == 1, "first session displayIndex == 1");
  Check(eng.sessions.at(s1).audioEnabled, "first session defaults audible");
  Check(eng.global.gizmoTarget == std::optional<AnimSessionId>{s1}, "autoGizmo targets s1");

  // Create two synced children s2 (displayIndex=2) and s3 (displayIndex=3).
  opts.syncToActive = true;
  opts.autoGizmo = false;
  const auto s2 = eng.CreateStageSession(pkg, "StageMain", opts, &player,
                                         {"game:chr_0005_chen", "game:chr_0013_aglina"});
  const auto s3 = eng.CreateStageSession(pkg, "StageMain", opts, &player,
                                         {"game:chr_0016_laevat", "game:chr_0026_lastrite"});
  Check(bool(s2) && bool(s3), "synced children created");
  Check(eng.sessions.at(s2).syncMaster == std::optional<AnimSessionId>{s1}, "s2 syncs to s1");
  Check(eng.sessions.at(s3).syncMaster == std::optional<AnimSessionId>{s1}, "s3 syncs to s1");
  Check(!eng.sessions.at(s2).audioEnabled && !eng.sessions.at(s3).audioEnabled,
        "synced children do not duplicate audio");

  // Advance master clock (first tick clears initial seekPending=true; second tick advances by 1.0s) & evaluate scalars.
  std::map<std::string, const EiemDirectory::Package*> owners{{pkg.id, &pkg}};
  std::map<std::string, EiemShapeAnimation::Player> players{{pkg.id, player}};
  std::map<std::string, EiemVariables> vars{{pkg.id, pkg.defaults}};
  bool ticked = false, finished = false;
  std::set<std::string> scalarChanged;
  eng.AdvanceStageSessions(0.0, owners, players, vars, 1, false, false, ticked, finished, scalarChanged);
  eng.AdvanceStageSessions(1.0, owners, players, vars, 1, false, false, ticked, finished, scalarChanged);
  Check(ticked && !finished && scalarChanged.count(pkg.id) == 1, "AdvanceStageSessions advanced active master");
  Check(std::fabs(eng.sessions.at(s1).clock.time - 1.0) < 1e-6, "s1 time == 1.0");
  Check(std::fabs(eng.EffectiveClock(eng.sessions.at(s2)).time - 1.0) < 1e-6, "s2 follows s1 clock");

  EiemVariables scalarOut = pkg.defaults;
  eng.EvaluateStageScalars(pkg, players.at(pkg.id), scalarOut);
  Check(std::fabs(scalarOut.at("$scalar") - 0.25) < 1e-5, "EvaluateStageScalars sampled 1.0s/4.0s == 0.25");

  // FillClockSnapshot populates ALL sessions including synced children.
  std::map<AnimSessionId, SessionClockSnapshot> snaps;
  eng.FillClockSnapshot(snaps);
  Check(snaps.size() == 3 && std::fabs(snaps.at(s2).seconds - 1.0) < 1e-6,
        "FillClockSnapshot includes synced children with master time");

  // Remove master s1 -> lowest-displayIndex child s2 MUST be promoted cleanly!
  Check(eng.RemoveStageSession(s1), "RemoveStageSession(s1) succeeded");
  Check(!eng.FindSession(s1), "s1 erased");
  Check(!eng.global.gizmoTarget.has_value(), "gizmoTarget cleared on s1 removal");
  const auto* p2 = eng.FindSession(s2);
  const auto* p3 = eng.FindSession(s3);
  Check(p2 && !p2->syncMaster.has_value(), "s2 promoted to independent master");
  Check(std::fabs(p2->clock.time - 1.0) < 1e-6 && p2->clock.seekPending && p2->audioEnabled,
        "promoted s2 inherited master clock, seekPending, and audioEnabled");
  Check(p3 && p3->syncMaster == std::optional<AnimSessionId>{s2},
        "s3 re-pointed to newly promoted master s2");

  // Non-looping TimelineB finishes automatically on AdvanceStageSessions.
  Check(eng.SelectTimeline(s3, pkg, "TimelineB", &players.at(pkg.id)), "s3 switched to independent TimelineB");
  Check(!eng.sessions.at(s3).syncMaster.has_value() && eng.sessions.at(s3).timelineId == "TimelineB",
        "s3 detached from syncMaster onto TimelineB");
  scalarChanged.clear();
  eng.AdvanceStageSessions(0.0, owners, players, vars, 1, false, false, ticked, finished, scalarChanged);
  eng.AdvanceStageSessions(2.5, owners, players, vars, 1, false, false, ticked, finished, scalarChanged);
  Check(finished && !eng.FindSession(s3), "non-looping TimelineB auto-stopped at end");
  Check(eng.FindSession(s2) != nullptr, "unrelated looping s2 still alive");

  // Seek, Pause, Speed, StopAllStageSessions (F11 hide).
  Check(eng.Seek(s2, 2.5) && eng.sessions.at(s2).clock.seekPending &&
            std::fabs(eng.sessions.at(s2).clock.time - 2.5) < 1e-6,
        "Seek sets time and arms seekPending cleanly");
  Check(eng.TogglePause(s2) && eng.sessions.at(s2).clock.paused, "TogglePause pauses");
  Check(eng.TogglePause(s2) && !eng.sessions.at(s2).clock.paused, "TogglePause resumes");
  Check(eng.SetSpeed(s2, 2.0) && std::fabs(eng.sessions.at(s2).clock.speed - 2.0) < 1e-6, "SetSpeed updates");
  eng.StopAllStageSessions();
  Check(eng.sessions.empty(), "StopAllStageSessions clears all");
  std::cout << "PASS AnimTimelineEngine: zero Group-0, sync-child promotion, scalars, clocks, non-loop end & F11 stop\n";
}

void TestTypedCommandCoalescing() {
  using namespace EiemControlPanel;
  using namespace EiemAnim;
  Store store;
  const AnimSessionId s1{1};
  const AnimSessionId s2{2};

  // Continuous transform sliders (SetDx/SetDy/SetDz/SetYaw) MUST coalesce for same session+op.
  Command dx1{1, 1, Action::StageSessionTransformSet, "Mod", "", 1.0, {}, false,
              CmdStageTransform{s1, StageTransformOp::SetDx, 1.0}};
  Command dx2{1, 1, Action::StageSessionTransformSet, "Mod", "", 2.5, {}, false,
              CmdStageTransform{s1, StageTransformOp::SetDx, 2.5}};
  Check(Store::CanCoalesce(dx1, dx2), "SetDx coalesces on same session");
  Check(store.Submit(dx1) && store.Submit(dx2), "submit SetDx pair");
  auto drained = store.Drain();
  Check(drained.size() == 1 &&
            std::get<CmdStageTransform>(drained.front().payload).value == 2.5,
        "Store coalesced SetDx to latest value 2.5");

  // Discrete nudges MUST NOT coalesce!
  Command n1{1, 1, Action::StageSessionTransformSet, "Mod", "", 0.25, {}, false,
             CmdStageTransform{s1, StageTransformOp::NudgeForward, 0.25}};
  Command n2{1, 1, Action::StageSessionTransformSet, "Mod", "", 0.25, {}, false,
             CmdStageTransform{s1, StageTransformOp::NudgeForward, 0.25}};
  Check(!Store::CanCoalesce(n1, n2), "NudgeForward does NOT coalesce");
  Check(store.Submit(n1) && store.Submit(n2), "submit NudgeForward pair");
  drained = store.Drain();
  Check(drained.size() == 2, "Store preserved both discrete NudgeForward commands");

  // Different sessions MUST NOT coalesce sliders.
  Command seek1{1, 1, Action::StageSessionSeek, "Mod", "", 1.0, {}, false, CmdStageSessionSeek{s1, 1.0}};
  Command seek1b{1, 1, Action::StageSessionSeek, "Mod", "", 3.0, {}, false, CmdStageSessionSeek{s1, 3.0}};
  Command seek2{1, 1, Action::StageSessionSeek, "Mod", "", 4.0, {}, false, CmdStageSessionSeek{s2, 4.0}};
  Check(Store::CanCoalesce(seek1, seek1b) && !Store::CanCoalesce(seek1, seek2),
        "StageSessionSeek coalesces per-session only");

  // isInit flag isolation.
  Command initMix{0, 0, Action::AudioMixMode, "", "", 1.0, {}, true, {}};
  Command liveMix{0, 0, Action::AudioMixMode, "", "", 2.0, {}, false, {}};
  Check(!Store::CanCoalesce(initMix, liveMix), "isInit commands never coalesce with live commands");
  std::cout << "PASS Typed IPC CommandPayload coalescing: sliders coalesce, nudges preserved, per-session isolated\n";
}

void TestStageStateOneWayMigration() {
  const auto tmp = std::filesystem::temp_directory_path() / L"eff_anim_engine_migration_state.ini";
  const std::string legacyIni =
      "; EFF Mod ID: DancePack\n[Values]\n\n"
      "[Stage]\nmode=free\ncamera=0\nfollow=1\naudio=1\naudio_volume=0.8\n"
      "slot.StageMain.ActorSlotLead=game:chr_0003_endminf\n"
      "slot.ActorSlotLegacy=squad:1\n"
      "draft.StageMain.ActorSlotComp=game:chr_0017_yvonne\n"
      "draft_vis.StageMain.ActorSlotComp=0\n"
      "transform.StageMain=1.25,-0.5,2,45\n";
  EiemEntryPreferences::WriteText(tmp, legacyIni);
  const auto loaded = EiemEntryPreferences::ReadFull(tmp, "DancePack", true);
  Check(loaded.stage.mode == std::optional<std::string>("free"), "mode parsed");
  Check(loaded.stage.draftSlots.at({"StageMain", "ActorSlotLead"}) == "game:chr_0003_endminf",
        "legacy slot.Stage.Slot migrated into draftSlots");
  Check(loaded.stage.draftSlots.at({"", "ActorSlotLegacy"}) == "squad:1",
        "legacy bare slot.Slot migrated with empty stage");
  Check(loaded.stage.draftSlots.at({"StageMain", "ActorSlotComp"}) == "game:chr_0017_yvonne",
        "draft.Stage.Slot preserved");
  Check(loaded.stage.draftVisible.at({"StageMain", "ActorSlotComp"}) == false,
        "draft_vis parsed");
  Check(std::fabs(loaded.stage.transforms.at("StageMain").dx - 1.25f) < 1e-4f &&
            std::fabs(loaded.stage.transforms.at("StageMain").yawDeg - 45.f) < 1e-4f,
        "typed StageGroupTransform parsed");

  // Re-write and verify ZERO redundant slot. lines are emitted!
  EiemEntryPreferences::WriteFull(tmp, {}, loaded.stage, "DancePack");
  const auto rawBytes = EiemDirectory::Read(tmp);
  const std::string written(rawBytes.begin(), rawBytes.end());
  std::filesystem::remove(tmp);
  Check(written.find("\nslot.") == std::string::npos, "WriteFull emits zero legacy slot. lines");
  Check(written.find("draft.StageMain.ActorSlotLead=game:chr_0003_endminf") != std::string::npos,
        "WriteFull persists migrated slot cleanly under draft.");
  std::cout << "PASS StageState 1-way migration: legacy slot. -> draftSlots, clean write with zero slot. lines\n";
}

void TestLifecycleHotReloadAndTeardownRegressions() {
  using namespace EiemAnim;
  // 1. MergeLive: zombie synced child invalidation when master's timeline is deleted,
  //    maxGroups trimming, allowTransform/gizmo clearing pendingPlacement, INI mode sync,
  //    and deleted RigProfile clearing.
  {
    auto prevPkg = MakeStagePackage("HotPack", 4);
    {
      auto prevProg = std::make_shared<EiemControlProgram::Program>(*prevPkg.program);
      EiemRigProfile::Rule tallRule;
      tallRule.id = "RigProfileTall";
      tallRule.name = "Tall";
      prevProg->rigProfiles.push_back(tallRule);
      prevPkg.program = prevProg;
    }

    EiemShapeAnimation::Player player;
    player.Prepare(prevPkg);
    AnimTimelineEngine eng;
    eng.packagePrefs["HotPack"].nextGroupMode = StageMode::Free;
    eng.packagePrefs["HotPack"].hasModeOverride = true;
    eng.packagePrefs["HotPack"].modeFromUser = false;

    AnimTimelineEngine::CreateStageOptions opts;
    opts.timelineId = "TimelineA";
    opts.mode = StageMode::Free;
    opts.autoGizmo = true;
    opts.pendingPlacement = true;
    const auto master = eng.CreateStageSession(prevPkg, "StageMain", opts, &player);
    eng.sessions.at(master).stage->slots.at("ActorSlotLead").rigProfile = "Tall";

    // Synced child following TimelineA via master.
    AnimTimelineEngine::CreateStageOptions syncOpts;
    syncOpts.timelineId = "TimelineA";
    syncOpts.mode = StageMode::Free;
    syncOpts.syncToActive = true;
    const auto syncedChild = eng.CreateStageSession(prevPkg, "StageMain", syncOpts, &player);
    Check(eng.sessions.at(syncedChild).syncMaster == std::optional<AnimSessionId>{master},
          "syncedChild linked to master");

    // Two extra sessions on TimelineB (will test maxGroups trimming from 4 -> 1 + pendingPlacement/gizmo).
    AnimTimelineEngine::CreateStageOptions optsB;
    optsB.timelineId = "TimelineB";
    optsB.mode = StageMode::Free;
    optsB.autoGizmo = true;
    optsB.pendingPlacement = true;
    const auto b1 = eng.CreateStageSession(prevPkg, "StageMain", optsB, &player);
    const auto b2 = eng.CreateStageSession(prevPkg, "StageMain", optsB, &player);
    eng.sessions.at(b1).stage->slots.at("ActorSlotLead").rigProfile = "Tall";
    eng.global.gizmoTarget = b1;

    // Next generation: delete TimelineA, remove RigProfileTall, lower maxGroups=1,
    // disable allowTransform/gizmo, and switch INI stage default mode to Replace!
    auto nextPkg = MakeStagePackage("HotPack", 1);
    {
      auto nextProg = std::make_shared<EiemControlProgram::Program>(*nextPkg.program);
      nextProg->timelines.erase("TimelineA");
      nextProg->stages.at("StageMain").mode = EiemControlProgram::Program::Stage::Mode::Replace;
      nextProg->stages.at("StageMain").allowTransform = false;
      nextProg->stages.at("StageMain").gizmo = false;
      nextPkg.program = nextProg;
    }

    std::vector<EiemDirectory::Package> nextGraph{nextPkg};
    std::map<std::string, const EiemDirectory::Package*> prevMap{{"HotPack", &prevPkg}};
    eng.MergeLive(nextGraph, prevMap);

    Check(!eng.FindSession(master), "MergeLive removed master whose TimelineA was deleted");
    Check(!eng.FindSession(syncedChild),
          "MergeLive removed syncedChild instead of promoting zombie with deleted TimelineA");
    Check(eng.sessions.size() == 1 && eng.FindSession(b1) != nullptr && !eng.FindSession(b2),
          "MergeLive trimmed excess sessions to lowered maxGroups=1 (kept lowest displayIndex)");
    Check(!eng.sessions.at(b1).stage->pendingPlacement && !eng.sessions.at(b1).clock.paused,
          "MergeLive confirmed pendingPlacement when allowTransform=false");
    Check(!eng.global.gizmoTarget.has_value(), "MergeLive cleared gizmoTarget when gizmo=false");
    Check(eng.sessions.at(b1).stage->slots.at("ActorSlotLead").rigProfile.empty(),
          "MergeLive cleared deleted RigProfile from surviving slot");
    Check(eng.packagePrefs.at("HotPack").nextGroupMode == StageMode::Replace &&
              eng.packagePrefs.at("HotPack").hasModeOverride,
          "MergeLive synced edited INI [Stage] mode=replace when !modeFromUser");

    // Verify user-overridden mode is preserved across INI mode edits!
    eng.packagePrefs.at("HotPack").nextGroupMode = StageMode::Free;
    eng.packagePrefs.at("HotPack").modeFromUser = true;
    eng.MergeLive(nextGraph, prevMap);
    Check(eng.packagePrefs.at("HotPack").nextGroupMode == StageMode::Free,
          "MergeLive preserved user UI mode override when modeFromUser=true");
  }

  // 2. Player::RetainCompatible: partial timeline edit drops sibling clips (zero orphans),
  //    retains distinct multi-rig slot clips without clobbering, and prunes deleted RigProfile.
  {
    auto makeDualPkg = [](double clipBDuration, bool keepProfile) {
      EiemDirectory::Package p;
      p.id = "DualMod";
      p.root = std::filesystem::temp_directory_path() / "eff-dual-mod";
      const EiemAuthorBoneAnimation::TransformSample idPose{0, 0, 0, 0, 0, 0, 1, 1, 1, 1};
      EiemDirectory::ShapeAnimation cA;
      cA.id = "ClipLead";
      cA.duration = 4.0;
      cA.loop = true;
      cA.boneTracks.push_back({"GameRig", "Root/Hips", {idPose, idPose}, 0, 0});
      EiemDirectory::ShapeAnimation cB;
      cB.id = "ClipComp";
      cB.duration = clipBDuration;
      cB.loop = true;
      cB.boneTracks.push_back({"GameRig", "Root/Hips", {idPose, idPose}, 0, 0});
      p.shapeAnimations.emplace(cA.id, cA);
      p.shapeAnimations.emplace(cB.id, cB);

      auto prog = std::make_shared<EiemControlProgram::Program>();
      prog->scriptVersion = 3;
      if (keepProfile) {
        EiemRigProfile::Rule r;
        r.id = "RigProfileMedium";
        r.name = "Medium";
        prog->rigProfiles.push_back(r);
      }
      EiemControlProgram::Program::Timeline tl;
      tl.stage = "StageDuo";
      tl.loop = true;
      tl.clips = {"ClipLead", "ClipComp"};
      tl.slotClips = {{"SlotA", "ClipLead"}, {"SlotB", "ClipComp"}};
      prog->timelines.emplace("TlDuo", tl);
      p.program = prog;
      return p;
    };

    const auto prev = makeDualPkg(4.0, true);
    EiemShapeAnimation::Player oldPlayer;
    oldPlayer.Prepare(prev);
    oldPlayer.SetActiveProfile(prev, "Medium");
    oldPlayer.PlayTimeline(prev, "TlDuo");
    Check(oldPlayer.TimelinePlaying("TlDuo"), "initial dual timeline playing");

    // Case 2a: Identical reload retains BOTH multi-rig slot clips & timeline (no gameClip clobber!).
    {
      const auto sameNext = makeDualPkg(4.0, true);
      EiemShapeAnimation::Player nextPlayer;
      nextPlayer.Prepare(sameNext);
      nextPlayer.RetainCompatible(sameNext, prev, oldPlayer);
      Check(nextPlayer.TimelinePlaying("TlDuo"), "identical dual timeline retained");
      Check(nextPlayer.ActiveCount() == 0, "timeline clips remain timeline-owned (not standalone)");
      Check(nextPlayer.clips.at("ClipLead").playing && nextPlayer.clips.at("ClipComp").playing,
            "both multi-rig slot clips survived without StopId(gameClip) clobbering");
      Check(nextPlayer.activeProfile == "Medium", "valid activeProfile preserved");
    }

    // Case 2b: Edit 1 member (ClipComp duration 4.0 -> 5.0) & delete RigProfileMedium:
    //          TlDuo stops cleanly and ClipLead MUST NOT leak as an orphaned standalone clip!
    {
      const auto editedNext = makeDualPkg(5.0, false);
      EiemShapeAnimation::Player nextPlayer;
      nextPlayer.Prepare(editedNext);
      nextPlayer.RetainCompatible(editedNext, prev, oldPlayer);
      Check(!nextPlayer.TimelinePlaying("TlDuo"), "edited timeline stopped");
      Check(nextPlayer.ActiveCount() == 0 && !nextPlayer.clips.at("ClipLead").playing &&
                !nextPlayer.clips.at("ClipComp").playing,
            "sibling ClipLead did NOT leak as orphaned standalone clip");
      Check(nextPlayer.activeProfile.empty(), "deleted activeProfile cleared on F10");
    }
  }

  // 3. EiemDemandGenerationDiff::Compare: editing runtime-streamed .effanim/.ogg (controlOnlyFiles)
  //    marks delta.changed + controlOnlyPackages (zero full model reload!), while editing a mesh does not.
  {
    EiemDemandGenerationDiff::Mod a;
    a.root = "C:/mods/charA";
    a.resourceDeclarations = "DECL_V1";
    a.files = {{"mod.ini", "ini1"}, {"body.eiemmesh", "m1"}, {"dance1.effanim", "a1"}};
    a.controlOnlyFiles = {"dance1.effanim"};

    EiemDemandGenerationDiff::Mod b = a;
    b.files["mod.ini"] = "ini2";
    b.files["dance2.effanim"] = "a2";
    b.controlOnlyFiles.insert("dance2.effanim");

    const auto dAnim = EiemDemandGenerationDiff::Compare({{"CharA", a}}, {{"CharA", b}});
    Check(dAnim.changed && dAnim.modifiedPackages.count("CharA") && dAnim.controlOnlyPackages.count("CharA"),
          "adding .effanim qualifies as controlOnlyPackages (no full character reload)");

    EiemDemandGenerationDiff::Mod c = a;
    c.files["body.eiemmesh"] = "m2";
    const auto dMesh = EiemDemandGenerationDiff::Compare({{"CharA", a}}, {{"CharA", c}});
    Check(dMesh.changed && dMesh.modifiedPackages.count("CharA") && !dMesh.controlOnlyPackages.count("CharA"),
          "editing .eiemmesh does NOT qualify as controlOnlyPackages");
  }

  // 4. EiemEntryPreferences::Capture / CaptureStage preserve existing [Settings] on first save in session.
  {
    const auto dir = std::filesystem::temp_directory_path() / L"eff_prefs_lifecycle_test";
    std::filesystem::create_directories(dir);
    const auto modIni = dir / L"mod.ini";
    const auto stateIni = dir / L"state.ini";
    EiemEntryPreferences::WriteText(modIni, "[Mod]\nid=PrefsTestMod\n");
    EiemEntryPreferences::WriteText(stateIni,
        "; EFF Mod ID: PrefsTestMod\n[Values]\n\n[Settings]\nkey_switch_enabled=0\ngui_enabled=1\n");

    EiemDirectory::Package p;
    p.id = "PrefsTestMod";
    p.root = dir;
    p.defaults = {{"$v", 0.0}};
    p.persistent = {"$v"};
    p.controls.emplace("$v", EiemDirectory::Control{"V", 0.0, 1.0});
    auto prog = std::make_shared<EiemControlProgram::Program>();
    prog->scriptVersion = 3;
    EiemControlProgram::Program::Stage st;
    st.id = "Stage1";
    prog->stages.emplace(st.id, st);
    p.program = prog;

    EiemEntryPreferences store;
    EiemEntryPreferences::StageState stageState;
    stageState.mode = "free";
    // First CaptureStage in fresh Store (entry.owner != owner) must NOT wipe [Settings]!
    store.CaptureStage(p, {{"$v", 1.0}}, stageState);
    store.Flush([](const char*, ...) {}, true);
    const auto disk = EiemEntryPreferences::ReadFull(stateIni, "PrefsTestMod", true);
    Check(disk.settings.keySwitchEnabled == std::optional<bool>(false) &&
              disk.settings.guiEnabled == std::optional<bool>(true),
          "CaptureStage preserved pre-existing [Settings] from state.ini");
    Check(disk.stage.mode == std::optional<std::string>("free"), "CaptureStage persisted [Stage] mode");
    Check(std::fabs(disk.values.at("$v") - 1.0) < 1e-6, "CaptureStage persisted $v=1.0");
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
  }

  std::cout << "PASS Lifecycle hot-reload regressions: MergeLive, RetainCompatible, controlOnlyFiles & state.ini Settings\n";
}

void TestFreeModeNonDuplicateAutoFill() {
  using namespace EiemAnim;
  auto pkg = MakeStagePackage("DancePack", 8);
  EiemShapeAnimation::Player player;
  player.Prepare(pkg);
  AnimTimelineEngine eng;

  // Draft remembers Group 1's preferred squad:0 (= chen) and game:chr_0017_yvonne.
  eng.draft.slots[{pkg.id, "StageMain", "ActorSlotLead"}].source = "squad:0";
  eng.draft.slots[{pkg.id, "StageMain", "ActorSlotComp"}].source = "game:chr_0017_yvonne";
  const std::array<std::string, 4> squadShorts{"chen", "perlica", "", ""};
  const std::vector<std::string> pool{
      "game:chr_0005_chen",
      "game:chr_0017_yvonne",
      "game:chr_0003_endminf",
      "game:chr_0016_laevat",
      "game:chr_0013_aglina",
      "game:chr_0026_lastrite",
  };

  AnimTimelineEngine::CreateStageOptions opts;
  opts.timelineId = "TimelineA";
  opts.mode = StageMode::Free;

  // Group 1 honors the user's draft preset.
  const auto g1 = eng.CreateStageSession(pkg, "StageMain", opts, &player, pool, {}, &squadShorts);
  Check(bool(g1), "Group 1 created");
  Check(eng.sessions.at(g1).stage->slots.at("ActorSlotLead").source == "squad:0", "Group 1 honors draft Lead=squad:0");
  Check(eng.sessions.at(g1).stage->slots.at("ActorSlotComp").source == "game:chr_0017_yvonne",
        "Group 1 honors draft Comp=yvonne");

  // Group 2 in Free mode must NOT duplicate Group 1 (resolving squad:0 == chen!) and must pick unused characters.
  const auto g2 = eng.CreateStageSession(pkg, "StageMain", opts, &player, pool, {}, &squadShorts);
  Check(bool(g2), "Group 2 created");
  const auto& g2a = eng.sessions.at(g2).stage->slots.at("ActorSlotLead").source;
  const auto& g2b = eng.sessions.at(g2).stage->slots.at("ActorSlotComp").source;
  Check(g2a == "game:chr_0003_endminf", "Group 2 Lead skips chen(squad:0) and yvonne -> picks endminf");
  Check(g2b == "game:chr_0016_laevat", "Group 2 Comp picks laevat");
  Check(eng.draft.slots.at({pkg.id, "StageMain", "ActorSlotLead"}).source == "squad:0",
        "Group 1 user draft preset preserved untouched after Group 2 auto-dedup");

  // Group 3 picks the remaining two distinct characters (aglina, lastrite).
  const auto g3 = eng.CreateStageSession(pkg, "StageMain", opts, &player, pool, {}, &squadShorts);
  Check(bool(g3), "Group 3 created");
  Check(eng.sessions.at(g3).stage->slots.at("ActorSlotLead").source == "game:chr_0013_aglina", "Group 3 Lead=aglina");
  Check(eng.sessions.at(g3).stage->slots.at("ActorSlotComp").source == "game:chr_0026_lastrite", "Group 3 Comp=lastrite");

  // Group 4 (pool exhausted): least-used round-robin picks two distinct characters without intra-group duplicate.
  const auto g4 = eng.CreateStageSession(pkg, "StageMain", opts, &player, pool, {}, &squadShorts);
  Check(bool(g4), "Group 4 created after pool exhaustion");
  const auto g4a = AnimTimelineEngine::ResolveSourceShortCode(
      eng.sessions.at(g4).stage->slots.at("ActorSlotLead").source, &squadShorts);
  const auto g4b = AnimTimelineEngine::ResolveSourceShortCode(
      eng.sessions.at(g4).stage->slots.at("ActorSlotComp").source, &squadShorts);
  Check(!g4a.empty() && !g4b.empty() && g4a != g4b, "Group 4 has two distinct non-colliding slots");

  std::cout << "PASS FreeModeNonDuplicateAutoFill: squad:0 resolution, cross-group dedup & round-robin fallback\n";
}

}  // namespace

int main() {
  try {
    TestSessionsAndSyncMasterPromotion();
    TestTypedCommandCoalescing();
    TestStageStateOneWayMigration();
    TestLifecycleHotReloadAndTeardownRegressions();
    TestFreeModeNonDuplicateAutoFill();
    std::cout << "ALL ANIM TIMELINE ENGINE SMOKE TESTS PASSED!\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "[EXCEPTION] " << e.what() << "\n";
    return 1;
  }
}

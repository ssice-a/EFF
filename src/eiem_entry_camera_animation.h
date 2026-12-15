#pragma once
namespace Entry {

// Runtime adapter for author-authored [Animation...] camera.* tracks.
// Hooks Beyond.Gameplay.View.CameraManager.TailLateTick(System.Single) via exact
// IL2CPP metadata lookup, leases UnityEngine.Camera + CinemachineBrain state,
// and restores in strict reverse order whenever playback stops, Story takes over,
// Mods are hidden (F11), or allow_mod_camera=0 in eff.ini.
namespace RuntimeCamera {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

struct Api {
  void* mainCamera = nullptr;
  void* componentTransform = nullptr;
  void* getComponent = nullptr;
  void* getPosition = nullptr;
  void* setPosition = nullptr;
  void* getRotation = nullptr;
  void* setRotation = nullptr;
  void* getLocalPosition = nullptr;
  void* setLocalPosition = nullptr;
  void* getLocalRotation = nullptr;
  void* setLocalRotation = nullptr;
  void* getFov = nullptr;
  void* setFov = nullptr;
  void* getOrtho = nullptr;
  void* setOrtho = nullptr;
  void* getOrthoSize = nullptr;
  void* setOrthoSize = nullptr;
  void* getNear = nullptr;
  void* setNear = nullptr;
  void* getUsePhysical = nullptr;
  void* setUsePhysical = nullptr;
  void* getFocalLength = nullptr;
  void* setFocalLength = nullptr;
  void* getLensShift = nullptr;
  void* setLensShift = nullptr;
  void* resetProjectionMatrix = nullptr;
  void* resetWorldToCameraMatrix = nullptr;
  void* behaviourEnabled = nullptr;
  void* setBehaviourEnabled = nullptr;
  Ref brainType;
} api;

using TailLateTickFn = void(__fastcall*)(void*, float, void*);
TailLateTickFn originalTailLateTick = nullptr;
bool installed = false;

struct Lease {
  bool active = false;
  Ref camera;
  Ref transform;
  Ref brain;
  bool ownsBrainDisable = false;
  float origFov = 60.f;
  float origNear = 0.3f;
  bool origOrtho = false;
  float origOrthoSize = 5.f;
  bool hasPhysical = false;
  bool origPhysical = false;
  bool hasFocal = false;
  float origFocalLength = 50.f;
  bool hasLensShift = false;
  std::array<float, 2> origLensShift{0.f, 0.f};
  std::array<float, 3> origLocalPos{0.f, 0.f, 0.f};
  std::array<float, 4> origLocalRot{0.f, 0.f, 0.f, 1.f};
} lease;

struct LatchedAnchor {
  EiemAnim::AnimSessionId session{};
  std::string package;
  std::string clip;
  uint64_t activation = 0;
  std::array<float, 3> position{0.f, 0.f, 0.f};
  std::array<float, 4> rotation{0.f, 0.f, 0.f, 1.f};
  float heightScale = 1.f;
  bool valid = false;
} latched;

bool hasPendingPose = false;
EiemCameraAnimation::Pose pendingPose{};
EiemCameraAnimation::Pose pendingLocalPose{};
EiemAnim::AnimSessionId pendingSession{};
std::string pendingPackage;
std::string pendingStage;
std::string pendingClip;
uint64_t pendingActivation = 0;
std::string pendingSpace;
float pendingHeightRef = 0.f;
EiemCameraAnimation::HeightScaleMode pendingHeightMode = EiemCameraAnimation::HeightScaleMode::Uniform;
std::shared_ptr<const EiemAnimationSamples::Data> pendingCurveOwner;
const EiemCameraAnimation::CurveData* pendingCurve = nullptr;
double pendingTimeSec = 0.0;
std::atomic<bool> yieldRequested{false};
unsigned errorBudget = 0;

bool IsLeasingCamera() noexcept { return lease.active; }

bool Blocked() noexcept {
  return !active.load(std::memory_order_relaxed) ||
         !settings.Get().allowModCamera ||
         RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.stopping.load(std::memory_order_relaxed) ||
         RuntimeControls::ProtectNativeCamera() ||
         RuntimeStage::IsInLoadingOrTransition();
}

void WriteFloat(void* setter, void* target, float value) {
  void* args[] = {&value};
  Call(setter, target, args);
}

void WriteBool(void* setter, void* target, bool value) {
  unsigned char flag = value ? 1 : 0;
  void* args[] = {&flag};
  Call(setter, target, args);
}

void WriteVec2(void* setter, void* target, std::array<float, 2> value) {
  void* args[] = {value.data()};
  Call(setter, target, args);
}

void WriteVec3(void* setter, void* target, std::array<float, 3> value) {
  void* args[] = {value.data()};
  Call(setter, target, args);
}

void WriteQuat(void* setter, void* target, std::array<float, 4> value) {
  void* args[] = {value.data()};
  Call(setter, target, args);
}

uint64_t seenSceneRev = 0;

void Restore(bool skipTransformRestore = false) noexcept {
  pendingCurveOwner.reset();
  pendingCurve = nullptr;
  if (!lease.active) return;
  auto cam = lease.camera.Get();
  auto tr = lease.transform.Get();
  auto brain = lease.brain.Get();
  const bool ownsBrain = lease.ownsBrainDisable;
  try {
    const bool camAlive = Alive(cam);
    const bool trAlive = Alive(tr);
    // Strict reverse restoration order:
    // nearClipPlane -> usePhysicalProperties -> orthographic/FOV/orthoSize ->
    // focalLength/lensShift -> projection/view matrix reset -> localPosition/localRotation -> CinemachineBrain.
    if (camAlive) {
      WriteFloat(api.setNear, cam, lease.origNear);
      if (lease.hasPhysical && api.setUsePhysical)
        WriteBool(api.setUsePhysical, cam, lease.origPhysical);
      WriteBool(api.setOrtho, cam, lease.origOrtho);
      WriteFloat(api.setFov, cam, lease.origFov);
      WriteFloat(api.setOrthoSize, cam, lease.origOrthoSize);
      if (lease.hasFocal && api.setFocalLength)
        WriteFloat(api.setFocalLength, cam, lease.origFocalLength);
      if (lease.hasLensShift && api.setLensShift)
        WriteVec2(api.setLensShift, cam, lease.origLensShift);
    }
    // When CinemachineBrain is alive and we are re-enabling it, skip writing stale origLocalPos/origLocalRot
    // so Cinemachine resumes smoothly from the current camera pose without a 1-frame snap!
    const bool brainWillResume = ownsBrain && api.setBehaviourEnabled && Alive(brain);
    if (trAlive && !skipTransformRestore && !brainWillResume) {
      WriteVec3(api.setLocalPosition, tr, lease.origLocalPos);
      WriteQuat(api.setLocalRotation, tr, lease.origLocalRot);
    }
  } catch (const std::exception& error) {
    if (errorBudget++ < 16) Log("[CAMERA-ANIMATION-GAP] restore=%s", error.what());
  }
  if (ownsBrain && api.setBehaviourEnabled) {
    try {
      if (Alive(brain)) WriteBool(api.setBehaviourEnabled, brain, true);
    } catch (const std::exception& error) {
      if (errorBudget++ < 16) Log("[CAMERA-ANIMATION-GAP] restore-brain=%s", error.what());
    }
  }
  lease = {};
}

void YieldToGame() noexcept {
  if (!installed) {
    if (RuntimeShapes::Main()) {
      hasPendingPose = false;
      latched = {};
    }
    return;
  }
  if (RuntimeShapes::managedAlive && RuntimeShapes::Main()) {
    hasPendingPose = false;
    latched = {};
    yieldRequested.store(false, std::memory_order_relaxed);
    Restore();
  } else {
    yieldRequested.store(true, std::memory_order_relaxed);
  }
}

void CaptureLease(void* cam) {
  auto tr = Call(api.componentTransform, cam);
  Require(Alive(tr), "main camera Transform unavailable");
  Lease next;
  next.active = true;
  next.camera = Ref::Make(cam, true);
  next.transform = Ref::Make(tr, true);
  next.origFov = Scalar<float>(api.getFov, cam);
  next.origNear = Scalar<float>(api.getNear, cam);
  next.origOrtho = Scalar<unsigned char>(api.getOrtho, cam) != 0;
  next.origOrthoSize = Scalar<float>(api.getOrthoSize, cam);
  if (api.getUsePhysical && api.setUsePhysical) {
    next.hasPhysical = true;
    next.origPhysical = Scalar<unsigned char>(api.getUsePhysical, cam) != 0;
  }
  if (api.getFocalLength && api.setFocalLength) {
    next.hasFocal = true;
    next.origFocalLength = Scalar<float>(api.getFocalLength, cam);
  }
  if (api.getLensShift && api.setLensShift) {
    next.hasLensShift = true;
    next.origLensShift = Scalar<std::array<float, 2>>(api.getLensShift, cam);
  }
  next.origLocalPos = Scalar<std::array<float, 3>>(api.getLocalPosition, tr);
  next.origLocalRot = Scalar<std::array<float, 4>>(api.getLocalRotation, tr);
  if (api.brainType.Get() && api.getComponent && api.behaviourEnabled && api.setBehaviourEnabled) {
    void* args[] = {api.brainType.Get()};
    auto brain = Call(api.getComponent, cam, args);
    if (Alive(brain)) {
      next.brain = Ref::Make(brain, true);
      if (Scalar<unsigned char>(api.behaviourEnabled, brain) != 0) {
        WriteBool(api.setBehaviourEnabled, brain, false);
        next.ownsBrainDisable = true;
      }
    }
  }
  lease = std::move(next);
}

bool ContainsAsciiInsensitive(const std::string& haystack, const char* needle) noexcept {
  const size_t n = std::strlen(needle);
  if (!n || haystack.size() < n) return false;
  for (size_t i = 0; i + n <= haystack.size(); ++i) {
    bool match = true;
    for (size_t j = 0; j < n; ++j) {
      unsigned char a = static_cast<unsigned char>(haystack[i + j]);
      unsigned char b = static_cast<unsigned char>(needle[j]);
      if (a >= 'A' && a <= 'Z') a = static_cast<unsigned char>(a + ('a' - 'A'));
      if (b >= 'A' && b <= 'Z') b = static_cast<unsigned char>(b + ('a' - 'A'));
      if (a != b) { match = false; break; }
    }
    if (match) return true;
  }
  return false;
}

#if defined(EIEM_SPLIT_TU_BUILD)
bool ResolveAnchor(EiemAnim::AnimSessionId sessionId, const std::string& packageId,
                   const std::string& space, float heightRef,
                   std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                   float& outHeightScale, const std::string& preferredStage) noexcept {
#else
bool ResolveAnchor(EiemAnim::AnimSessionId sessionId, const std::string& packageId,
                   const std::string& space, float heightRef,
                   std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                   float& outHeightScale, const std::string& preferredStage = {}) noexcept {
#endif
  outPos = {0.f, 0.f, 0.f};
  outRot = {0.f, 0.f, 0.f, 1.f};
  outHeightScale = 1.f;
  if (RuntimeStage::ResolveCameraAnchor(sessionId, packageId, space, heightRef, outPos, outRot, outHeightScale, preferredStage))
    return true;
  if (sessionId || !preferredStage.empty() || space.rfind("ActorSlot", 0) == 0)
    return false;
  try {
    return RuntimeGameBones::ResolveCameraAnchorRig(
        packageId, heightRef, api.componentTransform, api.getPosition, api.getRotation,
        outPos, outRot, outHeightScale);
  } catch (const std::exception& error) {
    if (errorBudget++ < 16) Log("[CAMERA-ANIMATION-GAP] anchor=%s", error.what());
    return false;
  }
}

void Frame() noexcept {
  if (!installed || !RuntimeShapes::Main()) return;
  auto& eng = RuntimeControls::stageEngine;
  bool anyCamOutput = eng.HasAnyStageSessions();
  if (!anyCamOutput) {
    for (const auto& [pkgId, player] : RuntimeControls::animations) {
      if (player.cameraOutput) { anyCamOutput = true; break; }
    }
  }
  const uint64_t curSceneRev = RuntimeStage::SceneTransitionRevision();
  const bool sceneChanged = (curSceneRev != seenSceneRev);
  if (sceneChanged) {
    seenSceneRev = curSceneRev;
    latched = {};
    if (lease.active) Restore(/*skipTransformRestore=*/true);
  }
  if (!anyCamOutput && !hasPendingPose && !lease.active && !yieldRequested.load(std::memory_order_relaxed))
    return;
  if (yieldRequested.exchange(false, std::memory_order_relaxed) || Blocked()) {
    hasPendingPose = false;
    latched = {};
    Restore(/*skipTransformRestore=*/sceneChanged || RuntimeStage::IsInLoadingOrTransition());
    return;
  }

  const bool uiModelActive = anyCamOutput && RuntimeStage::HasActiveUIModel();
  const bool gizmoActive = eng.global.gizmoTarget.has_value();
  const auto camOverride = eng.global.cameraSessionOverride;

  struct CameraCandidate {
    EiemAnim::AnimSessionId session{};
    std::string package;
    EiemShapeAnimation::Player::CameraOutput output;
    bool isOverride = false;
  };
  std::optional<CameraCandidate> winner;
  auto consider = [&](CameraCandidate&& cand) {
    if (!winner) {
      winner = std::move(cand);
      return;
    }
    if (cand.isOverride && !winner->isOverride) {
      winner = std::move(cand);
      return;
    }
    if (!cand.isOverride && winner->isOverride) return;
    if (cand.output.activation > winner->output.activation) {
      winner = std::move(cand);
    }
  };

  // 1. Non-stage camera outputs owned by EiemShapeAnimation::Player.
  for (const auto& [pkgId, player] : RuntimeControls::animations) {
    if (!player.cameraOutput || !player.cameraOutput->stage.empty()) continue;
    if (!RuntimeControls::CameraEnabled(pkgId)) continue;
    if (gizmoActive) continue;
    if (uiModelActive && RuntimeStage::HasAnyStagePackage(pkgId)) continue;
    consider({{}, pkgId, *player.cameraOutput, false});
  }

  // 2. Unified StageGroup AnimSessions (Group #1, #2, #3... ALL drive camera cleanly!).
  if (!gizmoActive && !uiModelActive) {
    for (const auto& [sid, session] : eng.sessions) {
      if (session.kind != EiemAnim::SessionKind::StageGroup || !session.stage) continue;
      if (session.stage->waitingForLead || session.stage->pendingPlacement) continue;
      if (!RuntimeControls::CameraEnabled(session.package)) continue;
      const std::string effTlId = eng.EffectiveTimelineId(session);
      if (effTlId.empty()) continue;
      auto oIt = RuntimeControls::controlOwners.find(session.package);
      if (oIt == RuntimeControls::controlOwners.end() || !oIt->second || !oIt->second->program) continue;
      const auto& p = *oIt->second;
      auto tlIt = p.program->timelines.find(effTlId);
      if (tlIt == p.program->timelines.end()) continue;
      auto pIt = RuntimeControls::animations.find(p.id);
      if (pIt == RuntimeControls::animations.end()) continue;
      auto& player = pIt->second;
      const double tlTime = eng.EffectiveClock(session).time;
      const bool isOverride = camOverride.has_value() && (*camOverride == sid);
      for (const auto& rawMember : tlIt->second.clips) {
        const auto clipId = p.program->ResolvePlaybackId(rawMember, player.activeProfile);
        if (clipId.empty()) continue;
        auto cIt = p.shapeAnimations.find(clipId);
        if (cIt == p.shapeAnimations.end() || !cIt->second.HasCamera()) continue;
        if (auto out = player.SampleCameraOverlay(cIt->second, tlTime, session.activationOrder, session.stage->stageId)) {
          consider({sid, p.id, std::move(*out), isOverride});
          break;
        }
      }
    }
  }

  if (!winner) {
    hasPendingPose = false;
    latched = {};
    Restore();
    return;
  }
  const auto& winOut = winner->output;
  std::array<float, 3> anchorPos{0.f, 0.f, 0.f};
  std::array<float, 4> anchorRot{0.f, 0.f, 0.f, 1.f};
  float heightScale = 1.f;
  const bool sameClip = latched.valid && latched.session == winner->session &&
                        latched.package == winner->package &&
                        latched.clip == winOut.clip && latched.activation == winOut.activation;
  const bool liveStageAnchor = winner->session || RuntimeStage::HasStagePackage(winner->package);
  if (winOut.space == "stage" && sameClip && !liveStageAnchor) {
    anchorPos = latched.position;
    anchorRot = latched.rotation;
    heightScale = latched.heightScale;
  } else {
    if (!ResolveAnchor(winner->session, winner->package, winOut.space, winOut.heightRef,
                       anchorPos, anchorRot, heightScale, winOut.stage)) {
      hasPendingPose = false;
      if (lease.active) Restore();
      return;
    }
    latched = {winner->session, winner->package, winOut.clip, winOut.activation,
               anchorPos, anchorRot, heightScale, true};
  }
  pendingLocalPose = winOut.pose;
  pendingSession = winner->session;
  pendingPackage = winner->package;
  pendingStage = winOut.stage;
  pendingClip = winOut.clip;
  pendingActivation = winOut.activation;
  pendingSpace = winOut.space;
  pendingHeightRef = winOut.heightRef;
  pendingHeightMode = winOut.heightScaleMode;
  pendingCurveOwner = winOut.curveOwner;
  pendingCurve = winOut.curve;
  pendingTimeSec = winOut.timeSec;
  try {
    const EiemCameraAnimation::UserAdjust userAdj{
        eng.global.cameraDistanceScale, eng.global.cameraHeightOffset};
    if (pendingCurve) {
      const auto localPose = EiemCameraAnimation::SampleCurve(
          *pendingCurve, pendingTimeSec, heightScale, pendingHeightMode, userAdj);
      pendingPose = EiemCameraAnimation::ComposeWorldPose(
          localPose, anchorPos, anchorRot, 1.f, EiemCameraAnimation::HeightScaleMode::Uniform);
    } else {
      pendingPose = EiemCameraAnimation::ComposeWorldPose(
          winOut.pose, anchorPos, anchorRot, heightScale, pendingHeightMode, userAdj);
    }
    hasPendingPose = true;
  } catch (const std::exception& error) {
    hasPendingPose = false;
    pendingCurveOwner.reset();
    pendingCurve = nullptr;
    if (lease.active) Restore();
    if (errorBudget++ < 16) Log("[CAMERA-ANIMATION-GAP] compose=%s", error.what());
  }
}

void __fastcall TailLateTick(void* self, float dt, void* info) {
  originalTailLateTick(self, dt, info);
  if (!installed) return;
  try {
    if (!RuntimeShapes::Main()) return;
    const bool animOrCameraActive =
        hasPendingPose || lease.active ||
        RuntimeStage::HasAnyActiveStage() || RuntimeGameBones::HasAnyCustomAnimated();
    if (!animOrCameraActive && !yieldRequested.load(std::memory_order_relaxed))
      return;
    // Active-only frame sync: while a Stage, custom animation, or camera lease is active,
    // advance RuntimeShapes::Update() once for this Unity frame BEFORE writing the camera
    // transform so camera pose & actor poses are 100% same-frame synchronized (0-frame lag,
    // 0-frame hard-cut flash, and 0 overhead/frame-order change during normal gameplay/UI/combat).
    if (animOrCameraActive) {
      RuntimeShapes::EnsureFrameUpdated();
    }
    if (yieldRequested.exchange(false, std::memory_order_relaxed) || Blocked()) {
      const bool sceneChanged = RuntimeStage::IsInLoadingOrTransition() ||
                                RuntimeStage::SceneTransitionRevision() != seenSceneRev;
      seenSceneRev = RuntimeStage::SceneTransitionRevision();
      hasPendingPose = false;
      latched = {};
      Restore(/*skipTransformRestore=*/sceneChanged);
      return;
    }
    if (!hasPendingPose) {
      if (lease.active) Restore();
      return;
    }
    // Pin live-following stage companions & anchors only while a camera animation is actually running.
    RuntimeStage::PinStagePlacement();
    const bool needLiveRecompose =
        (pendingSession ? RuntimeStage::HasFollowingStage(pendingSession)
                        : RuntimeStage::HasFollowingStage(pendingPackage)) ||
        pendingSpace == "actor" ||
        pendingSpace.rfind("ActorSlot", 0) == 0;
    if (needLiveRecompose) {
      std::array<float, 3> livePos{};
      std::array<float, 4> liveRot{0.f, 0.f, 0.f, 1.f};
      float liveHeightScale = 1.f;
      if (ResolveAnchor(pendingSession, pendingPackage, pendingSpace, pendingHeightRef,
                        livePos, liveRot, liveHeightScale, pendingStage)) {
        const EiemCameraAnimation::UserAdjust liveAdj{
            RuntimeControls::stageEngine.global.cameraDistanceScale,
            RuntimeControls::stageEngine.global.cameraHeightOffset};
        if (pendingCurve) {
          const auto localPose = EiemCameraAnimation::SampleCurve(
              *pendingCurve, pendingTimeSec, liveHeightScale, pendingHeightMode, liveAdj);
          pendingPose = EiemCameraAnimation::ComposeWorldPose(
              localPose, livePos, liveRot, 1.f, EiemCameraAnimation::HeightScaleMode::Uniform);
        } else {
          pendingPose = EiemCameraAnimation::ComposeWorldPose(
              pendingLocalPose, livePos, liveRot, liveHeightScale, pendingHeightMode, liveAdj);
        }
      }
    }
    auto cam = Call(api.mainCamera, self);
    if (!Alive(cam)) {
      if (lease.active) Restore();
      return;
    }
    if (lease.active && lease.camera.Get() != cam) Restore();
    if (!lease.active) CaptureLease(cam);
    auto tr = lease.transform.Get();
    if (!Alive(tr)) {
      Restore();
      return;
    }
    if (lease.ownsBrainDisable && api.behaviourEnabled && api.setBehaviourEnabled) {
      auto brain = lease.brain.Get();
      if (Alive(brain) && Scalar<unsigned char>(api.behaviourEnabled, brain) != 0) {
        WriteBool(api.setBehaviourEnabled, brain, false);
      }
    }
    RuntimeBones::WriteWorldPosRot(tr, pendingPose.position, pendingPose.rotation, api.setPosition, api.setRotation);
    if (lease.hasPhysical && api.getUsePhysical && api.setUsePhysical &&
        Scalar<unsigned char>(api.getUsePhysical, cam) != 0) {
      WriteBool(api.setUsePhysical, cam, false);
    }
    if (lease.hasLensShift && api.setLensShift) {
      WriteVec2(api.setLensShift, cam, {0.f, 0.f});
    }
    WriteBool(api.setOrtho, cam, false);
    WriteFloat(api.setFov, cam, pendingPose.fov);
    // MMD close-ups get within 0.08m-0.25m of the face; lower Endfield's default 0.3m near plane
    // cleanly to 0.04m whenever the camera track does not specify an explicit near curve.
    WriteFloat(api.setNear, cam, pendingPose.hasNear ? pendingPose.nearClip : 0.04f);
  } catch (const std::exception& error) {
    if (errorBudget++ < 16) Log("[CAMERA-ANIMATION-GAP] apply=%s", error.what());
    Restore();
  }
}

void InstallOptional(void** assemblies, size_t count) noexcept {
  if (installed || !RuntimeShapes::enabled) return;
  try {
    auto manager = FindClass("Beyond.Gameplay.View", "CameraManager", assemblies, count);
    auto camera = FindClass("UnityEngine", "Camera", assemblies, count);
    auto component = FindClass("UnityEngine", "Component", assemblies, count);
    auto transform = FindClass("UnityEngine", "Transform", assemblies, count);
    auto behaviour = FindClass("UnityEngine", "Behaviour", assemblies, count);
    Require(manager && camera && component && transform, "camera runtime classes unavailable");
    Api next;
    next.mainCamera = Exact(manager, "get_mainCamera", {}, "UnityEngine.Camera", false);
    next.componentTransform = Exact(component, "get_transform", {}, "UnityEngine.Transform", false);
    next.getComponent = Exact(component, "GetComponent", {"System.Type"}, "UnityEngine.Component", false);
    next.getPosition = Exact(transform, "get_position", {}, "UnityEngine.Vector3", false);
    next.setPosition = Exact(transform, "set_position", {"UnityEngine.Vector3"}, "System.Void", false);
    next.getRotation = Exact(transform, "get_rotation", {}, "UnityEngine.Quaternion", false);
    next.setRotation = Exact(transform, "set_rotation", {"UnityEngine.Quaternion"}, "System.Void", false);
    next.getLocalPosition = Exact(transform, "get_localPosition", {}, "UnityEngine.Vector3", false);
    next.setLocalPosition = Exact(transform, "set_localPosition", {"UnityEngine.Vector3"}, "System.Void", false);
    next.getLocalRotation = Exact(transform, "get_localRotation", {}, "UnityEngine.Quaternion", false);
    next.setLocalRotation = Exact(transform, "set_localRotation", {"UnityEngine.Quaternion"}, "System.Void", false);
    next.getFov = Exact(camera, "get_fieldOfView", {}, "System.Single", false);
    next.setFov = Exact(camera, "set_fieldOfView", {"System.Single"}, "System.Void", false);
    next.getOrtho = Exact(camera, "get_orthographic", {}, "System.Boolean", false);
    next.setOrtho = Exact(camera, "set_orthographic", {"System.Boolean"}, "System.Void", false);
    next.getOrthoSize = Exact(camera, "get_orthographicSize", {}, "System.Single", false);
    next.setOrthoSize = Exact(camera, "set_orthographicSize", {"System.Single"}, "System.Void", false);
    next.getNear = Exact(camera, "get_nearClipPlane", {}, "System.Single", false);
    next.setNear = Exact(camera, "set_nearClipPlane", {"System.Single"}, "System.Void", false);
    Require(next.mainCamera && next.componentTransform && next.getPosition && next.setPosition &&
            next.getRotation && next.setRotation && next.getLocalPosition && next.setLocalPosition &&
            next.getLocalRotation && next.setLocalRotation && next.getFov && next.setFov &&
            next.getOrtho && next.setOrtho && next.getOrthoSize && next.setOrthoSize &&
            next.getNear && next.setNear,
            "required Unity Camera/Transform accessors unavailable");
    // Optional physical camera & CinemachineBrain properties.
    next.getUsePhysical = Exact(camera, "get_usePhysicalProperties", {}, "System.Boolean", false);
    next.setUsePhysical = Exact(camera, "set_usePhysicalProperties", {"System.Boolean"}, "System.Void", false);
    next.getFocalLength = Exact(camera, "get_focalLength", {}, "System.Single", false);
    next.setFocalLength = Exact(camera, "set_focalLength", {"System.Single"}, "System.Void", false);
    next.getLensShift = Exact(camera, "get_lensShift", {}, "UnityEngine.Vector2", false);
    next.setLensShift = Exact(camera, "set_lensShift", {"UnityEngine.Vector2"}, "System.Void", false);
    next.resetProjectionMatrix = Exact(camera, "ResetProjectionMatrix", {}, "System.Void", false);
    next.resetWorldToCameraMatrix = Exact(camera, "ResetWorldToCameraMatrix", {}, "System.Void", false);
    if (behaviour) {
      next.behaviourEnabled = Exact(behaviour, "get_enabled", {}, "System.Boolean", false);
      next.setBehaviourEnabled = Exact(behaviour, "set_enabled", {"System.Boolean"}, "System.Void", false);
    }
    if (auto brain = FindClass("Cinemachine", "CinemachineBrain", assemblies, count)) {
      next.brainType = Ref::Make(il2cpp_type_get_object(il2cpp_class_get_type(brain)), false);
    }
    Require(Entry::Install(manager, "TailLateTick", {"System.Single"}, "System.Void", false,
                           (void*)TailLateTick, (void**)&originalTailLateTick),
            "CameraManager.TailLateTick hook unavailable");
    api = std::move(next);
    installed = true;
    Log("[CAMERA-ANIMATION-READY] brain=%d physical=%d",
        int(api.brainType.Get() != nullptr), int(api.getUsePhysical != nullptr));
  } catch (const std::exception& error) {
    Log("[CAMERA-ANIMATION] Unavailable reason=%s resourceModulesPreserved=1", error.what());
  }
}
}  // namespace RuntimeCamera
} // namespace Entry

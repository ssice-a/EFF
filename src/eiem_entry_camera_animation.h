#pragma once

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
std::string pendingPackage;
std::string pendingSpace;
float pendingHeightRef = 0.f;
std::atomic<bool> yieldRequested{false};
unsigned errorBudget = 0;

bool Blocked() noexcept {
  return !active.load(std::memory_order_relaxed) ||
         !settings.Get().allowModCamera ||
         RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed) ||
         RuntimeControls::panel.stopping.load(std::memory_order_relaxed) ||
         RuntimeControls::ProtectNativeAnimation() ||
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

void Restore() noexcept {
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
    // focalLength/lensShift -> localPosition/localRotation -> CinemachineBrain.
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
    if (trAlive) {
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

bool ResolveAnchor(const std::string& packageId, const std::string& space, float heightRef,
                   std::array<float, 3>& outPos, std::array<float, 4>& outRot,
                   float& outHeightScale) noexcept {
  outPos = {0.f, 0.f, 0.f};
  outRot = {0.f, 0.f, 0.f, 1.f};
  outHeightScale = 1.f;
  if (RuntimeStage::ResolveCameraAnchor(packageId, space, heightRef, outPos, outRot, outHeightScale))
    return true;
  void* anchorAnimator = nullptr;
  const RuntimeGameBones::Rig* anchorRig = nullptr;
  // Priority 1: active rig owned by this package.
  for (const auto& [key, group] : RuntimeGameBones::rigs) {
    auto anim = group.animator.Get();
    if (!Alive(anim)) continue;
    if (group.active && group.active->package == packageId) {
      anchorAnimator = anim;
      anchorRig = group.active;
      break;
    }
  }
  // Priority 2: any rig owned by this package.
  if (!anchorAnimator) {
    for (const auto& [key, group] : RuntimeGameBones::rigs) {
      auto anim = group.animator.Get();
      if (!Alive(anim)) continue;
      auto found = group.packages.find(packageId);
      if (found != group.packages.end()) {
        anchorAnimator = anim;
        anchorRig = &found->second;
        break;
      }
    }
  }
  // Priority 3: for standalone logic/camera Mods, anchor to any actively playing rig,
  // falling back to any live bound character animator.
  if (!anchorAnimator) {
    for (const auto& [key, group] : RuntimeGameBones::rigs) {
      auto anim = group.animator.Get();
      if (!Alive(anim)) continue;
      if (group.active) {
        anchorAnimator = anim;
        anchorRig = group.active;
        break;
      }
      if (!anchorAnimator) anchorAnimator = anim;
    }
  }
  if (!anchorAnimator) return false;
  try {
    auto tr = Call(api.componentTransform, anchorAnimator);
    if (!Alive(tr)) return false;
    outPos = RuntimeBones::ReadWorldPos(tr, api.getPosition);
    outRot = EiemCameraAnimation::NormalizeQuat(RuntimeBones::ReadWorldRot(tr, api.getRotation));
    if (heightRef > 0.f && anchorRig) {
      for (const auto& [target, bone] : anchorRig->bones) {
        if (!ContainsAsciiInsensitive(target.second, "head")) continue;
        auto boneTr = bone.transform.Get();
        if (!Alive(boneTr)) continue;
        const auto headPos = RuntimeBones::ReadWorldPos(boneTr, api.getPosition);
        const float h = headPos[1] - outPos[1];
        if (std::isfinite(h) && h >= 0.4f && h <= 3.0f) {
          outHeightScale = std::clamp(h / heightRef, 0.5f, 2.0f);
          break;
        }
      }
    }
    return true;
  } catch (const std::exception& error) {
    if (errorBudget++ < 16) Log("[CAMERA-ANIMATION-GAP] anchor=%s", error.what());
    return false;
  }
}

void Frame() noexcept {
  if (!installed || !RuntimeShapes::Main()) return;
  bool anyCamOutput = false;
  for (const auto& [pkgId, player] : RuntimeControls::animations) {
    if (player.cameraOutput) { anyCamOutput = true; break; }
  }
  if (!anyCamOutput && !hasPendingPose && !lease.active && !yieldRequested.load(std::memory_order_relaxed))
    return;
  if (yieldRequested.exchange(false, std::memory_order_relaxed) || Blocked()) {
    hasPendingPose = false;
    latched = {};
    Restore();
    return;
  }
  std::string winPackage;
  const EiemShapeAnimation::Player::CameraOutput* winner = nullptr;
  const bool uiModelActive = anyCamOutput && RuntimeStage::HasActiveUIModel();
  for (const auto& [pkgId, player] : RuntimeControls::animations) {
    if (!player.cameraOutput) continue;
    if (!RuntimeControls::CameraEnabled(pkgId)) continue;
    if (RuntimeStage::IsPackageWaitingForLead(pkgId)) continue;
    if (uiModelActive && RuntimeStage::HasAnyStagePackage(pkgId)) continue;
    if (!winner || player.cameraOutput->activation > winner->activation) {
      winner = &*player.cameraOutput;
      winPackage = pkgId;
    }
  }
  if (!winner) {
    hasPendingPose = false;
    latched = {};
    Restore();
    return;
  }
  std::array<float, 3> anchorPos{0.f, 0.f, 0.f};
  std::array<float, 4> anchorRot{0.f, 0.f, 0.f, 1.f};
  float heightScale = 1.f;
  const bool sameClip = latched.valid && latched.package == winPackage &&
                        latched.clip == winner->clip && latched.activation == winner->activation;
  const bool liveStageAnchor = RuntimeStage::HasStagePackage(winPackage);
  if (winner->space == "stage" && sameClip && !liveStageAnchor) {
    anchorPos = latched.position;
    anchorRot = latched.rotation;
    heightScale = latched.heightScale;
  } else {
    if (!ResolveAnchor(winPackage, winner->space, winner->heightRef, anchorPos, anchorRot, heightScale)) {
      hasPendingPose = false;
      if (lease.active) Restore();
      return;
    }
    latched = {winPackage, winner->clip, winner->activation, anchorPos, anchorRot, heightScale, true};
  }
  pendingLocalPose = winner->pose;
  pendingPackage = winPackage;
  pendingSpace = winner->space;
  pendingHeightRef = winner->heightRef;
  try {
    pendingPose = EiemCameraAnimation::ComposeWorldPose(winner->pose, anchorPos, anchorRot, heightScale);
    hasPendingPose = true;
  } catch (const std::exception& error) {
    hasPendingPose = false;
    if (lease.active) Restore();
    if (errorBudget++ < 16) Log("[CAMERA-ANIMATION-GAP] compose=%s", error.what());
  }
}

void __fastcall TailLateTick(void* self, float dt, void* info) {
  originalTailLateTick(self, dt, info);
  if (!installed) return;
  try {
    if (!RuntimeShapes::Main()) return;
    // Pin live-following stage companions & refresh live stage anchors at the very end of
    // LateTick (after all character locomotion/AI updates) for zero-lag tracking & camera sync.
    RuntimeStage::PinStagePlacement();
    if (!hasPendingPose && !lease.active && !yieldRequested.load(std::memory_order_relaxed))
      return;
    if (yieldRequested.exchange(false, std::memory_order_relaxed) || Blocked()) {
      hasPendingPose = false;
      latched = {};
      Restore();
      return;
    }
    if (!hasPendingPose) {
      if (lease.active) Restore();
      return;
    }
    if (RuntimeStage::HasFollowingStage(pendingPackage)) {
      std::array<float, 3> livePos{};
      std::array<float, 4> liveRot{0.f, 0.f, 0.f, 1.f};
      float liveHeightScale = 1.f;
      if (RuntimeStage::ResolveCameraAnchor(pendingPackage, pendingSpace, pendingHeightRef,
                                            livePos, liveRot, liveHeightScale)) {
        pendingPose = EiemCameraAnimation::ComposeWorldPose(pendingLocalPose, livePos, liveRot, liveHeightScale);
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
      if (Alive(brain) && Scalar<unsigned char>(api.behaviourEnabled, brain) != 0)
        WriteBool(api.setBehaviourEnabled, brain, false);
    }
    RuntimeBones::WriteWorldPosRot(tr, pendingPose.position, pendingPose.rotation, api.setPosition, api.setRotation);
    if (lease.hasPhysical && api.getUsePhysical && api.setUsePhysical &&
        Scalar<unsigned char>(api.getUsePhysical, cam) != 0) {
      WriteBool(api.setUsePhysical, cam, false);
    }
    WriteBool(api.setOrtho, cam, false);
    WriteFloat(api.setFov, cam, pendingPose.fov);
    if (pendingPose.hasNear) WriteFloat(api.setNear, cam, pendingPose.nearClip);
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

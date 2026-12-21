#pragma once
namespace Entry {

// Shared Pointer, Camera Ray, and 3D Character Interaction Handle ([Interact*]) runtime.
// Lives in TU8 (eff_runtime_stage.cpp) right after eiem_entry_stage_gizmo.h and eiem_entry_stage.h
// so it directly reuses RuntimeStageGizmo's Camera API, GameInputInterceptor, and live Stage/UI roots.
//
// ZERO-IDLE-COST INVARIANT:
//   RuntimeShapes::Update only calls RuntimePointer::Frame when RuntimeControls::anyPointerConsumer
//   is true. When false, zero Win32 polling, zero camera raycasts, zero bone lookups, and zero
//   SetWindowSubclass hooks run.
namespace RuntimePointer {

#if !defined(EIEM_RUNTIME_POINTER_TYPES_DEFINED)
struct FiredEvent {
  std::string packageId;
  std::string handleId;
  std::string handleName;
  bool isGlobal = false;
  EiemPointerInteract::InteractEventKind kind = EiemPointerInteract::InteractEventKind::Press;
  EiemControlProgram::InteractEventPayload payload{};
};
#define EIEM_RUNTIME_POINTER_TYPES_DEFINED 1
#endif

using EiemPointerInteract::Add;
using EiemPointerInteract::CaptureMode;
using EiemPointerInteract::Cross;
using EiemPointerInteract::Dot;
using EiemPointerInteract::DragSpace;
using EiemPointerInteract::InteractButton;
using EiemPointerInteract::InteractDef;
using EiemPointerInteract::InteractEventKind;
using EiemPointerInteract::InteractField;
using EiemPointerInteract::InteractState;
using EiemPointerInteract::Length;
using EiemPointerInteract::LengthSq;
using EiemPointerInteract::MouseField;
using EiemPointerInteract::MouseState;
using EiemPointerInteract::NormalizeVec;
using EiemPointerInteract::Scale;
using EiemPointerInteract::Sub;
using EiemPointerInteract::Vec3;
using UnityApi::Alive;
using UnityApi::Ref;

struct HandleEntry {
  std::string packageId;
  std::string packageCharacter;
  bool packageHasParts = false;
  const InteractDef* def = nullptr;
};

struct ResolvedTarget {
  Ref rootGo;
  Ref rootTr;
  Ref boneATr;
  Ref boneBTr;
  void* rootKey = nullptr;
  void* boneAKey = nullptr;
  bool isUI = false;
};

struct ActiveGrab {
  bool active = false;
  std::string packageId;
  std::string handleId;
  std::string handleName;
  const InteractDef* def = nullptr;
  Ref rootGo;
  Ref rootTr;
  Ref boneATr;
  Ref boneBTr;
  void* rootKey = nullptr;
  void* boneAKey = nullptr;
  Vec3 grabPlaneOrigin{0.f, 0.f, 0.f};
  Vec3 grabPlaneNormal{0.f, 0.f, 1.f};
  Vec3 grabHitWorld{0.f, 0.f, 0.f};
  Vec3 grabAnchorWorld{0.f, 0.f, 0.f};
  Vec3 lastDragWorld{0.f, 0.f, 0.f};
  double grabScreenX = 0.0;
  double grabScreenY = 0.0;
  float hitT = 0.5f;

  void Clear() noexcept {
    active = false;
    packageId.clear();
    handleId.clear();
    handleName.clear();
    def = nullptr;
    rootGo = {};
    rootTr = {};
    boneATr = {};
    boneBTr = {};
    rootKey = nullptr;
    boneAKey = nullptr;
    hitT = 0.5f;
  }
};

struct BoneScanEntry {
  std::string fullLower;
  std::string leafLower;
  void* tr = nullptr;
};

struct CachedBoneEntry {
  std::string fullLower;
  std::string leafLower;
  Ref tr;
};

struct CachedRootBones {
  Ref rootGo;
  Ref rootTr;
  std::vector<CachedBoneEntry> bones;
};

struct RuntimeState {
  MouseState mouse{};
  bool hasPrevMouse = false;
  bool prevLmb = false;
  bool prevRmb = false;
  bool prevMmb = false;
  bool activeThisFrame = false;
  bool anyInteractActive = false;
  bool anyHandleAllowsHiddenCursor = false;
  bool rayIsUiCamera = false;
  void* activeInteractRoot = nullptr;
  void* hoveredRootKey = nullptr;
  Ref cachedUiCamera;
  int allCamerasMissFrame = -1000;
  uint64_t allCamerasMissOwnerRev = ~uint64_t(0);
  uint64_t allCamerasMissSceneRev = ~uint64_t(0);
  size_t allCamerasMissUiCount = 0;
  uint64_t revision = 0;
  uint64_t mouseRevision = 0;
  uint64_t interactRevision = 0;

  uint64_t cachedControlRev = ~uint64_t(0);
  uint64_t cachedOwnerRev = ~uint64_t(0);
  uint64_t cachedSpawnRev = ~uint64_t(0);
  uint64_t cachedWorldNpcRev = ~uint64_t(0);
  uint64_t cachedNpcOverlayRev = ~uint64_t(0);
  uint64_t cachedBoundRev = ~uint64_t(0);
  uint64_t cachedSceneRev = ~uint64_t(0);

  std::vector<HandleEntry> handles;
  std::vector<std::vector<ResolvedTarget>> handleTargets;
  std::unordered_map<std::string, InteractState> states;
  std::unordered_map<std::string, const HandleEntry*> handleByName;
  std::unordered_map<std::string, std::pair<std::string, std::string>> activeHandleKeys;

  std::string hoveredPackageId;
  std::string hoveredHandleId;
  std::string hoveredHandleName;
  ActiveGrab grab;
  std::unordered_map<void*, CachedRootBones> boneScanCache;
} state;

inline uint8_t ButtonBit(InteractButton b) noexcept {
  switch (b) {
    case InteractButton::Left: return 1u;
    case InteractButton::Right: return 2u;
    case InteractButton::Middle: return 4u;
  }
  return 1u;
}

inline bool IsButtonDown(const MouseState& m, InteractButton b) noexcept {
  switch (b) {
    case InteractButton::Left: return m.lmb;
    case InteractButton::Right: return m.rmb;
    case InteractButton::Middle: return m.mmb;
  }
  return false;
}

inline bool WasButtonDown(InteractButton b) noexcept {
  switch (b) {
    case InteractButton::Left: return state.prevLmb;
    case InteractButton::Right: return state.prevRmb;
    case InteractButton::Middle: return state.prevMmb;
  }
  return false;
}

inline uint32_t SampleModifiers() noexcept {
  uint32_t m = 0;
  if (GetAsyncKeyState(VK_MENU) & 0x8000) m |= EiemPointerInteract::kModAlt;
  if (GetAsyncKeyState(VK_CONTROL) & 0x8000) m |= EiemPointerInteract::kModCtrl;
  if (GetAsyncKeyState(VK_SHIFT) & 0x8000) m |= EiemPointerInteract::kModShift;
  if ((GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000)) {
    m |= EiemPointerInteract::kModWin;
  }
  return m;
}

inline bool ReadWorldPos(void* tr, Vec3& out) noexcept {
  if (!Alive(tr)) return false;
  try {
    if (UnityApi::trWorldPosGetIcall) {
      Vector3 v{};
      UnityApi::trWorldPosGetIcall(tr, &v);
      if (std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z)) {
        out = {v.x, v.y, v.z};
        return true;
      }
      return false;
    }
    if (UnityApi::trWorldPosGet) {
      const auto v = UnityApi::Scalar<Vector3>(UnityApi::trWorldPosGet, tr);
      if (std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z)) {
        out = {v.x, v.y, v.z};
        return true;
      }
    }
  } catch (...) {}
  return false;
}

inline bool ReadWorldRot(void* tr, std::array<float, 4>& out) noexcept {
  if (!Alive(tr)) return false;
  try {
    if (UnityApi::trWorldRotGetIcall) {
      Quaternion q{};
      UnityApi::trWorldRotGetIcall(tr, &q);
      if (std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w)) {
        out = {q.x, q.y, q.z, q.w};
        return true;
      }
      return false;
    }
    if (UnityApi::trWorldRotGet) {
      const auto q = UnityApi::Scalar<Quaternion>(UnityApi::trWorldRotGet, tr);
      if (std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w)) {
        out = {q.x, q.y, q.z, q.w};
        return true;
      }
    }
  } catch (...) {}
  return false;
}

inline void* GetGoTransform(void* go) noexcept {
  if (!Alive(go) || !UnityApi::goTransform) return nullptr;
  try { return UnityApi::Call(UnityApi::goTransform, go); }
  catch (...) { return nullptr; }
}

inline void* GetCompTransform(void* comp) noexcept {
  if (!Alive(comp) || !UnityApi::componentTransform) return nullptr;
  try { return UnityApi::Call(UnityApi::componentTransform, comp); }
  catch (...) { return nullptr; }
}

inline bool IsBehaviourActiveAndEnabled(void* beh) noexcept {
  if (!Alive(beh)) return false;
  if (!UnityApi::behaviourIsActiveAndEnabled) return true;
  try { return UnityApi::Scalar<unsigned char>(UnityApi::behaviourIsActiveAndEnabled, beh) != 0; }
  catch (...) { return false; }
}

inline void CollectHierarchyBones(void* rootTr, std::vector<BoneScanEntry>& out) noexcept {
  if (!Alive(rootTr) || !UnityApi::trChildCount || !UnityApi::trGetChild) return;
  constexpr size_t kMaxBones = 2048;
  struct QueueItem {
    void* tr;
    std::string prefix;
  };
  std::vector<QueueItem> queue;
  queue.reserve(256);
  queue.push_back({rootTr, {}});
  for (size_t qi = 0; qi < queue.size() && out.size() < kMaxBones; ++qi) {
    void* cur = queue[qi].tr;
    if (!Alive(cur)) continue;
    std::string nextPrefix = queue[qi].prefix;
    if (cur != rootTr) {
      std::string nm = UnityApi::Name(cur);
      if (!nm.empty()) {
        std::string leafLower = EiemStringUtil::LowerAscii(nm);
        if (leafLower.rfind("__eff_animationrig_", 0) == 0) continue;
        std::string fullLower = queue[qi].prefix.empty() ? leafLower : (queue[qi].prefix + "/" + leafLower);
        nextPrefix = fullLower;
        out.push_back({std::move(fullLower), std::move(leafLower), cur});
      }
    }
    try {
      const int cc = UnityApi::Scalar<int>(UnityApi::trChildCount, cur);
      const int lim = (std::min)(cc, 128);
      for (int i = 0; i < lim; ++i) {
        int idx = i;
        void* args[] = {&idx};
        void* ch = UnityApi::Call(UnityApi::trGetChild, cur, args);
        if (Alive(ch)) queue.push_back({ch, nextPrefix});
      }
    } catch (...) {}
  }
}

inline void* ResolveLiveTransform(void* srcTr) noexcept {
  if (!Alive(srcTr)) return nullptr;
  void* disp = RuntimeGameBones::DisplayPose::ActiveTarget(srcTr);
  return Alive(disp) ? disp : srcTr;
}

inline void ReadLossyScaleVec(void* tr, Vec3& outVec, float& outMag) noexcept {
  outVec = {1.f, 1.f, 1.f};
  outMag = 1.f;
  if (!Alive(tr)) return;
  static bool resolved = false;
  static void (*lossyIcall)(void*, float*) = nullptr;
  if (!resolved) {
    resolved = true;
    if (il2cpp_resolve_icall) {
      lossyIcall = reinterpret_cast<void (*)(void*, float*)>(
          il2cpp_resolve_icall("UnityEngine.Transform::get_lossyScale_Injected(UnityEngine.Vector3&)"));
    }
  }
  if (!lossyIcall) return;
  try {
    float s[3]{1.f, 1.f, 1.f};
    lossyIcall(tr, s);
    if (std::isfinite(s[0]) && std::isfinite(s[1]) && std::isfinite(s[2])) {
      const float mag = (std::fabs(s[0]) + std::fabs(s[1]) + std::fabs(s[2])) / 3.f;
      if (mag > 1e-4f && mag < 100.f) {
        outVec = {s[0], s[1], s[2]};
        outMag = mag;
      }
    }
  } catch (...) {}
}

inline bool ComputeCapsuleWorld(const InteractDef& def, void* boneATr, void* boneBTr,
                                Vec3& outA, Vec3& outB, float& outRa, float& outRb,
                                float* outScaleA = nullptr) noexcept {
  void* liveA = ResolveLiveTransform(boneATr);
  Vec3 posA{};
  if (!ReadWorldPos(liveA, posA)) return false;
  Vec3 sVecA{1.f, 1.f, 1.f};
  float scaleA = 1.f;
  ReadLossyScaleVec(liveA, sVecA, scaleA);
  if (outScaleA) *outScaleA = scaleA;
  std::array<float, 4> rotA{0.f, 0.f, 0.f, 1.f};
  if (LengthSq(def.offsetA) > 1e-10f && ReadWorldRot(liveA, rotA)) {
    const Vec3 scaledOffA{def.offsetA[0] * sVecA[0], def.offsetA[1] * sVecA[1], def.offsetA[2] * sVecA[2]};
    posA = Add(posA, EiemMath3D::QuatRotate(rotA, scaledOffA));
  }
  outA = posA;
  outRa = def.radius * scaleA;
  if (void* liveB = ResolveLiveTransform(boneBTr); Alive(liveB)) {
    Vec3 posB{};
    if (ReadWorldPos(liveB, posB)) {
      Vec3 sVecB{1.f, 1.f, 1.f};
      float scaleB = 1.f;
      ReadLossyScaleVec(liveB, sVecB, scaleB);
      std::array<float, 4> rotB{0.f, 0.f, 0.f, 1.f};
      if (LengthSq(def.offsetB) > 1e-10f && ReadWorldRot(liveB, rotB)) {
        const Vec3 scaledOffB{def.offsetB[0] * sVecB[0], def.offsetB[1] * sVecB[1], def.offsetB[2] * sVecB[2]};
        posB = Add(posB, EiemMath3D::QuatRotate(rotB, scaledOffB));
      }
      outB = posB;
      outRb = def.radiusB * scaleB;
      return true;
    }
  }
  outB = posA;
  outRb = outRa;
  return true;
}

inline bool CameraRendersToScreen(void* cam) noexcept {
  if (!Alive(cam)) return false;
  if (!RuntimeStageGizmo::api.getTargetTexture) return true;
  try {
    void* rt = UnityApi::Call(RuntimeStageGizmo::api.getTargetTexture, cam);
    return !Alive(rt);
  } catch (...) {
    return true;
  }
}

inline void* ResolveActiveCamera(const std::vector<void*>& uiRoots, bool& outCamIsUi) noexcept {
  outCamIsUi = false;
  void* mainCam = nullptr;
  if (RuntimeStageGizmo::api.getMainCamera) {
    try { mainCam = UnityApi::Call(RuntimeStageGizmo::api.getMainCamera, nullptr); } catch (...) {}
  }
  if (!Alive(mainCam) || !IsBehaviourActiveAndEnabled(mainCam) || !CameraRendersToScreen(mainCam)) mainCam = nullptr;

  if (uiRoots.empty()) {
    if (mainCam || !RuntimeStageGizmo::api.getAllCameras) return mainCam;
    const int curFrame = RuntimeShapes::lastFrame;
    const uint64_t curOwnerRev = FullResourceReload::ownerRevision;
    const uint64_t curSceneRev = RuntimeStage::SceneTransitionRevision();
    const bool missValid =
        state.allCamerasMissOwnerRev == curOwnerRev &&
        state.allCamerasMissSceneRev == curSceneRev &&
        state.allCamerasMissUiCount == 0 &&
        curFrame >= state.allCamerasMissFrame &&
        (curFrame - state.allCamerasMissFrame) < 30;
    if (!missValid) {
      try {
        auto arrRef = Ref::Make(UnityApi::Call(RuntimeStageGizmo::api.getAllCameras, nullptr), false);
        for (void* cam : UnityApi::ReferenceArray(arrRef.Get())) {
          if (Alive(cam) && IsBehaviourActiveAndEnabled(cam) && CameraRendersToScreen(cam)) return cam;
        }
      } catch (...) {}
      state.allCamerasMissFrame = curFrame;
      state.allCamerasMissOwnerRev = curOwnerRev;
      state.allCamerasMissSceneRev = curSceneRev;
      state.allCamerasMissUiCount = 0;
    }
    return nullptr;
  }

  auto camFramesAnyUi = [&](void* cam) noexcept -> bool {
    if (!Alive(cam) || !CameraRendersToScreen(cam) || !RuntimeStageGizmo::api.worldToScreenPoint) return false;
    int pw = 1920, ph = 1080;
    try {
      if (RuntimeStageGizmo::api.getPixelWidth && RuntimeStageGizmo::api.getPixelHeight) {
        const int w = UnityApi::Scalar<int>(RuntimeStageGizmo::api.getPixelWidth, cam);
        const int h = UnityApi::Scalar<int>(RuntimeStageGizmo::api.getPixelHeight, cam);
        if (w > 0 && h > 0) { pw = w; ph = h; }
      }
    } catch (...) {}
    for (void* root : uiRoots) {
      if (!Alive(root) || !UnityApi::ActiveInHierarchy(root)) continue;
      void* tr = GetGoTransform(root);
      Vec3 wp{};
      if (!ReadWorldPos(tr, wp)) continue;
      // Probe torso height (+1.0m) in case root is at feet near bottom edge of preview frustum.
      std::array<float, 3> sp{};
      if (RuntimeStageGizmo::TryWorldToScreen(cam, {wp[0], wp[1] + 1.0f, wp[2]}, sp) &&
          sp[2] > 0.05f && sp[2] < 30.f &&
          sp[0] >= -float(pw) * 0.25f && sp[0] <= float(pw) * 1.25f &&
          sp[1] >= -float(ph) * 0.25f && sp[1] <= float(ph) * 1.25f) {
        return true;
      }
    }
    return false;
  };

  // Zero-allocation fast path: test cached UI Preview camera first so Camera.get_allCameras()
  // does NOT allocate a managed Camera[] array on the Unity GC heap 60 times/sec!
  if (void* cached = state.cachedUiCamera.Get();
      Alive(cached) && IsBehaviourActiveAndEnabled(cached) && camFramesAnyUi(cached)) {
    outCamIsUi = true;
    return cached;
  }
  if (mainCam && camFramesAnyUi(mainCam)) {
    state.cachedUiCamera = Ref::Make(mainCam, true);
    outCamIsUi = true;
    return mainCam;
  }

  if (RuntimeStageGizmo::api.getAllCameras) {
    const int curFrame = RuntimeShapes::lastFrame;
    const uint64_t curOwnerRev = FullResourceReload::ownerRevision;
    const uint64_t curSceneRev = RuntimeStage::SceneTransitionRevision();
    const size_t curUiCount = FullResourceReload::liveUIModels.size();
    const bool missValid =
        state.allCamerasMissOwnerRev == curOwnerRev &&
        state.allCamerasMissSceneRev == curSceneRev &&
        state.allCamerasMissUiCount == curUiCount &&
        curFrame >= state.allCamerasMissFrame &&
        (curFrame - state.allCamerasMissFrame) < 30;
    if (!missValid) {
      try {
        auto arrRef = Ref::Make(UnityApi::Call(RuntimeStageGizmo::api.getAllCameras, nullptr), false);
        const auto cams = UnityApi::ReferenceArray(arrRef.Get());
        for (void* cam : cams) {
          if (!Alive(cam) || !IsBehaviourActiveAndEnabled(cam)) continue;
          if (camFramesAnyUi(cam)) {
            state.cachedUiCamera = Ref::Make(cam, true);
            outCamIsUi = true;
            return cam;
          }
        }
      } catch (...) {}
      state.allCamerasMissFrame = curFrame;
      state.allCamerasMissOwnerRev = curOwnerRev;
      state.allCamerasMissSceneRev = curSceneRev;
      state.allCamerasMissUiCount = curUiCount;
    }
  }
  // No enabled camera actually frames the pooled UI model: we are in Open World, NOT UI Preview!
  return mainCam;
}

inline void RebuildHandlesIfNeeded() noexcept {
  const uint64_t ctrlRev = RuntimeControls::revision;
  if (state.cachedControlRev == ctrlRev) return;
  state.cachedControlRev = ctrlRev;
  state.handles.clear();
  state.handleByName.clear();
  state.handleTargets.clear();
  state.activeHandleKeys.clear();
  state.boneScanCache.clear();
  state.anyHandleAllowsHiddenCursor = false;
  state.cachedOwnerRev = ~uint64_t(0);  // force target re-resolution
  // If grab pointed into an old Package's InteractDef, release cleanly to avoid dangling pointers.
  if (state.grab.active) {
    if (auto it = state.states.find(state.grab.handleName); it != state.states.end()) {
      it->second.dragging = false;
      it->second.raw = {0.f, 0.f, 0.f};
      it->second.worldRawOffset = {0.f, 0.f, 0.f};
    }
    state.grab.Clear();
  }
  state.hoveredHandleName.clear();
  state.hoveredHandleId.clear();
  state.hoveredPackageId.clear();

  const auto graph = RuntimeControls::controlGraph;
  if (!graph) {
    state.states.clear();
    return;
  }
  for (const auto& pkg : *graph) {
    if (RuntimeControls::disabledAppearanceMods.count(pkg.id)) continue;
    if (!pkg.program || pkg.program->interacts.empty()) continue;
    std::string pkgChar;
    for (const auto& [ident, _part] : pkg.targetIndex) {
      pkgChar = EiemCharacterMods::Character(ident.path);
      if (!pkgChar.empty()) break;
    }
    for (const auto& [defId, def] : pkg.program->interacts) {
      state.handles.push_back({pkg.id, pkgChar, !pkg.parts.empty(), &def});
    }
  }
  std::sort(state.handles.begin(), state.handles.end(),
            [](const HandleEntry& a, const HandleEntry& b) {
              if (a.def->priority != b.def->priority) return a.def->priority > b.def->priority;
              if (a.def->id != b.def->id) return a.def->id < b.def->id;
              return a.packageId < b.packageId;
            });

  std::unordered_set<std::string> liveNames;
  for (const auto& h : state.handles) {
    liveNames.insert(h.def->name);
    if (!h.def->requireCursor) state.anyHandleAllowsHiddenCursor = true;
    state.handleByName.emplace(h.def->name, &h);  // first (highest priority) wins
    state.states.try_emplace(h.def->name);
  }
  for (auto it = state.states.begin(); it != state.states.end();) {
    if (!liveNames.count(it->first)) it = state.states.erase(it);
    else ++it;
  }
}

inline void RebuildTargetsIfNeeded() noexcept {
  if (state.handles.empty()) {
    state.handleTargets.clear();
    return;
  }
  const uint64_t ownerRev = FullResourceReload::ownerRevision;
  const uint64_t spawnRev = RuntimeStage::spawnRevision;
  const uint64_t worldNpcRev = RuntimeStage::worldNpcRevision;
  const uint64_t npcOverlayRev = RuntimeStage::npcOverlayRevision;
  const uint64_t boundRev = RuntimeShapes::boundRevision.load(std::memory_order_acquire);
  const uint64_t sceneRev = RuntimeStage::SceneTransitionRevision();
  // Purely event-driven target rebuild: ZERO periodic polling!
  if (state.cachedOwnerRev == ownerRev &&
      state.cachedSpawnRev == spawnRev &&
      state.cachedWorldNpcRev == worldNpcRev &&
      state.cachedNpcOverlayRev == npcOverlayRev &&
      state.cachedBoundRev == boundRev &&
      state.cachedSceneRev == sceneRev &&
      state.handleTargets.size() == state.handles.size()) {
    return;
  }
  if (state.cachedOwnerRev != ownerRev ||
      state.cachedSpawnRev != spawnRev ||
      state.cachedNpcOverlayRev != npcOverlayRev ||
      state.cachedSceneRev != sceneRev) {
    state.boneScanCache.clear();
  }
  state.cachedOwnerRev = ownerRev;
  state.cachedSpawnRev = spawnRev;
  state.cachedWorldNpcRev = worldNpcRev;
  state.cachedNpcOverlayRev = npcOverlayRev;
  state.cachedBoundRev = boundRev;
  state.cachedSceneRev = sceneRev;

  struct CandidateRoot {
    void* go = nullptr;
    void* tr = nullptr;
    std::string character;
    bool isUI = false;
    std::unordered_set<std::string> packages;
    std::vector<BoneScanEntry> bones;
    bool bonesScanned = false;
  };
  std::vector<CandidateRoot> roots;
  std::unordered_map<void*, size_t> rootIdxByGo;
  std::unordered_map<void*, size_t> rootIdxByTr;

  auto addRoot = [&](void* go, const std::string& charCode, bool isUI) {
    if (!Alive(go)) return;
    if (auto it = rootIdxByGo.find(go); it != rootIdxByGo.end()) {
      auto& existing = roots[it->second];
      if (existing.character.empty() && !charCode.empty()) existing.character = charCode;
      if (isUI) existing.isUI = true;
      return;
    }
    void* tr = GetGoTransform(go);
    if (!Alive(tr)) return;
    const size_t idx = roots.size();
    CandidateRoot cr;
    cr.go = go;
    cr.tr = tr;
    cr.character = EiemStringUtil::LowerAscii(charCode);
    cr.isUI = isUI;
    roots.push_back(std::move(cr));
    rootIdxByGo.emplace(go, idx);
    rootIdxByTr.emplace(tr, idx);
  };

  for (const auto& [k, ui] : FullResourceReload::liveUIModels) {
    void* root = ui.root.Get();
    if (!Alive(root)) continue;
    const std::string ch = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(ui.path));
    addRoot(root, ch, true);
  }
  struct SlotCollectCtx {
    decltype(addRoot)* fn;
  } slotCtx{&addRoot};
  RuntimeStage::ForEachActiveSlotRoot(
      [](void* ctx, void* root, const char* code) {
        auto* c = static_cast<SlotCollectCtx*>(ctx);
        (*c->fn)(root, code ? std::string(code) : std::string{}, false);
      },
      &slotCtx);
  for (const auto& [k, part] : FullResourceReload::liveParts) {
    void* root = part.root.Get();
    if (!Alive(root)) continue;
    const std::string ch = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(part.path));
    addRoot(root, ch, false);
  }
  for (const auto& [k, cl] : FullResourceReload::liveControlledClones) {
    void* root = cl.root.Get();
    if (!Alive(root)) continue;
    const std::string ch = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(cl.path));
    addRoot(root, ch, false);
  }
  for (const auto& [k, mt] : FullResourceReload::liveMaterialClones) {
    void* root = mt.root.Get();
    if (!Alive(root)) continue;
    const std::string ch = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(mt.path));
    addRoot(root, ch, false);
  }
  for (const auto& [k, npc] : RuntimeStage::liveWorldNpcRoots) {
    void* root = npc.root.Get();
    if (!Alive(root)) continue;
    addRoot(root, !npc.shortCode.empty() ? npc.shortCode : npc.stem, false);
  }
  // Intentionally do NOT scan FullResourceReload::liveHelperModels (200+ enemies/props/chests):
  // player squad, UI previews, stage actors, and major NPCs are already registered above (1-8 roots total).

  // Map each root to the Mod packages currently bound to any renderer under it (for scope=mod handles).
  if (!roots.empty() && UnityApi::trGetParentIcall) {
    for (const auto& [renderer, binding] : RuntimeShapes::bound) {
      if (!Alive(renderer)) continue;
      const auto* spec = RuntimeControls::FindPartSpec(binding.marker);
      if (!spec || spec->package.empty()) continue;
      void* tr = GetCompTransform(renderer);
      for (int depth = 0; depth < 24 && Alive(tr); ++depth) {
        if (auto it = rootIdxByTr.find(tr); it != rootIdxByTr.end()) {
          roots[it->second].packages.insert(spec->package);
          break;
        }
        tr = UnityApi::trGetParentIcall(tr);
      }
    }
  }

  auto sameCharacter = [](const std::string& a, const std::string& b) noexcept -> bool {
    if (a.empty() || b.empty()) return false;
    const auto sa = EiemStringUtil::ShortCharacterCode(EiemStringUtil::LowerAscii(a));
    const auto sb = EiemStringUtil::ShortCharacterCode(EiemStringUtil::LowerAscii(b));
    return !sa.empty() && sa == sb;
  };

  state.handleTargets.assign(state.handles.size(), {});
  for (size_t hi = 0; hi < state.handles.size(); ++hi) {
    const auto& h = state.handles[hi];
    const auto& def = *h.def;
    auto& outTargets = state.handleTargets[hi];
    for (auto& cr : roots) {
      if (!def.global) {
        const bool ownsPkg = cr.packages.count(h.packageId) > 0;
        const bool fallbackCharMod = !h.packageHasParts && !h.packageCharacter.empty() &&
                                     sameCharacter(cr.character, h.packageCharacter);
        if (!ownsPkg && !fallbackCharMod) continue;
      }
      if (!def.MatchesCharacter(cr.character)) continue;
      if (!cr.bonesScanned) {
        bool hitCache = false;
        if (auto cIt = state.boneScanCache.find(cr.go);
            cIt != state.boneScanCache.end() &&
            cIt->second.rootGo.Get() == cr.go && cIt->second.rootTr.Get() == cr.tr) {
          cr.bones.clear();
          cr.bones.reserve(cIt->second.bones.size());
          hitCache = true;
          for (const auto& cb : cIt->second.bones) {
            void* btr = cb.tr.Get();
            if (!Alive(btr)) {
              hitCache = false;
              cr.bones.clear();
              break;
            }
            cr.bones.push_back({cb.fullLower, cb.leafLower, btr});
          }
        }
        if (!hitCache) {
          cr.bones.clear();
          CollectHierarchyBones(cr.tr, cr.bones);
          if (state.boneScanCache.size() >= 128) {
            for (auto it = state.boneScanCache.begin(); it != state.boneScanCache.end();) {
              if (!Alive(it->second.rootGo.Get())) it = state.boneScanCache.erase(it);
              else ++it;
            }
            if (state.boneScanCache.size() >= 128) state.boneScanCache.clear();
          }
          CachedRootBones cached{Ref::Make(cr.go, true), Ref::Make(cr.tr, true), {}};
          cached.bones.reserve(cr.bones.size());
          for (const auto& be : cr.bones) {
            if (Alive(be.tr)) cached.bones.push_back({be.fullLower, be.leafLower, Ref::Make(be.tr, true)});
          }
          state.boneScanCache.insert_or_assign(cr.go, std::move(cached));
        }
        cr.bonesScanned = true;
      }
      void* boneA = nullptr;
      void* boneB = nullptr;
      for (const auto& be : cr.bones) {
        if (!boneA && EiemControlProgram::GlobalBonePoseRule::MatchesBonePattern(be.fullLower, be.leafLower, def.boneA)) {
          boneA = be.tr;
        }
        if (!def.boneB.empty() && !boneB &&
            EiemControlProgram::GlobalBonePoseRule::MatchesBonePattern(be.fullLower, be.leafLower, def.boneB)) {
          boneB = be.tr;
        }
        if (boneA && (def.boneB.empty() || boneB)) break;
      }
      if (!boneA) continue;
      ResolvedTarget rt;
      rt.rootGo = Ref::Make(cr.go, true);
      rt.rootTr = Ref::Make(cr.tr, true);
      rt.boneATr = Ref::Make(boneA, true);
      if (boneB) rt.boneBTr = Ref::Make(boneB, true);
      rt.rootKey = cr.go;
      rt.boneAKey = boneA;
      rt.isUI = cr.isUI;
      outTargets.push_back(std::move(rt));
    }
  }
}

inline EiemControlProgram::InteractEventPayload BuildPayload(const InteractState& s) noexcept {
  EiemControlProgram::InteractEventPayload p;
  p.x = s.value[0];
  p.y = s.value[1];
  p.z = s.value[2];
  p.distance = s.distance;
  p.ratio = s.ratio;
  p.stroke = s.stroke;
  return p;
}

inline void EmitEvent(std::vector<FiredEvent>& out, const std::string& pkgId,
                      const std::string& handleId, const std::string& handleName,
                      bool isGlobal, InteractEventKind kind, const InteractState& s) {
  out.push_back({pkgId, handleId, handleName, isGlobal, kind, BuildPayload(s)});
}

inline bool CheckHandleEnabled(const HandleEntry& h) noexcept {
  if (!h.def->enabled) return true;
  try {
    return h.def->enabled->Evaluate(RuntimeControls::EffectiveValues(h.packageId)) != 0.0;
  } catch (...) {
    return false;
  }
}

inline const HandleEntry* FindHandleEntry(const std::string& packageId,
                                          const std::string& handleId,
                                          const std::string& handleName) noexcept {
  if (!packageId.empty() && !handleId.empty()) {
    for (const auto& h : state.handles) {
      if (h.def && h.packageId == packageId && h.def->id == handleId) return &h;
    }
  }
  if (auto it = state.handleByName.find(handleName); it != state.handleByName.end()) return it->second;
  return nullptr;
}

inline Vec3 TransformWorldToDragSpace(const Vec3& worldDelta, DragSpace space,
                                      void* rootTr, void* boneATr,
                                      const MouseState& m, double grabSx, double grabSy,
                                      float unscaledMaxDist, float scaleA) noexcept {
  const float invScale = (scaleA > 1e-4f) ? (1.f / scaleA) : 1.f;
  switch (space) {
    case DragSpace::Actor: {
      std::array<float, 4> rootRot{0.f, 0.f, 0.f, 1.f};
      if (ReadWorldRot(ResolveLiveTransform(rootTr), rootRot)) {
        return Scale(EiemMath3D::QuatRotate(EiemMath3D::QuatConj(rootRot), worldDelta), invScale);
      }
      return Scale(worldDelta, invScale);
    }
    case DragSpace::Bone: {
      std::array<float, 4> boneRot{0.f, 0.f, 0.f, 1.f};
      if (ReadWorldRot(ResolveLiveTransform(boneATr), boneRot)) {
        return Scale(EiemMath3D::QuatRotate(EiemMath3D::QuatConj(boneRot), worldDelta), invScale);
      }
      return Scale(worldDelta, invScale);
    }
    case DragSpace::Camera: {
      return Scale({Dot(worldDelta, m.camRight), Dot(worldDelta, m.camUp), Dot(worldDelta, m.camForward)}, invScale);
    }
    case DragSpace::Screen: {
      const float invW = m.viewportW > 0 ? (1.f / float(m.viewportW)) : 0.f;
      const float invH = m.viewportH > 0 ? (1.f / float(m.viewportH)) : 0.f;
      Vec3 d{float(m.x - grabSx) * invW, float(m.y - grabSy) * invH, 0.f};
      if (unscaledMaxDist > 1e-4f) {
        const float len = Length(d);
        if (len > unscaledMaxDist) d = Scale(d, unscaledMaxDist / len);
      }
      return d;
    }
  }
  return Scale(worldDelta, invScale);
}

void Frame(bool focused, double elapsed, int frame, std::vector<FiredEvent>& outEvents) noexcept {
  outEvents.clear();
  state.activeThisFrame = false;
  if (!UnityApi::managedAlive.load(std::memory_order_relaxed)) return;

  RebuildHandlesIfNeeded();
  // Release active grab, hover, and stale spring/camera state cleanly on hard scene transitions.
  const uint64_t curSceneRev = RuntimeStage::SceneTransitionRevision();
  const bool sceneChanged = (state.cachedSceneRev != ~uint64_t(0) && state.cachedSceneRev != curSceneRev);
  const bool loadingNow = RuntimeControls::nativeSceneLoading || RuntimeStage::IsInLoadingOrTransition();
  if (sceneChanged || loadingNow) {
    const bool hadCapture = state.grab.active || !state.hoveredHandleName.empty();
    if (state.grab.active) {
      if (auto it = state.states.find(state.grab.handleName); it != state.states.end()) {
        it->second.dragging = false;
        it->second.raw = {0.f, 0.f, 0.f};
        it->second.worldRawOffset = {0.f, 0.f, 0.f};
        EmitEvent(outEvents, state.grab.packageId, state.grab.handleId, state.grab.handleName,
                  state.grab.def ? state.grab.def->global : false, InteractEventKind::Release, it->second);
      }
      state.grab.Clear();
    }
    if (!state.hoveredHandleName.empty()) {
      if (auto it = state.states.find(state.hoveredHandleName); it != state.states.end()) {
        it->second.hovered = false;
        const auto* h = FindHandleEntry(state.hoveredPackageId, state.hoveredHandleId, state.hoveredHandleName);
        EmitEvent(outEvents, state.hoveredPackageId, state.hoveredHandleId, state.hoveredHandleName,
                  h && h->def ? h->def->global : false, InteractEventKind::HoverExit, it->second);
      }
      state.hoveredHandleName.clear();
      state.hoveredHandleId.clear();
      state.hoveredPackageId.clear();
    }
    if (hadCapture) {
      HWND gameHwnd = RuntimeControls::panel.gameWindow.load(std::memory_order_relaxed);
      RuntimeStageGizmo::GameInputInterceptor::Instance().SetPointerCapture(gameHwnd, false, 0u, 0u);
    }
    if (!outEvents.empty()) {
      ++state.interactRevision;
      ++state.revision;
    }
    if (sceneChanged) {
      for (auto& [k, s] : state.states) s.Reset();
      state.cachedUiCamera = {};
      state.boneScanCache.clear();
      state.cachedSceneRev = curSceneRev;
      state.cachedOwnerRev = ~uint64_t(0);
    }
    state.hoveredRootKey = nullptr;
    state.activeInteractRoot = nullptr;
    state.anyInteractActive = false;
    if (loadingNow) {
      state.activeThisFrame = false;
      return;
    }
  }

  HWND gameHwnd = RuntimeControls::panel.gameWindow.load(std::memory_order_relaxed);
  const float dt = float(std::clamp(elapsed, 0.0, 0.05));

  // ---- 1. Sample MouseState (skip Win32 queries completely when unfocused!) ----
  const MouseState prevMouse = state.mouse;
  MouseState cur{};
  cur.focused = focused;

  POINT screenPt{};
  bool gotCursor = false;
  bool overViewport = false;
  int cw = 0, ch = 0;
  POINT clientPt{0, 0};
  if (focused) {
    gotCursor = GetCursorPos(&screenPt) != 0;
    CURSORINFO ci{};
    ci.cbSize = sizeof(CURSORINFO);
    if (GetCursorInfo(&ci)) {
      cur.cursorVisible = (ci.flags & CURSOR_SHOWING) != 0;
    }
    if (gotCursor && gameHwnd && IsWindow(gameHwnd)) {
      RECT cr{};
      if (GetClientRect(gameHwnd, &cr)) {
        cw = cr.right - cr.left;
        ch = cr.bottom - cr.top;
      }
      clientPt = screenPt;
      if (ScreenToClient(gameHwnd, &clientPt) && cw > 0 && ch > 0) {
        cur.viewportW = cw;
        cur.viewportH = ch;
        cur.x = double(clientPt.x);
        cur.y = double(clientPt.y);
        cur.u = std::clamp(cur.x / double(cw), 0.0, 1.0);
        cur.v = std::clamp(cur.y / double(ch), 0.0, 1.0);

        bool blockedByOverlay = false;
        HWND panelHwnd = RuntimeControls::panel.window.load(std::memory_order_relaxed);
        if (panelHwnd && IsWindowVisible(panelHwnd)) {
          if (GetCapture() == panelHwnd || GetForegroundWindow() == panelHwnd) {
            blockedByOverlay = true;
          } else {
            RECT pr{};
            if (GetWindowRect(panelHwnd, &pr) && PtInRect(&pr, screenPt)) blockedByOverlay = true;
          }
        }
        if (!blockedByOverlay && clientPt.x >= 0 && clientPt.y >= 0 && clientPt.x < cw && clientPt.y < ch) {
          HWND hitWin = WindowFromPoint(screenPt);
          if (hitWin) {
            HWND hitRoot = GetAncestor(hitWin, GA_ROOT);
            HWND gizmoHwnd = RuntimeStageGizmo::overlay.hwnd;
            if (hitRoot == gameHwnd || (gizmoHwnd && hitRoot == gizmoHwnd)) {
              overViewport = true;
            }
          } else {
            overViewport = true;
          }
        }
      }
    }
  }
  cur.overViewport = overViewport;

  if (state.hasPrevMouse && prevMouse.focused && gotCursor && cw > 0 && ch > 0) {
    cur.dx = cur.x - prevMouse.x;
    cur.dy = cur.y - prevMouse.y;
  }

  if (focused) {
    static int swappedSampleFrame = -1000;
    static bool swappedCached = false;
    if (frame < swappedSampleFrame || frame - swappedSampleFrame >= 120) {
      swappedCached = GetSystemMetrics(SM_SWAPBUTTON) != 0;
      swappedSampleFrame = frame;
    }
    const int vkPrimary = swappedCached ? VK_RBUTTON : VK_LBUTTON;
    const int vkSecondary = swappedCached ? VK_LBUTTON : VK_RBUTTON;
    cur.lmb = (GetAsyncKeyState(vkPrimary) & 0x8000) != 0;
    cur.rmb = (GetAsyncKeyState(vkSecondary) & 0x8000) != 0;
    cur.mmb = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0;
  }

  // Wheel: prefer subclass WM_MOUSEWHEEL accumulator when hooked; fallback to EiemShortcutInput wheelFrame.
  const int rawWheel = RuntimeStageGizmo::GameInputInterceptor::Instance().DrainWheelDelta();
  if (focused) {
    if (rawWheel != 0) {
      cur.wheel = double(rawWheel) / 120.0;
    } else if (EiemShortcutInput::wheelFrame.directions != 0) {
      if (EiemShortcutInput::wheelFrame.directions & 1u) cur.wheel += 1.0;
      if (EiemShortcutInput::wheelFrame.directions & 2u) cur.wheel -= 1.0;
    }
  }

  // ---- 2. Active Camera & 3D Ray (ZERO Unity calls when cursor is hidden in FPS mode!) ----
  const bool inLiveStory = RuntimeControls::storyOwnsAnimation;
  const bool hardBlocked = !focused ||
                           RuntimeControls::panel.modsHidden ||
                           RuntimeControls::panel.stopping ||
                           RuntimeControls::SuspendForVideoCg() ||
                           inLiveStory ||
                           RuntimeStage::IsInLoadingOrTransition() ||
                           RuntimeControls::panel.editingText.load(std::memory_order_relaxed) ||
                           RuntimeStageGizmo::IsDragging() ||
                           RuntimeStageGizmo::IsHovering();

  bool hasActiveUiModel = false;
  bool blockedByGameMenuUi = false;
  const bool needRay = !hardBlocked && cur.overViewport && cw > 0 && ch > 0 && RuntimeStageGizmo::rayReady &&
                       (cur.cursorVisible || state.anyHandleAllowsHiddenCursor || state.grab.active) &&
                       (!state.handles.empty() || RuntimeControls::anyLookAtMouseConsumer);
  void* cam = nullptr;
  if (needRay) {
    std::vector<void*> uiRoots;
    for (const auto& [k, ui] : FullResourceReload::liveUIModels) {
      if (void* r = ui.root.Get(); Alive(r) && UnityApi::ActiveInHierarchy(r)) uiRoots.push_back(r);
    }
    bool camIsUi = false;
    cam = ResolveActiveCamera(uiRoots, camIsUi);
    hasActiveUiModel = camIsUi;
    // In Open World (!hasActiveUiModel), NEVER hit-test 3D characters or run look_at mouse
    // behind 2D game UI menus (Map / Backpack / ESC / Settings / HUD buttons)!
    blockedByGameMenuUi = !hasActiveUiModel && cur.cursorVisible && !state.grab.active &&
                          RuntimeStageGizmo::IsPointerOverGameUi();
    if (Alive(cam) && !blockedByGameMenuUi) {
      int camW = cw, camH = ch;
      try {
        if (RuntimeStageGizmo::api.getPixelWidth && RuntimeStageGizmo::api.getPixelHeight) {
          const int pw = UnityApi::Scalar<int>(RuntimeStageGizmo::api.getPixelWidth, cam);
          const int ph = UnityApi::Scalar<int>(RuntimeStageGizmo::api.getPixelHeight, cam);
          if (pw > 0 && ph > 0) { camW = pw; camH = ph; }
        }
      } catch (...) {}
      const float ux = (float(clientPt.x) / float(cw)) * float(camW);
      const float uy = (1.0f - float(clientPt.y) / float(ch)) * float(camH);
      Vec3 rOrig{}, rDir{};
      if (RuntimeStageGizmo::TryScreenPointToRay(cam, ux, uy, rOrig, rDir)) {
        cur.rayOrigin = rOrig;
        cur.rayDir = NormalizeVec(rDir, {0.f, 0.f, 1.f});
        cur.hasRay = true;
      }
      if (void* camTr = GetCompTransform(cam)) {
        ReadWorldPos(camTr, cur.camPos);
        std::array<float, 4> camRot{0.f, 0.f, 0.f, 1.f};
        if (ReadWorldRot(camTr, camRot)) {
          cur.camForward = NormalizeVec(EiemMath3D::QuatRotate(camRot, {0.f, 0.f, 1.f}), {0.f, 0.f, 1.f});
          cur.camRight = NormalizeVec(EiemMath3D::QuatRotate(camRot, {1.f, 0.f, 0.f}), {1.f, 0.f, 0.f});
          cur.camUp = NormalizeVec(EiemMath3D::QuatRotate(camRot, {0.f, 1.f, 0.f}), {0.f, 1.f, 0.f});
        }
      }
    }
  }
  state.rayIsUiCamera = cur.hasRay && hasActiveUiModel;

  const bool hadPrevMouse = state.hasPrevMouse;
  state.mouse = cur;
  state.hasPrevMouse = focused && gotCursor && cw > 0 && ch > 0;
  state.activeThisFrame = true;

  bool anyInteractChanged = false;

  auto isHandleGlobal = [&](const std::string& pkgId, const std::string& hId, const std::string& name) noexcept -> bool {
    const auto* h = FindHandleEntry(pkgId, hId, name);
    return h && h->def ? h->def->global : false;
  };

  auto releaseActiveGrab = [&]() {
    if (!state.grab.active) return;
    if (auto it = state.states.find(state.grab.handleName); it != state.states.end()) {
      it->second.dragging = false;
      it->second.raw = {0.f, 0.f, 0.f};
      it->second.worldRawOffset = {0.f, 0.f, 0.f};
      EmitEvent(outEvents, state.grab.packageId, state.grab.handleId, state.grab.handleName,
                state.grab.def ? state.grab.def->global : false, InteractEventKind::Release, it->second);
    }
    state.grab.Clear();
    anyInteractChanged = true;
  };

  auto clearHover = [&]() {
    if (state.hoveredHandleName.empty()) return;
    if (auto it = state.states.find(state.hoveredHandleName); it != state.states.end()) {
      it->second.hovered = false;
      if (it->second.IsSettled()) {
        it->second.activeRoot = nullptr;
        it->second.activeBoneA = nullptr;
      }
      EmitEvent(outEvents, state.hoveredPackageId, state.hoveredHandleId, state.hoveredHandleName,
                isHandleGlobal(state.hoveredPackageId, state.hoveredHandleId, state.hoveredHandleName),
                InteractEventKind::HoverExit, it->second);
    }
    state.hoveredHandleName.clear();
    state.hoveredHandleId.clear();
    state.hoveredPackageId.clear();
    state.hoveredRootKey = nullptr;
    anyInteractChanged = true;
  };

  // ---- 3. [Interact*] Hit-Testing & Drag State Machine ----
  uint8_t wantCaptureMask = 0u;
  uint8_t dragCaptureMask = 0u;

  if (hardBlocked || state.handles.empty()) {
    releaseActiveGrab();
    clearHover();
  } else {
    // 3a. Active grab continuation
    if (state.grab.active) {
      const auto* def = state.grab.def;
      void* rootGo = state.grab.rootGo.Get();
      void* rootTr = state.grab.rootTr.Get();
      void* boneATr = state.grab.boneATr.Get();
      void* boneBTr = state.grab.boneBTr.Get();
      const auto* hEntry = FindHandleEntry(state.grab.packageId, state.grab.handleId, state.grab.handleName);
      const bool stillValid = def && hEntry && hEntry->def == def && Alive(rootGo) && Alive(boneATr) &&
                              UnityApi::ActiveInHierarchy(rootGo) &&
                              IsButtonDown(cur, def->button) &&
                              CheckHandleEnabled(*hEntry);
      if (!stillValid) {
        releaseActiveGrab();
      } else {
        auto& st = state.states[state.grab.handleName];
        Vec3 posA{}, posB{};
        float rA = def->radius, rB = def->radius, scaleA = 1.f;
        if (ComputeCapsuleWorld(*def, boneATr, boneBTr, posA, posB, rA, rB, &scaleA)) {
          st.worldAnchor = Add(posA, Scale(Sub(posB, posA), state.grab.hitT));
        }
        st.activeScale = scaleA;
        const float effMaxDist = def->maxDistance * scaleA;
        if (cur.hasRay) {
          Vec3 curHitWorld{};
          if (EiemPointerInteract::IntersectRayPlane(cur.rayOrigin, cur.rayDir,
                                                     state.grab.grabPlaneOrigin,
                                                     state.grab.grabPlaneNormal, curHitWorld)) {
            Vec3 worldRaw = Sub(curHitWorld, state.grab.grabHitWorld);
            if (effMaxDist > 1e-4f) {
              const float len = Length(worldRaw);
              if (len > effMaxDist) worldRaw = Scale(worldRaw, effMaxDist / len);
            }
            const float stepWorld = Length(Sub(curHitWorld, state.grab.lastDragWorld));
            if (stepWorld > 1e-5f) {
              st.stroke = (std::min)(1000.f, st.stroke + stepWorld);
              state.grab.lastDragWorld = curHitWorld;
            }
            st.worldRawOffset = worldRaw;
            st.raw = TransformWorldToDragSpace(worldRaw, def->dragSpace, rootTr, boneATr, cur,
                                               state.grab.grabScreenX, state.grab.grabScreenY,
                                               def->maxDistance, scaleA);
            if (stepWorld > 5e-4f || std::hypot(cur.dx, cur.dy) > 0.5) {
              EmitEvent(outEvents, state.grab.packageId, state.grab.handleId, state.grab.handleName,
                        def->global, InteractEventKind::Drag, st);
            }
            anyInteractChanged = true;
          }
        }
        if (def->capture != CaptureMode::None) {
          dragCaptureMask |= ButtonBit(def->button);
        }
      }
    }

    // 3b. Hover + Press initiation (when not currently dragging)
    if (!state.grab.active) {
      int bestHandleIdx = -1;
      int bestTargetIdx = -1;
      int bestPriority = (std::numeric_limits<int>::min)();
      float bestRayT = (std::numeric_limits<float>::max)();
      float bestSegT = 0.5f;
      Vec3 bestHitWorld{0.f, 0.f, 0.f};
      Vec3 bestAnchorWorld{0.f, 0.f, 0.f};

      if (cur.overViewport && cur.hasRay && !blockedByGameMenuUi) {
        RebuildTargetsIfNeeded();
        const uint32_t curMods = focused ? SampleModifiers() : 0u;
        for (size_t hi = 0; hi < state.handles.size(); ++hi) {
          const auto& h = state.handles[hi];
          const auto& def = *h.def;
          if (bestHandleIdx >= 0 && def.priority < bestPriority) break;  // sorted desc by priority
          if (def.requireCursor && !cur.cursorVisible) continue;
          if ((curMods & def.modifiers) != def.modifiers) continue;
          if (!CheckHandleEnabled(h)) continue;
          if (hi >= state.handleTargets.size()) continue;
          const auto& targets = state.handleTargets[hi];
          for (size_t ti = 0; ti < targets.size(); ++ti) {
            const auto& rt = targets[ti];
            // Strictly isolate UI Preview Camera hits (rt.isUI==true) from Open-World hits (rt.isUI==false)!
            if (rt.isUI != hasActiveUiModel) continue;
            void* rootGo = rt.rootGo.Get();
            void* boneATr = rt.boneATr.Get();
            if (!Alive(rootGo) || !Alive(boneATr) || !UnityApi::ActiveInHierarchy(rootGo)) continue;
            Vec3 posA{}, posB{};
            float rA = def.radius, rB = def.radius;
            if (!ComputeCapsuleWorld(def, boneATr, rt.boneBTr.Get(), posA, posB, rA, rB)) continue;
            float rayT = 0.f, segT = 0.5f;
            Vec3 hitW{};
            if (!EiemPointerInteract::RayCapsuleIntersect(cur.rayOrigin, cur.rayDir,
                                                          posA, posB, rA, rB,
                                                          rayT, segT, hitW)) {
              continue;
            }
            if (bestHandleIdx < 0 || def.priority > bestPriority || rayT < bestRayT) {
              bestHandleIdx = int(hi);
              bestTargetIdx = int(ti);
              bestPriority = def.priority;
              bestRayT = rayT;
              bestSegT = segT;
              bestHitWorld = hitW;
              bestAnchorWorld = Add(posA, Scale(Sub(posB, posA), segT));
            }
          }
        }
      }

      if (bestHandleIdx >= 0) {
        const auto& h = state.handles[size_t(bestHandleIdx)];
        const auto& def = *h.def;
        const auto& rt = state.handleTargets[size_t(bestHandleIdx)][size_t(bestTargetIdx)];
        auto& st = state.states[def.name];
        const bool isPress = IsButtonDown(cur, def.button) && !WasButtonDown(def.button);
        const bool otherRootSpringActive =
            st.activeRoot && st.activeRoot != rt.rootKey &&
            (LengthSq(st.worldOffset) > 1e-7f || LengthSq(st.worldVel) > 1e-6f ||
             LengthSq(st.value) > 1e-7f || LengthSq(st.vel) > 1e-6f);
        if (!isPress && !otherRootSpringActive) {
          st.worldAnchor = bestAnchorWorld;
          st.hitT = bestSegT;
          st.activeRoot = rt.rootKey;
          st.activeBoneA = rt.boneAKey;
        }
        state.hoveredRootKey = rt.rootKey;

        if (state.hoveredHandleName != def.name) {
          clearHover();
          st.hovered = true;
          state.hoveredPackageId = h.packageId;
          state.hoveredHandleId = def.id;
          state.hoveredHandleName = def.name;
          EmitEvent(outEvents, h.packageId, def.id, def.name, def.global, InteractEventKind::HoverEnter, st);
          anyInteractChanged = true;
        } else if (!st.hovered) {
          st.hovered = true;
          anyInteractChanged = true;
        }

        if (def.capture != CaptureMode::None) {
          wantCaptureMask |= ButtonBit(def.button);
        }

        if (isPress) {
          if (st.activeRoot && st.activeRoot != rt.rootKey) {
            st.value = {0.f, 0.f, 0.f};
            st.vel = {0.f, 0.f, 0.f};
            st.worldOffset = {0.f, 0.f, 0.f};
            st.worldVel = {0.f, 0.f, 0.f};
            st.distance = 0.f;
            st.ratio = 0.f;
            st.speed = 0.f;
            st.stroke = 0.f;
            st.activeScale = 1.f;
          }
          state.activeHandleKeys[def.name] = {h.packageId, def.id};
          state.grab.active = true;
          state.grab.packageId = h.packageId;
          state.grab.handleId = def.id;
          state.grab.handleName = def.name;
          state.grab.def = &def;
          state.grab.rootGo = rt.rootGo;
          state.grab.rootTr = rt.rootTr;
          state.grab.boneATr = rt.boneATr;
          state.grab.boneBTr = rt.boneBTr;
          state.grab.rootKey = rt.rootKey;
          state.grab.boneAKey = rt.boneAKey;
          state.grab.grabPlaneOrigin = bestHitWorld;
          state.grab.grabPlaneNormal = NormalizeVec(Scale(cur.camForward, -1.f), Scale(cur.rayDir, -1.f));
          state.grab.grabHitWorld = bestHitWorld;
          state.grab.grabAnchorWorld = bestAnchorWorld;
          state.grab.lastDragWorld = bestHitWorld;
          state.grab.grabScreenX = cur.x;
          state.grab.grabScreenY = cur.y;
          state.grab.hitT = bestSegT;

          st.dragging = true;
          st.worldAnchor = bestAnchorWorld;
          st.hitT = bestSegT;
          st.activeRoot = rt.rootKey;
          st.activeBoneA = rt.boneAKey;
          st.raw = {0.f, 0.f, 0.f};
          st.worldRawOffset = {0.f, 0.f, 0.f};
          EmitEvent(outEvents, h.packageId, def.id, def.name, def.global, InteractEventKind::Press, st);
          if (def.capture != CaptureMode::None) {
            dragCaptureMask |= ButtonBit(def.button);
          }
          anyInteractChanged = true;
        }
      } else {
        clearHover();
      }
    }
  }

  // ---- 4. 2nd-Order 3D Spring-Damper & Stroke Decay (runs even during release/hardBlocked!) ----
  bool anyNonSettled = false;
  void* foundActiveRoot = state.grab.active ? state.grab.rootKey : nullptr;
  for (auto& [name, st] : state.states) {
    const HandleEntry* hEntry = nullptr;
    if (auto akIt = state.activeHandleKeys.find(name); akIt != state.activeHandleKeys.end()) {
      hEntry = FindHandleEntry(akIt->second.first, akIt->second.second, name);
    } else if (auto hIt = state.handleByName.find(name); hIt != state.handleByName.end()) {
      hEntry = hIt->second;
    }
    if (!hEntry || !hEntry->def) continue;
    const auto& def = *hEntry->def;
    if (!st.dragging && st.IsSettled()) continue;

    const Vec3 targetSpace = st.dragging ? st.raw : Vec3{0.f, 0.f, 0.f};
    const Vec3 targetWorld = st.dragging ? st.worldRawOffset : Vec3{0.f, 0.f, 0.f};
    const float worldMaxDist = def.maxDistance * (st.activeScale > 1e-4f ? st.activeScale : 1.f);
    if (dt > 0.f) {
      EiemPointerInteract::StepSpring3D(st.value, st.vel, targetSpace, def.springStiffness, def.springDamping, dt, def.maxDistance);
      EiemPointerInteract::StepSpring3D(st.worldOffset, st.worldVel, targetWorld, def.springStiffness, def.springDamping, dt, worldMaxDist);
      if (!st.dragging && st.stroke > 0.f) {
        st.stroke = (std::max)(0.f, st.stroke - def.strokeDecay * dt);
      }
    }
    st.distance = Length(st.value);
    st.ratio = def.maxDistance > 1e-4f ? std::clamp(st.distance / def.maxDistance, 0.f, 1.f) : 0.f;
    st.speed = Length(st.vel);
    if (!st.dragging && st.IsSettled()) {
      st.value = {0.f, 0.f, 0.f};
      st.vel = {0.f, 0.f, 0.f};
      st.worldOffset = {0.f, 0.f, 0.f};
      st.worldVel = {0.f, 0.f, 0.f};
      st.distance = 0.f;
      st.ratio = 0.f;
      st.speed = 0.f;
      st.stroke = 0.f;
      st.activeScale = 1.f;
      st.activeRoot = nullptr;
      st.activeBoneA = nullptr;
      state.activeHandleKeys.erase(name);
    } else {
      anyNonSettled = true;
      if (!foundActiveRoot && st.activeRoot) foundActiveRoot = st.activeRoot;
    }
    anyInteractChanged = true;
  }
  if (!foundActiveRoot) foundActiveRoot = state.hoveredRootKey;
  state.anyInteractActive = state.grab.active || !state.hoveredHandleName.empty() || anyNonSettled;
  state.activeInteractRoot = foundActiveRoot;

  // ---- 5. Subclass Input Capture Arbitration (only hooks WndProc while actually hovering/dragging!) ----
  const bool needHook = !hardBlocked && (wantCaptureMask != 0u || dragCaptureMask != 0u);
  RuntimeStageGizmo::GameInputInterceptor::Instance().SetPointerCapture(
      gameHwnd, needHook, wantCaptureMask, dragCaptureMask);

  // ---- 6. Split Revision Bumps ONLY on actual state change ----
  const bool mouseChanged = !hadPrevMouse ||
                            std::abs(cur.u - prevMouse.u) > 1e-6 ||
                            std::abs(cur.v - prevMouse.v) > 1e-6 ||
                            std::abs(cur.dx) > 1e-6 || std::abs(cur.dy) > 1e-6 ||
                            std::abs(prevMouse.dx) > 1e-6 || std::abs(prevMouse.dy) > 1e-6 ||
                            std::abs(cur.wheel) > 1e-6 || std::abs(prevMouse.wheel) > 1e-6 ||
                            cur.lmb != prevMouse.lmb || cur.rmb != prevMouse.rmb || cur.mmb != prevMouse.mmb ||
                            cur.cursorVisible != prevMouse.cursorVisible ||
                            cur.overViewport != prevMouse.overViewport;
  const bool interactChanged = anyInteractChanged || !outEvents.empty();
  if (mouseChanged) ++state.mouseRevision;
  if (interactChanged) ++state.interactRevision;
  if (mouseChanged || interactChanged) ++state.revision;

  state.prevLmb = cur.lmb;
  state.prevRmb = cur.rmb;
  state.prevMmb = cur.mmb;
}

void OwnerReleasing(void* rootGo) noexcept {
  if (!rootGo) return;
  state.boneScanCache.erase(rootGo);
  bool changed = false;
  if (state.grab.active && state.grab.rootKey == rootGo) {
    if (auto it = state.states.find(state.grab.handleName); it != state.states.end()) {
      it->second.Reset();
    }
    state.activeHandleKeys.erase(state.grab.handleName);
    state.grab.Clear();
    HWND gameHwnd = RuntimeControls::panel.gameWindow.load(std::memory_order_relaxed);
    RuntimeStageGizmo::GameInputInterceptor::Instance().SetPointerCapture(gameHwnd, false, 0u, 0u);
    changed = true;
  }
  if (state.hoveredRootKey == rootGo) {
    if (!state.hoveredHandleName.empty()) {
      if (auto it = state.states.find(state.hoveredHandleName); it != state.states.end()) {
        it->second.hovered = false;
      }
      state.hoveredHandleName.clear();
      state.hoveredHandleId.clear();
      state.hoveredPackageId.clear();
    }
    state.hoveredRootKey = nullptr;
    changed = true;
  }
  bool anyOtherNonSettled = false;
  void* nextActiveRoot = state.grab.active ? state.grab.rootKey : nullptr;
  for (auto& [k, s] : state.states) {
    if (s.activeRoot == rootGo) {
      s.Reset();
      state.activeHandleKeys.erase(k);
      changed = true;
    } else if (!s.IsSettled()) {
      anyOtherNonSettled = true;
      if (!nextActiveRoot && s.activeRoot) nextActiveRoot = s.activeRoot;
    }
  }
  if (!nextActiveRoot) nextActiveRoot = state.hoveredRootKey;
  if (state.activeInteractRoot == rootGo) state.activeInteractRoot = nextActiveRoot;
  state.cachedOwnerRev = ~uint64_t(0);
  if (changed) {
    state.anyInteractActive = state.grab.active || !state.hoveredHandleName.empty() || anyOtherNonSettled;
    ++state.interactRevision;
    ++state.revision;
  }
}

void ClearForHide() noexcept {
  const bool hadAnything = state.activeThisFrame || state.grab.active || !state.hoveredHandleName.empty() ||
                           state.anyInteractActive || !state.handles.empty() || !state.handleTargets.empty() ||
                           state.cachedUiCamera.handle != 0;
  state.grab.Clear();
  state.hoveredHandleName.clear();
  state.hoveredHandleId.clear();
  state.hoveredPackageId.clear();
  for (auto& [k, s] : state.states) s.Reset();
  state.cachedUiCamera = {};
  state.handles.clear();
  state.handleByName.clear();
  state.handleTargets.clear();
  state.activeHandleKeys.clear();
  state.boneScanCache.clear();
  state.boneScanCache.clear();
  state.cachedControlRev = ~uint64_t(0);
  state.mouse = {};
  state.hasPrevMouse = false;
  state.prevLmb = state.prevRmb = state.prevMmb = false;
  state.activeThisFrame = false;
  state.anyInteractActive = false;
  state.rayIsUiCamera = false;
  state.activeInteractRoot = nullptr;
  state.hoveredRootKey = nullptr;
  HWND gameHwnd = RuntimeControls::panel.gameWindow.load(std::memory_order_relaxed);
  RuntimeStageGizmo::GameInputInterceptor::Instance().SetPointerCapture(gameHwnd, false, 0u, 0u);
  if (hadAnything) {
    ++state.mouseRevision;
    ++state.interactRevision;
    ++state.revision;
  }
}

void Release() noexcept {
  ClearForHide();
  state.states.clear();
  RuntimeStageGizmo::GameInputInterceptor::Instance().UninstallAll();
}

uint64_t Revision() noexcept { return state.revision; }
uint64_t MouseRevision() noexcept { return state.mouseRevision; }
uint64_t InteractRevision() noexcept { return state.interactRevision; }
bool ActiveThisFrame() noexcept { return state.activeThisFrame; }
bool AnyInteractActive() noexcept { return state.anyInteractActive; }
bool CursorVisibleAndOverViewport() noexcept {
  return state.mouse.cursorVisible && state.mouse.overViewport && state.mouse.hasRay;
}
bool IsRayForUiCamera() noexcept { return state.rayIsUiCamera; }
void* ActiveInteractRoot() noexcept { return state.activeInteractRoot; }

double ReadMouseField(MouseField field) noexcept {
  return EiemPointerInteract::ReadMouseField(state.mouse, field);
}

double ReadInteractField(const std::string& handleName, InteractField field) noexcept {
  if (auto it = state.states.find(handleName); it != state.states.end()) {
    return EiemPointerInteract::ReadInteractField(it->second, field);
  }
  return 0.0;
}

double ReadToken(const std::string& token) noexcept {
  MouseField mf{};
  if (EiemPointerInteract::ParseMouseField(token, mf)) return ReadMouseField(mf);
  std::string hName;
  InteractField inf{};
  if (EiemPointerInteract::SplitInteractToken(token, hName, inf)) return ReadInteractField(hName, inf);
  return 0.0;
}

double LookupCallback(void*, const std::string& token) noexcept {
  return ReadToken(token);
}

bool GetInteractState(const std::string& handleName, InteractState& out) noexcept {
  if (auto it = state.states.find(handleName); it != state.states.end()) {
    out = it->second;
    return true;
  }
  return false;
}

bool GetCursorRay(std::array<float, 3>& outOrigin, std::array<float, 3>& outDir,
                  std::array<float, 3>& outCamPos, bool& outCursorVisible,
                  bool& outOverViewport) noexcept {
  outCursorVisible = state.mouse.cursorVisible;
  outOverViewport = state.mouse.overViewport;
  if (!state.mouse.hasRay) return false;
  outOrigin = state.mouse.rayOrigin;
  outDir = state.mouse.rayDir;
  outCamPos = state.mouse.camPos;
  return true;
}

}  // namespace RuntimePointer
}  // namespace Entry

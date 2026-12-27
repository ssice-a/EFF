#pragma once
namespace Entry {

namespace RuntimeCharacterSurface {
double ReadGameStateQuery(EiemRendererQuery::GameStateKind kind) noexcept;
}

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
struct ScreenViewportCamera {
  void* camera = nullptr;
  int width = 0;
  int height = 0;
  std::array<float, 3> camPos{0.f, 0.f, 0.f};
  bool hasCamPos = false;
  bool isUiCamera = false;
};
#define EIEM_RUNTIME_POINTER_TYPES_DEFINED 1
#endif

using EiemPointerInteract::Add;
using EiemPointerInteract::BlockOverUi;
using EiemPointerInteract::CaptureMode;
using EiemPointerInteract::Cross;
using EiemPointerInteract::CursorMode;
using EiemPointerInteract::Dot;
using EiemPointerInteract::DragSpace;
using EiemPointerInteract::InteractButton;
using EiemPointerInteract::InteractDef;
using EiemPointerInteract::InteractEventKind;
using EiemPointerInteract::InteractField;
using EiemPointerInteract::InteractState;
using EiemPointerInteract::Length;
using EiemPointerInteract::LengthSq;
using EiemPointerInteract::ModifierMatch;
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

struct BoundHandleBone {
  size_t handleIdx = 0;
  Ref boneATr;
  Ref boneBTr;
  void* boneAKey = nullptr;
};

struct RootCacheEntry {
  Ref rootGo;
  Ref rootTr;
  Ref probeTr;
  void* rootKey = nullptr;
  std::string character;
  bool isUI = false;
  bool isNpc = false;
  float cachedRootScale = 1.f;
  float broadRadius = 4.5f;
  uint64_t syncStamp = 0;
  std::unordered_set<std::string> packages;
  bool bonesResolved = false;
  bool hasAnyPotentialHandle = false;
  bool potentialDirty = true;
  std::vector<BoundHandleBone> boundHandles;
};

struct MemoBoneXform {
  void* liveTr = nullptr;
  Vec3 pos{0.f, 0.f, 0.f};
  Vec3 scaleVec{1.f, 1.f, 1.f};
  float scaleMag = 1.f;
  std::array<float, 4> rot{0.f, 0.f, 0.f, 1.f};
  bool hasRot = false;
  bool valid = false;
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
  bool usesVirtualCursor = false;
  double virtualScreenX = 0.0;
  double virtualScreenY = 0.0;
  double accumRawDragPx = 0.0;
  bool loggedFirstDrag = false;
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
    usesVirtualCursor = false;
    virtualScreenX = 0.0;
    virtualScreenY = 0.0;
    accumRawDragPx = 0.0;
    loggedFirstDrag = false;
    hitT = 0.5f;
  }
};

struct BoneScanEntry {
  std::string fullLower;
  std::string leafLower;
  void* tr = nullptr;
};

struct BoneScanQueueItem {
  void* tr = nullptr;
  std::string prefix;
};

struct PkgVarsSlot {
  const std::string* pkg = nullptr;
  const EiemVariables* vars = nullptr;
};

struct RuntimeState {
  MouseState mouse{};
  bool hasPrevMouse = false;
  std::array<bool, 256> curVkDown{};
  std::array<bool, 256> prevVkDown{};
  bool hasPrevVk = false;
  bool activeThisFrame = false;
  bool anyInteractActive = false;
  bool anyHandleAllowsHiddenCursor = false;
  bool anyHandleAllowsStory = false;
  bool anyHandleUsesOverUi = false;
  bool anyNonGlobalHandle = false;
  bool rayIsUiCamera = false;
  void* activeInteractRoot = nullptr;
  void* hoveredRootKey = nullptr;
  Ref cachedUiCamera;
  int allCamerasMissFrame = -1000;
  uint64_t allCamerasMissOwnerRev = ~uint64_t(0);
  uint64_t allCamerasMissSceneRev = ~uint64_t(0);
  size_t allCamerasMissUiCount = 0;
  uint64_t allCamerasMissUiSig = 0;
  void* allCamerasMissMainCam = nullptr;
  bool prevSoftwareCursor = false;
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
  uint64_t rootSyncStamp = 0;

  std::vector<HandleEntry> handles;
  std::vector<uint32_t> watchedVks;
  std::unordered_map<void*, RootCacheEntry> rootCache;
  std::vector<RootCacheEntry*> activeWorldRoots;
  std::vector<RootCacheEntry*> activeUiRoots;
  std::unordered_map<std::string, InteractState> states;
  std::unordered_map<std::string, const HandleEntry*> handleByName;
  std::unordered_map<std::string, std::pair<std::string, std::string>> activeHandleKeys;

  // Reusable per-frame scratch buffers (zero heap allocation in steady state!)
  std::vector<void*> uiRootsScratch;
  std::vector<size_t> preEligibleScratch;
  std::vector<uint8_t> eligibleFlagScratch;
  std::vector<MemoBoneXform> boneMemoScratch;
  std::vector<BoneScanEntry> boneScanScratch;
  std::vector<BoneScanQueueItem> boneScanQueueScratch;
  std::vector<PkgVarsSlot> pkgVarsScratch;

  std::string hoveredPackageId;
  std::string hoveredHandleId;
  std::string hoveredHandleName;
  ActiveGrab grab;
} state;

inline int QueryUnityCursorLockState() noexcept {
  static bool resolved = false;
  static int (*getLockStateIcall)() = nullptr;
  if (!resolved) {
    resolved = true;
    getLockStateIcall = UnityApi::ResolveIcall<int (*)()>(
        "UnityEngine.Cursor::get_lockState()",
        "UnityEngine.Cursor::get_lockState");
  }
  if (!getLockStateIcall) return -1;
  try { return getLockStateIcall(); } catch (...) { return -1; }
}

inline int QueryUnityCursorVisible() noexcept {
  static bool resolved = false;
  static unsigned char (*getVisibleIcall)() = nullptr;
  if (!resolved) {
    resolved = true;
    getVisibleIcall = UnityApi::ResolveIcall<unsigned char (*)()>(
        "UnityEngine.Cursor::get_visible()",
        "UnityEngine.Cursor::get_visible");
  }
  if (!getVisibleIcall) return -1;
  try { return getVisibleIcall() != 0 ? 1 : 0; } catch (...) { return -1; }
}

inline bool PollVkDown(uint32_t vk, bool swappedMouse) noexcept {
  if (vk == 0u || vk >= 256u) return false;
  int queryVk = int(vk);
  if (swappedMouse) {
    if (queryVk == VK_LBUTTON) queryVk = VK_RBUTTON;
    else if (queryVk == VK_RBUTTON) queryVk = VK_LBUTTON;
  }
  return (GetAsyncKeyState(queryVk) & 0x8000) != 0;
}

inline bool IsVkDown(uint32_t vk) noexcept {
  return vk > 0u && vk < 256u && state.curVkDown[vk];
}

inline bool WasVkDown(uint32_t vk) noexcept {
  if (vk == 0u || vk >= 256u) return false;
  return state.hasPrevVk ? state.prevVkDown[vk] : state.curVkDown[vk];
}

inline int PopCount4(uint32_t m) noexcept {
  int n = 0;
  if (m & EiemPointerInteract::kModAlt) ++n;
  if (m & EiemPointerInteract::kModCtrl) ++n;
  if (m & EiemPointerInteract::kModShift) ++n;
  if (m & EiemPointerInteract::kModWin) ++n;
  return n;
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

inline void CollectHierarchyBones(void* rootTr, std::vector<BoneScanEntry>& out,
                                  std::vector<BoneScanQueueItem>& queue) noexcept {
  out.clear();
  queue.clear();
  if (!Alive(rootTr)) return;
  static bool icallsResolved = false;
  static int (*childCountIcall)(void*) = nullptr;
  static void* (*getChildIcall)(void*, int) = nullptr;
  if (!icallsResolved) {
    icallsResolved = true;
    if (il2cpp_resolve_icall) {
      childCountIcall = reinterpret_cast<int (*)(void*)>(
          il2cpp_resolve_icall("UnityEngine.Transform::get_childCount()"));
      getChildIcall = reinterpret_cast<void* (*)(void*, int)>(
          il2cpp_resolve_icall("UnityEngine.Transform::GetChild(System.Int32)"));
    }
  }
  if (!childCountIcall && !UnityApi::trChildCount) return;
  if (!getChildIcall && !UnityApi::trGetChild) return;

  constexpr size_t kMaxBones = 2048;
  if (queue.capacity() < 256) queue.reserve(256);
  if (out.capacity() < 256) out.reserve(256);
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
      const int cc = childCountIcall ? childCountIcall(cur)
                                     : UnityApi::Scalar<int>(UnityApi::trChildCount, cur);
      const int lim = (std::min)(cc, 128);
      for (int i = 0; i < lim; ++i) {
        void* ch = nullptr;
        if (getChildIcall) {
          ch = getChildIcall(cur, i);
        } else {
          int idx = i;
          void* args[] = {&idx};
          ch = UnityApi::Call(UnityApi::trGetChild, cur, args);
        }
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

inline const MemoBoneXform* ReadMemoizedBone(void* boneTr, bool needRot,
                                             std::vector<MemoBoneXform>& memo) noexcept {
  void* live = ResolveLiveTransform(boneTr);
  if (!live) return nullptr;
  for (auto& e : memo) {
    if (e.liveTr == live) {
      if (!e.valid) return nullptr;
      if (needRot && !e.hasRot) {
        e.hasRot = ReadWorldRot(live, e.rot);
      }
      return &e;
    }
  }
  MemoBoneXform entry{};
  entry.liveTr = live;
  if (ReadWorldPos(live, entry.pos)) {
    ReadLossyScaleVec(live, entry.scaleVec, entry.scaleMag);
    if (needRot) entry.hasRot = ReadWorldRot(live, entry.rot);
    entry.valid = true;
  }
  memo.push_back(entry);
  return memo.back().valid ? &memo.back() : nullptr;
}

inline bool ComputeCapsuleWorldMemo(const InteractDef& def, void* boneATr, void* boneBTr,
                                    std::vector<MemoBoneXform>& memo,
                                    Vec3& outA, Vec3& outB, float& outRa, float& outRb,
                                    float* outScaleA = nullptr) noexcept {
  const bool needRotA = LengthSq(def.offsetA) > 1e-10f;
  const auto* mA = ReadMemoizedBone(boneATr, needRotA, memo);
  if (!mA) return false;
  Vec3 posA = mA->pos;
  if (outScaleA) *outScaleA = mA->scaleMag;
  if (needRotA && mA->hasRot) {
    const Vec3 scaledOffA{def.offsetA[0] * mA->scaleVec[0], def.offsetA[1] * mA->scaleVec[1], def.offsetA[2] * mA->scaleVec[2]};
    posA = Add(posA, EiemMath3D::QuatRotate(mA->rot, scaledOffA));
  }
  outA = posA;
  outRa = def.radius * mA->scaleMag;
  if (boneBTr) {
    const bool needRotB = LengthSq(def.offsetB) > 1e-10f;
    if (const auto* mB = ReadMemoizedBone(boneBTr, needRotB, memo)) {
      Vec3 posB = mB->pos;
      if (needRotB && mB->hasRot) {
        const Vec3 scaledOffB{def.offsetB[0] * mB->scaleVec[0], def.offsetB[1] * mB->scaleVec[1], def.offsetB[2] * mB->scaleVec[2]};
        posB = Add(posB, EiemMath3D::QuatRotate(mB->rot, scaledOffB));
      }
      outB = posB;
      outRb = def.radiusB * mB->scaleMag;
      return true;
    }
  }
  outB = posA;
  outRb = outRa;
  return true;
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

inline void* ResolveActiveCamera(const std::vector<void*>& uiRoots, bool& outCamIsUi,
                                 bool allowMissCache = true) noexcept {
  outCamIsUi = false;
  void* mainCam = nullptr;
  if (RuntimeStageGizmo::api.getMainCamera) {
    try { mainCam = UnityApi::Call(RuntimeStageGizmo::api.getMainCamera, nullptr); } catch (...) {}
  }
  if (!Alive(mainCam) || !IsBehaviourActiveAndEnabled(mainCam) || !CameraRendersToScreen(mainCam)) mainCam = nullptr;

  uint64_t uiSig = uint64_t(uiRoots.size()) * 0x9E3779B97F4A7C15ULL;
  for (void* r : uiRoots) uiSig ^= (reinterpret_cast<uintptr_t>(r) * 0xBF58476D1CE4E5B9ULL);

  if (uiRoots.empty()) {
    if (mainCam || !RuntimeStageGizmo::api.getAllCameras) return mainCam;
    const int curFrame = RuntimeShapes::lastFrame;
    const uint64_t curOwnerRev = FullResourceReload::ownerRevision;
    const uint64_t curSceneRev = RuntimeStage::SceneTransitionRevision();
    const bool missValid =
        allowMissCache &&
        state.allCamerasMissOwnerRev == curOwnerRev &&
        state.allCamerasMissSceneRev == curSceneRev &&
        state.allCamerasMissUiCount == 0 &&
        state.allCamerasMissUiSig == 0 &&
        state.allCamerasMissMainCam == nullptr &&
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
      state.allCamerasMissUiSig = 0;
      state.allCamerasMissMainCam = nullptr;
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
    auto ptInView = [&](const std::array<float, 3>& pt) noexcept -> bool {
      std::array<float, 3> sp{};
      return RuntimeStageGizmo::TryWorldToScreen(cam, pt, sp) &&
             sp[2] > 0.05f && sp[2] < 30.f &&
             sp[0] >= -float(pw) * 0.25f && sp[0] <= float(pw) * 1.25f &&
             sp[1] >= -float(ph) * 0.25f && sp[1] <= float(ph) * 1.25f;
    };
    for (void* root : uiRoots) {
      if (!Alive(root) || !UnityApi::ActiveInHierarchy(root)) continue;
      void* tr = GetGoTransform(root);
      Vec3 wp{};
      if (!ReadWorldPos(tr, wp)) continue;
      // Probe torso height (+1.0m) for characters AND root origin for close-up weapons/items/small UI previews.
      if (ptInView({wp[0], wp[1] + 1.0f, wp[2]}) || ptInView({wp[0], wp[1], wp[2]})) {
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
        allowMissCache &&
        state.allCamerasMissOwnerRev == curOwnerRev &&
        state.allCamerasMissSceneRev == curSceneRev &&
        state.allCamerasMissUiCount == curUiCount &&
        state.allCamerasMissUiSig == uiSig &&
        state.allCamerasMissMainCam == mainCam &&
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
      state.allCamerasMissUiSig = uiSig;
      state.allCamerasMissMainCam = mainCam;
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
  state.watchedVks.clear();
  state.handleByName.clear();
  state.activeHandleKeys.clear();
  state.activeWorldRoots.clear();
  state.activeUiRoots.clear();
  for (auto& [k, rc] : state.rootCache) {
    rc.bonesResolved = false;
    rc.hasAnyPotentialHandle = false;
    rc.potentialDirty = true;
    rc.boundHandles.clear();
  }
  state.anyHandleAllowsHiddenCursor = false;
  state.anyHandleAllowsStory = false;
  state.anyHandleUsesOverUi = false;
  state.anyNonGlobalHandle = false;
  state.cachedOwnerRev = ~uint64_t(0);  // force root potential re-evaluation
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
  std::array<bool, 256> seenVk{};
  for (const auto& h : state.handles) {
    liveNames.insert(h.def->name);
    if (h.def->AllowsHiddenCursor()) state.anyHandleAllowsHiddenCursor = true;
    if ((h.def->allowScenes & EiemPointerInteract::kSceneStory) != 0u) state.anyHandleAllowsStory = true;
    if (h.def->usesOverUi) state.anyHandleUsesOverUi = true;
    if (!h.def->global) state.anyNonGlobalHandle = true;
    const uint32_t vk = h.def->triggerVk;
    if (vk > 0u && vk < 256u && !seenVk[vk]) {
      seenVk[vk] = true;
      state.watchedVks.push_back(vk);
    }
    state.handleByName.emplace(h.def->name, &h);  // first (highest priority) wins
    state.states.try_emplace(h.def->name);
  }
  for (auto it = state.states.begin(); it != state.states.end();) {
    if (!liveNames.count(it->first)) it = state.states.erase(it);
    else ++it;
  }
}

inline bool SameCharacterCode(const std::string& a, const std::string& b) noexcept {
  if (a.empty() || b.empty()) return false;
  const auto sa = EiemStringUtil::ShortCharacterCode(EiemStringUtil::LowerAscii(a));
  const auto sb = EiemStringUtil::ShortCharacterCode(EiemStringUtil::LowerAscii(b));
  return !sa.empty() && sa == sb;
}

inline bool HandlePotentiallyMatchesRoot(const HandleEntry& h, const RootCacheEntry& root) noexcept {
  const auto& def = *h.def;
  if (!def.global) {
    const bool ownsPkg = root.packages.count(h.packageId) > 0;
    const bool fallbackCharMod = !h.packageHasParts && !h.packageCharacter.empty() &&
                                 SameCharacterCode(root.character, h.packageCharacter);
    if (!ownsPkg && !fallbackCharMod) return false;
  }
  return def.MatchesCharacter(root.character);
}

// Lazily scans a single root's bone hierarchy ONCE, binds ONLY matched handle bones (typically
// 1-8 weak refs instead of 1,000+ transforms), chooses a moving torso/pelvis broad-phase probe
// bone, and computes an accurate broad-phase bounding sphere radius.
inline void ResolveRootBones(RootCacheEntry& root) noexcept {
  root.boundHandles.clear();
  root.bonesResolved = true;
  void* rootTr = root.rootTr.Get();
  if (!Alive(rootTr)) {
    root.hasAnyPotentialHandle = false;
    return;
  }

  CollectHierarchyBones(rootTr, state.boneScanScratch, state.boneScanQueueScratch);
  const auto& bones = state.boneScanScratch;

  void* preferredProbe = nullptr;
  void* fallbackSpineProbe = nullptr;
  for (const auto& be : bones) {
    if (!preferredProbe &&
        (be.leafLower == "bip001_pelvis" || be.leafLower == "pelvis" || be.leafLower == "hips" ||
         be.leafLower == "bip001 pelvis" || be.leafLower == "mixamorig:hips")) {
      preferredProbe = be.tr;
    } else if (!fallbackSpineProbe &&
               (be.leafLower == "bip001_spine1" || be.leafLower == "bip001_spine" ||
                be.leafLower == "spine" || be.leafLower == "spine1")) {
      fallbackSpineProbe = be.tr;
    }
    if (preferredProbe) break;
  }
  if (!preferredProbe) preferredProbe = fallbackSpineProbe;

  void* firstMatchedBone = nullptr;
  for (size_t hi = 0; hi < state.handles.size(); ++hi) {
    const auto& h = state.handles[hi];
    if (!HandlePotentiallyMatchesRoot(h, root)) continue;
    const auto& def = *h.def;
    void* boneA = nullptr;
    void* boneB = nullptr;
    for (const auto& be : bones) {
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
    if (!firstMatchedBone) firstMatchedBone = boneA;
    BoundHandleBone bh;
    bh.handleIdx = hi;
    bh.boneATr = Ref::Make(boneA, true);
    if (boneB) bh.boneBTr = Ref::Make(boneB, true);
    bh.boneAKey = boneA;
    root.boundHandles.push_back(std::move(bh));
  }

  state.boneScanScratch.clear();
  state.boneScanQueueScratch.clear();

  if (root.boundHandles.empty()) {
    root.hasAnyPotentialHandle = false;
    return;
  }

  void* chosenProbe = preferredProbe ? preferredProbe : (firstMatchedBone ? firstMatchedBone : rootTr);
  root.probeTr = Ref::Make(chosenProbe, true);

  Vec3 probePos{};
  float maxExtent = 1.0f;
  if (ReadWorldPos(ResolveLiveTransform(chosenProbe), probePos)) {
    for (const auto& bh : root.boundHandles) {
      const auto& def = *state.handles[bh.handleIdx].def;
      Vec3 pA{};
      if (ReadWorldPos(ResolveLiveTransform(bh.boneATr.Get()), pA)) {
        const float dA = Length(Sub(pA, probePos)) +
                         (Length(def.offsetA) + def.radius) * root.cachedRootScale;
        if (dA > maxExtent) maxExtent = dA;
      }
      if (void* bB = bh.boneBTr.Get(); Alive(bB)) {
        Vec3 pB{};
        if (ReadWorldPos(ResolveLiveTransform(bB), pB)) {
          const float dB = Length(Sub(pB, probePos)) +
                           (Length(def.offsetB) + def.radiusB) * root.cachedRootScale;
          if (dB > maxExtent) maxExtent = dB;
        }
      }
    }
  }
  // Add generous motion margin so limbs/hair moving away from pelvis never suffer false broad-phase culls.
  root.broadRadius = std::clamp(maxExtent + 1.8f * (std::max)(1.f, root.cachedRootScale), 2.5f, 12.0f);
}

// Purely event-driven, incremental root registry sync:
// - NEVER wipes already-resolved roots on ownerRev/spawnRev/worldNpcRev/boundRev bumps!
// - NEVER scans bone hierarchies upfront (defers per-root scan lazily in Frame() with a frame budget).
inline void SyncRootsIfNeeded() noexcept {
  if (state.handles.empty()) {
    state.activeWorldRoots.clear();
    state.activeUiRoots.clear();
    return;
  }
  const uint64_t ownerRev = FullResourceReload::ownerRevision;
  const uint64_t spawnRev = RuntimeStage::spawnRevision;
  const uint64_t worldNpcRev = RuntimeStage::worldNpcRevision;
  const uint64_t npcOverlayRev = RuntimeStage::npcOverlayRevision;
  const uint64_t boundRev = RuntimeShapes::boundRevision.load(std::memory_order_acquire);
  const uint64_t sceneRev = RuntimeStage::SceneTransitionRevision();
  if (state.cachedOwnerRev == ownerRev &&
      state.cachedSpawnRev == spawnRev &&
      state.cachedWorldNpcRev == worldNpcRev &&
      state.cachedNpcOverlayRev == npcOverlayRev &&
      state.cachedBoundRev == boundRev &&
      state.cachedSceneRev == sceneRev) {
    return;
  }
  const bool boundChanged = (state.cachedBoundRev != boundRev) || (state.cachedOwnerRev != ownerRev) ||
                            (state.cachedSceneRev != sceneRev);
  state.cachedOwnerRev = ownerRev;
  state.cachedSpawnRev = spawnRev;
  state.cachedWorldNpcRev = worldNpcRev;
  state.cachedNpcOverlayRev = npcOverlayRev;
  state.cachedBoundRev = boundRev;
  state.cachedSceneRev = sceneRev;

  const uint64_t stamp = ++state.rootSyncStamp;
  bool anyNewRoot = false;

  auto touchRoot = [&](void* go, const std::string& charCode, bool isUI, bool isNpcSource) {
    if (!Alive(go)) return;
    const std::string lowerChar = EiemStringUtil::LowerAscii(charCode);
    auto it = state.rootCache.find(go);
    if (it != state.rootCache.end() && it->second.rootGo.Get() == go && Alive(it->second.rootTr.Get())) {
      auto& existing = it->second;
      existing.syncStamp = stamp;
      if (isUI) existing.isUI = true;
      if (!isNpcSource) existing.isNpc = false;
      if (!lowerChar.empty() &&
          (existing.character.empty() || !SameCharacterCode(existing.character, lowerChar))) {
        existing.character = lowerChar;
        existing.bonesResolved = false;
        existing.potentialDirty = true;
        existing.boundHandles.clear();
      }
      return;
    }
    void* tr = GetGoTransform(go);
    if (!Alive(tr)) return;
    RootCacheEntry entry;
    entry.rootGo = Ref::Make(go, true);
    entry.rootTr = Ref::Make(tr, true);
    entry.probeTr = entry.rootTr;
    entry.rootKey = go;
    entry.character = lowerChar;
    entry.isUI = isUI;
    entry.isNpc = isNpcSource;
    entry.syncStamp = stamp;
    Vec3 sVec{1.f, 1.f, 1.f};
    float sMag = 1.f;
    ReadLossyScaleVec(tr, sVec, sMag);
    entry.cachedRootScale = std::clamp(sMag, 0.25f, 10.f);
    entry.broadRadius = 4.5f * (std::max)(1.f, entry.cachedRootScale);
    entry.potentialDirty = true;
    state.rootCache.insert_or_assign(go, std::move(entry));
    anyNewRoot = true;
  };

  for (const auto& [k, ui] : FullResourceReload::liveUIModels) {
    void* root = ui.root.Get();
    if (!Alive(root)) continue;
    const std::string ch = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(ui.path));
    touchRoot(root, ch, true, false);
  }
  struct SlotCollectCtx {
    decltype(touchRoot)* fn;
  } slotCtx{&touchRoot};
  RuntimeStage::ForEachActiveSlotRoot(
      [](void* ctx, void* root, const char* code) {
        auto* c = static_cast<SlotCollectCtx*>(ctx);
        (*c->fn)(root, code ? std::string(code) : std::string{}, false, false);
      },
      &slotCtx);
  for (const auto& [k, part] : FullResourceReload::liveParts) {
    void* root = part.root.Get();
    if (!Alive(root)) continue;
    const std::string ch = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(part.path));
    touchRoot(root, ch, false, false);
  }
  for (const auto& [k, cl] : FullResourceReload::liveControlledClones) {
    void* root = cl.root.Get();
    if (!Alive(root)) continue;
    const std::string ch = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(cl.path));
    touchRoot(root, ch, false, false);
  }
  for (const auto& [k, mt] : FullResourceReload::liveMaterialClones) {
    void* root = mt.root.Get();
    if (!Alive(root)) continue;
    const std::string ch = EiemCharacterMods::Character(FullResourceReload::NormalizeAssetPath(mt.path));
    touchRoot(root, ch, false, false);
  }
  for (const auto& [k, npc] : RuntimeStage::liveWorldNpcRoots) {
    void* root = npc.root.Get();
    if (!Alive(root)) continue;
    touchRoot(root, !npc.shortCode.empty() ? npc.shortCode : npc.stem, false, true);
  }

  // Prune roots that are no longer live in any registry (prevents unbounded growth in huge worlds).
  for (auto it = state.rootCache.begin(); it != state.rootCache.end();) {
    if (it->second.syncStamp != stamp || !Alive(it->second.rootGo.Get())) {
      it = state.rootCache.erase(it);
    } else {
      ++it;
    }
  }

  // Only walk RuntimeShapes::bound when at least one scope=mod handle exists AND bindings changed.
  if (state.anyNonGlobalHandle && (boundChanged || anyNewRoot) && !state.rootCache.empty() && UnityApi::trGetParentIcall) {
    std::unordered_map<void*, RootCacheEntry*> rootByTr;
    rootByTr.reserve(state.rootCache.size());
    for (auto& [go, rc] : state.rootCache) {
      if (void* rtr = rc.rootTr.Get(); Alive(rtr)) rootByTr.emplace(rtr, &rc);
    }
    std::unordered_map<RootCacheEntry*, std::unordered_set<std::string>> freshPkgs;
    for (const auto& [renderer, binding] : RuntimeShapes::bound) {
      if (!Alive(renderer)) continue;
      const auto* spec = RuntimeControls::FindPartSpec(binding.marker);
      if (!spec || spec->package.empty()) continue;
      void* tr = GetCompTransform(renderer);
      for (int depth = 0; depth < 24 && Alive(tr); ++depth) {
        if (auto it = rootByTr.find(tr); it != rootByTr.end()) {
          freshPkgs[it->second].insert(spec->package);
          break;
        }
        tr = UnityApi::trGetParentIcall(tr);
      }
    }
    for (auto& [go, rc] : state.rootCache) {
      auto fpIt = freshPkgs.find(&rc);
      if (fpIt != freshPkgs.end()) {
        if (rc.packages != fpIt->second) {
          rc.packages = std::move(fpIt->second);
          rc.bonesResolved = false;
          rc.potentialDirty = true;
          rc.boundHandles.clear();
        }
      } else if (!rc.packages.empty()) {
        rc.packages.clear();
        rc.bonesResolved = false;
        rc.potentialDirty = true;
        rc.boundHandles.clear();
      }
    }
  }

  state.activeWorldRoots.clear();
  state.activeUiRoots.clear();
  for (auto& [go, rc] : state.rootCache) {
    if (rc.potentialDirty) {
      rc.potentialDirty = false;
      bool anyMatch = false;
      for (const auto& h : state.handles) {
        if (HandlePotentiallyMatchesRoot(h, rc)) {
          anyMatch = true;
          break;
        }
      }
      rc.hasAnyPotentialHandle = anyMatch;
      if (!anyMatch) {
        rc.boundHandles.clear();
        rc.bonesResolved = true;
      }
    }
    if (!rc.hasAnyPotentialHandle) continue;
    if (boundChanged && rc.boundHandles.empty()) rc.bonesResolved = false;
    if (rc.isUI) state.activeUiRoots.push_back(&rc);
    else state.activeWorldRoots.push_back(&rc);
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

inline const EiemVariables* LookupPkgVarsFrame(const std::string& packageId) noexcept {
  for (const auto& slot : state.pkgVarsScratch) {
    if (slot.pkg && *slot.pkg == packageId) return slot.vars;
  }
  const EiemVariables* vars = &RuntimeControls::EffectiveValues(packageId);
  state.pkgVarsScratch.push_back({&packageId, vars});
  return vars;
}

inline bool CheckHandleEnabled(const HandleEntry& h, const MouseState& cur,
                               bool inUi, bool inStory) noexcept {
  const auto* def = h.def;
  if (!def) return false;
  if (!def->enabled && !def->when) return true;
  try {
    const EiemVariables* vars = def->condUsesVars ? LookupPkgVarsFrame(h.packageId) : nullptr;
    auto lookup = [&](const EiemExpression& node) -> double {
      const auto& name = node.variable;
      if (!name.empty() && name[0] == '$') {
        if (vars) {
          if (auto it = vars->find(name); it != vars->end()) return it->second;
        }
        return 0.0;
      }
      MouseField mf{};
      if (EiemPointerInteract::ParseMouseField(name, mf)) {
        return EiemPointerInteract::ReadMouseField(cur, mf);
      }
      if (name.rfind("game.", 0) == 0) {
        if (name == "game.in_ui") return inUi ? 1.0 : 0.0;
        if (name == "game.in_cutscene") return inStory ? 1.0 : 0.0;
        if (name == "game.in_world") return (!inUi && !inStory) ? 1.0 : 0.0;
        if (name == "game.in_combat") return RuntimeCharacterSurface::ReadGameStateQuery(EiemRendererQuery::GameStateKind::InCombat);
        if (name == "game.in_boss_fight") return RuntimeCharacterSurface::ReadGameStateQuery(EiemRendererQuery::GameStateKind::InBossFight);
        if (name == "game.weather.raining") return RuntimeCharacterSurface::ReadGameStateQuery(EiemRendererQuery::GameStateKind::WeatherRaining);
        if (name == "game.weather.rain_intensity") return RuntimeCharacterSurface::ReadGameStateQuery(EiemRendererQuery::GameStateKind::WeatherRainIntensity);
        if (name == "game.weather.snowing") return RuntimeCharacterSurface::ReadGameStateQuery(EiemRendererQuery::GameStateKind::WeatherSnowing);
        if (name == "game.weather.snow_intensity") return RuntimeCharacterSurface::ReadGameStateQuery(EiemRendererQuery::GameStateKind::WeatherSnowIntensity);
        return 0.0;
      }
      std::string hName;
      InteractField inf{};
      if (EiemPointerInteract::SplitInteractToken(name, hName, inf)) {
        if (auto it = state.states.find(hName); it != state.states.end()) {
          return EiemPointerInteract::ReadInteractField(it->second, inf);
        }
      }
      return 0.0;
    };
    if (def->enabled && def->enabled->EvaluateWith(lookup) == 0.0) return false;
    if (def->when && def->when->EvaluateWith(lookup) == 0.0) return false;
    return true;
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
                                      const MouseState& m, double curSx, double curSy,
                                      double grabSx, double grabSy,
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
      Vec3 d{float(curSx - grabSx) * invW, float(curSy - grabSy) * invH, 0.f};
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
    {
      (void)hadCapture;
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
      state.allCamerasMissFrame = -1000;
      state.allCamerasMissUiSig = 0;
      state.allCamerasMissMainCam = nullptr;
      state.prevSoftwareCursor = false;
      state.rootCache.clear();
      state.activeWorldRoots.clear();
      state.activeUiRoots.clear();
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
  bool win32CursorVisible = false;
  int unityLockState = -1;
  int unityCursorVisible = -1;
  bool overViewport = false;
  bool crosshairActive = false;
  bool cursorLocked = false;
  bool useCenterRay = false;
  int cw = 0, ch = 0;
  POINT clientPt{0, 0};
  if (focused) {
    gotCursor = GetCursorPos(&screenPt) != 0;
    CURSORINFO ci{};
    ci.cbSize = sizeof(CURSORINFO);
    if (GetCursorInfo(&ci)) {
      win32CursorVisible = (ci.flags & CURSOR_SHOWING) != 0;
    }
    unityLockState = QueryUnityCursorLockState();
    unityCursorVisible = QueryUnityCursorVisible();
    if (gameHwnd && IsWindow(gameHwnd)) {
      RECT cr{};
      if (GetClientRect(gameHwnd, &cr)) {
        cw = cr.right - cr.left;
        ch = cr.bottom - cr.top;
      }
      if (cw > 0 && ch > 0) {
        cur.viewportW = cw;
        cur.viewportH = ch;
        HWND panelHwnd = RuntimeControls::panel.window.load(std::memory_order_relaxed);
        bool panelForegroundOrCaptured = false;
        bool blockedByOverlay = false;
        if (panelHwnd && IsWindowVisible(panelHwnd)) {
          if (GetCapture() == panelHwnd || GetForegroundWindow() == panelHwnd) {
            panelForegroundOrCaptured = true;
            blockedByOverlay = true;
          } else if (gotCursor) {
            RECT pr{};
            if (GetWindowRect(panelHwnd, &pr) && PtInRect(&pr, screenPt)) blockedByOverlay = true;
          }
        }
        bool cursorInClientRect = false;
        if (gotCursor) {
          clientPt = screenPt;
          if (ScreenToClient(gameHwnd, &clientPt)) {
            cur.x = double(clientPt.x);
            cur.y = double(clientPt.y);
            cur.u = std::clamp(cur.x / double(cw), 0.0, 1.0);
            cur.v = std::clamp(cur.y / double(ch), 0.0, 1.0);
            cursorInClientRect = clientPt.x >= 0 && clientPt.y >= 0 && clientPt.x < cw && clientPt.y < ch;
            if (state.hasPrevMouse && prevMouse.focused) {
              cur.dx = cur.x - prevMouse.x;
              cur.dy = cur.y - prevMouse.y;
            }
          } else {
            gotCursor = false;
          }
        }
        bool windowHitGame = false;
        const bool fastLocked = (unityLockState >= 0) ? (unityLockState == 1) : !win32CursorVisible;
        if (!fastLocked && cursorInClientRect && !blockedByOverlay) {
          HWND hitWin = WindowFromPoint(screenPt);
          if (hitWin) {
            HWND hitRoot = GetAncestor(hitWin, GA_ROOT);
            HWND gizmoHwnd = RuntimeStageGizmo::overlay.hwnd;
            windowHitGame = (hitRoot == gameHwnd || (gizmoHwnd && hitRoot == gizmoHwnd));
          } else {
            windowHitGame = true;
          }
        }
        const bool inUiPreviewForCursor =
            !fastLocked && !win32CursorVisible &&
            !RuntimeControls::panel.modsHidden && !RuntimeControls::panel.stopping &&
            !FullResourceReload::liveUIModels.empty() && RuntimeStage::HasActiveUIModel();
        const auto cursorClass = EiemPointerInteract::ClassifyPointerCursor(
            win32CursorVisible, unityLockState, unityCursorVisible,
            gotCursor, cursorInClientRect, windowHitGame,
            panelForegroundOrCaptured, inUiPreviewForCursor,
            cur.x, cur.y, cur.dx, cur.dy, cw, ch, state.prevSoftwareCursor);
        cursorLocked = cursorClass.cursorLocked;
        cur.cursorVisible = cursorClass.cursorVisible;
        state.prevSoftwareCursor = !cursorLocked && !win32CursorVisible && cur.cursorVisible;
        overViewport = cursorClass.overViewport;
        crosshairActive = cursorClass.crosshairActive;
        useCenterRay = cursorClass.useCenterRay;
        if (useCenterRay && !gotCursor) {
          cur.x = double(cw) * 0.5;
          cur.y = double(ch) * 0.5;
          cur.u = 0.5;
          cur.v = 0.5;
        }
      }
    }
  } else {
    state.prevSoftwareCursor = false;
  }
  cur.overViewport = overViewport;

  state.curVkDown.fill(false);
  if (focused) {
    static int swappedSampleFrame = -1000;
    static bool swappedCached = false;
    if (frame < swappedSampleFrame || frame - swappedSampleFrame >= 120) {
      swappedCached = GetSystemMetrics(SM_SWAPBUTTON) != 0;
      swappedSampleFrame = frame;
    }
    cur.lmb = PollVkDown(VK_LBUTTON, swappedCached);
    cur.rmb = PollVkDown(VK_RBUTTON, swappedCached);
    cur.mmb = PollVkDown(VK_MBUTTON, swappedCached);
    cur.xmb1 = PollVkDown(VK_XBUTTON1, swappedCached);
    cur.xmb2 = PollVkDown(VK_XBUTTON2, swappedCached);
    state.curVkDown[VK_LBUTTON] = cur.lmb;
    state.curVkDown[VK_RBUTTON] = cur.rmb;
    state.curVkDown[VK_MBUTTON] = cur.mmb;
    state.curVkDown[VK_XBUTTON1] = cur.xmb1;
    state.curVkDown[VK_XBUTTON2] = cur.xmb2;
    for (uint32_t vk : state.watchedVks) {
      if (!EiemPointerInteract::IsMouseVk(vk) && vk > 0u && vk < 256u) {
        state.curVkDown[vk] = PollVkDown(vk, swappedCached);
      }
    }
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

  // ---- 2. Pre-Raycast Early-Out + Active Camera & 3D Ray ----
  const bool inLiveStory = RuntimeControls::storyOwnsAnimation;
  const bool hardBlocked = !focused ||
                           RuntimeControls::panel.modsHidden ||
                           RuntimeControls::panel.stopping ||
                           RuntimeControls::SuspendForVideoCg() ||
                           RuntimeStage::IsInLoadingOrTransition() ||
                           RuntimeControls::panel.editingText.load(std::memory_order_relaxed) ||
                           RuntimeStageGizmo::IsDragging() ||
                           RuntimeStageGizmo::IsHovering();

  const uint32_t curMods = focused ? SampleModifiers() : 0u;
  const bool fastInUi = (!hardBlocked && !FullResourceReload::liveUIModels.empty())
                            ? RuntimeStage::HasActiveUIModel()
                            : false;

  // Pre-filter handles using pure-CPU checks BEFORE touching EventSystem, Camera, or Roots!
  // In combat (when=!game.in_combat), when modifiers aren't held (key=Ctrl+MOUSE4), or when
  // allow_in=ui in open world, this skips 100% of Unity Camera/Ray/Bone calls!
  state.preEligibleScratch.clear();
  state.pkgVarsScratch.clear();
  bool anyPreUsesOverUi = false;
  if (!hardBlocked && !state.grab.active && !state.handles.empty() &&
      (cur.cursorVisible ? cur.overViewport : crosshairActive)) {
    for (size_t hi = 0; hi < state.handles.size(); ++hi) {
      const auto& def = *state.handles[hi].def;
      if (!def.AllowsCursorState(cur.cursorVisible)) continue;
      if (!fastInUi && !cur.cursorVisible && !def.AllowsOpenWorldCrosshairTrigger()) continue;
      if (inLiveStory) {
        if ((def.allowScenes & EiemPointerInteract::kSceneStory) == 0u) continue;
      } else if (!fastInUi) {
        if ((def.allowScenes & EiemPointerInteract::kSceneWorld) == 0u) continue;
      } else {
        if ((def.allowScenes & (EiemPointerInteract::kSceneUi | EiemPointerInteract::kSceneWorld)) == 0u) continue;
      }
      const bool allowAltPre = !fastInUi || def.IsMouseTrigger();
      if (!def.MatchesModifiers(curMods, cur.cursorVisible, allowAltPre)) continue;
      state.preEligibleScratch.push_back(hi);
      if (def.usesOverUi) anyPreUsesOverUi = true;
    }
  }

  // Lazily sample Unity EventSystem over-UI state ONLY when a non-interact rule OR an
  // already-pre-eligible interact handle actually needs it!
  if (!hardBlocked && cur.cursorVisible &&
      (RuntimeControls::anyPointerUsesOverUi || anyPreUsesOverUi)) {
    cur.overUi = RuntimeStageGizmo::IsPointerOverGameUi();
  }

  // Evaluate enabled=/when= BEFORE camera raycast when !fastInUi (where hasActiveUiModel is
  // guaranteed false), immediately short-circuiting Unity camera/raycast in combat or disabled state.
  if (!hardBlocked && !state.grab.active && !state.preEligibleScratch.empty() && !fastInUi) {
    size_t writeIdx = 0;
    for (size_t hi : state.preEligibleScratch) {
      const auto& h = state.handles[hi];
      const auto& def = *h.def;
      if (cur.cursorVisible &&
          (def.blockOverUi == BlockOverUi::True ||
           (def.blockOverUi == BlockOverUi::Auto &&
            def.triggerVk == EiemPointerInteract::kVkLButton && def.modifiers == 0u)) &&
          cur.overUi) {
        continue;
      }
      if (!CheckHandleEnabled(h, cur, false, inLiveStory)) continue;
      state.preEligibleScratch[writeIdx++] = hi;
    }
    state.preEligibleScratch.resize(writeIdx);
  }

  bool hasActiveUiModel = false;
  double dragRawStep = 0.0;
  const bool lookAtNeedsRay = !inLiveStory && RuntimeControls::anyLookAtMouseConsumer &&
                              cur.cursorVisible && cur.overViewport;
  const bool interactNeedsRay = state.grab.active || !state.preEligibleScratch.empty();
  const bool cursorPermitsRay = cur.cursorVisible
                                    ? cur.overViewport
                                    : (crosshairActive && (state.anyHandleAllowsHiddenCursor || state.grab.active));
  const bool needRay = !hardBlocked && (interactNeedsRay || lookAtNeedsRay) &&
                       cursorPermitsRay && cw > 0 && ch > 0 && RuntimeStageGizmo::rayReady;
  void* cam = nullptr;
  if (needRay) {
    state.uiRootsScratch.clear();
    // Only probe UI Preview cameras when RuntimeStage confirms a visible UI character exists;
    // eliminates Camera.get_allCameras() managed GC allocations in Open World!
    if (fastInUi) {
      for (const auto& [k, ui] : FullResourceReload::liveUIModels) {
        if (void* r = ui.root.Get(); Alive(r) && UnityApi::ActiveInHierarchy(r)) {
          state.uiRootsScratch.push_back(r);
        }
      }
    }
    bool camIsUi = false;
    cam = ResolveActiveCamera(state.uiRootsScratch, camIsUi);
    hasActiveUiModel = camIsUi;
    if (Alive(cam)) {
      int camW = cw, camH = ch;
      try {
        if (RuntimeStageGizmo::api.getPixelWidth && RuntimeStageGizmo::api.getPixelHeight) {
          const int pw = UnityApi::Scalar<int>(RuntimeStageGizmo::api.getPixelWidth, cam);
          const int ph = UnityApi::Scalar<int>(RuntimeStageGizmo::api.getPixelHeight, cam);
          if (pw > 0 && ph > 0) { camW = pw; camH = ph; }
        }
      } catch (...) {}

      float rayScreenX = useCenterRay ? (float(cw) * 0.5f) : float(clientPt.x);
      float rayScreenY = useCenterRay ? (float(ch) * 0.5f) : float(clientPt.y);
      if (state.grab.active) {
        int rawDx = 0, rawDy = 0;
        RuntimeStageGizmo::GameInputInterceptor::Instance().DrainRawMouseDelta(rawDx, rawDy);
        const float sens = state.grab.def ? state.grab.def->dragSensitivity : 1.0f;
        // Safety net: if a game manually re-centers an unlocked hidden cursor via SetCursorPos
        // during drag (real cursor stays pinned near grabScreen while RawInput moves), auto-promote
        // to virtual cursor so drag still tracks smoothly.
        if (!state.grab.usesVirtualCursor && !win32CursorVisible && (rawDx != 0 || rawDy != 0)) {
          state.grab.accumRawDragPx += std::hypot(double(rawDx), double(rawDy));
          if (state.grab.accumRawDragPx >= 4.0 &&
              std::hypot(cur.x - state.grab.grabScreenX, cur.y - state.grab.grabScreenY) <= 2.5) {
            state.grab.usesVirtualCursor = true;
            state.grab.virtualScreenX = state.grab.grabScreenX;
            state.grab.virtualScreenY = state.grab.grabScreenY;
          }
        }
        if (state.grab.usesVirtualCursor) {
          if (rawDx != 0 || rawDy != 0) {
            state.grab.virtualScreenX = std::clamp(state.grab.virtualScreenX + double(rawDx) * double(sens), 0.0, double(cw));
            state.grab.virtualScreenY = std::clamp(state.grab.virtualScreenY + double(rawDy) * double(sens), 0.0, double(ch));
            dragRawStep = std::hypot(double(rawDx), double(rawDy));
          } else if (std::abs(cur.dx) > 1e-6 || std::abs(cur.dy) > 1e-6) {
            state.grab.virtualScreenX = std::clamp(state.grab.virtualScreenX + cur.dx * double(sens), 0.0, double(cw));
            state.grab.virtualScreenY = std::clamp(state.grab.virtualScreenY + cur.dy * double(sens), 0.0, double(ch));
            dragRawStep = std::hypot(cur.dx, cur.dy);
          }
          rayScreenX = float(state.grab.virtualScreenX);
          rayScreenY = float(state.grab.virtualScreenY);
        }
      }

      const float ux = (rayScreenX / float(cw)) * float(camW);
      const float uy = (1.0f - rayScreenY / float(ch)) * float(camH);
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
      if (Entry::settings.DetailedDiagnostics()) {
        Log("[POINTER-INTERACT] event=release handle=%s pkg=%s useVirt=%d stroke=%.3f",
            state.grab.handleName.c_str(), state.grab.packageId.c_str(),
            int(state.grab.usesVirtualCursor), double(it->second.stroke));
      }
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
  std::array<uint32_t, 8> wantVkBits{};
  std::array<uint32_t, 8> dragVkBits{};
  bool anyWantVk = false;
  bool anyDragVk = false;
  bool draggingCaptureAny = false;

  auto addCaptureBit = [](uint32_t vk, uint8_t& mouseMask, std::array<uint32_t, 8>& vkBits, bool& hasVk) noexcept {
    const uint8_t mb = EiemPointerInteract::MouseBitForVk(vk);
    if (mb != 0u) {
      mouseMask |= mb;
    } else if (vk > 0u && vk < 256u) {
      vkBits[vk >> 5] |= (1u << (vk & 31u));
      hasVk = true;
    }
  };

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
                              def->AllowsScene(hasActiveUiModel, inLiveStory) &&
                              (hasActiveUiModel || cur.cursorVisible || def->AllowsOpenWorldCrosshairTrigger()) &&
                              IsVkDown(def->triggerVk) &&
                              CheckHandleEnabled(*hEntry, cur, hasActiveUiModel, inLiveStory);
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
            const double activeSx = state.grab.usesVirtualCursor ? state.grab.virtualScreenX : cur.x;
            const double activeSy = state.grab.usesVirtualCursor ? state.grab.virtualScreenY : cur.y;
            st.worldRawOffset = worldRaw;
            st.raw = TransformWorldToDragSpace(worldRaw, def->dragSpace, rootTr, boneATr, cur,
                                               activeSx, activeSy,
                                               state.grab.grabScreenX, state.grab.grabScreenY,
                                               def->maxDistance, scaleA);
            if (stepWorld > 5e-4f || dragRawStep > 0.5 || std::hypot(cur.dx, cur.dy) > 0.5) {
              if (!state.grab.loggedFirstDrag && Entry::settings.DetailedDiagnostics() &&
                  (LengthSq(worldRaw) > 1e-6f || LengthSq(st.raw) > 1e-6f)) {
                state.grab.loggedFirstDrag = true;
                Log("[POINTER-INTERACT] event=drag_first handle=%s useVirt=%d raw=(%.3f,%.3f,%.3f) world=(%.3f,%.3f,%.3f)",
                    state.grab.handleName.c_str(), int(state.grab.usesVirtualCursor),
                    double(st.raw[0]), double(st.raw[1]), double(st.raw[2]),
                    double(worldRaw[0]), double(worldRaw[1]), double(worldRaw[2]));
              }
              EmitEvent(outEvents, state.grab.packageId, state.grab.handleId, state.grab.handleName,
                        def->global, InteractEventKind::Drag, st);
            }
            anyInteractChanged = true;
          }
        }
        if (def->AllowsGameInputCapture(hasActiveUiModel, inLiveStory)) {
          addCaptureBit(def->triggerVk, dragCaptureMask, dragVkBits, anyDragVk);
          draggingCaptureAny = true;
        }
      }
    }

    // 3b. Root-First Broad-Phase + Lazy Per-Root Bone Resolution + Multi-Key Overlap Arbitration
    if (!state.grab.active) {
      struct HitCandidate {
        int handleIdx = -1;
        RootCacheEntry* root = nullptr;
        size_t boundIdx = 0;
        int priority = (std::numeric_limits<int>::min)();
        bool exactMod = false;
        int modBits = 0;
        float rayT = (std::numeric_limits<float>::max)();
        float segT = 0.5f;
        Vec3 hitWorld{0.f, 0.f, 0.f};
        Vec3 anchorWorld{0.f, 0.f, 0.f};
        bool Valid() const noexcept { return handleIdx >= 0 && root != nullptr; }
      };
      auto isBetterHit = [](const HitCandidate& a, const HitCandidate& b) noexcept -> bool {
        if (!b.Valid()) return true;
        if (a.priority != b.priority) return a.priority > b.priority;
        if (a.exactMod != b.exactMod) return a.exactMod;
        if (a.modBits != b.modBits) return a.modBits > b.modBits;
        return a.rayT < b.rayT;
      };
      struct VkBestCapture {
        uint32_t vk = 0u;
        HitCandidate best{};
        CaptureMode capture = CaptureMode::None;
      };

      HitCandidate bestHover{};
      HitCandidate bestPress{};
      std::array<VkBestCapture, 16> bestPerVkInline{};
      size_t bestPerVkCount = 0;

      auto isBlockedByOverUi = [&](const InteractDef& def) noexcept -> bool {
        if (!cur.cursorVisible || hasActiveUiModel) return false;
        if (def.blockOverUi == BlockOverUi::True) return cur.overUi;
        if (def.blockOverUi == BlockOverUi::Auto) {
          return def.triggerVk == EiemPointerInteract::kVkLButton && def.modifiers == 0u && cur.overUi;
        }
        return false;
      };

      if (cur.hasRay && !state.preEligibleScratch.empty() &&
          (cur.cursorVisible ? cur.overViewport : crosshairActive)) {
        state.eligibleFlagScratch.assign(state.handles.size(), 0u);
        size_t eligibleCount = 0;
        float maxEligibleHitDist = 0.f;
        for (size_t hi : state.preEligibleScratch) {
          const auto& h = state.handles[hi];
          const auto& def = *h.def;
          if (!def.AllowsScene(hasActiveUiModel, inLiveStory)) continue;
          if (!hasActiveUiModel && !cur.cursorVisible && !def.AllowsOpenWorldCrosshairTrigger()) continue;
          const bool allowAltReveal = !hasActiveUiModel || def.IsMouseTrigger();
          if (!def.MatchesModifiers(curMods, cur.cursorVisible, allowAltReveal)) continue;
          if (isBlockedByOverUi(def)) continue;
          // If fastInUi was false, CheckHandleEnabled was already evaluated in Step 2!
          if (fastInUi && !CheckHandleEnabled(h, cur, hasActiveUiModel, inLiveStory)) continue;
          state.eligibleFlagScratch[hi] = 1u;
          ++eligibleCount;
          if (def.maxHitDistance > maxEligibleHitDist) maxEligibleHitDist = def.maxHitDistance;
        }

        if (eligibleCount > 0) {
          SyncRootsIfNeeded();
          const auto& rootList = hasActiveUiModel ? state.activeUiRoots : state.activeWorldRoots;
          constexpr int kMaxBoneScansPerFrame = 2;
          int scansThisFrame = 0;

          for (RootCacheEntry* rootPtr : rootList) {
            if (!rootPtr || !rootPtr->hasAnyPotentialHandle) continue;
            auto& root = *rootPtr;

            // Fast O(K) skip if this resolved root has NO bound handle in the current eligible set (0 Unity calls!)
            if (root.bonesResolved) {
              bool anyEligibleOnRoot = false;
              for (const auto& bh : root.boundHandles) {
                if (bh.handleIdx < state.eligibleFlagScratch.size() && state.eligibleFlagScratch[bh.handleIdx]) {
                  anyEligibleOnRoot = true;
                  break;
                }
              }
              if (!anyEligibleOnRoot) continue;
            }

            void* rootGo = root.rootGo.Get();
            if (!Alive(rootGo) || !UnityApi::ActiveInHierarchy(rootGo)) continue;

            // Root-level Broad-Phase Ray-vs-Sphere Culling (1 icall + 5ns math rejects 95-99% of scene models!).
            // Unresolved non-NPC squad/stage/UI roots (1-5 total) bypass pre-scan culling so root-motion stage
            // actors resolve their moving pelvis/spine probe cleanly within the frame scan budget.
            if (root.bonesResolved || root.isNpc) {
              void* probeSrc = root.bonesResolved ? root.probeTr.Get() : root.rootTr.Get();
              void* liveProbe = ResolveLiveTransform(probeSrc);
              Vec3 probePos{};
              if (!ReadWorldPos(liveProbe, probePos)) {
                if (root.bonesResolved && !Alive(probeSrc)) {
                  root.bonesResolved = false;
                }
                continue;
              }
              if (!root.bonesResolved) probePos[1] += 1.0f * root.cachedRootScale;
              const float R = root.broadRadius;
              const Vec3 toCenter = Sub(probePos, cur.rayOrigin);
              const float proj = Dot(toCenter, cur.rayDir);
              if (proj + R < 0.f || proj - R > maxEligibleHitDist) continue;
              const float distSq = LengthSq(toCenter) - proj * proj;
              if (distSq > R * R) continue;
            }

            // Lazy per-root bone scan on demand (budgeted <= 2/frame -> zero hitch entering dense towns!)
            if (!root.bonesResolved) {
              if (scansThisFrame >= kMaxBoneScansPerFrame) continue;
              ++scansThisFrame;
              ResolveRootBones(root);
              if (root.boundHandles.empty()) continue;
            }

            // Narrow-phase: per-root bone transform memoization eliminates duplicate icalls across shared bones!
            state.boneMemoScratch.clear();
            bool needRescanRoot = false;
            for (size_t bi = 0; bi < root.boundHandles.size(); ++bi) {
              const auto& bh = root.boundHandles[bi];
              if (bh.handleIdx >= state.eligibleFlagScratch.size() || !state.eligibleFlagScratch[bh.handleIdx]) continue;
              void* boneATr = bh.boneATr.Get();
              if (!Alive(boneATr) || (bh.boneBTr.handle != 0 && !Alive(bh.boneBTr.Get()))) {
                needRescanRoot = true;
                continue;
              }
              const auto& def = *state.handles[bh.handleIdx].def;
              Vec3 posA{}, posB{};
              float rA = def.radius, rB = def.radius;
              if (!ComputeCapsuleWorldMemo(def, boneATr, bh.boneBTr.Get(), state.boneMemoScratch,
                                           posA, posB, rA, rB)) {
                continue;
              }
              float rayT = 0.f, segT = 0.5f;
              Vec3 hitW{};
              if (!EiemPointerInteract::RayCapsuleIntersect(cur.rayOrigin, cur.rayDir,
                                                            posA, posB, rA, rB,
                                                            rayT, segT, hitW)) {
                continue;
              }
              if (rayT > def.maxHitDistance) continue;

              const uint32_t selfMod = EiemPointerInteract::SelfModifierForVk(def.triggerVk);
              const uint32_t reqMods = def.modifiers & ~selfMod;
              const uint32_t actMods = curMods & ~selfMod;
              HitCandidate cand{};
              cand.handleIdx = int(bh.handleIdx);
              cand.root = &root;
              cand.boundIdx = bi;
              cand.priority = def.priority;
              cand.exactMod = (actMods == reqMods);
              cand.modBits = PopCount4(reqMods);
              cand.rayT = rayT;
              cand.segT = segT;
              cand.hitWorld = hitW;
              cand.anchorWorld = Add(posA, Scale(Sub(posB, posA), segT));

              if (isBetterHit(cand, bestHover)) bestHover = cand;
              if (IsVkDown(def.triggerVk) && !WasVkDown(def.triggerVk) && isBetterHit(cand, bestPress)) {
                bestPress = cand;
              }
              bool foundVk = false;
              for (size_t vi = 0; vi < bestPerVkCount; ++vi) {
                if (bestPerVkInline[vi].vk == def.triggerVk) {
                  if (isBetterHit(cand, bestPerVkInline[vi].best)) {
                    bestPerVkInline[vi].best = cand;
                    bestPerVkInline[vi].capture = def.capture;
                  }
                  foundVk = true;
                  break;
                }
              }
              if (!foundVk && bestPerVkCount < bestPerVkInline.size()) {
                bestPerVkInline[bestPerVkCount++] = {def.triggerVk, cand, def.capture};
              }
            }
            if (needRescanRoot) root.bonesResolved = false;
          }
        }
      }

      const bool allowUiCapture = hasActiveUiModel && !inLiveStory;
      for (size_t vi = 0; vi < bestPerVkCount; ++vi) {
        if (allowUiCapture && bestPerVkInline[vi].capture != CaptureMode::None) {
          addCaptureBit(bestPerVkInline[vi].vk, wantCaptureMask, wantVkBits, anyWantVk);
        }
      }

      const HitCandidate& chosen = bestPress.Valid() ? bestPress : bestHover;
      if (chosen.Valid()) {
        const auto& h = state.handles[size_t(chosen.handleIdx)];
        const auto& def = *h.def;
        const auto& root = *chosen.root;
        const auto& bh = root.boundHandles[chosen.boundIdx];
        auto& st = state.states[def.name];
        const bool isPress = bestPress.Valid();
        const bool otherRootSpringActive =
            st.activeRoot && st.activeRoot != root.rootKey &&
            (LengthSq(st.worldOffset) > 1e-7f || LengthSq(st.worldVel) > 1e-6f ||
             LengthSq(st.value) > 1e-7f || LengthSq(st.vel) > 1e-6f);
        if (!isPress && !otherRootSpringActive) {
          st.worldAnchor = chosen.anchorWorld;
          st.hitT = chosen.segT;
          st.activeRoot = root.rootKey;
          st.activeBoneA = bh.boneAKey;
        }
        state.hoveredRootKey = root.rootKey;

        if (state.hoveredHandleName != def.name) {
          clearHover();
          st.hovered = true;
          state.hoveredPackageId = h.packageId;
          state.hoveredHandleId = def.id;
          state.hoveredHandleName = def.name;
          if (Entry::settings.DetailedDiagnostics()) {
            Log("[POINTER-INTERACT] event=hover_enter handle=%s pkg=%s lock=%d winVis=%d curVis=%d ui=%d",
                def.name.c_str(), h.packageId.c_str(), unityLockState, int(win32CursorVisible),
                int(cur.cursorVisible), int(hasActiveUiModel));
          }
          EmitEvent(outEvents, h.packageId, def.id, def.name, def.global, InteractEventKind::HoverEnter, st);
          anyInteractChanged = true;
        } else if (!st.hovered) {
          st.hovered = true;
          anyInteractChanged = true;
        }

        if (isPress) {
          if (st.activeRoot && st.activeRoot != root.rootKey) {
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
          const bool useVirt = cursorLocked;
          const double startSx = useVirt ? (double(cw) * 0.5) : (gotCursor ? cur.x : double(cw) * 0.5);
          const double startSy = useVirt ? (double(ch) * 0.5) : (gotCursor ? cur.y : double(ch) * 0.5);
          int flushDx = 0, flushDy = 0;
          RuntimeStageGizmo::GameInputInterceptor::Instance().DrainRawMouseDelta(flushDx, flushDy);

          state.activeHandleKeys[def.name] = {h.packageId, def.id};
          state.grab.active = true;
          state.grab.packageId = h.packageId;
          state.grab.handleId = def.id;
          state.grab.handleName = def.name;
          state.grab.def = &def;
          state.grab.rootGo = root.rootGo;
          state.grab.rootTr = root.rootTr;
          state.grab.boneATr = bh.boneATr;
          state.grab.boneBTr = bh.boneBTr;
          state.grab.rootKey = root.rootKey;
          state.grab.boneAKey = bh.boneAKey;
          state.grab.grabPlaneOrigin = chosen.hitWorld;
          state.grab.grabPlaneNormal = NormalizeVec(Scale(cur.camForward, -1.f), Scale(cur.rayDir, -1.f));
          state.grab.grabHitWorld = chosen.hitWorld;
          state.grab.grabAnchorWorld = chosen.anchorWorld;
          state.grab.lastDragWorld = chosen.hitWorld;
          state.grab.grabScreenX = startSx;
          state.grab.grabScreenY = startSy;
          state.grab.usesVirtualCursor = useVirt;
          state.grab.virtualScreenX = startSx;
          state.grab.virtualScreenY = startSy;
          state.grab.accumRawDragPx = 0.0;
          state.grab.loggedFirstDrag = false;
          state.grab.hitT = chosen.segT;

          st.dragging = true;
          st.worldAnchor = chosen.anchorWorld;
          st.hitT = chosen.segT;
          st.activeRoot = root.rootKey;
          st.activeBoneA = bh.boneAKey;
          st.raw = {0.f, 0.f, 0.f};
          st.worldRawOffset = {0.f, 0.f, 0.f};
          if (Entry::settings.DetailedDiagnostics()) {
            Log("[POINTER-INTERACT] event=press handle=%s pkg=%s lock=%d winVis=%d curVis=%d useVirt=%d ui=%d",
                def.name.c_str(), h.packageId.c_str(), unityLockState, int(win32CursorVisible),
                int(cur.cursorVisible), int(useVirt), int(hasActiveUiModel));
          }
          EmitEvent(outEvents, h.packageId, def.id, def.name, def.global, InteractEventKind::Press, st);
          if (def.AllowsGameInputCapture(hasActiveUiModel, inLiveStory)) {
            addCaptureBit(def.triggerVk, dragCaptureMask, dragVkBits, anyDragVk);
            draggingCaptureAny = true;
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
  void* foundSettlingRoot = nullptr;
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
      if (!foundSettlingRoot && st.activeRoot) foundSettlingRoot = st.activeRoot;
    }
    anyInteractChanged = true;
  }
  void* foundActiveRoot = state.grab.active
                              ? state.grab.rootKey
                              : (state.hoveredRootKey ? state.hoveredRootKey : foundSettlingRoot);
  state.anyInteractActive = state.grab.active || !state.hoveredHandleName.empty() || anyNonSettled;
  state.activeInteractRoot = foundActiveRoot;

  // ---- 5. Subclass Input Capture Arbitration (only hooks WndProc while actually hovering/dragging!) ----
  const bool observeRawDrag = !hardBlocked && state.grab.active &&
                              (state.grab.usesVirtualCursor || !win32CursorVisible);
  const bool needHook = !hardBlocked &&
                        (wantCaptureMask != 0u || dragCaptureMask != 0u ||
                         anyWantVk || anyDragVk || draggingCaptureAny || observeRawDrag);
  RuntimeStageGizmo::GameInputInterceptor::Instance().SetPointerCapture(
      gameHwnd, needHook, wantCaptureMask, dragCaptureMask,
      anyWantVk ? &wantVkBits : nullptr,
      anyDragVk ? &dragVkBits : nullptr,
      draggingCaptureAny, observeRawDrag);

  // ---- 6. Split Revision Bumps ONLY on actual state change ----
  const bool mouseChanged = !hadPrevMouse ||
                            std::abs(cur.u - prevMouse.u) > 1e-6 ||
                            std::abs(cur.v - prevMouse.v) > 1e-6 ||
                            std::abs(cur.dx) > 1e-6 || std::abs(cur.dy) > 1e-6 ||
                            std::abs(prevMouse.dx) > 1e-6 || std::abs(prevMouse.dy) > 1e-6 ||
                            std::abs(cur.wheel) > 1e-6 || std::abs(prevMouse.wheel) > 1e-6 ||
                            cur.lmb != prevMouse.lmb || cur.rmb != prevMouse.rmb || cur.mmb != prevMouse.mmb ||
                            cur.xmb1 != prevMouse.xmb1 || cur.xmb2 != prevMouse.xmb2 ||
                            cur.cursorVisible != prevMouse.cursorVisible ||
                            cur.overViewport != prevMouse.overViewport ||
                            cur.overUi != prevMouse.overUi;
  const bool interactChanged = anyInteractChanged || !outEvents.empty();
  if (mouseChanged) ++state.mouseRevision;
  if (interactChanged) ++state.interactRevision;
  if (mouseChanged || interactChanged) ++state.revision;

  state.prevVkDown = state.curVkDown;
  state.hasPrevVk = focused;
}

void OwnerReleasing(void* rootGo) noexcept {
  if (!rootGo) return;
  if (auto it = state.rootCache.find(rootGo); it != state.rootCache.end()) {
    RootCacheEntry* ptr = &it->second;
    auto erasePtr = [ptr](std::vector<RootCacheEntry*>& vec) {
      vec.erase(std::remove(vec.begin(), vec.end(), ptr), vec.end());
    };
    erasePtr(state.activeWorldRoots);
    erasePtr(state.activeUiRoots);
    state.rootCache.erase(it);
  }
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
    if (!state.grab.active) {
      HWND gameHwnd = RuntimeControls::panel.gameWindow.load(std::memory_order_relaxed);
      RuntimeStageGizmo::GameInputInterceptor::Instance().SetPointerCapture(gameHwnd, false, 0u, 0u);
    }
    changed = true;
  }
  bool anyOtherNonSettled = false;
  void* nextSettlingRoot = nullptr;
  for (auto& [k, s] : state.states) {
    if (s.activeRoot == rootGo) {
      s.Reset();
      state.activeHandleKeys.erase(k);
      changed = true;
    } else if (!s.IsSettled()) {
      anyOtherNonSettled = true;
      if (!nextSettlingRoot && s.activeRoot) nextSettlingRoot = s.activeRoot;
    }
  }
  void* nextActiveRoot = state.grab.active
                             ? state.grab.rootKey
                             : (state.hoveredRootKey ? state.hoveredRootKey : nextSettlingRoot);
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
                           state.anyInteractActive || !state.handles.empty() || !state.rootCache.empty() ||
                           state.cachedUiCamera.handle != 0;
  state.grab.Clear();
  state.hoveredHandleName.clear();
  state.hoveredHandleId.clear();
  state.hoveredPackageId.clear();
  for (auto& [k, s] : state.states) s.Reset();
  state.cachedUiCamera = {};
  state.allCamerasMissFrame = -1000;
  state.allCamerasMissUiSig = 0;
  state.allCamerasMissMainCam = nullptr;
  state.prevSoftwareCursor = false;
  state.handles.clear();
  state.watchedVks.clear();
  state.handleByName.clear();
  state.rootCache.clear();
  state.activeWorldRoots.clear();
  state.activeUiRoots.clear();
  state.activeHandleKeys.clear();
  state.uiRootsScratch.clear();
  state.preEligibleScratch.clear();
  state.eligibleFlagScratch.clear();
  state.boneMemoScratch.clear();
  state.boneScanScratch.clear();
  state.boneScanQueueScratch.clear();
  state.pkgVarsScratch.clear();
  state.cachedControlRev = ~uint64_t(0);
  state.mouse = {};
  state.hasPrevMouse = false;
  state.curVkDown.fill(false);
  state.prevVkDown.fill(false);
  state.hasPrevVk = false;
  state.activeThisFrame = false;
  state.anyInteractActive = false;
  state.anyHandleAllowsHiddenCursor = false;
  state.anyHandleAllowsStory = false;
  state.anyHandleUsesOverUi = false;
  state.anyNonGlobalHandle = false;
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
size_t RootCacheCount() noexcept { return state.rootCache.size(); }
bool ActiveThisFrame() noexcept { return state.activeThisFrame; }
bool AnyInteractActive() noexcept { return state.anyInteractActive; }
bool CursorVisibleAndOverViewport() noexcept {
  return state.mouse.cursorVisible && state.mouse.overViewport && state.mouse.hasRay &&
         !RuntimeControls::storyOwnsAnimation;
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

inline bool IsObjectInLiveUiModels(void* rootGo, void* fallbackRenderer) noexcept {
  if (FullResourceReload::liveUIModels.empty()) return false;
  if (Alive(rootGo) && FullResourceReload::liveUIModels.count(rootGo)) return true;
  void* tr = Alive(rootGo) ? GetGoTransform(rootGo)
                           : (Alive(fallbackRenderer) ? GetCompTransform(fallbackRenderer) : nullptr);
  for (int depth = 0; depth < 24 && Alive(tr); ++depth) {
    if (void* go = UnityApi::ComponentGo(tr); Alive(go) && FullResourceReload::liveUIModels.count(go)) {
      return true;
    }
    void* parent = nullptr;
    try {
      if (UnityApi::trGetParentIcall) parent = UnityApi::trGetParentIcall(tr);
      else if (UnityApi::trGetParent) parent = UnityApi::Call(UnityApi::trGetParent, tr);
    } catch (...) {
      parent = nullptr;
    }
    if (parent == tr) break;
    tr = parent;
  }
  return false;
}

bool ResolveActiveScreenCamera(ScreenViewportCamera& out) noexcept {
  out = {};
  if (!UnityApi::managedAlive.load(std::memory_order_relaxed)) return false;
  if (!RuntimeStageGizmo::api.worldToScreenPoint) return false;

  std::vector<void*> uiRoots;
  if (!FullResourceReload::liveUIModels.empty() && RuntimeStage::HasAnyActiveUIModel()) {
    for (const auto& [k, ui] : FullResourceReload::liveUIModels) {
      if (void* r = ui.root.Get(); Alive(r) && UnityApi::ActiveInHierarchy(r)) {
        uiRoots.push_back(r);
      }
    }
  }
  bool camIsUi = false;
  void* cam = ResolveActiveCamera(uiRoots, camIsUi, false);
  if (!Alive(cam)) return false;

  int camW = 0, camH = 0;
  try {
    if (RuntimeStageGizmo::api.getPixelWidth && RuntimeStageGizmo::api.getPixelHeight) {
      camW = UnityApi::Scalar<int>(RuntimeStageGizmo::api.getPixelWidth, cam);
      camH = UnityApi::Scalar<int>(RuntimeStageGizmo::api.getPixelHeight, cam);
    }
  } catch (...) {}
  if (camW <= 0 || camH <= 0) {
    HWND gameHwnd = RuntimeControls::panel.gameWindow.load(std::memory_order_relaxed);
    if (gameHwnd && IsWindow(gameHwnd)) {
      RECT cr{};
      if (GetClientRect(gameHwnd, &cr)) {
        camW = cr.right - cr.left;
        camH = cr.bottom - cr.top;
      }
    }
  }
  if (camW <= 0 || camH <= 0) return false;

  out.camera = cam;
  out.width = camW;
  out.height = camH;
  out.isUiCamera = camIsUi;
  if (void* camTr = GetCompTransform(cam)) {
    out.hasCamPos = ReadWorldPos(camTr, out.camPos);
  }
  return true;
}

bool IsModelVisibleOnScreen(const ScreenViewportCamera& cam,
                            void* rootGo,
                            void* const* renderers,
                            size_t rendererCount,
                            void* fallbackRenderer) noexcept {
  if (!Alive(cam.camera) || cam.width <= 0 || cam.height <= 0) return true;
  if (!UnityApi::managedAlive.load(std::memory_order_relaxed)) return false;

  // 1. Strict UI Preview vs Open World domain isolation.
  const bool isUiModel = IsObjectInLiveUiModels(rootGo, fallbackRenderer);
  if (cam.isUiCamera != isUiModel) return false;

  // 2. Model root (or fallback renderer GameObject) must be active in hierarchy.
  if (Alive(rootGo)) {
    if (!UnityApi::ActiveInHierarchy(rootGo)) return false;
  } else if (Alive(fallbackRenderer)) {
    if (void* go = UnityApi::ComponentGo(fallbackRenderer); Alive(go) && !UnityApi::ActiveInHierarchy(go)) {
      return false;
    }
  } else {
    return false;
  }

  // 3. Gather a tight, valid world-space AABB for this character/model.
  Vec3 rootPos{};
  const bool hasRootPos = Alive(rootGo) && ReadWorldPos(GetGoTransform(rootGo), rootPos);
  Vec3 aabbMin{(std::numeric_limits<float>::max)(), (std::numeric_limits<float>::max)(), (std::numeric_limits<float>::max)()};
  Vec3 aabbMax{-(std::numeric_limits<float>::max)(), -(std::numeric_limits<float>::max)(), -(std::numeric_limits<float>::max)()};
  bool hasBounds = false;

  auto tryAccumBounds = [&](void* r, bool requireVisible) noexcept {
    if (!Alive(r)) return;
    if (UnityApi::ShadowMode(r) == 3) return;  // ShadowsOnly proxy
    if (requireVisible && !UnityApi::IsVisible(r)) return;
    if (void* rgo = UnityApi::ComponentGo(r); Alive(rgo) && !UnityApi::ActiveInHierarchy(rgo)) return;
    std::array<float, 6> b{};
    if (!UnityApi::GetRendererWorldBounds(r, b)) return;
    const float ex = std::fabs(b[3]), ey = std::fabs(b[4]), ez = std::fabs(b[5]);
    if (ex + ey + ez <= 1e-3f || ex > 50.f || ey > 50.f || ez > 50.f) return;
    // Guard against Unity's stale origin-(0,0,0) bounds on disabled SkinnedMeshRenderers.
    if (!requireVisible && hasRootPos) {
      const Vec3 delta{b[0] - rootPos[0], b[1] - rootPos[1], b[2] - rootPos[2]};
      if (LengthSq(delta) > 15.f * 15.f) return;
    }
    aabbMin[0] = (std::min)(aabbMin[0], b[0] - ex);
    aabbMin[1] = (std::min)(aabbMin[1], b[1] - ey);
    aabbMin[2] = (std::min)(aabbMin[2], b[2] - ez);
    aabbMax[0] = (std::max)(aabbMax[0], b[0] + ex);
    aabbMax[1] = (std::max)(aabbMax[1], b[1] + ey);
    aabbMax[2] = (std::max)(aabbMax[2], b[2] + ez);
    hasBounds = true;
  };

  if (renderers && rendererCount > 0) {
    for (size_t i = 0; i < rendererCount; ++i) tryAccumBounds(renderers[i], true);
    if (!hasBounds) {
      for (size_t i = 0; i < rendererCount; ++i) tryAccumBounds(renderers[i], false);
    }
  } else if (Alive(fallbackRenderer)) {
    tryAccumBounds(fallbackRenderer, true);
    if (!hasBounds) tryAccumBounds(fallbackRenderer, false);
  }

  // Fallback when all meshes on the character are currently disabled/hidden:
  // build a conservative human-sized world AABB from the live root/renderer Transform.
  if (!hasBounds) {
    if (hasRootPos) {
      aabbMin = {rootPos[0] - 0.45f, rootPos[1] - 0.05f, rootPos[2] - 0.45f};
      aabbMax = {rootPos[0] + 0.45f, rootPos[1] + 1.85f, rootPos[2] + 0.45f};
      hasBounds = true;
    } else if (Alive(fallbackRenderer)) {
      Vec3 rPos{};
      if (ReadWorldPos(GetCompTransform(fallbackRenderer), rPos)) {
        aabbMin = {rPos[0] - 0.60f, rPos[1] - 1.00f, rPos[2] - 0.60f};
        aabbMax = {rPos[0] + 0.60f, rPos[1] + 1.00f, rPos[2] + 0.60f};
        hasBounds = true;
      }
    }
  }
  if (!hasBounds) return false;

  // 4. Exact near-plane-clipped 3D AABB vs active screen viewport test.
  const float maxDist = cam.isUiCamera ? 35.f : 180.f;
  return EiemPointerInteract::IsWorldAabbOnScreen(
      aabbMin, aabbMax, cam.width, cam.height, maxDist,
      cam.hasCamPos ? &cam.camPos : nullptr,
      [&](const Vec3& wp, Vec3& outSp) noexcept {
        return RuntimeStageGizmo::TryWorldToScreen(cam.camera, wp, outSp);
      });
}

}  // namespace RuntimePointer
}  // namespace Entry

#pragma once
namespace Entry {
// Included inside namespace Entry BEFORE RendererCompositor, RuntimeShapes,
// FullResourceReload, RuntimeMaterials, and RuntimeCharacterSurface.
//
// Central unhooked Unity Engine binding table (44 shared bindings across 10
// Unity classes + Time/System.Array). Bound ONCE at the start of Entry::InstallHooks.
//
// CRITICAL HOOK INVARIANT:
// Raw icall pointers here are strictly for UNHOOKED Unity functions. Any icall
// detoured by MinHook (Renderer::set_enabled/get_enabled/SetMaterial*/
// Internal_*PropertyBlock*/SetCustomPerDrawData_Injected, SMR::get_sharedMesh/
// bones/rootBone/skinningRoot, Object::Internal_CloneSingle*) has its pre-hook
// bypass (`original*`) owned exclusively by the hooking subsystem.

namespace UnityApi {

inline std::atomic<bool> managedAlive{true};
inline std::atomic<DWORD> mainThreadId{0};
inline bool bound = false;

struct Ref {
  std::shared_ptr<uint32_t> handle;
  void* pinned = nullptr;

  void* Get() const {
    if (!managedAlive.load(std::memory_order_relaxed) || !handle) return nullptr;
    return pinned ? pinned : il2cpp_gchandle_get_target(*handle);
  }

  static Ref Make(void* object, bool weak) {
    Ref r;
    if (!object) return r;
    auto h = weak ? weakHandle(object, false) : il2cpp_gchandle_new(object, false);
    Require(h != 0, "unity api GC handle failed");
    EiemLoadPerformance::Add(EiemLoadPerformance::Operation::HandleCreate);
    r.handle = std::shared_ptr<uint32_t>(new uint32_t(h), [](uint32_t* p) {
      if (managedAlive.load(std::memory_order_relaxed) && il2cpp_gchandle_free) {
        il2cpp_gchandle_free(*p);
        EiemLoadPerformance::Add(EiemLoadPerformance::Operation::HandleFree);
      }
      delete p;
    });
    if (!weak) r.pinned = object;
    return r;
  }

  static inline uint32_t (*weakHandle)(void*, bool) = nullptr;
};

template <class Fn>
inline Fn ResolveIcall(const char* primary, const char* fallback = nullptr) noexcept {
  if (!il2cpp_resolve_icall) return nullptr;
  void* p = il2cpp_resolve_icall(primary);
  if (!p && fallback) p = il2cpp_resolve_icall(fallback);
  return reinterpret_cast<Fn>(p);
}

struct alignas(16) Vec4Aligned {
  float v[4]{0.f, 0.f, 0.f, 0.f};
};
static_assert(sizeof(Vec4Aligned) == 16);

// ---- Cached Unity Classes & System.Type ----
inline void* objectClass = nullptr;
inline void* gameObjectClass = nullptr;
inline void* componentClass = nullptr;
inline void* transformClass = nullptr;
inline void* behaviourClass = nullptr;
inline void* rendererClass = nullptr;
inline void* meshRendererClass = nullptr;
inline void* skinnedMeshClass = nullptr;
inline void* meshFilterClass = nullptr;
inline void* meshClass = nullptr;
inline void* materialClass = nullptr;
inline void* blockClass = nullptr;
inline void* shaderClass = nullptr;
inline void* textureClass = nullptr;
inline void* texture2DClass = nullptr;
inline void* vec3Class = nullptr;
inline void* matrixClass = nullptr;
inline void* timeClass = nullptr;
inline void* systemArrayClass = nullptr;

inline Ref rendererType;
inline Ref meshFilterType;
inline Ref skinnedMeshType;
inline Ref meshType;
inline Ref texture2DType;
inline Ref gameObjectType;

// ---- 1. UnityEngine.Object ----
inline void* objectMainThread = nullptr;
inline void* objectAlive = nullptr;
inline void* objectName = nullptr;
inline void* objectInstanceId = nullptr;
inline void* objectInstantiate = nullptr;
inline void* objectDestroy = nullptr;
inline void* objectDestroyImmediate = nullptr;
inline bool objectDestroyImmediateTwoArg = false;
inline void* objectGetHideFlags = nullptr;
inline void* objectSetHideFlags = nullptr;
inline void* cachedPtrField = nullptr;
inline size_t cachedPtrOffset = 0;

// ---- 2. UnityEngine.GameObject ----
inline void* goCtor = nullptr;
inline void* goTransform = nullptr;
inline void* goSetActive = nullptr;
inline void* goActiveSelf = nullptr;
inline void* goActiveInHierarchy = nullptr;
inline void* goGetLayer = nullptr;
inline void* goSetLayer = nullptr;
inline void* goGetComponent = nullptr;
inline void* goGetComponents = nullptr;
inline void* goGetComponentsInChildren = nullptr;
inline unsigned char (*goActiveSelfIcall)(void*) = nullptr;
inline unsigned char (*goActiveInHierarchyIcall)(void*) = nullptr;
inline int (*goGetLayerIcall)(void*) = nullptr;

// ---- 3. UnityEngine.Component ----
inline void* componentGo = nullptr;
inline void* componentTransform = nullptr;
inline void* componentGetComponent = nullptr;
inline void* componentGetComponentInParent = nullptr;
inline bool componentGetComponentInParentTwoArg = false;
inline void* (*componentGoIcall)(void*) = nullptr;
inline void* (*componentTransformIcall)(void*) = nullptr;
inline void* (*goTransformIcall)(void*) = nullptr;

// ---- 4. UnityEngine.Transform ----
inline void* trGetParent = nullptr;
inline void* trSetParent = nullptr;
inline void* trIsChildOf = nullptr;
inline void* trChildCount = nullptr;
inline void* trGetChild = nullptr;
inline void* trFind = nullptr;
inline void* trLocalPosGet = nullptr;
inline void* trLocalPosSet = nullptr;
inline void* trLocalRotGet = nullptr;
inline void* trLocalRotSet = nullptr;
inline void* trLocalScaleGet = nullptr;
inline void* trLocalScaleSet = nullptr;
inline void* trWorldPosGet = nullptr;
inline void* trWorldPosSet = nullptr;
inline void* trWorldRotGet = nullptr;
inline void* trWorldRotSet = nullptr;
inline void* trLossyScale = nullptr;
inline void* trLocalToWorld = nullptr;
inline void* trWorldToLocal = nullptr;

inline void* (*trGetParentIcall)(void*) = nullptr;
inline void (*trLocalPosGetIcall)(void*, Vector3*) = nullptr;
inline void (*trLocalPosSetIcall)(void*, const Vector3*) = nullptr;
inline void (*trLocalRotGetIcall)(void*, Quaternion*) = nullptr;
inline void (*trLocalRotSetIcall)(void*, const Quaternion*) = nullptr;
inline void (*trLocalScaleGetIcall)(void*, Vector3*) = nullptr;
inline void (*trLocalScaleSetIcall)(void*, const Vector3*) = nullptr;
inline void (*trSetLocalPosRotIcall)(void*, const Vector3*, const Quaternion*) = nullptr;
inline void (*trWorldPosGetIcall)(void*, Vector3*) = nullptr;
inline void (*trWorldPosSetIcall)(void*, const Vector3*) = nullptr;
inline void (*trWorldRotGetIcall)(void*, Quaternion*) = nullptr;
inline void (*trWorldRotSetIcall)(void*, const Quaternion*) = nullptr;
inline void (*trSetWorldPosRotIcall)(void*, const Vector3*, const Quaternion*) = nullptr;
inline void (*trLossyScaleIcall)(void*, Vector3*) = nullptr;
inline void (*trLocalToWorldIcall)(void*, Matrix4x4*) = nullptr;
inline void (*trWorldToLocalIcall)(void*, Matrix4x4*) = nullptr;

// ---- 5. UnityEngine.Renderer ----
inline void* rendererEnabledGet = nullptr;
inline void* rendererForceOffGet = nullptr;
inline void* rendererForceOffSet = nullptr;
inline void* rendererIsVisible = nullptr;
inline void* rendererShadowMode = nullptr;
inline void* rendererSharedMaterial = nullptr;
inline void* rendererSetSharedMaterial = nullptr;
inline void* rendererSharedMaterials = nullptr;
inline void* rendererSetSharedMaterials = nullptr;
inline void* rendererBounds = nullptr;
inline void* rendererGetPropBlockSlot = nullptr;
inline void* rendererGetPropBlockGlobal = nullptr;
inline void* rendererRenderingLayerMaskGet = nullptr;
inline void* rendererRenderingLayerMaskSet = nullptr;
inline bool (*rendererIsVisibleIcall)(void*) = nullptr;
inline int (*rendererShadowModeIcall)(void*) = nullptr;
inline void (*rendererBoundsIcall)(void*, std::array<float, 6>*) = nullptr;

// ---- 6. UnityEngine.SkinnedMeshRenderer & MeshFilter ----
inline void* smrSharedMeshGet = nullptr;
inline void* smrSharedMeshSet = nullptr;
inline void* meshFilterSharedMeshGet = nullptr;
inline void* meshFilterSharedMeshSet = nullptr;
inline void* smrBonesGet = nullptr;
inline void* smrBonesSet = nullptr;
inline void* smrRootBoneGet = nullptr;
inline void* smrRootBoneSet = nullptr;
inline void* smrSkinningRootGet = nullptr;
inline void* smrSkinningRootSet = nullptr;
inline void* smrLocalBoundsGet = nullptr;
inline void* smrLocalBoundsGetInjected = nullptr;
inline void* smrLocalBoundsSet = nullptr;
inline void* smrUpdateWhenOffscreenGet = nullptr;
inline void* smrUpdateWhenOffscreenSet = nullptr;
inline void* smrGetWeight = nullptr;
inline void* smrSetWeight = nullptr;
inline float (*smrGetWeightIcall)(void*, int) = nullptr;
inline void (*smrSetWeightIcall)(void*, int, float) = nullptr;
inline void (*smrLocalBoundsGetIcall)(void*, std::array<float, 6>*) = nullptr;
inline void (*smrLocalBoundsSetIcall)(void*, const std::array<float, 6>*) = nullptr;
inline void* (*meshFilterSharedMeshGetIcall)(void*) = nullptr;
inline void* (*rendererSharedMaterialIcall)(void*) = nullptr;
inline void* (*rendererSharedMaterialDirect)(void*, void*) = nullptr;

// ---- 7. UnityEngine.Mesh ----
inline void* meshVertexCount = nullptr;
inline void* meshVertices = nullptr;
inline void* meshNormals = nullptr;
inline void* meshTangents = nullptr;
inline void* meshBindPoses = nullptr;
inline void* meshBoneWeights = nullptr;
inline void* meshIndicesImpl = nullptr;
inline void* meshBounds = nullptr;
inline void* meshIsReadable = nullptr;
inline void* meshShapeCount = nullptr;
inline void* meshShapeName = nullptr;
inline void* meshFrameCount = nullptr;
inline void* meshFrameWeight = nullptr;
inline void* meshFrameVertices = nullptr;
inline void* meshClearBlendShapes = nullptr;
inline void (*meshClearBlendShapesIcall)(void*) = nullptr;
inline void* meshSetChannel = nullptr;
inline void* meshRecalcBounds = nullptr;

// ---- 8. UnityEngine.Material ----
inline void* matShaderGet = nullptr;
inline void* matShaderSet = nullptr;
inline void* matRenderQueueGet = nullptr;
inline void* matRenderQueueSet = nullptr;
inline void* matCopyProperties = nullptr;
inline void* matGetTag = nullptr;
inline bool matGetTagWithDefault = false;
inline void* matHasPropertyByName = nullptr;
inline void* matHasPropertyById = nullptr;
inline void* matSetFloat = nullptr;
inline void* matSetVector = nullptr;
inline void* matSetColor = nullptr;
inline void* matSetTexture = nullptr;
inline void* matGetFloat = nullptr;
inline void* matGetVector = nullptr;
inline void* matGetColor = nullptr;
inline void* matEnableKeyword = nullptr;
inline void* matDisableKeyword = nullptr;
inline void* matIsKeywordEnabled = nullptr;
inline void* matPassCount = nullptr;
inline void* matGetPassName = nullptr;
inline void* matFindPass = nullptr;
inline void* matGetPassEnabled = nullptr;
inline void* matSetPassEnabled = nullptr;
inline int (*matPassCountIcall)(void*) = nullptr;
inline void* (*matGetPassNameIcall)(void*, int) = nullptr;
inline bool (*matGetPassEnabledIcall)(void*, void*) = nullptr;
inline void (*matSetPassEnabledIcall)(void*, void*, bool) = nullptr;
inline void* localKwIndex = nullptr;
inline void* localKwCount = nullptr;

inline bool (*matHasPropertyIdIcall)(void*, int) = nullptr;
inline float (*matGetFloatIcall)(void*, int) = nullptr;
inline void (*matGetVectorIcall)(void*, int, Vec4Aligned*) = nullptr;
inline void (*matGetColorIcall)(void*, int, Vec4Aligned*) = nullptr;
inline bool (*matIsKeywordEnabledIcall)(void*, void*) = nullptr;
inline void (*matSetFloatIcall)(void*, int, float) = nullptr;
inline void (*matSetVectorIcall)(void*, int, const Vec4Aligned*) = nullptr;

// ---- 9. UnityEngine.MaterialPropertyBlock ----
inline void* mpbCtor = nullptr;
inline void* mpbCopyFrom = nullptr;
inline void* mpbClear = nullptr;
inline void* mpbIsEmpty = nullptr;
inline void* mpbSetFloat = nullptr;
inline void* mpbSetVector = nullptr;
inline void* mpbSetColor = nullptr;
inline void* mpbSetTexture = nullptr;
inline void* mpbHasVector = nullptr;
inline void* mpbGetVector = nullptr;

inline bool (*mpbIsEmptyIcall)(void*) = nullptr;
inline bool (*mpbHasFloatIcall)(void*, int) = nullptr;
inline float (*mpbGetFloatIcall)(void*, int) = nullptr;
inline bool (*mpbHasVectorIcall)(void*, int) = nullptr;
inline void (*mpbGetVectorIcall)(void*, int, Vec4Aligned*) = nullptr;
inline void (*mpbGetColorIcall)(void*, int, Vec4Aligned*) = nullptr;
inline void (*mpbSetFloatIcall)(void*, int, float) = nullptr;
inline void (*mpbSetVectorIcall)(void*, int, const Vec4Aligned*) = nullptr;

// ---- 10. UnityEngine.Shader, Time, Behaviour, System.Array ----
inline void* shaderPropertyToId = nullptr;
inline void* shaderFind = nullptr;
inline void* shaderIsSupported = nullptr;
inline void* timeFrameCount = nullptr;
inline void* timeDeltaTime = nullptr;
inline void* timeUnscaledDeltaTime = nullptr;
inline int (*timeFrameCountIcall)() = nullptr;
inline float (*timeUnscaledDeltaTimeIcall)() = nullptr;
inline void* behaviourEnabledGet = nullptr;
inline void* behaviourEnabledSet = nullptr;
inline void* behaviourIsActiveAndEnabled = nullptr;
inline void* arraySetValue = nullptr;
inline void* arrayClone = nullptr;

// Shared PropertyToID cache + interned managed string cache (main-thread only)
inline std::unordered_map<std::string, int> propertyIdCache;
inline std::unordered_map<std::string, Ref> internedStrings;

// ---- Core Invocation & Helper Wrappers ----
inline void* Call(void* method, void* self = nullptr, void** arguments = nullptr) {
  Require(method && il2cpp_runtime_invoke, "unity api method missing");
  EiemLoadPerformance::Add(EiemLoadPerformance::Operation::ManagedInvoke);
  void* exception = nullptr;
  auto value = il2cpp_runtime_invoke(method, self, arguments, &exception);
  Require(!exception, "unity api managed call failed");
  return value;
}

template <class T>
inline T Scalar(void* method, void* self = nullptr, void** arguments = nullptr) {
  auto boxed = Call(method, self, arguments);
  T result{};
  Require(boxed && CopyRaw(il2cpp_object_unbox(boxed), &result, sizeof(result)),
          "unity api scalar result");
  return result;
}

inline bool OnMainThreadFast() noexcept {
  const DWORD cached = mainThreadId.load(std::memory_order_relaxed);
  return cached != 0 && GetCurrentThreadId() == cached;
}

inline bool Main() {
  const DWORD cached = mainThreadId.load(std::memory_order_relaxed);
  if (cached != 0) return GetCurrentThreadId() == cached;
  if (!objectMainThread) return false;
  bool main = Scalar<unsigned char>(objectMainThread) != 0;
  if (main) {
    mainThreadId.store(GetCurrentThreadId(), std::memory_order_relaxed);
    EiemLoadPerformance::ObserveMainThread();
  }
  return main;
}

inline bool Alive(void* object) {
  if (!object) return false;
  if (cachedPtrOffset) {
    uintptr_t ptr = 0;
    std::memcpy(&ptr, static_cast<const char*>(object) + cachedPtrOffset, sizeof(ptr));
    return ptr != 0;
  }
  if (cachedPtrField) {
    uintptr_t ptr = 0;
    il2cpp_field_get_value(object, cachedPtrField, &ptr);
    return ptr != 0;
  }
  if (!objectAlive) return false;
  void* arguments[] = {object};
  return Scalar<unsigned char>(objectAlive, nullptr, arguments) != 0;
}

inline std::string Name(void* obj) {
  if (!objectName || !Alive(obj)) return {};
  try { return String(Call(objectName, obj)); }
  catch (...) { return {}; }
}

inline void SetDontUnloadFlag(void* obj, bool enable) noexcept {
  if (!Alive(obj) || !objectGetHideFlags || !objectSetHideFlags) return;
  try {
    constexpr int32_t kDontUnloadUnusedAsset = 32;
    const int32_t cur = Scalar<int32_t>(objectGetHideFlags, obj);
    int32_t flags = enable ? (cur | kDontUnloadUnusedAsset) : (cur & ~kDontUnloadUnusedAsset);
    if (flags == cur) return;
    void* args[] = {&flags};
    Call(objectSetHideFlags, obj, args);
  } catch (...) {}
}

inline void DestroyObject(void* obj) noexcept {
  if (!Alive(obj) || !objectDestroy) return;
  try {
    void* args[] = {obj};
    Call(objectDestroy, nullptr, args);
  } catch (...) {}
}

inline int PropertyId(const std::string& prop) {
  if (auto it = propertyIdCache.find(prop); it != propertyIdCache.end()) return it->second;
  if (!shaderPropertyToId || !il2cpp_string_new) return 0;
  void* args[] = {il2cpp_string_new(prop.c_str())};
  const int id = Scalar<int>(shaderPropertyToId, nullptr, args);
  propertyIdCache.emplace(prop, id);
  return id;
}

inline void* InternString(const std::string& text) {
  if (auto it = internedStrings.find(text); it != internedStrings.end()) {
    if (void* p = it->second.Get()) return p;
  }
  if (!il2cpp_string_new) return nullptr;
  void* s = il2cpp_string_new(text.c_str());
  if (s) internedStrings.insert_or_assign(text, Ref::Make(s, false));
  return s;
}

inline Ref NewPropertyBlock() {
  Require(blockClass && mpbCtor && il2cpp_object_new, "MaterialPropertyBlock allocation unavailable");
  auto b = Ref::Make(il2cpp_object_new(blockClass), false);
  Require(b.Get() != nullptr, "MaterialPropertyBlock allocation failed");
  Call(mpbCtor, b.Get());
  return b;
}

inline bool BlockIsEmpty(void* block) {
  if (!block) return true;
  if (mpbIsEmptyIcall) return mpbIsEmptyIcall(block);
  if (mpbIsEmpty) return Scalar<unsigned char>(mpbIsEmpty, block) != 0;
  return true;
}

inline bool BlockHasVector(void* block, int id, const std::array<float, 4>& fallbackValues) {
  if (mpbHasVectorIcall) return mpbHasVectorIcall(block, id);
  void* key[] = {&id};
  if (mpbHasVector) return Scalar<unsigned char>(mpbHasVector, block, key) != 0;
  return std::any_of(fallbackValues.begin(), fallbackValues.end(), [](float v) { return v != 0.f; });
}

inline bool MatHasPropertyId(void* material, int id) {
  if (!Alive(material)) return false;
  if (matHasPropertyIdIcall) return matHasPropertyIdIcall(material, id);
  if (!matHasPropertyById) return false;
  void* args[] = {&id};
  return Scalar<unsigned char>(matHasPropertyById, material, args) != 0;
}

inline bool MatIsKeywordEnabled(void* material, const std::string& keyword) {
  if (!Alive(material) || keyword.empty()) return false;
  void* kw = InternString(keyword);
  if (!kw) return false;
  if (matIsKeywordEnabledIcall) return matIsKeywordEnabledIcall(material, kw);
  if (!matIsKeywordEnabled) return false;
  void* args[] = {kw};
  return Scalar<unsigned char>(matIsKeywordEnabled, material, args) != 0;
}

inline void SetMatFloat(void* mat, int id, float val) {
  if (matSetFloatIcall) { matSetFloatIcall(mat, id, val); return; }
  void* args[] = {&id, &val};
  Call(matSetFloat, mat, args);
}
inline void SetMatVector(void* mat, int id, const Vec4Aligned& val) {
  if (matSetVectorIcall) { matSetVectorIcall(mat, id, &val); return; }
  Vec4Aligned copy = val;
  void* args[] = {&id, copy.v};
  Call(matSetVector, mat, args);
}
inline void SetBlockFloat(void* block, int id, float val) {
  if (mpbSetFloatIcall) { mpbSetFloatIcall(block, id, val); return; }
  void* args[] = {&id, &val};
  Call(mpbSetFloat, block, args);
}
inline void SetBlockVector(void* block, int id, const Vec4Aligned& val) {
  if (mpbSetVectorIcall) { mpbSetVectorIcall(block, id, &val); return; }
  Vec4Aligned copy = val;
  void* args[] = {&id, copy.v};
  Call(mpbSetVector, block, args);
}

inline void* GetSharedMaterial(void* renderer) {
  if (!Alive(renderer)) return nullptr;
  if (rendererSharedMaterialIcall) return rendererSharedMaterialIcall(renderer);
  if (rendererSharedMaterialDirect && rendererSharedMaterial) {
    return rendererSharedMaterialDirect(renderer, rendererSharedMaterial);
  }
  if (!rendererSharedMaterial) return nullptr;
  return Call(rendererSharedMaterial, renderer);
}

inline bool GetRendererWorldBounds(void* renderer, std::array<float, 6>& out) noexcept {
  if (!Alive(renderer)) return false;
  try {
    if (rendererBoundsIcall) {
      rendererBoundsIcall(renderer, &out);
    } else if (rendererBounds) {
      out = Scalar<std::array<float, 6>>(rendererBounds, renderer);
    } else {
      return false;
    }
    for (float v : out) if (!std::isfinite(v)) return false;
    return true;
  } catch (...) {
    return false;
  }
}

inline bool CanSetSmrLocalBounds() noexcept {
  return smrLocalBoundsSetIcall != nullptr || smrLocalBoundsSet != nullptr;
}

inline bool GetSmrLocalBounds(void* smr, std::array<float, 6>& out) noexcept {
  if (!Alive(smr)) return false;
  try {
    if (smrLocalBoundsGetIcall) {
      smrLocalBoundsGetIcall(smr, &out);
    } else if (smrLocalBoundsGet) {
      out = Scalar<std::array<float, 6>>(smrLocalBoundsGet, smr);
    } else if (smrLocalBoundsGetInjected) {
      void* args[] = {out.data()};
      Call(smrLocalBoundsGetInjected, smr, args);
    } else {
      return false;
    }
    for (float v : out) if (!std::isfinite(v)) return false;
    return true;
  } catch (...) {
    return false;
  }
}

inline bool SetSmrLocalBounds(void* smr, const std::array<float, 6>& bounds) noexcept {
  if (!Alive(smr)) return false;
  try {
    if (smrLocalBoundsSetIcall) {
      smrLocalBoundsSetIcall(smr, &bounds);
      return true;
    }
    if (smrLocalBoundsSet) {
      std::array<float, 6> copy = bounds;
      void* args[] = {copy.data()};
      Call(smrLocalBoundsSet, smr, args);
      return true;
    }
  } catch (...) {}
  return false;
}

inline bool ExpandSmrLocalBounds(void* smr, float padMeters, float minExtent,
                                 std::array<float, 6>* outOrig = nullptr) noexcept {
  if (!Alive(smr) || !CanSetSmrLocalBounds()) return false;
  std::array<float, 6> b{0.f, 0.9f, 0.f, minExtent, minExtent, minExtent};
  const bool got = GetSmrLocalBounds(smr, b);
  if (outOrig && got) *outOrig = b;
  b[3] = (std::max)(std::fabs(b[3]) + padMeters, minExtent);
  b[4] = (std::max)(std::fabs(b[4]) + padMeters, minExtent);
  b[5] = (std::max)(std::fabs(b[5]) + padMeters, minExtent);
  return SetSmrLocalBounds(smr, b);
}

inline std::vector<void*> ReferenceArray(void* array) {
  std::vector<void*> out;
  size_t count = 0;
  if (!array || !ArrayLength(array, &count) || !count) return out;
  out.resize(count);
  if (!CopyRaw(reinterpret_cast<const char*>(array) + 32, out.data(), count * sizeof(void*))) {
    out.clear();
  }
  return out;
}

template <class Fn>
inline void ForEachRenderer(void* rootGo, Fn&& fn) {
  if (!Alive(rootGo) || !goGetComponentsInChildren || !rendererType.Get()) return;
  unsigned char inactive = 1;
  void* args[] = {rendererType.Get(), &inactive};
  auto objects = Ref::Make(Call(goGetComponentsInChildren, rootGo, args), false);
  size_t count = 0;
  if (!objects.Get() || !ArrayLength(objects.Get(), &count)) return;
  for (size_t i = 0; i < count; ++i) {
    void* r = nullptr;
    if (CopyRaw(reinterpret_cast<const char*>(objects.Get()) + 32 + i * sizeof(void*), &r, sizeof(r)) && r) {
      fn(r);
    }
  }
}

inline void* ComponentGo(void* comp) {
  if (!Alive(comp)) return nullptr;
  if (componentGoIcall) return componentGoIcall(comp);
  return componentGo ? Call(componentGo, comp) : nullptr;
}

inline bool ActiveInHierarchy(void* go) {
  if (!Alive(go)) return false;
  if (goActiveInHierarchyIcall) return goActiveInHierarchyIcall(go) != 0;
  if (!goActiveInHierarchy) return true;
  return Scalar<unsigned char>(goActiveInHierarchy, go) != 0;
}

inline bool IsVisible(void* renderer) {
  if (!Alive(renderer)) return false;
  if (rendererIsVisibleIcall) return rendererIsVisibleIcall(renderer);
  if (rendererIsVisible) return Scalar<unsigned char>(rendererIsVisible, renderer) != 0;
  return true;
}

inline int ShadowMode(void* renderer) {
  if (!Alive(renderer)) return 0;
  if (rendererShadowModeIcall) return rendererShadowModeIcall(renderer);
  if (rendererShadowMode) return Scalar<int>(rendererShadowMode, renderer);
  return 0;
}

inline bool IsPrimaryLodSmr(void* smr) noexcept {
  if (!Alive(smr)) return false;
  try {
    if (rendererShadowMode || rendererShadowModeIcall) {
      if (ShadowMode(smr) == 3) return false;  // ShadowsOnly proxy
    }
    if (componentGo) {
      void* go = Call(componentGo, smr);
      if (Alive(go) && !ActiveInHierarchy(go)) return false;
      if (Alive(go) && objectName) {
        std::string nm = Name(go);
        for (char& c : nm) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (nm.find("_lod1") != std::string::npos || nm.find("_lod2") != std::string::npos ||
            nm.find("_lod3") != std::string::npos || nm.find("shadowproxy") != std::string::npos) {
          return false;
        }
      }
    }
  } catch (...) {}
  return true;
}

inline void ClearCaches() noexcept {
  propertyIdCache.clear();
  internedStrings.clear();
}

inline Ref MakeSystemType(void* klass) {
  if (!klass || !il2cpp_class_get_type || !il2cpp_type_get_object) return {};
  void* t = il2cpp_class_get_type(klass);
  void* obj = t ? il2cpp_type_get_object(t) : nullptr;
  return obj ? Ref::Make(obj, false) : Ref{};
}

// Bound ONCE at the very start of Entry::InstallHooks before any subsystem hooks.
inline void Bind(void** assemblies, size_t count) noexcept {
  try {
    if (hGA && !Ref::weakHandle) {
      Ref::weakHandle = reinterpret_cast<decltype(Ref::weakHandle)>(
          GetProcAddress(hGA, "il2cpp_gchandle_new_weakref"));
    }

    objectClass       = FindClass("UnityEngine", "Object", assemblies, count);
    gameObjectClass   = FindClass("UnityEngine", "GameObject", assemblies, count);
    componentClass    = FindClass("UnityEngine", "Component", assemblies, count);
    transformClass    = FindClass("UnityEngine", "Transform", assemblies, count);
    behaviourClass    = FindClass("UnityEngine", "Behaviour", assemblies, count);
    rendererClass     = FindClass("UnityEngine", "Renderer", assemblies, count);
    meshRendererClass = FindClass("UnityEngine", "MeshRenderer", assemblies, count);
    skinnedMeshClass  = FindClass("UnityEngine", "SkinnedMeshRenderer", assemblies, count);
    meshFilterClass   = FindClass("UnityEngine", "MeshFilter", assemblies, count);
    meshClass         = FindClass("UnityEngine", "Mesh", assemblies, count);
    materialClass     = FindClass("UnityEngine", "Material", assemblies, count);
    blockClass        = FindClass("UnityEngine", "MaterialPropertyBlock", assemblies, count);
    shaderClass       = FindClass("UnityEngine", "Shader", assemblies, count);
    textureClass      = FindClass("UnityEngine", "Texture", assemblies, count);
    texture2DClass    = FindClass("UnityEngine", "Texture2D", assemblies, count);
    vec3Class         = FindClass("UnityEngine", "Vector3", assemblies, count);
    matrixClass       = FindClass("UnityEngine", "Matrix4x4", assemblies, count);
    timeClass         = FindClass("UnityEngine", "Time", assemblies, count);
    systemArrayClass  = FindClass("System", "Array", assemblies, count);

    if (il2cpp_gchandle_new) {
      rendererType    = MakeSystemType(rendererClass);
      meshFilterType  = MakeSystemType(meshFilterClass);
      skinnedMeshType = MakeSystemType(skinnedMeshClass);
      meshType        = MakeSystemType(meshClass);
      texture2DType   = MakeSystemType(texture2DClass);
      gameObjectType  = MakeSystemType(gameObjectClass);
    }

    // 1. UnityEngine.Object
    if (objectClass) {
      objectMainThread = Exact(objectClass, "CurrentThreadIsMainThread", {}, "System.Boolean", true);
      objectAlive      = Exact(objectClass, "op_Implicit", {"UnityEngine.Object"}, "System.Boolean", true);
      objectName       = Exact(objectClass, "get_name", {}, "System.String", false);
      objectInstanceId = Exact(objectClass, "GetInstanceID", {}, "System.Int32", false);
      objectInstantiate = Exact(objectClass, "Instantiate", {"UnityEngine.Object"}, "UnityEngine.Object", true);
      objectDestroy    = Exact(objectClass, "Destroy", {"UnityEngine.Object"}, "System.Void", true);
      objectDestroyImmediate = Exact(objectClass, "DestroyImmediate", {"UnityEngine.Object", "System.Boolean"}, "System.Void", true);
      objectDestroyImmediateTwoArg = (objectDestroyImmediate != nullptr);
      if (!objectDestroyImmediate) {
        objectDestroyImmediate = Exact(objectClass, "DestroyImmediate", {"UnityEngine.Object"}, "System.Void", true);
      }
      objectGetHideFlags = Exact(objectClass, "get_hideFlags", {}, "UnityEngine.HideFlags", false);
      objectSetHideFlags = Exact(objectClass, "set_hideFlags", {"UnityEngine.HideFlags"}, "System.Void", false);

      if (il2cpp_class_get_fields && il2cpp_field_get_name && il2cpp_field_get_flags && il2cpp_field_get_type) {
        void* fit = nullptr;
        while (auto f = il2cpp_class_get_fields(objectClass, &fit)) {
          auto fn = il2cpp_field_get_name(f);
          if (!fn || std::strcmp(fn, "m_CachedPtr") != 0) continue;
          if (il2cpp_field_get_flags(f) & 0x10) continue;
          auto ft = il2cpp_type_get_name(il2cpp_field_get_type(f));
          const bool ok = ft && std::strcmp(ft, "System.IntPtr") == 0;
          if (ft) il2cpp_free((void*)ft);
          if (ok) {
            cachedPtrField = f;
            if (il2cpp_field_get_offset) {
              const size_t off = il2cpp_field_get_offset(f);
              if (off >= 2 * sizeof(void*) && off <= 64) cachedPtrOffset = off;
            }
            break;
          }
        }
      }
    }

    // 2. UnityEngine.GameObject
    if (gameObjectClass) {
      goCtor                    = Exact(gameObjectClass, ".ctor", {"System.String"}, "System.Void", false);
      goTransform               = Exact(gameObjectClass, "get_transform", {}, "UnityEngine.Transform", false);
      goSetActive               = Exact(gameObjectClass, "SetActive", {"System.Boolean"}, "System.Void", false);
      goActiveSelf              = Exact(gameObjectClass, "get_activeSelf", {}, "System.Boolean", false);
      goActiveInHierarchy       = Exact(gameObjectClass, "get_activeInHierarchy", {}, "System.Boolean", false);
      goGetLayer                = Exact(gameObjectClass, "get_layer", {}, "System.Int32", false);
      goSetLayer                = Exact(gameObjectClass, "set_layer", {"System.Int32"}, "System.Void", false);
      goGetComponent            = Exact(gameObjectClass, "GetComponent", {"System.Type"}, "UnityEngine.Component", false);
      goGetComponents           = Exact(gameObjectClass, "GetComponents", {"System.Type"}, "UnityEngine.Component[]", false);
      goGetComponentsInChildren = Exact(gameObjectClass, "GetComponentsInChildren", {"System.Type", "System.Boolean"}, "UnityEngine.Component[]", false);
      goActiveSelfIcall         = ResolveIcall<decltype(goActiveSelfIcall)>("UnityEngine.GameObject::get_activeSelf()", "UnityEngine.GameObject::get_activeSelf");
      goActiveInHierarchyIcall  = ResolveIcall<decltype(goActiveInHierarchyIcall)>("UnityEngine.GameObject::get_activeInHierarchy()", "UnityEngine.GameObject::get_activeInHierarchy");
      goGetLayerIcall           = ResolveIcall<decltype(goGetLayerIcall)>("UnityEngine.GameObject::get_layer()", "UnityEngine.GameObject::get_layer");
      goTransformIcall          = ResolveIcall<decltype(goTransformIcall)>("UnityEngine.GameObject::get_transform()", "UnityEngine.GameObject::get_transform");
    }

    // 3. UnityEngine.Component
    if (componentClass) {
      componentGo           = Exact(componentClass, "get_gameObject", {}, "UnityEngine.GameObject", false);
      componentTransform    = Exact(componentClass, "get_transform", {}, "UnityEngine.Transform", false);
      componentGoIcall      = ResolveIcall<decltype(componentGoIcall)>("UnityEngine.Component::get_gameObject()", "UnityEngine.Component::get_gameObject");
      componentTransformIcall = ResolveIcall<decltype(componentTransformIcall)>("UnityEngine.Component::get_transform()", "UnityEngine.Component::get_transform");
      componentGetComponent = Exact(componentClass, "GetComponent", {"System.Type"}, "UnityEngine.Component", false);
      componentGetComponentInParent = Exact(componentClass, "GetComponentInParent", {"System.Type", "System.Boolean"}, "UnityEngine.Component", false);
      componentGetComponentInParentTwoArg = (componentGetComponentInParent != nullptr);
      if (!componentGetComponentInParent) {
        componentGetComponentInParent = Exact(componentClass, "GetComponentInParent", {"System.Type"}, "UnityEngine.Component", false);
      }
    }

    // 4. UnityEngine.Transform
    if (transformClass) {
      trGetParent     = Exact(transformClass, "get_parent", {}, "UnityEngine.Transform", false);
      trSetParent     = Exact(transformClass, "SetParent", {"UnityEngine.Transform", "System.Boolean"}, "System.Void", false);
      trIsChildOf     = Exact(transformClass, "IsChildOf", {"UnityEngine.Transform"}, "System.Boolean", false);
      trChildCount    = Exact(transformClass, "get_childCount", {}, "System.Int32", false);
      trGetChild      = Exact(transformClass, "GetChild", {"System.Int32"}, "UnityEngine.Transform", false);
      trFind          = Exact(transformClass, "Find", {"System.String"}, "UnityEngine.Transform", false);
      trLocalPosGet   = Exact(transformClass, "get_localPosition", {}, "UnityEngine.Vector3", false);
      trLocalPosSet   = Exact(transformClass, "set_localPosition", {"UnityEngine.Vector3"}, "System.Void", false);
      trLocalRotGet   = Exact(transformClass, "get_localRotation", {}, "UnityEngine.Quaternion", false);
      trLocalRotSet   = Exact(transformClass, "set_localRotation", {"UnityEngine.Quaternion"}, "System.Void", false);
      trLocalScaleGet = Exact(transformClass, "get_localScale", {}, "UnityEngine.Vector3", false);
      trLocalScaleSet = Exact(transformClass, "set_localScale", {"UnityEngine.Vector3"}, "System.Void", false);
      trWorldPosGet   = Exact(transformClass, "get_position", {}, "UnityEngine.Vector3", false);
      trWorldPosSet   = Exact(transformClass, "set_position", {"UnityEngine.Vector3"}, "System.Void", false);
      trWorldRotGet   = Exact(transformClass, "get_rotation", {}, "UnityEngine.Quaternion", false);
      trWorldRotSet   = Exact(transformClass, "set_rotation", {"UnityEngine.Quaternion"}, "System.Void", false);
      trLossyScale    = Exact(transformClass, "get_lossyScale", {}, "UnityEngine.Vector3", false);
      trLocalToWorld  = Exact(transformClass, "get_localToWorldMatrix", {}, "UnityEngine.Matrix4x4", false);
      trWorldToLocal  = Exact(transformClass, "get_worldToLocalMatrix", {}, "UnityEngine.Matrix4x4", false);

      trGetParentIcall      = ResolveIcall<decltype(trGetParentIcall)>("UnityEngine.Transform::GetParent()", "UnityEngine.Transform::GetParent");
      trLocalPosGetIcall    = ResolveIcall<decltype(trLocalPosGetIcall)>("UnityEngine.Transform::get_localPosition_Injected(UnityEngine.Vector3&)", "UnityEngine.Transform::get_localPosition_Injected");
      trLocalPosSetIcall    = ResolveIcall<decltype(trLocalPosSetIcall)>("UnityEngine.Transform::set_localPosition_Injected(UnityEngine.Vector3&)", "UnityEngine.Transform::set_localPosition_Injected");
      trLocalRotGetIcall    = ResolveIcall<decltype(trLocalRotGetIcall)>("UnityEngine.Transform::get_localRotation_Injected(UnityEngine.Quaternion&)", "UnityEngine.Transform::get_localRotation_Injected");
      trLocalRotSetIcall    = ResolveIcall<decltype(trLocalRotSetIcall)>("UnityEngine.Transform::set_localRotation_Injected(UnityEngine.Quaternion&)", "UnityEngine.Transform::set_localRotation_Injected");
      trLocalScaleGetIcall  = ResolveIcall<decltype(trLocalScaleGetIcall)>("UnityEngine.Transform::get_localScale_Injected(UnityEngine.Vector3&)", "UnityEngine.Transform::get_localScale_Injected");
      trLocalScaleSetIcall  = ResolveIcall<decltype(trLocalScaleSetIcall)>("UnityEngine.Transform::set_localScale_Injected(UnityEngine.Vector3&)", "UnityEngine.Transform::set_localScale_Injected");
      trSetLocalPosRotIcall = ResolveIcall<decltype(trSetLocalPosRotIcall)>("UnityEngine.Transform::SetLocalPositionAndRotation_Injected(UnityEngine.Vector3&,UnityEngine.Quaternion&)", "UnityEngine.Transform::SetLocalPositionAndRotation_Injected");
      trWorldPosGetIcall    = ResolveIcall<decltype(trWorldPosGetIcall)>("UnityEngine.Transform::get_position_Injected(UnityEngine.Vector3&)", "UnityEngine.Transform::get_position_Injected");
      trWorldPosSetIcall    = ResolveIcall<decltype(trWorldPosSetIcall)>("UnityEngine.Transform::set_position_Injected(UnityEngine.Vector3&)", "UnityEngine.Transform::set_position_Injected");
      trWorldRotGetIcall    = ResolveIcall<decltype(trWorldRotGetIcall)>("UnityEngine.Transform::get_rotation_Injected(UnityEngine.Quaternion&)", "UnityEngine.Transform::get_rotation_Injected");
      trWorldRotSetIcall    = ResolveIcall<decltype(trWorldRotSetIcall)>("UnityEngine.Transform::set_rotation_Injected(UnityEngine.Quaternion&)", "UnityEngine.Transform::set_rotation_Injected");
      trSetWorldPosRotIcall = ResolveIcall<decltype(trSetWorldPosRotIcall)>("UnityEngine.Transform::SetPositionAndRotation_Injected(UnityEngine.Vector3&,UnityEngine.Quaternion&)", "UnityEngine.Transform::SetPositionAndRotation_Injected");
      trLossyScaleIcall     = ResolveIcall<decltype(trLossyScaleIcall)>("UnityEngine.Transform::get_lossyScale_Injected(UnityEngine.Vector3&)", "UnityEngine.Transform::get_lossyScale_Injected");
      trLocalToWorldIcall   = ResolveIcall<decltype(trLocalToWorldIcall)>("UnityEngine.Transform::get_localToWorldMatrix_Injected(UnityEngine.Matrix4x4&)", "UnityEngine.Transform::get_localToWorldMatrix_Injected");
      trWorldToLocalIcall   = ResolveIcall<decltype(trWorldToLocalIcall)>("UnityEngine.Transform::get_worldToLocalMatrix_Injected(UnityEngine.Matrix4x4&)", "UnityEngine.Transform::get_worldToLocalMatrix_Injected");
    }

    // 5. UnityEngine.Renderer
    if (rendererClass) {
      rendererEnabledGet           = Exact(rendererClass, "get_enabled", {}, "System.Boolean", false);
      rendererForceOffGet          = Exact(rendererClass, "get_forceRenderingOff", {}, "System.Boolean", false);
      rendererForceOffSet          = Exact(rendererClass, "set_forceRenderingOff", {"System.Boolean"}, "System.Void", false);
      rendererIsVisible            = Exact(rendererClass, "get_isVisible", {}, "System.Boolean", false);
      rendererShadowMode           = Exact(rendererClass, "get_shadowCastingMode", {}, "UnityEngine.Rendering.ShadowCastingMode", false);
      rendererSharedMaterial       = Exact(rendererClass, "get_sharedMaterial", {}, "UnityEngine.Material", false);
      rendererSetSharedMaterial    = Exact(rendererClass, "set_sharedMaterial", {"UnityEngine.Material"}, "System.Void", false);
      rendererSharedMaterials      = Exact(rendererClass, "get_sharedMaterials", {}, "UnityEngine.Material[]", false);
      rendererSetSharedMaterials   = Exact(rendererClass, "set_sharedMaterials", {"UnityEngine.Material[]"}, "System.Void", false);
      rendererBounds               = Exact(rendererClass, "get_bounds", {}, "UnityEngine.Bounds", false);
      rendererGetPropBlockSlot     = Exact(rendererClass, "GetPropertyBlock", {"UnityEngine.MaterialPropertyBlock", "System.Int32"}, "System.Void", false);
      rendererGetPropBlockGlobal   = Exact(rendererClass, "GetPropertyBlock", {"UnityEngine.MaterialPropertyBlock"}, "System.Void", false);
      rendererRenderingLayerMaskGet = Exact(rendererClass, "get_renderingLayerMask", {}, "System.UInt32", false);
      rendererRenderingLayerMaskSet = Exact(rendererClass, "set_renderingLayerMask", {"System.UInt32"}, "System.Void", false);
      rendererIsVisibleIcall       = ResolveIcall<decltype(rendererIsVisibleIcall)>("UnityEngine.Renderer::get_isVisible()", "UnityEngine.Renderer::get_isVisible");
      rendererShadowModeIcall      = ResolveIcall<decltype(rendererShadowModeIcall)>("UnityEngine.Renderer::get_shadowCastingMode()", "UnityEngine.Renderer::get_shadowCastingMode");
      rendererBoundsIcall          = ResolveIcall<decltype(rendererBoundsIcall)>("UnityEngine.Renderer::get_bounds_Injected(UnityEngine.Bounds&)", "UnityEngine.Renderer::get_bounds_Injected");
    }

    // 6. UnityEngine.SkinnedMeshRenderer & MeshFilter
    if (skinnedMeshClass) {
      smrSharedMeshGet          = Exact(skinnedMeshClass, "get_sharedMesh", {}, "UnityEngine.Mesh", false);
      smrSharedMeshSet          = Exact(skinnedMeshClass, "set_sharedMesh", {"UnityEngine.Mesh"}, "System.Void", false);
      smrBonesGet               = Exact(skinnedMeshClass, "get_bones", {}, "UnityEngine.Transform[]", false);
      smrBonesSet               = Exact(skinnedMeshClass, "set_bones", {"UnityEngine.Transform[]"}, "System.Void", false);
      smrRootBoneGet            = Exact(skinnedMeshClass, "get_rootBone", {}, "UnityEngine.Transform", false);
      smrRootBoneSet            = Exact(skinnedMeshClass, "set_rootBone", {"UnityEngine.Transform"}, "System.Void", false);
      smrSkinningRootGet        = Exact(skinnedMeshClass, "get_skinningRoot", {}, "UnityEngine.Transform", false);
      smrSkinningRootSet        = Exact(skinnedMeshClass, "set_skinningRoot", {"UnityEngine.Transform"}, "System.Void", false);
      smrLocalBoundsGet         = Exact(skinnedMeshClass, "get_localBounds", {}, "UnityEngine.Bounds", false);
      if (!smrLocalBoundsGet && rendererClass)
        smrLocalBoundsGet       = Exact(rendererClass, "get_localBounds", {}, "UnityEngine.Bounds", false);
      smrLocalBoundsGetInjected = Exact(skinnedMeshClass, "get_localBounds_Injected", {"UnityEngine.Bounds&"}, "System.Void", false);
      if (!smrLocalBoundsGetInjected && rendererClass)
        smrLocalBoundsGetInjected = Exact(rendererClass, "get_localBounds_Injected", {"UnityEngine.Bounds&"}, "System.Void", false);
      smrLocalBoundsSet         = Exact(skinnedMeshClass, "set_localBounds", {"UnityEngine.Bounds"}, "System.Void", false);
      if (!smrLocalBoundsSet)
        smrLocalBoundsSet       = Exact(skinnedMeshClass, "set_localBounds_Injected", {"UnityEngine.Bounds&"}, "System.Void", false);
      if (!smrLocalBoundsSet && rendererClass) {
        smrLocalBoundsSet       = Exact(rendererClass, "set_localBounds", {"UnityEngine.Bounds"}, "System.Void", false);
        if (!smrLocalBoundsSet)
          smrLocalBoundsSet     = Exact(rendererClass, "set_localBounds_Injected", {"UnityEngine.Bounds&"}, "System.Void", false);
      }
      smrLocalBoundsGetIcall    = ResolveIcall<decltype(smrLocalBoundsGetIcall)>(
          "UnityEngine.SkinnedMeshRenderer::get_localBounds_Injected(UnityEngine.Bounds&)",
          "UnityEngine.Renderer::get_localBounds_Injected(UnityEngine.Bounds&)");
      smrLocalBoundsSetIcall    = ResolveIcall<decltype(smrLocalBoundsSetIcall)>(
          "UnityEngine.SkinnedMeshRenderer::set_localBounds_Injected(UnityEngine.Bounds&)",
          "UnityEngine.Renderer::set_localBounds_Injected(UnityEngine.Bounds&)");
      smrUpdateWhenOffscreenGet = Exact(skinnedMeshClass, "get_updateWhenOffscreen", {}, "System.Boolean", false);
      smrUpdateWhenOffscreenSet = Exact(skinnedMeshClass, "set_updateWhenOffscreen", {"System.Boolean"}, "System.Void", false);
      smrGetWeight              = Exact(skinnedMeshClass, "GetBlendShapeWeight", {"System.Int32"}, "System.Single", false);
      smrSetWeight              = Exact(skinnedMeshClass, "SetBlendShapeWeight", {"System.Int32", "System.Single"}, "System.Void", false);
      smrGetWeightIcall         = ResolveIcall<decltype(smrGetWeightIcall)>("UnityEngine.SkinnedMeshRenderer::GetBlendShapeWeight(System.Int32)");
      smrSetWeightIcall         = ResolveIcall<decltype(smrSetWeightIcall)>("UnityEngine.SkinnedMeshRenderer::SetBlendShapeWeight(System.Int32,System.Single)");
    }
    if (meshFilterClass) {
      meshFilterSharedMeshGet = Exact(meshFilterClass, "get_sharedMesh", {}, "UnityEngine.Mesh", false);
      meshFilterSharedMeshSet = Exact(meshFilterClass, "set_sharedMesh", {"UnityEngine.Mesh"}, "System.Void", false);
      meshFilterSharedMeshGetIcall = ResolveIcall<decltype(meshFilterSharedMeshGetIcall)>(
          "UnityEngine.MeshFilter::get_sharedMesh()", "UnityEngine.MeshFilter::get_sharedMesh");
    }
    rendererSharedMaterialIcall = ResolveIcall<decltype(rendererSharedMaterialIcall)>(
        "UnityEngine.Renderer::GetSharedMaterial()", "UnityEngine.Renderer::GetSharedMaterial");
    if (!rendererSharedMaterialIcall && rendererSharedMaterial) {
      void* directPtr = *reinterpret_cast<void**>(rendererSharedMaterial);
      if (directPtr) rendererSharedMaterialDirect = reinterpret_cast<decltype(rendererSharedMaterialDirect)>(directPtr);
    }

    // 7. UnityEngine.Mesh
    if (meshClass) {
      meshVertexCount    = Exact(meshClass, "get_vertexCount", {}, "System.Int32", false);
      meshVertices       = Exact(meshClass, "get_vertices", {}, "UnityEngine.Vector3[]", false);
      meshNormals        = Exact(meshClass, "get_normals", {}, "UnityEngine.Vector3[]", false);
      meshTangents       = Exact(meshClass, "get_tangents", {}, "UnityEngine.Vector4[]", false);
      meshBindPoses      = Exact(meshClass, "get_bindposes", {}, "UnityEngine.Matrix4x4[]", false);
      meshBoneWeights    = Exact(meshClass, "get_boneWeights", {}, "UnityEngine.BoneWeight[]", false);
      meshIndicesImpl    = Exact(meshClass, "GetIndicesImpl", {"System.Int32", "System.Boolean"}, "System.Int32[]", false);
      meshBounds         = Exact(meshClass, "get_bounds", {}, "UnityEngine.Bounds", false);
      meshIsReadable     = Exact(meshClass, "get_isReadable", {}, "System.Boolean", false);
      meshShapeCount     = Exact(meshClass, "get_blendShapeCount", {}, "System.Int32", false);
      meshShapeName      = Exact(meshClass, "GetBlendShapeName", {"System.Int32"}, "System.String", false);
      meshFrameCount     = Exact(meshClass, "GetBlendShapeFrameCount", {"System.Int32"}, "System.Int32", false);
      meshFrameWeight    = Exact(meshClass, "GetBlendShapeFrameWeight", {"System.Int32", "System.Int32"}, "System.Single", false);
      meshFrameVertices  = Exact(meshClass, "GetBlendShapeFrameVertices", {"System.Int32", "System.Int32", "UnityEngine.Vector3[]", "UnityEngine.Vector3[]", "UnityEngine.Vector3[]"}, "System.Void", false);
      meshClearBlendShapes = Exact(meshClass, "ClearBlendShapes", {}, "System.Void", false);
      if (!meshClearBlendShapes) {
        meshClearBlendShapesIcall = ResolveIcall<decltype(meshClearBlendShapesIcall)>(
            "UnityEngine.Mesh::ClearBlendShapes()", "UnityEngine.Mesh::ClearBlendShapes");
      }
      meshSetChannel     = Exact(meshClass, "SetSizedNativeArrayForChannel",
                                 {"UnityEngine.Rendering.VertexAttribute", "UnityEngine.Rendering.VertexAttributeFormat",
                                  "System.Int32", "System.IntPtr", "System.Int32", "System.Int32",
                                  "System.Int32", "UnityEngine.Rendering.MeshUpdateFlags"}, "System.Void", false);
      meshRecalcBounds   = Exact(meshClass, "RecalculateBounds", {}, "System.Void", false);
    }

    // 8. UnityEngine.Material
    if (materialClass) {
      matShaderGet         = Exact(materialClass, "get_shader", {}, "UnityEngine.Shader", false);
      matShaderSet         = Exact(materialClass, "set_shader", {"UnityEngine.Shader"}, "System.Void", false);
      matRenderQueueGet    = Exact(materialClass, "get_renderQueue", {}, "System.Int32", false);
      matRenderQueueSet    = Exact(materialClass, "set_renderQueue", {"System.Int32"}, "System.Void", false);
      matCopyProperties    = Exact(materialClass, "CopyPropertiesFromMaterial", {"UnityEngine.Material"}, "System.Void", false);
      matGetTag            = Exact(materialClass, "GetTag", {"System.String", "System.Boolean"}, "System.String", false);
      matGetTagWithDefault = false;
      if (!matGetTag) {
        matGetTag = Exact(materialClass, "GetTag", {"System.String", "System.Boolean", "System.String"}, "System.String", false);
        matGetTagWithDefault = (matGetTag != nullptr);
      }
      matHasPropertyByName = Exact(materialClass, "HasProperty", {"System.String"}, "System.Boolean", false);
      matHasPropertyById   = Exact(materialClass, "HasProperty", {"System.Int32"}, "System.Boolean", false);
      matSetFloat          = Exact(materialClass, "SetFloat", {"System.Int32", "System.Single"}, "System.Void", false);
      matSetVector         = Exact(materialClass, "SetVector", {"System.Int32", "UnityEngine.Vector4"}, "System.Void", false);
      matSetColor          = Exact(materialClass, "SetColor", {"System.Int32", "UnityEngine.Color"}, "System.Void", false);
      matSetTexture        = Exact(materialClass, "SetTexture", {"System.Int32", "UnityEngine.Texture"}, "System.Void", false);
      matGetFloat          = Exact(materialClass, "GetFloat", {"System.Int32"}, "System.Single", false);
      matGetVector         = Exact(materialClass, "GetVector", {"System.Int32"}, "UnityEngine.Vector4", false);
      if (!matGetVector) matGetVector = Exact(materialClass, "GetColorImpl", {"System.Int32"}, "UnityEngine.Color", false);
      matGetColor          = Exact(materialClass, "GetColor", {"System.Int32"}, "UnityEngine.Color", false);
      if (!matGetColor) matGetColor = Exact(materialClass, "GetColorImpl", {"System.Int32"}, "UnityEngine.Color", false);
      matEnableKeyword     = Exact(materialClass, "EnableKeyword", {"System.String"}, "System.Void", false);
      matDisableKeyword    = Exact(materialClass, "DisableKeyword", {"System.String"}, "System.Void", false);
      matIsKeywordEnabled  = Exact(materialClass, "IsKeywordEnabled", {"System.String"}, "System.Boolean", false);
      matPassCount         = Exact(materialClass, "get_passCount", {}, "System.Int32", false);
      matGetPassName       = Exact(materialClass, "GetPassName", {"System.Int32"}, "System.String", false);
      matFindPass          = Exact(materialClass, "FindPass", {"System.String"}, "System.Int32", false);
      matGetPassEnabled    = Exact(materialClass, "GetShaderPassEnabled", {"System.String"}, "System.Boolean", false);
      matSetPassEnabled    = Exact(materialClass, "SetShaderPassEnabled", {"System.String", "System.Boolean"}, "System.Void", false);
      matPassCountIcall      = ResolveIcall<decltype(matPassCountIcall)>("UnityEngine.Material::get_passCount()", "UnityEngine.Material::get_passCount");
      matGetPassNameIcall    = ResolveIcall<decltype(matGetPassNameIcall)>("UnityEngine.Material::GetPassName(System.Int32)", "UnityEngine.Material::GetPassName");
      matGetPassEnabledIcall = ResolveIcall<decltype(matGetPassEnabledIcall)>("UnityEngine.Material::GetShaderPassEnabled(System.String)", "UnityEngine.Material::GetShaderPassEnabled");
      matSetPassEnabledIcall = ResolveIcall<decltype(matSetPassEnabledIcall)>("UnityEngine.Material::SetShaderPassEnabled(System.String,System.Boolean)", "UnityEngine.Material::SetShaderPassEnabled");

      matHasPropertyIdIcall    = ResolveIcall<decltype(matHasPropertyIdIcall)>("UnityEngine.Material::HasProperty(System.Int32)");
      matGetFloatIcall         = ResolveIcall<decltype(matGetFloatIcall)>("UnityEngine.Material::GetFloatImpl(System.Int32)", "UnityEngine.Material::GetFloatImpl");
      matGetVectorIcall        = ResolveIcall<decltype(matGetVectorIcall)>("UnityEngine.Material::GetVectorImpl_Injected(System.Int32,UnityEngine.Vector4&)", "UnityEngine.Material::GetVectorImpl_Injected");
      matGetColorIcall         = ResolveIcall<decltype(matGetColorIcall)>("UnityEngine.Material::GetColorImpl_Injected(System.Int32,UnityEngine.Color&)", "UnityEngine.Material::GetColorImpl_Injected");
      if (!matGetVectorIcall && matGetColorIcall) {
        // Unity's Material.GetVector(int) delegates directly to GetColorImpl_Injected (both are 16-byte float[4]).
        matGetVectorIcall = reinterpret_cast<decltype(matGetVectorIcall)>(matGetColorIcall);
      }
      matIsKeywordEnabledIcall = ResolveIcall<decltype(matIsKeywordEnabledIcall)>("UnityEngine.Material::IsKeywordEnabled(System.String)");
      matSetFloatIcall         = ResolveIcall<decltype(matSetFloatIcall)>("UnityEngine.Material::SetFloatImpl(System.Int32,System.Single)", "UnityEngine.Material::SetFloatImpl");
      matSetVectorIcall        = ResolveIcall<decltype(matSetVectorIcall)>("UnityEngine.Material::SetVectorImpl_Injected(System.Int32,UnityEngine.Vector4&)", "UnityEngine.Material::SetVectorImpl_Injected");
    }
    if (auto kwClass = FindClass("UnityEngine.Rendering", "LocalKeyword", assemblies, count)) {
      localKwIndex = Exact(kwClass, "GetShaderKeywordIndex", {"UnityEngine.Shader", "System.String"}, "System.UInt32", true);
      localKwCount = Exact(kwClass, "GetShaderKeywordCount", {"UnityEngine.Shader"}, "System.UInt32", true);
    }

    // 9. UnityEngine.MaterialPropertyBlock
    if (blockClass) {
      mpbCtor       = Exact(blockClass, ".ctor", {}, "System.Void", false);
      mpbCopyFrom   = Exact(blockClass, "CopyFrom", {"UnityEngine.MaterialPropertyBlock"}, "System.Void", false);
      mpbClear      = Exact(blockClass, "Clear", {}, "System.Void", false);
      mpbIsEmpty    = Exact(blockClass, "get_isEmpty", {}, "System.Boolean", false);
      mpbSetFloat   = Exact(blockClass, "SetFloat", {"System.Int32", "System.Single"}, "System.Void", false);
      mpbSetVector  = Exact(blockClass, "SetVector", {"System.Int32", "UnityEngine.Vector4"}, "System.Void", false);
      mpbSetColor   = Exact(blockClass, "SetColor", {"System.Int32", "UnityEngine.Color"}, "System.Void", false);
      mpbSetTexture = Exact(blockClass, "SetTexture", {"System.Int32", "UnityEngine.Texture"}, "System.Void", false);
      mpbHasVector  = Exact(blockClass, "HasVector", {"System.Int32"}, "System.Boolean", false);
      if (!mpbHasVector) mpbHasVector = Exact(blockClass, "HasVectorImpl", {"System.Int32"}, "System.Boolean", false);
      mpbGetVector  = Exact(blockClass, "GetVector", {"System.Int32"}, "UnityEngine.Vector4", false);
      if (!mpbGetVector) mpbGetVector = Exact(blockClass, "GetVectorImpl", {"System.Int32"}, "UnityEngine.Vector4", false);

      mpbIsEmptyIcall   = ResolveIcall<decltype(mpbIsEmptyIcall)>("UnityEngine.MaterialPropertyBlock::get_isEmpty()", "UnityEngine.MaterialPropertyBlock::get_isEmpty");
      mpbHasFloatIcall  = ResolveIcall<decltype(mpbHasFloatIcall)>("UnityEngine.MaterialPropertyBlock::HasFloatImpl(System.Int32)", "UnityEngine.MaterialPropertyBlock::HasFloatImpl");
      mpbGetFloatIcall  = ResolveIcall<decltype(mpbGetFloatIcall)>("UnityEngine.MaterialPropertyBlock::GetFloatImpl(System.Int32)", "UnityEngine.MaterialPropertyBlock::GetFloatImpl");
      mpbHasVectorIcall = ResolveIcall<decltype(mpbHasVectorIcall)>("UnityEngine.MaterialPropertyBlock::HasVectorImpl(System.Int32)", "UnityEngine.MaterialPropertyBlock::HasVectorImpl");
      mpbGetVectorIcall = ResolveIcall<decltype(mpbGetVectorIcall)>("UnityEngine.MaterialPropertyBlock::GetVectorImpl_Injected(System.Int32,UnityEngine.Vector4&)", "UnityEngine.MaterialPropertyBlock::GetVectorImpl_Injected");
      mpbGetColorIcall  = ResolveIcall<decltype(mpbGetColorIcall)>("UnityEngine.MaterialPropertyBlock::GetColorImpl_Injected(System.Int32,UnityEngine.Color&)", "UnityEngine.MaterialPropertyBlock::GetColorImpl_Injected");
      mpbSetFloatIcall  = ResolveIcall<decltype(mpbSetFloatIcall)>("UnityEngine.MaterialPropertyBlock::SetFloatImpl(System.Int32,System.Single)", "UnityEngine.MaterialPropertyBlock::SetFloatImpl");
      mpbSetVectorIcall = ResolveIcall<decltype(mpbSetVectorIcall)>("UnityEngine.MaterialPropertyBlock::SetVectorImpl_Injected(System.Int32,UnityEngine.Vector4&)", "UnityEngine.MaterialPropertyBlock::SetVectorImpl_Injected");
    }

    // 10. UnityEngine.Shader, Time, Behaviour, System.Array
    if (shaderClass) {
      shaderPropertyToId = Exact(shaderClass, "PropertyToID", {"System.String"}, "System.Int32", true);
      shaderFind         = Exact(shaderClass, "Find", {"System.String"}, "UnityEngine.Shader", true);
      shaderIsSupported  = Exact(shaderClass, "get_isSupported", {}, "System.Boolean", false);
    }
    if (timeClass) {
      timeFrameCount             = Exact(timeClass, "get_frameCount", {}, "System.Int32", true);
      timeDeltaTime              = Exact(timeClass, "get_deltaTime", {}, "System.Single", true);
      timeUnscaledDeltaTime      = Exact(timeClass, "get_unscaledDeltaTime", {}, "System.Single", true);
      timeFrameCountIcall        = ResolveIcall<decltype(timeFrameCountIcall)>("UnityEngine.Time::get_frameCount()");
      timeUnscaledDeltaTimeIcall = ResolveIcall<decltype(timeUnscaledDeltaTimeIcall)>("UnityEngine.Time::get_unscaledDeltaTime()");
    }
    if (behaviourClass) {
      behaviourEnabledGet         = Exact(behaviourClass, "get_enabled", {}, "System.Boolean", false);
      behaviourEnabledSet         = Exact(behaviourClass, "set_enabled", {"System.Boolean"}, "System.Void", false);
      behaviourIsActiveAndEnabled = Exact(behaviourClass, "get_isActiveAndEnabled", {}, "System.Boolean", false);
    }
    if (systemArrayClass) {
      arraySetValue = Exact(systemArrayClass, "SetValue", {"System.Object", "System.Int32"}, "System.Void", false);
      arrayClone    = Exact(systemArrayClass, "Clone", {}, "System.Object", false);
    }

    bound = true;
    Log("[UNITY-API-READY] cachedPtr=%d(off=%zu) trFast=%d matFast=%d mpbFast=%d",
        int(cachedPtrField != nullptr), cachedPtrOffset,
        int(trLocalPosGetIcall != nullptr && trWorldPosGetIcall != nullptr),
        int(matGetFloatIcall != nullptr && matGetVectorIcall != nullptr),
        int(mpbIsEmptyIcall != nullptr && mpbHasVectorIcall != nullptr));
  } catch (const std::exception& e) {
    Log("[UNITY-API-GAP] bind=%s", e.what());
  }
}

// Hit-only ownership root index (main thread): records only GameObjects and their
// parent chain that actually had an EFF mod, compositor layer, effect, cloth, pose,
// surface rule, or stage/animation attached. Unmatched props/trees/enemies bypass
// O(N) RootContains & GetComponentsInChildren<Renderer>(true) on release & InitAll!
inline std::unordered_map<void*, Ref> engagedRoots;
inline bool engagedRootsOverflow = false;
inline std::unordered_map<void*, Ref> detachableHelperRoots;
inline bool detachableHelperRootsOverflow = false;

inline void MarkHierarchySet(std::unordered_map<void*, Ref>& map, bool& overflow, void* go) noexcept {
  if (!go || overflow || !managedAlive.load(std::memory_order_relaxed) || !Ref::weakHandle) return;
  try {
    // O(1) fast-out when go is already live-tracked (its ancestor chain was marked on first insert).
    if (auto it = map.find(go); it != map.end() && it->second.Get() == go) return;
    auto insertOne = [&](void* obj) {
      if (!obj || overflow) return;
      auto it = map.find(obj);
      if (it != map.end()) {
        if (it->second.Get() != obj) it->second = Ref::Make(obj, true);
        return;
      }
      if (map.size() >= 32768) { overflow = true; return; }
      map.emplace(obj, Ref::Make(obj, true));
    };
    insertOne(go);
    // Walk up to 6 parent levels so renderers nested inside character/NPC/helper hierarchies
    // always mark their m_model / EntityRenderHelper owner root without climbing into world pools.
    if (!goTransform || (!trGetParentIcall && !trGetParent) || !componentGo) return;
    void* tr = Call(goTransform, go);
    for (int depth = 0; depth < 6 && Alive(tr); ++depth) {
      void* parentTr = trGetParentIcall ? trGetParentIcall(tr) : Call(trGetParent, tr);
      if (!Alive(parentTr)) break;
      void* parentGo = Call(componentGo, parentTr);
      if (Alive(parentGo)) insertOne(parentGo);
      tr = parentTr;
    }
  } catch (...) {}
}

inline void PruneDeadEngagedRoots() noexcept {
  for (auto it = engagedRoots.begin(); it != engagedRoots.end();) {
    if (it->second.Get() != it->first || !Alive(it->first)) it = engagedRoots.erase(it);
    else ++it;
  }
  engagedRootsOverflow = engagedRoots.size() >= 32768;
  for (auto it = detachableHelperRoots.begin(); it != detachableHelperRoots.end();) {
    if (it->second.Get() != it->first || !Alive(it->first)) it = detachableHelperRoots.erase(it);
    else ++it;
  }
  detachableHelperRootsOverflow = detachableHelperRoots.size() >= 32768;
}

inline bool InheritsClass(void* obj, void* targetClass) noexcept {
  if (!obj || !targetClass || !il2cpp_object_get_class || !il2cpp_class_get_parent) return false;
  void* k = il2cpp_object_get_class(obj);
  for (unsigned depth = 0; k && depth < 32; ++depth, k = il2cpp_class_get_parent(k)) {
    if (k == targetClass) return true;
  }
  return false;
}
inline bool IsComponent(void* obj) noexcept {
  if (!obj) return false;
  if (componentClass && il2cpp_object_get_class && il2cpp_class_get_parent) {
    return InheritsClass(obj, componentClass);
  }
  return true;
}
inline void MarkEngagedObject(void* go) noexcept {
  MarkHierarchySet(engagedRoots, engagedRootsOverflow, go);
}
inline void MarkEngagedComponent(void* comp) noexcept {
  if (!comp || !componentGo || !IsComponent(comp) || !Alive(comp)) return;
  try {
    if (void* go = Call(componentGo, comp); Alive(go)) MarkEngagedObject(go);
  } catch (...) {}
}
inline bool IsEngagedRoot(void* root) noexcept {
  return root && (engagedRootsOverflow || engagedRoots.count(root) != 0);
}
inline void MarkDetachableHelperComponent(void* comp) noexcept {
  if (!comp || !componentGo || detachableHelperRootsOverflow || !IsComponent(comp) || !Alive(comp)) return;
  try {
    if (void* go = Call(componentGo, comp); Alive(go))
      MarkHierarchySet(detachableHelperRoots, detachableHelperRootsOverflow, go);
  } catch (...) {}
}
inline bool IsDetachableHelperRoot(void* go) noexcept {
  return go && (detachableHelperRootsOverflow || detachableHelperRoots.count(go) != 0);
}
inline bool HasAnyDetachableHelperRoots() noexcept {
  return detachableHelperRootsOverflow || !detachableHelperRoots.empty();
}

// Tracks raw root keys currently being pruned via ReleaseKind::DeadKeyPrune so
// no subsystem or RootContains call ever dereferences a GC-reclaimed pointer.
inline thread_local std::vector<void*> deadReleasingKeys;

inline bool IsDeadReleasingKey(void* ptr) noexcept {
  if (!ptr || deadReleasingKeys.empty()) return false;
  for (void* k : deadReleasingKeys) {
    if (k == ptr) return true;
  }
  return false;
}

struct DeadReleasingKeyScope {
  bool active = false;
  DeadReleasingKeyScope(void* key, bool enable) noexcept : active(enable && key != nullptr) {
    if (active) deadReleasingKeys.push_back(key);
  }
  ~DeadReleasingKeyScope() noexcept {
    if (active && !deadReleasingKeys.empty()) deadReleasingKeys.pop_back();
  }
  DeadReleasingKeyScope(const DeadReleasingKeyScope&) = delete;
  DeadReleasingKeyScope& operator=(const DeadReleasingKeyScope&) = delete;
};

inline void EraseDeadEngagedRoot(void* key) noexcept {
  if (!key) return;
  if (auto it = engagedRoots.find(key); it != engagedRoots.end() && it->second.Get() != key) {
    engagedRoots.erase(it);
  }
  if (auto it = detachableHelperRoots.find(key); it != detachableHelperRoots.end() && it->second.Get() != key) {
    detachableHelperRoots.erase(it);
  }
}

}  // namespace UnityApi
} // namespace Entry

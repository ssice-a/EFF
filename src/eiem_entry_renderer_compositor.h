#pragma once
#include "eiem_frame_trace.h"
namespace Entry {
// Included inside namespace Entry right after eiem_entry_unity_api.h and before
// eiem_entry_runtime_shapes.h / eiem_entry_material_animation.h / eiem_entry_character_surface.h.
//
// Single per-Renderer hardware arbitrator (`RendererCompositor`):
// - Owns ALL 7 Unity Renderer hook families (8 native addresses):
//   1. Renderer::set_enabled
//   2. Renderer::get_enabled
//   3. Renderer::SetMaterial & Renderer::SetMaterialArray
//   4. Renderer::Internal_SetPropertyBlockMaterialIndex
//   5. Renderer::Internal_SetPropertyBlock
//   6. Renderer::Internal_GetPropertyBlockMaterialIndex
//   7. Renderer::SetCustomPerDrawData_Injected (+ GetCustomPerDrawData_Injected)
// - Composes Layer 0 (RuntimeShapes) + Layer 1 (RuntimeCharacterSurface) + Layer 2 (RuntimeMaterials)
//   using pure EiemRender::Compose* functions into at most ONE cloned Material and ONE working MPB.
// - Strict map membership invariant: untouched scene renderers NEVER enter `records`.

namespace RuntimeShapes {
bool IsCaptureScopeActive() noexcept;
bool IsVisibilityRuntimeEnabled() noexcept;
bool OwnsMeshForCompositor(void* renderer, void* trackedMesh);
void OnNativeEnabledChanged(void* renderer, bool nativeReq) noexcept;
void OnExternalSlotChanged(void* renderer) noexcept;
}
namespace RuntimeMaterials {
void OnExternalSlotReplaced(void* renderer) noexcept;
}
namespace RuntimeCharacterSurface {
void OnMaterialsChanged(void* renderer) noexcept;
void OnBaseMaterialChanged(void* renderer, void* baseMaterial) noexcept;
}

namespace RendererCompositor {

using UnityApi::Ref;
using UnityApi::Call;
using UnityApi::Scalar;
using EiemRender::DirtyBits;
using EiemRender::VecPropOverride;
using EiemRender::PerDrawPatch;

constexpr int kAuthoredSlot = 0;

struct alignas(16) PerDraw : std::array<uint32_t, 4> {
  bool operator==(const PerDraw& other) const noexcept {
    using Words = std::array<uint32_t, 4>;
    return static_cast<const Words&>(*this) == static_cast<const Words&>(other);
  }
};
static_assert(sizeof(PerDraw) == 16);

inline EiemRender::HandleId ToHandle(void* p) noexcept {
  return static_cast<EiemRender::HandleId>(reinterpret_cast<uintptr_t>(p));
}
inline void* FromHandle(EiemRender::HandleId h) noexcept {
  return reinterpret_cast<void*>(static_cast<uintptr_t>(h));
}

struct NativeBaseline {
  bool enabled = true;
  bool enabledCaptured = false;

  Ref slot0Material;                 // Strong Ref to game's unwrapped slot-0 Material (heals dead pooled handles)
  Ref slot0Shader;                   // Weak Ref to slot0Material's Shader
  std::string slot0ShaderName;
  std::string slot0BaseName;         // Stripped base material name for same-family runtime clone recognition
  bool externalMaterialOverride = false;
  bool gameReplacingSlot0 = false;   // True while game's MeshMaterialController holds a same-shader VFX clone in slot 0
  Ref lastRejectedExternalMat;       // Weak Ref cache to avoid repeating 4x MatchesMaterialFamily every 8 frames
  void* lastRejectedExternalSwitchMat = nullptr;
  void* lastRejectedExternalNativeMat = nullptr;
  void* lastRejectedExternalOrigMat = nullptr;
  void* lastRejectedExternalL2Mat = nullptr;
  bool lastRejectedExternalL2 = false;

  Ref block;                         // Strong Ref to native slot-0 MaterialPropertyBlock (allocated lazily)
  bool blockEmpty = true;            // True if native slot-0 MPB was empty (global MPB is baseline)
  bool blockCaptured = false;

  uint32_t perDrawWord = 0;
  bool perDrawCaptured = false;
};

// Layer 0 (Lowest): MaterialSwitch / LazyMaterial + RuntimeShapes part visibility
struct SwitchAndPartLayer {
  bool active = false;
  Ref originalMaterial;              // Original pre-switch slot-0 Material (for external override detection)
  Ref switchMaterial;                // Strong/weak Ref to SwitchMaterial asset replacing slot-0 base
  Ref switchShader;                  // Weak Ref to switchMaterial's Shader
  std::string switchShaderName;
  std::string switchBaseName;        // Stripped base name for same-family runtime clone recognition
  bool hasSwitchCapability = false;
  bool isOutgoingClone = false;
  bool outgoingDesired = false;

  bool tracksVisibility = false;
  bool preReadyBypass = false;
  bool authorVisible = true;
  bool animationCompanion = false;
  bool animationVisible = false;
  bool retiredCompanionHold = false;
  Ref trackedMesh;                   // Weak Ref for OwnsMesh()
};

// Layer 1 (Middle): RuntimeCharacterSurface / RendererRule (+ legacy characterSurface)
struct SurfaceLayer {
  bool active = false;
  bool dynamicProps = false;         // True if floats/vecs come from per-frame dynamic rules -> route to MPB, not pooled clone
  PerDrawPatch perDraw{};
  std::string shaderName;
  Ref resolvedShader;                // Weak Ref (null if pending shader discovery or no shader swap)
  EiemRender::FloatPropList floats;
  EiemRender::VecPropList vecs;
  EiemRender::KeywordList keywords;
  std::optional<bool> visible;

  bool HasCloneNeed() const noexcept {
    return !keywords.empty() || resolvedShader.Get() != nullptr;
  }
  bool HasBlockNeed() const noexcept {
    return !floats.empty() || !vecs.empty();
  }
  bool Empty() const noexcept {
    return perDraw.mask == 0 && shaderName.empty() && !resolvedShader.handle &&
           floats.empty() && vecs.empty() && keywords.empty() && !visible.has_value();
  }
};

// Layer 2 (Highest): RuntimeMaterials (authored material tracks + Dissolve)
struct MaterialAnimLayer {
  bool active = false;
  Ref expectedSourceMaterial;        // Unwrapped base material expected by Layer 2
  Ref expectedSourceShader;          // Weak Ref to expectedSourceMaterial's Shader
  std::string expectedSourceBaseName; // Stripped base name so same-shader runtime clones (Instance/Clone) keep Layer 2
  EiemRender::FloatPropList animFloats;
  EiemRender::VecPropList animVecs;

  bool hasDissolve = false;
  bool dissolveWaitingForMask = false;
  bool dissolveRequiresBaseShader = false;
  std::optional<bool> dissolveVisible;
  std::string dissolveKeyword;
  EiemRender::FloatPropList dissolveFloats;
  EiemRender::VecPropList dissolveVecs;
  int dissolveTexId = 0;
  Ref dissolveTexture;

  bool Empty() const noexcept {
    return animFloats.empty() && animVecs.empty() && !hasDissolve && !dissolveVisible.has_value();
  }
};

struct PooledCloneKey {
  void* baseMat = nullptr;
  void* shader = nullptr;
  EiemRender::KeywordList keywords;
  EiemRender::FloatPropList floats;
  EiemRender::VecPropList vecs;
  bool operator==(const PooledCloneKey& o) const noexcept {
    return baseMat == o.baseMat && shader == o.shader &&
           keywords == o.keywords && floats == o.floats && vecs == o.vecs;
  }
  bool operator<(const PooledCloneKey& o) const noexcept {
    if (baseMat != o.baseMat) return baseMat < o.baseMat;
    if (shader != o.shader) return shader < o.shader;
    if (keywords != o.keywords) return keywords < o.keywords;
    if (floats != o.floats) return floats < o.floats;
    return vecs < o.vecs;
  }
};
struct PooledCloneEntry {
  Ref clonedMat;
  Ref baseMat;
  Ref shader;
  uint32_t refCount = 0;
};

// While the game owns a private VFX material its controller can read the
// Material directly, not just the property block. Track only components
// actually borrowed by EFF; never copy an entire base material over the VFX.
struct VfxWrites {
  enum class Kind { Scalar, Color, Vector };
  struct Property {
    UnityApi::Vec4Aligned before{}, applied{}, desired{};
    uint8_t owned=0, requested=0;
  };
  Ref material, shader;
  std::map<std::pair<int,Kind>,Property> properties;
};

// Single applied hardware mirror (enables exact diffing, max 1 clone + 1 workBlock per renderer)
struct AppliedHardwareState {
  bool enabledWritten = false;
  bool appliedEnabled = true;
  bool suppressed = false;

  Ref baseMaterial;                  // Unwrapped base Material that clonedMaterial was instantiated from
  Ref clonedMaterial;                // Private or pooled Material clone (HideFlags.DontUnloadUnusedAsset)
  bool usingPooledClone = false;
  bool pooledBakedLayer1Props = false;
  PooledCloneKey pooledKey{};
  std::shared_ptr<PooledCloneEntry> pooledEntry;
  Ref appliedShader;                 // Weak Ref to currently set shader on clonedMaterial
  std::string appliedShaderName;
  EiemRender::KeywordList appliedKeywords;
  std::map<std::string, bool> originalKeywords;
  bool cloneHasDirectPropWrites = false;
  bool layer2PropSetShrank = false;
  bool dissolveJustEnded = false;
  std::vector<int> appliedDirectFloatIds;
  std::vector<int> appliedDirectVecIds;
  int appliedDirectTexId = 0;
  std::unique_ptr<VfxWrites> vfx;

  Ref workBlock;                     // SINGLE working MaterialPropertyBlock (allocated lazily)
  bool blockInstalled = false;
  EiemRender::ComposedProps appliedBlock;

  PerDrawPatch appliedPerDraw{};
};

struct RendererRecord {
  Ref renderer;                      // Weak Ref to UnityEngine.Renderer
  void* rawPtr = nullptr;

  NativeBaseline native;
  SwitchAndPartLayer layer0;
  SurfaceLayer layer1;
  MaterialAnimLayer layer2;
  AppliedHardwareState hw;

  uint32_t dirty = EiemRender::DirtyNone;
  bool retiring = false;             // Deferred clone Destroy inside ReleaseScope
  bool helperInitDetached = false;   // Temporarily detached during EntityRenderHelper.InitAll
  bool retiredIntentOnly = false;    // Retains ONLY native.enabled + trackedMesh + companion/suppressed

  bool countedVis = false;
  bool countedMat = false;
  bool countedBlock = false;
  bool countedPerDraw = false;
};

// Native EntityRenderHelperMaterialController.RendererInfo binding (strictly hit-only)
struct GameMatCtrlApi {
  void* matCtrlRendererInfosField = nullptr;      // EntityRenderHelperMaterialController.m_rendererInfos
  void* infoRendererField = nullptr;              // RendererInfo.m_renderer
  void* infoSourceMatsField = nullptr;            // RendererInfo.sourceMaterials
  void* infoSourceMatsPersistentField = nullptr;  // RendererInfo.sourceMaterialsWithPersistent
  void* infoMaterialReplacingField = nullptr;     // RendererInfo.materialReplacing
  void* infoReplacingMatsField = nullptr;         // RendererInfo.replacingMaterials
  void* listItemsField = nullptr;                 // List<T>._items (cached per container class on demand)
  void* listSizeField = nullptr;                  // List<T>._size
  std::string vfxMaterialPostfix = "_VFXInstance";
  bool bound = false;
};
inline GameMatCtrlApi gameMatCtrl;
inline std::unordered_map<void*, Ref> gameRendererInfos;  // Renderer* -> weak Ref<RendererInfo> (hit-only)

// A pooled actor may return with the very same game clone still installed.
// Never pin a retired actor, its mesh or its material across that handoff.
struct AnimationHandoff {
  Ref renderer, mesh, replacement, source;
  uint64_t revision;
};
inline std::unordered_map<void*, AnimationHandoff> animationHandoffs;

// State storage & O(1) relaxed atomic fast-path guards
inline std::unordered_map<void*, RendererRecord> records;
// Poll only while a temporary material owns a slot used by a switch,
// surface rule or animation. Unity can restore it without a setter callback.
inline std::unordered_set<void*> pendingMaterialRestores;
inline std::map<PooledCloneKey, std::shared_ptr<PooledCloneEntry>> pooledClones;
inline std::vector<void*> suppressedKeys;
inline std::unordered_map<void*, size_t> suppressedIndex;
inline std::vector<void*> perDrawKeys;
inline std::unordered_map<void*, size_t> perDrawKeyIndex;
inline Ref scratchProbeBlock;
inline std::atomic<uint32_t> activeVisCount{0};
inline std::atomic<uint32_t> activeMatCount{0};
inline std::atomic<uint32_t> activeBlockCount{0};
inline std::atomic<uint32_t> activePerDrawCount{0};
inline std::atomic<bool> watchMaterialChanges{false};

// Hook pointers (pre-hook bypasses owned exclusively by RendererCompositor)
using EnabledSetterFn = void (*)(void*, bool);
using EnabledGetterFn = bool (*)(void*);
using SlotSetterFn    = void (*)(void*, void*, int);
using GlobalSetterFn  = void (*)(void*, void*);
using PerDrawReadFn   = void (*)(void*, int, PerDraw*);
using PerDrawWriteFn  = void (*)(void*, int, const PerDraw*);

inline EnabledSetterFn originalSetEnabled = nullptr;
inline EnabledGetterFn originalGetEnabled = nullptr;
inline GlobalSetterFn  originalSetMaterial = nullptr;
inline GlobalSetterFn  originalSetMaterialArray = nullptr;
inline SlotSetterFn    originalSetMaterialArrayLen = nullptr;
inline SlotSetterFn    originalSetSlot = nullptr;
inline GlobalSetterFn  originalSetGlobal = nullptr;
inline SlotSetterFn    originalGetSlot = nullptr;
inline PerDrawReadFn   readPerDraw = nullptr;
inline PerDrawWriteFn  originalSetPerDraw = nullptr;

inline bool visibilityHooksEnabled = false;
inline bool blockHooksEnabled = false;
#if defined(EIEM_SPLIT_TU_BUILD)
bool materialHooksEnabled = false;
#else
inline bool materialHooksEnabled = false;
#endif
inline bool perDrawHooksEnabled = false;
inline int  perDrawSlot = 0;
inline int  perDrawComponent = 0;

enum WriteMask : uint32_t {
  WriteVis          = 1u << 0,
  WriteMat          = 1u << 1,
  WriteBlock        = 1u << 2,
  WritePerDraw      = 1u << 3,
  InternalReadBlock = 1u << 4,
};
inline thread_local uint32_t internalWriteMask = 0;
inline thread_local unsigned releaseDepth = 0;
inline thread_local std::vector<void*> releasedRenderers;
inline thread_local std::vector<Ref> deferredDestroyClones;

struct WriteScope {
  uint32_t prev;
  explicit WriteScope(uint32_t bits) noexcept : prev(internalWriteMask) { internalWriteMask |= bits; }
  ~WriteScope() noexcept { internalWriteMask = prev; }
  WriteScope(const WriteScope&) = delete;
  WriteScope& operator=(const WriteScope&) = delete;
};

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
bool Empty() noexcept { return records.empty(); }

inline void SyncCounter(bool& flag, bool want, std::atomic<uint32_t>& counter) noexcept {
  if (flag == want) return;
  flag = want;
  if (want) counter.fetch_add(1, std::memory_order_relaxed);
  else counter.fetch_sub(1, std::memory_order_relaxed);
}

inline void SyncIndexedKey(std::vector<void*>& keys, std::unordered_map<void*, size_t>& index,
                           void* r, bool want) noexcept {
  if (!r) return;
  auto it = index.find(r);
  if (want) {
    if (it != index.end()) return;
    index.emplace(r, keys.size());
    keys.push_back(r);
  } else {
    if (it == index.end()) return;
    const size_t idx = it->second;
    const size_t last = keys.size() - 1;
    if (idx != last) {
      void* moved = keys[last];
      keys[idx] = moved;
      index[moved] = idx;
    }
    keys.pop_back();
    index.erase(it);
  }
}

inline void SyncPerDrawKey(void* r, bool want) noexcept {
  SyncIndexedKey(perDrawKeys, perDrawKeyIndex, r, want);
}

inline void SyncSuppressedKey(void* r, bool want) noexcept {
  if (want || !suppressedKeys.empty()) SyncIndexedKey(suppressedKeys, suppressedIndex, r, want);
}

inline bool WatchesHiddenOutput(const RendererRecord& rec) noexcept;

inline void UpdateRecordCounters(RendererRecord& rec) noexcept {
  const bool wantVis = (rec.layer0.active && (rec.layer0.tracksVisibility || rec.layer0.isOutgoingClone)) ||
                       rec.layer1.visible.has_value() ||
                       rec.layer2.dissolveVisible.has_value() ||
                       rec.retiredIntentOnly ||
                       rec.hw.suppressed;
  const bool wantMat = rec.layer0.hasSwitchCapability ||
                       rec.layer0.switchMaterial.Get() != nullptr ||
                       rec.layer1.HasCloneNeed() || rec.layer1.HasBlockNeed() ||
                       rec.layer2.active ||
                       rec.hw.clonedMaterial.Get() != nullptr;
  const bool wantBlock = rec.hw.blockInstalled;
  const bool wantPerDraw = rec.hw.appliedPerDraw.mask != 0;
  const bool wasDetachable = rec.countedMat || rec.countedBlock;
  const bool surfaceUsesSlot = rec.layer1.active &&
      (rec.layer1.HasCloneNeed() || rec.layer1.HasBlockNeed() || rec.layer1.perDraw.mask != 0);
  if ((rec.native.gameReplacingSlot0 || rec.native.externalMaterialOverride) &&
      (rec.layer0.switchMaterial.Get() || rec.layer2.active || surfaceUsesSlot ||
       rec.hw.clonedMaterial.Get() != nullptr))
    pendingMaterialRestores.insert(rec.rawPtr);
  else
    pendingMaterialRestores.erase(rec.rawPtr);
  SyncCounter(rec.countedVis, wantVis, activeVisCount);
  SyncCounter(rec.countedMat, wantMat, activeMatCount);
  SyncCounter(rec.countedBlock, wantBlock, activeBlockCount);
  SyncCounter(rec.countedPerDraw, wantPerDraw, activePerDrawCount);
  SyncPerDrawKey(rec.rawPtr, wantPerDraw);
  SyncSuppressedKey(rec.rawPtr, wantVis && WatchesHiddenOutput(rec));
  if (!wasDetachable && (wantMat || wantBlock)) {
    UnityApi::MarkDetachableHelperComponent(rec.rawPtr);
  }
}

inline void ClearRecordCounters(RendererRecord& rec) noexcept {
  pendingMaterialRestores.erase(rec.rawPtr);
  SyncCounter(rec.countedVis, false, activeVisCount);
  SyncCounter(rec.countedMat, false, activeMatCount);
  SyncCounter(rec.countedBlock, false, activeBlockCount);
  SyncCounter(rec.countedPerDraw, false, activePerDrawCount);
  SyncPerDrawKey(rec.rawPtr, false);
  SyncSuppressedKey(rec.rawPtr, false);
}

inline bool RecordCanErase(const RendererRecord& rec) noexcept {
  return !rec.layer0.active && !rec.layer1.active && !rec.layer2.active &&
         !rec.retiredIntentOnly && !rec.retiring && !rec.helperInitDetached &&
         !rec.hw.clonedMaterial.Get() && !rec.hw.blockInstalled &&
         rec.hw.appliedPerDraw.mask == 0 && !rec.hw.suppressed;
}

inline void MaybeEraseRecord(void* r) noexcept {
  auto it = records.find(r);
  if (it == records.end()) return;
  UpdateRecordCounters(it->second);
  if (RecordCanErase(it->second)) {
    ClearRecordCounters(it->second);
    records.erase(it);
  }
}

inline RendererRecord* FindRecord(void* r) noexcept {
  if (!r) return nullptr;
  auto it = records.find(r);
  if (it == records.end()) return nullptr;
  if (it->second.renderer.Get() != r) return nullptr;
  return &it->second;
}

inline void ReleaseRecordClone(RendererRecord& rec, bool deferInRelease) noexcept;

inline RendererRecord& GetOrCreateRecord(void* r) {
  auto it = records.find(r);
  if (it != records.end()) {
    if (it->second.renderer.Get() == r) return it->second;
    ReleaseRecordClone(it->second, true);
    ClearRecordCounters(it->second);
    records.erase(it);
  }
  RendererRecord rec;
  rec.renderer = Ref::Make(r, true);
  rec.rawPtr = r;
  UnityApi::MarkEngagedComponent(r);
  return records.emplace(r, std::move(rec)).first->second;
}

// ---- Low-level Unity Hardware Helpers ----

inline bool ReadHardwareEnabled(void* r) {
  if (!UnityApi::Alive(r)) return false;
  if (originalGetEnabled) return originalGetEnabled(r);
  if (UnityApi::rendererEnabledGet) return Scalar<unsigned char>(UnityApi::rendererEnabledGet, r) != 0;
  return true;
}

inline bool WriteHardwareEnabled(void* r, bool target) {
  if (!originalSetEnabled || !UnityApi::Alive(r)) return false;
  if (ReadHardwareEnabled(r) == target) return false;
  WriteScope ws(WriteVis);
  originalSetEnabled(r, target);
  return true;
}

inline void ReadSlot0BlockRaw(void* r, void* dstBlock) {
  WriteScope ws(InternalReadBlock);
  if (originalGetSlot) {
    originalGetSlot(r, dstBlock, kAuthoredSlot);
    return;
  }
  if (UnityApi::rendererGetPropBlockSlot) {
    int slot = kAuthoredSlot;
    void* args[] = {dstBlock, &slot};
    Call(UnityApi::rendererGetPropBlockSlot, r, args);
  }
}

inline void ReadGlobalBlockRaw(void* r, void* dstBlock) {
  if (!UnityApi::rendererGetPropBlockGlobal) return;
  WriteScope ws(InternalReadBlock);
  void* args[] = {dstBlock};
  Call(UnityApi::rendererGetPropBlockGlobal, r, args);
}

inline void WriteSlot0BlockRaw(void* r, void* srcBlock) {
  if (!originalSetSlot) return;
  WriteScope ws(WriteBlock);
  originalSetSlot(r, srcBlock, kAuthoredSlot);
}

inline void AssignSlot0MaterialRaw(void* r, void* mat) {
  WriteScope ws(WriteMat);
  if (originalSetMaterial) {
    originalSetMaterial(r, mat);
  } else if (UnityApi::rendererSetSharedMaterial) {
    void* args[] = {mat};
    Call(UnityApi::rendererSetSharedMaterial, r, args);
  }
}

inline void DestroyCloneObject(Ref& clonedMat) noexcept {
  void* cl = clonedMat.Get();
  clonedMat = {};
  if (!UnityApi::Alive(cl)) return;
  UnityApi::SetDontUnloadFlag(cl, false);
  UnityApi::DestroyObject(cl);
}

inline void ScrubSharedMaterialsArray(void* r, void* deadClone, void* replacement) noexcept {
  if (!UnityApi::Alive(r) || !deadClone || !UnityApi::Alive(replacement)) return;
  if (!UnityApi::rendererSharedMaterials || !UnityApi::arraySetValue ||
      (!originalSetMaterialArray && !originalSetMaterialArrayLen)) return;
  try {
    auto arr = Ref::Make(Call(UnityApi::rendererSharedMaterials, r), false);
    auto mats = UnityApi::ReferenceArray(arr.Get());
    bool changed = false;
    for (size_t i = 0; i < mats.size(); ++i) {
      if (mats[i] == deadClone) {
        int idx = int(i);
        void* args[] = {replacement, &idx};
        Call(UnityApi::arraySetValue, arr.Get(), args);
        changed = true;
      }
    }
    if (changed) {
      WriteScope ws(WriteMat);
      if (originalSetMaterialArray) originalSetMaterialArray(r, arr.Get());
      else originalSetMaterialArrayLen(r, arr.Get(), int(mats.size()));
    }
  } catch (const std::exception& e) {
    Log("[RENDERER-COMPOSITOR-GAP] scrubArray=%s", e.what());
  }
}

inline void CaptureShaderInfo(void* mat, Ref& outShader, std::string& outName) noexcept {
  outShader = {};
  outName.clear();
  if (!UnityApi::Alive(mat) || !UnityApi::matShaderGet) return;
  try {
    void* sh = Call(UnityApi::matShaderGet, mat);
    if (UnityApi::Alive(sh)) {
      outShader = Ref::Make(sh, true);
      outName = UnityApi::Name(sh);
    }
  } catch (...) {}
}

inline std::string StripMaterialInstanceSuffix(std::string_view name) {
  return EiemRender::StripMaterialInstanceSuffix(name, gameMatCtrl.vfxMaterialPostfix);
}

inline bool HasVfxMaterialSuffix(std::string_view name) noexcept {
  return EiemRender::HasVfxMaterialSuffix(name, gameMatCtrl.vfxMaterialPostfix);
}

inline bool ReadListBackingArray(void* listObj, void*& outItems, int& outSize, bool* outIsList = nullptr) noexcept {
  outItems = nullptr;
  outSize = 0;
  if (outIsList) *outIsList = false;
  if (!listObj || !il2cpp_object_get_class || !il2cpp_class_get_fields || !il2cpp_field_get_value) return false;
  void* klass = il2cpp_object_get_class(listObj);
  if (!klass) return false;
  struct ListFieldSlot {
    void* klass = nullptr;
    void* itemsF = nullptr;
    void* sizeF = nullptr;
  };
  thread_local std::array<ListFieldSlot, 8> listFieldCache{};
  thread_local size_t listFieldNext = 0;
  void *itemsF = nullptr, *sizeF = nullptr;
  bool cached = false;
  for (const auto& slot : listFieldCache) {
    if (slot.klass == klass) {
      itemsF = slot.itemsF;
      sizeF = slot.sizeF;
      cached = true;
      break;
    }
  }
  if (!cached) {
    void* curCls = klass;
    for (int hop = 0; hop < 8 && curCls && (!itemsF || !sizeF); ++hop) {
      void* iter = nullptr;
      while (auto f = il2cpp_class_get_fields(curCls, &iter)) {
        auto fn = il2cpp_field_get_name(f);
        if (!fn) continue;
        if (!itemsF && std::strcmp(fn, "_items") == 0) itemsF = f;
        else if (!sizeF && std::strcmp(fn, "_size") == 0) sizeF = f;
      }
      curCls = il2cpp_class_get_parent ? il2cpp_class_get_parent(curCls) : nullptr;
    }
    listFieldCache[listFieldNext] = {klass, itemsF, sizeF};
    listFieldNext = (listFieldNext + 1) & 7u;
  }
  if (!itemsF || !sizeF) return false;
  if (outIsList) *outIsList = true;
  void* items = nullptr;
  int sz = 0;
  il2cpp_field_get_value(listObj, itemsF, &items);
  il2cpp_field_get_value(listObj, sizeF, &sz);
  size_t cap = 0;
  if (sz < 0 || !items || !ArrayLength(items, &cap) || size_t(sz) > cap) return false;
  outItems = items;
  outSize = sz;
  return true;
}

// Reads element 0 from either a List<UnityEngine.Material> or UnityEngine.Material[].
// IMPORTANT: check ReadListBackingArray BEFORE ArrayLength because ArrayLength reads
// raw offset +24 on any IL2CPP object without distinguishing List<T> from T[]!
inline void* ReadMaterialSlot0(void* container) noexcept {
  if (!container) return nullptr;
  try {
    void* items = nullptr;
    int sz = 0;
    bool isList = false;
    if (ReadListBackingArray(container, items, sz, &isList)) {
      if (sz <= 0) return nullptr;
      void* m0 = nullptr;
      return CopyRaw(static_cast<const char*>(items) + 32, &m0, sizeof(m0)) ? m0 : nullptr;
    }
    if (isList) return nullptr;
    size_t len = 0;
    if (ArrayLength(container, &len)) {
      if (len == 0) return nullptr;
      void* m0 = nullptr;
      return CopyRaw(static_cast<const char*>(container) + 32, &m0, sizeof(m0)) ? m0 : nullptr;
    }
  } catch (...) {}
  return nullptr;
}

// Writes element 0 into either a List<UnityEngine.Material> or UnityEngine.Material[] via managed Array.SetValue
// so IL2CPP GC write barriers are strictly honored.
inline bool WriteMaterialSlot0(void* container, void* mat) noexcept {
  if (!container || !UnityApi::Alive(mat) || !UnityApi::arraySetValue) return false;
  try {
    void* targetArr = nullptr;
    void* items = nullptr;
    int sz = 0;
    bool isList = false;
    if (ReadListBackingArray(container, items, sz, &isList)) {
      if (sz > 0) targetArr = items;
    } else if (!isList) {
      size_t len = 0;
      if (ArrayLength(container, &len) && len > 0) targetArr = container;
    }
    if (!targetArr) return false;
    void* cur0 = nullptr;
    if (CopyRaw(static_cast<const char*>(targetArr) + 32, &cur0, sizeof(cur0)) && cur0 == mat) return false;
    int idx = 0;
    void* args[] = {mat, &idx};
    Call(UnityApi::arraySetValue, targetArr, args);
    return true;
  } catch (...) {
    return false;
  }
}

// Returns the live EntityRenderHelperMaterialController.RendererInfo for renderer r,
// verifying info->m_renderer == r so pooled RendererInfo reuse never aliases another renderer.
inline void* ResolveGameRendererInfo(void* r) noexcept {
  if (!r || !gameMatCtrl.bound) return nullptr;
  auto it = gameRendererInfos.find(r);
  if (it == gameRendererInfos.end()) return nullptr;
  void* info = it->second.Get();
  if (!info) {
    gameRendererInfos.erase(it);
    return nullptr;
  }
  void* ownerR = nullptr;
  il2cpp_field_get_value(info, gameMatCtrl.infoRendererField, &ownerR);
  if (ownerR != r) {
    gameRendererInfos.erase(it);
    return nullptr;
  }
  return info;
}

inline void SyncGameRendererInfoSourceSlot0(void* r, void* baseMat) noexcept {
  if (!r || !UnityApi::Alive(baseMat) || !gameMatCtrl.bound) return;
  void* info = ResolveGameRendererInfo(r);
  if (!info) return;
  try {
    void* srcMats = nullptr;
    il2cpp_field_get_value(info, gameMatCtrl.infoSourceMatsField, &srcMats);
    if (srcMats) WriteMaterialSlot0(srcMats, baseMat);
    if (gameMatCtrl.infoSourceMatsPersistentField) {
      void* persMats = nullptr;
      il2cpp_field_get_value(info, gameMatCtrl.infoSourceMatsPersistentField, &persMats);
      if (persMats && persMats != srcMats) WriteMaterialSlot0(persMats, baseMat);
    }
  } catch (...) {}
}

// Replaying an unchanged slot (e.g. after a selection overlay) can reset
// RendererInfo's restore arrays without changing the visible material.
// Only reconcile on material events. Never claim a live replacement.
inline void ReconcileSwitchSource(void* r, const RendererRecord& rec) noexcept {
  if (rec.helperInitDetached || rec.retiring || rec.retiredIntentOnly ||
      rec.native.gameReplacingSlot0 || rec.native.externalMaterialOverride) return;
  if (void* selected = rec.layer0.switchMaterial.Get(); UnityApi::Alive(selected)) {
    SyncGameRendererInfoSourceSlot0(r, selected);
    return;
  }
  // Self-heal stale/destroyed sourceMaterials[0] on non-switch renderers too.
  void* nativeMat = rec.native.slot0Material.Get();
  if (!UnityApi::Alive(nativeMat) || !gameMatCtrl.bound) return;
  if (void* info = ResolveGameRendererInfo(r)) {
    try {
      void* srcMats = nullptr;
      il2cpp_field_get_value(info, gameMatCtrl.infoSourceMatsField, &srcMats);
      void* s0 = srcMats ? ReadMaterialSlot0(srcMats) : nullptr;
      if (s0 && !UnityApi::Alive(s0)) SyncGameRendererInfoSourceSlot0(r, nativeMat);
    } catch (...) {}
  }
}

inline bool IsGameReplacingMaterial(void* r, void* cur) noexcept {
  if (!r || !UnityApi::Alive(cur)) return false;
  if (void* info = ResolveGameRendererInfo(r); info && gameMatCtrl.infoMaterialReplacingField && gameMatCtrl.infoReplacingMatsField) {
    unsigned char replacing = 0;
    il2cpp_field_get_value(info, gameMatCtrl.infoMaterialReplacingField, &replacing);
    if (replacing != 0) {
      void* repMats = nullptr;
      il2cpp_field_get_value(info, gameMatCtrl.infoReplacingMatsField, &repMats);
      if (repMats && ReadMaterialSlot0(repMats) == cur) return true;
    }
  }
  try {
    return HasVfxMaterialSuffix(UnityApi::Name(cur));
  } catch (...) {
    return false;
  }
}

inline bool IsGameReplacingSlot0(void* r) noexcept {
  auto* rec = FindRecord(r);
  return rec && rec->native.gameReplacingSlot0;
}

inline bool SameMaterialShader(void* candMat, void* refShader, void* refMat) noexcept {
  if (!UnityApi::Alive(candMat) || !UnityApi::matShaderGet) return false;
  try {
    void* candSh = Call(UnityApi::matShaderGet, candMat);
    void* targetSh = UnityApi::Alive(refShader)
                         ? refShader
                         : (UnityApi::Alive(refMat) ? Call(UnityApi::matShaderGet, refMat) : nullptr);
    return UnityApi::Alive(candSh) && UnityApi::Alive(targetSh) && candSh == targetSh;
  } catch (...) {
    return false;
  }
}

template <typename IsTrackedFn>
inline void BindMaterialController(void* matCtrl, IsTrackedFn&& isTracked) noexcept {
  if (!matCtrl || !gameMatCtrl.bound || !UnityApi::OnMainThreadFast()) return;
  try {
    void* listObj = nullptr;
    il2cpp_field_get_value(matCtrl, gameMatCtrl.matCtrlRendererInfosField, &listObj);
    void* items = nullptr;
    int sz = 0;
    if (!ReadListBackingArray(listObj, items, sz) || sz <= 0) return;
    // Hit-only at entity granularity: if any renderer in this EntityRenderHelperMaterialController
    // belongs to a tracked character/mod, bind ALL live renderers of that controller (including
    // unmodified Face/Hair/Body and initially-hidden lazy parts) so dash VFX and switches sync cleanly.
    bool anyTracked = false;
    for (int i = 0; i < sz; ++i) {
      void* info = nullptr;
      if (!CopyRaw(static_cast<const char*>(items) + 32 + i * sizeof(void*), &info, sizeof(info)) || !info)
        continue;
      void* r = nullptr;
      il2cpp_field_get_value(info, gameMatCtrl.infoRendererField, &r);
      if (r && (FindRecord(r) || isTracked(r)) && UnityApi::Alive(r)) {
        anyTracked = true;
        break;
      }
    }
    if (!anyTracked) return;
    for (int i = 0; i < sz; ++i) {
      void* info = nullptr;
      if (!CopyRaw(static_cast<const char*>(items) + 32 + i * sizeof(void*), &info, sizeof(info)) || !info)
        continue;
      void* r = nullptr;
      il2cpp_field_get_value(info, gameMatCtrl.infoRendererField, &r);
      if (!r || !UnityApi::Alive(r)) continue;
      auto* rec = FindRecord(r);
      gameRendererInfos[r] = Ref::Make(info, true);
      if (rec && UnityApi::Alive(rec->layer0.switchMaterial.Get())) {
        SyncGameRendererInfoSourceSlot0(r, rec->layer0.switchMaterial.Get());
      }
    }
  } catch (const std::exception& e) {
    Log("[RENDERER-COMPOSITOR-GAP] bindMatCtrl=%s", e.what());
  }
}

inline bool MatchesMaterialFamily(void* candidate, void* expectedMat,
                                  void* expectedShader, const std::string& expectedBaseName) noexcept {
  if (!UnityApi::Alive(candidate)) return false;
  if (expectedMat && candidate == expectedMat) return true;
  if (!UnityApi::matShaderGet) return false;
  try {
    void* candSh = Call(UnityApi::matShaderGet, candidate);
    void* refSh = UnityApi::Alive(expectedShader)
                      ? expectedShader
                      : (UnityApi::Alive(expectedMat) ? Call(UnityApi::matShaderGet, expectedMat) : nullptr);
    if (!UnityApi::Alive(candSh) || !UnityApi::Alive(refSh) || candSh != refSh) return false;
    const std::string candBase = StripMaterialInstanceSuffix(UnityApi::Name(candidate));
    if (candBase.empty()) return false;
    const std::string refBase = !expectedBaseName.empty()
                                    ? expectedBaseName
                                    : (UnityApi::Alive(expectedMat) ? StripMaterialInstanceSuffix(UnityApi::Name(expectedMat)) : std::string{});
    return !refBase.empty() && candBase == refBase;
  } catch (...) {
    return false;
  }
}

// The same check applies on a setter event, a silent restore and the first
// submission after rebind. A replacement must never validate against itself.
inline bool CompatibleGameClone(const RendererRecord& rec, void* r, void* cur) noexcept {
  void* selected = rec.layer0.switchMaterial.Get();
  const bool useSwitch = UnityApi::Alive(selected);
  void* source = useSwitch ? selected :
      (rec.layer2.active ? rec.layer2.expectedSourceMaterial.Get() : rec.native.slot0Material.Get());
  void* shader = useSwitch ? rec.layer0.switchShader.Get() :
      (rec.layer2.active ? rec.layer2.expectedSourceShader.Get() : rec.native.slot0Shader.Get());
  return cur != source && cur != rec.native.slot0Material.Get() && cur != rec.layer0.originalMaterial.Get() &&
         IsGameReplacingMaterial(r, cur) && SameMaterialShader(cur, shader, source);
}

inline void CaptureNativeSlot0(RendererRecord& rec, void* mat) noexcept {
  if (!UnityApi::Alive(mat)) return;
  if (rec.native.slot0Material.Get() == mat) return;
  std::string matName;
  try { matName = UnityApi::Name(mat); } catch (...) {}
  if (HasVfxMaterialSuffix(matName)) return;
  rec.native.slot0Material = Ref::Make(mat, false);
  CaptureShaderInfo(mat, rec.native.slot0Shader, rec.native.slot0ShaderName);
  rec.native.slot0BaseName = StripMaterialInstanceSuffix(matName);
  rec.native.lastRejectedExternalMat = {};
}

// Write a VecPropOverride onto a MaterialPropertyBlock, cleanly handling Color (sRGB->linear)
// vs Vector4 components with zero double-gamma on untouched or mixed components!
inline void WriteVecOverrideToBlock(void* workBlock, void* baseMat, int propId,
                                    const VecPropOverride& ov) {
  const uint8_t mask = uint8_t(ov.mask & 0x0Fu);
  if (!mask) return;
  const uint8_t colMask = uint8_t(ov.colorMask & mask);
  const uint8_t vecMask = uint8_t(mask & ~colMask);

  auto writePass = [&](uint8_t passMask, bool asColor) {
    if (!passMask) return;
    int id = propId;
    UnityApi::Vec4Aligned cur{};
    UnityApi::Vec4Aligned blockLinear{};
    bool gotBase = false;
    bool preserveLinear = false;
    const bool partial = (passMask != 0x0Fu);

    if (partial) {
      if (UnityApi::mpbHasVectorIcall && UnityApi::mpbHasVectorIcall(workBlock, id)) {
        if (asColor && UnityApi::mpbGetColorIcall) {
          UnityApi::mpbGetColorIcall(workBlock, id, &cur);
          gotBase = true;
        } else if (UnityApi::mpbGetVectorIcall) {
          UnityApi::mpbGetVectorIcall(workBlock, id, &cur);
          gotBase = true;
          if (asColor) {
            blockLinear = cur;
            preserveLinear = true;
          }
        }
      } else if (UnityApi::mpbGetVector) {
        void* key[] = {&id};
        auto raw = Scalar<std::array<float, 4>>(UnityApi::mpbGetVector, workBlock, key);
        if (UnityApi::BlockHasVector(workBlock, id, raw)) {
          std::memcpy(cur.v, raw.data(), sizeof(cur.v));
          gotBase = true;
          if (asColor) {
            blockLinear = cur;
            preserveLinear = true;
          }
        }
      }
      if (!gotBase && UnityApi::Alive(baseMat)) {
        if (asColor && UnityApi::matGetColorIcall) {
          UnityApi::matGetColorIcall(baseMat, id, &cur);
        } else if (!asColor && UnityApi::matGetVectorIcall) {
          UnityApi::matGetVectorIcall(baseMat, id, &cur);
        } else {
          void* getter = asColor ? UnityApi::matGetColor : UnityApi::matGetVector;
          if (getter) {
            void* key[] = {&id};
            auto raw = Scalar<std::array<float, 4>>(getter, baseMat, key);
            std::memcpy(cur.v, raw.data(), sizeof(cur.v));
          }
        }
      }
    }

    for (int c = 0; c < 4; ++c) {
      if (passMask & (1u << c)) cur.v[c] = ov.values[c];
    }
    if (asColor) {
      void* args[] = {&id, cur.v};
      Call(UnityApi::mpbSetColor, workBlock, args);
    } else {
      UnityApi::SetBlockVector(workBlock, id, cur);
    }

    if (preserveLinear) {
      UnityApi::Vec4Aligned converted{};
      if (UnityApi::mpbGetVectorIcall) {
        UnityApi::mpbGetVectorIcall(workBlock, id, &converted);
      } else if (UnityApi::mpbGetVector) {
        void* key[] = {&id};
        auto raw = Scalar<std::array<float, 4>>(UnityApi::mpbGetVector, workBlock, key);
        std::memcpy(converted.v, raw.data(), sizeof(converted.v));
      }
      for (int c = 0; c < 4; ++c) {
        if (passMask & (1u << c)) blockLinear.v[c] = converted.v[c];
      }
      UnityApi::SetBlockVector(workBlock, id, blockLinear);
    }
  };

  if (colMask) writePass(colMask, true);
  if (vecMask) writePass(vecMask, false);
}

// Write a VecPropOverride directly onto a private cloned Material (for Layer 2 authored tracks & dissolve)
inline void WriteVecOverrideToMaterial(void* clonedMat, void* baseMat, int propId,
                                       const VecPropOverride& ov) {
  const uint8_t mask = uint8_t(ov.mask & 0x0Fu);
  if (!mask) return;
  const uint8_t colMask = uint8_t(ov.colorMask & mask);
  const uint8_t vecMask = uint8_t(mask & ~colMask);

  auto writePass = [&](uint8_t passMask, bool asColor, void* readSrc) {
    if (!passMask) return;
    int id = propId;
    UnityApi::Vec4Aligned cur{};
    if (passMask != 0x0Fu && UnityApi::Alive(readSrc)) {
      if (asColor && UnityApi::matGetColorIcall) {
        UnityApi::matGetColorIcall(readSrc, id, &cur);
      } else if (!asColor && UnityApi::matGetVectorIcall) {
        UnityApi::matGetVectorIcall(readSrc, id, &cur);
      } else {
        void* getter = asColor ? UnityApi::matGetColor : UnityApi::matGetVector;
        if (getter) {
          void* key[] = {&id};
          auto raw = Scalar<std::array<float, 4>>(getter, readSrc, key);
          std::memcpy(cur.v, raw.data(), sizeof(cur.v));
        }
      }
    }
    for (int c = 0; c < 4; ++c) {
      if (passMask & (1u << c)) cur.v[c] = ov.values[c];
    }
    if (asColor) {
      void* args[] = {&id, cur.v};
      Call(UnityApi::matSetColor, clonedMat, args);
    } else {
      UnityApi::SetMatVector(clonedMat, id, cur);
    }
  };

  if (colMask) writePass(colMask, true, baseMat);
  if (vecMask) writePass(vecMask, false, colMask ? clonedMat : baseMat);
}

inline bool ReadVfxValue(void* mat,int id,VfxWrites::Kind kind,UnityApi::Vec4Aligned& out) {
  void* args[]={&id};
  if (kind==VfxWrites::Kind::Scalar) {
    if (UnityApi::matGetFloatIcall) out.v[0]=UnityApi::matGetFloatIcall(mat,id);
    else if (UnityApi::matGetFloat) out.v[0]=Scalar<float>(UnityApi::matGetFloat,mat,args);
    else return false;
  } else {
    const bool color=kind==VfxWrites::Kind::Color;
    const auto fast=color?UnityApi::matGetColorIcall:UnityApi::matGetVectorIcall;
    if (fast) fast(mat,id,&out);
    else {
      auto getter=color?UnityApi::matGetColor:UnityApi::matGetVector;
      if (!getter) return false;
      auto raw=Scalar<std::array<float,4>>(getter,mat,args);
      std::memcpy(out.v,raw.data(),sizeof(out.v));
    }
  }
  return true;
}

inline void WriteVfxValue(void* mat,int id,VfxWrites::Kind kind,UnityApi::Vec4Aligned& value) {
  if (kind==VfxWrites::Kind::Scalar) UnityApi::SetMatFloat(mat,id,value.v[0]);
  else if (kind==VfxWrites::Kind::Color) {
    void* args[]={&id,value.v};
    Call(UnityApi::matSetColor,mat,args);
  } else UnityApi::SetMatVector(mat,id,value);
  EiemLoadPerformance::Add(EiemLoadPerformance::Operation::MaterialValueWrite);
}

// Drop missing components before applying live ones, including a COLOR -> VECTOR
// rebinding on the same property. A later game write always wins on release.
inline void ReconcileVfxWrites(VfxWrites& writes,void* mat,const MaterialAnimLayer* layer) {
  using Kind=VfxWrites::Kind;
  for (auto& row:writes.properties) row.second.requested=0;
  if (layer) {
    for (const auto& [id,value]:layer->animFloats) {
      auto& p=writes.properties[{id,Kind::Scalar}];
      p.requested=1;
      p.desired.v[0]=value;
    }
    for (const auto& [id,ov]:layer->animVecs) {
      for (int c=0;c<4;++c) if (ov.mask & (1u<<c)) {
        auto& p=writes.properties[{id,(ov.colorMask & (1u<<c))?Kind::Color:Kind::Vector}];
        p.requested|=uint8_t(1u<<c);
        p.desired.v[c]=ov.values[c];
      }
    }
  }
  for (auto it=writes.properties.begin();it!=writes.properties.end();) {
    auto& p=it->second;
    const auto [id,kind]=it->first;
    const uint8_t release=uint8_t(p.owned & ~p.requested);
    UnityApi::Vec4Aligned live{};
    if (release && ReadVfxValue(mat,id,kind,live)) {
      bool changed=false;
      for (int c=0;c<4;++c) if ((release & (1u<<c)) && live.v[c]==p.applied.v[c]) {
        live.v[c]=p.before.v[c];
        changed=true;
      }
      if (changed) WriteVfxValue(mat,id,kind,live);
    }
    p.owned &= p.requested;
    if (!p.requested) it=writes.properties.erase(it); else ++it;
  }
  for (auto& [key,p]:writes.properties) {
    const auto [id,kind]=key;
    UnityApi::Vec4Aligned live{};
    // Without a reliable baseline, leave this property to Stage C's block.
    if (!ReadVfxValue(mat,id,kind,live)) continue;
    for (int c=0;c<4;++c) if (p.requested & (1u<<c)) {
      if (!(p.owned & (1u<<c)) || live.v[c]!=p.applied.v[c]) p.before.v[c]=live.v[c];
      live.v[c]=p.desired.v[c];
    }
    WriteVfxValue(mat,id,kind,live);
    p.applied=live;
    p.owned=p.requested;
    // Use the value Unity actually exposes after its color-space conversion.
    if (kind==Kind::Color && (p.owned & 7)) ReadVfxValue(mat,id,kind,p.applied);
  }
}

inline void ReleaseVfxWrites(AppliedHardwareState& hw) noexcept {
  auto writes=std::move(hw.vfx);
  if (!writes) return;
  try {
    void* mat=writes->material.Get();
    if (SameMaterialShader(mat,writes->shader.Get(),nullptr))
      ReconcileVfxWrites(*writes,mat,nullptr);
  } catch (const std::exception& e) {
    Log("[RENDERER-COMPOSITOR-GAP] releaseVfx=%s",e.what());
  }
}

inline void ApplyVfxWrites(RendererRecord& rec,void* mat) {
  auto& hw=rec.hw;
  if (hw.vfx && hw.vfx->material.Get()!=mat) ReleaseVfxWrites(hw);
  if (!hw.vfx) {
    auto writes=std::make_unique<VfxWrites>();
    writes->material=Ref::Make(mat,false);
    writes->shader=Ref::Make(Call(UnityApi::matShaderGet,mat),false);
    hw.vfx=std::move(writes);
  }
  ReconcileVfxWrites(*hw.vfx,mat,&rec.layer2);
}

inline void ApplyKeywordsDiff(RendererRecord& rec, void* clonedMat, void* baseMat,
                              const EiemRender::KeywordList& desired) {
  if (!UnityApi::matEnableKeyword || !UnityApi::matDisableKeyword) return;
  // Restore dropped keywords back to base material state
  for (const auto& [oldKw, oldEn] : rec.hw.appliedKeywords) {
    auto it = std::lower_bound(desired.begin(), desired.end(), oldKw,
                               [](const auto& a, const std::string& b) { return a.first < b; });
    if (it == desired.end() || it->first != oldKw) {
      bool origEn = false;
      if (auto oit = rec.hw.originalKeywords.find(oldKw); oit != rec.hw.originalKeywords.end()) {
        origEn = oit->second;
      }
      if (void* s = UnityApi::InternString(oldKw)) {
        void* kArgs[] = {s};
        Call(origEn ? UnityApi::matEnableKeyword : UnityApi::matDisableKeyword, clonedMat, kArgs);
      }
    }
  }
  // Apply desired keywords
  for (const auto& [kw, en] : desired) {
    if (!rec.hw.originalKeywords.count(kw)) {
      bool orig = UnityApi::Alive(baseMat) ? UnityApi::MatIsKeywordEnabled(baseMat, kw) : false;
      rec.hw.originalKeywords.emplace(kw, orig);
    }
    auto prevIt = std::lower_bound(rec.hw.appliedKeywords.begin(), rec.hw.appliedKeywords.end(), kw,
                                   [](const auto& a, const std::string& b) { return a.first < b; });
    if (prevIt == rec.hw.appliedKeywords.end() || prevIt->first != kw || prevIt->second != en) {
      if (void* s = UnityApi::InternString(kw)) {
        void* kArgs[] = {s};
        Call(en ? UnityApi::matEnableKeyword : UnityApi::matDisableKeyword, clonedMat, kArgs);
      }
    }
  }
  rec.hw.appliedKeywords = desired;
}

inline EiemRender::VisibilityInputs BuildVisInputs(const RendererRecord& rec, bool ownsMesh) noexcept {
  EiemRender::VisibilityInputs vi;
  vi.nativeEnabled = rec.native.enabled;
  if (rec.layer0.isOutgoingClone) {
    vi.outgoingForcedEnabled = true;
    vi.outgoingDesired = rec.layer2.dissolveVisible.value_or(rec.layer0.outgoingDesired);
  } else {
    if (rec.layer0.active && ownsMesh) {
      vi.preReadyBypass = rec.layer0.preReadyBypass;
      vi.authorVisible = rec.layer0.authorVisible;
      vi.animationCompanion = rec.layer0.animationCompanion;
      vi.animationVisible = rec.layer0.animationVisible;
      vi.dissolveVis = rec.layer2.dissolveVisible;
    } else if (rec.retiredIntentOnly && ownsMesh) {
      vi.retiredCompanionHold = rec.layer0.retiredCompanionHold;
    }
    vi.surfaceVis = rec.layer1.visible;
  }
  return vi;
}

// A native-disabled renderer is not suppressed yet. Still observe it when
// the author rules would hide it if native culling were to enable it.
inline bool WatchesHiddenOutput(const RendererRecord& rec) noexcept {
  if (rec.layer0.isOutgoingClone || rec.retiredIntentOnly) return false;
  if (rec.hw.suppressed) return true;
  auto inputs = BuildVisInputs(rec, true);
  inputs.nativeEnabled = true;
  return !EiemRender::ComposeVisibility(inputs);
}

inline void ReleasePooledClone(RendererRecord& rec) noexcept {
  if (!rec.hw.usingPooledClone) return;
  auto entry = std::move(rec.hw.pooledEntry);
  if (entry) {
    if (entry->refCount > 1) {
      --entry->refCount;
    } else {
      entry->refCount = 0;
      if (entry->clonedMat.Get()) {
        if (releaseDepth > 0) deferredDestroyClones.push_back(std::move(entry->clonedMat));
        else DestroyCloneObject(entry->clonedMat);
      }
      auto it = pooledClones.find(rec.hw.pooledKey);
      if (it != pooledClones.end() && it->second.get() == entry.get()) {
        pooledClones.erase(it);
      }
    }
  }
  rec.hw.clonedMaterial = {};
  rec.hw.usingPooledClone = false;
  rec.hw.pooledBakedLayer1Props = false;
  rec.hw.pooledKey = {};
}

inline void ReleaseRecordClone(RendererRecord& rec, bool deferInRelease) noexcept {
  ReleaseVfxWrites(rec.hw);
  if (rec.hw.usingPooledClone) {
    ReleasePooledClone(rec);
    return;
  }
  if (rec.hw.clonedMaterial.Get()) {
    if (deferInRelease && releaseDepth > 0) deferredDestroyClones.push_back(std::move(rec.hw.clonedMaterial));
    else DestroyCloneObject(rec.hw.clonedMaterial);
  } else {
    rec.hw.clonedMaterial = {};
  }
}

inline std::shared_ptr<PooledCloneEntry> AcquirePooledClone(const PooledCloneKey& key, void* baseMatPtr, void* effShaderPtr) {
  auto it = pooledClones.find(key);
  if (it != pooledClones.end()) {
    auto& existing = it->second;
    const bool sameBase = existing && (existing->baseMat.Get() == baseMatPtr);
    const bool sameShader = existing && ((!effShaderPtr && !existing->shader.handle) || (existing->shader.Get() == effShaderPtr));
    if (sameBase && sameShader && UnityApi::Alive(existing->clonedMat.Get())) {
      ++existing->refCount;
      return existing;
    }
    // Stale/reused address: detach from map without destroying if old dead records still hold
    // their own shared_ptr to `existing` (they will destroy it safely on ReleasePooledClone).
    if (existing && existing->refCount == 0 && existing->clonedMat.Get()) {
      DestroyCloneObject(existing->clonedMat);
    }
    pooledClones.erase(it);
  }
  void* cArgs[] = {baseMatPtr};
  auto cl = Ref::Make(Call(UnityApi::objectInstantiate, nullptr, cArgs), false);
  Require(UnityApi::Alive(cl.Get()) && cl.Get() != baseMatPtr, "compositor pooled Material clone failed");
  struct CloneGuard {
    Ref* ref;
    bool committed = false;
    ~CloneGuard() noexcept {
      if (!committed && ref && ref->Get()) DestroyCloneObject(*ref);
    }
  } guard{&cl};
  if (UnityApi::Alive(effShaderPtr) && UnityApi::matShaderSet) {
    int origQueue = -1;
    if (UnityApi::matRenderQueueGet) {
      try { origQueue = Scalar<int>(UnityApi::matRenderQueueGet, baseMatPtr); } catch (...) {}
    }
    void* shArgs[] = {effShaderPtr};
    Call(UnityApi::matShaderSet, cl.Get(), shArgs);
    if (origQueue >= 0 && UnityApi::matRenderQueueSet) {
      try {
        const int afterQueue = UnityApi::matRenderQueueGet ? Scalar<int>(UnityApi::matRenderQueueGet, cl.Get()) : -1;
        if (afterQueue != origQueue) {
          int q = origQueue;
          void* qArgs[] = {&q};
          Call(UnityApi::matRenderQueueSet, cl.Get(), qArgs);
        }
      } catch (...) {}
    }
  }
  if (UnityApi::matEnableKeyword && UnityApi::matDisableKeyword) {
    for (const auto& [kw, en] : key.keywords) {
      if (void* s = UnityApi::InternString(kw)) {
        void* kArgs[] = {s};
        Call(en ? UnityApi::matEnableKeyword : UnityApi::matDisableKeyword, cl.Get(), kArgs);
      }
    }
  }
  if (!key.floats.empty() && (UnityApi::matSetFloatIcall || UnityApi::matSetFloat)) {
    for (const auto& [id, val] : key.floats) {
      UnityApi::SetMatFloat(cl.Get(), id, val);
    }
  }
  if (!key.vecs.empty()) {
    for (const auto& [id, ov] : key.vecs) {
      WriteVecOverrideToMaterial(cl.Get(), baseMatPtr, id, ov);
    }
  }
  UnityApi::SetDontUnloadFlag(cl.Get(), true);
  auto entry = std::make_shared<PooledCloneEntry>();
  entry->clonedMat = std::move(cl);
  entry->baseMat = Ref::Make(baseMatPtr, true);
  if (UnityApi::Alive(effShaderPtr)) entry->shader = Ref::Make(effShaderPtr, true);
  entry->refCount = 1;
  guard.committed = true;
  pooledClones.emplace(key, entry);
  return entry;
}

// ---- Unified Hardware Flush ----
inline void FlushRecord(RendererRecord& rec) {
  if (rec.helperInitDetached) {
    UpdateRecordCounters(rec);
    return;
  }
  void* r = rec.renderer.Get();
  if (r != rec.rawPtr || !UnityApi::Alive(r)) {
    ReleaseRecordClone(rec, true);
    rec.hw.baseMaterial = {};
    rec.hw.blockInstalled = false;
    rec.hw.appliedPerDraw = {};
    rec.hw.suppressed = false;
    rec.dirty = EiemRender::DirtyNone;
    UpdateRecordCounters(rec);
    return;
  }

  // Stage A: Visibility
  if (rec.dirty & EiemRender::DirtyVisibility) {
    rec.dirty &= ~EiemRender::DirtyVisibility;
    const bool managesVis = (rec.layer0.active && (rec.layer0.tracksVisibility || rec.layer0.isOutgoingClone)) ||
                            rec.layer1.visible.has_value() ||
                            rec.layer2.dissolveVisible.has_value() ||
                            rec.retiredIntentOnly ||
                            rec.hw.suppressed;
    if (managesVis) {
      if (!rec.native.enabledCaptured) {
        rec.native.enabled = ReadHardwareEnabled(r);
        rec.native.enabledCaptured = true;
      }
      bool ownsMesh = true;
      if ((rec.layer0.active || rec.retiredIntentOnly) && rec.layer0.trackedMesh.handle && !rec.layer0.isOutgoingClone) {
        ownsMesh = RuntimeShapes::OwnsMeshForCompositor(r, rec.layer0.trackedMesh.Get());
      }
      const bool want = EiemRender::ComposeVisibility(BuildVisInputs(rec, ownsMesh));
      WriteHardwareEnabled(r, want);
      rec.hw.enabledWritten = true;
      rec.hw.appliedEnabled = want;
      rec.hw.suppressed = !rec.layer0.isOutgoingClone && rec.native.enabled && !want;
    } else if (rec.hw.enabledWritten) {
      rec.hw.enabledWritten = false;
      rec.hw.suppressed = false;
    }
  }

  // Stage B: Base Material + Single Cloned Material
  if (rec.dirty & (EiemRender::DirtyBaseMaterial | EiemRender::DirtyMaterialClone)) {
    rec.dirty &= ~(EiemRender::DirtyBaseMaterial | EiemRender::DirtyMaterialClone);
    const bool touchesMat = bool(rec.hw.vfx) || rec.layer0.switchMaterial.Get() != nullptr ||
                            rec.layer0.hasSwitchCapability ||
                            rec.layer1.HasCloneNeed() ||
                            rec.layer2.active ||
                            rec.hw.clonedMaterial.Get() != nullptr ||
                            rec.hw.baseMaterial.Get() != nullptr;
    if (touchesMat && UnityApi::rendererSharedMaterial) {
      if (!UnityApi::Alive(rec.native.slot0Material.Get())) {
        void* cur = UnityApi::GetSharedMaterial(r);
        if (UnityApi::Alive(cur) && cur != rec.hw.clonedMaterial.Get() && cur != rec.layer0.switchMaterial.Get()) {
          CaptureNativeSlot0(rec, cur);
        }
      }
      void* nativeMat = rec.native.slot0Material.Get();
      if (!UnityApi::Alive(nativeMat)) nativeMat = nullptr;
      const bool hadDeadSwitch = rec.layer0.switchMaterial.handle != 0 && !UnityApi::Alive(rec.layer0.switchMaterial.Get());
      void* switchMat = hadDeadSwitch ? nullptr : rec.layer0.switchMaterial.Get();
      if (hadDeadSwitch) {
        rec.layer0.switchMaterial = {};
        rec.layer0.switchShader = {};
        rec.layer0.switchShaderName.clear();
        rec.layer0.switchBaseName.clear();
        RuntimeShapes::OnExternalSlotChanged(r);
      }
      if (rec.native.gameReplacingSlot0) {
        void* curCheck = UnityApi::GetSharedMaterial(r);
        if (!curCheck) {
          rec.native.externalMaterialOverride = true;
          rec.native.gameReplacingSlot0 = false;
        } else if (!CompatibleGameClone(rec, r, curCheck)) {
          // A silent swap can change the shader while retaining the VFX suffix.
          rec.native.gameReplacingSlot0 = false;
          rec.native.externalMaterialOverride = curCheck != switchMat && curCheck != nativeMat &&
                                                IsGameReplacingMaterial(r, curCheck);
        }
      }
      void* layer1Sh = rec.layer1.active ? rec.layer1.resolvedShader.Get() : nullptr;
      if (!UnityApi::Alive(layer1Sh)) layer1Sh = nullptr;

      EiemRender::MaterialIntentInputs mi;
      mi.nativeSlot0Mat = ToHandle(nativeMat);
      mi.nativeSlot0Shader = ToHandle(rec.native.slot0Shader.Get());
      mi.externalMaterialOverride = rec.native.externalMaterialOverride;
      mi.gameReplacingSlot0 = rec.native.gameReplacingSlot0;
      mi.layer0SwitchMat = ToHandle(switchMat);
      mi.layer0SwitchShader = ToHandle(rec.layer0.switchShader.Get());
      mi.layer1Shader = ToHandle(layer1Sh);
      if (rec.layer1.active) mi.layer1Keywords = rec.layer1.keywords;
      mi.layer2HasAnimProps = rec.layer2.active && (!rec.layer2.animFloats.empty() || !rec.layer2.animVecs.empty());
      mi.layer2DissolveActive = rec.layer2.active && rec.layer2.hasDissolve && !rec.layer2.dissolveWaitingForMask;
      mi.layer2DissolveRequiresBaseShader = rec.layer2.dissolveRequiresBaseShader;
      mi.layer2DissolveKeyword = rec.layer2.dissolveKeyword;
      mi.wasCloneHasDirectPropWrites = rec.hw.cloneHasDirectPropWrites;
      mi.layer2PropSetShrank = rec.hw.layer2PropSetShrank;
      mi.dissolveJustEnded = rec.hw.dissolveJustEnded;

      const auto intent = EiemRender::ComposeMaterialIntent(mi);
      if (rec.hw.vfx && !intent.writeDirectToCurrentSlot0) ReleaseVfxWrites(rec.hw);
      rec.hw.layer2PropSetShrank = false;
      rec.hw.dissolveJustEnded = false;

      void* baseMatPtr = FromHandle(intent.baseMaterial);
      void* effShaderPtr = FromHandle(intent.effectiveShader);

      if (!intent.needsClone) {
        const bool hadClone = rec.hw.clonedMaterial.Get() != nullptr;
        void* oldClonePtr = rec.hw.clonedMaterial.Get();
        void* oldBase = rec.hw.baseMaterial.Get();
        void* curSlot0 = UnityApi::GetSharedMaterial(r);
        void* fallbackMat = (intent.preserveCurrentSlot0 && UnityApi::Alive(curSlot0) && curSlot0 != oldClonePtr)
                                ? curSlot0
                                : (UnityApi::Alive(baseMatPtr) ? baseMatPtr : rec.native.slot0Material.Get());
        if (intent.preserveCurrentSlot0) {
          // Game MeshMaterialController holds a private same-shader clone (e.g. *_VFXInstance
          // during dash dissolve). Keep it in slot 0 so game VFX animates natively, and write
          // Layer 2 authored props directly onto that clone (never onto shared source assets).
          if (intent.writeDirectToCurrentSlot0 && UnityApi::Alive(curSlot0) &&
              curSlot0 != oldClonePtr && curSlot0 != baseMatPtr &&
              curSlot0 != switchMat && curSlot0 != rec.layer0.originalMaterial.Get()) {
            ApplyVfxWrites(rec,curSlot0);
          } else {
            ReleaseVfxWrites(rec.hw);
          }
          if (UnityApi::Alive(baseMatPtr)) {
            rec.hw.baseMaterial = (baseMatPtr == switchMat) ? rec.layer0.switchMaterial : rec.native.slot0Material;
          }
        } else if (UnityApi::Alive(baseMatPtr) && !rec.native.externalMaterialOverride) {
          if (curSlot0 != baseMatPtr) {
            AssignSlot0MaterialRaw(r, baseMatPtr);
            rec.dirty |= EiemRender::DirtyPropertyBlock;
          }
          rec.hw.baseMaterial = (baseMatPtr == switchMat) ? rec.layer0.switchMaterial : rec.native.slot0Material;
          if (oldBase != baseMatPtr) {
            RuntimeCharacterSurface::OnBaseMaterialChanged(r, baseMatPtr);
          }
        }
        if (hadClone) {
          // Scrub oldClonePtr out of ALL material slots (including slot 1+ on multi-material meshes
          // and dead-base/extOverride cases) BEFORE destroying/releasing it so Unity never sees a destroyed Material!
          if (oldClonePtr && UnityApi::Alive(fallbackMat)) {
            ScrubSharedMaterialsArray(r, oldClonePtr, fallbackMat);
          }
          if (rec.hw.usingPooledClone) {
            ReleasePooledClone(rec);
          } else if (!rec.retiring && !releaseDepth) {
            DestroyCloneObject(rec.hw.clonedMaterial);
          } else if (releaseDepth && rec.hw.clonedMaterial.Get() != nullptr && !rec.retiring) {
            rec.retiring = true;
            releasedRenderers.push_back(r);
          }
          rec.hw.appliedShader = {};
          rec.hw.appliedShaderName.clear();
          rec.hw.appliedKeywords.clear();
          rec.hw.originalKeywords.clear();
          rec.hw.cloneHasDirectPropWrites = false;
          rec.hw.appliedDirectFloatIds.clear();
          rec.hw.appliedDirectVecIds.clear();
          rec.hw.appliedDirectTexId = 0;
        }
        if (!switchMat && !intent.preserveCurrentSlot0) rec.hw.baseMaterial = {};
      } else if (UnityApi::Alive(baseMatPtr) && UnityApi::objectInstantiate && !intent.materialDirectPropsNeeded) {
        // Pure Layer 1 (shader swap + keywords + optional static Layer 1 float/vec props baked directly
        // into the shared pooled Material clone): zero per-renderer MPB -> SRP Batcher stays 100% active
        // and all instances of the same character share ONE pooled Material!
        void* keyShader = UnityApi::Alive(effShaderPtr) ? effShaderPtr : nullptr;
        const bool bakeL1Props = rec.layer1.active && !rec.layer1.dynamicProps &&
                                 (UnityApi::matSetFloatIcall != nullptr || UnityApi::matSetFloat != nullptr);
        PooledCloneKey key{
            baseMatPtr,
            keyShader,
            intent.composedKeywords,
            bakeL1Props ? rec.layer1.floats : EiemRender::FloatPropList{},
            bakeL1Props ? rec.layer1.vecs : EiemRender::VecPropList{}};
        const bool samePool = rec.hw.usingPooledClone &&
                              rec.hw.pooledEntry != nullptr &&
                              rec.hw.pooledBakedLayer1Props == bakeL1Props &&
                              rec.hw.pooledKey == key &&
                              UnityApi::Alive(rec.hw.clonedMaterial.Get());
        if (!samePool) {
          // Copy-and-swap: acquire and assign the NEW pooled clone BEFORE releasing the OLD clone so
          // an exception or multi-material slot can NEVER leave a destroyed Material assigned to r!
          auto newEntry = AcquirePooledClone(key, baseMatPtr, keyShader);
          Ref newCl = newEntry->clonedMat;
          void* newClPtr = newCl.Get();
          void* oldClPtr = rec.hw.clonedMaterial.Get();
          void* oldBase = rec.hw.baseMaterial.Get();
          if (UnityApi::Alive(newClPtr)) {
            if (UnityApi::GetSharedMaterial(r) != newClPtr) {
              AssignSlot0MaterialRaw(r, newClPtr);
              rec.dirty |= EiemRender::DirtyPropertyBlock;
            }
            if (oldClPtr && oldClPtr != newClPtr) {
              ScrubSharedMaterialsArray(r, oldClPtr, newClPtr);
            }
          }
          ReleaseRecordClone(rec, true);
          rec.retiring = false;
          rec.hw.clonedMaterial = std::move(newCl);
          rec.hw.pooledEntry = std::move(newEntry);
          rec.hw.usingPooledClone = true;
          rec.hw.pooledBakedLayer1Props = bakeL1Props;
          rec.hw.pooledKey = std::move(key);
          rec.hw.baseMaterial = (baseMatPtr == switchMat) ? rec.layer0.switchMaterial : rec.native.slot0Material;
          if (UnityApi::Alive(keyShader)) {
            rec.hw.appliedShader = (rec.layer1.resolvedShader.Get() == keyShader)
                                       ? rec.layer1.resolvedShader
                                       : Ref::Make(keyShader, true);
            rec.hw.appliedShaderName = !rec.layer1.shaderName.empty() ? rec.layer1.shaderName : UnityApi::Name(keyShader);
          } else {
            rec.hw.appliedShader = (baseMatPtr == switchMat) ? rec.layer0.switchShader : rec.native.slot0Shader;
            rec.hw.appliedShaderName = (baseMatPtr == switchMat) ? rec.layer0.switchShaderName : rec.native.slot0ShaderName;
          }
          rec.hw.appliedKeywords = intent.composedKeywords;
          rec.hw.originalKeywords.clear();
          rec.hw.cloneHasDirectPropWrites = false;
          rec.hw.appliedDirectFloatIds.clear();
          rec.hw.appliedDirectVecIds.clear();
          rec.hw.appliedDirectTexId = 0;
          if (rec.hw.blockInstalled) rec.dirty |= EiemRender::DirtyPropertyBlock;
          if (oldBase != baseMatPtr) RuntimeCharacterSurface::OnBaseMaterialChanged(r, baseMatPtr);
        }
        void* clonedMat = rec.hw.clonedMaterial.Get();
        void* cur = UnityApi::GetSharedMaterial(r);
        if (cur != clonedMat) {
          AssignSlot0MaterialRaw(r, clonedMat);
          rec.dirty |= EiemRender::DirtyPropertyBlock;
        }
      } else if (UnityApi::Alive(baseMatPtr) && UnityApi::objectInstantiate) {
        const bool baseChanged = rec.hw.usingPooledClone ||
                                 (rec.hw.baseMaterial.Get() != baseMatPtr) ||
                                 !UnityApi::Alive(rec.hw.clonedMaterial.Get());
        Ref freshClone;
        struct FreshCloneGuard {
          Ref* ref;
          bool committed = false;
          ~FreshCloneGuard() noexcept {
            if (!committed && ref && ref->Get()) DestroyCloneObject(*ref);
          }
        } freshGuard{&freshClone};
        void* clonedMat = nullptr;
        Ref nextAppliedShader;
        std::string nextAppliedShaderName;
        std::map<std::string, bool> freshOrigKws;
        if (baseChanged) {
          // Configure the fresh private clone completely BEFORE attaching it to slot 0
          // and before releasing the previous clone (exception-safe copy-and-swap).
          void* cArgs[] = {baseMatPtr};
          freshClone = Ref::Make(Call(UnityApi::objectInstantiate, nullptr, cArgs), false);
          Require(UnityApi::Alive(freshClone.Get()) && freshClone.Get() != baseMatPtr, "compositor Material clone failed");
          UnityApi::SetDontUnloadFlag(freshClone.Get(), true);
          clonedMat = freshClone.Get();
          nextAppliedShader = (baseMatPtr == switchMat) ? rec.layer0.switchShader : rec.native.slot0Shader;
          nextAppliedShaderName = (baseMatPtr == switchMat) ? rec.layer0.switchShaderName : rec.native.slot0ShaderName;
        } else {
          if (intent.needsCopyFromBase && UnityApi::matCopyProperties) {
            // Explicitly restore previously enabled keywords (e.g. VFX_CHARACTER_DISSOLVE) BEFORE
            // clearing appliedKeywords, since CopyPropertiesFromMaterial does not strip local keywords!
            if (!rec.hw.appliedKeywords.empty()) {
              ApplyKeywordsDiff(rec, rec.hw.clonedMaterial.Get(), baseMatPtr, {});
            }
            void* srcArgs[] = {baseMatPtr};
            Call(UnityApi::matCopyProperties, rec.hw.clonedMaterial.Get(), srcArgs);
            if (UnityApi::matRenderQueueGet && UnityApi::matRenderQueueSet) {
              try {
                const int origQueue = Scalar<int>(UnityApi::matRenderQueueGet, baseMatPtr);
                const int curQueue = Scalar<int>(UnityApi::matRenderQueueGet, rec.hw.clonedMaterial.Get());
                if (origQueue >= 0 && curQueue != origQueue) {
                  int q = origQueue;
                  void* qArgs[] = {&q};
                  Call(UnityApi::matRenderQueueSet, rec.hw.clonedMaterial.Get(), qArgs);
                }
              } catch (...) {}
            }
            rec.hw.appliedKeywords.clear();
            rec.hw.cloneHasDirectPropWrites = false;
            rec.hw.appliedDirectFloatIds.clear();
            rec.hw.appliedDirectVecIds.clear();
            rec.hw.appliedDirectTexId = 0;
          }
          clonedMat = rec.hw.clonedMaterial.Get();
        }

        // Set shader BEFORE keywords and BEFORE set_sharedMaterial on fresh clones,
        // preserving the base Material's original renderQueue (Unity's set_shader resets m_CustomRenderQueue).
        void* curAppliedSh = baseChanged ? nextAppliedShader.Get() : rec.hw.appliedShader.Get();
        if (UnityApi::Alive(effShaderPtr) && curAppliedSh != effShaderPtr && UnityApi::matShaderSet) {
          int origQueue = -1;
          if (UnityApi::matRenderQueueGet) {
            try { origQueue = Scalar<int>(UnityApi::matRenderQueueGet, baseMatPtr); } catch (...) {}
          }
          void* shArgs[] = {effShaderPtr};
          Call(UnityApi::matShaderSet, clonedMat, shArgs);
          if (origQueue >= 0 && UnityApi::matRenderQueueSet) {
            try {
              const int afterQueue = UnityApi::matRenderQueueGet ? Scalar<int>(UnityApi::matRenderQueueGet, clonedMat) : -1;
              if (afterQueue != origQueue) {
                int q = origQueue;
                void* qArgs[] = {&q};
                Call(UnityApi::matRenderQueueSet, clonedMat, qArgs);
              }
            } catch (...) {}
          }
          if (baseChanged) {
            nextAppliedShader = Ref::Make(effShaderPtr, true);
            nextAppliedShaderName = UnityApi::Name(effShaderPtr);
          } else {
            rec.hw.appliedShader = Ref::Make(effShaderPtr, true);
            rec.hw.appliedShaderName = UnityApi::Name(effShaderPtr);
          }
        }

        if (baseChanged) {
          if (UnityApi::matEnableKeyword && UnityApi::matDisableKeyword) {
            for (const auto& [kw, en] : intent.composedKeywords) {
              const bool orig = UnityApi::Alive(baseMatPtr) ? UnityApi::MatIsKeywordEnabled(baseMatPtr, kw) : false;
              freshOrigKws.emplace(kw, orig);
              if (void* s = UnityApi::InternString(kw)) {
                void* kArgs[] = {s};
                Call(en ? UnityApi::matEnableKeyword : UnityApi::matDisableKeyword, clonedMat, kArgs);
              }
            }
          }
        } else if (rec.hw.appliedKeywords != intent.composedKeywords) {
          ApplyKeywordsDiff(rec, clonedMat, baseMatPtr, intent.composedKeywords);
        }

        bool wroteDirect = false;
        std::vector<int> nextDirectFloatIds;
        std::vector<int> nextDirectVecIds;
        int nextDirectTexId = 0;
        if (intent.materialDirectPropsNeeded) {
          EiemRender::PropOverrideTier tAnim, tDissolve;
          if (!rec.native.externalMaterialOverride && rec.layer2.active) {
            tAnim.floats = rec.layer2.animFloats;
            tAnim.vecs = rec.layer2.animVecs;
            if (rec.layer2.hasDissolve && !rec.layer2.dissolveWaitingForMask) {
              tDissolve.floats = rec.layer2.dissolveFloats;
              tDissolve.vecs = rec.layer2.dissolveVecs;
              tDissolve.texId = rec.layer2.dissolveTexId;
              tDissolve.texHandle = ToHandle(rec.layer2.dissolveTexture.Get());
            }
          }
          const auto direct = EiemRender::ComposePropertyOverrides({}, tAnim, tDissolve);
          for (const auto& [id, val] : direct.floats) {
            UnityApi::SetMatFloat(clonedMat, id, val);
            EiemLoadPerformance::Add(EiemLoadPerformance::Operation::MaterialValueWrite);
          }
          for (const auto& [id, ov] : direct.vecs) {
            WriteVecOverrideToMaterial(clonedMat, baseMatPtr, id, ov);
            EiemLoadPerformance::Add(EiemLoadPerformance::Operation::MaterialValueWrite);
          }
          if (direct.texId != 0 && direct.texHandle != 0 && UnityApi::matSetTexture) {
            void* texPtr = FromHandle(direct.texHandle);
            if (UnityApi::Alive(texPtr)) {
              int pid = direct.texId;
              void* args[] = {&pid, texPtr};
              Call(UnityApi::matSetTexture, clonedMat, args);
            }
          }
          wroteDirect = true;
          nextDirectFloatIds.reserve(direct.floats.size());
          for (const auto& [id, _] : direct.floats) nextDirectFloatIds.push_back(id);
          nextDirectVecIds.reserve(direct.vecs.size());
          for (const auto& [id, _] : direct.vecs) nextDirectVecIds.push_back(id);
          nextDirectTexId = direct.texId;
        }

        if (baseChanged) {
          void* oldClPtr = rec.hw.clonedMaterial.Get();
          if (UnityApi::GetSharedMaterial(r) != clonedMat) {
            AssignSlot0MaterialRaw(r, clonedMat);
            rec.dirty |= EiemRender::DirtyPropertyBlock;
          }
          if (oldClPtr && oldClPtr != clonedMat) {
            ScrubSharedMaterialsArray(r, oldClPtr, clonedMat);
          }
          ReleaseRecordClone(rec, true);
          rec.retiring = false;
          rec.hw.clonedMaterial = std::move(freshClone);
          freshGuard.committed = true;
          rec.hw.baseMaterial = (baseMatPtr == switchMat) ? rec.layer0.switchMaterial : rec.native.slot0Material;
          rec.hw.appliedShader = std::move(nextAppliedShader);
          rec.hw.appliedShaderName = std::move(nextAppliedShaderName);
          rec.hw.appliedKeywords = intent.composedKeywords;
          rec.hw.originalKeywords = std::move(freshOrigKws);
          rec.hw.cloneHasDirectPropWrites = wroteDirect;
          rec.hw.appliedDirectFloatIds = std::move(nextDirectFloatIds);
          rec.hw.appliedDirectVecIds = std::move(nextDirectVecIds);
          rec.hw.appliedDirectTexId = nextDirectTexId;
          RuntimeCharacterSurface::OnBaseMaterialChanged(r, baseMatPtr);
        } else {
          if (wroteDirect) {
            rec.hw.cloneHasDirectPropWrites = true;
            rec.hw.appliedDirectFloatIds = std::move(nextDirectFloatIds);
            rec.hw.appliedDirectVecIds = std::move(nextDirectVecIds);
            rec.hw.appliedDirectTexId = nextDirectTexId;
          }
          void* cur = UnityApi::GetSharedMaterial(r);
          if (cur != clonedMat) {
            AssignSlot0MaterialRaw(r, clonedMat);
            rec.dirty |= EiemRender::DirtyPropertyBlock;
          }
        }
      }
    }
  }

  // Stage C: Single Working MaterialPropertyBlock (Layer 1 < Layer 2 Anim < Layer 2 Dissolve)
  if (rec.dirty & EiemRender::DirtyPropertyBlock) {
    rec.dirty &= ~EiemRender::DirtyPropertyBlock;
    EiemRender::PropOverrideTier t1, t2, t3;
    if (rec.layer1.active && !rec.native.externalMaterialOverride &&
        !(rec.native.gameReplacingSlot0 && rec.layer1.HasCloneNeed()) &&
        !(rec.hw.usingPooledClone && rec.hw.pooledBakedLayer1Props)) {
      t1.floats = rec.layer1.floats;
      t1.vecs = rec.layer1.vecs;
    }
    if (rec.layer2.active && !rec.native.externalMaterialOverride) {
      t2.floats = rec.layer2.animFloats;
      t2.vecs = rec.layer2.animVecs;
      if (rec.layer2.hasDissolve && !rec.layer2.dissolveWaitingForMask) {
        t3.floats = rec.layer2.dissolveFloats;
        t3.vecs = rec.layer2.dissolveVecs;
        t3.texId = rec.layer2.dissolveTexId;
        t3.texHandle = ToHandle(rec.layer2.dissolveTexture.Get());
      }
    }
    const auto composed = EiemRender::ComposePropertyOverrides(t1, t2, t3);
    if (!composed.needsBlock) {
      if (rec.hw.blockInstalled && originalSetSlot) {
        WriteSlot0BlockRaw(r, rec.native.blockEmpty ? nullptr : rec.native.block.Get());
        rec.hw.blockInstalled = false;
        rec.hw.appliedBlock = {};
        rec.native.blockCaptured = false;
      }
    } else if (blockHooksEnabled && originalSetSlot && originalGetSlot) {
      if (!rec.hw.workBlock.Get()) rec.hw.workBlock = UnityApi::NewPropertyBlock();
      if (!rec.native.blockCaptured) {
        if (!scratchProbeBlock.Get()) scratchProbeBlock = UnityApi::NewPropertyBlock();
        if (UnityApi::mpbClear) Call(UnityApi::mpbClear, scratchProbeBlock.Get());
        ReadSlot0BlockRaw(r, scratchProbeBlock.Get());
        rec.native.blockEmpty = UnityApi::BlockIsEmpty(scratchProbeBlock.Get());
        if (!rec.native.blockEmpty) {
          if (!rec.native.block.Get()) rec.native.block = UnityApi::NewPropertyBlock();
          void* copyArgs[] = {scratchProbeBlock.Get()};
          Call(UnityApi::mpbCopyFrom, rec.native.block.Get(), copyArgs);
        }
        rec.native.blockCaptured = true;
      }
      if (rec.native.blockEmpty) {
        ReadGlobalBlockRaw(r, rec.hw.workBlock.Get());
      } else {
        void* copyArgs[] = {rec.native.block.Get()};
        Call(UnityApi::mpbCopyFrom, rec.hw.workBlock.Get(), copyArgs);
      }

      for (const auto& [id, val] : composed.floats) {
        UnityApi::SetBlockFloat(rec.hw.workBlock.Get(), id, val);
      }
      void* baseMatForVec = nullptr;
      if (!composed.vecs.empty()) {
        if (rec.native.gameReplacingSlot0) baseMatForVec = UnityApi::GetSharedMaterial(r);
        if (!UnityApi::Alive(baseMatForVec)) baseMatForVec = rec.hw.baseMaterial.Get();
        if (!UnityApi::Alive(baseMatForVec)) baseMatForVec = rec.native.slot0Material.Get();
        if (!UnityApi::Alive(baseMatForVec)) baseMatForVec = UnityApi::GetSharedMaterial(r);
      }
      for (const auto& [id, ov] : composed.vecs) {
        WriteVecOverrideToBlock(rec.hw.workBlock.Get(), baseMatForVec, id, ov);
      }
      if (composed.texId != 0 && composed.texHandle != 0 && UnityApi::mpbSetTexture) {
        void* texPtr = FromHandle(composed.texHandle);
        if (UnityApi::Alive(texPtr)) {
          int pid = composed.texId;
          void* args[] = {&pid, texPtr};
          Call(UnityApi::mpbSetTexture, rec.hw.workBlock.Get(), args);
        }
      }
      WriteSlot0BlockRaw(r, rec.hw.workBlock.Get());
      rec.hw.blockInstalled = true;
      rec.hw.appliedBlock = composed;
    }
  }

  // Stage D: PerDraw
  if (rec.dirty & EiemRender::DirtyPerDraw) {
    rec.dirty &= ~EiemRender::DirtyPerDraw;
    if (perDrawHooksEnabled && readPerDraw && originalSetPerDraw) {
      const PerDrawPatch desired = (rec.layer1.active && !rec.native.externalMaterialOverride)
                                       ? rec.layer1.perDraw
                                       : PerDrawPatch{};
      if (desired.mask != 0 || rec.hw.appliedPerDraw.mask != 0) {
        if (desired.mask != 0 && !UnityApi::Alive(rec.native.slot0Material.Get()) && UnityApi::rendererSharedMaterial) {
          void* cur = UnityApi::GetSharedMaterial(r);
          if (UnityApi::Alive(cur) && cur != rec.hw.clonedMaterial.Get() && cur != rec.layer0.switchMaterial.Get()) {
            CaptureNativeSlot0(rec, cur);
          }
        }
        PerDraw latest{};
        readPerDraw(r, perDrawSlot, &latest);
        if (!rec.native.perDrawCaptured) {
          rec.native.perDrawWord = latest[perDrawComponent];
          rec.native.perDrawCaptured = true;
        }
        const auto res = EiemRender::ComposePerDraw(
            latest[perDrawComponent], rec.native.perDrawWord, rec.hw.appliedPerDraw, desired);
        if (res.changed) {
          latest[perDrawComponent] = res.targetWord;
          WriteScope ws(WritePerDraw);
          originalSetPerDraw(r, perDrawSlot, &latest);
        }
        rec.hw.appliedPerDraw = desired;
        if (desired.mask == 0) rec.native.perDrawCaptured = false;
      }
    }
  }

  UpdateRecordCounters(rec);
}

// ---- Declarative Layer APIs ----

inline void SetSwitchAndPartLayer(void* r, const SwitchAndPartLayer& layer,
                                  std::optional<bool> seedNativeEnabled = std::nullopt) {
  if (!r || !UnityApi::Alive(r)) return;
  auto& rec = GetOrCreateRecord(r);
  const bool wasRetiredOnly = rec.retiredIntentOnly;
  rec.retiredIntentOnly = false;
  if (seedNativeEnabled.has_value() && !rec.native.enabledCaptured) {
    rec.native.enabled = *seedNativeEnabled;
    rec.native.enabledCaptured = true;
  }
  const bool switchChanged = (rec.layer0.switchMaterial.Get() != layer.switchMaterial.Get()) ||
                             (rec.layer0.originalMaterial.Get() != layer.originalMaterial.Get());
  const bool visFieldsChanged = !rec.layer0.active || wasRetiredOnly || !rec.hw.enabledWritten ||
                                rec.layer0.tracksVisibility != layer.tracksVisibility ||
                                rec.layer0.preReadyBypass != layer.preReadyBypass ||
                                rec.layer0.authorVisible != layer.authorVisible ||
                                rec.layer0.animationCompanion != layer.animationCompanion ||
                                rec.layer0.animationVisible != layer.animationVisible ||
                                rec.layer0.isOutgoingClone != layer.isOutgoingClone ||
                                rec.layer0.outgoingDesired != layer.outgoingDesired ||
                                rec.layer0.trackedMesh.Get() != layer.trackedMesh.Get();
  if (!switchChanged && !visFieldsChanged && !wasRetiredOnly && rec.dirty == EiemRender::DirtyNone) {
    return;
  }
  rec.layer0 = layer;
  rec.layer0.active = true;
  if (UnityApi::Alive(rec.layer0.switchMaterial.Get())) {
    if (!rec.layer0.switchShader.Get()) {
      CaptureShaderInfo(rec.layer0.switchMaterial.Get(), rec.layer0.switchShader, rec.layer0.switchShaderName);
    }
    if (rec.layer0.switchBaseName.empty()) {
      try { rec.layer0.switchBaseName = StripMaterialInstanceSuffix(UnityApi::Name(rec.layer0.switchMaterial.Get())); } catch (...) {}
    }
    if (switchChanged) SyncGameRendererInfoSourceSlot0(r, rec.layer0.switchMaterial.Get());
  }
  if (UnityApi::Alive(rec.layer0.originalMaterial.Get()) && !rec.native.slot0Material.Get()) {
    CaptureNativeSlot0(rec, rec.layer0.originalMaterial.Get());
  }
  if (visFieldsChanged) rec.dirty |= EiemRender::DirtyVisibility;
  if (switchChanged || wasRetiredOnly) rec.dirty |= EiemRender::DirtyBaseMaterial | EiemRender::DirtyMaterialClone;
  if (rec.dirty != EiemRender::DirtyNone) FlushRecord(rec);
}

inline void SetSwitchMaterial(void* r, const Ref& originalMat, const Ref& switchMat) {
  if (!r || !UnityApi::Alive(r)) return;
  auto& rec = GetOrCreateRecord(r);
  void* prevSwitch = rec.layer0.switchMaterial.Get();
  Ref prevSwitchShader = rec.layer0.switchShader;
  std::string prevSwitchBase = rec.layer0.switchBaseName;
  if (UnityApi::Alive(originalMat.Get())) {
    rec.layer0.originalMaterial = originalMat;
    if (!rec.native.slot0Material.Get()) CaptureNativeSlot0(rec, originalMat.Get());
  }
  void* curRaw = nullptr;
  void* curUnwrapped = nullptr;
  try {
    curRaw = UnityApi::GetSharedMaterial(r);
    curUnwrapped = (curRaw && curRaw == rec.hw.clonedMaterial.Get()) ? rec.hw.baseMaterial.Get() : curRaw;
  } catch (...) {}
  const bool switchTargetAlive = UnityApi::Alive(switchMat.Get());
  const bool slotMismatch = switchTargetAlive && (curUnwrapped != switchMat.Get()) && !rec.native.gameReplacingSlot0;
  if (prevSwitch == switchMat.Get() && !rec.native.externalMaterialOverride && !slotMismatch) {
    ReconcileSwitchSource(r, rec);
    return;
  }
  rec.layer0.switchMaterial = switchMat;
  rec.layer0.hasSwitchCapability = true;
  rec.layer0.switchShader = {};
  rec.layer0.switchShaderName.clear();
  rec.layer0.switchBaseName.clear();
  if (switchTargetAlive) {
    CaptureShaderInfo(switchMat.Get(), rec.layer0.switchShader, rec.layer0.switchShaderName);
    try { rec.layer0.switchBaseName = StripMaterialInstanceSuffix(UnityApi::Name(switchMat.Get())); } catch (...) {}
    // Keep Endfield's EntityRenderHelperMaterialController.RendererInfo.sourceMaterials[0]
    // synchronized with the switched author material so dash overlays & dissolve VFX clone
    // and restore our author material natively instead of the spawn-time placeholder!
    SyncGameRendererInfoSourceSlot0(r, switchMat.Get());
  } else {
    void* restoreMat = UnityApi::Alive(originalMat.Get()) ? originalMat.Get() : rec.native.slot0Material.Get();
    if (UnityApi::Alive(restoreMat)) SyncGameRendererInfoSourceSlot0(r, restoreMat);
  }
  const bool isReplacingCur =
      UnityApi::Alive(curUnwrapped) && IsGameReplacingMaterial(r, curUnwrapped) &&
      (SameMaterialShader(curUnwrapped,
                          switchTargetAlive ? rec.layer0.switchShader.Get() : rec.native.slot0Shader.Get(),
                          switchTargetAlive ? switchMat.Get() : rec.native.slot0Material.Get()) ||
       (prevSwitch && SameMaterialShader(curUnwrapped, prevSwitchShader.Get(), prevSwitch)));
  const bool deadMaterialSlot = (curUnwrapped != nullptr && !UnityApi::Alive(curUnwrapped));
  if (!curUnwrapped) {
    // Empty slot-0 (e.g. dash vanish sharedMaterials=[]): yield to external override;
    // do not stomp the game's vanish state while active.
    rec.native.externalMaterialOverride = true;
    rec.native.gameReplacingSlot0 = false;
  } else if (deadMaterialSlot ||
      isReplacingCur ||
      (!IsGameReplacingMaterial(r, curUnwrapped) &&
       (MatchesMaterialFamily(curUnwrapped, originalMat.Get(), rec.native.slot0Shader.Get(), rec.native.slot0BaseName) ||
        MatchesMaterialFamily(curUnwrapped, rec.native.slot0Material.Get(), rec.native.slot0Shader.Get(), rec.native.slot0BaseName) ||
        (prevSwitch && MatchesMaterialFamily(curUnwrapped, prevSwitch, prevSwitchShader.Get(), prevSwitchBase)) ||
        (switchTargetAlive && MatchesMaterialFamily(curUnwrapped, switchMat.Get(), rec.layer0.switchShader.Get(), rec.layer0.switchBaseName))))) {
    rec.native.externalMaterialOverride = false;
    rec.native.gameReplacingSlot0 = isReplacingCur;
  } else {
    // Incompatible active VFX material (e.g. different shader during dash/skill): yield until restored.
    rec.native.externalMaterialOverride = true;
    rec.native.gameReplacingSlot0 = false;
  }
  rec.dirty |= EiemRender::DirtyBaseMaterial | EiemRender::DirtyMaterialClone | EiemRender::DirtyPropertyBlock;
  FlushRecord(rec);
}

inline bool HasExternalMaterialOverride(void* r) noexcept {
  auto* rec = FindRecord(r);
  return rec && rec->native.externalMaterialOverride;
}

inline bool IsSuppressed(void* r) noexcept {
  auto* rec = FindRecord(r);
  return rec && rec->hw.suppressed;
}

inline void* CurrentLayer2BaseMaterial(void* r) noexcept {
  auto* rec = FindRecord(r);
  if (!rec || !rec->layer2.active) return nullptr;
  void* mat = rec->layer2.expectedSourceMaterial.Get();
  return UnityApi::Alive(mat) ? mat : nullptr;
}

inline bool SyncExternalOverrideIfRestored(void* r) noexcept {
  auto* rec = FindRecord(r);
  if (!rec || rec->helperInitDetached || rec->retiring ||
      (!rec->native.externalMaterialOverride && !rec->native.gameReplacingSlot0) ||
      !UnityApi::Alive(r) || !UnityApi::rendererSharedMaterial)
    return false;
  try {
    void* cur = UnityApi::GetSharedMaterial(r);
    if (!cur) return false;  // Empty material array (vanish) is still active.
    if (!UnityApi::Alive(cur)) {
      // Destroyed Material pointer restored by an unhooked game path: self-heal immediately!
      void* switchMat = rec->layer0.switchMaterial.Get();
      void* restore = UnityApi::Alive(switchMat) ? switchMat : rec->native.slot0Material.Get();
      if (!UnityApi::Alive(restore)) return false;
      AssignSlot0MaterialRaw(r, restore);
      SyncGameRendererInfoSourceSlot0(r, restore);
      rec->native.externalMaterialOverride = false;
      rec->native.gameReplacingSlot0 = false;
      rec->dirty |= EiemRender::DirtyBaseMaterial | EiemRender::DirtyMaterialClone |
                    EiemRender::DirtyPropertyBlock | EiemRender::DirtyPerDraw;
      FlushRecord(*rec);
      if (watchMaterialChanges.load(std::memory_order_relaxed))
        RuntimeCharacterSurface::OnMaterialsChanged(r);
      return true;
    }
    if (cur == rec->hw.clonedMaterial.Get()) return false;
    void* switchMat = rec->layer0.switchMaterial.Get();
    void* nativeMat = rec->native.slot0Material.Get();
    void* origMat = rec->layer0.originalMaterial.Get();
    void* l2Mat = rec->layer2.expectedSourceMaterial.Get();
    const bool cachedFamilyRejected =
        cur == rec->native.lastRejectedExternalMat.Get() &&
        rec->native.lastRejectedExternalSwitchMat == switchMat &&
        rec->native.lastRejectedExternalNativeMat == nativeMat &&
        rec->native.lastRejectedExternalOrigMat == origMat &&
        rec->native.lastRejectedExternalL2Mat == l2Mat &&
        rec->native.lastRejectedExternalL2 == rec->layer2.active;
    const bool isGameRepl = CompatibleGameClone(*rec, r, cur);
    // A dash can silently replace VFX A with a second compatible clone B.
    // Reuse the fast path only if our direct writes still belong to this instance.
    if (isGameRepl && rec->native.gameReplacingSlot0 &&
        (!rec->hw.vfx || rec->hw.vfx->material.Get() == cur)) return false;
    if (!isGameRepl && cachedFamilyRejected) return false;

    const bool isSwitchFamily = UnityApi::Alive(switchMat) &&
                                MatchesMaterialFamily(cur, switchMat, rec->layer0.switchShader.Get(), rec->layer0.switchBaseName);
    const bool isOrigFamily = (origMat || !rec->native.slot0BaseName.empty()) &&
                              MatchesMaterialFamily(cur, origMat,
                                                    rec->native.slot0Shader.Get(), rec->native.slot0BaseName);
    const bool isL2Family = rec->layer2.active &&
                            MatchesMaterialFamily(cur, l2Mat,
                                                  rec->layer2.expectedSourceShader.Get(), rec->layer2.expectedSourceBaseName);
    const bool isNativeFamily = MatchesMaterialFamily(cur, nativeMat,
                                                      rec->native.slot0Shader.Get(), rec->native.slot0BaseName);

    bool matched = false;
    if (isGameRepl) {
      matched = true;
    } else if (UnityApi::Alive(switchMat)) {
      matched = isSwitchFamily || isOrigFamily;
    } else if (rec->layer2.active) {
      matched = isL2Family || isNativeFamily;
    } else {
      matched = isNativeFamily;
    }
    if (!matched) {
      rec->native.lastRejectedExternalMat = Ref::Make(cur, true);
      rec->native.lastRejectedExternalSwitchMat = switchMat;
      rec->native.lastRejectedExternalNativeMat = nativeMat;
      rec->native.lastRejectedExternalOrigMat = origMat;
      rec->native.lastRejectedExternalL2Mat = l2Mat;
      rec->native.lastRejectedExternalL2 = rec->layer2.active;
      return false;
    }
    rec->native.lastRejectedExternalMat = {};
    if (!isGameRepl && UnityApi::Alive(switchMat))
      SyncGameRendererInfoSourceSlot0(r, switchMat);
    rec->native.externalMaterialOverride = false;
    rec->native.gameReplacingSlot0 = isGameRepl;
    if (!isSwitchFamily && !isGameRepl) {
      CaptureNativeSlot0(*rec, cur);
      if (rec->layer2.active && cur != rec->layer2.expectedSourceMaterial.Get()) {
        rec->layer2.expectedSourceMaterial = Ref::Make(cur, false);
        std::string unused;
        CaptureShaderInfo(cur, rec->layer2.expectedSourceShader, unused);
        rec->layer2.expectedSourceBaseName = StripMaterialInstanceSuffix(UnityApi::Name(cur));
      }
      if (rec->layer0.originalMaterial.Get() && cur != rec->layer0.originalMaterial.Get()) {
        rec->layer0.originalMaterial = Ref::Make(cur, false);
      }
    }
    rec->dirty |= EiemRender::DirtyBaseMaterial | EiemRender::DirtyMaterialClone |
                  EiemRender::DirtyPropertyBlock | EiemRender::DirtyPerDraw;
    FlushRecord(*rec);
    if (!isGameRepl && watchMaterialChanges.load(std::memory_order_relaxed))
      RuntimeCharacterSurface::OnMaterialsChanged(r);
    return true;
  } catch (...) {
    return false;
  }
}

inline void CheckPendingMaterialRestores(int frame) {
  if (pendingMaterialRestores.empty() || (unsigned(frame) & 7u)) return;
  // FlushRecord can remove the current entry or cause another renderer to bind.
  const std::vector<void*> keys(pendingMaterialRestores.begin(), pendingMaterialRestores.end());
  for (void* r : keys) {
    auto* rec = FindRecord(r);
    if (!rec || !UnityApi::Alive(r)) {
      pendingMaterialRestores.erase(r);
      continue;
    }
    if (SyncExternalOverrideIfRestored(r))
      RuntimeShapes::OnExternalSlotChanged(r);
  }
}

// Culling can bypass set_enabled several frames after a LOD transition.
// Visit only held or explicitly hidden records, including stand-alone rules.
// Reacquire each key: flushing can compact either registry.
inline void RecheckSuppressedVisibility() {
  static size_t cursor = 0;
  const size_t count = (std::min)(size_t(8), suppressedKeys.size());
  for (size_t i = 0; i < count && !suppressedKeys.empty(); ++i) {
    if (cursor >= suppressedKeys.size()) cursor = 0;
    void* key = suppressedKeys[cursor++];
    auto* rec = FindRecord(key);
    if (!rec || !UnityApi::Alive(key)) {
      SyncSuppressedKey(key, false);
      continue;
    }
    if (rec->retiring || rec->retiredIntentOnly || rec->helperInitDetached ||
        rec->layer0.isOutgoingClone || !ReadHardwareEnabled(key)) continue;
    if (rec->layer0.active && rec->layer0.trackedMesh.handle) {
      void* mesh = rec->layer0.trackedMesh.Get();
      if (!mesh || !RuntimeShapes::OwnsMeshForCompositor(key, mesh)) continue;
    }
    if (!rec->hw.suppressed) {
      if (!WatchesHiddenOutput(*rec)) { SyncSuppressedKey(key, false); continue; }
      // The hardware just turned on. Preserve that request for rule removal.
      rec->native.enabledCaptured = rec->native.enabled = true;
      if (rec->layer0.active) {
        RuntimeShapes::OnNativeEnabledChanged(key, true);
        rec = FindRecord(key);
        if (!rec || rec->retiring || rec->retiredIntentOnly || rec->helperInitDetached ||
            rec->layer0.isOutgoingClone) continue;
      }
    }
    rec->dirty |= EiemRender::DirtyVisibility;
    FlushRecord(*rec);
  }
}

inline bool HasInstalledBlock(void* r) noexcept {
  auto* rec = FindRecord(r);
  return rec && rec->hw.blockInstalled;
}

inline void* CurrentClonedMaterial(void* r) noexcept {
  auto* rec = FindRecord(r);
  return rec ? rec->hw.clonedMaterial.Get() : nullptr;
}

inline void UpdatePartVisibilityState(void* r, bool authorVisible, bool modelReady,
                                      bool animationCompanion, bool animationVisible,
                                      bool preReadyBypass) {
  auto* rec = FindRecord(r);
  if (!rec) return;
  rec->layer0.authorVisible = authorVisible;
  rec->layer0.animationCompanion = animationCompanion;
  rec->layer0.animationVisible = animationVisible;
  rec->layer0.preReadyBypass = preReadyBypass;
  (void)modelReady;
  rec->dirty |= EiemRender::DirtyVisibility;
  FlushRecord(*rec);
}

inline void ClearSwitchAndPartLayer(void* r, bool keepRetiredVisIntent) noexcept {
  auto* rec = FindRecord(r);
  if (!rec) return;
  const bool alive = UnityApi::Alive(r);
  const bool hadSwitch = rec->layer0.switchMaterial.Get() != nullptr || rec->layer0.hasSwitchCapability;
  const bool wasTracksVis = rec->layer0.tracksVisibility;
  const bool wasAnimComp = rec->layer0.animationCompanion;
  const bool wasSuppressed = rec->hw.suppressed;
  const bool savedNativeEnabled = rec->native.enabledCaptured ? rec->native.enabled : (alive ? ReadHardwareEnabled(r) : true);
  Ref savedMesh = rec->layer0.trackedMesh;

  rec->layer0 = {};
  if (alive && keepRetiredVisIntent && wasTracksVis) {
    rec->retiredIntentOnly = true;
    rec->native.enabled = savedNativeEnabled;
    rec->native.enabledCaptured = true;
    rec->layer0.trackedMesh = Ref::Make(savedMesh.Get(), true);
    rec->layer0.retiredCompanionHold = wasAnimComp;
    rec->hw.suppressed = wasSuppressed;
  } else {
    rec->retiredIntentOnly = false;
  }
  if (hadSwitch) rec->dirty |= EiemRender::DirtyBaseMaterial | EiemRender::DirtyMaterialClone;
  if (!rec->retiredIntentOnly) rec->dirty |= EiemRender::DirtyVisibility;
  try { FlushRecord(*rec); } catch (...) {}
  if (rec->retiredIntentOnly && !rec->layer1.active && !rec->layer2.active && !rec->retiring) {
    // Release heavy Material/MPB Refs when shrinking to retiredIntentOnly
    rec->native.slot0Material = {};
    rec->native.slot0Shader = {};
    rec->native.block = {};
    rec->hw.workBlock = {};
  }
  MaybeEraseRecord(r);
}

inline void SetSurfaceLayer(void* r, const SurfaceLayer& layer) {
  if (!r) return;
  if (layer.Empty()) {
    auto* rec = FindRecord(r);
    if (!rec || !rec->layer1.active) return;
    const bool hadVis = rec->layer1.visible.has_value();
    const bool hadMat = rec->layer1.HasCloneNeed();
    const bool hadBlk = rec->layer1.HasBlockNeed();
    const bool hadPd = rec->layer1.perDraw.mask != 0;
    rec->layer1 = {};
    if (hadVis) rec->dirty |= EiemRender::DirtyVisibility;
    if (hadMat) rec->dirty |= EiemRender::DirtyMaterialClone;
    if (hadBlk) rec->dirty |= EiemRender::DirtyPropertyBlock;
    if (hadPd) rec->dirty |= EiemRender::DirtyPerDraw;
    FlushRecord(*rec);
    MaybeEraseRecord(r);
    return;
  }
  if (!UnityApi::Alive(r)) return;
  auto& rec = GetOrCreateRecord(r);
  const bool visChanged = (rec.layer1.visible != layer.visible);
  const bool matChanged = (rec.layer1.resolvedShader.Get() != layer.resolvedShader.Get()) ||
                          (rec.layer1.keywords != layer.keywords) ||
                          (rec.layer1.shaderName != layer.shaderName) ||
                          (rec.layer1.dynamicProps != layer.dynamicProps);
  // On a compatible game VFX clone Stage C accepts only block-only
  // surface rules. A keyword/shader transition can change that eligibility
  // without changing a single property value.
  const bool blkChanged = (rec.layer1.floats != layer.floats) ||
                          (rec.layer1.vecs != layer.vecs) ||
                          (rec.native.gameReplacingSlot0 && layer.HasBlockNeed() &&
                           rec.layer1.HasCloneNeed() != layer.HasCloneNeed());
  const bool pdChanged  = (rec.layer1.perDraw != layer.perDraw);
  const bool firstActive = !rec.layer1.active;
  if (!firstActive && !visChanged && !matChanged && !blkChanged && !pdChanged) return;
  // Block-only rules skip the clone and per-draw stages. Remember their
  // native slot before a temporary VFX can replace it, for family matching.
  if (layer.HasBlockNeed() && !rec.layer1.HasBlockNeed() && UnityApi::rendererSharedMaterial &&
      !rec.native.externalMaterialOverride && !rec.native.gameReplacingSlot0 &&
      !UnityApi::Alive(rec.native.slot0Material.Get())) {
    void* cur = UnityApi::GetSharedMaterial(r);
    if (UnityApi::Alive(cur) && cur != rec.hw.clonedMaterial.Get() &&
        cur != rec.layer0.switchMaterial.Get() && !IsGameReplacingMaterial(r, cur))
      CaptureNativeSlot0(rec, cur);
  }
  rec.layer1 = layer;
  rec.layer1.active = true;
  if (firstActive || visChanged) rec.dirty |= EiemRender::DirtyVisibility;
  if (firstActive || matChanged || (blkChanged && !layer.dynamicProps && (rec.hw.usingPooledClone || layer.HasCloneNeed()))) {
    rec.dirty |= EiemRender::DirtyMaterialClone;
  }
  if (firstActive || blkChanged) rec.dirty |= EiemRender::DirtyPropertyBlock;
  if (firstActive || pdChanged)  rec.dirty |= EiemRender::DirtyPerDraw;
  if (rec.dirty != EiemRender::DirtyNone) FlushRecord(rec);
}

inline void ClearSurfaceLayer(void* r) noexcept {
  auto* rec = FindRecord(r);
  if (!rec || !rec->layer1.active) return;
  try {
    SurfaceLayer empty;
    SetSurfaceLayer(r, empty);
  } catch (...) {}
}

inline void ClearAllSurfaceLayers() noexcept {
  std::vector<void*> keys;
  keys.reserve(records.size());
  for (const auto& [r, rec] : records) {
    if (rec.layer1.active) keys.push_back(r);
  }
  for (void* r : keys) ClearSurfaceLayer(r);
}

inline void SetMaterialAnimLayer(void* r, const MaterialAnimLayer& layer) {
  if (!r) return;
  if (layer.Empty()) {
    auto* rec = FindRecord(r);
    if (!rec || !rec->layer2.active) return;
    const bool hadDissolve = rec->layer2.hasDissolve && !rec->layer2.dissolveWaitingForMask;
    const bool hadVis = rec->layer2.dissolveVisible.has_value();
    rec->layer2 = {};
    if (hadDissolve) rec->hw.dissolveJustEnded = true;
    rec->dirty |= EiemRender::DirtyMaterialClone | EiemRender::DirtyPropertyBlock;
    if (hadVis) rec->dirty |= EiemRender::DirtyVisibility;
    FlushRecord(*rec);
    MaybeEraseRecord(r);
    return;
  }
  if (!UnityApi::Alive(r)) return;
  auto& rec = GetOrCreateRecord(r);
  const bool hadDissolve = rec.layer2.active && rec.layer2.hasDissolve && !rec.layer2.dissolveWaitingForMask;
  const bool nowDissolve = layer.hasDissolve && !layer.dissolveWaitingForMask;
  if (hadDissolve && !nowDissolve) rec.hw.dissolveJustEnded = true;

  // Detect if Layer 2's direct property set shrank (requires CopyPropertiesFromMaterial)
  if (rec.hw.cloneHasDirectPropWrites) {
    auto containsAll = [](const std::vector<int>& prevIds, const auto& curList) {
      for (int id : prevIds) {
        auto it = std::lower_bound(curList.begin(), curList.end(), id,
                                   [](const auto& a, int b) { return a.first < b; });
        if (it == curList.end() || it->first != id) return false;
      }
      return true;
    };
    EiemRender::PropOverrideTier ta, td;
    ta.floats = layer.animFloats; ta.vecs = layer.animVecs;
    if (nowDissolve) { td.floats = layer.dissolveFloats; td.vecs = layer.dissolveVecs; }
    auto nextDirect = EiemRender::ComposePropertyOverrides({}, ta, td);
    if (!containsAll(rec.hw.appliedDirectFloatIds, nextDirect.floats) ||
        !containsAll(rec.hw.appliedDirectVecIds, nextDirect.vecs) ||
        (rec.hw.appliedDirectTexId != 0 && (!nowDissolve || layer.dissolveTexId != rec.hw.appliedDirectTexId))) {
      rec.hw.layer2PropSetShrank = true;
    }
  }

  const bool visChanged = (rec.layer2.dissolveVisible != layer.dissolveVisible);
  const bool wasActive = rec.layer2.active;
  const bool pureBlockAnim = wasActive && !hadDissolve && !nowDissolve && !rec.hw.layer2PropSetShrank &&
                             !rec.hw.usingPooledClone && !rec.hw.clonedMaterial.Get() && !rec.layer1.HasCloneNeed() &&
                             !rec.native.gameReplacingSlot0 &&
                             layer.animFloats.empty() && layer.animVecs.empty();
  Ref prevAdoptedMat = rec.layer2.expectedSourceMaterial;
  Ref prevAdoptedShader = rec.layer2.expectedSourceShader;
  std::string prevAdoptedBase = rec.layer2.expectedSourceBaseName;
  rec.layer2 = layer;
  rec.layer2.active = true;
  if (UnityApi::Alive(prevAdoptedMat.Get()) &&
      prevAdoptedMat.Get() != rec.layer2.expectedSourceMaterial.Get() &&
      MatchesMaterialFamily(prevAdoptedMat.Get(), rec.layer2.expectedSourceMaterial.Get(),
                            nullptr, std::string{})) {
    rec.layer2.expectedSourceMaterial = std::move(prevAdoptedMat);
    rec.layer2.expectedSourceShader = std::move(prevAdoptedShader);
    rec.layer2.expectedSourceBaseName = std::move(prevAdoptedBase);
  } else if (void* expMat = rec.layer2.expectedSourceMaterial.Get(); UnityApi::Alive(expMat)) {
    if (expMat == prevAdoptedMat.Get() && UnityApi::Alive(prevAdoptedShader.Get()) && !prevAdoptedBase.empty()) {
      rec.layer2.expectedSourceShader = std::move(prevAdoptedShader);
      rec.layer2.expectedSourceBaseName = std::move(prevAdoptedBase);
    } else {
      std::string unused;
      CaptureShaderInfo(expMat, rec.layer2.expectedSourceShader, unused);
      try { rec.layer2.expectedSourceBaseName = StripMaterialInstanceSuffix(UnityApi::Name(expMat)); } catch (...) {}
    }
  }
  if (UnityApi::Alive(rec.layer2.expectedSourceMaterial.Get()) && !rec.native.slot0Material.Get()) {
    CaptureNativeSlot0(rec, rec.layer2.expectedSourceMaterial.Get());
  }
  // Re-registering a pooled Renderer need not produce a SetMaterial event.
  // Classify once on first submission, not on every slider/frame update.
  if (!wasActive && UnityApi::rendererSharedMaterial) {
    void* cur = UnityApi::GetSharedMaterial(r);
    if (!cur || (cur != rec.hw.clonedMaterial.Get() && IsGameReplacingMaterial(r, cur))) {
      rec.native.gameReplacingSlot0 = cur && CompatibleGameClone(rec, r, cur);
      rec.native.externalMaterialOverride = !rec.native.gameReplacingSlot0;
    }
  }
  rec.dirty |= pureBlockAnim ? EiemRender::DirtyPropertyBlock
                             : (EiemRender::DirtyMaterialClone | EiemRender::DirtyPropertyBlock);
  if (visChanged) rec.dirty |= EiemRender::DirtyVisibility;
  FlushRecord(rec);
}

inline void ClearMaterialAnimLayer(void* r) noexcept {
  auto* rec = FindRecord(r);
  if (!rec || !rec->layer2.active) return;
  try {
    MaterialAnimLayer empty;
    SetMaterialAnimLayer(r, empty);
  } catch (...) {}
}

inline void ReadNativeSlot0Block(void* r, void* outBlock) noexcept {
  if (!r || !outBlock) return;
  if (UnityApi::mpbClear) {
    try { Call(UnityApi::mpbClear, outBlock); } catch (...) {}
  }
  auto* rec = FindRecord(r);
  if (rec && rec->native.blockCaptured) {
    if (!rec->native.blockEmpty && rec->native.block.Get() && UnityApi::mpbCopyFrom) {
      try {
        void* copyArgs[] = {rec->native.block.Get()};
        Call(UnityApi::mpbCopyFrom, outBlock, copyArgs);
      } catch (...) {}
    }
    return;
  }
  if (blockHooksEnabled && originalGetSlot) {
    ReadSlot0BlockRaw(r, outBlock);
  }
}

// ---- Inspection & Readback Helpers ----

#if defined(EIEM_SPLIT_TU_BUILD)
void* UnwrappedBaseMaterial(void* r, void* current) noexcept {
#else
inline void* UnwrappedBaseMaterial(void* r, void* current = nullptr) noexcept {
#endif
  if (!r) return current;
  void* cur = current;
  if (!cur && UnityApi::Alive(r)) {
    try { cur = UnityApi::GetSharedMaterial(r); } catch (...) {}
  }
  auto* rec = FindRecord(r);
  if (!rec) return cur;
  if (cur && rec->hw.clonedMaterial.Get() == cur) {
    if (void* base = rec->hw.baseMaterial.Get(); UnityApi::Alive(base)) return base;
    if (void* nat = rec->native.slot0Material.Get(); UnityApi::Alive(nat)) return nat;
  }
  if (cur != nullptr && !UnityApi::Alive(cur)) {
    if (void* base = rec->hw.baseMaterial.Get(); UnityApi::Alive(base)) return base;
    if (void* nat = rec->native.slot0Material.Get(); UnityApi::Alive(nat)) return nat;
  }
  return cur;
}

inline void RememberAnimationSource(void* r, void* mesh, void* source, uint64_t revision) noexcept {
  if (!IsGameReplacingSlot0(r)) return;
  try {
    if (!UnityApi::Alive(r) || !UnityApi::Alive(mesh) || !UnityApi::Alive(source)) return;
    void* cur = UnityApi::GetSharedMaterial(r);
    if (cur == source || !IsGameReplacingMaterial(r, cur) || IsGameReplacingMaterial(r, source)) return;
    animationHandoffs[r] = {Ref::Make(r, true), Ref::Make(mesh, true), Ref::Make(cur, true), Ref::Make(source, true), revision};
  } catch (...) {} // No provenance is safer than adopting a temporary material.
}

// Resolve a source, not the material that happens to be visible right now.
// A null result defers non-lazy tracks until the game supplies a usable base.
inline void* AnimationSource(void* r, void* mesh, uint64_t revision) {
  void* cur = UnwrappedBaseMaterial(r);
  auto prior = animationHandoffs.extract(r);
  if (!UnityApi::Alive(cur)) return nullptr;
  if (!IsGameReplacingMaterial(r, cur)) {
    if (!HasExternalMaterialOverride(r)) return cur;
    if (SyncExternalOverrideIfRestored(r)) return UnwrappedBaseMaterial(r);
  }
  auto valid = [&](void* mat) {
    return mat != cur && UnityApi::Alive(mat) && !IsGameReplacingMaterial(r, mat);
  };
  if (auto* rec = FindRecord(r)) {
    if (auto* mat = rec->layer0.switchMaterial.Get(); valid(mat)) return mat;
    if (auto* mat = rec->native.slot0Material.Get(); valid(mat)) return mat;
  }
  if (void* info = ResolveGameRendererInfo(r)) {
    void* src = nullptr;
    il2cpp_field_get_value(info, gameMatCtrl.infoSourceMatsField, &src);
    if (auto* mat = ReadMaterialSlot0(src); valid(mat)) return mat;
  }
  if (prior) {
    const auto& h = prior.mapped();
    void* source = h.source.Get();
    if (h.revision == revision && h.renderer.Get() == r && h.mesh.Get() == mesh &&
        h.replacement.Get() == cur && valid(source)) return source;
  }
  return nullptr;
}

inline std::string UnwrappedBaseShaderName(void* r, void* mat) noexcept {
  auto* rec = FindRecord(r);
  if (rec && mat && rec->hw.clonedMaterial.Get() == mat) {
    if (rec->hw.baseMaterial.Get() == rec->layer0.switchMaterial.Get() && !rec->layer0.switchShaderName.empty())
      return rec->layer0.switchShaderName;
    if (!rec->native.slot0ShaderName.empty())
      return rec->native.slot0ShaderName;
  }
  return {};
}

inline void* EffectiveShaderForDissolve(void* r, void* baseMat) noexcept {
  auto* rec = FindRecord(r);
  if (rec && rec->layer1.active) {
    if (void* sh = rec->layer1.resolvedShader.Get(); UnityApi::Alive(sh)) return sh;
  }
  if (UnityApi::Alive(baseMat) && UnityApi::matShaderGet) {
    try { return Call(UnityApi::matShaderGet, baseMat); } catch (...) {}
  }
  return nullptr;
}

inline bool ReadNativeEnabled(void* r) {
  auto* rec = FindRecord(r);
  if (rec && rec->native.enabledCaptured) return rec->native.enabled;
  return ReadHardwareEnabled(r);
}

inline bool RefreshNativeEnabledFromHardware(void* r) {
  const bool hw = ReadHardwareEnabled(r);
  if (auto* rec = FindRecord(r)) {
    if (!rec->hw.suppressed) {
      rec->native.enabled = hw;
      rec->native.enabledCaptured = true;
    }
    return rec->native.enabled;
  }
  return hw;
}

inline bool TryQueryNativeEnabled(void* r, bool& outNative) noexcept {
  auto* rec = FindRecord(r);
  if (!rec || !rec->native.enabledCaptured) return false;
  if (!rec->layer0.tracksVisibility && !rec->layer1.visible.has_value() &&
      !rec->retiredIntentOnly && !rec->hw.suppressed) return false;
  outNative = rec->native.enabled;
  return true;
}

inline bool HasRetiredIntent(void* r) noexcept {
  auto* rec = FindRecord(r);
  return rec && rec->retiredIntentOnly;
}

inline void RestoreReusedVisibility(void* r, void* newMesh) {
  auto* rec = FindRecord(r);
  if (!rec || !rec->retiredIntentOnly) return;
  const bool wasSuppressed = rec->hw.suppressed;
  const bool target = rec->native.enabled && rec->layer1.visible.value_or(true);
  rec->retiredIntentOnly = false;
  rec->layer0 = {};
  rec->hw.suppressed = rec->native.enabled && !target;
  if (wasSuppressed && WriteHardwareEnabled(r, target)) {
    static unsigned reported = 0;
    if (reported < 32) {
      ++reported;
      Log("[CONTROL-RUNTIME-VISIBILITY-RESTORE] renderer=%p mesh=%p nativeEnabled=%d", r, newMesh, int(target));
    }
  }
  MaybeEraseRecord(r);
}

inline bool TakeRetiredIntent(void* r, void* mesh, bool& outNativeEnabled, bool& outSuppressed) noexcept {
  auto* rec = FindRecord(r);
  if (!rec || !rec->retiredIntentOnly) return false;
  const bool match = (rec->layer0.trackedMesh.Get() == mesh) || rec->hw.suppressed;
  outNativeEnabled = rec->native.enabled;
  outSuppressed = rec->hw.suppressed;
  rec->retiredIntentOnly = false;
  rec->hw.suppressed = false;
  rec->layer0.retiredCompanionHold = false;
  rec->layer0.trackedMesh = {};
  // A different, unsuppressed mesh owns its own native enabled value.
  if (!match) rec->native.enabledCaptured = false;
  return match;
}

inline bool ReadNativePerDraw(void* src, std::array<uint32_t, 4>& outNative) noexcept {
  if (!readPerDraw || !UnityApi::Alive(src)) return false;
  try {
    PerDraw val{};
    readPerDraw(src, perDrawSlot, &val);
    if (auto* rec = FindRecord(src); rec && rec->hw.appliedPerDraw.mask) {
      val[perDrawComponent] = EiemRender::StripPerDrawOverlay(
          val[perDrawComponent], rec->native.perDrawWord, rec->hw.appliedPerDraw);
    }
    for (size_t i = 0; i < 4; ++i) outNative[i] = val[i];
    return true;
  } catch (...) { return false; }
}

inline bool SyncNativePerDraw(void* target, const std::array<uint32_t, 4>& nativeValue, bool fullInit) noexcept {
  if (!readPerDraw || !originalSetPerDraw || !UnityApi::Alive(target)) return false;
  try {
    PerDraw cur{};
    readPerDraw(target, perDrawSlot, &cur);
    PerDraw desired = cur;
    if (fullInit) {
      for (size_t i = 0; i < 4; ++i) desired[i] = nativeValue[i];
    } else {
      desired[perDrawComponent] = nativeValue[perDrawComponent];
    }
    if (auto* rec = FindRecord(target); rec && rec->hw.appliedPerDraw.mask) {
      rec->native.perDrawWord = desired[perDrawComponent];
      rec->native.perDrawCaptured = true;
      desired[perDrawComponent] = rec->hw.appliedPerDraw.Apply(desired[perDrawComponent]);
    }
    if (cur == desired) return false;
    WriteScope ws(WritePerDraw);
    originalSetPerDraw(target, perDrawSlot, &desired);
    return true;
  } catch (...) { return false; }
}

#if defined(EIEM_SPLIT_TU_BUILD)
void CopyPerDraw(void* source, void* target, bool stripOverlay) {
#else
inline void CopyPerDraw(void* source, void* target, bool stripOverlay = false) {
#endif
  if (!readPerDraw || !originalSetPerDraw || !UnityApi::Alive(source) || !UnityApi::Alive(target)) return;
  PerDraw val{};
  readPerDraw(source, perDrawSlot, &val);
  if (stripOverlay) {
    if (auto* sRec = FindRecord(source); sRec && sRec->hw.appliedPerDraw.mask) {
      val[perDrawComponent] = EiemRender::StripPerDrawOverlay(
          val[perDrawComponent], sRec->native.perDrawWord, sRec->hw.appliedPerDraw);
    }
    if (auto* dRec = FindRecord(target); dRec && dRec->hw.appliedPerDraw.mask) {
      dRec->native.perDrawWord = val[perDrawComponent];
      dRec->native.perDrawCaptured = true;
      val[perDrawComponent] = dRec->hw.appliedPerDraw.Apply(val[perDrawComponent]);
    }
  }
  WriteScope ws(WritePerDraw);
  originalSetPerDraw(target, perDrawSlot, &val);
}

inline uint32_t ReadNativePerDrawWord(void* r, uint32_t channelMask) noexcept {
  if (!readPerDraw || !UnityApi::Alive(r)) return 0;
  if (auto* rec = FindRecord(r); rec && (rec->hw.appliedPerDraw.mask & channelMask) && rec->native.perDrawCaptured) {
    return rec->native.perDrawWord;
  }
  PerDraw pd{};
  readPerDraw(r, perDrawSlot, &pd);
  return pd[perDrawComponent];
}

inline void HealPerDrawDrift() noexcept {
  if (!perDrawHooksEnabled || !readPerDraw || !originalSetPerDraw || perDrawKeys.empty())
    return;
  static uint32_t healSlice = 0;
  const size_t slice = size_t((healSlice++) & 63u);
  for (size_t i = slice; i < perDrawKeys.size(); i += 64) {
    void* key = perDrawKeys[i];
    auto it = records.find(key);
    if (it == records.end()) continue;
    auto& rec = it->second;
    if (!rec.hw.appliedPerDraw.mask) continue;
    void* r = rec.renderer.Get();
    if (r != key || !UnityApi::Alive(r)) continue;
    try {
      PerDraw latest{};
      readPerDraw(r, perDrawSlot, &latest);
      const auto p = rec.hw.appliedPerDraw;
      if ((latest[perDrawComponent] & p.mask) != (p.bits & p.mask)) {
        rec.native.perDrawWord = latest[perDrawComponent];
        rec.native.perDrawCaptured = true;
        latest[perDrawComponent] = p.Apply(latest[perDrawComponent]);
        WriteScope ws(WritePerDraw);
        originalSetPerDraw(r, perDrawSlot, &latest);
      }
    } catch (...) {}
  }
}

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void SweepDeadRecords() noexcept {
  for (auto it = records.begin(); it != records.end();) {
    void* r = it->second.renderer.Get();
    if (r != it->first || !UnityApi::Alive(r)) {
      ReleaseRecordClone(it->second, true);
      ClearRecordCounters(it->second);
      gameRendererInfos.erase(it->first);
      it = records.erase(it);
    } else {
      ++it;
    }
  }
  for (auto it = animationHandoffs.begin(); it != animationHandoffs.end();) {
    const auto& h = it->second;
    if (h.renderer.Get() != it->first || !UnityApi::Alive(it->first) || !UnityApi::Alive(h.mesh.Get()) ||
        !UnityApi::Alive(h.replacement.Get()) || !UnityApi::Alive(h.source.Get()))
      it = animationHandoffs.erase(it);
    else
      ++it;
  }
  if (!gameRendererInfos.empty() && gameMatCtrl.bound) {
    for (auto it = gameRendererInfos.begin(); it != gameRendererInfos.end();) {
      void* info = it->second.Get();
      void* ownerR = nullptr;
      if (info) il2cpp_field_get_value(info, gameMatCtrl.infoRendererField, &ownerR);
      if (!info || ownerR != it->first || !UnityApi::Alive(it->first)) {
        it = gameRendererInfos.erase(it);
      } else {
        ++it;
      }
    }
  }
}

// ---- MaterialSwitch Outgoing Clone Helpers ----

inline bool PrepareSwitchOutgoing(void* source, void* outgoing, void* unwrappedMaterial) {
  if (!UnityApi::goSetActive || !UnityApi::componentGo || !originalSetMaterial || !originalSetSlot || !originalSetGlobal)
    return false;
  auto obj = Ref::Make(Call(UnityApi::componentGo, outgoing), false);
  if (!UnityApi::Alive(obj.Get())) return false;
  auto& rec = GetOrCreateRecord(outgoing);
  rec.layer0 = {};
  rec.layer0.active = true;
  rec.layer0.isOutgoingClone = true;
  rec.layer0.outgoingDesired = false;
  WriteHardwareEnabled(outgoing, false);
  if (UnityApi::goGetLayer && UnityApi::goSetLayer) {
    auto srcObj = Call(UnityApi::componentGo, source);
    if (UnityApi::Alive(srcObj)) {
      auto layer = Scalar<int>(UnityApi::goGetLayer, srcObj);
      void* args[] = {&layer};
      Call(UnityApi::goSetLayer, obj.Get(), args);
    }
  }
  auto blk = UnityApi::NewPropertyBlock();
  ReadSlot0BlockRaw(source, blk.Get());
  WriteSlot0BlockRaw(outgoing, blk.Get());
  ReadGlobalBlockRaw(source, blk.Get());
  {
    WriteScope ws(WriteBlock);
    originalSetGlobal(outgoing, blk.Get());
  }
  AssignSlot0MaterialRaw(outgoing, unwrappedMaterial);
  CaptureNativeSlot0(rec, unwrappedMaterial);
  CopyPerDraw(source, outgoing, false);
  unsigned char activeFlag = 1;
  void* args[] = {&activeFlag};
  Call(UnityApi::goSetActive, obj.Get(), args);
  UpdateRecordCounters(rec);
  return true;
}

inline void ClearSwitchOutgoing(void* outgoing, void* fallback) noexcept {
  if (!outgoing) return;
  try {
    if (auto* rec = FindRecord(outgoing)) {
      rec->layer2 = {};
      rec->layer0 = {};
      rec->layer1 = {};
      ReleaseRecordClone(*rec, true);
      rec->hw.blockInstalled = false;
      rec->hw.appliedPerDraw = {};
      rec->hw.suppressed = false;
      MaybeEraseRecord(outgoing);
    }
    if (UnityApi::Alive(outgoing)) {
      WriteHardwareEnabled(outgoing, false);
      if (UnityApi::goSetActive && UnityApi::componentGo) {
        auto obj = Call(UnityApi::componentGo, outgoing);
        if (UnityApi::Alive(obj)) {
          unsigned char inactive = 0;
          void* args[] = {&inactive};
          Call(UnityApi::goSetActive, obj, args);
        }
      }
      if (originalSetMaterial && fallback) AssignSlot0MaterialRaw(outgoing, fallback);
      if (originalSetSlot) WriteSlot0BlockRaw(outgoing, nullptr);
      if (originalSetGlobal) {
        WriteScope ws(WriteBlock);
        originalSetGlobal(outgoing, nullptr);
      }
    }
  } catch (const std::exception& e) {
    Log("[RENDERER-COMPOSITOR-GAP] clearOutgoing=%s", e.what());
  }
}

// ---- Lifecycle: RetireRenderer, SuspendRenderer, ReleaseScope, HelperInitScope ----

inline void FinalizeRetireClone(RendererRecord& rec) noexcept {
  void* r = rec.renderer.Get();
  void* cl = rec.hw.clonedMaterial.Get();
  if (UnityApi::Alive(cl)) {
    void* nat = rec.native.slot0Material.Get();
    if (UnityApi::Alive(r) && UnityApi::Alive(nat)) {
      ScrubSharedMaterialsArray(r, cl, nat);
    }
    ReleaseRecordClone(rec, false);
  } else {
    ReleaseRecordClone(rec, false);
  }
  rec.retiring = false;
  if (rec.retiredIntentOnly && !rec.layer1.active && !rec.layer2.active) {
    rec.native.slot0Material = {};
    rec.native.slot0Shader = {};
    rec.native.block = {};
    rec.hw.workBlock = {};
  }
}

#if defined(EIEM_SPLIT_TU_BUILD)
void RetireRenderer(void* r, bool suspendOnly, bool keepRetiredVisIntent) noexcept {
#else
inline void RetireRenderer(void* r, bool suspendOnly, bool keepRetiredVisIntent = false) noexcept {
#endif
  auto it = records.find(r);
  if (it == records.end()) return;
  auto& rec = it->second;
  const bool alive = (rec.renderer.Get() == r) && UnityApi::Alive(r);
  ReleaseVfxWrites(rec.hw);
  const bool wasTracksVis = rec.layer0.tracksVisibility || rec.retiredIntentOnly;
  const bool wasAnimComp = rec.layer0.animationCompanion || rec.layer0.retiredCompanionHold;
  const bool wasSuppressed = rec.hw.suppressed;
  const bool savedNativeEnabled = rec.native.enabledCaptured ? rec.native.enabled : (alive ? ReadHardwareEnabled(r) : true);
  Ref savedMesh = rec.layer0.trackedMesh;

  try {
    if (alive) {
      // 1. Restore PerDraw
      if (rec.hw.appliedPerDraw.mask && perDrawHooksEnabled && readPerDraw && originalSetPerDraw) {
        PerDraw latest{};
        readPerDraw(r, perDrawSlot, &latest);
        auto res = EiemRender::ComposePerDraw(latest[perDrawComponent], rec.native.perDrawWord, rec.hw.appliedPerDraw, {});
        if (res.changed) {
          latest[perDrawComponent] = res.targetWord;
          WriteScope ws(WritePerDraw);
          originalSetPerDraw(r, perDrawSlot, &latest);
        }
      }
      // 2. Restore slot-0 MPB
      if (rec.hw.blockInstalled && originalSetSlot) {
        WriteSlot0BlockRaw(r, rec.native.blockEmpty ? nullptr : rec.native.block.Get());
      }
      // 3. Restore unwrapped native slot-0 Material
      void* nat = rec.native.slot0Material.Get();
      if (UnityApi::Alive(nat)) {
        if (rec.layer0.switchMaterial.Get()) {
          SyncGameRendererInfoSourceSlot0(r, nat);
        }
        void* cur = UnityApi::GetSharedMaterial(r);
        if (cur && (cur == rec.hw.clonedMaterial.Get() || cur == rec.layer0.switchMaterial.Get())) {
          AssignSlot0MaterialRaw(r, nat);
        }
      }
      // 4. Restore native hardware Renderer.enabled when NOT keeping retired visibility intent
      //    (e.g. ReloadRetire / ProvisionalRetire / full teardown).
      if ((!keepRetiredVisIntent || suspendOnly) && rec.native.enabledCaptured) {
        if (rec.hw.suppressed || ReadHardwareEnabled(r) != savedNativeEnabled) {
          WriteHardwareEnabled(r, savedNativeEnabled);
        }
      }
    }
  } catch (const std::exception& e) {
    if (!rec.hw.usingPooledClone) UnityApi::SetDontUnloadFlag(rec.hw.clonedMaterial.Get(), false);
    Log("[RENDERER-COMPOSITOR-GAP] retire=%s", e.what());
  }

  rec.hw.blockInstalled = false;
  rec.hw.appliedBlock = {};
  rec.hw.appliedPerDraw = {};
  rec.hw.appliedKeywords.clear();
  rec.hw.originalKeywords.clear();
  rec.hw.appliedShader = {};
  rec.hw.appliedShaderName.clear();
  rec.hw.cloneHasDirectPropWrites = false;
  rec.hw.baseMaterial = {};
  rec.native.blockCaptured = false;
  rec.native.perDrawCaptured = false;
  rec.native.externalMaterialOverride = false;
  rec.native.gameReplacingSlot0 = false;
  // Retain gameRendererInfos for still-alive Renderers across F10 reloads because the game
  // does not re-run EntityRenderHelperMaterialController.Init on reused models; SweepDeadRecords
  // reclaims dead Renderers automatically.
  if (!suspendOnly && !alive) gameRendererInfos.erase(r);
  rec.layer0 = {};
  rec.layer1 = {};
  rec.layer2 = {};
  rec.dirty = EiemRender::DirtyNone;

  if (releaseDepth > 0 && !suspendOnly && rec.hw.clonedMaterial.Get() != nullptr) {
    if (!rec.retiring) releasedRenderers.push_back(r);
    rec.retiring = true;
  } else {
    FinalizeRetireClone(rec);
  }

  if (alive && keepRetiredVisIntent && wasTracksVis && !suspendOnly) {
    rec.retiredIntentOnly = true;
    rec.native.enabled = savedNativeEnabled;
    rec.native.enabledCaptured = true;
    rec.layer0.trackedMesh = Ref::Make(savedMesh.Get(), true);
    rec.layer0.retiredCompanionHold = wasAnimComp;
    rec.hw.suppressed = wasSuppressed;
    // Release heavy native Refs immediately ONLY if clone finalization is not deferred;
    // otherwise FinalizeRetireClone() needs native.slot0Material for ScrubSharedMaterialsArray first.
    if (!rec.retiring) {
      rec.native.slot0Material = {};
      rec.native.slot0Shader = {};
      rec.native.block = {};
      rec.hw.workBlock = {};
    }
    UpdateRecordCounters(rec);
    return;
  }

  rec.hw.suppressed = false;
  if (!rec.retiring) {
    ClearRecordCounters(rec);
    records.erase(it);
  } else {
    UpdateRecordCounters(rec);
  }
}

void EnterReleaseScope() noexcept { ++releaseDepth; }
void LeaveReleaseScope() noexcept {
  if (--releaseDepth != 0) return;
  auto list = std::move(releasedRenderers);
  releasedRenderers.clear();
  for (void* r : list) {
    auto it = records.find(r);
    if (it == records.end()) continue;
    if (it->second.retiring) FinalizeRetireClone(it->second);
    MaybeEraseRecord(r);
  }
  auto clones = std::move(deferredDestroyClones);
  deferredDestroyClones.clear();
  for (auto& cl : clones) DestroyCloneObject(cl);
}

struct ReleaseScope {
  ReleaseScope() noexcept { EnterReleaseScope(); }
  ~ReleaseScope() noexcept { LeaveReleaseScope(); }
  ReleaseScope(const ReleaseScope&) = delete;
  ReleaseScope& operator=(const ReleaseScope&) = delete;
};

struct HelperInitScope {
  std::vector<void*> detached;

  HelperInitScope(void* helperObj, void* renderersList) noexcept {
    if (!UnityApi::Main() || records.empty() ||
        (activeMatCount.load(std::memory_order_relaxed) == 0 &&
         activeBlockCount.load(std::memory_order_relaxed) == 0)) return;
    bool anyListTracked = false;
    auto detachOne = [&](void* r) {
      if (!r) return;
      auto* rec = FindRecord(r);
      if (!rec) return;
      if (!UnityApi::Alive(r)) return;
      anyListTracked = true;
      if (rec->helperInitDetached) return;
      // Fast-path: untouched renderers with no installed MPB, cloned material, switch capability,
      // or Layer-1/2 material need do not need slot0 unwrap/repair or post-InitAll re-flush!
      if (!rec->hw.blockInstalled && !rec->hw.clonedMaterial.handle &&
          !rec->layer0.hasSwitchCapability && !rec->layer1.HasCloneNeed() && !rec->layer2.active) {
        return;
      }
      rec->helperInitDetached = true;
      detached.push_back(r);
      try {
        if (rec->hw.blockInstalled && originalSetSlot) {
          WriteSlot0BlockRaw(r, rec->native.blockEmpty ? nullptr : rec->native.block.Get());
          rec->hw.blockInstalled = false;
          rec->native.blockCaptured = false;
        }
        void* cur = UnityApi::GetSharedMaterial(r);
        void* nat = rec->native.slot0Material.Get();
        void* base = rec->hw.baseMaterial.Get();
        if (!cur) {
          rec->native.externalMaterialOverride = true;
          rec->native.gameReplacingSlot0 = false;
        } else if (!UnityApi::Alive(cur) && UnityApi::Alive(nat)) {
          AssignSlot0MaterialRaw(r, nat);
          Log("[MATERIAL-ANIMATION-REPAIR] phase=pre-helper-init renderer=%p restoredSource=%p", r, nat);
        } else if (rec->hw.clonedMaterial.Get() && cur == rec->hw.clonedMaterial.Get()) {
          void* unwrap = UnityApi::Alive(base) ? base : nat;
          if (UnityApi::Alive(unwrap)) AssignSlot0MaterialRaw(r, unwrap);
        }
      } catch (const std::exception& e) {
        Log("[RENDERER-COMPOSITOR-GAP] preHelperInit=%s", e.what());
      }
    };

    if (renderersList) {
      try {
        static void *cachedListClass = nullptr, *cachedItemsField = nullptr, *cachedSizeField = nullptr;
        auto klass = il2cpp_object_get_class(renderersList);
        if (klass && klass != cachedListClass) {
          void *iter = nullptr, *itemsF = nullptr, *sizeF = nullptr;
          while (auto field = il2cpp_class_get_fields(klass, &iter)) {
            auto name = il2cpp_field_get_name(field);
            if (name && std::strcmp(name, "_items") == 0) itemsF = field;
            if (name && std::strcmp(name, "_size") == 0) sizeF = field;
          }
          if (itemsF && sizeF) {
            cachedListClass = klass;
            cachedItemsField = itemsF;
            cachedSizeField = sizeF;
          }
        }
        if (klass == cachedListClass && cachedItemsField && cachedSizeField) {
          void* items = nullptr;
          int size = 0;
          size_t capacity = 0;
          il2cpp_field_get_value(renderersList, cachedItemsField, &items);
          il2cpp_field_get_value(renderersList, cachedSizeField, &size);
          if (size > 0 && items && ArrayLength(items, &capacity) && size_t(size) <= capacity) {
            for (int i = 0; i < size; ++i) {
              void* r = nullptr;
              if (CopyRaw(static_cast<const char*>(items) + 32 + i * sizeof(void*), &r, sizeof(r))) {
                detachOne(r);
              }
            }
          }
        }
      } catch (...) {}
    }
    // Hit-only rule: only walk child Renderers under helperObj when this helper already
    // owns a tracked/detachable renderer (e.g. a modded/ruled character with a newly attached weapon),
    // never on unmatched props, rocks, trees, enemies, or background NPCs!
    if (UnityApi::Alive(helperObj) && (UnityApi::componentGoIcall || UnityApi::componentGo) &&
        (anyListTracked || UnityApi::HasAnyDetachableHelperRoots())) {
      try {
        void* go = UnityApi::ComponentGo(helperObj);
        if (UnityApi::Alive(go) && (anyListTracked || UnityApi::IsDetachableHelperRoot(go)))
          UnityApi::ForEachRenderer(go, detachOne);
      } catch (...) {}
    }
  }

  ~HelperInitScope() noexcept {
    for (void* r : detached) {
      auto* rec = FindRecord(r);
      if (!rec) continue;
      rec->helperInitDetached = false;
      rec->dirty |= EiemRender::DirtyMaterialClone | EiemRender::DirtyPropertyBlock;
      try { FlushRecord(*rec); }
      catch (const std::exception& e) { Log("[RENDERER-COMPOSITOR-GAP] postHelperInit=%s", e.what()); }
    }
  }

  HelperInitScope(const HelperInitScope&) = delete;
  HelperInitScope& operator=(const HelperInitScope&) = delete;
};

// ---- All 7 Unity Renderer Hooks ----

// 1. Renderer::set_enabled(bool)
inline void HookSetEnabled(void* r, bool req) {
  if (!activeVisCount.load(std::memory_order_relaxed) ||
      (internalWriteMask & WriteVis) ||
      !RuntimeShapes::IsVisibilityRuntimeEnabled() ||
      !UnityApi::OnMainThreadFast()) {
    originalSetEnabled(r, req);
    return;
  }
  bool output = req;
  try {
    if (auto* rec = FindRecord(r); rec && UnityApi::Alive(r)) {
      rec->native.enabled = req;
      rec->native.enabledCaptured = true;
      bool ownsMesh = true;
      if ((rec->layer0.active || rec->retiredIntentOnly) && rec->layer0.trackedMesh.handle && !rec->layer0.isOutgoingClone) {
        ownsMesh = RuntimeShapes::OwnsMeshForCompositor(r, rec->layer0.trackedMesh.Get());
      }
      if (rec->layer0.active && ownsMesh && !rec->layer0.isOutgoingClone) {
        RuntimeShapes::OnNativeEnabledChanged(r, req);
        // Re-fetch in case callback modified layer0/layer2
        rec = FindRecord(r);
      }
      if (rec) {
        output = EiemRender::ComposeVisibility(BuildVisInputs(*rec, ownsMesh));
        const bool prevSuppressed = rec->hw.suppressed;
        rec->hw.enabledWritten = true;
        rec->hw.appliedEnabled = output;
        rec->hw.suppressed = !rec->layer0.isOutgoingClone && req && !output;
        if (rec->hw.suppressed != prevSuppressed) UpdateRecordCounters(*rec);
      }
    }
  } catch (const std::exception& e) {
    Log("[CONTROL-RUNTIME-GAP] nativeEnabled=%s", e.what());
  }
  originalSetEnabled(r, output);
}

// 2. Renderer::get_enabled()
inline bool HookGetEnabled(void* r) {
  if (RuntimeShapes::IsCaptureScopeActive() || !RuntimeShapes::IsVisibilityRuntimeEnabled()) return originalGetEnabled(r);
  if (!activeVisCount.load(std::memory_order_relaxed) || !UnityApi::OnMainThreadFast()) {
    return originalGetEnabled(r);
  }
  try {
    if (auto* rec = FindRecord(r); rec && UnityApi::Alive(r)) {
      const bool manages = rec->hw.suppressed || rec->layer0.tracksVisibility ||
                           rec->layer1.visible.has_value() || rec->retiredIntentOnly;
      if (manages && rec->native.enabledCaptured) {
        if (rec->hw.suppressed || !rec->layer0.trackedMesh.handle ||
            RuntimeShapes::OwnsMeshForCompositor(r, rec->layer0.trackedMesh.Get())) {
          return rec->native.enabled;
        }
      }
    }
  } catch (const std::exception& e) {
    Log("[CONTROL-RUNTIME-GAP] nativeEnabledRead=%s", e.what());
  }
  return originalGetEnabled(r);
}

// 3. Renderer::SetMaterial & SetMaterialArray (1-arg and 2-arg List<Material> overloads)
template<typename CallOriginal>
inline void HandleSetMaterialsImpl(void* r, CallOriginal&& callOriginal) {
  if ((internalWriteMask & WriteMat) || !UnityApi::OnMainThreadFast()) {
    callOriginal();
    return;
  }
  const bool hasTracked = activeMatCount.load(std::memory_order_relaxed) != 0 ||
                          activePerDrawCount.load(std::memory_order_relaxed) != 0 ||
                          !pendingMaterialRestores.empty();
  const bool watch = watchMaterialChanges.load(std::memory_order_relaxed);
  if (!hasTracked && !watch) {
    callOriginal();
    return;
  }
  RendererRecord* rec = hasTracked ? FindRecord(r) : nullptr;
  if (!rec) {
    callOriginal();
    if (watch) RuntimeCharacterSurface::OnMaterialsChanged(r);
    return;
  }
  // Only a tracked, external material write. Includes the native setter.
  EiemFrameTrace::Span materialTrace(EiemFrameTrace::Kind::MaterialSlot);
  if (rec->hw.blockInstalled && originalSetSlot) {
    try {
      WriteSlot0BlockRaw(r, rec->native.blockEmpty ? nullptr : rec->native.block.Get());
      rec->hw.blockInstalled = false;
      rec->native.blockCaptured = false;
    } catch (...) {}
  }
  {
    WriteScope ws(WriteMat);
    callOriginal();
  }
  bool suppressSurfaceNotify = false;
  try {
    rec = FindRecord(r);
    if (rec && UnityApi::Alive(r)) {
      void* cur = UnityApi::GetSharedMaterial(r);
      // Two nulls mean an empty game slot, not a re-assignment of our clone.
      if (!cur || cur != rec->hw.clonedMaterial.Get()) {
        if (void* oldCl = rec->hw.clonedMaterial.Get(); oldCl != nullptr) {
          void* scrubMat = UnityApi::Alive(cur)
                               ? cur
                               : (UnityApi::Alive(rec->layer0.switchMaterial.Get())
                                      ? rec->layer0.switchMaterial.Get()
                                      : rec->native.slot0Material.Get());
          if (UnityApi::Alive(scrubMat)) ScrubSharedMaterialsArray(r, oldCl, scrubMat);
          ReleaseRecordClone(*rec, true);
          rec->retiring = false;
          rec->hw.baseMaterial = {};
          rec->hw.appliedShader = {};
          rec->hw.appliedShaderName.clear();
          rec->hw.appliedKeywords.clear();
          rec->hw.originalKeywords.clear();
          rec->hw.cloneHasDirectPropWrites = false;
        }
        // Self-heal if an unhooked game path restored a destroyed Material object pointer
        // (distinct from cur == nullptr, which is an intentional empty sharedMaterials=[] vanish).
        if (cur != nullptr && !UnityApi::Alive(cur) && !rec->helperInitDetached) {
          void* sw = rec->layer0.switchMaterial.Get();
          void* restore = UnityApi::Alive(sw) ? sw : rec->native.slot0Material.Get();
          if (UnityApi::Alive(restore)) {
            AssignSlot0MaterialRaw(r, restore);
            cur = restore;
          }
        }
        void* switchMat = rec->layer0.switchMaterial.Get();
        const bool isSwitchFamily = UnityApi::Alive(switchMat) &&
                                    MatchesMaterialFamily(cur, switchMat, rec->layer0.switchShader.Get(),
                                                          rec->layer0.switchBaseName);
        const bool hasOrigMat = rec->layer0.originalMaterial.Get() || !rec->native.slot0BaseName.empty();
        const bool isOrigMat = hasOrigMat &&
                               MatchesMaterialFamily(cur, rec->layer0.originalMaterial.Get(),
                                                     rec->native.slot0Shader.Get(), rec->native.slot0BaseName);
        const bool hasExpectedL2 = rec->layer2.expectedSourceMaterial.Get() || !rec->layer2.expectedSourceBaseName.empty();
        const bool isExpectedL2 = hasExpectedL2 &&
                                  MatchesMaterialFamily(cur, rec->layer2.expectedSourceMaterial.Get(),
                                                        rec->layer2.expectedSourceShader.Get(),
                                                        rec->layer2.expectedSourceBaseName);
        const bool hasNativeBase = UnityApi::Alive(rec->native.slot0Material.Get()) || !rec->native.slot0BaseName.empty();
        const bool isNativeBase = hasNativeBase &&
                                  MatchesMaterialFamily(cur, rec->native.slot0Material.Get(),
                                                        rec->native.slot0Shader.Get(), rec->native.slot0BaseName);
        const bool isGameRepl = CompatibleGameClone(*rec, r, cur);
        bool extOverride = false;
        bool gameReplacing = false;
        // Yield immediately whenever the game swaps slot 0 to an incompatible combat/skill VFX
        // shader (or empty vanish array), while coexisting natively with MeshMaterialController's
        // same-shader clones (e.g. *_VFXInstance during dash dissolve) and same-family runtime clones.
        if (!cur || !rec->helperInitDetached) {
          if (!UnityApi::Alive(cur)) {
            extOverride = true;
          } else if (isGameRepl) {
            extOverride = false;
            gameReplacing = true;
          } else if (UnityApi::Alive(switchMat)) {
            if (!isSwitchFamily && !isOrigMat) extOverride = true;
          } else if (rec->layer2.active && hasExpectedL2 && !isExpectedL2) {
            extOverride = true;
          } else if (hasNativeBase && !isNativeBase) {
            extOverride = true;
          }
        }
        const bool prevExt = rec->native.externalMaterialOverride;
        const bool prevRepl = rec->native.gameReplacingSlot0;
        rec->native.externalMaterialOverride = extOverride;
        rec->native.gameReplacingSlot0 = (!extOverride && gameReplacing);
        if ((extOverride != prevExt || rec->native.gameReplacingSlot0 != prevRepl) &&
            settings.Get().detailedDiagnostics) {
          // Reserve exit diagnostics even when a single dash replaces 64+ slots.
          static unsigned enterLogs = 0, exitLogs = 0;
          auto& extLogs = (gameReplacing || extOverride) ? enterLogs : exitLogs;
          if (extLogs < 64) {
            ++extLogs;
            std::string curName = UnityApi::Alive(cur) ? UnityApi::Name(cur) : "<null>";
            Log("[RENDERER-COMPOSITOR-EXTERNAL] renderer=%p cur=%s extOverride=%d gameReplacing=%d isSwitch=%d isOrig=%d isL2=%d",
                r, curName.c_str(), int(extOverride), int(rec->native.gameReplacingSlot0),
                int(isSwitchFamily), int(isOrigMat), int(isExpectedL2));
          }
        }
        if (!isSwitchFamily && !gameReplacing && !extOverride && UnityApi::Alive(cur)) {
          CaptureNativeSlot0(*rec, cur);
          if (rec->layer2.active && isExpectedL2 && cur != rec->layer2.expectedSourceMaterial.Get()) {
            rec->layer2.expectedSourceMaterial = Ref::Make(cur, false);
            std::string unused;
            CaptureShaderInfo(cur, rec->layer2.expectedSourceShader, unused);
            try { rec->layer2.expectedSourceBaseName = StripMaterialInstanceSuffix(UnityApi::Name(cur)); } catch (...) {}
          }
          if (rec->layer0.originalMaterial.Get() && isOrigMat && cur != rec->layer0.originalMaterial.Get()) {
            rec->layer0.originalMaterial = Ref::Make(cur, false);
          }
        }
        if (extOverride && rec->layer2.hasDissolve) {
          RuntimeMaterials::OnExternalSlotReplaced(r);
          rec = FindRecord(r);
        }
      }
      if (rec) {
        if (UnityApi::Alive(cur)) ReconcileSwitchSource(r, *rec);
        rec->dirty |= EiemRender::DirtyBaseMaterial | EiemRender::DirtyMaterialClone |
                      EiemRender::DirtyPropertyBlock | EiemRender::DirtyPerDraw;
        FlushRecord(*rec);
        suppressSurfaceNotify = rec->native.externalMaterialOverride || rec->native.gameReplacingSlot0;
      }
    }
  } catch (const std::exception& e) {
    Log("[RENDERER-COMPOSITOR-GAP] setMaterial=%s", e.what());
  }
  RuntimeShapes::OnExternalSlotChanged(r);
  if (watch && !suppressSurfaceNotify) RuntimeCharacterSurface::OnMaterialsChanged(r);
}

inline void HookSetMaterial(void* r, void* mat) {
  HandleSetMaterialsImpl(r, [&] { originalSetMaterial(r, mat); });
}

inline void HookSetMaterialArray(void* r, void* mats) {
  HandleSetMaterialsImpl(r, [&] { originalSetMaterialArray(r, mats); });
}

inline void HookSetMaterialArrayLen(void* r, void* mats, int len) {
  HandleSetMaterialsImpl(r, [&] { originalSetMaterialArrayLen(r, mats, len); });
}

// 4. Renderer::Internal_SetPropertyBlockMaterialIndex(block, slot)
inline void HookSetSlot(void* r, void* block, int slot) {
  originalSetSlot(r, block, slot);
  if (slot != kAuthoredSlot ||
      !activeBlockCount.load(std::memory_order_relaxed) ||
      (internalWriteMask & WriteBlock) ||
      !UnityApi::OnMainThreadFast()) {
    return;
  }
  EiemLoadPerformance::Scope perf(EiemLoadPerformance::MaterialSlot);
  if (auto* rec = FindRecord(r); rec && rec->hw.blockInstalled && UnityApi::Alive(r)) {
    perf.hit = true;
    try {
      rec->native.blockCaptured = false;
      rec->dirty |= EiemRender::DirtyPropertyBlock;
      FlushRecord(*rec);
    } catch (const std::exception& e) {
      Log("[RENDERER-COMPOSITOR-GAP] setSlot=%s", e.what());
    }
  }
}

// 5. Renderer::Internal_SetPropertyBlock(block) (global MPB)
inline void HookSetGlobal(void* r, void* block) {
  originalSetGlobal(r, block);
  if (!activeBlockCount.load(std::memory_order_relaxed) ||
      (internalWriteMask & WriteBlock) ||
      !UnityApi::OnMainThreadFast()) {
    return;
  }
  EiemLoadPerformance::Scope perf(EiemLoadPerformance::MaterialGlobal);
  if (auto* rec = FindRecord(r); rec && rec->hw.blockInstalled && rec->native.blockEmpty && UnityApi::Alive(r)) {
    perf.hit = true;
    try {
      rec->dirty |= EiemRender::DirtyPropertyBlock;
      FlushRecord(*rec);
    } catch (const std::exception& e) {
      Log("[RENDERER-COMPOSITOR-GAP] setGlobal=%s", e.what());
    }
  }
}

// 6. Renderer::Internal_GetPropertyBlockMaterialIndex(block, slot)
inline void HookGetSlot(void* r, void* block, int slot) {
  originalGetSlot(r, block, slot);
  if (slot != kAuthoredSlot ||
      (internalWriteMask & InternalReadBlock) ||
      !activeBlockCount.load(std::memory_order_relaxed) ||
      !UnityApi::OnMainThreadFast()) {
    return;
  }
  EiemLoadPerformance::Scope perf(EiemLoadPerformance::MaterialRead);
  if (auto* rec = FindRecord(r); rec && rec->hw.blockInstalled) {
    perf.hit = true;
    try {
      if (rec->native.blockEmpty) {
        if (UnityApi::mpbClear) Call(UnityApi::mpbClear, block);
      } else if (rec->native.block.Get() && UnityApi::mpbCopyFrom) {
        void* args[] = {rec->native.block.Get()};
        Call(UnityApi::mpbCopyFrom, block, args);
      }
    } catch (const std::exception& e) {
      Log("[RENDERER-COMPOSITOR-GAP] getSlot=%s", e.what());
    }
  }
}

// 7. Renderer::SetCustomPerDrawData_Injected(idx, vec4*)
inline void HookSetPerDraw(void* r, int index, const PerDraw* value) {
  if (index != perDrawSlot ||
      !value ||
      !activePerDrawCount.load(std::memory_order_relaxed) ||
      (internalWriteMask & WritePerDraw) ||
      !UnityApi::OnMainThreadFast()) {
    originalSetPerDraw(r, index, value);
    return;
  }
  if (auto* rec = FindRecord(r); rec && rec->hw.appliedPerDraw.mask) {
    PerDraw next = *value;
    rec->native.perDrawWord = next[perDrawComponent];
    rec->native.perDrawCaptured = true;
    next[perDrawComponent] = rec->hw.appliedPerDraw.Apply(next[perDrawComponent]);
    originalSetPerDraw(r, index, &next);
    return;
  }
  originalSetPerDraw(r, index, value);
}

// ---- Installation (called once right after UnityApi::Bind) ----

#if !defined(EIEM_SPLIT_TU_BUILD)
inline
#endif
void Install(void** assemblies, size_t count) noexcept {
  // 1. Visibility hooks (set_enabled / get_enabled)
  try {
    auto setEn = UnityApi::ResolveIcall<void*>("UnityEngine.Renderer::set_enabled(System.Boolean)",
                                               "UnityEngine.Renderer::set_enabled");
    auto getEn = UnityApi::ResolveIcall<void*>("UnityEngine.Renderer::get_enabled()",
                                               "UnityEngine.Renderer::get_enabled");
    if (setEn && getEn && !installed.count(setEn) && !installed.count(getEn)) {
      if (Entry::InstallAddress(setEn, "Renderer.set_enabled", (void*)HookSetEnabled, (void**)&originalSetEnabled) &&
          Entry::InstallAddress(getEn, "Renderer.get_enabled", (void*)HookGetEnabled, (void**)&originalGetEnabled)) {
        visibilityHooksEnabled = true;
      }
    }
  } catch (const std::exception& e) {
    Log("[RENDERER-COMPOSITOR-GAP] visibilityHooks=%s", e.what());
  }

  // 2. MaterialPropertyBlock + Material slot hooks
  try {
    auto slotFn = UnityApi::ResolveIcall<void*>("UnityEngine.Renderer::Internal_SetPropertyBlockMaterialIndex");
    auto globFn = UnityApi::ResolveIcall<void*>("UnityEngine.Renderer::Internal_SetPropertyBlock");
    auto getFn  = UnityApi::ResolveIcall<void*>("UnityEngine.Renderer::Internal_GetPropertyBlockMaterialIndex");
    if (slotFn && globFn && getFn &&
        !installed.count(slotFn) && !installed.count(globFn) && !installed.count(getFn)) {
      if (Entry::InstallAddress(slotFn, "Renderer.Internal_SetPropertyBlockMaterialIndex", (void*)HookSetSlot, (void**)&originalSetSlot) &&
          Entry::InstallAddress(globFn, "Renderer.Internal_SetPropertyBlock", (void*)HookSetGlobal, (void**)&originalSetGlobal) &&
          Entry::InstallAddress(getFn, "Renderer.Internal_GetPropertyBlockMaterialIndex", (void*)HookGetSlot, (void**)&originalGetSlot)) {
        blockHooksEnabled = true;
      }
    }
    auto setMat = UnityApi::ResolveIcall<void*>("UnityEngine.Renderer::SetMaterial(UnityEngine.Material)");
    auto setArr = UnityApi::ResolveIcall<void*>("UnityEngine.Renderer::SetMaterialArray(UnityEngine.Material[])");
    auto setArrLen = UnityApi::ResolveIcall<void*>("UnityEngine.Renderer::SetMaterialArray(UnityEngine.Material[],System.Int32)");
    if (setMat && !installed.count(setMat)) {
      Entry::InstallAddress(setMat, "Renderer.SetMaterial", (void*)HookSetMaterial, (void**)&originalSetMaterial);
    }
    if (setArr && !installed.count(setArr)) {
      Entry::InstallAddress(setArr, "Renderer.SetMaterialArray", (void*)HookSetMaterialArray, (void**)&originalSetMaterialArray);
    }
    if (setArrLen && !installed.count(setArrLen)) {
      Entry::InstallAddress(setArrLen, "Renderer.SetMaterialArrayLen", (void*)HookSetMaterialArrayLen, (void**)&originalSetMaterialArrayLen);
    }
    materialHooksEnabled = (originalSetMaterial != nullptr);
  } catch (const std::exception& e) {
    Log("[RENDERER-COMPOSITOR-GAP] materialHooks=%s", e.what());
  }

  // 3. PerDraw hook (CustomPerDrawDataChannelUtils slot + component)
  try {
    auto rendererCls = UnityApi::rendererClass ? UnityApi::rendererClass : FindClass("UnityEngine", "Renderer", assemblies, count);
    auto channelCls  = FindClass("Beyond.Rendering", "CustomPerDrawDataChannelUtils", assemblies, count);
    if (rendererCls && channelCls && il2cpp_field_static_get_value) {
      auto readLiteral = [&](const char* name, int& outVal) -> bool {
        void* iter = nullptr;
        while (auto f = il2cpp_class_get_fields(channelCls, &iter)) {
          auto fn = il2cpp_field_get_name(f);
          if (!fn || std::strcmp(fn, name) != 0) continue;
          if (!(il2cpp_field_get_flags(f) & 0x40)) return false;
          il2cpp_field_static_get_value(f, &outVal);
          return true;
        }
        return false;
      };
      int s = -1, c = -1;
      if (readLiteral("CHARACTER_PARAMS_INDEX", s) &&
          readLiteral("CHARACTER_ENVIRONMENT_EFFECT_INTENSITY_CHANNEL", c) &&
          s >= 0 && s <= 15 && c >= 0 && c < 4 &&
          Exact(rendererCls, "GetCustomPerDrawData_Injected", {"System.Int32", "UnityEngine.Vector4&"}, "System.Void", false) &&
          Exact(rendererCls, "SetCustomPerDrawData_Injected", {"System.Int32", "UnityEngine.Vector4&"}, "System.Void", false)) {
        auto rd = UnityApi::ResolveIcall<PerDrawReadFn>(
            "UnityEngine.Renderer::GetCustomPerDrawData_Injected(System.Int32,UnityEngine.Vector4&)");
        auto wr = UnityApi::ResolveIcall<void*>(
            "UnityEngine.Renderer::SetCustomPerDrawData_Injected(System.Int32,UnityEngine.Vector4&)");
        if (rd && wr && !installed.count(wr) &&
            Entry::InstallAddress(wr, "Renderer.SetCustomPerDrawData_Injected", (void*)HookSetPerDraw, (void**)&originalSetPerDraw)) {
          readPerDraw = rd;
          perDrawSlot = s;
          perDrawComponent = c;
          perDrawHooksEnabled = true;
        }
      }
    }
  } catch (const std::exception& e) {
    Log("[RENDERER-COMPOSITOR-GAP] perDrawHook=%s", e.what());
  }

  // 4. Native EntityRenderHelperMaterialController.RendererInfo & MeshMaterialController binding
  try {
    auto matCtrlCls = FindClass("Beyond.Rendering", "EntityRenderHelperMaterialController", assemblies, count);
    if (matCtrlCls && il2cpp_class_get_fields && il2cpp_class_get_nested_types) {
      auto findField = [](void* klass, const char* name) -> void* {
        void* iter = nullptr;
        while (auto f = il2cpp_class_get_fields(klass, &iter)) {
          auto fn = il2cpp_field_get_name(f);
          if (fn && std::strcmp(fn, name) == 0) return f;
        }
        return nullptr;
      };
      gameMatCtrl.matCtrlRendererInfosField = findField(matCtrlCls, "m_rendererInfos");
      void *infoCls = nullptr, *meshCtrlCls = nullptr;
      void* nIter = nullptr;
      while (auto nested = il2cpp_class_get_nested_types(matCtrlCls, &nIter)) {
        auto nn = il2cpp_class_get_name(nested);
        if (!nn) continue;
        if (std::strcmp(nn, "RendererInfo") == 0) infoCls = nested;
        else if (std::strcmp(nn, "MeshMaterialController") == 0) meshCtrlCls = nested;
      }
      if (infoCls) {
        gameMatCtrl.infoRendererField = findField(infoCls, "m_renderer");
        gameMatCtrl.infoSourceMatsField = findField(infoCls, "sourceMaterials");
        gameMatCtrl.infoSourceMatsPersistentField = findField(infoCls, "sourceMaterialsWithPersistent");
        gameMatCtrl.infoMaterialReplacingField = findField(infoCls, "materialReplacing");
        gameMatCtrl.infoReplacingMatsField = findField(infoCls, "replacingMaterials");
      }
      if (meshCtrlCls && il2cpp_field_static_get_value) {
        if (auto pfxField = findField(meshCtrlCls, "VFX_MATERIAL_POSTFIX");
            pfxField && (il2cpp_field_get_flags(pfxField) & 0x10)) {
          void* strObj = nullptr;
          il2cpp_field_static_get_value(pfxField, &strObj);
          if (strObj) {
            std::string pfx = String(strObj);
            if (!pfx.empty() && pfx.size() <= 48) gameMatCtrl.vfxMaterialPostfix = std::move(pfx);
          }
        }
      }
      gameMatCtrl.bound = (gameMatCtrl.matCtrlRendererInfosField &&
                           gameMatCtrl.infoRendererField &&
                           gameMatCtrl.infoSourceMatsField);
    }
  } catch (const std::exception& e) {
    Log("[RENDERER-COMPOSITOR-GAP] gameMatCtrl=%s", e.what());
  }

  Log("[RENDERER-COMPOSITOR-READY] vis=%d block=%d mat=%d/%d perDraw=%d(slot=%d,comp=%d) gameMatCtrl=%d(vfxPostfix=%s)",
      int(visibilityHooksEnabled), int(blockHooksEnabled),
      int(originalSetMaterial != nullptr), int(originalSetMaterialArray != nullptr),
      int(perDrawHooksEnabled), perDrawSlot, perDrawComponent,
      int(gameMatCtrl.bound), gameMatCtrl.vfxMaterialPostfix.c_str());
}

}  // namespace RendererCompositor
} // namespace Entry

#pragma once
#include "eiem_force_lod.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>

// Engine-level 3-mode Force LOD0 locker (Off / Characters & NPCs / All Scene)
// plus distant BeyondCloth & facial update keepalive.
//
// Invariants:
// - Strictly opt-in (defaults to Mode::Off). When Off since startup, every hook
//   is a zero-touch passthrough with zero calls to pipeline/model LOD setters.
// - All tracked managed instances (BaseModelComponent, BaseModelViewPart,
//   NPCAvatar) are plain C# classes held via weak GCHandles (UnityApi::Ref with
//   weak=true) so scene transitions never leak memory, and we never call
//   UnityApi::Alive() (m_CachedPtr) on non-UnityEngine.Object classes.
// - Switching back to Mode::Off or shutting down restores QualitySettings,
//   re-runs native ArtTag LOD bias registration, and calls ForceSetLod(-1) on
//   tracked live models/parts/NPCs.
namespace Entry::EntryForceLod {

using UnityApi::Ref;

constexpr float kForceLod0DistanceBias = 100000.0f;
constexpr size_t kTrackRingSize = 256;

using FnStaticGetObj = void* (*)(const void* mi);
using FnStaticSetFloat = void (*)(float value, const void* mi);
using FnStaticGetFloat = float (*)(const void* mi);
using FnStaticSetInt = void (*)(int32_t value, const void* mi);
using FnStaticGetInt = int32_t (*)(const void* mi);
using FnSetArtTagBias = void (*)(int32_t artTag, float bias, const void* mi);
using FnVoidInstance = void (*)(void* self, const void* mi);
using FnBoolInstance = uint8_t (*)(void* self, const void* mi);
using FnForceSetLod = void (*)(void* self, int32_t lodIndex, const void* mi);
using FnSyncLodSetting = void (*)(void* self, void* lodGroup, const void* mi);

struct WeakRing {
  std::array<Ref, kTrackRingSize> slots{};
  size_t cursor = 0;

  void Track(void* obj) {
    if (!obj || !Ref::weakHandle) return;
    size_t emptySlot = kTrackRingSize;
    for (size_t i = 0; i < kTrackRingSize; ++i) {
      void* live = slots[i].Get();
      if (!live) {
        if (slots[i].handle) slots[i] = {};
        if (emptySlot == kTrackRingSize) emptySlot = i;
      } else if (live == obj) {
        return;
      }
    }
    const size_t idx = (emptySlot < kTrackRingSize) ? emptySlot : (cursor++ % kTrackRingSize);
    slots[idx] = Ref::Make(obj, true);
  }

  size_t LiveCount() const noexcept {
    size_t n = 0;
    for (const auto& s : slots) {
      if (s.Get()) ++n;
    }
    return n;
  }

  void Clear() noexcept {
    for (auto& s : slots) s = {};
    cursor = 0;
  }
};

struct RuntimeState {
  // Atomic fast-path state read by hooks on the Unity main thread
  std::atomic<bool> hooksArmed{false};
  std::atomic<bool> skippedExternal{false};
  std::atomic<int> hooksCount{0};
  std::atomic<int> desiredMode{int(EiemForceLod::Mode::Off)};
  std::atomic<bool> desiredClothFace{true};
  std::atomic<uint64_t> desiredRevision{0};

  // Main-thread-only runtime state
  uint64_t appliedRevision = 0;
  EiemForceLod::Mode appliedMode = EiemForceLod::Mode::Off;
  bool appliedClothFace = true;
  bool everActivated = false;
  bool shutdownRestored = false;
  bool savedQualityValid = false;
  float savedQualityLodBias = 1.0f;
  int32_t savedQualityMaxLod = 0;
  void* lastSeenPipeline = nullptr;
  uint64_t lockedModelCount = 0;
  uint64_t lockedNpcCount = 0;

  WeakRing ringModelComp;
  WeakRing ringViewPart;
  WeakRing ringNpcAvatar;

  std::array<int32_t, 16> charArtTags{9, 10, 11, 12, 13, 14, 23, 30, 31};
  size_t charArtTagCount = 9;

  // Resolved direct method info & pointers (unhooked calls)
  void* miGetCurrentPipeline = nullptr;
  FnStaticGetObj fnGetCurrentPipeline = nullptr;
  void* miEnableForceLOD0 = nullptr;
  FnVoidInstance fnEnableForceLOD0 = nullptr;
  void* miDisableForceLOD0 = nullptr;
  FnVoidInstance fnDisableForceLOD0 = nullptr;
  void* miSetArtTagLODBias = nullptr;
  FnSetArtTagBias fnSetArtTagLODBias = nullptr;
  void* miSetParentLODBias = nullptr;
  FnStaticSetFloat fnSetParentLODBias = nullptr;

  void* miQualityGetLodBias = nullptr;
  FnStaticGetFloat fnQualityGetLodBias = nullptr;
  void* miQualitySetLodBias = nullptr;
  FnStaticSetFloat fnQualitySetLodBias = nullptr;
  void* miQualityGetMaxLod = nullptr;
  FnStaticGetInt fnQualityGetMaxLod = nullptr;
  void* miQualitySetMaxLod = nullptr;
  FnStaticSetInt fnQualitySetMaxLod = nullptr;

  void* miLodGroupForceLOD = nullptr;
  FnForceSetLod fnLodGroupForceLOD = nullptr;
  void* miNpcLodGetIsCulled = nullptr;
  FnBoolInstance fnNpcLodGetIsCulled = nullptr;
  void* miNpcLodGetIsLoaded = nullptr;
  FnBoolInstance fnNpcLodGetIsLoaded = nullptr;

  // Hooked originals
  void* miCheckGlobalSetting = nullptr;
  FnBoolInstance origCheckGlobalSetting = nullptr;
  void* miRegisterArtTagBias = nullptr;
  FnVoidInstance origRegisterArtTagBias = nullptr;

  void* miModelOnLoaded = nullptr;
  FnVoidInstance origModelOnLoaded = nullptr;
  void* miModelForceSetLod = nullptr;
  FnForceSetLod origModelForceSetLod = nullptr;

  void* miPartRecoverVis = nullptr;
  FnVoidInstance origPartRecoverVis = nullptr;
  void* miPartForceSetLod = nullptr;
  FnForceSetLod origPartForceSetLod = nullptr;

  void* miNpcSetUpLodCfg = nullptr;
  FnVoidInstance origNpcSetUpLodCfg = nullptr;
  void* miNpcSyncLodSetting = nullptr;
  FnSyncLodSetting origNpcSyncLodSetting = nullptr;
  void* miNpcForceSetLod = nullptr;
  FnForceSetLod origNpcForceSetLod = nullptr;
  void* miCrowdCompForceSetLod = nullptr;
  FnForceSetLod origCrowdCompForceSetLod = nullptr;
  void* miCanUpdateCloth = nullptr;
  FnBoolInstance origCanUpdateCloth = nullptr;
  void* miCanUpdateFace = nullptr;
  FnBoolInstance origCanUpdateFace = nullptr;
};

inline RuntimeState state;
inline thread_local bool tlsInternal = false;

struct InternalGuard {
  bool prev;
  InternalGuard() noexcept : prev(tlsInternal) { tlsInternal = true; }
  ~InternalGuard() noexcept { tlsInternal = prev; }
};

inline bool HooksSuspended() noexcept {
  return !active.load(std::memory_order_relaxed) || state.shutdownRestored;
}

inline EiemForceLod::Mode DesiredMode() noexcept {
  return EiemForceLod::ClampMode(state.desiredMode.load(std::memory_order_relaxed));
}

inline bool ManagedHeaderReadable(const void* obj) noexcept {
  if (!obj) return false;
  uintptr_t klassPtr = 0;
  if (!CopyRaw(obj, &klassPtr, sizeof(klassPtr)) || klassPtr < 0x10000u) return false;
  uintptr_t probe = 0;
  return CopyRaw(reinterpret_cast<const void*>(klassPtr), &probe, sizeof(probe));
}

// Strict unique name + arity + staticness lookup walking the inheritance hierarchy.
// Avoids brittle enum/subclass type-string mismatches while still rejecting ambiguous overloads.
inline void* FindUniqueMethod(void* klass, const char* name, unsigned paramCount, bool isStatic) {
  if (!klass || !name || !il2cpp_class_get_methods || !il2cpp_method_get_name ||
      !il2cpp_method_get_param_count || !il2cpp_method_get_flags) {
    return nullptr;
  }
  for (int depth = 0; klass && depth < 16; ++depth) {
    void* iter = nullptr;
    void* found = nullptr;
    bool ambiguous = false;
    while (void* method = il2cpp_class_get_methods(klass, &iter)) {
      const char* mn = il2cpp_method_get_name(method);
      if (!mn || std::strcmp(mn, name) != 0) continue;
      if (il2cpp_method_get_param_count(method) != paramCount) continue;
      uint32_t impl = 0;
      const uint32_t flags = il2cpp_method_get_flags(method, &impl);
      if (bool(flags & 0x10) != isStatic) continue;
      if (!Address(method)) continue;
      if (found) {
        ambiguous = true;
        break;
      }
      found = method;
    }
    if (ambiguous) return nullptr;
    if (found) return found;
    if (!il2cpp_class_get_parent) break;
    klass = il2cpp_class_get_parent(klass);
  }
  return nullptr;
}

inline void CallForceSetLodInternal(FnForceSetLod fn, void* obj, int32_t lodIndex, const void* mi) noexcept {
  if (!fn || !ManagedHeaderReadable(obj)) return;
  InternalGuard guard;
  try {
    fn(obj, lodIndex, mi);
  } catch (...) {}
}

inline void ApplyPipelineBias(void* pipeline, EiemForceLod::Mode mode) noexcept {
  if (!pipeline && state.fnGetCurrentPipeline) {
    pipeline = state.fnGetCurrentPipeline(state.miGetCurrentPipeline);
  }
  InternalGuard guard;
  if (mode == EiemForceLod::Mode::All) {
    if (!state.savedQualityValid && state.fnQualityGetLodBias && state.fnQualityGetMaxLod) {
      state.savedQualityLodBias = state.fnQualityGetLodBias(state.miQualityGetLodBias);
      state.savedQualityMaxLod = state.fnQualityGetMaxLod(state.miQualityGetMaxLod);
      state.savedQualityValid = true;
    }
    if (pipeline && state.fnEnableForceLOD0) {
      state.fnEnableForceLOD0(pipeline, state.miEnableForceLOD0);
    } else if (state.fnSetParentLODBias && state.fnSetArtTagLODBias) {
      state.fnSetParentLODBias(kForceLod0DistanceBias, state.miSetParentLODBias);
      for (int32_t t = 0; t < 35; ++t) {
        state.fnSetArtTagLODBias(t, kForceLod0DistanceBias, state.miSetArtTagLODBias);
      }
    }
    if (state.fnQualitySetMaxLod) state.fnQualitySetMaxLod(0, state.miQualitySetMaxLod);
    if (state.fnQualitySetLodBias) state.fnQualitySetLodBias(10000.0f, state.miQualitySetLodBias);
  } else if (mode == EiemForceLod::Mode::Character) {
    if (pipeline && state.origRegisterArtTagBias) {
      state.origRegisterArtTagBias(pipeline, state.miRegisterArtTagBias);
    } else if (pipeline && state.fnDisableForceLOD0) {
      state.fnDisableForceLOD0(pipeline, state.miDisableForceLOD0);
    }
    if (state.savedQualityValid) {
      if (state.fnQualitySetMaxLod) state.fnQualitySetMaxLod(state.savedQualityMaxLod, state.miQualitySetMaxLod);
      if (state.fnQualitySetLodBias) state.fnQualitySetLodBias(state.savedQualityLodBias, state.miQualitySetLodBias);
    }
    if (state.fnSetArtTagLODBias) {
      for (size_t i = 0; i < state.charArtTagCount; ++i) {
        state.fnSetArtTagLODBias(state.charArtTags[i], kForceLod0DistanceBias, state.miSetArtTagLODBias);
      }
    }
  } else {
    if (pipeline && state.origRegisterArtTagBias) {
      state.origRegisterArtTagBias(pipeline, state.miRegisterArtTagBias);
    } else if (pipeline && state.fnDisableForceLOD0) {
      state.fnDisableForceLOD0(pipeline, state.miDisableForceLOD0);
    }
    if (state.savedQualityValid) {
      if (state.fnQualitySetMaxLod) state.fnQualitySetMaxLod(state.savedQualityMaxLod, state.miQualitySetMaxLod);
      if (state.fnQualitySetLodBias) state.fnQualitySetLodBias(state.savedQualityLodBias, state.miQualitySetLodBias);
    }
  }
}

inline size_t RefreshRing(WeakRing& ring, FnForceSetLod fn, const void* mi, int32_t targetLod) noexcept {
  if (!fn) return 0;
  size_t count = 0;
  for (auto& slot : ring.slots) {
    void* obj = slot.Get();
    if (!obj) {
      if (slot.handle) slot = {};
      continue;
    }
    if (!ManagedHeaderReadable(obj)) {
      slot = {};
      continue;
    }
    CallForceSetLodInternal(fn, obj, targetLod, mi);
    ++count;
  }
  return count;
}

inline bool SyncOnMainThread(void* pipelineHint, bool forceRestoreOff = false) noexcept {
  if (!state.hooksArmed.load(std::memory_order_relaxed)) return false;

  const EiemForceLod::Mode mode = forceRestoreOff ? EiemForceLod::Mode::Off : DesiredMode();
  const bool clothFace = state.desiredClothFace.load(std::memory_order_relaxed);
  const uint64_t targetRev = state.desiredRevision.load(std::memory_order_acquire);

  // Zero-touch fast path when Force LOD0 has remained Off since startup.
  if (mode == EiemForceLod::Mode::Off && !state.everActivated) {
    state.appliedRevision = targetRev;
    state.appliedMode = mode;
    state.appliedClothFace = clothFace;
    return false;
  }

  void* pipe = pipelineHint;
  if (!pipe && state.fnGetCurrentPipeline) {
    pipe = state.fnGetCurrentPipeline(state.miGetCurrentPipeline);
  }

  const bool pipelineChanged = (mode != EiemForceLod::Mode::Off && pipe != nullptr && pipe != state.lastSeenPipeline);
  if (!forceRestoreOff && state.appliedRevision == targetRev && !pipelineChanged) {
    return false;
  }

  state.appliedRevision = targetRev;
  state.appliedMode = mode;
  state.appliedClothFace = clothFace;
  if (pipe) state.lastSeenPipeline = pipe;
  if (mode != EiemForceLod::Mode::Off) state.everActivated = true;

  ApplyPipelineBias(pipe, mode);

  const int32_t targetLod = (mode != EiemForceLod::Mode::Off) ? 0 : -1;
  const size_t nModels = RefreshRing(state.ringModelComp, state.origModelForceSetLod, state.miModelForceSetLod, targetLod);
  const size_t nParts = RefreshRing(state.ringViewPart, state.origPartForceSetLod, state.miPartForceSetLod, targetLod);
  const size_t nNpcs = RefreshRing(state.ringNpcAvatar, state.origNpcForceSetLod, state.miNpcForceSetLod, targetLod);

  Log("[FORCE-LOD0] applied mode=%s clothFace=%d pipeline=%p refreshed=(models=%zu,parts=%zu,npcs=%zu)",
      EiemForceLod::ModeName(mode), int(clothFace), pipe, nModels, nParts, nNpcs);
  return true;
}

inline uint8_t HkCheckGlobalSetting(void* self, const void* mi) {
  const uint8_t ret = state.origCheckGlobalSetting ? state.origCheckGlobalSetting(self, mi) : 1;
  if (!HooksSuspended() && UnityApi::OnMainThreadFast()) {
    SyncOnMainThread(self, false);
  }
  return ret;
}

inline void HkRegisterArtTagLODBias(void* self, const void* mi) {
  if (state.origRegisterArtTagBias) state.origRegisterArtTagBias(self, mi);
  if (HooksSuspended() || !UnityApi::OnMainThreadFast() || tlsInternal) return;
  const auto mode = DesiredMode();
  if (mode != EiemForceLod::Mode::Off) {
    state.everActivated = true;
    ApplyPipelineBias(self, mode);
    Log("[FORCE-LOD0] re-applied mode=%s after RegisterArtTagLODBias", EiemForceLod::ModeName(mode));
  }
}

inline void HkModelOnLoaded(void* self, const void* mi) {
  if (state.origModelOnLoaded) state.origModelOnLoaded(self, mi);
  if (HooksSuspended() || !UnityApi::OnMainThreadFast() || !self) return;
  state.ringModelComp.Track(self);
  if (DesiredMode() != EiemForceLod::Mode::Off && state.origModelForceSetLod) {
    state.everActivated = true;
    CallForceSetLodInternal(state.origModelForceSetLod, self, 0, state.miModelForceSetLod);
    const uint64_t c = ++state.lockedModelCount;
    if (c <= 3 || (c % 50) == 0) {
      Log("[FORCE-LOD0] locked BaseModelComponent %p -> LOD0 (total=%llu)", self,
          static_cast<unsigned long long>(c));
    }
  }
}

inline void HkModelForceSetLod(void* self, int32_t index, const void* mi) {
  if (!HooksSuspended() && UnityApi::OnMainThreadFast() && self) {
    state.ringModelComp.Track(self);
    if (!tlsInternal && DesiredMode() != EiemForceLod::Mode::Off) {
      index = 0;
    }
  }
  if (state.origModelForceSetLod) state.origModelForceSetLod(self, index, mi);
}

inline void HkPartRecoverVis(void* self, const void* mi) {
  if (state.origPartRecoverVis) state.origPartRecoverVis(self, mi);
  if (HooksSuspended() || !UnityApi::OnMainThreadFast() || !self) return;
  state.ringViewPart.Track(self);
  if (DesiredMode() != EiemForceLod::Mode::Off && state.origPartForceSetLod) {
    state.everActivated = true;
    CallForceSetLodInternal(state.origPartForceSetLod, self, 0, state.miPartForceSetLod);
  }
}

inline void HkPartForceSetLod(void* self, int32_t index, const void* mi) {
  if (!HooksSuspended() && UnityApi::OnMainThreadFast() && self) {
    state.ringViewPart.Track(self);
    if (!tlsInternal && DesiredMode() != EiemForceLod::Mode::Off) {
      index = 0;
    }
  }
  if (state.origPartForceSetLod) state.origPartForceSetLod(self, index, mi);
}

inline void HkNpcSetUpLodCfg(void* self, const void* mi) {
  if (state.origNpcSetUpLodCfg) state.origNpcSetUpLodCfg(self, mi);
  if (HooksSuspended() || !UnityApi::OnMainThreadFast() || !self) return;
  state.ringNpcAvatar.Track(self);
  if (DesiredMode() != EiemForceLod::Mode::Off && state.origNpcForceSetLod) {
    state.everActivated = true;
    CallForceSetLodInternal(state.origNpcForceSetLod, self, 0, state.miNpcForceSetLod);
    const uint64_t c = ++state.lockedNpcCount;
    if (c <= 3 || (c % 50) == 0) {
      Log("[FORCE-LOD0] locked NPCAvatar %p -> LOD0 (total=%llu)", self,
          static_cast<unsigned long long>(c));
    }
  }
}

inline void HkNpcSyncLodSetting(void* self, void* lodGroup, const void* mi) {
  if (state.origNpcSyncLodSetting) state.origNpcSyncLodSetting(self, lodGroup, mi);
  if (HooksSuspended() || !UnityApi::OnMainThreadFast() || !self) return;
  state.ringNpcAvatar.Track(self);
  if (DesiredMode() != EiemForceLod::Mode::Off) {
    state.everActivated = true;
    if (lodGroup && state.fnLodGroupForceLOD && UnityApi::Alive(lodGroup)) {
      InternalGuard guard;
      state.fnLodGroupForceLOD(lodGroup, 0, state.miLodGroupForceLOD);
    }
    if (state.origNpcForceSetLod) {
      CallForceSetLodInternal(state.origNpcForceSetLod, self, 0, state.miNpcForceSetLod);
    }
  }
}

inline void HkNpcForceSetLod(void* self, int32_t index, const void* mi) {
  if (!HooksSuspended() && UnityApi::OnMainThreadFast() && self) {
    state.ringNpcAvatar.Track(self);
    if (!tlsInternal && DesiredMode() != EiemForceLod::Mode::Off) {
      index = 0;
    }
  }
  if (state.origNpcForceSetLod) state.origNpcForceSetLod(self, index, mi);
}

inline void HkCrowdCompForceSetLod(void* self, int32_t index, const void* mi) {
  if (!HooksSuspended() && UnityApi::OnMainThreadFast() && self) {
    if (!tlsInternal && DesiredMode() != EiemForceLod::Mode::Off) {
      index = 0;
    }
  }
  if (state.origCrowdCompForceSetLod) state.origCrowdCompForceSetLod(self, index, mi);
}

inline uint8_t HkCanUpdateCloth(void* self, const void* mi) {
  const uint8_t ret = state.origCanUpdateCloth ? state.origCanUpdateCloth(self, mi) : 0;
  if (!ret && !HooksSuspended() && UnityApi::OnMainThreadFast() && self &&
      DesiredMode() != EiemForceLod::Mode::Off &&
      state.desiredClothFace.load(std::memory_order_relaxed)) {
    if (state.fnNpcLodGetIsCulled && state.fnNpcLodGetIsLoaded) {
      if (!state.fnNpcLodGetIsCulled(self, state.miNpcLodGetIsCulled) &&
          state.fnNpcLodGetIsLoaded(self, state.miNpcLodGetIsLoaded)) {
        return 1;
      }
    }
  }
  return ret;
}

inline uint8_t HkCanUpdateFace(void* self, const void* mi) {
  const uint8_t ret = state.origCanUpdateFace ? state.origCanUpdateFace(self, mi) : 0;
  if (!ret && !HooksSuspended() && UnityApi::OnMainThreadFast() && self &&
      DesiredMode() != EiemForceLod::Mode::Off &&
      state.desiredClothFace.load(std::memory_order_relaxed)) {
    if (state.fnNpcLodGetIsCulled && state.fnNpcLodGetIsLoaded) {
      if (!state.fnNpcLodGetIsCulled(self, state.miNpcLodGetIsCulled) &&
          state.fnNpcLodGetIsLoaded(self, state.miNpcLodGetIsLoaded)) {
        return 1;
      }
    }
  }
  return ret;
}

inline void ResolveCharacterArtTags(void* artTagsClass) noexcept {
  if (!artTagsClass || !il2cpp_class_get_fields || !il2cpp_field_get_name ||
      !il2cpp_field_static_get_value) {
    return;
  }
  static constexpr const char* kTargetTags[] = {
      "Character", "Actor", "Enemy", "NPC", "Weapon",
      "Animal", "Cloth", "SceneSkinAnimated", "ShadowProxy"};
  std::array<int32_t, 16> resolved{};
  size_t count = 0;
  void* iter = nullptr;
  while (void* field = il2cpp_class_get_fields(artTagsClass, &iter)) {
    const char* fn = il2cpp_field_get_name(field);
    if (!fn) continue;
    for (const char* target : kTargetTags) {
      if (std::strcmp(fn, target) == 0 && count < resolved.size()) {
        int32_t val = -1;
        il2cpp_field_static_get_value(field, &val);
        if (val >= 0 && val < 128) resolved[count++] = val;
        break;
      }
    }
  }
  if (count > 0) {
    state.charArtTags = resolved;
    state.charArtTagCount = count;
  }
}

inline int InstallMethod(const char* label, void* method, void* detour, void** original) {
  if (!method) return 0;
  void* addr = Address(method);
  if (!addr) return 0;
  return InstallAddress(addr, label, detour, original) ? 1 : 0;
}

inline void PublishStatus(EiemForceLod::Channel& channel) noexcept {
  try {
    auto s = std::make_shared<EiemForceLod::Status>();
    s->ready = state.hooksArmed.load(std::memory_order_relaxed);
    s->skippedExternal = state.skippedExternal.load(std::memory_order_relaxed);
    s->hooksArmed = state.hooksCount.load(std::memory_order_relaxed);
    s->appliedMode = state.appliedMode;
    s->appliedKeepFarClothFace = state.appliedClothFace;
    s->trackedModels = state.ringModelComp.LiveCount();
    s->trackedParts = state.ringViewPart.LiveCount();
    s->trackedNpcs = state.ringNpcAvatar.LiveCount();
    channel.Publish(std::move(s));
  } catch (...) {}
}

void Report() noexcept {
  Log("[FORCE-LOD0] status armed=%d hooks=%d mode=%s clothFace=%d skippedExternal=%d",
      int(state.hooksArmed.load(std::memory_order_relaxed)),
      state.hooksCount.load(std::memory_order_relaxed),
      EiemForceLod::ModeName(state.appliedMode),
      int(state.appliedClothFace),
      int(state.skippedExternal.load(std::memory_order_relaxed)));
}

void InstallOptional(void** assemblies, size_t count) noexcept {
  if (state.hooksArmed.load(std::memory_order_relaxed)) return;
  try {
    if (GetModuleHandleW(L"EFMI-ForceLOD0.dll") != nullptr) {
      state.skippedExternal.store(true, std::memory_order_relaxed);
      Log("[FORCE-LOD0] Skipped: standalone EFMI-ForceLOD0.dll already loaded");
      return;
    }

    auto find = [&](const char* ns, const char* name) {
      return FindClass(ns, name, assemblies, count);
    };

    void* lodGroupClass = find("UnityEngine", "LODGroup");
    void* qualityClass = find("UnityEngine", "QualitySettings");
    void* cullClass = find("UnityEngine.HyperGryph", "HGCullingSystem");
    void* pipeClass = find("HG.Rendering.Runtime", "HGRenderPipeline");
    void* artTagsClass = find("HG.Rendering.Runtime", "ArtTags");
    void* modelCompClass = find("Beyond.Gameplay.View", "BaseModelComponent");
    void* viewPartClass = find("Beyond.Gameplay.View", "BaseModelViewPart");
    void* npcAvatarClass = find("Beyond.NPC.Avatar", "NPCAvatar");
    void* crowdCompClass = find("Beyond.NPC", "NPCCrowdEntityComponent");
    void* crowdLodClass = find("Beyond.NPC.Lod", "NPCCrowdLOD");

    ResolveCharacterArtTags(artTagsClass);

    if (lodGroupClass) {
      state.miLodGroupForceLOD = FindUniqueMethod(lodGroupClass, "ForceLOD", 1, false);
      state.fnLodGroupForceLOD = reinterpret_cast<FnForceSetLod>(Address(state.miLodGroupForceLOD));
    }
    if (qualityClass) {
      state.miQualityGetLodBias = FindUniqueMethod(qualityClass, "get_lodBias", 0, true);
      state.miQualitySetLodBias = FindUniqueMethod(qualityClass, "set_lodBias", 1, true);
      state.miQualityGetMaxLod = FindUniqueMethod(qualityClass, "get_maximumLODLevel", 0, true);
      state.miQualitySetMaxLod = FindUniqueMethod(qualityClass, "set_maximumLODLevel", 1, true);
      state.fnQualityGetLodBias = reinterpret_cast<FnStaticGetFloat>(Address(state.miQualityGetLodBias));
      state.fnQualitySetLodBias = reinterpret_cast<FnStaticSetFloat>(Address(state.miQualitySetLodBias));
      state.fnQualityGetMaxLod = reinterpret_cast<FnStaticGetInt>(Address(state.miQualityGetMaxLod));
      state.fnQualitySetMaxLod = reinterpret_cast<FnStaticSetInt>(Address(state.miQualitySetMaxLod));
    }
    if (cullClass) {
      state.miSetArtTagLODBias = FindUniqueMethod(cullClass, "SetArtTagLODBias", 2, true);
      state.miSetParentLODBias = FindUniqueMethod(cullClass, "set_parentLODBias", 1, true);
      state.fnSetArtTagLODBias = reinterpret_cast<FnSetArtTagBias>(Address(state.miSetArtTagLODBias));
      state.fnSetParentLODBias = reinterpret_cast<FnStaticSetFloat>(Address(state.miSetParentLODBias));
    }
    if (pipeClass) {
      state.miGetCurrentPipeline = FindUniqueMethod(pipeClass, "get_currentPipeline", 0, true);
      state.miEnableForceLOD0 = FindUniqueMethod(pipeClass, "EnableForceLOD0", 0, false);
      state.miDisableForceLOD0 = FindUniqueMethod(pipeClass, "DisableForceLOD0", 0, false);
      state.miRegisterArtTagBias = FindUniqueMethod(pipeClass, "RegisterArtTagLODBias", 0, false);
      state.miCheckGlobalSetting = FindUniqueMethod(pipeClass, "CheckGloablSetting", 0, false);
      if (!state.miCheckGlobalSetting) {
        state.miCheckGlobalSetting = FindUniqueMethod(pipeClass, "CheckGlobalSetting", 0, false);
      }
      state.fnGetCurrentPipeline = reinterpret_cast<FnStaticGetObj>(Address(state.miGetCurrentPipeline));
      state.fnEnableForceLOD0 = reinterpret_cast<FnVoidInstance>(Address(state.miEnableForceLOD0));
      state.fnDisableForceLOD0 = reinterpret_cast<FnVoidInstance>(Address(state.miDisableForceLOD0));
    }
    if (modelCompClass) {
      state.miModelOnLoaded = FindUniqueMethod(modelCompClass, "OnModelLoaded", 0, false);
      state.miModelForceSetLod = FindUniqueMethod(modelCompClass, "ForceSetLod", 1, false);
    }
    if (viewPartClass) {
      state.miPartRecoverVis = FindUniqueMethod(viewPartClass, "_RecoverRenderVisibility", 0, false);
      state.miPartForceSetLod = FindUniqueMethod(viewPartClass, "ForceSetLod", 1, false);
    }
    if (npcAvatarClass) {
      state.miNpcSetUpLodCfg = FindUniqueMethod(npcAvatarClass, "SetUpLodConfig", 0, false);
      state.miNpcSyncLodSetting = FindUniqueMethod(npcAvatarClass, "SyncLodSetting", 1, false);
      state.miNpcForceSetLod = FindUniqueMethod(npcAvatarClass, "ForceSetLod", 1, false);
    }
    if (crowdCompClass) {
      state.miCrowdCompForceSetLod = FindUniqueMethod(crowdCompClass, "ForceSetLod", 1, false);
    }
    if (crowdLodClass) {
      state.miNpcLodGetIsCulled = FindUniqueMethod(crowdLodClass, "get_isCulled", 0, false);
      state.miNpcLodGetIsLoaded = FindUniqueMethod(crowdLodClass, "get_isLoadedModel", 0, false);
      state.miCanUpdateCloth = FindUniqueMethod(crowdLodClass, "CanUpdateBeyondCloth", 0, false);
      state.miCanUpdateFace = FindUniqueMethod(crowdLodClass, "CanUpdateFace", 0, false);
      state.fnNpcLodGetIsCulled = reinterpret_cast<FnBoolInstance>(Address(state.miNpcLodGetIsCulled));
      state.fnNpcLodGetIsLoaded = reinterpret_cast<FnBoolInstance>(Address(state.miNpcLodGetIsLoaded));
    }

    int armed = 0;
    armed += InstallMethod("HGRenderPipeline.CheckGloablSetting", state.miCheckGlobalSetting,
                           reinterpret_cast<void*>(&HkCheckGlobalSetting),
                           reinterpret_cast<void**>(&state.origCheckGlobalSetting));
    armed += InstallMethod("HGRenderPipeline.RegisterArtTagLODBias", state.miRegisterArtTagBias,
                           reinterpret_cast<void*>(&HkRegisterArtTagLODBias),
                           reinterpret_cast<void**>(&state.origRegisterArtTagBias));
    armed += InstallMethod("BaseModelComponent.OnModelLoaded", state.miModelOnLoaded,
                           reinterpret_cast<void*>(&HkModelOnLoaded),
                           reinterpret_cast<void**>(&state.origModelOnLoaded));
    armed += InstallMethod("BaseModelComponent.ForceSetLod", state.miModelForceSetLod,
                           reinterpret_cast<void*>(&HkModelForceSetLod),
                           reinterpret_cast<void**>(&state.origModelForceSetLod));
    armed += InstallMethod("BaseModelViewPart._RecoverRenderVisibility", state.miPartRecoverVis,
                           reinterpret_cast<void*>(&HkPartRecoverVis),
                           reinterpret_cast<void**>(&state.origPartRecoverVis));
    armed += InstallMethod("BaseModelViewPart.ForceSetLod", state.miPartForceSetLod,
                           reinterpret_cast<void*>(&HkPartForceSetLod),
                           reinterpret_cast<void**>(&state.origPartForceSetLod));
    armed += InstallMethod("NPCAvatar.SetUpLodConfig", state.miNpcSetUpLodCfg,
                           reinterpret_cast<void*>(&HkNpcSetUpLodCfg),
                           reinterpret_cast<void**>(&state.origNpcSetUpLodCfg));
    armed += InstallMethod("NPCAvatar.SyncLodSetting", state.miNpcSyncLodSetting,
                           reinterpret_cast<void*>(&HkNpcSyncLodSetting),
                           reinterpret_cast<void**>(&state.origNpcSyncLodSetting));
    armed += InstallMethod("NPCAvatar.ForceSetLod", state.miNpcForceSetLod,
                           reinterpret_cast<void*>(&HkNpcForceSetLod),
                           reinterpret_cast<void**>(&state.origNpcForceSetLod));
    armed += InstallMethod("NPCCrowdEntityComponent.ForceSetLod", state.miCrowdCompForceSetLod,
                           reinterpret_cast<void*>(&HkCrowdCompForceSetLod),
                           reinterpret_cast<void**>(&state.origCrowdCompForceSetLod));
    armed += InstallMethod("NPCCrowdLOD.CanUpdateBeyondCloth", state.miCanUpdateCloth,
                           reinterpret_cast<void*>(&HkCanUpdateCloth),
                           reinterpret_cast<void**>(&state.origCanUpdateCloth));
    armed += InstallMethod("NPCCrowdLOD.CanUpdateFace", state.miCanUpdateFace,
                           reinterpret_cast<void*>(&HkCanUpdateFace),
                           reinterpret_cast<void**>(&state.origCanUpdateFace));

    if (armed > 0) {
      state.hooksCount.store(armed, std::memory_order_relaxed);
      state.hooksArmed.store(true, std::memory_order_release);
      Log("[FORCE-LOD0] Armed %d optional LOD0 hooks (artTags=%zu)", armed, state.charArtTagCount);
    } else {
      Log("[FORCE-LOD0] Unavailable (0 matching methods); resourceModulesPreserved=1");
    }
  } catch (const std::exception& e) {
    Log("[FORCE-LOD0] Unavailable reason=%s resourceModulesPreserved=1", e.what());
  } catch (...) {
    Log("[FORCE-LOD0] Unavailable reason=unknown resourceModulesPreserved=1");
  }
}

// Called once per Unity main-thread frame. Zero overhead in steady state
// (single relaxed/acquire atomic revision comparison).
bool Tick(EiemForceLod::Channel& channel, bool stopping) noexcept {
  if (stopping) {
    if (!state.shutdownRestored) {
      state.shutdownRestored = true;
      if (state.everActivated && state.hooksArmed.load(std::memory_order_relaxed)) {
        SyncOnMainThread(nullptr, true);
      }
      state.ringModelComp.Clear();
      state.ringViewPart.Clear();
      state.ringNpcAvatar.Clear();
      PublishStatus(channel);
      return true;
    }
    return false;
  }

  const uint64_t chRev = channel.revision.load(std::memory_order_acquire);
  const bool needPublish = !channel.View();
  if (chRev == state.desiredRevision.load(std::memory_order_relaxed) && !needPublish) {
    return false;
  }

  const auto opts = channel.Read();
  state.desiredMode.store(int(opts.mode), std::memory_order_relaxed);
  state.desiredClothFace.store(opts.keepFarClothFace, std::memory_order_relaxed);
  state.desiredRevision.store(chRev, std::memory_order_release);

  if (state.hooksArmed.load(std::memory_order_relaxed)) {
    SyncOnMainThread(nullptr, false);
  } else {
    state.appliedRevision = chRev;
    state.appliedMode = opts.mode;
    state.appliedClothFace = opts.keepFarClothFace;
  }
  PublishStatus(channel);
  return true;
}

}  // namespace Entry::EntryForceLod

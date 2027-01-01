#pragma once
#include "eiem_force_lod.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <utility>

// Engine-level 3-mode Force LOD0 locker (Off / Characters & NPCs / All Scene)
// plus distant BeyondCloth & facial update keepalive.
namespace Entry::EntryForceLod {

using UnityApi::Ref;

// Published by the frame context in the same runtime TU. Unknown is unsafe.
bool CanAssistNpcUpdates() noexcept;

// HGCullingSystem.SetArtTagLODBias takes a distance multiplier (effectiveDistance = dist * bias),
// matching HGRenderPipeline.EnableForceLOD0's 1e-7f constant (unlike Unity's QualitySettings.lodBias).
constexpr float kForceLod0DistanceBias = 1.0e-7f;

using FnStaticGetObj = void* (*)(const void* mi);
using FnStaticSetFloat = void (*)(float value, const void* mi);
using FnStaticGetFloat = float (*)(const void* mi);
using FnStaticSetInt = void (*)(int32_t value, const void* mi);
using FnStaticGetInt = int32_t (*)(const void* mi);
using FnVoidInstance = void (*)(void* self, const void* mi);
using FnBoolInstance = uint8_t (*)(void* self, const void* mi);
using FnForceSetLod = void (*)(void* self, int32_t lodIndex, const void* mi);
using FnSyncLodSetting = void (*)(void* self, void* lodGroup, const void* mi);

// Keyed by address for fast lookup, but identity is always verified by the weak handle.
// Only LODGroup derives from UnityEngine.Object. Never probe m_CachedPtr on a C# model.
struct Ledger {
  struct Item {
    Ref ref;
    int32_t requested = -1;  // native automatic selection unless a caller requested otherwise
    bool overridden = false;
    unsigned stagePins = 0;  // Temporary takeover guards and committed slots share the same native baseline.
    bool started = false;  // NPCs can begin another lifetime without changing managed identity.
    void* peer = nullptr;  // Ledger key only; never dereference. Both weak identities must match.
  };

  std::unordered_map<void*, Item> entries;
  unsigned insertions = 0;

  void Prune() {
    for (auto i = entries.begin(); i != entries.end();) {
      if (i->second.ref.Get() != i->first) i = entries.erase(i);
      else ++i;
    }
  }

  Item* Remember(void* obj) noexcept {
    if (!obj || !Ref::weakHandle) return nullptr;
    try {
      auto it = entries.find(obj);
      if (it != entries.end()) {
        if (it->second.ref.Get() == obj) return &it->second;
        entries.erase(it);  // address reused after collection
      }
      if (++insertions % 128 == 0) Prune();
      auto ref = Ref::Make(obj, true);
      if (ref.Get() != obj) return nullptr;
      return &entries.emplace(obj, Item{std::move(ref)}).first->second;
    } catch (...) {
      return nullptr;  // never override a request we cannot restore
    }
  }

  size_t LiveCount() const {
    size_t count = 0;
    for (const auto& pair : entries) count += pair.second.ref.Get() == pair.first;
    return count;
  }
};

using Mode = EiemForceLod::Mode;
struct QualityValues {
  float bias = 1.0f;
  int32_t maximum = 0;
};

// The enum storage type does not determine the setter ABI. Keep the exact
// MethodInfo paired with its typed call, including the trailing IL2CPP argument.
struct ArtTagSetter {
  void* info = nullptr;
  void (*u32)(uint32_t, float, const void*) = nullptr;
  void (*i32)(int32_t, float, const void*) = nullptr;

  explicit operator bool() const noexcept { return u32 || i32; }
  void operator()(int32_t tag, float bias) const {
    // ResolveCharacterArtTags already restricts IDs to [0, 127].
    if (u32) u32(static_cast<uint32_t>(tag), bias, info);
    else if (i32) i32(tag, bias, info);
  }
};

struct RuntimeState {
  std::atomic<bool> hooksArmed{false};
  std::atomic<bool> skippedExternal{false};
  std::atomic<int> hooksCount{0};
  std::atomic<int> reportFlags{4};  // mode + cloth/face bit, published for host threads

  // From here down, runtime changes are confined to Unity's main thread.
  uint64_t revision = 0;
  Mode appliedMode = Mode::Off;
  bool appliedClothFace = true;
  bool suspended = false;
  bool stopped = false;
  bool savedQualityValid = false;
  QualityValues savedQuality;
  QualityValues appliedQuality;
  Ref pipeline;
  Mode pipelineMode = Mode::Off;
  bool releasePending = false;

  Ledger models, parts, avatars, crowds, groups;
  void* avatarClass = nullptr;
  void* crowdClass = nullptr;
  std::array<int32_t, 16> charArtTags{};
  size_t charArtTagCount = 0;

  // Resolved direct method info & pointers (unhooked calls)
  void* miGetCurrentPipeline = nullptr;
  FnStaticGetObj fnGetCurrentPipeline = nullptr;
  void* miEnableForceLOD0 = nullptr;
  FnVoidInstance fnEnableForceLOD0 = nullptr;
  void* miDisableForceLOD0 = nullptr;
  FnVoidInstance fnDisableForceLOD0 = nullptr;
  ArtTagSetter setArtTagBias;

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

inline bool ManagedHeaderReadable(const void* obj) noexcept {
  if (!obj) return false;
  uintptr_t klassPtr = 0;
  if (!CopyRaw(obj, &klassPtr, sizeof(klassPtr)) || klassPtr < 0x10000u) return false;
  uintptr_t probe = 0;
  return CopyRaw(reinterpret_cast<const void*>(klassPtr), &probe, sizeof(probe));
}

// Resolve only the declared, exact ABI. A parent implementation can also run
// on unrelated subclasses, so never widen the target to an ancestor by name.
template <typename Fn>
inline void BindDirect(void* method, void*& info, Fn& call) noexcept {
  info = method;
  call = reinterpret_cast<Fn>(Address(method));
}

inline bool HasFieldType(void* field, const char* expected) noexcept {
  auto* type = il2cpp_field_get_type(field);
  auto* name = type ? il2cpp_type_get_name(type) : nullptr;
  if (!name) return false;
  const bool matches = std::strcmp(name, expected) == 0;
  il2cpp_free(const_cast<char*>(name));
  return matches;
}

inline bool CanObserve() noexcept {
  return !tlsInternal && UnityApi::OnMainThreadFast() && !state.stopped;
}

inline bool Forcing() noexcept {
  return state.appliedMode != Mode::Off && active.load(std::memory_order_relaxed);
}

inline QualityValues ReadQuality() {
  return {state.fnQualityGetLodBias(state.miQualityGetLodBias),
          state.fnQualityGetMaxLod(state.miQualityGetMaxLod)};
}

inline void WriteQuality(const QualityValues& target) {
  if (state.fnQualityGetMaxLod(state.miQualityGetMaxLod) != target.maximum)
    state.fnQualitySetMaxLod(target.maximum, state.miQualitySetMaxLod);
  if (state.fnQualityGetLodBias(state.miQualityGetLodBias) != target.bias)
    state.fnQualitySetLodBias(target.bias, state.miQualitySetLodBias);
}

// A new render pipeline owns its own native state. Never invoke a disposed
// pipeline merely because a previous scene used the same mode.
inline void Pipeline(void* current, Mode mode, bool registered = false) {
  if (!current || !Ref::weakHandle) {
    // A missing current pipeline is not proof that the old one was disposed.
    // Keep only its weak identity; never call it while it is not current.
    if (mode == Mode::Off && !state.pipeline.Get()) {
      state.pipeline = {};
      state.pipelineMode = Mode::Off;
    }
    return;
  }
  if (state.pipeline.Get() != current) {
    state.pipelineMode = Mode::Off;
    if (mode == Mode::Off) {
      state.pipeline = {};
      return;
    }
    state.pipeline = Ref::Make(current, true);
    if (state.pipeline.Get() != current) return;
  }
  if (state.pipelineMode == mode && !registered) return;
  if (state.pipelineMode != mode) {
    if (state.pipelineMode == Mode::All)
      state.fnDisableForceLOD0(current, state.miDisableForceLOD0);
    if (state.pipelineMode == Mode::Character && !registered)
      state.origRegisterArtTagBias(current, state.miRegisterArtTagBias);
    state.pipelineMode = Mode::Off;
  }
  if (mode == Mode::All && state.fnEnableForceLOD0 && state.fnDisableForceLOD0) {
    state.pipelineMode = mode;
    state.fnEnableForceLOD0(current, state.miEnableForceLOD0);
  } else if (mode == Mode::Character && state.origRegisterArtTagBias &&
             state.setArtTagBias && state.charArtTagCount) {
    state.pipelineMode = mode;
    for (size_t i = 0; i < state.charArtTagCount; ++i)
      state.setArtTagBias(state.charArtTags[i], kForceLod0DistanceBias);
  }
  if (mode == Mode::Off) state.pipeline = {};
}

// Only sample at actual pipeline writes or mode boundaries, never on steady
// frames. Each field can change independently while All is active. Capture
// those changes BEFORE Enable/DisableForceLOD0 can reset them, and read back
// our effective values afterwards (the engine may clamp the requested bias).
inline void ApplyPipeline(void* current, Mode mode, bool registered = false) noexcept {
  if ((mode == Mode::All || state.pipelineMode == Mode::All || state.savedQualityValid) &&
      state.fnQualityGetLodBias && state.fnQualityGetMaxLod &&
      state.fnQualitySetLodBias && state.fnQualitySetMaxLod) {
    try {
      const auto now = ReadQuality();
      if (!state.savedQualityValid || now.bias != state.appliedQuality.bias)
        state.savedQuality.bias = now.bias;
      if (!state.savedQualityValid || now.maximum != state.appliedQuality.maximum)
        state.savedQuality.maximum = now.maximum;
      state.savedQualityValid = true;
    } catch (...) {
      state.savedQualityValid = false;
    }
  } else {
    state.savedQualityValid = false;
  }

  try { Pipeline(current, mode, registered); } catch (...) {}
  if (!state.savedQualityValid) return;
  try {
    if (mode == Mode::All) {
      WriteQuality({10000.0f, 0});
      state.appliedQuality = ReadQuality();
    } else {
      state.savedQualityValid = false;
      WriteQuality(state.savedQuality);
    }
  } catch (...) {
    // Never restore a stale snapshot after an unverified write.
    state.savedQualityValid = false;
  }
}

inline void PipelineEvent(void* self, bool registered) noexcept {
  if (!CanObserve() || !(Forcing() || (state.releasePending && state.appliedMode == Mode::Off)) ||
      !state.fnGetCurrentPipeline) return;
  InternalGuard guard;
  try {
    if (!registered && state.pipeline.Get() == self && state.pipelineMode == state.appliedMode) return;
    if (self == state.fnGetCurrentPipeline(state.miGetCurrentPipeline))
      ApplyPipeline(self, state.appliedMode, registered);
  } catch (...) {}
}

inline uint8_t HkCheckGlobalSetting(void* self, const void* mi) {
  const uint8_t ret = state.origCheckGlobalSetting ? state.origCheckGlobalSetting(self, mi) : 1;
  PipelineEvent(self, false);
  return ret;
}

inline void HkRegisterArtTagLODBias(void* self, const void* mi) {
  if (state.origRegisterArtTagBias) state.origRegisterArtTagBias(self, mi);
  PipelineEvent(self, true);
}

enum class Target { Model, Npc, Group };

inline bool Live(void* obj, Target kind) {
  return kind == Target::Group ? UnityApi::Alive(obj) : ManagedHeaderReadable(obj);
}

// Discovery is also used in Off so enabling can update already visible actors.
// The only retained references are weak. No scan or setter on steady-state frames.
inline void Discover(Ledger& ledger, void* obj, FnForceSetLod fn, const void* mi,
                     Target kind = Target::Model) noexcept {
  if (!CanObserve() || !obj || !fn) return;
  InternalGuard guard;
  try {
    if (!Live(obj, kind)) return;
    auto* item = ledger.Remember(obj);
    if (!item || (!Forcing() && !item->stagePins)) return;
    item->overridden = Forcing();
    fn(obj, 0, mi);
  } catch (...) {}
}

inline void Forward(Ledger& ledger, void* obj, int32_t index, const void* mi, FnForceSetLod fn) {
  if (!fn) return;
  if (CanObserve() && obj) {
    if (auto* item = ledger.Remember(obj)) {
      item->requested = index;
      item->overridden = Forcing();
      if (item->overridden || item->stagePins) {
        // A downstream callback derived from our zero is not a native request.
        InternalGuard guard;
        fn(obj, 0, mi);
        return;
      }
    }
  }
  fn(obj, index, mi);
}

// Stage's 0/-1 are ownership changes, never game requests. Keep the managed
// invocation for compatibility even if the optional setter hook is unavailable.
void SetStageNpcLod(void* method, void* obj, bool acquire) {
  Ledger* ledger = nullptr;
  if (CanObserve()) {
    if (method == state.miNpcForceSetLod && state.origNpcForceSetLod) ledger = &state.avatars;
    if (method == state.miCrowdCompForceSetLod && state.origCrowdCompForceSetLod) ledger = &state.crowds;
  }
  InternalGuard guard;
  auto* item = ledger ? ledger->Remember(obj) : nullptr;
  int32_t level = acquire ? 0 : -1;
  if (item) {
    // Release is final even if the managed instance is already being destroyed.
    if (!acquire && item->stagePins) --item->stagePins;
    item->overridden = Forcing();
    if (!acquire) level = item->stagePins || item->overridden ? 0 : item->requested;
  }
  void* args[] = {&level};
  UnityApi::Call(method, obj, args);
  if (acquire && item) ++item->stagePins;
}

inline void Refresh(Ledger& ledger, FnForceSetLod fn, const void* mi, bool enable, Target kind) {
  if (!fn) return;
  ledger.Prune();
  for (auto& pair : ledger.entries) {
    auto& item = pair.second;
    if (!enable && !item.overridden) continue;
    try {
      void* obj = item.ref.Get();
      if (obj != pair.first || !Live(obj, kind)) continue;
      const bool stage = !enable && kind == Target::Npc && (item.stagePins || RuntimeStage::OwnsNpcLod(obj));
      fn(obj, enable || stage ? 0 : item.requested, mi);
      item.overridden = enable;
    } catch (...) {}
  }
}

inline void Transition(Mode mode) {
  const Mode old = state.appliedMode;
  if (mode == old && !(mode == Mode::Off && state.releasePending)) return;
  InternalGuard guard;
  state.appliedMode = mode;
  void* current = nullptr;
  try {
    if (state.fnGetCurrentPipeline) current = state.fnGetCurrentPipeline(state.miGetCurrentPipeline);
  } catch (...) {}
  if (old != mode || state.pipelineMode != Mode::Off) ApplyPipeline(current, mode);
  state.releasePending = mode == Mode::Off && state.pipelineMode != Mode::Off;
  if ((old == Mode::Off) == (mode == Mode::Off)) return;
  const bool enable = mode != Mode::Off;
  // Release lower-level overrides first. Stage and native NPC requests win last.
  Refresh(state.groups, state.fnLodGroupForceLOD, state.miLodGroupForceLOD, enable, Target::Group);
  Refresh(state.parts, state.origPartForceSetLod, state.miPartForceSetLod, enable, Target::Model);
  Refresh(state.models, state.origModelForceSetLod, state.miModelForceSetLod, enable, Target::Model);
  Refresh(state.avatars, state.origNpcForceSetLod, state.miNpcForceSetLod, enable, Target::Npc);
  Refresh(state.crowds, state.origCrowdCompForceSetLod, state.miCrowdCompForceSetLod, enable, Target::Npc);
}

inline void HkModelOnLoaded(void* self, const void* mi) {
  if (state.origModelOnLoaded) state.origModelOnLoaded(self, mi);
  Discover(state.models, self, state.origModelForceSetLod, state.miModelForceSetLod);
}

inline void HkModelForceSetLod(void* self, int32_t index, const void* mi) {
  Forward(state.models, self, index, mi, state.origModelForceSetLod);
}

inline void HkPartRecoverVis(void* self, const void* mi) {
  if (state.origPartRecoverVis) state.origPartRecoverVis(self, mi);
  Discover(state.parts, self, state.origPartForceSetLod, state.miPartForceSetLod);
}

inline void HkPartForceSetLod(void* self, int32_t index, const void* mi) {
  Forward(state.parts, self, index, mi, state.origPartForceSetLod);
}

// StartNPC and Reset are already intercepted by Stage. Never treat SetUpLodConfig,
// SyncLodSetting or a registry refresh as a new NPC lifetime.
void NpcStarting(void* avatar, void* crowd) noexcept {
  if (!avatar || !CanObserve()) return;
  auto begin = [](Ledger& ledger, void* obj, void* peer, FnForceSetLod fn) {
    if (!obj || !fn) return;
    if (auto* item = ledger.Remember(obj)) {
      // Preserve pre-start requests on first sight. If Reset was missed, discard
      // the previous lifetime's request *before* the new StartNPC makes its own.
      if (item->started) {
        item->requested = -1;
        item->stagePins = 0;
      }
      item->started = true;
      item->peer = peer;
    }
  };
  begin(state.avatars, avatar, crowd, state.origNpcForceSetLod);
  begin(state.crowds, crowd, avatar, state.origCrowdCompForceSetLod);
}

// Native Reset may call the setters itself. Pass those calls through unchanged,
// without re-registering the retiring objects or suppressing unrelated actors.
struct ResetScope {
  static inline thread_local ResetScope* current = nullptr;
  ResetScope* previous = current;
  void* avatar;
  void* crowd;
  ResetScope(void* a, void* c) : avatar(a), crowd(c) { current = this; }
  ~ResetScope() { current = previous; }
  static bool Retiring(void* obj) noexcept {
    for (auto* scope = current; scope; scope = scope->previous)
      if (obj == scope->avatar || obj == scope->crowd) return true;
    return false;
  }
};

void ResetNpc(void* avatar, void* crowd, void* method, void (*original)(void*, void*)) {
  if (!avatar || !CanObserve()) return original(avatar, method);
  // Some NPCs have no Stage root. A recycled Crowd may already belong to
  // another avatar when the old avatar finally receives its Reset.
  auto av = state.avatars.entries.find(avatar);
  if (av != state.avatars.entries.end()) {
    if (!crowd && av->second.ref.Get() == avatar) crowd = av->second.peer;
    state.avatars.entries.erase(av);
  }
  if (crowd) {
    auto cr = state.crowds.entries.find(crowd);
    if (cr != state.crowds.entries.end() && cr->second.ref.Get() == crowd &&
        (!cr->second.started || cr->second.peer == avatar))
      state.crowds.entries.erase(cr);
    else
      crowd = nullptr;
  }
  ResetScope scope(avatar, crowd);
  original(avatar, method);
}

inline void HkNpcSetUpLodCfg(void* self, const void* mi) {
  if (state.origNpcSetUpLodCfg) state.origNpcSetUpLodCfg(self, mi);
  if (ResetScope::Retiring(self)) return;
  Discover(state.avatars, self, state.origNpcForceSetLod, state.miNpcForceSetLod);
}

inline void HkNpcSyncLodSetting(void* self, void* group, const void* mi) {
  if (state.origNpcSyncLodSetting) state.origNpcSyncLodSetting(self, group, mi);
  if (!self || ResetScope::Retiring(self)) return;
  Discover(state.groups, group, state.fnLodGroupForceLOD, state.miLodGroupForceLOD, Target::Group);
  Discover(state.avatars, self, state.origNpcForceSetLod, state.miNpcForceSetLod);
}

inline void HkNpcForceSetLod(void* self, int32_t index, const void* mi) {
  if (ResetScope::Retiring(self)) return state.origNpcForceSetLod(self, index, mi);
  Forward(state.avatars, self, index, mi, state.origNpcForceSetLod);
}

inline void HkCrowdCompForceSetLod(void* self, int32_t index, const void* mi) {
  if (ResetScope::Retiring(self)) return state.origCrowdCompForceSetLod(self, index, mi);
  Forward(state.crowds, self, index, mi, state.origCrowdCompForceSetLod);
}

inline uint8_t CanUpdate(FnBoolInstance original, void* self, const void* mi) {
  if (!original) return 0;
  const uint8_t ret = original(self, mi);
  if (ret || !self || !CanObserve() || !Forcing() || !state.appliedClothFace ||
      !state.fnNpcLodGetIsCulled || !state.fnNpcLodGetIsLoaded || !CanAssistNpcUpdates()) return ret;
  InternalGuard guard;
  try {
    return state.fnNpcLodGetIsLoaded(self, state.miNpcLodGetIsLoaded) == 1 &&
           state.fnNpcLodGetIsCulled(self, state.miNpcLodGetIsCulled) == 0;
  } catch (...) {
    return ret;
  }
}

inline uint8_t HkCanUpdateCloth(void* self, const void* mi) {
  return CanUpdate(state.origCanUpdateCloth, self, mi);
}

inline uint8_t HkCanUpdateFace(void* self, const void* mi) {
  return CanUpdate(state.origCanUpdateFace, self, mi);
}

inline constexpr const char* kArtTagsType = "HG.Rendering.Runtime.ArtTags";

// Accept named Int32 constants or an Int32-backed ArtTags enum. Never read a
// literal into a four-byte destination before its type and width are known.
inline const char* ResolveCharacterArtTags(void* klass) noexcept {
  state.charArtTagCount = 0;
  if (!klass || !il2cpp_class_get_fields || !il2cpp_field_get_name ||
      !il2cpp_field_get_flags || !il2cpp_field_get_type || !il2cpp_type_get_name ||
      !il2cpp_free || !il2cpp_field_static_get_value) return nullptr;

  const char* literalType = "System.Int32";
  void* it = nullptr;
  while (void* field = il2cpp_class_get_fields(klass, &it)) {
    const char* name = il2cpp_field_get_name(field);
    if (!name || std::strcmp(name, "value__") != 0) continue;
    uint32_t alignment = 0;
    if ((il2cpp_field_get_flags(field) & 0x10) || !HasFieldType(field, "System.Int32") ||
        !il2cpp_class_value_size || il2cpp_class_value_size(klass, &alignment) != 4) return nullptr;
    literalType = kArtTagsType;
    break;
  }

  static constexpr const char* kTargetTags[] = {
      "Character", "Actor", "Enemy", "NPC", "Weapon",
      "Animal", "Cloth", "SceneSkinAnimated", "ShadowProxy"};
  it = nullptr;
  while (void* field = il2cpp_class_get_fields(klass, &it)) {
    const char* name = il2cpp_field_get_name(field);
    if (!name || (il2cpp_field_get_flags(field) & 0x50) != 0x50) continue;
    bool wanted = false;
    for (const char* target : kTargetTags) {
      if (std::strcmp(name, target) == 0) { wanted = true; break; }
    }
    if (!wanted || !HasFieldType(field, literalType)) continue;
    int32_t value = -1;
    il2cpp_field_static_get_value(field, &value);
    if (value < 0 || value >= 128) continue;
    size_t i = 0;
    while (i < state.charArtTagCount && state.charArtTags[i] != value) ++i;
    if (i == state.charArtTagCount && i < state.charArtTags.size())
      state.charArtTags[state.charArtTagCount++] = value;
  }
  return state.charArtTagCount ? literalType : nullptr;
}

template <typename Fn, typename Detour>
inline bool InstallMethod(const char* label, void* method, Detour detour, Fn& original) {
  auto* address = Address(method);
  if (!address) return false;
  // Require the replacement and original to share the same C++ signature.
  Fn checked = detour;
  return InstallAddress(address, label, reinterpret_cast<void*>(checked),
                        reinterpret_cast<void**>(&original));
}

inline void PublishStatus(EiemForceLod::Channel& channel) noexcept {
  try {
    auto s = std::make_shared<EiemForceLod::Status>();
    s->ready = state.hooksArmed.load(std::memory_order_relaxed);
    s->skippedExternal = state.skippedExternal.load(std::memory_order_relaxed);
    s->hooksArmed = state.hooksCount.load(std::memory_order_relaxed);
    s->appliedMode = state.releasePending ? state.pipelineMode : state.appliedMode;
    s->appliedKeepFarClothFace = state.appliedClothFace;
    s->trackedModels = state.models.LiveCount();
    s->trackedParts = state.parts.LiveCount();
    s->trackedNpcs = state.avatars.LiveCount();
    channel.Publish(std::move(s));
  } catch (...) {}
}

void Report() noexcept {
  const int flags = state.reportFlags.load(std::memory_order_acquire);
  Log("[FORCE-LOD0] status armed=%d hooks=%d mode=%s clothFace=%d skippedExternal=%d",
      int(state.hooksArmed.load(std::memory_order_relaxed)),
      state.hooksCount.load(std::memory_order_relaxed),
      EiemForceLod::ModeName(EiemForceLod::ClampMode(flags & 3)),
      int((flags & 4) != 0),
      int(state.skippedExternal.load(std::memory_order_relaxed)));
}

// Stage calls through MethodInfo, never through a detour trampoline. Keep the
// exact lookup available even if the global service was skipped or is incomplete.
void* ResolveForceSetLod(void* klass) {
  if (!klass) return nullptr;
  if (klass == state.avatarClass && state.miNpcForceSetLod) return state.miNpcForceSetLod;
  if (klass == state.crowdClass && state.miCrowdCompForceSetLod) return state.miCrowdCompForceSetLod;
  return Exact(klass, "ForceSetLod", {"System.Int32"}, "System.Void", false);
}

void InstallOptional(void** assemblies, size_t count) noexcept {
  if (state.hooksArmed.load(std::memory_order_acquire)) return;
  try {
    if (GetModuleHandleW(L"EFMI-ForceLOD0.dll") != nullptr) {
      state.skippedExternal.store(true, std::memory_order_relaxed);
      Log("[FORCE-LOD0] Skipped: standalone EFMI-ForceLOD0.dll already loaded");
      return;
    }
    state.skippedExternal.store(false, std::memory_order_relaxed);
    if (!il2cpp_class_get_methods || !il2cpp_method_get_name || !il2cpp_method_get_param_count ||
        !il2cpp_method_get_flags || !il2cpp_method_get_param || !il2cpp_method_get_return_type ||
        !il2cpp_type_get_name || !il2cpp_free) {
      Log("[FORCE-LOD0] Unavailable: missing exact signature metadata");
      return;
    }

    auto find = [&](const char* ns, const char* name) {
      return FindClass(ns, name, assemblies, count);
    };
    auto* quality = find("UnityEngine", "QualitySettings");
    auto* pipeline = find("HG.Rendering.Runtime", "HGRenderPipeline");
    auto* model = find("Beyond.Gameplay.View", "BaseModelComponent");
    auto* part = find("Beyond.Gameplay.View", "BaseModelViewPart");
    auto* avatar = find("Beyond.NPC.Avatar", "NPCAvatar");
    auto* crowd = find("Beyond.NPC", "NPCCrowdEntityComponent");
    auto* crowdLod = find("Beyond.NPC.Lod", "NPCCrowdLOD");

    // The lifecycle stores both QualitySettings in one snapshot. No partial
    // setters: a missing getter must not make an override irreversible.
    auto* getBias = Exact(quality, "get_lodBias", {}, "System.Single", true);
    auto* setBias = Exact(quality, "set_lodBias", {"System.Single"}, "System.Void", true);
    auto* getMax = Exact(quality, "get_maximumLODLevel", {}, "System.Int32", true);
    auto* setMax = Exact(quality, "set_maximumLODLevel", {"System.Int32"}, "System.Void", true);
    const bool qualityReady = getBias && setBias && getMax && setMax;
    if (qualityReady) {
      BindDirect(getBias, state.miQualityGetLodBias, state.fnQualityGetLodBias);
      BindDirect(setBias, state.miQualitySetLodBias, state.fnQualitySetLodBias);
      BindDirect(getMax, state.miQualityGetMaxLod, state.fnQualityGetMaxLod);
      BindDirect(setMax, state.miQualitySetMaxLod, state.fnQualitySetMaxLod);
    }

    auto* current = Exact(pipeline, "get_currentPipeline", {}, "HG.Rendering.Runtime.HGRenderPipeline", true);
    auto* enable = Exact(pipeline, "EnableForceLOD0", {}, "System.Void", false);
    auto* disable = Exact(pipeline, "DisableForceLOD0", {}, "System.Void", false);
    const bool pipelineReady = current && enable && disable;
    if (pipelineReady) {
      BindDirect(enable, state.miEnableForceLOD0, state.fnEnableForceLOD0);
      BindDirect(disable, state.miDisableForceLOD0, state.fnDisableForceLOD0);
    }

    int armed = 0;
    auto arm = [&](const char* label, void* method, auto detour, auto& original) {
      if (!InstallMethod(label, method, detour, original)) return false;
      ++armed;
      return true;
    };

    // Registration is also the native restore path for per-tag settings.
    const char* tagType = ResolveCharacterArtTags(find("HG.Rendering.Runtime", "ArtTags"));
    ArtTagSetter tagSetter;
    const char* tagParam = "none";
    const bool checkSetter = current && tagType;
    if (checkSetter) {
      auto* cull = find("UnityEngine.HyperGryph", "HGCullingSystem");
      auto resolve = [&](const char* param, auto& call) {
        if (auto* method = Exact(cull, "SetArtTagLODBias", {param, "System.Single"}, "System.Void", true)) {
          BindDirect(method, tagSetter.info, call);
          tagParam = param;
        }
      };
      resolve("System.UInt32", tagSetter.u32);
      if (!tagSetter) resolve("System.Int32", tagSetter.i32);
      if (!tagSetter && std::strcmp(tagType, kArtTagsType) == 0)
        resolve(kArtTagsType, tagSetter.i32);
    }
    if (pipelineReady || tagSetter) {
      BindDirect(current, state.miGetCurrentPipeline, state.fnGetCurrentPipeline);
      state.miRegisterArtTagBias = Exact(pipeline, "RegisterArtTagLODBias", {}, "System.Void", false);
      if (arm("HGRenderPipeline.RegisterArtTagLODBias", state.miRegisterArtTagBias,
              &HkRegisterArtTagLODBias, state.origRegisterArtTagBias) && tagSetter)
        state.setArtTagBias = tagSetter;
    }
    if (pipelineReady || state.setArtTagBias) {
      state.miCheckGlobalSetting = Exact(pipeline, "CheckGloablSetting", {}, "System.Boolean", false);
      if (!state.miCheckGlobalSetting)
        state.miCheckGlobalSetting = Exact(pipeline, "CheckGlobalSetting", {}, "System.Boolean", false);
      arm("HGRenderPipeline.CheckGlobalSetting", state.miCheckGlobalSetting,
          &HkCheckGlobalSetting, state.origCheckGlobalSetting);
    }

    // Only collect instances when the associated ForceSetLod can also release them.
    state.miModelForceSetLod = ResolveForceSetLod(model);
    if (arm("BaseModelComponent.ForceSetLod", state.miModelForceSetLod,
            &HkModelForceSetLod, state.origModelForceSetLod)) {
      state.miModelOnLoaded = Exact(model, "OnModelLoaded", {}, "System.Void", false);
      arm("BaseModelComponent.OnModelLoaded", state.miModelOnLoaded, &HkModelOnLoaded, state.origModelOnLoaded);
    }
    state.miPartForceSetLod = ResolveForceSetLod(part);
    if (arm("BaseModelViewPart.ForceSetLod", state.miPartForceSetLod,
            &HkPartForceSetLod, state.origPartForceSetLod)) {
      state.miPartRecoverVis = Exact(part, "_RecoverRenderVisibility", {}, "System.Void", false);
      arm("BaseModelViewPart._RecoverRenderVisibility", state.miPartRecoverVis,
          &HkPartRecoverVis, state.origPartRecoverVis);
    }
    state.miNpcForceSetLod = ResolveForceSetLod(avatar);
    state.avatarClass = avatar;
    if (arm("NPCAvatar.ForceSetLod", state.miNpcForceSetLod,
            &HkNpcForceSetLod, state.origNpcForceSetLod)) {
      state.miNpcSetUpLodCfg = Exact(avatar, "SetUpLodConfig", {}, "System.Void", false);
      arm("NPCAvatar.SetUpLodConfig", state.miNpcSetUpLodCfg, &HkNpcSetUpLodCfg, state.origNpcSetUpLodCfg);
    }
    auto* group = find("UnityEngine", "LODGroup");
    BindDirect(Exact(group, "ForceLOD", {"System.Int32"}, "System.Void", false),
               state.miLodGroupForceLOD, state.fnLodGroupForceLOD);
    if (state.fnLodGroupForceLOD || state.origNpcForceSetLod) {
      state.miNpcSyncLodSetting = Exact(avatar, "SyncLodSetting", {"UnityEngine.LODGroup"}, "System.Void", false);
      arm("NPCAvatar.SyncLodSetting", state.miNpcSyncLodSetting, &HkNpcSyncLodSetting, state.origNpcSyncLodSetting);
    }
    state.miCrowdCompForceSetLod = ResolveForceSetLod(crowd);
    state.crowdClass = crowd;
    arm("NPCCrowdEntityComponent.ForceSetLod", state.miCrowdCompForceSetLod,
        &HkCrowdCompForceSetLod, state.origCrowdCompForceSetLod);

    const bool ready = qualityReady || pipelineReady || state.setArtTagBias ||
                       state.origModelForceSetLod || state.origPartForceSetLod ||
                       state.origNpcForceSetLod || state.origCrowdCompForceSetLod ||
                       (state.origNpcSyncLodSetting && state.fnLodGroupForceLOD);
    if (!ready) {
      Log("[FORCE-LOD0] Unavailable: no reversible LOD capability; resourceModulesPreserved=1");
      return;
    }
    BindDirect(Exact(crowdLod, "get_isCulled", {}, "System.Boolean", false),
               state.miNpcLodGetIsCulled, state.fnNpcLodGetIsCulled);
    BindDirect(Exact(crowdLod, "get_isLoadedModel", {}, "System.Boolean", false),
               state.miNpcLodGetIsLoaded, state.fnNpcLodGetIsLoaded);
    if (state.fnNpcLodGetIsCulled && state.fnNpcLodGetIsLoaded) {
      state.miCanUpdateCloth = Exact(crowdLod, "CanUpdateBeyondCloth", {}, "System.Boolean", false);
      state.miCanUpdateFace = Exact(crowdLod, "CanUpdateFace", {}, "System.Boolean", false);
      arm("NPCCrowdLOD.CanUpdateBeyondCloth", state.miCanUpdateCloth, &HkCanUpdateCloth, state.origCanUpdateCloth);
      arm("NPCCrowdLOD.CanUpdateFace", state.miCanUpdateFace, &HkCanUpdateFace, state.origCanUpdateFace);
    }
    state.hooksCount.store(armed, std::memory_order_relaxed);
    state.hooksArmed.store(true, std::memory_order_release);
    Log("[FORCE-LOD0] ready hooks=%d quality=%d pipeline=%d artTags=%zu "
        "artTagsResolved=%zu artTagSetter=%s artTagRestore=%d artTagParam=%s",
        armed, int(qualityReady), int(pipelineReady), state.setArtTagBias ? state.charArtTagCount : size_t{0},
        state.charArtTagCount, !checkSetter ? "unchecked" : tagSetter ? "matched" : "missing",
        int(state.origRegisterArtTagBias != nullptr), tagParam);
  } catch (const std::exception& e) {
    Log("[FORCE-LOD0] Unavailable reason=%s resourceModulesPreserved=1", e.what());
  } catch (...) {
    Log("[FORCE-LOD0] Unavailable reason=unknown resourceModulesPreserved=1");
  }
}

// AP_PluginDisable may run on a host thread. Reconcile its flag on the next
// Unity frame even when the channel revision did not change. A pause is not exit.
bool Tick(EiemForceLod::Channel& channel, bool stopping, bool modsHidden) noexcept {
  if (!CanObserve()) return false;
  // F11 yields the same runtime overrides as a host pause, not the preference.
  // Restoration must run even when the user never touched the settings channel.
  const bool suspended = modsHidden || !active.load(std::memory_order_acquire);
  const auto revision = channel.revision.load(std::memory_order_acquire);
  const bool unchanged = !stopping && state.revision == revision && state.suspended == suspended;
  if (unchanged && !state.releasePending) return false;
  try {
    const auto opts = channel.Effective();
    const bool ready = state.hooksArmed.load(std::memory_order_acquire);
    Transition(ready && !suspended && !stopping ? opts.mode : Mode::Off);
    if (unchanged && state.releasePending) return false;
    state.appliedClothFace = state.appliedMode != Mode::Off && opts.keepFarClothFace;
    state.suspended = suspended;
    state.revision = revision;
    state.stopped = stopping;
    if (stopping) {
      state.models.entries.clear();
      state.parts.entries.clear();
      state.avatars.entries.clear();
      state.crowds.entries.clear();
      state.groups.entries.clear();
      state.pipeline = {};
    }
    state.reportFlags.store(int(state.releasePending ? state.pipelineMode : state.appliedMode) | (state.appliedClothFace ? 4 : 0),
                            std::memory_order_release);
    PublishStatus(channel);
    Report();
    return true;
  } catch (...) {
    Log("[FORCE-LOD0] main-thread update failed");
    return false;
  }
}

}  // namespace Entry::EntryForceLod

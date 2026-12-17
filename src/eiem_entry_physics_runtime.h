#pragma once
#include <array>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include "eiem_physics_component_identity.h"
namespace Entry {

namespace PhysicsRuntime {
using WeightSetter = void (*)(void*, float, void*);
struct Component {
  RuntimeShapes::Ref weakObject;
  bool authored = false;
  float serializedWeight = 1.f;
};

struct StageWeightLock {
  RuntimeShapes::Ref weakObject;
  float lastGameWeight = 1.f;
  float targetBlend = 1.f;
  bool hasGameWeight = false;
  bool lastFromAnimator = false;
};

struct AuthoredZeroState {
  RuntimeShapes::Ref weakObject;
  float savedWeight = 1.f;
};

std::unordered_map<void*, Component> components;
std::unordered_map<void*, StageWeightLock> stageLocks;
std::unordered_map<void*, AuthoredZeroState> authoredZeroed;
std::unordered_set<void*> registeredAuthored;
// Keep newly built teams muted until ownership is confirmed.
std::unordered_map<void*, float> registeredGlobalCloth;
struct AuthoredPtrBloom {
  static constexpr size_t kWords = 64;
  std::array<std::atomic<uint64_t>, kWords> bits{};
  static uint64_t Mix(uintptr_t p) noexcept {
    uint64_t x = uint64_t(p) >> 4;
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL; x ^= x >> 27; x *= 0x94d049bb133111ebULL; x ^= x >> 31;
    return x;
  }
  void Add(void* p) noexcept {
    if (!p) return;
    const uint64_t h1 = Mix(uintptr_t(p)), h2 = Mix(uintptr_t(p) ^ 0x9e3779b97f4a7c15ULL);
    bits[(h1 >> 6) & (kWords - 1)].fetch_or(1ULL << (h1 & 63), std::memory_order_release);
    bits[(h2 >> 6) & (kWords - 1)].fetch_or(1ULL << (h2 & 63), std::memory_order_release);
  }
  bool MayContain(void* p) const noexcept {
    if (!p) return false;
    const uint64_t h1 = Mix(uintptr_t(p));
    if (!(bits[(h1 >> 6) & (kWords - 1)].load(std::memory_order_acquire) & (1ULL << (h1 & 63)))) return false;
    const uint64_t h2 = Mix(uintptr_t(p) ^ 0x9e3779b97f4a7c15ULL);
    return (bits[(h2 >> 6) & (kWords - 1)].load(std::memory_order_acquire) & (1ULL << (h2 & 63))) != 0;
  }
} registeredAuthoredBloom;
std::atomic<bool> hasStageLocks{false};
std::atomic<bool> hasAuthoredZeroed{false};
std::atomic<bool> hasModPhysicsGroups{false};
std::atomic<bool> hasRegisteredAuthored{false};
std::atomic<bool> hasRegisteredGlobalCloth{false};
std::mutex componentsMutex;
std::atomic<bool> classificationGapReported{false};
constexpr size_t MaximumTrackedComponents = 4096;
void* getName = nullptr;
void* simField = nullptr;
void* shadowSimField = nullptr;
void* blendField = nullptr;
void* shadowBlendField = nullptr;
void* lodField = nullptr;
void* shadowLodField = nullptr;
void* abilityLodField = nullptr;
void* shadowAbilityLodField = nullptr;
WeightSetter originalSetWeight = nullptr;
WeightSetter originalSetWeightIgnorePlaying = nullptr;
using ApplyPropsFn = void (*)(void*, void*);
ApplyPropsFn originalApplyAnimProps = nullptr;
thread_local bool inInternalApply = false;
std::atomic<bool> enabled{false};

void PruneExpiredLocked() {
  for (auto it = components.begin(); it != components.end();) {
    if (!it->second.weakObject.Get()) it = components.erase(it);
    else ++it;
  }
  for (auto it = stageLocks.begin(); it != stageLocks.end();) {
    if (!it->second.weakObject.Get()) it = stageLocks.erase(it);
    else ++it;
  }
  hasStageLocks.store(!stageLocks.empty(), std::memory_order_release);
  for (auto it = authoredZeroed.begin(); it != authoredZeroed.end();) {
    if (!it->second.weakObject.Get()) it = authoredZeroed.erase(it);
    else ++it;
  }
  hasAuthoredZeroed.store(!authoredZeroed.empty(), std::memory_order_release);
}

void PruneExpired() noexcept {
  if (!enabled.load(std::memory_order_acquire)) return;
  try {
    std::lock_guard<std::mutex> lock(componentsMutex);
    if (components.empty() && stageLocks.empty() && authoredZeroed.empty()) return;
    PruneExpiredLocked();
  } catch (...) {}
}

void LockStageWeight(void* component, float currentWeight, float targetBlend = 1.f) noexcept {
  if (!component || !enabled.load(std::memory_order_acquire)) return;
  const float safeBlend = std::isfinite(targetBlend) ? std::clamp(targetBlend, 0.05f, 1.f) : 1.f;
  try {
    std::lock_guard<std::mutex> lock(componentsMutex);
    auto found = stageLocks.find(component);
    if (found != stageLocks.end() && found->second.weakObject.Get() == component) {
      found->second.targetBlend = safeBlend;
      return;
    }
    if (stageLocks.size() >= MaximumTrackedComponents) return;
    stageLocks.insert_or_assign(
        component, StageWeightLock{RuntimeShapes::Ref::Make(component, true), currentWeight, safeBlend, false});
    hasStageLocks.store(true, std::memory_order_release);
  } catch (...) {}
}

std::optional<float> UnlockStageWeight(void* component) noexcept {
  if (!component || !hasStageLocks.load(std::memory_order_acquire)) return std::nullopt;
  std::lock_guard<std::mutex> lock(componentsMutex);
  auto found = stageLocks.find(component);
  if (found == stageLocks.end()) return std::nullopt;
  std::optional<float> latest;
  if (found->second.weakObject.Get() == component && found->second.hasGameWeight)
    latest = found->second.lastGameWeight;
  stageLocks.erase(found);
  hasStageLocks.store(!stageLocks.empty(), std::memory_order_release);
  return latest;
}

void ClearStageLocks() noexcept {
  if (!hasStageLocks.load(std::memory_order_acquire)) return;
  std::lock_guard<std::mutex> lock(componentsMutex);
  stageLocks.clear();
  hasStageLocks.store(false, std::memory_order_release);
}

bool InterceptStageWeight(void* self, float value) noexcept {
  if (!self || !hasStageLocks.load(std::memory_order_acquire)) return false;
  std::lock_guard<std::mutex> lock(componentsMutex);
  auto found = stageLocks.find(self);
  if (found == stageLocks.end()) return false;
  if (found->second.weakObject.Get() != self) {
    stageLocks.erase(found);
    hasStageLocks.store(!stageLocks.empty(), std::memory_order_release);
    return false;
  }
  if (std::isfinite(value)) {
    found->second.lastGameWeight = value;
    found->second.hasGameWeight = true;
    found->second.lastFromAnimator = false;
  }
  return true;
}

bool ForceSetWeightIgnorePlaying(void* self, float value) noexcept {
  if (!self || !std::isfinite(value)) return false;
  // BeyondBoneCloth.SetClothSimulateWeight* early-returns when fabsf(value - _clothSimulateWeightProperty) <= eps.
  // Dirty the cached shadow field first so the setter always updates SerializeData and flags SetParameterChange!
  if (shadowSimField && il2cpp_field_set_value) {
    float dirty = value > 0.f ? -1.f : 2.f;
    il2cpp_field_set_value(self, shadowSimField, &dirty);
  }
  if (originalSetWeightIgnorePlaying) {
    originalSetWeightIgnorePlaying(self, value, nullptr);
    return true;
  }
  if (originalSetWeight) {
    originalSetWeight(self, value, nullptr);
    return true;
  }
  return false;
}

void ForceDirtyShadowProperties(void* self) noexcept {
  if (!self || !il2cpp_field_set_value) return;
  if (shadowSimField) { float dirty = -1.f; il2cpp_field_set_value(self, shadowSimField, &dirty); }
  if (shadowBlendField) { float dirty = -1.f; il2cpp_field_set_value(self, shadowBlendField, &dirty); }
  if (shadowLodField) { int32_t dirty = -1; il2cpp_field_set_value(self, shadowLodField, &dirty); }
  if (shadowAbilityLodField) { int32_t dirty = -1; il2cpp_field_set_value(self, shadowAbilityLodField, &dirty); }
}

void CallOriginalApplyAnimProps(void* self) noexcept {
  if (!self || !originalApplyAnimProps) return;
  struct Guard {
    bool prev;
    Guard() : prev(inInternalApply) { inInternalApply = true; }
    ~Guard() { inInternalApply = prev; }
  } guard;
  originalApplyAnimProps(self, nullptr);
}

void SetHasModPhysicsGroups(bool value) noexcept {
  hasModPhysicsGroups.store(value, std::memory_order_release);
}

void RegisterAuthoredComponent(void* component) noexcept {
  if (!component) return;
  registeredAuthoredBloom.Add(component);
  {
    std::lock_guard<std::mutex> lock(componentsMutex);
    registeredAuthored.insert(component);
  }
  hasRegisteredAuthored.store(true, std::memory_order_release);
}

void UnregisterAuthoredComponent(void* component) noexcept {
  if (!component) return;
  if (!hasRegisteredAuthored.load(std::memory_order_acquire) &&
      !hasAuthoredZeroed.load(std::memory_order_acquire)) return;
  std::lock_guard<std::mutex> lock(componentsMutex);
  registeredAuthored.erase(component);
  if (registeredAuthored.empty())
    hasRegisteredAuthored.store(false, std::memory_order_release);
  if (authoredZeroed.erase(component))
    hasAuthoredZeroed.store(!authoredZeroed.empty(), std::memory_order_release);
}

void RegisterGlobalClothComponent(void* component) noexcept {
  if (!component) return;
  registeredAuthoredBloom.Add(component);
  {
    std::lock_guard<std::mutex> lock(componentsMutex);
    registeredGlobalCloth[component] = 0.f;
  }
  hasRegisteredGlobalCloth.store(true, std::memory_order_release);
}

void UnregisterGlobalClothComponent(void* component) noexcept {
  if (!component) return;
  if (!hasRegisteredGlobalCloth.load(std::memory_order_acquire)) return;
  std::lock_guard<std::mutex> lock(componentsMutex);
  registeredGlobalCloth.erase(component);
  if (registeredGlobalCloth.empty())
    hasRegisteredGlobalCloth.store(false, std::memory_order_release);
}

void SetGlobalClothBlend(void* component, float blend) noexcept {
  std::lock_guard<std::mutex> lock(componentsMutex);
  auto it = registeredGlobalCloth.find(component);
  if (it != registeredGlobalCloth.end()) it->second = blend;
}

bool IsRegisteredGlobalCloth(void* self, float* blend = nullptr) noexcept {
  if (!self || !hasRegisteredGlobalCloth.load(std::memory_order_acquire)) return false;
  if (!registeredAuthoredBloom.MayContain(self)) return false;
  std::lock_guard<std::mutex> lock(componentsMutex);
  auto it = registeredGlobalCloth.find(self);
  if (it == registeredGlobalCloth.end()) return false;
  if (blend) *blend = it->second;
  return true;
}

bool IsAuthoredGroup(void* self) noexcept {
  if (!self || !enabled.load(std::memory_order_acquire)) return false;
  const bool regActive = hasRegisteredAuthored.load(std::memory_order_acquire);
  const bool modPhys = hasModPhysicsGroups.load(std::memory_order_acquire);
  if (!regActive && !modPhys) return false;
  if (regActive && registeredAuthoredBloom.MayContain(self)) {
    std::lock_guard<std::mutex> lock(componentsMutex);
    if (registeredAuthored.count(self)) return true;
  }
  if (!modPhys) return false;

  try {
    {
      std::lock_guard<std::mutex> lock(componentsMutex);
      auto found = components.find(self);
      if (found != components.end()) {
        if (found->second.weakObject.Get() == self) return found->second.authored;
        components.erase(found);
      }
    }

    const auto name = String(RuntimeShapes::Call(getName, self));
    const bool authored = EiemPhysicsComponentIdentity::IsGeneratedName(name);
    float initialWeight = 1.f;
    if (authored && simField && il2cpp_field_get_value) {
      float cur = 1.f;
      il2cpp_field_get_value(self, simField, &cur);
      if (std::isfinite(cur) && cur > 0.f) initialWeight = cur;
    }
    {
      std::lock_guard<std::mutex> lock(componentsMutex);
      auto found = components.find(self);
      if (found != components.end() && found->second.weakObject.Get() == self)
        return found->second.authored;
      if (components.size() >= MaximumTrackedComponents) PruneExpiredLocked();
      if (components.size() >= MaximumTrackedComponents) return authored;
      components.insert_or_assign(self, Component{RuntimeShapes::Ref::Make(self, true), authored, initialWeight});
    }
    if (authored)
      Log("[PHYSICS-RUNTIME-POLICY] component=%s gameSetter=zeroResetOnly authoredValue=serialized", name.c_str());
    return authored;
  } catch (const std::exception& error) {
    if (!classificationGapReported.exchange(true, std::memory_order_relaxed))
      Log("[PHYSICS-RUNTIME-GAP] phase=component-classification reason=%s policy=gameSetterFallback", error.what());
    return false;
  }
}

// Attack and UI animation curves can hold 0.01 for the entire clip. Only
// a non-positive command requests a reset. Positive samples release it and
// leave the authored simulation weight in control.
float AuthoredSerializedWeight(void* self) noexcept;

std::optional<float> AuthoredWeightChange(void* self, float value) {
  if (value <= 0.f) {
    const float saved = AuthoredSerializedWeight(self);
    try {
      std::lock_guard<std::mutex> lock(componentsMutex);
      if (authoredZeroed.size() < MaximumTrackedComponents) {
        const auto found = authoredZeroed.find(self);
        if (found == authoredZeroed.end() || found->second.weakObject.Get() != self) {
          authoredZeroed.insert_or_assign(
              self, AuthoredZeroState{RuntimeShapes::Ref::Make(self, true), saved});
          hasAuthoredZeroed.store(true, std::memory_order_release);
        }
      }
    } catch (...) {}
    return value;
  }
  if (!hasAuthoredZeroed.load(std::memory_order_acquire)) return std::nullopt;
  std::lock_guard<std::mutex> lock(componentsMutex);
  auto found = authoredZeroed.find(self);
  if (found == authoredZeroed.end()) return std::nullopt;
  std::optional<float> restore;
  if (found->second.weakObject.Get() == self) restore = found->second.savedWeight;
  authoredZeroed.erase(found);
  hasAuthoredZeroed.store(!authoredZeroed.empty(), std::memory_order_release);
  return restore;
}

void HandleAuthoredWeight(void* self, float value, void* methodInfo, WeightSetter original) {
  if (!original || !std::isfinite(value)) return;
  auto weight = AuthoredWeightChange(self, value);
  if (!weight) return;
  if (value > 0.f && shadowSimField && il2cpp_field_set_value) {
    float dirty = -1.f;
    il2cpp_field_set_value(self, shadowSimField, &dirty);
  }
  original(self, *weight, methodInfo);
}

void SetWeight(void* self, float value, void* methodInfo) {
  if (InterceptStageWeight(self, value)) return;
  // GlobalCloth (e.g. secondary/breast physics) manages its own blend weight and uses
  // native teleport reset; ignore game skill/ult zero-weight sweeps for capes/skirts.
  if (IsRegisteredGlobalCloth(self)) return;
  if (!IsAuthoredGroup(self)) {
    if (originalSetWeight) originalSetWeight(self, value, methodInfo);
    return;
  }
  HandleAuthoredWeight(self, value, methodInfo, originalSetWeight);
}

void SetWeightIgnorePlaying(void* self, float value, void* methodInfo) {
  if (InterceptStageWeight(self, value)) return;
  if (IsRegisteredGlobalCloth(self)) return;
  if (!IsAuthoredGroup(self)) {
    if (originalSetWeightIgnorePlaying) originalSetWeightIgnorePlaying(self, value, methodInfo);
    return;
  }
  HandleAuthoredWeight(self, value, methodInfo, originalSetWeightIgnorePlaying);
}

bool KeepAuthoredReset(void* self) noexcept {
  if (!self || !hasAuthoredZeroed.load(std::memory_order_acquire)) return false;
  std::lock_guard<std::mutex> lock(componentsMutex);
  auto found = authoredZeroed.find(self);
  if (found == authoredZeroed.end() || found->second.weakObject.Get() != self) return false;
  // Animator can end a reset without a positive SetClothSimulateWeight call.
  if (!simField || !il2cpp_field_get_value) return true;
  float weight = 0.f;
  il2cpp_field_get_value(self, simField, &weight);
  if (!std::isfinite(weight) || weight <= 0.f) return true;
  authoredZeroed.erase(found);
  hasAuthoredZeroed.store(!authoredZeroed.empty(), std::memory_order_release);
  return false;
}

float AuthoredSerializedWeight(void* self) noexcept {
  if (!self) return 1.f;
  std::lock_guard<std::mutex> lock(componentsMutex);
  auto found = components.find(self);
  if (found != components.end() && found->second.weakObject.Get() == self &&
      std::isfinite(found->second.serializedWeight) && found->second.serializedWeight > 0.f) {
    return found->second.serializedWeight;
  }
  return 1.f;
}

// Unity's Animator writes BeyondBoneCloth.*Property fields directly in C++ and invokes
// OnDidApplyAnimationProperties(), bypassing SetClothSimulateWeight* entirely!
// While a cloth component is stage-locked, record the Animator's weight for later restore
// and re-pin simulation weight=1.0, blend=targetBlend, LOD=999 before letting the game commit.
// For GlobalCloth and authored Mod cloth components (unless intentionally zeroed by a game
// teleport/cutscene reset), keep simulation weight and LOD/AbilityLOD pinned so combat skills
// and ultimate cutscenes cannot zero or LOD-cull Mod physics.
void OnDidApplyAnimationPropertiesHook(void* self, void* methodInfo) {
  if (!inInternalApply && self) {
    bool locked = false;
    float targetBlend = 1.f;
    if (hasStageLocks.load(std::memory_order_acquire)) {
      std::lock_guard<std::mutex> lock(componentsMutex);
      auto found = stageLocks.find(self);
      if (found != stageLocks.end()) {
        if (found->second.weakObject.Get() != self) {
          stageLocks.erase(found);
          hasStageLocks.store(!stageLocks.empty(), std::memory_order_release);
        } else {
          locked = true;
          targetBlend = found->second.targetBlend;
          if (simField && il2cpp_field_get_value) {
            float animSim = 1.f;
            il2cpp_field_get_value(self, simField, &animSim);
            // A full value on its own may be our pin. Only accept it as a
            // recovery after an Animator sample, never over an explicit
            // setter reset. Internal commits bypass this hook.
            if (std::isfinite(animSim) && (animSim < 0.999f || found->second.lastFromAnimator)) {
              found->second.lastFromAnimator = true;
              found->second.lastGameWeight = animSim;
              found->second.hasGameWeight = true;
            }
          }
        }
      }
    }
    if (locked && il2cpp_field_set_value) {
      constexpr int32_t kStageLod = 999;
      float one = 1.f;
      if (simField) il2cpp_field_set_value(self, simField, &one);
      if (blendField) il2cpp_field_set_value(self, blendField, &targetBlend);
      if (lodField) { int32_t hi = kStageLod; il2cpp_field_set_value(self, lodField, &hi); }
      if (abilityLodField) { int32_t hi = kStageLod; il2cpp_field_set_value(self, abilityLodField, &hi); }
    } else if (!locked && il2cpp_field_set_value && IsRegisteredGlobalCloth(self, &targetBlend)) {
      constexpr int32_t kGlobalLod = 999;
      if (blendField) il2cpp_field_set_value(self, blendField, &targetBlend);
      float one = 1.f;
      if (simField) il2cpp_field_set_value(self, simField, &one);
      if (lodField) { int32_t hi = kGlobalLod; il2cpp_field_set_value(self, lodField, &hi); }
      if (abilityLodField) { int32_t hi = kGlobalLod; il2cpp_field_set_value(self, abilityLodField, &hi); }
    } else if (!locked && il2cpp_field_set_value && IsAuthoredGroup(self) && !KeepAuthoredReset(self)) {
      constexpr int32_t kAuthoredLod = 999;
      float targetWeight = AuthoredSerializedWeight(self);
      if (simField) il2cpp_field_set_value(self, simField, &targetWeight);
      if (lodField) { int32_t hi = kAuthoredLod; il2cpp_field_set_value(self, lodField, &hi); }
      if (abilityLodField) { int32_t hi = kAuthoredLod; il2cpp_field_set_value(self, abilityLodField, &hi); }
    }
  }
  if (originalApplyAnimProps) originalApplyAnimProps(self, methodInfo);
}

void Install(void** assemblies, size_t count) {
  try {
    auto cloth = FindClass("BeyondDynamicBone", "BeyondBoneCloth", assemblies, count);
    auto object = FindClass("UnityEngine", "Object", assemblies, count);
    Require(cloth && object, "Physics runtime classes unavailable");
    if (!RuntimeShapes::Ref::weakHandle)
      RuntimeShapes::Ref::weakHandle = (decltype(RuntimeShapes::Ref::weakHandle))GetProcAddress(hGA, "il2cpp_gchandle_new_weakref");
    Require(RuntimeShapes::Ref::weakHandle && il2cpp_gchandle_get_target && il2cpp_gchandle_free,
            "Physics runtime weak object handles unavailable");
    getName = Exact(object, "get_name", {}, "System.String", false);
    Require(getName && il2cpp_runtime_invoke, "UnityEngine.Object.get_name unavailable");
    Require(Entry::Install(cloth, "SetClothSimulateWeight", {"System.Single"}, "System.Void", false,
                           (void*)SetWeight, (void**)&originalSetWeight),
            "BeyondBoneCloth.SetClothSimulateWeight hook unavailable");
    Require(Entry::Install(cloth, "SetClothSimulateWeightIgnorePlaying", {"System.Single"}, "System.Void", false,
                           (void*)SetWeightIgnorePlaying, (void**)&originalSetWeightIgnorePlaying),
            "BeyondBoneCloth.SetClothSimulateWeightIgnorePlaying hook unavailable");
    try { simField = FullResourceReload::Field(cloth, "clothSimulateWeightProperty", "System.Single"); } catch (...) {}
    try { shadowSimField = FullResourceReload::Field(cloth, "_clothSimulateWeightProperty", "System.Single"); } catch (...) {}
    try { blendField = FullResourceReload::Field(cloth, "blendWeightProperty", "System.Single"); } catch (...) {}
    try { shadowBlendField = FullResourceReload::Field(cloth, "_blendWeightProperty", "System.Single"); } catch (...) {}
    try { lodField = FullResourceReload::Field(cloth, "clothAnimatorLODThresholdProperty", "System.Int32"); } catch (...) {}
    try { shadowLodField = FullResourceReload::Field(cloth, "_clothAnimatorLODThresholdProperty", "System.Int32"); } catch (...) {}
    try { abilityLodField = FullResourceReload::Field(cloth, "clothAnimatorAbilityLODThresholdProperty", "System.Int32"); } catch (...) {}
    try { shadowAbilityLodField = FullResourceReload::Field(cloth, "_clothAnimatorAbilityLODThresholdProperty", "System.Int32"); } catch (...) {}
    const bool applyHooked = Entry::Install(cloth, "OnDidApplyAnimationProperties", {}, "System.Void", false,
                                            (void*)OnDidApplyAnimationPropertiesHook, (void**)&originalApplyAnimProps);
    enabled.store(true, std::memory_order_release);
    Log("[PHYSICS-RUNTIME-READY] authoredGroupName=__EFF_<package>_<group-id> policy=preserveSerializedClothWeight "
        "nativeCloth=gameControlled animPropHook=%d shadowDirty=%d cache=weak-pruned maxTracked=%zu",
        int(applyHooked), int(shadowSimField != nullptr), MaximumTrackedComponents);
  } catch (const std::exception& error) {
    enabled.store(false, std::memory_order_release);
    Log("[PHYSICS-RUNTIME-GAP] phase=install reason=%s gamePhysicsPreserved=1", error.what());
  }
}
}  // namespace PhysicsRuntime
} // namespace Entry

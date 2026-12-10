#pragma once
#include <atomic>
#include <mutex>
#include <unordered_map>
#include "eiem_physics_component_identity.h"

namespace PhysicsRuntime {
using WeightSetter = void (*)(void*, float, void*);
struct Component {
  RuntimeShapes::Ref weakObject;
  bool authored = false;
};

struct StageWeightLock {
  RuntimeShapes::Ref weakObject;
  float lastGameWeight = 1.f;
  float targetBlend = 1.f;
  bool hasGameWeight = false;
};

std::unordered_map<void*, Component> components;
std::unordered_map<void*, StageWeightLock> stageLocks;
std::atomic<bool> hasStageLocks{false};
std::mutex componentsMutex;
ULONGLONG nextPrune = 0;
unsigned weightCalls = 0;
std::atomic<bool> classificationGapReported{false};
constexpr size_t MaximumTrackedComponents = 4096;
constexpr ULONGLONG PruneIntervalMs = 5000;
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
  const auto now = GetTickCount64();
  if (now < nextPrune) return;
  nextPrune = now + PruneIntervalMs;
  for (auto it = components.begin(); it != components.end();) {
    if (!it->second.weakObject.Get()) it = components.erase(it);
    else ++it;
  }
  for (auto it = stageLocks.begin(); it != stageLocks.end();) {
    if (!it->second.weakObject.Get()) it = stageLocks.erase(it);
    else ++it;
  }
  hasStageLocks.store(!stageLocks.empty(), std::memory_order_release);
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

bool IsAuthoredGroup(void* self) noexcept {
  if (!self || !enabled.load(std::memory_order_acquire)) return false;

  try {
    {
      std::lock_guard<std::mutex> lock(componentsMutex);
      if ((++weightCalls & 255u) == 0) PruneExpiredLocked();
      auto found = components.find(self);
      if (found != components.end()) {
        if (found->second.weakObject.Get() == self) return found->second.authored;
        components.erase(found);
      }
    }

    const auto name = String(RuntimeShapes::Call(getName, self));
    const bool authored = EiemPhysicsComponentIdentity::IsGeneratedName(name);
    {
      std::lock_guard<std::mutex> lock(componentsMutex);
      auto found = components.find(self);
      if (found != components.end() && found->second.weakObject.Get() == self)
        return found->second.authored;
      if (components.size() >= MaximumTrackedComponents) return authored;
      components.insert_or_assign(self, Component{RuntimeShapes::Ref::Make(self, true), authored});
    }
    if (authored)
      Log("[PHYSICS-RUNTIME-POLICY] component=%s gameSetter=skipped authoredValue=serialized", name.c_str());
    return authored;
  } catch (const std::exception& error) {
    if (!classificationGapReported.exchange(true, std::memory_order_relaxed))
      Log("[PHYSICS-RUNTIME-GAP] phase=component-classification reason=%s policy=gameSetterFallback", error.what());
    return false;
  }
}

void SetWeight(void* self, float value, void* methodInfo) {
  if (InterceptStageWeight(self, value)) return;
  if (!IsAuthoredGroup(self) && originalSetWeight)
    originalSetWeight(self, value, methodInfo);
}

void SetWeightIgnorePlaying(void* self, float value, void* methodInfo) {
  if (InterceptStageWeight(self, value)) return;
  if (!IsAuthoredGroup(self) && originalSetWeightIgnorePlaying)
    originalSetWeightIgnorePlaying(self, value, methodInfo);
}

// Unity's Animator writes BeyondBoneCloth.*Property fields directly in C++ and invokes
// OnDidApplyAnimationProperties(), bypassing SetClothSimulateWeight* entirely!
// While a cloth component is stage-locked, record the Animator's weight for later restore
// and re-pin simulation weight=1.0, blend=targetBlend, LOD=999 before letting the game commit.
void OnDidApplyAnimationPropertiesHook(void* self, void* methodInfo) {
  if (!inInternalApply && self && hasStageLocks.load(std::memory_order_acquire)) {
    bool locked = false;
    float targetBlend = 1.f;
    {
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
            if (std::isfinite(animSim) && animSim < 0.999f) {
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

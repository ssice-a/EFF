#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <limits>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include "eiem_physics_component_identity.h"
#include "eiem_cloth_layers.h"
namespace Entry {

namespace PhysicsRuntime {
using WeightSetter = void (*)(void*, float, void*);
struct Component {
  RuntimeShapes::Ref weakObject;
  bool authored = false;
  float serializedWeight = 1.f;
  std::string name;
  EiemClothLayers::WeightPolicyMode weightMode = EiemClothLayers::WeightPolicyMode::KeepAuthored;
  float weightFloor = 0.35f;
  uint64_t policyRev = 0;
};

struct StageWeightLock {
  RuntimeShapes::Ref weakObject;
  float lastGameWeight = 1.f;
  float targetBlend = 1.f;
  float targetSim = 1.f;
  bool hasGameWeight = false;
  bool lastFromAnimator = false;
};

std::unordered_map<void*, Component> components;
std::unordered_map<void*, StageWeightLock> stageLocks;
std::unordered_map<void*, RuntimeShapes::Ref> registeredAuthored;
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
std::atomic<bool> hasModPhysicsGroups{false};
std::atomic<bool> hasRegisteredAuthored{false};
std::atomic<bool> hasRegisteredGlobalCloth{false};
std::atomic<bool> hasWeightPolicies{false};
std::atomic<uint64_t> weightPolicyRevision{1};
std::unordered_map<std::string, std::vector<EiemClothLayers::WeightPolicy>> packageWeightPolicies;
std::mutex componentsMutex;
std::atomic<bool> classificationGapReported{false};
constexpr size_t MaximumTrackedComponents = 4096;
void* getName = nullptr;
void* dataGetter = nullptr;
void* dataSimField = nullptr;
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
  for (auto it = registeredAuthored.begin(); it != registeredAuthored.end();) {
    if (!it->second.Get()) it = registeredAuthored.erase(it);
    else ++it;
  }
  hasStageLocks.store(!stageLocks.empty(), std::memory_order_release);
  hasRegisteredAuthored.store(!registeredAuthored.empty(), std::memory_order_release);
}

void PruneExpired() noexcept {
  if (!enabled.load(std::memory_order_acquire)) return;
  try {
    std::lock_guard<std::mutex> lock(componentsMutex);
    if (components.empty() && stageLocks.empty() && registeredAuthored.empty()) return;
    PruneExpiredLocked();
  } catch (...) {}
}

void LockStageWeight(void* component, float currentWeight, float targetBlend = 1.f, float targetSim = 1.f) noexcept {
  if (!component || !enabled.load(std::memory_order_acquire)) return;
  const float safeBlend = std::isfinite(targetBlend) ? std::clamp(targetBlend, 0.f, 1.f) : 1.f;
  const float safeSim = std::isfinite(targetSim) ? std::clamp(targetSim, 0.f, 1.f) : 1.f;
  try {
    std::lock_guard<std::mutex> lock(componentsMutex);
    auto found = stageLocks.find(component);
    if (found != stageLocks.end() && found->second.weakObject.Get() == component) {
      found->second.targetBlend = safeBlend;
      found->second.targetSim = safeSim;
      return;
    }
    if (stageLocks.size() >= MaximumTrackedComponents) return;
    stageLocks.insert_or_assign(
        component, StageWeightLock{RuntimeShapes::Ref::Make(component, true), currentWeight, safeBlend, safeSim, false});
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

void RegisterPackageWeightPolicies(const std::string& package,
                                   const std::vector<EiemClothLayers::WeightPolicy>& policies) noexcept {
  try {
    std::lock_guard<std::mutex> lock(componentsMutex);
    if (policies.empty()) packageWeightPolicies.erase(package);
    else packageWeightPolicies[package] = policies;
    hasWeightPolicies.store(!packageWeightPolicies.empty(), std::memory_order_release);
    weightPolicyRevision.fetch_add(1, std::memory_order_release);
  } catch (...) {}
}

void ClearStalePackageWeightPolicies(const std::set<std::string>& removedOrReloaded) noexcept {
  if (!hasWeightPolicies.load(std::memory_order_acquire)) return;
  try {
    std::lock_guard<std::mutex> lock(componentsMutex);
    bool changed = false;
    for (const auto& pkg : removedOrReloaded) {
      if (packageWeightPolicies.erase(pkg)) changed = true;
    }
    if (changed) {
      hasWeightPolicies.store(!packageWeightPolicies.empty(), std::memory_order_release);
      weightPolicyRevision.fetch_add(1, std::memory_order_release);
    }
  } catch (...) {}
}

void MatchPolicyLocked(const std::string& compName,
                       EiemClothLayers::WeightPolicyMode& outMode,
                       float& outFloor) noexcept {
  outMode = EiemClothLayers::WeightPolicyMode::KeepAuthored;
  outFloor = 0.35f;
  if (packageWeightPolicies.empty() || compName.empty()) return;
  for (const auto& [pkg, list] : packageWeightPolicies) {
    const std::string prefix = "__EFF_" + pkg + "_";
    if (compName.compare(0, prefix.size(), prefix) != 0) continue;
    const std::string tail = compName.substr(prefix.size());
    const EiemClothLayers::WeightPolicy* wildcard = nullptr;
    for (const auto& pol : list) {
      if (pol.groupKey.empty()) { wildcard = &pol; continue; }
      if (tail == pol.groupKey || compName.find(pol.groupKey) != std::string::npos) {
        outMode = pol.mode;
        outFloor = pol.floorWeight;
        return;
      }
    }
    if (wildcard) {
      outMode = wildcard->mode;
      outFloor = wildcard->floorWeight;
      return;
    }
  }
}

void RegisterAuthoredComponent(void* component) noexcept {
  if (!component) return;
  registeredAuthoredBloom.Add(component);
  try {
    float initialWeight = 1.f;
    if (dataGetter && dataSimField && il2cpp_field_get_value) {
      try {
        void* sdata = RuntimeShapes::Call(dataGetter, component);
        if (sdata) {
          float serCur = 1.f;
          il2cpp_field_get_value(sdata, dataSimField, &serCur);
          if (std::isfinite(serCur) && serCur >= 0.f) initialWeight = serCur;
        }
      } catch (...) {}
    }
    auto weak = RuntimeShapes::Ref::Make(component, true);
    {
      std::lock_guard<std::mutex> lock(componentsMutex);
      registeredAuthored.insert_or_assign(component, weak);
      if (components.size() < MaximumTrackedComponents)
        components.insert_or_assign(component, Component{std::move(weak), true, initialWeight});
    }
    hasRegisteredAuthored.store(true, std::memory_order_release);
  } catch (...) {}
}

void UnregisterAuthoredComponent(void* component) noexcept {
  if (!component) return;
  if (!hasRegisteredAuthored.load(std::memory_order_acquire)) return;
  std::lock_guard<std::mutex> lock(componentsMutex);
  registeredAuthored.erase(component);
  if (registeredAuthored.empty())
    hasRegisteredAuthored.store(false, std::memory_order_release);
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

ULONGLONG lastPruneTick = 0;

bool IsAuthoredGroupImpl(void* self, float incomingValue, float* outWeight, bool skipGlobalCheck,
                         EiemClothLayers::WeightPolicyMode* outMode = nullptr,
                         float* outFloor = nullptr) noexcept {
  if (outMode) *outMode = EiemClothLayers::WeightPolicyMode::KeepAuthored;
  if (outFloor) *outFloor = 0.35f;
  if (!self || !enabled.load(std::memory_order_acquire)) return false;
  if (!skipGlobalCheck && IsRegisteredGlobalCloth(self)) return false;
  const bool regActive = hasRegisteredAuthored.load(std::memory_order_acquire);
  const bool modPhys = hasModPhysicsGroups.load(std::memory_order_acquire);
  if (!regActive && !modPhys) return false;
  auto syncPolicy = [&](Component& comp) {
    // Under componentsMutex, even removal of the last policy invalidates live components.
    const uint64_t curPolicyRev = weightPolicyRevision.load(std::memory_order_acquire);
    if (comp.policyRev == curPolicyRev) return;
    if (!packageWeightPolicies.empty() && comp.name.empty() && getName) {
      try { comp.name = String(RuntimeShapes::Call(getName, self)); } catch (...) {}
    }
    MatchPolicyLocked(comp.name, comp.weightMode, comp.weightFloor);
    comp.policyRev = curPolicyRev;
  };
  if (regActive && registeredAuthoredBloom.MayContain(self)) {
    std::lock_guard<std::mutex> lock(componentsMutex);
    auto it = registeredAuthored.find(self);
    if (it != registeredAuthored.end()) {
      if (it->second.Get() == self) {
        auto cf = components.find(self);
        if (cf != components.end() && cf->second.weakObject.Get() == self) {
          syncPolicy(cf->second);
          if (outWeight && std::isfinite(cf->second.serializedWeight) && cf->second.serializedWeight >= 0.f) {
            *outWeight = cf->second.serializedWeight;
          }
          if (outMode) *outMode = cf->second.weightMode;
          if (outFloor) *outFloor = cf->second.weightFloor;
        }
        return true;
      }
      registeredAuthored.erase(it);
      if (registeredAuthored.empty()) hasRegisteredAuthored.store(false, std::memory_order_release);
    }
  }
  if (!modPhys) return false;

  try {
    {
      std::lock_guard<std::mutex> lock(componentsMutex);
      auto found = components.find(self);
      if (found != components.end()) {
        if (found->second.weakObject.Get() == self) {
          if (found->second.authored) syncPolicy(found->second);
          if (outWeight && found->second.authored &&
              std::isfinite(found->second.serializedWeight) && found->second.serializedWeight >= 0.f) {
            *outWeight = found->second.serializedWeight;
          }
          if (found->second.authored) {
            if (outMode) *outMode = found->second.weightMode;
            if (outFloor) *outFloor = found->second.weightFloor;
          }
          return found->second.authored;
        }
        components.erase(found);
      }
    }

    const auto name = String(RuntimeShapes::Call(getName, self));
    const bool authored = EiemPhysicsComponentIdentity::IsGeneratedName(name) &&
                          name.rfind("__EFF_GlobalCloth_", 0) != 0;
    float initialWeight = 1.f;
    bool gotSerialized = false;
    if (authored && dataGetter && dataSimField && il2cpp_field_get_value) {
      try {
        void* sdata = RuntimeShapes::Call(dataGetter, self);
        if (sdata) {
          float serCur = 1.f;
          il2cpp_field_get_value(sdata, dataSimField, &serCur);
          if (std::isfinite(serCur) && serCur >= 0.f) {
            initialWeight = serCur;
            gotSerialized = true;
          }
        }
      } catch (...) {}
    }
    if (authored && !gotSerialized && simField && il2cpp_field_get_value) {
      float cur = 1.f;
      il2cpp_field_get_value(self, simField, &cur);
      if (std::isfinite(cur) && cur > 0.f) initialWeight = cur;
    }
    if (outWeight && authored) *outWeight = initialWeight;
    {
      std::lock_guard<std::mutex> lock(componentsMutex);
      auto found = components.find(self);
      if (found != components.end() && found->second.weakObject.Get() == self) {
        if (outWeight && found->second.authored &&
            std::isfinite(found->second.serializedWeight) && found->second.serializedWeight >= 0.f) {
          *outWeight = found->second.serializedWeight;
        }
        return found->second.authored;
      }
      if (components.size() >= MaximumTrackedComponents) {
        const ULONGLONG nowTick = GetTickCount64();
        if (nowTick - lastPruneTick >= 2000) {
          lastPruneTick = nowTick;
          PruneExpiredLocked();
        }
      }
      if (components.size() >= MaximumTrackedComponents) return authored;
      Component entry{RuntimeShapes::Ref::Make(self, true), authored, initialWeight, name};
      if (authored && hasWeightPolicies.load(std::memory_order_acquire)) {
        MatchPolicyLocked(entry.name, entry.weightMode, entry.weightFloor);
        entry.policyRev = weightPolicyRevision.load(std::memory_order_acquire);
        if (outMode) *outMode = entry.weightMode;
        if (outFloor) *outFloor = entry.weightFloor;
      }
      components.insert_or_assign(self, std::move(entry));
    }
    if (authored) {
      if (std::isfinite(incomingValue))
        Log("[PHYSICS-RUNTIME-POLICY] component=%s gameSetter=skipped authoredValue=serialized incoming=%.3f serialized=%.3f",
            name.c_str(), incomingValue, initialWeight);
      else
        Log("[PHYSICS-RUNTIME-POLICY] component=%s gameSetter=skipped authoredValue=serialized serialized=%.3f",
            name.c_str(), initialWeight);
    }
    return authored;
  } catch (const std::exception& error) {
    if (!classificationGapReported.exchange(true, std::memory_order_relaxed))
      Log("[PHYSICS-RUNTIME-GAP] phase=component-classification reason=%s policy=gameSetterFallback", error.what());
    return false;
  }
}

bool IsAuthoredGroup(void* self, float incomingValue = std::numeric_limits<float>::quiet_NaN()) noexcept {
  return IsAuthoredGroupImpl(self, incomingValue, nullptr, false);
}

float AuthoredSerializedWeight(void* self) noexcept {
  if (!self) return 1.f;
  {
    std::lock_guard<std::mutex> lock(componentsMutex);
    auto found = components.find(self);
    if (found != components.end() && found->second.weakObject.Get() == self &&
        std::isfinite(found->second.serializedWeight) && found->second.serializedWeight >= 0.f) {
      return found->second.serializedWeight;
    }
  }
  if (dataGetter && dataSimField && il2cpp_field_get_value) {
    try {
      void* sdata = RuntimeShapes::Call(dataGetter, self);
      if (sdata) {
        float serCur = 1.f;
        il2cpp_field_get_value(sdata, dataSimField, &serCur);
        if (std::isfinite(serCur) && serCur >= 0.f) return serCur;
      }
    } catch (...) {}
  }
  return 1.f;
}

// Endfield drives SetClothSimulateWeight* from animation curves (UIModels
// CharUIModelMono, World CharacterAnimationBlackboard, EnemyAnimationBlackboard,
// HorseAnimDriverAction, IFix.UpdateDynamicBone), using -1 (-> Clamp01 = 0) or
// 0.01 to yield vanilla cloth to hand-keyed vanilla animations. EFF-authored
// BeyondBoneCloth (__EFF_*) and GlobalCloth have no hand-keyed vanilla curves
// and handle teleports natively via inertiaConstraint.teleportMode=Reset;
// ignore game curve-driven weight sweeps while leaving vanilla cloth untouched.
void SetWeight(void* self, float value, void* methodInfo) {
  if (InterceptStageWeight(self, value)) return;
  if (IsRegisteredGlobalCloth(self)) return;
  float serWeight = 1.f;
  auto mode = EiemClothLayers::WeightPolicyMode::KeepAuthored;
  float floorW = 0.35f;
  if (IsAuthoredGroupImpl(self, value, &serWeight, true, &mode, &floorW)) {
    if (mode == EiemClothLayers::WeightPolicyMode::KeepAuthored) return;
    const float resolved = EiemClothLayers::ResolvePhysicsWeight(mode, serWeight, value, floorW);
    if (originalSetWeight) originalSetWeight(self, resolved, methodInfo);
    return;
  }
  if (originalSetWeight) originalSetWeight(self, value, methodInfo);
}

void SetWeightIgnorePlaying(void* self, float value, void* methodInfo) {
  if (InterceptStageWeight(self, value)) return;
  if (IsRegisteredGlobalCloth(self)) return;
  float serWeight = 1.f;
  auto mode = EiemClothLayers::WeightPolicyMode::KeepAuthored;
  float floorW = 0.35f;
  if (IsAuthoredGroupImpl(self, value, &serWeight, true, &mode, &floorW)) {
    if (mode == EiemClothLayers::WeightPolicyMode::KeepAuthored) return;
    const float resolved = EiemClothLayers::ResolvePhysicsWeight(mode, serWeight, value, floorW);
    if (originalSetWeightIgnorePlaying) originalSetWeightIgnorePlaying(self, resolved, methodInfo);
    return;
  }
  if (originalSetWeightIgnorePlaying) originalSetWeightIgnorePlaying(self, value, methodInfo);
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
    float targetSim = 1.f;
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
          targetSim = found->second.targetSim;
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
      if (simField) il2cpp_field_set_value(self, simField, &targetSim);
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
    } else if (!locked && il2cpp_field_set_value) {
      float targetWeight = std::numeric_limits<float>::quiet_NaN();
      auto mode = EiemClothLayers::WeightPolicyMode::KeepAuthored;
      float floorW = 0.35f;
      if (IsAuthoredGroupImpl(self, std::numeric_limits<float>::quiet_NaN(), &targetWeight, true, &mode, &floorW)) {
        constexpr int32_t kAuthoredLod = 999;
        if (!std::isfinite(targetWeight)) targetWeight = AuthoredSerializedWeight(self);
        if (mode != EiemClothLayers::WeightPolicyMode::KeepAuthored && simField && il2cpp_field_get_value) {
          float animSim = 1.f;
          il2cpp_field_get_value(self, simField, &animSim);
          targetWeight = EiemClothLayers::ResolvePhysicsWeight(mode, targetWeight, animSim, floorW);
        }
        if (simField) il2cpp_field_set_value(self, simField, &targetWeight);
        if (lodField) { int32_t hi = kAuthoredLod; il2cpp_field_set_value(self, lodField, &hi); }
        if (abilityLodField) { int32_t hi = kAuthoredLod; il2cpp_field_set_value(self, abilityLodField, &hi); }
      }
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
    try {
      auto dataClass = FindClass("BeyondDynamicBone", "ClothSerializeData", assemblies, count);
      if (dataClass) {
        dataGetter = Exact(cloth, "get_SerializeData", {}, "BeyondDynamicBone.ClothSerializeData", false);
        dataSimField = FullResourceReload::Field(dataClass, "clothSimulateWeight", "System.Single");
      }
    } catch (...) {}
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

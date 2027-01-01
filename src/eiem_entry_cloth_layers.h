// SPDX-License-Identifier: MIT
#pragma once
// Endfield native Animator -> Custom-Skeleton PreCloth bridge for EFFCL01\0 resources.
// Resolve the active controller's typed parameters and layer names before sampling.
#include "eiem_cloth_binding.h"
#include <limits>
#include <atomic>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace Entry {
namespace RuntimeClothLayers {

using RuntimeShapes::Call;
using RuntimeShapes::Ref;

struct AnimatorApi {
  Ref animatorType;
  void* parentComponent = nullptr;
  bool includeInactive = false;
  void* active = nullptr;
  void* initialized = nullptr;
  void* stringToHash = nullptr;
  void* getFloatId = nullptr;
  void* layerCount = nullptr;
  void* getLayerName = nullptr;
  void* getLayerWeight = nullptr;
  void* getCurrentState = nullptr;
  void* getNextState = nullptr;
  void* getTransition = nullptr;
  void* isInTransition = nullptr;
  void* stateNameField = nullptr;      // AnimatorStateInfo.m_Name (shortNameHash)
  void* stateFullPathField = nullptr;  // AnimatorStateInfo.m_FullPath (fullPathHash)
  void* statePhaseField = nullptr;     // AnimatorStateInfo.m_NormalizedTime
  void* transitionPhaseField = nullptr;// AnimatorTransitionInfo.m_NormalizedTime

  void* getController = nullptr;
  void* hasState = nullptr;
  void* getParameters = nullptr;
  void* getParameterCount = nullptr;
  void* parameterName = nullptr;
  void* parameterType = nullptr;

  // State names retained solely for compatibility with v1 gait slots.
  int32_t sIdleShort = 0, sIdleFull = 0;
  int32_t sWalkShort = 0, sWalkFull = 0;
  int32_t sRunShort = 0, sRunFull = 0;
  int32_t sSprintShort = 0, sSprintFull = 0;

  bool ready = false;
};

struct BoundBone {
  std::string path;
  Ref transform;
  EiemClothLayers::TRS10 rest{}, last{};
  uint8_t lastMask=0;
};

struct Instance {
  std::string package;
  std::string skeleton;
  Ref renderer;
  Ref animator;
  std::shared_ptr<const EiemClothLayers::Document> doc;
  std::vector<BoundBone> targets;
  std::vector<BoundBone> sources; // vanilla reference bones for inherit_links
  Ref controller;
  EiemClothBinding::Plan plan;
  int layerCount=-1, parameterCount=-1;
  bool reportFrame=false, reportedGap=false;
  int lastFrame = -1;
  bool layerChecked = false;
};

AnimatorApi api;
std::map<void*, Instance> instances;
std::atomic<bool> hasActiveInstances{false};

inline bool HasActive() noexcept {
  return hasActiveInstances.load(std::memory_order_acquire) && api.ready;
}

inline int32_t HashName(const char* name) {
  if (!api.stringToHash || !il2cpp_string_new) return 0;
  void* str = il2cpp_string_new(name);
  void* args[] = {str};
  return RuntimeShapes::Scalar<int32_t>(api.stringToHash, nullptr, args);
}

inline void Bind(void** assemblies, size_t count) {
  try {
    auto klass = [&](const char* ns, const char* nm) {
      return FindClass(ns, nm, assemblies, count);
    };
    auto animator = klass("UnityEngine", "Animator");
    auto component = klass("UnityEngine", "Component");
    auto behaviour = klass("UnityEngine", "Behaviour");
    auto parameter = klass("UnityEngine", "AnimatorControllerParameter");
    Require(parameter!=nullptr,"cloth AnimatorControllerParameter missing");
    auto state = klass("UnityEngine", "AnimatorStateInfo");
    auto transition = klass("UnityEngine", "AnimatorTransitionInfo");
    if (!animator || !component || !behaviour || !state || !transition) return;

    AnimatorApi next;
    next.animatorType = Ref::Make(il2cpp_type_get_object(il2cpp_class_get_type(animator)), false);
    next.parentComponent = Exact(component, "GetComponentInParent", {"System.Type", "System.Boolean"}, "UnityEngine.Component", false);
    next.includeInactive = next.parentComponent != nullptr;
    if (!next.parentComponent)
      next.parentComponent = Exact(component, "GetComponentInParent", {"System.Type"}, "UnityEngine.Component", false);
    next.active = Exact(behaviour, "get_isActiveAndEnabled", {}, "System.Boolean", false);
    next.initialized = Exact(animator, "get_isInitialized", {}, "System.Boolean", false);
    next.stringToHash = Exact(animator, "StringToHash", {"System.String"}, "System.Int32", true);
    next.getFloatId = Exact(animator, "GetFloat", {"System.Int32"}, "System.Single", false);
    next.getController = Exact(animator,"get_runtimeAnimatorController",{},"UnityEngine.RuntimeAnimatorController",false);
    next.hasState = Exact(animator,"HasState",{"System.Int32","System.Int32"},"System.Boolean",false);
    next.getParameters = Exact(animator,"get_parameters",{},"UnityEngine.AnimatorControllerParameter[]",false);
    next.getParameterCount = Exact(animator,"get_parameterCount",{},"System.Int32",false);
    next.parameterName = Exact(parameter,"get_name",{},"System.String",false);
    next.parameterType = Exact(parameter,"get_type",{},"UnityEngine.AnimatorControllerParameterType",false);
    next.layerCount = Exact(animator, "get_layerCount", {}, "System.Int32", false);
    next.getLayerName = Exact(animator, "GetLayerName", {"System.Int32"}, "System.String", false);
    next.getLayerWeight = Exact(animator, "GetLayerWeight", {"System.Int32"}, "System.Single", false);
    next.getCurrentState = Exact(animator, "GetCurrentAnimatorStateInfo", {"System.Int32"}, "UnityEngine.AnimatorStateInfo", false);
    next.getNextState = Exact(animator, "GetNextAnimatorStateInfo", {"System.Int32"}, "UnityEngine.AnimatorStateInfo", false);
    next.getTransition = Exact(animator, "GetAnimatorTransitionInfo", {"System.Int32"}, "UnityEngine.AnimatorTransitionInfo", false);
    next.isInTransition = Exact(animator, "IsInTransition", {"System.Int32"}, "System.Boolean", false);

    try { next.stateNameField = FullResourceReload::Field(state, "m_Name", "System.Int32"); } catch (...) {}
    next.stateFullPathField = FullResourceReload::Field(state, "m_FullPath", "System.Int32");
    next.statePhaseField = FullResourceReload::Field(state, "m_NormalizedTime", "System.Single");
    next.transitionPhaseField = FullResourceReload::Field(transition, "m_NormalizedTime", "System.Single");

    Require(next.animatorType.Get() && next.parentComponent && next.active && next.initialized &&
            next.stringToHash && next.getFloatId && next.layerCount && next.getLayerWeight &&
            next.getCurrentState && next.stateFullPathField && next.statePhaseField && next.getLayerName &&
            next.getController && next.getParameters && next.getParameterCount &&
            next.parameterName && next.parameterType,"cloth Animator metadata API incomplete");

    api = std::move(next);
    api.sIdleShort   = HashName("LoopClothAddIdle");
    api.sIdleFull    = HashName("LoopClothAddLayer.LoopClothAddIdle");
    api.sWalkShort   = HashName("LoopClothAddWalk");
    api.sWalkFull    = HashName("LoopClothAddLayer.LoopClothAddWalk");
    api.sRunShort    = HashName("LoopClothAddRun");
    api.sRunFull     = HashName("LoopClothAddLayer.LoopClothAddRun");
    api.sSprintShort = HashName("LoopClothAddSprint");
    api.sSprintFull  = HashName("LoopClothAddLayer.LoopClothAddSprint");
    api.ready = true;
    Log("[CLOTH-LAYERS-READY] typed Animator routes and legacy cloth inputs installed");
  } catch (const std::exception& error) {
    Log("[CLOTH-LAYERS-GAP] phase=bind reason=%s", error.what());
  }
}

inline int IdentifyGaitHash(int32_t shortHash, int32_t fullHash) noexcept {
  if ((shortHash && shortHash == api.sIdleShort) || (fullHash && fullHash == api.sIdleFull)) return EiemClothLayers::L10_Idle;
  if ((shortHash && shortHash == api.sWalkShort) || (fullHash && fullHash == api.sWalkFull)) return EiemClothLayers::L10_Walk;
  if ((shortHash && shortHash == api.sRunShort) || (fullHash && fullHash == api.sRunFull)) return EiemClothLayers::L10_Run;
  if ((shortHash && shortHash == api.sSprintShort) || (fullHash && fullHash == api.sSprintFull)) return EiemClothLayers::L10_Sprint;
  return EiemClothLayers::L10_Off;
}

inline void RefreshPlan(Instance& inst,void* anim) {
  void* controller=Call(api.getController,anim);
  const auto count=RuntimeShapes::Scalar<int>(api.layerCount,anim);
  const auto params=RuntimeShapes::Scalar<int>(api.getParameterCount,anim);
  if (inst.layerChecked && inst.controller.Get()==controller &&
      inst.layerCount==count && inst.parameterCount==params) return;

  EiemClothBinding::Inputs inputs;
  Require(count>=0 && count<=1024 && params>=0 && params<=16384,"cloth controller metadata bounds");
  if (controller && count) {
    for (int i=0;i<count;++i) {
      int idx=i;
      void* args[]={&idx};
      const auto name=String(Call(api.getLayerName,anim,args));
      auto entry=inputs.layers.emplace(name,i);
      if (!entry.second) entry.first->second=-1;
    }
    if (params) {
      auto items=Ref::Make(Call(api.getParameters,anim),false);
      for (auto item:FullResourceReload::ReferenceArray(items.Get(),size_t(params))) {
        if (!item) continue;
        const auto type=RuntimeShapes::Scalar<int32_t>(api.parameterType,item);
        auto name=String(Call(api.parameterName,item));
        inputs.Declare(name,HashName(name.c_str()),type);
      }
    }
  }
  if (api.hasState) for (const auto& d:inst.doc->routes) {
    int idx=inputs.Layer(d.layer);
    if (!d.kind || idx<0) continue;
    int32_t hash=int32_t(d.state);
    void* args[]={&idx,&hash};
    try {
      if (!RuntimeShapes::Scalar<bool>(api.hasState,anim,args)) inputs.absentStates.emplace(idx,d.state);
    } catch (...) {} // Full path equality during sampling remains mandatory.
  }
  auto plan=EiemClothBinding::Resolve(*inst.doc,inputs);
  if (!inst.reportedGap) {
    size_t printed=0;
    for (size_t i=0;i<inst.doc->routes.size() && printed<12;++i) {
      const auto& d=inst.doc->routes[i];
      int idx=inputs.Layer(d.layer);
      if (idx<0) continue; // Valid alternative layout not installed on this Animator.
      const char* reason=nullptr;
      if (inputs.absentStates.count({idx,d.state})) reason="state-not-found";
      else if (plan.routes[i].layer<0) reason="missing-or-untyped-input";
      else if (std::find(plan.active.begin(),plan.active.end(),i)==plan.active.end()) reason="ambiguous";
      if (reason) {
        Log("[CLOTH-ROUTE-GAP] package=%s layer=%s slot=%u sample=%s state=%08X reason=%s",
            inst.package.c_str(),d.layer.c_str(),unsigned(d.slot),d.sample.c_str(),unsigned(d.state),reason);
        ++printed;
      }
    }
  }
  auto owner=Ref::Make(controller,false);
  inst.plan=std::move(plan);
  inst.controller=std::move(owner);
  inst.layerCount=count;
  inst.parameterCount=params;
  inst.layerChecked=true;
  inst.reportFrame=true;
  if (!inst.reportedGap) Log("[CLOTH-CONTROLLER] package=%s layers=%d parameters=%d floats=%zu routes=%zu/%zu legacyMissing=0x%X loopLayer=%d drivenPaths=%zu",
      inst.package.c_str(),count,params,inputs.floats.size(),inst.plan.active.size(),inst.doc->routes.size(),
      unsigned(inst.plan.missing),inst.plan.legacyLoop,inst.plan.targets.size());
}

inline EiemClothBinding::Motion ReadMotion(void* anim,void* method,void** args) {
  EiemClothBinding::Motion result;
  auto boxed=Call(method,anim,args);
  if (!boxed || !il2cpp_field_get_value) return result;
  float t=0.f;
  il2cpp_field_get_value(boxed,api.stateFullPathField,&result.full);
  if (api.stateNameField) il2cpp_field_get_value(boxed,api.stateNameField,&result.shortHash);
  il2cpp_field_get_value(boxed,api.statePhaseField,&t);
  if (!std::isfinite(t)) return {};
  result.phase=t; // Cyclic tracks wrap in SampleTrack. Noncyclic tracks clamp at the end.
  return result;
}

inline void SampleController(Instance& inst,void* anim,EiemClothLayers::LiveAnimatorParams& p) {
  RefreshPlan(inst,anim);
  struct CachedLayer {
    EiemClothBinding::Layer layer;
    bool motion=false;
  };
  std::map<int,CachedLayer> layers;
  std::map<int32_t,float> values;
  auto read=[&](int32_t id) {
    auto entry=values.try_emplace(id,std::numeric_limits<float>::quiet_NaN());
    if (entry.second) {
      void* args[]={&id};
      try {entry.first->second=RuntimeShapes::Scalar<float>(api.getFloatId,anim,args);}
      catch (...) {} // A failed read is never an endpoint sample.
    }
    return entry.first->second;
  };
  auto layer=[&](int index,bool motion)->const EiemClothBinding::Layer& {
    auto entry=layers.try_emplace(index);
    auto& cached=entry.first->second;
    auto& l=cached.layer;
    void* args[]={&index};
    if (entry.second) {
      const float w=RuntimeShapes::Scalar<float>(api.getLayerWeight,anim,args);
      l.weight=std::isfinite(w) ? std::clamp(w,0.f,1.f) : 0.f;
    }
    if (motion && !cached.motion && l.weight>0.f) {
      cached.motion=true;
      l.current=ReadMotion(anim,api.getCurrentState,args);
      if (api.isInTransition && api.getNextState && api.getTransition && il2cpp_field_get_value &&
          RuntimeShapes::Scalar<bool>(api.isInTransition,anim,args)) {
        auto transition=Call(api.getTransition,anim,args);
        float t=0.f;
        if (transition) il2cpp_field_get_value(transition,api.transitionPhaseField,&t);
        l.fade=std::isfinite(t) ? std::clamp(t,0.f,1.f) : 0.f;
        l.next=ReadMotion(anim,api.getNextState,args);
      }
    }
    return l;
  };
  EiemClothBinding::Sample(*inst.doc,inst.plan,read,layer,p);
  if (inst.plan.legacyLoop>=0) {
    const auto& l=layer(inst.plan.legacyLoop,true);
    p.loopClothLayerWeight=l.weight;
    p.gaitA=IdentifyGaitHash(l.current.shortHash,int32_t(l.current.full));
    p.phaseA=l.current.phase; p.weightA=1.f-l.fade;
    p.gaitB=IdentifyGaitHash(l.next.shortHash,int32_t(l.next.full));
    p.phaseB=l.next.phase; p.weightB=l.fade;
  }
  if (inst.reportFrame) {
    inst.reportFrame=false;
    Log("[CLOTH-INPUT] package=%s frame=%d missing=0x%X disable=%.4f legacyLR=%.4f legacyFB=%.4f legacyStraight=%.4f",
        inst.package.c_str(),inst.lastFrame,unsigned(p.unavailablePoseMask),p.disableClothOverride,
        p.cClothTiltLR,p.cClothTiltFB,p.cClothTiltFBStraight);
    size_t printed=0;
    for (size_t i:inst.plan.active) {
      if (printed++>=16) break;
      const auto& d=inst.doc->routes[i];
      const auto& x=p.drivers[i];
      Log("[CLOTH-ROUTE] layer=%s sample=%s kind=%u slot=%u state=%08X u=%.4f weight=%.4f nextWeight=%.4f",
          d.layer.c_str(),d.sample.c_str(),unsigned(d.kind),unsigned(d.slot),unsigned(d.state),x.u,x.weight,x.nextWeight);
    }
  }
}
inline void Commit(BoundBone&,const EiemClothLayers::TRS10&,uint8_t);

inline void ReleaseWrites(Instance& inst) noexcept {
  if (!UnityApi::Main()) return;
  for (auto& t:inst.targets) if (t.lastMask) {
    try { Commit(t,t.rest,0); } catch (...) {}
  }
}

inline void Forget(void* renderer) noexcept {
  if (!renderer) return;
  auto found=instances.find(renderer);
  if (found!=instances.end()) {
    ReleaseWrites(found->second);
    instances.erase(found);
    hasActiveInstances.store(!instances.empty(), std::memory_order_release);
  }
}

inline void ClearAll() noexcept {
  for (auto& entry:instances) ReleaseWrites(entry.second);
  instances.clear();
  hasActiveInstances.store(false, std::memory_order_release);
}

inline void Register(void* renderer, const RuntimeControls::Spec& spec,
                     const EiemAuthorBoneAnimation::Skeleton* skeleton,
                     const std::vector<std::string>& palette,
                     const std::shared_ptr<const EiemClothLayers::Document>& doc) {
  if (!doc || doc->Empty()) return;
  // Always apply per-package physics weight policies even if this doc has no pose/loop bones!
  if (!doc->weightPolicies.empty()) {
    PhysicsRuntime::RegisterPackageWeightPolicies(spec.package, doc->weightPolicies);
  }
  if (doc->poseSlots.empty() && doc->loopSlots.empty() && doc->inheritLinks.empty()) return;
  if (!api.ready || !RuntimeShapes::Alive(renderer) || !skeleton) return;
  if (instances.count(renderer)) return;

  try {
    RuntimeBones::BindMethods();
    auto& methods=RuntimeBones::methods;
    auto transformClass=RuntimeShapes::api.transformClass;
    if (!methods.getPosition) methods.getPosition=Exact(transformClass,"get_localPosition",{},"UnityEngine.Vector3",false);
    if (!methods.getRotation) methods.getRotation=Exact(transformClass,"get_localRotation",{},"UnityEngine.Quaternion",false);
    if (!methods.getScale) methods.getScale=Exact(transformClass,"get_localScale",{},"UnityEngine.Vector3",false);
    void* anim = nullptr;
    if (api.includeInactive) {
      bool inc = true;
      void* args[] = {api.animatorType.Get(), &inc};
      anim = Call(api.parentComponent, renderer, args);
    } else {
      void* args[] = {api.animatorType.Get()};
      anim = Call(api.parentComponent, renderer, args);
    }
    if (!RuntimeShapes::Alive(anim)) return;

    // Collect needed target and source bone paths from doc.
    std::set<std::string> wantedTargets, wantedSources;
    for (const auto& s : doc->poseSlots)
      for (const auto& tr : s.tracks) wantedTargets.insert(tr.path);
    for (const auto& s : doc->loopSlots)
      for (const auto& tr : s.tracks) wantedTargets.insert(tr.path);
    for (const auto& l : doc->inheritLinks) {
      wantedTargets.insert(l.target);
      wantedSources.insert(l.source);
    }

    // Build path -> skeleton node index lookup.
    std::unordered_map<std::string, size_t> nodeByPath;
    for (size_t i = 0; i < skeleton->nodes.size(); ++i)
      nodeByPath.emplace(skeleton->nodes[i].path, i);

    // Resolve live Transforms from the SkinnedMeshRenderer's bone palette + parent climb.
    void* nativeBones = RuntimeGameBones::DisplayPose::InstalledNativeBones(renderer);
    auto array = nativeBones ? Ref::Make(nativeBones, false) : Ref::Make(Call(RuntimeShapes::api.bones, renderer), false);
    size_t expected=palette.size();
#if defined(EIEM_EXPERIMENTAL_MESH_CLOTH)
    size_t actual=0;
    if (ArrayLength(array.Get(),&actual) && actual==expected+2) {
      auto attached=RuntimeShapes::SourceMesh(renderer);
      if (RuntimeShapes::BindingMesh(renderer,attached)!=attached) expected=actual;
    }
#endif
    auto slots = FullResourceReload::ReferenceArray(array.Get(), expected);

    std::unordered_map<std::string, void*> liveByPath;
    for (size_t slot = 0; slot < palette.size(); ++slot) {
      auto nit = nodeByPath.find(palette[slot]);
      if (nit == nodeByPath.end()) continue;
      void* tr = slots[slot];
      for (int32_t i = int32_t(nit->second); i >= 0 && RuntimeShapes::Alive(tr); i = skeleton->nodes[size_t(i)].parent) {
        const auto& node = skeleton->nodes[size_t(i)];
        if (!node.source && !node.path.empty())
          Require(String(Call(RuntimeShapes::api.name,tr))==node.path.substr(node.path.find_last_of('/')+1),
                  "cloth bone path mismatch: "+node.path);
        auto existing=liveByPath.try_emplace(node.path,tr);
        Require(existing.second || existing.first->second==tr,"ambiguous cloth bone path: "+node.path);
        if (node.parent >= 0) tr = RuntimeBones::ReadParent(tr);
      }
    }

    auto makeRest = [](const EiemAuthorBoneAnimation::Node& node) -> EiemClothLayers::TRS10 {
      return {
        node.position[0], node.position[1], node.position[2],
        node.rotation[0], node.rotation[1], node.rotation[2], node.rotation[3],
        node.scale[0], node.scale[1], node.scale[2]
      };
    };

    Instance inst;
    inst.package = spec.package;
    inst.skeleton = spec.skeleton;
    inst.renderer = Ref::Make(renderer, true);
    inst.animator = Ref::Make(anim, true);
    inst.doc = doc;
    for (const auto& p : wantedTargets) {
      auto lit = liveByPath.find(p);
      auto nit = nodeByPath.find(p);
      if (lit == liveByPath.end() || nit == nodeByPath.end()) continue;
      if (skeleton->nodes[nit->second].source) continue; // Vanilla transforms are read-only.
      inst.targets.push_back({p, Ref::Make(lit->second, false), makeRest(skeleton->nodes[nit->second])});
    }
    for (const auto& p : wantedSources) {
      auto lit = liveByPath.find(p);
      auto nit = nodeByPath.find(p);
      if (lit == liveByPath.end() || nit == nodeByPath.end()) continue;
      inst.sources.push_back({p, Ref::Make(lit->second, false), makeRest(skeleton->nodes[nit->second])});
    }
    if (inst.targets.size()!=wantedTargets.size() || inst.sources.size()!=wantedSources.size())
      Log("[CLOTH-LAYERS-COVERAGE] package=%s writable=%zu/%zu sources=%zu/%zu",
          spec.package.c_str(),inst.targets.size(),wantedTargets.size(),inst.sources.size(),wantedSources.size());
    if (inst.targets.empty()) return;

    const size_t tCount = inst.targets.size();
    const size_t sCount = inst.sources.size();
    instances.emplace(renderer, std::move(inst));
    hasActiveInstances.store(true, std::memory_order_release);
    Log("[CLOTH-LAYERS-BIND] package=%s skeleton=%s targets=%zu inheritSources=%zu poseSlots=%zu loopSlots=%zu",
        spec.package.c_str(), spec.skeleton.c_str(), tCount, sCount,
        doc->poseSlots.size(), doc->loopSlots.size());
  } catch (const std::exception& error) {
    Log("[CLOTH-LAYERS-BIND-GAP] package=%s skeleton=%s reason=%s",
        spec.package.c_str(), spec.skeleton.c_str(), error.what());
  }
}

// Relinquish a channel once, and only if it still contains our last value.
// A new controller, an artist animation or native simulation may already own it.
inline void Commit(BoundBone& t,const EiemClothLayers::TRS10& value,uint8_t mask) {
  if (!mask && !t.lastMask) return;
  void* tr=t.transform.Get();
  if (!RuntimeShapes::Alive(tr)) return;
  auto out=value;
  uint8_t write=mask;
  const unsigned released=t.lastMask & ~unsigned(mask);
  if (released) {
    const auto current=RuntimeBones::Read(tr);
    for (unsigned bit=1;bit<=4;bit<<=1) {
      if (!(released&bit)) continue;
      const size_t first=bit==1?0:bit==2?3:7;
      const size_t end=bit==1?3:bit==2?7:10;
      bool same=true,opposite=bit==2;
      for (size_t i=first;i<end;++i) {
        same=same && std::abs(current[i]-t.last[i])<1e-5f;
        opposite=opposite && std::abs(current[i]+t.last[i])<1e-5f;
      }
      if (!same && !opposite) continue;
      for (size_t i=first;i<end;++i) out[i]=t.rest[i];
      write|=uint8_t(bit);
    }
  }
  if ((write&3)==3) RuntimeBones::WriteLocalPosRot(tr,out.data(),out.data()+3);
  else if (write&1) RuntimeBones::WriteLocalPosition(tr,out.data());
  else if (write&2) RuntimeBones::WriteRotation(tr,{out[3],out[4],out[5],out[6]});
  if (write&4) RuntimeBones::WriteLocalScale(tr,out.data()+7);
  t.lastMask=mask;
  t.last=value;
}

inline void ApplyPreCloth(int frame) noexcept {
  if (!HasActive()) return;
  for (auto it = instances.begin(); it != instances.end();) {
    auto& inst = it->second;
    void* ren = inst.renderer.Get();
    void* anim = inst.animator.Get();
    if (!RuntimeShapes::Alive(ren) || !RuntimeShapes::Alive(anim)) {
      ReleaseWrites(inst);
      it = instances.erase(it);
      continue;
    }
    if (inst.lastFrame == frame) { ++it; continue; }
    inst.lastFrame = frame;

    try {
      if (!RuntimeShapes::Scalar<bool>(api.active, anim) ||
          !RuntimeShapes::Scalar<bool>(api.initialized, anim)) {
        if (inst.layerChecked) ReleaseWrites(inst);
        inst.layerChecked=false;
        ++it;
        continue;
      }
      EiemClothLayers::LiveAnimatorParams p;
      SampleController(inst,anim,p);
      inst.reportedGap=false;
      std::unordered_map<std::string, EiemClothLayers::TRS10> poses;
      poses.reserve(inst.targets.size());
      // A missing controller input must not overwrite the animation or another driver.
      for (const auto& t : inst.targets)
        if (inst.plan.targets.count(t.path)) poses.emplace(t.path,t.rest);

      std::unordered_map<std::string, EiemClothLayers::TRS10> srcRest, srcLive;
      if (!inst.sources.empty()) {
        srcRest.reserve(inst.sources.size());
        srcLive.reserve(inst.sources.size());
        for (const auto& s : inst.sources) {
          void* st = s.transform.Get();
          if (!RuntimeShapes::Alive(st)) continue;
          srcRest.emplace(s.path, s.rest);
          const auto cur = RuntimeBones::Read(st);
          EiemClothLayers::TRS10 live{};
          std::copy(cur.begin(), cur.end(), live.begin());
          srcLive.emplace(s.path, live);
        }
      }

      if (!srcLive.empty()) {
        std::set<std::string> linked;
        for (const auto& link:inst.doc->inheritLinks) if (srcLive.count(link.source)) linked.insert(link.target);
        for (const auto& t:inst.targets) if (linked.count(t.path)) poses.emplace(t.path,t.rest);
      }
      std::unordered_map<std::string,uint8_t> applied;
      EiemClothLayers::EvaluateFrame(*inst.doc,p,poses,srcRest.empty()?nullptr:&srcRest,
                                     srcLive.empty()?nullptr:&srcLive,&applied);
      for (auto& t:inst.targets) {
        auto mask=applied.find(t.path);
        if (mask!=applied.end()) Commit(t,poses.at(t.path),mask->second);
        else if (t.lastMask) Commit(t,t.rest,0);
      }
    } catch (const std::exception& error) {
      if (!inst.reportedGap) Log("[CLOTH-LAYERS-FRAME-GAP] package=%s reason=%s", inst.package.c_str(), error.what());
      inst.reportedGap=true;
      inst.layerChecked=false;
    }
    ++it;
  }
  hasActiveInstances.store(!instances.empty(), std::memory_order_release);
}

inline void RefreshControls() noexcept {
  for (auto it = instances.begin(); it != instances.end();) {
    void* ren = it->second.renderer.Get();
    if (!RuntimeShapes::Alive(ren) || !RuntimeControls::controlOwners.count(it->second.package) ||
        RuntimeControls::disabledAppearanceMods.count(it->second.package)) {
      ReleaseWrites(it->second);
      it = instances.erase(it);
    } else {
      ++it;
    }
  }
  hasActiveInstances.store(!instances.empty(), std::memory_order_release);
}

} // namespace RuntimeClothLayers
} // namespace Entry

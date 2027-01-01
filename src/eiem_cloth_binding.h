// SPDX-License-Identifier: MIT
#pragma once
#include "eiem_cloth_layers.h"
#include <map>
#include <set>

// Controller metadata is resolved per Animator, never shared across character instances.
// Only the unbound v1 slots use the old parameter ABI.
namespace EiemClothBinding {
using namespace EiemClothLayers;
struct Inputs {
  std::map<std::string,int32_t> floats;
  std::map<std::string,int> layers;
  std::set<std::pair<int,uint32_t>> absentStates;
  std::set<int32_t> ambiguous;
  std::set<int32_t> ids;
  void Declare(const std::string& name, int32_t hash, int type) {
    if (!ids.insert(hash).second) ambiguous.insert(hash);
    if (type == 1 && !name.empty() && hash) floats.emplace(name,hash);
  }
  int32_t Float(const std::string& name) const {
    const auto it=floats.find(name);
    return it==floats.end() || ambiguous.count(it->second) ? 0 : it->second;
  }
  int Layer(const std::string& name) const {
    auto it=layers.find(name);
    return it==layers.end() ? -1 : it->second;
  }
};
struct Route {
  int layer=-1;
  int32_t parent=0,sample=0,weight=0;
};
struct Plan {
  std::vector<Route> routes;
  std::vector<size_t> active;
  std::set<std::string> targets;
  uint32_t legacy=0, missing=0;
  int legacyLoop=-1;
  int32_t disable=0,wind=0;
  struct Read { int32_t id; float LiveAnimatorParams::*value; uint32_t slots; };
  std::vector<Read> reads;
};

inline Plan Resolve(const Document& doc,const Inputs& in) {
  Plan plan;
  plan.disable=in.Float("DisableClothOverride");
  std::set<unsigned> routed,available;
  std::map<unsigned,int> uniqueLayer;
  for (const auto& d:doc.routes) {
    const unsigned key=(unsigned(d.kind)<<8)|d.slot;
    routed.insert(key);
    Route r{in.Layer(d.layer),in.Float(d.parent),in.Float(d.sample),in.Float(d.weight)};
    if (d.kind && in.absentStates.count({r.layer,d.state})) r.layer=-1;
    if (!d.kind && (!r.sample || (!d.parent.empty()&&!r.parent) || (!d.weight.empty()&&!r.weight)))
      r.layer=-1;
    if (r.layer>=0) {
      auto entry=uniqueLayer.emplace(key,r.layer);
      if (!entry.second && entry.first->second!=r.layer) entry.first->second=-1;
    }
    plan.routes.push_back(r);
  }
  for (size_t i=0;i<doc.routes.size();++i) {
    const auto& d=doc.routes[i];
    const unsigned key=(unsigned(d.kind)<<8)|d.slot;
    const auto& r=plan.routes[i];
    if (r.layer>=0 && uniqueLayer.at(key)==r.layer) {
      plan.active.push_back(i);
      available.insert(key);
    }
  }
  for (const auto& s:doc.poseSlots)
    if (s.slotId<=kMaxPoseSlotId && !routed.count(s.slotId)) plan.legacy|=1u<<s.slotId;
  auto read=[&](const char* name,float LiveAnimatorParams::*field,uint32_t slots) {
    if (!(plan.legacy&slots)) return;
    const auto h=in.Float(name);
    if (h) plan.reads.push_back({h,field,slots}); else plan.missing|=slots;
  };
  // v1 dependencies are per slot. Missing right-leg inputs cannot suppress the left side.
  using P=LiveAnimatorParams;
  read("C_ClothCloseOpen",&P::cClothCloseOpen,3);
  read("C_ClothLeanRev",&P::cClothLeanRev,1u<<L2_OpenClose);
  read("C_ClothLean",&P::cClothLean,1u<<L2_LeanOpenClose);
  read("C_ClothTiltFB",&P::cClothTiltFB,(1u<<L7_TiltFB1)|(1u<<L7_TiltFB2));
  read("C_ClothTiltFB_Straight",&P::cClothTiltFBStraight,1u<<L7_TiltFB1);
  read("C_ClothTiltFB_Bevel",&P::cClothTiltFBBevel,1u<<L7_TiltFB2);
  read("C_ClothTiltLR",&P::cClothTiltLR,1u<<L8_TiltRL);
  read("C_ClothIKLegL",&P::cClothIKLegL,1u<<L9_IK_L);
  read("C_ClothIKLegR",&P::cClothIKLegR,1u<<L9_IK_R);
  read("C_ClothIKDirection",&P::cClothIKDirection,(1u<<L9_IK_L)|(1u<<L9_IK_R));
  read("C_HairYaw",&P::cHairYaw,(1u<<L7_HairYawD)|(1u<<L7_HairYawM)|(1u<<L7_HairYawU));
  read("C_HairRoll",&P::cHairRoll,1u<<L8_HairRoll);
  read("C_HairU_Weight",&P::cHairU,1u<<L7_HairYawU);
  read("C_HairM_Weight",&P::cHairM,1u<<L7_HairYawM);
  read("C_HairD_Weight",&P::cHairD,1u<<L7_HairYawD);
  read("C_TailYaw",&P::cTailYaw,(1u<<L7_TailD)|(1u<<L7_TailU));
  read("C_TailU_Weight",&P::cTailU,1u<<L7_TailU);
  read("C_TailD_Weight",&P::cTailD,1u<<L7_TailD);
  plan.missing&=plan.legacy;
  for (const auto& s:doc.poseSlots) {
    const bool legacy=s.slotId<=kMaxPoseSlotId && (plan.legacy&~plan.missing&(1u<<s.slotId));
    if (legacy || available.count(s.slotId))
      for (const auto& t:s.tracks) plan.targets.insert(t.path);
  }
  for (const auto& s:doc.loopSlots) {
    const unsigned key=256u+s.gaitId;
    if (!routed.count(key)) {
      plan.legacyLoop=in.Layer("LoopClothAddLayer");
      if (plan.legacyLoop<0) continue;
      plan.wind=in.Float("fWindStrength");
    } else if (!available.count(key)) continue;
    for (const auto& t:s.tracks) plan.targets.insert(t.path);
  }
  return plan;
}

struct Motion {
  uint32_t full=0;
  int32_t shortHash=0;
  float phase=0.f;
};
struct Layer {
  float weight=0.f,fade=0.f;
  Motion current,next;
};
template<class ReadFloat,class ReadLayer>
inline void Sample(const Document& doc,const Plan& plan,ReadFloat read,ReadLayer get,LiveAnimatorParams& p) {
  p.unavailablePoseMask=plan.missing;
  for (const auto& r:plan.reads) {
    if (!(plan.legacy&~p.unavailablePoseMask&r.slots)) continue;
    const float v=read(r.id);
    if (!std::isfinite(v)) p.unavailablePoseMask|=r.slots;
    else p.*(r.value)=v;
  }
  if (plan.disable) {
    float v=read(plan.disable);
    if (std::isfinite(v)) p.disableClothOverride=v;
  }
  if (plan.wind) {
    float v=read(plan.wind);
    if (std::isfinite(v)) p.windStrength=v;
  }
  p.drivers.assign(doc.routes.size(),DriverValue{});
  for (auto i:plan.active) {
    const auto& r=plan.routes[i];
    const auto& d=doc.routes[i];
    auto& v=p.drivers[i];
    const auto& l=get(r.layer,d.kind!=0);
    if (!std::isfinite(l.weight) || l.weight<=0.f) continue;
    const float w=std::min(l.weight,1.f);
    if (!d.kind) {
      const float u=read(r.sample);
      const float parent=r.parent ? read(r.parent) : 1.f;
      const float weight=r.weight ? read(r.weight) : 1.f;
      if (!std::isfinite(u)||!std::isfinite(parent)||!std::isfinite(weight)) continue;
      v.u=std::clamp(u,0.f,1.f);
      v.weight=w*std::clamp(parent,0.f,1.f)*std::clamp(weight,0.f,1.f);
    } else {
      if (!std::isfinite(l.fade)) continue;
      const auto fade=std::clamp(l.fade,0.f,1.f);
      if (l.current.full==d.state) { v.u=l.current.phase; v.weight=w*(1.f-fade); }
      if (l.next.full==d.state) { v.nextU=l.next.phase; v.nextWeight=w*fade; }
    }
  }
}
} // namespace EiemClothBinding

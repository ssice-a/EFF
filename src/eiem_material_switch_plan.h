#pragma once
#include "eiem_runtime_shape_identity.h"

namespace EiemMaterialSwitch {
using namespace EiemDirectory;

struct Group {
  std::string primary;
  std::string variable;
  std::shared_ptr<EiemExpression> guard;
  std::map<double,std::string> parts;

  const std::string* Select(const EiemVariables& values) const {
    if(guard&&guard->Evaluate(values)==0)return nullptr;
    const auto selected=parts.find(values.at(variable));
    return selected==parts.end()?nullptr:&selected->second;
  }
};

inline bool SameExpression(const EiemExpression* a,const EiemExpression* b) {
  std::vector<std::pair<const EiemExpression*,const EiemExpression*>> pending{{a,b}};
  while(!pending.empty()) {
    const auto [left,right]=pending.back();
    pending.pop_back();
    if(left==right)continue;
    if(!left||!right||left->op!=right->op||left->number!=right->number||
       left->variable!=right->variable)return false;
    pending.emplace_back(left->left.get(),right->left.get());
    pending.emplace_back(left->right.get(),right->right.get());
    pending.emplace_back(left->third.get(),right->third.get());
  }
  return true;
}

// Recognize the author's existing visibility expressions. The shared guards
// stay in evaluation order and may refer to other controls.
inline std::optional<std::pair<Group,double>> ReadChoice(const Part& part) {
  using X=EiemExpression;
  auto choice=part.visible;
  Group group;
  // The exporter writes the selector as the last conjunct.
  if(choice&&choice->op==X::And) {
    group.guard=choice->left;
    choice=choice->right;
  }
  if(!choice||choice->op!=X::Equal||!choice->left||!choice->right)return {};
  auto var=choice->left.get(),value=choice->right.get();
  if(value->op==X::Variable)std::swap(var,value);
  if(var->op!=X::Variable||value->op!=X::Number||!std::isfinite(value->number))return {};
  group.variable=var->variable;
  return std::make_pair(std::move(group),value->number);
}

inline bool SameTarget(const Identity& a,const Identity& b) {
  return a.path==b.path&&a.asset==b.asset;
}
inline bool SameTargets(const std::set<Identity>& a,const std::set<Identity>& b) {
  return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),SameTarget);
}
inline const std::set<Identity>* SourceMaterials(const Part& part,const Identity& target) {
  const auto found=part.materialBindings.find(target);
  return found==part.materialBindings.end()?nullptr:&found->second;
}

// Keep the first non-additive Mesh on the native Renderer. Only alternatives
// to that Part can share its material slot. Other Parts keep their draw order.
inline bool ReplacesSource(const Part& part) {
  return !part.additive&&!part.mesh.empty();
}
inline std::optional<Group> Plan(const Package& package,const Rule& rule,const Identity& target) {
  if(rule.skip||rule.parts.size()<2)return {};
  const auto primary=std::find_if(rule.parts.begin(),rule.parts.end(),[&](const auto& id){
    return ReplacesSource(package.parts.at(id));
  });
  if(primary==rule.parts.end())return {};
  const auto& first=package.parts.at(*primary);
  const auto& mesh=package.meshes.at(first.mesh);
  auto firstOption=ReadChoice(first);
  if(!firstOption||!mesh.shapes.empty())return {};
  auto result=std::move(firstOption->first);
  result.primary=*primary;
  const auto* sourceMaterials=SourceMaterials(first,target);
  for(const auto& [id,effect]:package.effects) {
    if(SameTarget(target,{effect.targetPath,effect.targetAsset}))return {};
    for(const auto& lod:effect.lodTargets)
      if(SameTarget(target,{lod.path,lod.asset}))return {};
  }
  std::set<std::string> attachedParts,trackedParts,trackedMaterials;
  for(const auto& row:package.effects)if(!row.second.part.empty())attachedParts.insert(row.second.part);
  std::set<std::pair<std::string,std::string>> partTracks;
  for(const auto& row:package.materialTracks){
    const auto& track=row.second;
    if(track.part.empty())trackedMaterials.insert(track.material);
    else partTracks.emplace(track.part,track.material);
  }
  if(package.program)for(const auto& binding:package.program->bindings){
    if(!EiemControlProgram::Starts(binding.target,"material."))continue;
    if(!binding.part.empty())trackedParts.insert(binding.part);
    if(!binding.material.empty())trackedMaterials.insert(binding.material);
  }
  for(const auto& id:rule.parts) {
    const auto& part=package.parts.at(id);
    if(!ReplacesSource(part)||part.material.empty()||
       part.materialSlot!=first.materialSlot||part.afterimage!=first.afterimage||
       !part.gameSkeleton.empty()||!part.shapes.empty()||!part.sourceShapes.empty()||
       part.materialScope!=first.materialScope||part.materialScope==MaterialScope::Shadows)continue;
    const auto* allowed=SourceMaterials(part,target);
    if(allowed!=sourceMaterials&&(!allowed||!sourceMaterials||!SameTargets(*allowed,*sourceMaterials)))continue;
    const auto& geometry=package.meshes.at(part.mesh);
    if(geometry.resource!=mesh.resource||geometry.skeleton!=mesh.skeleton||
       !geometry.shapes.empty()||trackedMaterials.count(part.material)||
       trackedParts.count(id)||partTracks.count({id,part.material})||attachedParts.count(id))continue;
    auto option=ReadChoice(part);
    if(!option)continue;
    auto& [choice,value]=*option;
    if(result.variable!=choice.variable||!SameExpression(result.guard.get(),choice.guard.get()))continue;
    if(!result.parts.emplace(value,id).second)return {};
  }
  const auto selected=result.parts.find(firstOption->second);
  if(result.parts.size()<2||selected==result.parts.end()||selected->second!=*primary)return {};
  return result;
}

inline std::string Marker(const std::string& partMarker) {return partMarker+"__EFF_SWITCH";}
inline std::string LazyMarker(const std::string& partMarker) {return partMarker+"__EFF_LAZY";}
inline bool IsLazyMaterialPart(const Package& package,const std::string& partId,const Part& part) {
  if(part.mesh.empty()||part.material.empty()||!part.visible||
     (part.visible->op==EiemExpression::Number&&part.visible->number!=0.0))return false;
  for(const auto& row:package.materialTracks){
    const auto& track=row.second;
    if(track.material==part.material&&(track.part.empty()||track.part==partId))return false;
  }
  if(package.program)for(const auto& binding:package.program->bindings){
    if(!EiemControlProgram::Starts(binding.target,"material."))continue;
    if((!binding.part.empty()&&binding.part==partId)||
       (!binding.material.empty()&&binding.material==part.material))return false;
  }
  return true;
}
struct Assembly {
  std::string primary;
  std::set<std::string> parts;
};
inline Assembly AssemblyFor(const Group& group) {
  Assembly result{group.primary,{}};
  for(const auto& row:group.parts)result.parts.insert(row.second);
  return result;
}
struct Consumer {
  const Assembly* group;
  bool outgoing=false;
  bool Replaces(const std::string& part) const {
    return part!=group->primary&&group->parts.count(part);
  }
};
using Consumers=std::map<int64_t,Consumer>;
inline constexpr std::string_view outgoingSuffix="__EFF_OUTGOING";
inline bool OutgoingMarker(std::string_view marker) {
  return marker.size()>=outgoingSuffix.size()&&marker.substr(marker.size()-outgoingSuffix.size())==outgoingSuffix;
}
inline std::string ScopedMarker(const std::string& marker,uint64_t scope) {
  return scope?marker+"_"+std::to_string(scope):marker;
}
inline uint64_t MarkerScope(const std::string& marker,size_t& baseSize) {
  constexpr std::string_view tag="__EFF_SWITCH_";
  baseSize=marker.size();
  const auto start=marker.rfind(tag);
  if(start==std::string::npos||start+tag.size()==marker.size())return 0;
  uint64_t scope=0;
  for(size_t i=start+tag.size();i<marker.size();++i){
    const auto c=marker[i];
    if(c<'0'||c>'9'||scope>(UINT64_MAX-unsigned(c-'0'))/10)return 0;
    scope=scope*10+unsigned(c-'0');
  }
  if(scope)baseSize=start+tag.size()-1;
  return scope;
}
inline uint64_t LazyMarkerScope(const std::string& marker,size_t& baseSize) {
  constexpr std::string_view tag="__EFF_LAZY";
  baseSize=marker.size();
  const auto start=marker.rfind(tag);
  if(start==std::string::npos)return 0;
  const size_t after=start+tag.size();
  if(after==marker.size()){baseSize=start;return 0;}
  if(marker[after]!='_'||after+1==marker.size())return 0;
  uint64_t scope=0;
  for(size_t i=after+1;i<marker.size();++i){
    const auto c=marker[i];
    if(c<'0'||c>'9'||scope>(UINT64_MAX-unsigned(c-'0'))/10)return 0;
    scope=scope*10+unsigned(c-'0');
  }
  if(scope)baseSize=start;
  return scope;
}
inline bool HasLazyMarker(const std::string& marker,size_t& baseSize,uint64_t& scope) {
  scope=LazyMarkerScope(marker,baseSize);
  if(scope)return true;
  constexpr std::string_view tag="__EFF_LAZY";
  if(marker.size()>=tag.size()&&marker.compare(marker.size()-tag.size(),tag.size(),tag)==0){
    baseSize=marker.size()-tag.size();
    return true;
  }
  return false;
}

inline void CollectDissolveShaders(const Package& package,std::set<std::string>& shaders) {
  if(!package.program)return;
  for(const auto& rule:package.program->dissolves)
    for(const auto& profile:rule.profiles)shaders.insert(profile->shader);
}
inline std::string Topology(const Package& package) {
  std::string result;
  for(const auto& [target,id]:package.targetIndex){
    const auto& rule=package.rules.at(id);
    if(auto group=Plan(package,rule,target)){
      result+=target.path+"\n"+target.asset+"\n"+group->primary+"\n";
      for(const auto& part:AssemblyFor(*group).parts)result+=part+"\n";
    }
  }
  return result;
}
} // namespace EiemMaterialSwitch

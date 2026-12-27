#pragma once
#include "eiem_loading_input_substitution.h"
#include "eiem_runtime_shape_identity.h"
#include "eiem_target_mod_precedence.h"
#include "eiem_character_mods.h"

// Compose declarations BEFORE writing any native input. Shared CABs, Prefabs,
// preload lists and namespaces are consequently built exactly once.
namespace EiemComposedPackage {
using namespace EiemNativeInput;
inline std::string Prefix(const std::string& id) {
  auto hash=Sha(reinterpret_cast<const unsigned char*>(id.data()),id.size());
  return "M"+Hex(hash.data(),hash.size())+"_";
}
inline std::string Name(const std::string& id,const std::string& section) {return Prefix(id)+section;}
// Installed instances remain stable when another copy is added or removed.
// Author Mod IDs identify reusable content; the canonical directory identifies
// one live installation and its controls, animations and native ownership.
inline std::string InstalledInstanceId(const std::string& id,const std::filesystem::path& root){
 auto path=EiemFileIo::LowerInvariantUtf8Path(std::filesystem::weakly_canonical(root));
 auto hash=Sha(reinterpret_cast<const unsigned char*>(path.data()),path.size());return id+"_INSTANCE_"+Hex(hash.data(),hash.size());
}
inline void AssignInstalledIdentity(Package& package){
  package.authorId=DeclaredId(package);package.id=InstalledInstanceId(package.authorId,package.root);
}
inline std::vector<std::string> InstanceIds(const std::vector<Package>& authors) {
  std::map<std::string,size_t> counts;for(const auto& p:authors)++counts[p.id];
  std::vector<std::string> result;result.reserve(authors.size());
  for(const auto& p:authors){auto id=p.id;
    if(counts.at(p.id)>1){auto root=InputPath(std::filesystem::weakly_canonical(p.root).u8string());
      auto hash=Sha(reinterpret_cast<const unsigned char*>(root.data()),root.size());id+="_COPY_"+Hex(hash.data(),hash.size());}
    result.push_back(std::move(id));}
  return result;
}
inline bool IsEffectRoot(const std::filesystem::path& root) {
  for(const auto& section:ParseIni(Read(root/"mod.ini")))
    if(section.id=="Mod")return section.values.count("type")&&section.values.at("type")=="effect";
  return false;
}
inline std::vector<std::filesystem::path> Roots(const std::filesystem::path& directory,bool includeEffects=false,bool allowModJunctions=false,
    const std::function<void(const std::filesystem::path&,const char*)>& onJunctionSkip={}) {
  auto result=EiemModDirectory::Roots(directory,allowModJunctions,onJunctionSkip);
  if(!includeEffects)result.erase(std::remove_if(result.begin(),result.end(),[](const auto& root){return IsEffectRoot(root);}),result.end());
  return result;
}
inline std::string ResourceDigest(const Resource& resource) {
  return ResourceContentHash(resource);
}
inline std::string TextureDigest(const Package& p,const std::string& section,const Texture& t) {
  std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(17);
  out<<t.source.path.size()<<':'<<t.source.path<<t.source.asset.size()<<':'<<t.source.asset
     <<':'<<t.width<<':'<<t.height<<':'<<t.mips<<':'<<t.filter<<':'<<t.wrap<<':'<<t.aniso<<':'<<t.linear<<':'<<t.bias
     <<':'<<ResourceDigest(*p.resources.at(t.resource));
  if(t.source.path.empty()) {
    // Inferred templates must remain in their existing dependency CAB. Equal
    // pixels alone cannot move a texture to another material's template.
    std::set<std::string> origins;
    for(const auto& m:p.materials) for(const auto& slot:m.second.textures) if(slot.second==section)
      origins.insert(m.second.source.path+"\n"+m.second.source.asset+"\n"+slot.first);
    for(const auto& origin:origins) out<<':'<<origin.size()<<':'<<origin;
  }
  auto text=out.str();auto hash=Sha(reinterpret_cast<const unsigned char*>(text.data()),text.size());return Hex(hash.data(),hash.size());
}
inline std::shared_ptr<EiemExpression> Expression(const std::shared_ptr<EiemExpression>& old,const std::string& prefix) {
  std::shared_ptr<EiemExpression> result;
  using Slot=std::pair<const EiemExpression*,std::shared_ptr<EiemExpression>*>;
  std::vector<Slot> pending{{old.get(),&result}};
  while(!pending.empty()) {
    auto slot=pending.back();pending.pop_back();if(!slot.first)continue;
    auto next=EiemExpression::Make();next->op=slot.first->op;next->number=slot.first->number;next->variable=slot.first->variable;
    if(next->op==EiemExpression::Variable)next->variable="$"+prefix+next->variable.substr(1);
    *slot.second=next;pending.push_back({slot.first->third.get(),&next->third});pending.push_back({slot.first->right.get(),&next->right});pending.push_back({slot.first->left.get(),&next->left});
  }
  return result;
}
inline Package Compose(const std::vector<Package>& authors,bool forceSet=false,bool reuseCopies=true,
                       const EiemCharacterMods::Choices& appearance={}) {
  if(authors.size()==1 && !forceSet&&appearance.empty()) return authors.front();
  Package result;result.id="EFF_COMPOSED_1";result.composed=true;
  struct Instance {const Package* package;std::string id;};
  const auto instanceIds=InstanceIds(authors);std::vector<Instance> ordered;std::set<std::string> folders;
  for(size_t i=0;i<authors.size();++i) {const auto& p=authors[i];
    Require(!p.composed&&!p.id.empty(),"invalid/composed Mod author: "+p.id);
    auto folder=InputPath(std::filesystem::weakly_canonical(p.root).u8string());
    Require(folders.insert(folder).second,"duplicate Mod directory: "+folder);
    ordered.push_back({&p,instanceIds[i]});
  }
  std::sort(ordered.begin(),ordered.end(),[](const auto& a,const auto& b){return a.id<b.id;});
  std::vector<EiemTargetModPrecedence::Claim> targetClaims;
  for(const auto& instance:ordered)for(const auto& rule:instance.package->rules)for(const auto& target:rule.second.targets)
    targetClaims.push_back({{target.second.path,target.second.asset},instance.id});
  const auto targetSelection=EiemTargetModPrecedence::Resolve(targetClaims);
  std::map<EiemTargetModPrecedence::Identity,std::map<std::string,std::pair<std::string,Rule>>> targetRules;
  std::string identity="EFF_COMPOSED_AUTHOR_1\n";
  std::map<std::string,std::string> textureAliases;
  std::map<std::pair<Identity,std::string>,std::string> materialCopies;
  std::shared_ptr<EiemControlProgram::Program> composedProgram;
  for(const auto& instance:ordered) {
    const auto& p=*instance.package;const auto& modId=instance.id;const auto prefix=Prefix(modId);
    identity+=modId+":"+p.root.filename().u8string()+":"+PackageDigest(p)+"\n";
    auto resourceName=[&](const std::string& path){auto split=path.find('/');Require(split!=path.npos,"composed resource folder absent");return path.substr(0,split+1)+prefix+path.substr(split+1);};
    for(const auto& r:p.resources) Require(result.resources.emplace(resourceName(r.first),r.second).second,"composed resource collision");
    for(const auto& m:p.meshes) {auto copy=m.second;copy.resource=resourceName(copy.resource);result.meshes.emplace(prefix+m.first,std::move(copy));}
    std::map<std::string,std::string> textures,materials;
    for(const auto& t:p.textures) {
      auto fingerprint=reuseCopies?TextureDigest(p,t.first,t.second):prefix+t.first;auto candidate=prefix+t.first;
      auto alias=textureAliases.emplace(fingerprint,candidate);textures[t.first]=alias.first->second;
      if(alias.second) {auto copy=t.second;copy.resource=resourceName(copy.resource);result.textures.emplace(candidate,std::move(copy));}
    }
    for(const auto& m:p.materials) {
      auto copy=m.second;copy.resource=resourceName(copy.resource);
      std::string fingerprint=reuseCopies?ResourceDigest(*p.resources.at(m.second.resource)):prefix+m.first;
      for(auto& slot:copy.textures) {slot.second=textures.at(slot.second);fingerprint+='\n'+slot.first+":"+slot.second;}
      if(copy.hasTextureOverrides)fingerprint+="\n#texov=1";
      // A source Material is a clone template. Only identical authored
      // copies may share an object; different part bindings stay independent.
      auto candidate=prefix+m.first;auto alias=materialCopies.emplace(std::make_pair(copy.source,fingerprint),candidate);
      materials[m.first]=alias.first->second;
      if(alias.second) result.materials.emplace(candidate,std::move(copy));
    }
    auto prefixVar=[&](const std::string& name){
      return (!name.empty()&&name.front()=='$')?("$"+prefix+name.substr(1)):(prefix+name);
    };
    for(const auto& row:p.materialTracks) {
      auto copy=row.second;
      if(auto mapped=materials.find(copy.material);mapped!=materials.end()) copy.material=mapped->second;
      if(!copy.part.empty()) copy.part=prefix+copy.part;
      if(!copy.sampleVariable.empty()) copy.sampleVariable=prefixVar(copy.sampleVariable);
      if(!copy.dependencies.empty()) {
        std::set<std::string> deps;
        for(const auto& dep:copy.dependencies) deps.insert(prefixVar(dep));
        copy.dependencies=std::move(deps);
      }
      Require(result.materialTracks.emplace(prefixVar(row.first),std::move(copy)).second,
              "composed material track collision");
    }
    if(p.program&&!p.program->bindings.empty()) {
      for(const auto& binding:p.program->bindings) {
        if(binding.target.rfind("material.",0)!=0) continue;
        if(!composedProgram) composedProgram=std::make_shared<EiemControlProgram::Program>();
        auto copy=binding;
        if(!copy.id.empty()) copy.id=prefix+copy.id;
        if(!copy.part.empty()) copy.part=prefix+copy.part;
        if(!copy.material.empty()) {
          if(auto mapped=materials.find(copy.material);mapped!=materials.end()) copy.material=mapped->second;
        }
        if(!copy.variable.empty()) copy.variable=prefixVar(copy.variable);
        composedProgram->bindings.push_back(std::move(copy));
      }
    }
    for(const auto& part:p.parts) {
      auto copy=part.second;if(!copy.mesh.empty())copy.mesh=prefix+copy.mesh;
      if(!copy.material.empty())copy.material=materials.at(copy.material);
      copy.visible=Expression(copy.visible,prefix);
      for(auto& shape:copy.shapes) shape.second="$"+prefix+shape.second.substr(1);
      result.parts.emplace(prefix+part.first,std::move(copy));result.partOwners.emplace(prefix+part.first,std::make_pair(modId,part.first));
    }
    for(const auto& row:p.effects) {
      auto copy=row.second;
      copy.id=prefix+copy.id;
      if(!copy.part.empty()) copy.part=prefix+copy.part;
      if(!copy.variable.empty()) copy.variable=prefixVar(copy.variable);
      Require(result.effects.emplace(prefix+row.first,std::move(copy)).second,
              "composed effect attachment collision");
    }
    for(const auto& rule:p.rules) {
      auto copy=rule.second;for(auto& part:copy.parts) part=prefix+part;
      for(const auto& target:copy.targets) {
        const EiemTargetModPrecedence::Identity key{target.second.path,target.second.asset};
        targetRules[key].emplace(modId,std::make_pair(prefix+rule.first,copy));
      }
      result.rules.emplace(prefix+rule.first,std::move(copy));
    }
    for(const auto& v:p.defaults) result.defaults.emplace("$"+prefix+v.first.substr(1),v.second);
    for(const auto& v:p.persistent) result.persistent.insert("$"+prefix+v.substr(1));
    for(const auto& c:p.controls) result.controls.emplace("$"+prefix+c.first.substr(1),c.second);
    for(auto binding:p.bindings) {binding.id=prefix+binding.id;binding.variable="$"+prefix+binding.variable.substr(1);result.bindings.push_back(std::move(binding));}
  }
  for(const auto& row:targetSelection.claimants){
    const auto& key=row.first;const auto& claims=targetRules.at(key);
    const Identity target{key.first,key.second};
    const auto choice=appearance.empty()?appearance.end():appearance.find(EiemCharacterMods::AppearanceTarget(target.path));
    if(choice==appearance.end()&&row.second.size()==1){const auto& claim=claims.at(row.second.front());result.targetIndex.emplace(target,claim.first);continue;}
    Rule combined;
    if(choice==appearance.end()){
      for(auto i=row.second.rbegin();i!=row.second.rend();++i){
        const auto& rule=claims.at(*i).second;
        if(!EiemCharacterMods::ReplacesAppearance(result,rule))continue;
        combined.skip=rule.skip;
        break;
      }
    }
    else if(auto base=claims.find(choice->second);base!=claims.end())combined.skip=base->second.second.skip;
    if(!combined.skip||choice!=appearance.end())for(const auto& mod:row.second){
      const auto& rule=claims.at(mod).second;if(rule.skip)continue;
      for(const auto& part:rule.parts)
        if(choice==appearance.end()||choice->second==mod||result.parts.at(part).additive)combined.parts.push_back(part);
    }
    if(!combined.skip&&combined.parts.empty())continue;
    auto label=key.first+"\n"+key.second;auto digest=Sha(reinterpret_cast<const unsigned char*>(label.data()),label.size());auto ruleId="EFF_TARGET_"+Hex(digest.data(),digest.size());
    combined.targets.emplace(0,Identity{key.first,key.second});Require(result.rules.emplace(ruleId,std::move(combined)).second,"composed overlapping target rule id collision");
    result.targetIndex.emplace(Identity{key.first,key.second},std::move(ruleId));
  }
  if(composedProgram) result.program=std::move(composedProgram);
  result.iniHash=Sha(reinterpret_cast<const unsigned char*>(identity.data()),identity.size());return result;
}
inline std::vector<Package> LoadSet(const std::filesystem::path& directory,bool allowModJunctions=false) {
  std::vector<Package> result;for(const auto& root:Roots(directory,false,allowModJunctions)) result.push_back(Load(root));
  return result;
}
inline bool Matches(const std::filesystem::path& directory,const std::vector<Package>& authors,bool allowModJunctions=false) {
  auto roots=Roots(directory,false,allowModJunctions);if(roots.size()!=authors.size()) return false;
  std::set<std::string> expected;
  for(const auto& p:authors) expected.insert(InputPath(std::filesystem::weakly_canonical(p.root).u8string()));
  for(const auto& r:roots) if(!expected.count(InputPath(r.u8string()))) return false;
  return expected.size()==authors.size();
}
} // namespace EiemComposedPackage

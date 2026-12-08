#pragma once
#include "eiem_resource_directory.h"
#include "eiem_control_program.h"
#include <string_view>

namespace EiemCharacterMods {
using namespace EiemDirectory;
using Choices = std::map<std::string,std::string>;
inline constexpr char GlobalRules[]="@functions";

// These keys are for Ins and its preferences. Native matching still uses the
// complete logical path and asset, including cases with no known character.
inline std::string Character(std::string_view path) {
  constexpr std::string_view actor="/entity/actor/";
  const auto valid=[](std::string_view code){
    return !code.empty()&&std::all_of(code.begin(),code.end(),[](char c){
      return (c>='a'&&c<='z')||(c>='0'&&c<='9');
    });
  };
  if(auto start=path.find(actor);start!=path.npos){
    auto family=path.find('/',start+actor.size());
    if(family!=path.npos){
      auto end=path.find('/',family+1);
      auto code=path.substr(family+1,end==path.npos?end:end-family-1);
      if(end!=path.npos&&valid(code)&&code.compare(0,3,"wpn")!=0)return std::string(code);
    }
  }
  const auto start=path.rfind("/chr_");
  if(start==path.npos||path.substr(start+1).find('/')!=path.npos)return {};
  const auto parent=path.substr(0,start);
  const auto endsWith=[&](std::string_view suffix){
    return parent.size()>=suffix.size()&&parent.substr(parent.size()-suffix.size())==suffix;
  };
  if(path.substr(path.size()>=7?path.size()-7:0)!=".prefab"||
      (!endsWith("/actors/postmodels/characters")&&!endsWith("/actors/postmodels/npc")&&
      !endsWith("/prefabs/uimodels")))return {};
  const auto digits=start+5,end=path.find('_',digits);
  if(end==path.npos||end==digits||!std::all_of(path.begin()+digits,path.begin()+end,
      [](char c){return c>='0'&&c<='9';}))return {};
  auto code=path.substr(end+1);
  code=code.substr(0,code.find_first_of("_/."));
  return valid(code)?std::string(code):std::string();
}

inline bool ReplacesAppearance(const Package& package,const Rule& rule) {
  return rule.skip||std::any_of(rule.parts.begin(),rule.parts.end(),[&](const auto& part){
    return !package.parts.at(part).additive;
  });
}

inline bool AllowsBase(const Choices& choices,const Identity& target,const std::string& mod) {
  if(choices.empty())return true;
  auto entry=choices.find(Character(target.path));
  return entry==choices.end()||entry->second==mod;
}

inline bool HasAdditive(const Package& package,const Rule& rule) {
  return !rule.skip&&std::any_of(rule.parts.begin(),rule.parts.end(),[&](const auto& part){
    return package.parts.at(part).additive;
  });
}

inline bool AllowsTarget(const Choices& choices,const Identity& target,const Package& package,const Rule& rule) {
  return AllowsBase(choices,target,package.id)||HasAdditive(package,rule);
}

struct Member {size_t package;bool appearance=false,additive=false;};
struct Group {std::string id;std::vector<Member> members;};
using Groups = std::map<std::string,Group>;

inline Groups Build(const std::vector<Package>& packages) {
  Groups groups;
  for(size_t i=0;i<packages.size();++i){
    const auto& p=packages[i];
    std::map<std::string,Member> memberships;
    auto member=[&](const std::string& path)->Member& {
      return memberships.try_emplace(Character(path),Member{i}).first->second;
    };
    for(const auto& [identity,ruleId]:p.targetIndex){
      auto& entry=member(identity.path);
      // Some older control snapshots only carry the logical target index.
      auto rule=p.rules.find(ruleId);
      if(rule==p.rules.end())continue;
      entry.appearance|=ReplacesAppearance(p,rule->second);
      entry.additive|=HasAdditive(p,rule->second);
    }
    for(const auto& [id,effect]:p.effects){
      if(!effect.targetPath.empty())member(effect.targetPath).additive=true;
      if(!effect.targetPrefab.empty()&&(!Character(effect.targetPrefab).empty()||effect.targetPath.empty()))
        member(effect.targetPrefab).additive=true;
      for(const auto& lod:effect.lodTargets)member(lod.path).additive=true;
    }
    if(p.program&&(!p.program->dissolves.empty()||!p.program->surfaces.empty()||!p.program->globalCloths.empty()||
        std::any_of(p.program->faceRules.begin(),p.program->faceRules.end(),[](const auto& rule){return rule.global;})))
      memberships.emplace(GlobalRules,Member{i});
    if(memberships.empty())memberships.emplace("",Member{i});
    for(const auto& [id,entry]:memberships)groups.try_emplace(id,Group{id}).first->second.members.push_back(entry);
  }
  return groups;
}

// Missing means legacy composition. An empty value requests original Meshes.
// Keep an unavailable installed choice in preferences, but use legacy
// composition while the chosen package has no applicable replacement.
inline bool Available(const Groups& groups,const std::vector<Package>& packages,
    const std::string& character,const std::string& mod) {
  auto group=groups.find(character);
  return !character.empty()&&group!=groups.end()&&
    std::any_of(group->second.members.begin(),group->second.members.end(),[&](const Member& member){
      return member.appearance&&(mod.empty()||packages.at(member.package).id==mod);
    });
}

inline Choices Available(const Groups& groups,const std::vector<Package>& packages,const Choices& choices) {
  Choices available;
  for(const auto& [character,mod]:choices)
    if(Available(groups,packages,character,mod))available.emplace(character,mod);
  return available;
}

inline Choices ReadChoices(const std::filesystem::path& path) {
  std::ifstream input(path,std::ios::binary);
  if(!input)return {};
  std::string line;
  Require(bool(std::getline(input,line))&&Trim(line)=="[Appearance]","invalid appearance settings section");
  Choices choices;
  while(std::getline(input,line)){
    line=Trim(line);
    if(line.empty())continue;
    auto separator=line.find('=');
    Require(separator!=line.npos,"invalid appearance setting");
    auto character=line.substr(0,separator),mod=line.substr(separator+1);
    Require(Identifier(character)&&(mod.empty()||Identifier(mod))&&choices.emplace(character,mod).second,
      "invalid or duplicate appearance setting");
  }
  Require(!input.bad(),"appearance settings read failed");
  return choices;
}

inline std::string ChoiceText(const Choices& choices) {
  std::string text="[Appearance]\n";
  for(const auto& [character,mod]:choices)text+=character+'='+mod+'\n';
  return text;
}
}

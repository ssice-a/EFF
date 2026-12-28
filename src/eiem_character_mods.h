#pragma once
#include "eiem_resource_directory.h"
#include "eiem_control_program.h"
#include "eiem_string_util.h"
#include <string_view>

namespace EiemCharacterMods {
using namespace EiemDirectory;
using Choices = std::map<std::string,std::string>;
inline constexpr char GlobalRules[]="@functions";
inline constexpr char Actions[]="@actions";
inline constexpr char Effects[]="@effects";
inline constexpr char UiMods[]="@ui";
inline bool IsSpecialGroup(std::string_view id) noexcept {
  return id.empty()||id.front()=='@';
}
inline bool IsWeaponId(std::string_view id) noexcept {
  return id.size()>4&&id.compare(0,4,"wpn_")==0;
}
inline bool IsNpcId(std::string_view id) noexcept {
  return id.size()>4&&id.compare(0,4,"npc_")==0;
}
enum class Category { Characters, Weapons, Actions, Effects, Functions, Other };
inline Category CategoryOf(std::string_view id) noexcept {
  if(id==Actions)return Category::Actions;
  if(id==Effects)return Category::Effects;
  if(id==GlobalRules)return Category::Functions;
  if(IsWeaponId(id))return Category::Weapons;
  if(id.empty()||id==UiMods||id.front()=='@'||IsNpcId(id))return Category::Other;
  return Category::Characters;
}
inline bool IsCharacterOrNpcGroup(std::string_view id) noexcept {
  return CategoryOf(id)==Category::Characters || IsNpcId(id);
}
inline const char* CategoryLabel(Category cat,bool english) noexcept {
  switch(cat){
    case Category::Characters:return english?"Characters":u8"角色";
    case Category::Weapons:return english?"Weapons":u8"武器";
    case Category::Actions:return english?"Actions":u8"动作";
    case Category::Effects:return english?"Effects":u8"特效";
    case Category::Functions:return english?"Global":u8"全局";
    case Category::Other:return english?"Other":u8"其它";
  }
  return english?"Other":u8"其它";
}
inline std::string LowerAscii(std::string_view text) {
  return EiemStringUtil::LowerAscii(text);
}
inline std::string ShortCharacterCode(std::string_view id) {
  return EiemStringUtil::ShortCharacterCode(id);
}
// Main-thread CharacterTable snapshot, independent of Stage/Prefab discovery.
// IDs can be available before I18n. Retry only while requested, with backoff;
// once complete, a scene change is the next opportunity to refresh names.
struct OperatorNameCatalog {
  std::set<std::string> stems;
  uint64_t scene = ~uint64_t(0), retryAt = 0;
  unsigned attempts = 0;
  bool ready = false;

  template<class ReadTable>
  bool Refresh(uint64_t revision, uint64_t now, std::map<std::string,std::string>& labels, ReadTable read) {
    if (revision != scene) {
      scene = revision;
      ready = false;
      attempts = 0;
      retryAt = 0;
    }
    if (ready || now < retryAt) return false;
    if (attempts < 3) ++attempts;
    retryAt = now + (attempts == 1 ? 1000 : attempts == 2 ? 5000 : 30000);
    std::set<std::string> keys;
    std::map<std::string,std::string> names;
    read(keys, names);

    std::set<std::string> next;
    std::map<std::string,std::string> aliases;
    for (const auto& raw : keys) {
      auto id = LowerAscii(raw);
      if (id.rfind("chr_", 0) != 0 || !next.insert(id).second) continue;
      const auto code = ShortCharacterCode(id);
      if (code == id || CategoryOf(code) != Category::Characters || code.rfind("chr_", 0) == 0) continue;
      // A short code is usable only when it denotes a unique game ID.
      if (!aliases.emplace(code, id).second) aliases[code].clear();
    }
    if (next.empty()) return false;
    stems.swap(next);
    bool changed = false;
    auto publish = [&](const std::string& key, const std::string& name) {
      auto it = labels.find(key);
      if (it != labels.end() && it->second == name) return;
      labels.insert_or_assign(key, name);
      changed = true;
    };
    size_t localized = 0;
    for (const auto& id : stems) {
      auto it = names.find(id);
      if (it == names.end() || it->second.empty() || it->second == id) continue;
      publish(id, it->second);
      ++localized;
      const auto code = ShortCharacterCode(id);
      auto alias = aliases.find(code);
      if (alias != aliases.end() && alias->second == id) publish(code, it->second);
    }
    for (const auto& [code, id] : aliases)
      if (id.empty() && labels.erase(code)) changed = true;
    ready = localized == stems.size();
    return changed;
  }
};

// Last-resort offline labels only. New operators and translations come from
// the game's CharacterTable; adding a row here is not required for updates.
struct OperatorNameEntry { const char* code; const char* zh; const char* en; };
inline constexpr OperatorNameEntry kKnownOperators[]={
  {"endminf", u8"管理员（女）", "Endministrator (F)"},
  {"endminm", u8"管理员（男）", "Endministrator (M)"},
  {"endmin",  u8"管理员",      "Endministrator"},
  {"pelica",  u8"佩丽卡",      "Perlica"},
  {"chen",    u8"陈千语",      "Chen Qianyu"},
  {"wolfgd",  u8"狼卫",        "Wulfgard"},
  {"ikut",    u8"弧光",        "Arclight"},
  {"azrila",  u8"余烬",        "Ember"},
  {"seraph",  u8"赛希",        "Xaihi"},
  {"avywen",  u8"艾维文娜",    "Avywenna"},
  {"aglina",  u8"洁尔佩塔",    "Gilberta"},
  {"aurora",  u8"昼雪",        "Snowshine"},
  {"lifeng",  u8"黎风",        "Lifeng"},
  {"laevat",  u8"莱万汀",      "Laevatain"},
  {"yvonne",  u8"伊冯",        "Yvonne"},
  {"dapan",   u8"大潘",        "Da Pan"},
  {"karin",   u8"秋栗",        "Akekuri"},
  {"meurs",   u8"卡契尔",      "Catcher"},
  {"whiten",  u8"埃特拉",      "Estella"},
  {"bounda",  u8"萤石",        "Fluorite"},
  {"antal",   u8"安塔尔",      "Antal"},
  {"deepfin", u8"阿列什",      "Alesh"},
  {"ardelia", u8"艾尔黛拉",    "Ardelia"},
  {"lastrite",u8"别礼",        "Last Rite"},
  {"tangtang",u8"汤汤",        "Tangtang"},
  {"wulfa",   u8"洛茜",        "Rossi"},
  {"pograni", u8"骏卫",        "Pogranichnik"},
  {"zhuangfy",u8"庄方宜",      "Zhuang Fangyi"},
  {"mifu",    u8"弭弗",        "Mi Fu"},
  {"lizhiyan",u8"诀",          "Arcane"},
  {"camille", u8"卡缪",        "Camille"},
  {"typhoea", u8"提弗洛斯",    "Typhoeus"},
  {"liino",   u8"梨诺",        "Liino"},
  {"jsspsi",  u8"祀",          "Si"},
  {"minghe",  u8"明河",        "Argent Flow"},
  {"purrche", u8"噗切娜",      "Purrchena"},
  {"mimino",  u8"米米诺",      "Mimino"},
  {"sweetpie",u8"小刻",        "Kay"},
};
inline const char* KnownOperatorName(std::string_view id,bool english) noexcept {
  const auto code=ShortCharacterCode(id);
  for(const auto& row:kKnownOperators){
    if(code==row.code)return english?row.en:row.zh;
  }
  return nullptr;
}
inline const char* WeaponTypeLabel(std::string_view wpnId,bool english) noexcept {
  if(!IsWeaponId(wpnId))return nullptr;
  const auto rest=wpnId.substr(4);
  const auto sep=rest.find('_');
  if(sep==std::string_view::npos||sep==0)return nullptr;
  const auto kind=LowerAscii(rest.substr(0,sep));
  if(kind=="sword")return english?"Sword":u8"单手剑";
  if(kind=="claym")return english?"Greatsword":u8"双手剑";
  if(kind=="lance")return english?"Polearm":u8"长柄武器";
  if(kind=="pistol")return english?"Handcannon":u8"手铳";
  if(kind=="funnel")return english?"Arts Unit":u8"施术单元";
  return nullptr;
}
inline std::string TargetDisplayLabel(const std::string& id,bool english,
    const std::map<std::string,std::string>* liveNames=nullptr) {
  if(id==Actions)return english?"Actions":u8"动作";
  if(id==Effects)return english?"Effects":u8"特效";
  if(id==GlobalRules)return english?"Global Rules":u8"全局规则";
  if(id==UiMods)return english?"UI":u8"UI 界面";
  if(id.empty())return english?"World & Other Mods":u8"场景与其它 Mod";
  auto findLive=[&](const std::string& key)->std::string {
    if(!liveNames)return {};
    if(auto it=liveNames->find(key);it!=liveNames->end()&&!it->second.empty())return it->second;
    const auto low=LowerAscii(key);
    if(auto it=liveNames->find(low);it!=liveNames->end()&&!it->second.empty())return it->second;
    return {};
  };
  if(IsWeaponId(id)){
    const auto* typeLbl=WeaponTypeLabel(id,english);
    const auto live=findLive(id);
    if(!live.empty())return typeLbl?(std::string(typeLbl)+" · "+live+" ("+id+")"):(live+" ("+id+")");
    return typeLbl?(std::string(typeLbl)+" · "+id):id;
  }
  if(IsNpcId(id)){
    if(auto live=findLive(id);!live.empty())return live+" ("+id+")";
    if(id.size()>3&&id[id.size()-3]=='_'&&
       std::isdigit(static_cast<unsigned char>(id[id.size()-2]))&&
       std::isdigit(static_cast<unsigned char>(id[id.size()-1]))){
      if(auto live=findLive(id.substr(0,id.size()-3));!live.empty())return live+" ("+id+")";
    }
    return "NPC · "+id;
  }
  const auto shortCode=ShortCharacterCode(id);
  // Keep explicit M/F gender distinction for Endministrator (live table calls both "管理员").
  if(shortCode=="endminf"||shortCode=="endminm"){
    if(const char* known=KnownOperatorName(id,english))return std::string(known)+" ("+id+")";
  }
  // Prefer live game-table localized names over static fallback so updates/renames/languages need zero maintenance.
  if(auto live=findLive(id);!live.empty())return live+" ("+id+")";
  if(shortCode!=id){
    if(auto live=findLive(shortCode);!live.empty())return live+" ("+id+")";
  }
  if(const char* known=KnownOperatorName(id,english))return std::string(known)+" ("+id+")";
  return id;
}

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
  constexpr std::string_view majorNpc="/entity/npc/major/";
  if(auto start=path.find(majorNpc);start!=path.npos){
    auto family=path.find('/',start+majorNpc.size());
    if(family!=path.npos){
      auto end=path.find('/',family+1);
      auto code=path.substr(family+1,end==path.npos?end:end-family-1);
      if(end!=path.npos&&valid(code))return "npc_major_"+std::string(code);
    }
  }
  const auto endsWith=[](std::string_view text,std::string_view suffix){
    return text.size()>=suffix.size()&&text.substr(text.size()-suffix.size())==suffix;
  };
  if(!endsWith(path,".prefab"))return {};
  const auto slash=path.rfind('/');
  if(slash==path.npos)return {};
  const auto parent=path.substr(0,slash);
  const bool isCharDir=endsWith(parent,"/actors/postmodels/characters")||endsWith(parent,"/prefabs/uimodels");
  const bool isNpcDir=endsWith(parent,"/actors/postmodels/npc");
  if(!isCharDir&&!isNpcDir)return {};
  const auto file=path.substr(slash+1);
  if(file.compare(0,4,"chr_")==0){
    const auto digits=size_t(4),end=file.find('_',digits);
    if(end==file.npos||end==digits||!std::all_of(file.begin()+digits,file.begin()+end,
        [](char c){return c>='0'&&c<='9';}))return {};
    auto code=file.substr(end+1);
    code=code.substr(0,code.find_first_of("_/."));
    return valid(code)?std::string(code):std::string();
  }
  if(isNpcDir&&file.compare(0,4,"npc_")==0){
    // Support both npc_chr_0003_endminf_postmodel.prefab and npc_0012_foo_postmodel.prefab / npc_foo_postmodel.prefab.
    auto rest=file.substr(4);
    if(rest.compare(0,4,"chr_")==0){
      const auto digits=size_t(4),end=rest.find('_',digits);
      if(end!=rest.npos&&end>digits&&std::all_of(rest.begin()+digits,rest.begin()+end,
          [](char c){return c>='0'&&c<='9';})){
        auto code=rest.substr(end+1);
        code=code.substr(0,code.find_first_of("_/."));
        if(valid(code))return std::string(code);
      }
    }
    auto stem=file.substr(0,file.size()-7); // strip ".prefab"
    for(const std::string_view sfx:{"_postmodel","_uimodel","_model"}){
      if(endsWith(stem,sfx)){stem.remove_suffix(sfx.size());break;}
    }
    std::string out;
    out.reserve(stem.size());
    for(char c:stem){
      if((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_')out.push_back(c);
    }
    return out.size()>4?out:std::string();
  }
  return {};
}

// Extract canonical weapon identity (e.g. wpn_sword_0022, wpn_claym_0008_ink) from asset paths.
// Kept strictly separate from Character() so character-only weather/cloth/stage systems never match weapons.
inline std::string Weapon(std::string_view path) {
  size_t pos=0;
  while(pos<path.size()){
    while(pos<path.size()&&(path[pos]=='/'||path[pos]=='\\'))++pos;
    if(pos>=path.size())break;
    size_t endSeg=pos;
    while(endSeg<path.size()&&path[endSeg]!='/'&&path[endSeg]!='\\')++endSeg;
    const auto seg=path.substr(pos,endSeg-pos);
    pos=endSeg;
    if(seg.size()<7)continue;
    auto low=LowerAscii(seg);
    if(low.compare(0,4,"wpn_")!=0)continue;
    const auto sep=low.find('_',4);
    if(sep==low.npos||sep==4||sep>20)continue;
    if(!std::all_of(low.begin()+4,low.begin()+sep,[](char c){return c>='a'&&c<='z';}))continue;
    size_t digitsEnd=sep+1;
    while(digitsEnd<low.size()&&low[digitsEnd]>='0'&&low[digitsEnd]<='9')++digitsEnd;
    if(digitsEnd==sep+1||digitsEnd-(sep+1)>8)continue;
    size_t idEnd=digitsEnd;
    if(idEnd+4<=low.size()&&low.compare(idEnd,4,"_ink")==0&&
       (idEnd+4==low.size()||low[idEnd+4]=='_'||low[idEnd+4]=='.'))
      idEnd+=4;
    if(idEnd==low.size()||low[idEnd]=='_'||low[idEnd]=='.')
      return low.substr(0,idEnd);
  }
  return {};
}

inline std::string AppearanceTarget(std::string_view path) {
  if(auto c=Character(path);!c.empty())return c;
  return Weapon(path);
}

// Extract canonical body-type folder directly from Endfield logical asset paths
// (zero hardcoded character lists):
//   .../entity/actor/<body_type>/<code?>/...
//   .../entity/npc/major/<body_type>/<code?>/...
//   .../entity/npc/pedestrain|pedestrian/<body_type>/...
//   .../npc/animation/humanoid/<body_type>/...
//   .../skeletalmorphcfg/<body_type>/...
inline std::string BodyType(std::string_view rawPath) {
  if(rawPath.empty())return {};
  std::string path=LowerAscii(rawPath);
  std::replace(path.begin(),path.end(),'\\','/');
  auto extractAfter=[&](std::string_view marker)->std::string {
    const auto pos=path.find(marker);
    if(pos==std::string::npos)return {};
    const auto start=pos+marker.size();
    const auto end=path.find_first_of("/.",start);
    const auto seg=path.substr(start,end==std::string::npos?end:end-start);
    if(seg.size()<2||seg.size()>24)return {};
    if(!std::all_of(seg.begin(),seg.end(),[](char c){return c>='a'&&c<='z';}))return {};
    if(seg=="common"||seg=="models"||seg=="materials"||seg=="textures"||seg=="prefabs")return {};
    return seg;
  };
  for(std::string_view marker:{
      std::string_view("/entity/actor/"),
      std::string_view("/entity/npc/major/"),
      std::string_view("/entity/npc/pedestrain/"),
      std::string_view("/entity/npc/pedestrian/"),
      std::string_view("/npc/animation/humanoid/"),
      std::string_view("/skeletalmorphcfg/")}){
    if(auto bt=extractAfter(marker);!bt.empty())return bt;
  }
  if(path.find("/npc/animation/generic/")!=std::string::npos)return "generic";
  return {};
}

inline bool IsUiPath(std::string_view path) {
  const auto low=LowerAscii(path);
  return low.find("/ui/")!=low.npos||low.find("/uiprefab")!=low.npos||
         low.find("/uiatlas/")!=low.npos||low.find("/uisprite")!=low.npos;
}

inline bool IsStandaloneEffect(const Package& p) noexcept {
  return !p.effects.empty()&&p.rules.empty()&&p.parts.empty();
}

inline bool ReplacesAppearance(const Package& package,const Rule& rule) {
  return rule.skip||std::any_of(rule.parts.begin(),rule.parts.end(),[&](const auto& part){
    return !package.parts.at(part).additive;
  });
}

inline bool AllowsBase(const Choices& choices,const Identity& target,const std::string& mod) {
  if(choices.empty())return true;
  auto entry=choices.find(AppearanceTarget(target.path));
  return entry==choices.end()||entry->second==mod;
}

inline bool HasAdditive(const Package& package,const Rule& rule) {
  return !rule.skip&&std::any_of(rule.parts.begin(),rule.parts.end(),[&](const auto& part){
    return package.parts.at(part).additive;
  });
}

inline bool ModDisabledByAppearance(const Choices& choices,const Package& package) {
  if(choices.empty())return false;
  bool hasAppearanceTarget=false;
  for(const auto& [identity,ruleId]:package.targetIndex){
    auto ruleIt=package.rules.find(ruleId);
    if(ruleIt==package.rules.end()||!ReplacesAppearance(package,ruleIt->second))continue;
    const auto target=AppearanceTarget(identity.path);
    if(target.empty())continue;
    hasAppearanceTarget=true;
    auto ch=choices.find(target);
    if(ch==choices.end()||ch->second==package.id)return false;
  }
  return hasAppearanceTarget;
}

inline bool AllowsTarget(const Choices& choices,const Identity& target,const Package& package,const Rule& rule) {
  if(AllowsBase(choices,target,package.id))return true;
  if(!HasAdditive(package,rule))return false;
  return !ModDisabledByAppearance(choices,package);
}

struct Member {size_t package;bool appearance=false,additive=false;};
struct Group {std::string id;std::vector<Member> members;};
using Groups = std::map<std::string,Group>;

inline Groups Build(const std::vector<Package>& packages) {
  Groups groups;
  for(size_t i=0;i<packages.size();++i){
    const auto& p=packages[i];
    std::map<std::string,Member> memberships;
    auto targetGroup=[](const std::string& path)->std::string {
      if(auto target=AppearanceTarget(path);!target.empty())return target;
      if(IsUiPath(path))return UiMods;
      return {};
    };
    auto member=[&](const std::string& path)->Member& {
      return memberships.try_emplace(targetGroup(path),Member{i}).first->second;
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
      bool matchedTarget=false;
      if(!effect.targetPath.empty()){
        const auto g=targetGroup(effect.targetPath);
        if(!g.empty()){memberships.try_emplace(g,Member{i}).first->second.additive=true;matchedTarget=true;}
      }
      if(!effect.targetPrefab.empty()){
        const auto g=targetGroup(effect.targetPrefab);
        if(!g.empty()){memberships.try_emplace(g,Member{i}).first->second.additive=true;matchedTarget=true;}
      }
      for(const auto& lod:effect.lodTargets){
        const auto g=targetGroup(lod.path);
        if(!g.empty()){memberships.try_emplace(g,Member{i}).first->second.additive=true;matchedTarget=true;}
      }
      (void)matchedTarget;
    }
    if(!p.effects.empty()){
      auto& fxEntry=memberships.try_emplace(Effects,Member{i}).first->second;
      fxEntry.additive=true;
    }
    const bool hasGlobalStageTemplates=p.program&&(
        std::any_of(p.program->rigProfiles.begin(),p.program->rigProfiles.end(),[](const auto& r){return r.global;})||
        std::any_of(p.program->stages.begin(),p.program->stages.end(),[](const auto& kv){return kv.second.global;})||
        std::any_of(p.program->actorSlots.begin(),p.program->actorSlots.end(),[](const auto& kv){return kv.second.global;})||
        std::any_of(p.program->actorPrefabs.begin(),p.program->actorPrefabs.end(),[](const auto& kv){return kv.second.global;})||
        std::any_of(p.program->actorPools.begin(),p.program->actorPools.end(),[](const auto& ap){return ap.global;})||
        std::any_of(p.program->anchors.begin(),p.program->anchors.end(),[](const auto& kv){return kv.second.global;}));
    const bool hasLocalStages=p.program&&(
        std::any_of(p.program->stages.begin(),p.program->stages.end(),[](const auto& kv){return !kv.second.global;})||
        !p.program->externalStages.empty());
    if(p.program&&(!p.program->dissolves.empty()||!p.program->surfaces.empty()||!p.program->globalCloths.empty()||
        !p.program->globalBonePoses.empty()||hasGlobalStageTemplates||p.program->hasActionsHostUi||
        std::any_of(p.program->rendererRules.begin(),p.program->rendererRules.end(),[](const auto& rule){return rule.global;})||
        std::any_of(p.program->faceRules.begin(),p.program->faceRules.end(),[](const auto& rule){return rule.global;})))
      memberships.emplace(GlobalRules,Member{i});
    if(p.program&&(hasLocalStages||
        (memberships.empty()&&(!p.program->timelines.empty()||!p.shapeAnimations.empty()))))
      memberships.emplace(Actions,Member{i});
    if(memberships.empty()&&!p.shapeAnimations.empty())
      memberships.emplace(Actions,Member{i});
    if(memberships.empty())memberships.emplace("",Member{i});
    for(const auto& [id,entry]:memberships)groups.try_emplace(id,Group{id}).first->second.members.push_back(entry);
  }
  return groups;
}

inline std::string DefaultGroup(const Groups& groups) {
  if(groups.empty())return {};
  constexpr Category order[]={
    Category::Characters, Category::Weapons, Category::Actions,
    Category::Effects, Category::Functions, Category::Other
  };
  for(Category want:order){
    for(const auto& [id,group]:groups){
      if(CategoryOf(id)==want)return id;
    }
  }
  return groups.begin()->first;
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
  for(const auto& [character,mod]:choices) {
    if(Available(groups,packages,character,mod)) {
      available.emplace(character,mod);
      continue;
    }
    // Fallback when game install or Mod folder was moved: if saved choice was
    // "<authorId>_INSTANCE_<oldHash>" and exactly one appearance Mod in this
    // group matches <authorId>, seamlessly resolve to its current instance ID.
    if(!character.empty() && !mod.empty()) {
      auto group=groups.find(character);
      if(group!=groups.end()) {
        const auto pos=mod.find("_INSTANCE_");
        const auto authorKey=pos!=std::string::npos?mod.substr(0,pos):mod;
        const std::string* uniqueId=nullptr;
        size_t matches=0;
        for(const auto& member:group->second.members) {
          if(!member.appearance)continue;
          const auto& pkg=packages.at(member.package);
          if(DeclaredId(pkg)==authorKey) {
            uniqueId=&pkg.id;
            ++matches;
          }
        }
        if(matches==1 && uniqueId) available.emplace(character,*uniqueId);
      }
    }
  }
  return available;
}

inline Choices ReadChoices(const std::filesystem::path& path) {
  std::ifstream input(path,std::ios::binary);
  if(!input)return {};
  std::string line;
  bool firstLine=true,seenHeader=false;
  while(std::getline(input,line)){
    if(firstLine){
      firstLine=false;
      if(line.size()>=3&&uint8_t(line[0])==0xEF&&uint8_t(line[1])==0xBB&&uint8_t(line[2])==0xBF)
        line.erase(0,3);
    }
    line=Trim(line);
    if(line.empty()||line[0]==';'||line[0]=='#')continue;
    Require(line=="[Appearance]","invalid appearance settings section");
    seenHeader=true;break;
  }
  Require(seenHeader,"invalid appearance settings section");
  Choices choices;
  while(std::getline(input,line)){
    line=Trim(line);
    if(line.empty()||line[0]==';'||line[0]=='#')continue;
    auto separator=line.find('=');
    Require(separator!=line.npos,"invalid appearance setting");
    auto character=Trim(line.substr(0,separator)),mod=Trim(line.substr(separator+1));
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

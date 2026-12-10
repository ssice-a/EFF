#pragma once
#include "eiem_resource_directory.h"
#include "eiem_control_program.h"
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
  std::string out(text.size(),'\0');
  for(size_t i=0;i<text.size();++i){
    const unsigned char c=static_cast<unsigned char>(text[i]);
    out[i]=(c>='A'&&c<='Z')?char(c-'A'+'a'):char(c);
  }
  return out;
}
inline std::string ShortCharacterCode(std::string_view id) {
  auto low=LowerAscii(id);
  if(low.size()>5&&low.compare(0,4,"chr_")==0){
    const auto sep=low.find('_',4);
    if(sep!=low.npos&&sep>4&&std::all_of(low.begin()+4,low.begin()+sep,[](char c){return c>='0'&&c<='9';})){
      auto code=low.substr(sep+1);
      if(!code.empty())return code;
    }
  }
  return low;
}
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
  {"lizhiyan",u8"讵",          "Arcane"},
  {"camille", u8"卡缪",        "Camille"},
  {"typhoea", u8"提弗洛斯",    "Typhoeus"},
  {"liino",   u8"梨诺",        "Liino"},
  {"jsspsi",  u8"祀",          "Si"},
  {"minghe",  u8"明河",        "Argent Flow"},
  {"purrche", u8"噗切娜",      "Purrchena"},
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
    const auto live=findLive(id);
    return !live.empty()?(live+" ("+id+")"):("NPC · "+id);
  }
  if(const char* known=KnownOperatorName(id,english))return std::string(known)+" ("+id+")";
  const auto shortCode=ShortCharacterCode(id);
  if(auto live=findLive(id);!live.empty())return live+" ("+id+")";
  if(shortCode!=id){
    if(auto live=findLive(shortCode);!live.empty())return live+" ("+id+")";
  }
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
        std::any_of(p.program->actorPrefabs.begin(),p.program->actorPrefabs.end(),[](const auto& kv){return kv.second.global;}));
    const bool hasLocalStages=p.program&&(
        std::any_of(p.program->stages.begin(),p.program->stages.end(),[](const auto& kv){return !kv.second.global;})||
        !p.program->externalStages.empty());
    if(p.program&&(!p.program->dissolves.empty()||!p.program->surfaces.empty()||!p.program->globalCloths.empty()||
        !p.program->globalBonePoses.empty()||hasGlobalStageTemplates||p.program->hasActionsHostUi||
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

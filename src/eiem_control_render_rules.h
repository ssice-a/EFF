#pragma once
#include "eiem_expression.h"
#include "eiem_file_io.h"
#include "eiem_renderer_query.h"
#include <array>
#include <cfloat>
#include <map>
#include <optional>
#include <set>

namespace EiemControlRenderRules {
enum class EventSource : unsigned { Keyboard, PanelShortcut, Panel, Animation, ExternalShortcut, External, Count };
constexpr unsigned SourceBit(EventSource source){return 1u<<static_cast<unsigned>(source);}
constexpr unsigned AllSources=SourceBit(EventSource::Count)-1;
constexpr unsigned ShortcutSources=SourceBit(EventSource::Keyboard)|SourceBit(EventSource::PanelShortcut)|
                                   SourceBit(EventSource::ExternalShortcut);
struct Dissolve {
  struct Cutoff {
    std::string position, direction;
    std::array<float,3> axis{};
    float padding=0;
    bool reverse=false;
    bool worldSpace=false;
  };
  float seconds=.25f, visible=0, hidden=1;
  std::string shader, keyword, progress, mask, texture;
  std::map<std::string,float> floats;
  std::map<std::string,std::array<float,4>> colors;
  std::optional<Cutoff> cutoff;
  float Value(float visibility)const {return float(double(hidden)+(double(visible)-hidden)*visibility);}
};
using DissolveProfiles=std::vector<std::shared_ptr<const Dissolve>>;
struct DissolveRule {
  DissolveProfiles profiles;
  std::shared_ptr<EiemExpression> enabled;
  int priority=0;
  unsigned sources=SourceBit(EventSource::Keyboard);
  std::string id;
};
struct CharacterSurface {
  enum Channel { Wetness, Snow } channel=Wetness;
  std::shared_ptr<EiemExpression> enabled,value;
  int priority=0;
  std::string id;
};
struct SurfaceValues {
  std::optional<float> wetness,snow;
};
struct RendererRule {
  enum class ActionKind {
    PerDrawWetness,
    PerDrawSnow,
    PerDrawRain,
    PerDrawWetLocal,
    MaterialFloat,
    MaterialColorComp,
    MaterialVectorComp,
    MaterialKeyword,
    MaterialShader,
    Visible,
  };
  struct Action {
    ActionKind kind = ActionKind::PerDrawWetness;
    std::string property;    // shader property or keyword symbol for Material* actions
    std::string stringValue; // literal string target for MaterialShader action
    unsigned component = 0;  // 0..3 for color/vector component writes
    std::shared_ptr<const EiemRendererQuery::Expr> valueExpr;

    bool IsPerDraw() const noexcept {
      return kind == ActionKind::PerDrawWetness || kind == ActionKind::PerDrawSnow ||
             kind == ActionKind::PerDrawRain || kind == ActionKind::PerDrawWetLocal;
    }
    bool IsMaterialWrite() const noexcept {
      return kind == ActionKind::MaterialFloat || kind == ActionKind::MaterialColorComp ||
             kind == ActionKind::MaterialVectorComp || kind == ActionKind::MaterialKeyword ||
             kind == ActionKind::MaterialShader;
    }
  };
  std::string id;
  std::string partId;      // non-empty for mod-local PartX / PartX.material_slots[0]
  std::string materialId;  // non-empty for mod-local MaterialX / PartX.material_slots[0]
  std::string property;    // primary action property (mirrored from actions[0])
  std::string stringValue; // primary action literal string (mirrored from actions[0])
  ActionKind action = ActionKind::PerDrawWetness;
  unsigned component = 0;  // primary action component (0..3)
  std::vector<Action> actions; // 1..64 batched actions evaluated under shared where=/when=
  bool global = true;
  bool legacyCharacterDefault = false;  // target=game.character.renderers without explicit where=
  int priority = 0;
  std::shared_ptr<const EiemRendererQuery::Expr> whereExpr;
  std::shared_ptr<const EiemRendererQuery::Expr> whenExpr;
  std::shared_ptr<const EiemRendererQuery::Expr> valueExpr;

  void SyncPrimaryFromActions() {
    if (!actions.empty()) {
      action = actions.front().kind;
      property = actions.front().property;
      stringValue = actions.front().stringValue;
      component = actions.front().component;
      valueExpr = actions.front().valueExpr;
    }
  }
  void EnsureActions() {
    if (actions.empty()) {
      actions.push_back({action, property, stringValue, component, valueExpr});
    }
  }
  bool UsesDynamic() const noexcept {
    if ((whereExpr && whereExpr->usesDynamic) || (whenExpr && whenExpr->usesDynamic) ||
        (valueExpr && valueExpr->usesDynamic)) return true;
    for (const auto& a : actions) if (a.valueExpr && a.valueExpr->usesDynamic) return true;
    return false;
  }
  bool UsesGameState() const noexcept {
    if ((whereExpr && whereExpr->usesGameState) || (whenExpr && whenExpr->usesGameState) ||
        (valueExpr && valueExpr->usesGameState)) return true;
    for (const auto& a : actions) if (a.valueExpr && a.valueExpr->usesGameState) return true;
    return false;
  }
  bool UsesPointer() const noexcept {
    if ((whereExpr && whereExpr->usesPointer) || (whenExpr && whenExpr->usesPointer) ||
        (valueExpr && valueExpr->usesPointer)) return true;
    for (const auto& a : actions) if (a.valueExpr && a.valueExpr->usesPointer) return true;
    return false;
  }
  bool UsesMouse() const noexcept {
    if ((whereExpr && whereExpr->usesMouse) || (whenExpr && whenExpr->usesMouse) ||
        (valueExpr && valueExpr->usesMouse)) return true;
    for (const auto& a : actions) if (a.valueExpr && a.valueExpr->usesMouse) return true;
    return false;
  }
  bool UsesMouseWheel() const noexcept {
    if ((whereExpr && whereExpr->usesMouseWheel) || (whenExpr && whenExpr->usesMouseWheel) ||
        (valueExpr && valueExpr->usesMouseWheel)) return true;
    for (const auto& a : actions) if (a.valueExpr && a.valueExpr->usesMouseWheel) return true;
    return false;
  }
  bool UsesMouseOverUi() const noexcept {
    if ((whereExpr && whereExpr->usesMouseOverUi) || (whenExpr && whenExpr->usesMouseOverUi) ||
        (valueExpr && valueExpr->usesMouseOverUi)) return true;
    for (const auto& a : actions) if (a.valueExpr && a.valueExpr->usesMouseOverUi) return true;
    return false;
  }
  bool UsesInteract() const noexcept {
    if ((whereExpr && whereExpr->usesInteract) || (whenExpr && whenExpr->usesInteract) ||
        (valueExpr && valueExpr->usesInteract)) return true;
    for (const auto& a : actions) if (a.valueExpr && a.valueExpr->usesInteract) return true;
    return false;
  }
  bool HasVisibleAction() const noexcept {
    if (action == ActionKind::Visible) return true;
    for (const auto& a : actions) if (a.kind == ActionKind::Visible) return true;
    return false;
  }
  bool IsPerDraw() const noexcept {
    return action == ActionKind::PerDrawWetness || action == ActionKind::PerDrawSnow ||
           action == ActionKind::PerDrawRain || action == ActionKind::PerDrawWetLocal;
  }
  bool IsMaterialWrite() const noexcept {
    return action == ActionKind::MaterialFloat || action == ActionKind::MaterialColorComp ||
           action == ActionKind::MaterialVectorComp || action == ActionKind::MaterialKeyword ||
           action == ActionKind::MaterialShader;
  }
};
inline bool IsSection(const std::string& id) {
  return id.rfind("Dissolve",0)==0||id.rfind("CharacterSurface",0)==0;
}
inline bool IsRuleSection(const std::string& id) {
  return id.rfind("Rule",0)==0||id.rfind("Transition",0)==0||id.rfind("ClothProfile",0)==0||
         id.rfind("Bone",0)==0||id.rfind("Timeline",0)==0||
         id.rfind("RigProfile",0)==0||id.rfind("Variant",0)==0||
         id.rfind("Stage",0)==0||id.rfind("ActorSlot",0)==0||
         id.rfind("ActorPrefab",0)==0||id.rfind("ActorPool",0)==0||
         id.rfind("Contact",0)==0||id.rfind("Anchor",0)==0||
         id.rfind("Collider",0)==0||id.rfind("ChainDriver",0)==0||
         id.rfind("Interact",0)==0||id.rfind("Spring",0)==0;
}
inline int Priority(const std::string& input) {
  double number=0;
  if(!EiemNumber(input,&number)||number!=std::trunc(number)||number < -1000||number > 1000)
    throw std::runtime_error("priority requires an integer from -1000 to 1000");
  return int(number);
}
inline std::vector<std::string> List(const std::string& text) {
  std::vector<std::string> items;
  const bool multiline = text.find('\n') != text.npos || text.find('\r') != text.npos;
  if (!multiline) {
    size_t start=0;
    do {
      const auto end=text.find(',',start);
      auto item=text.substr(start,end==text.npos?end:end-start);
      const auto first=item.find_first_not_of(" \t");
      if(first==item.npos)throw std::runtime_error("empty list element");
      items.push_back(item.substr(first,item.find_last_not_of(" \t")-first+1));
      if(end==text.npos)break;
      start=end+1;
    }while(true);
    return items;
  }
  size_t start=0;
  while(start<text.size()) {
    const auto end=text.find_first_of(",\r\n",start);
    auto item=text.substr(start,end==text.npos?end:end-start);
    const auto first=item.find_first_not_of(" \t\r\n");
    if(first!=item.npos) {
      items.push_back(item.substr(first,item.find_last_not_of(" \t\r\n")-first+1));
    }
    if(end==text.npos)break;
    start=end+1;
  }
  if(items.empty())throw std::runtime_error("empty list element");
  return items;
}
inline float Float(const std::string& text) {
  double result=0;
  if(!EiemNumber(text,&result)||std::abs(result)>FLT_MAX)throw std::runtime_error("expected finite Shader float");
  return float(result);
}
template<size_t Size> std::array<float,Size> Vector(const std::string& text) {
  const auto values=List(text);
  if(values.size()!=Size)throw std::runtime_error("incorrect vector component count");
  std::array<float,Size> result{};
  for(size_t i=0;i<Size;++i)result[i]=Float(values[i]);
  return result;
}
inline DissolveRule ReadDissolve(const std::map<std::string,std::string>& fields) {
  const auto get=[&](const char* key,const char* fallback) {
    const auto found=fields.find(key);
    return found==fields.end()?std::string(fallback):found->second;
  };
  const auto check=[](bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
  };
  const auto flag=[&](const std::string& text) {
    check(text=="true"||text=="false"||text=="0"||text=="1","expected true or false");
    return text=="true"||text=="1";
  };
  const auto symbol=[&](std::string name) {
    check(!name.empty()&&name.size()<=256&&name.find_first_not_of(
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_")==name.npos,"invalid Shader symbol");
    return name;
  };
  DissolveRule rule;
  rule.priority=Priority(get("priority","0"));
  const auto trigger=get("trigger","keyboard");
  check(trigger=="keyboard"||trigger=="shortcut","dissolve trigger must be keyboard or shortcut");
  if(trigger=="shortcut")rule.sources=ShortcutSources;
  Dissolve profile;
  profile.seconds=Float(fields.at("seconds"));
  check(profile.seconds>=.05f&&profile.seconds<=2.f,"dissolve seconds must be 0.05 to 2");
  profile.keyword=symbol(fields.at("keyword"));
  profile.progress=symbol(fields.at("progress"));
  profile.visible=Float(get("visible","0"));
  profile.hidden=Float(get("hidden","1"));
  profile.mask=get("mask","");
  profile.texture=get("texture","");
  check(profile.texture.empty()||(profile.texture.size()<=512&&EiemRelativeFilePath(profile.texture)&&
    profile.texture.rfind("assets/",0)==0&&!profile.mask.empty()),"dissolve texture requires a logical assets/ path and mask");
  std::set<std::string> properties{profile.progress};
  const auto property=[&](const std::string& name){
    auto value=symbol(name);
    check(properties.insert(value).second,"duplicate dissolve property");
    return value;
  };
  if(!profile.mask.empty())property(profile.mask);
  if(fields.count("cutoff.position")||fields.count("cutoff.direction")||fields.count("cutoff.axis")||
     fields.count("cutoff.space")||fields.count("cutoff.padding")||fields.count("cutoff.reverse")){
    auto& cutoff=profile.cutoff.emplace();
    cutoff.position=property(fields.at("cutoff.position"));
    cutoff.direction=property(fields.at("cutoff.direction"));
    cutoff.axis=Vector<3>(fields.at("cutoff.axis"));
    double squared=0;
    for(const auto component:cutoff.axis)squared+=double(component)*component;
    check(squared>0,"cutoff axis must be nonzero");
    const auto length=std::sqrt(squared);
    for(auto& component:cutoff.axis)component=float(component/length);
    const auto space=get("cutoff.space","local");
    check(space=="world"||space=="local","cutoff space must be local or world");
    cutoff.worldSpace=space=="world";
    cutoff.padding=Float(get("cutoff.padding","0"));
    check(cutoff.padding>=0&&cutoff.padding<=1,"cutoff padding must be 0 to 1");
    cutoff.reverse=flag(get("cutoff.reverse","false"));
  }
  check(profile.cutoff||profile.visible!=profile.hidden,"dissolve endpoints must differ without a cutoff");
  const std::set<std::string> keys{"enabled","priority","trigger","shaders","seconds","keyword","progress","visible","hidden",
    "mask","texture","cutoff.position","cutoff.direction","cutoff.axis","cutoff.space","cutoff.padding","cutoff.reverse"};
  for(const auto& [key,value]:fields){
    if(key.rfind("float.",0)==0)
      profile.floats.emplace(property(key.substr(6)),Float(value));
    else if(key.rfind("color.",0)==0)
      profile.colors.emplace(property(key.substr(6)),Vector<4>(value));
    else if(!keys.count(key))throw std::runtime_error("unknown dissolve field: "+key);
  }
  check(profile.floats.size()<=16&&profile.colors.size()<=4,"too many dissolve Shader properties");
  std::set<std::string> shaders;
  const bool enabled=flag(get("enabled","true"));
  for(const auto& shader:List(fields.at("shaders"))){
    check(shader.size()<=256&&shaders.size()<16&&shaders.insert(shader).second,"invalid or duplicate dissolve Shader");
    if(!enabled)continue;
    profile.shader=shader;
    rule.profiles.push_back(std::make_shared<const Dissolve>(profile));
  }
  return rule;
}
} // namespace EiemControlRenderRules

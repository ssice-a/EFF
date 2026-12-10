#pragma once
#include "eiem_author_bone_animation.h"
#include "eiem_expression.h"
#include "eiem_control_render_rules.h"
#include "eiem_keys.h"
#include "eiem_rig_profile.h"
#include "eiem_contact_ik.h"
#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <cstdint>

// Shared by the DLL and author tools. No Unity, window, filesystem, or input
// sampling is performed here. INI remains the only persisted program.
namespace EiemControlProgram {
using EiemControlRenderRules::EventSource;
using EiemControlRenderRules::SourceBit;
using EiemControlRenderRules::AllSources;
using Expr=std::shared_ptr<EiemExpression>;
inline void Check(bool ok,const std::string& error){if(!ok)throw std::runtime_error(error);}
inline void Check(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
inline std::string Trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");return a==s.npos?std::string{}:s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);}
inline bool Starts(const std::string& s,const char* prefix){return s.rfind(prefix,0)==0;}
inline bool StartsWord(const std::string& s,const char* keyword){
  const auto n=std::char_traits<char>::length(keyword);
  return s.size()>n&&s.compare(0,n,keyword)==0&&(s[n]==' '||s[n]=='\t');
}
inline bool ReservedLocal(const std::string& name){
  static const std::set<std::string> reserved{
    "true","false","if","else","elseif","endif","let","call","play","pause","stop","min","max","clamp","lerp"
  };
  return reserved.count(name)!=0;
}
inline bool IsTrackPlane(const std::string& command){
  return StartsWord(command,"track")&&Trim(command.substr(5))=="plane";
}
inline bool IsSolveSkirtCapsule(const std::string& command){
  return StartsWord(command,"solve")&&Trim(command.substr(5))=="skirt_capsule";
}
inline std::set<std::string> Dependencies(const Expr& e){
  std::set<std::string> result;
  if(e)e->VisitNodes([&](const EiemExpression& node){
    if(node.op==EiemExpression::Variable&&node.localSlot==size_t(-1))result.insert(node.variable);
  });
  return result;
}
inline Expr Expression(const std::string& text,const EiemVariables& declared,const std::string& where,
                       bool functions=false){
  std::string error;
  auto e=EiemExpressionParser(text,error,&declared,functions).Parse();
  Check(bool(e),where+": "+error);
  const bool valid=e->Validate(declared,error);
  Check(valid,where+": "+error);
  return e;
}
inline constexpr unsigned ScriptVersion=3;
inline constexpr double MaxShapeWeight=(std::numeric_limits<float>::max)()/100.0;
template<class Settings> unsigned ReadScriptVersion(const Settings& mod){
  const auto field=mod.find("script_version");
  if(field==mod.end())return 0;
  Check(field->second=="1"||field->second=="2"||field->second==std::to_string(ScriptVersion),
        "[Mod] unsupported script_version: "+field->second);
  const auto controls=mod.find("controls");
  Check(controls!=mod.end()&&controls->second=="ini","[Mod] script_version requires controls=ini");
  return field->second=="1"?1:field->second=="2"?2:ScriptVersion;
}
enum class Type { Float, Integer, Boolean };
struct Instruction {
  enum Op { Assign, Call, Play, Pause, Stop, If, Jump, Let } op=Assign;
  std::string target,where;
  Expr expression;
  size_t jump=0;
};
struct Block {
  std::vector<Instruction> code;
  size_t locals=0;

  template<class Read,class Write> void Run(size_t inputCount,const Read& read,const Write& write)const{
    double inlineLocals[8];
    auto scratch=inlineLocals;
    if(locals>std::size(inlineLocals)){
      thread_local std::vector<double> large;
      large.resize(locals);
      scratch=large.data();
    }
    const auto input=[&](size_t slot){return slot<inputCount?read(slot):scratch[slot-inputCount];};
    for(size_t pc=0;pc<code.size();){
      const auto& step=code[pc++];
      if(step.op==Instruction::Jump){pc=step.jump;continue;}
      const auto value=step.expression->EvaluateIndexed(input);
      if(step.op==Instruction::Assign)write(step.jump,value);
      else if(step.op==Instruction::Let)scratch[step.jump]=value;
      else if(!value)pc=step.jump;
    }
  }
};
struct Formula {
  Expr expression;
  std::shared_ptr<Block> block;
  std::vector<std::string> inputs;

  Formula()=default;
  Formula(Expr value):expression(std::move(value)){}
  explicit operator bool()const{return expression||block;}
  std::set<std::string> Dependencies()const{
    return {inputs.begin(),inputs.end()};
  }
  void IndexExpression(){
    const auto names=EiemControlProgram::Dependencies(expression);
    inputs.assign(names.begin(),names.end());
    expression->CompileSlots([&](const EiemExpression& node){
      return size_t(std::lower_bound(inputs.begin(),inputs.end(),node.variable)-inputs.begin());
    });
  }
  template<class Read> double EvaluateIndexed(const Read& read)const{
    if(expression)return expression->EvaluateIndexed(read);
    double result=0;
    block->Run(inputs.size(),read,[&](size_t,double value){result=value;});
    return result;
  }
  double Evaluate(const EiemVariables& values)const{
    if(expression&&!expression->Indexed())return expression->Evaluate(values);
    return EvaluateIndexed([&](size_t slot){return values.at(inputs[slot]);});
  }
};
struct Parameter {
  std::string id,variable,label,description,group,uiType;
  Type type=Type::Float;
  double initial=0,minimum=-(std::numeric_limits<double>::max)(),maximum=(std::numeric_limits<double>::max)(),softMin=0,softMax=1;
  bool exposed=false,persistent=false,retain=true;
  Formula computed;
  void Validate(double value)const{
    if(!std::isfinite(value)||value<minimum||value>maximum)
      throw std::runtime_error("parameter outside domain: "+variable);
    if(type!=Type::Float&&value!=std::trunc(value))
      throw std::runtime_error("parameter requires integral value: "+variable);
    if(type==Type::Boolean&&value!=0&&value!=1)
      throw std::runtime_error("parameter requires boolean value: "+variable);
  }
};
struct Action {std::string id,label;bool exposed=false;std::vector<Instruction> code;size_t index=0,locals=0;};
struct Event {std::string id,action,trigger="press";EiemKeyChord key;};
struct ParameterEvent {std::string action;unsigned sources=AllSources;};
struct Binding {
  std::string id,target,part,material,property,channel,variable;
  Formula value;
  unsigned component=0;
  std::string source;
  bool sampled=false;
};
struct Ui {
  std::string id,type,parent,label,variable,action,description;
  int order=0;
  bool expanded=false;
  Expr visible,enabled;
  std::vector<std::string> options;
  std::string timeline,slot,stage,scope;
  bool showProfile=true,showSpeed=true,showCamera=true,showAudio=true,showMix=true,showFollow=true;
};
struct ClothAngleLimit {
  float degrees,stiffness;
  bool operator==(const ClothAngleLimit& other) const {
    return degrees==other.degrees&&stiffness==other.stiffness;
  }
};
struct ClothInertia {
  std::optional<float> world,local,worldSmoothing;
  bool HasOverrides() const {return world||local||worldSmoothing;}
  bool DropsOverride(const ClothInertia& next) const {
    return (world&&!next.world)||(local&&!next.local)||(worldSmoothing&&!next.worldSmoothing);
  }
  bool operator==(const ClothInertia& other) const {
    return world==other.world&&local==other.local&&worldSmoothing==other.worldSmoothing;
  }
};
struct ClothProfile {
  float gravity=0,damping=.15f,animationPoseRatio=1;
  std::optional<float> angleRestoration;
  std::optional<ClothAngleLimit> angleLimit;
  ClothInertia inertia;
  std::optional<float> maxDistance;
  bool operator==(const ClothProfile& other) const {
    return gravity==other.gravity&&damping==other.damping&&animationPoseRatio==other.animationPoseRatio&&
           angleRestoration==other.angleRestoration&&angleLimit==other.angleLimit&&inertia==other.inertia&&
           maxDistance==other.maxDistance;
  }
};
struct ClothProfileInputs {
  Expr gravity,damping,animationPoseRatio,angleRestoration;
  Expr angleLimit,angleLimitStiffness;
  Expr worldInertia,localInertia,worldInertiaSmoothing,previewWorldInertia;
  Expr maxDistance,previewMaxDistance;
  bool HasPreviewOverrides() const {return previewWorldInertia||previewMaxDistance;}
  ClothProfile Evaluate(const EiemVariables& values,bool preview=false) const {
    const auto read=[&](const Expr& expr,double maximum,const char* field){
      const auto value=expr->Evaluate(values);
      Check(std::isfinite(value)&&value>=0&&value<=maximum,
            std::string("ClothProfile field outside supported range: ")+field);
      return float(value);
    };
    ClothProfile result{read(gravity,10,"gravity"),read(damping,1,"damping"),
                        read(animationPoseRatio,1,"animation_pose_ratio")};
    if(angleRestoration)result.angleRestoration=read(angleRestoration,1,"angle_restoration");
    if(angleLimit)result.angleLimit=ClothAngleLimit{read(angleLimit,180,"angle_limit"),
                                                  read(angleLimitStiffness,1,"angle_limit_stiffness")};
    if(preview&&previewWorldInertia)result.inertia.world=read(previewWorldInertia,1,"preview_world_inertia");
    else if(worldInertia)result.inertia.world=read(worldInertia,1,"world_inertia");
    if(localInertia)result.inertia.local=read(localInertia,1,"local_inertia");
    if(worldInertiaSmoothing)result.inertia.worldSmoothing=read(worldInertiaSmoothing,1,"world_inertia_smoothing");
    if(preview&&previewMaxDistance)result.maxDistance=read(previewMaxDistance,5,"preview_max_distance");
    else if(maxDistance)result.maxDistance=read(maxDistance,5,"max_distance");
    return result;
  }
};
struct GlobalCloth {
  ClothProfileInputs settings;
  Expr enabled,blend;
  std::vector<std::string> paths;
  int priority;
  std::string id;
};
struct FaceRule {
  enum class Kind { Control, Expression } kind=Kind::Control;
  enum class Mode { Override, Replace, Additive } mode=Mode::Override;
  bool global=false;
  std::string id,control,expression;
  std::vector<std::string> characters;
  Expr enabled;
  Formula value;
  int priority=0;
  static std::string NormalizeCharacter(std::string value) {
    std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return char(std::tolower(c));});
    return value;
  }
  static std::string ShortCharacter(const std::string& value) {
    if(value.size()>9&&value.rfind("chr_",0)==0&&value[8]=='_'&&
       std::all_of(value.begin()+4,value.begin()+8,[](unsigned char c){return std::isdigit(c)!=0;}))
      return value.substr(9);
    return value;
  }
  bool MatchesCharacter(const std::string& character) const {
    if(characters.empty())return true;
    if(character.empty())return false;
    const auto normalized=NormalizeCharacter(character);
    const auto shortName=ShortCharacter(normalized);
    for(const auto& pattern:characters){
      if(pattern==normalized||pattern==shortName||ShortCharacter(pattern)==shortName)return true;
    }
    return false;
  }
};
inline constexpr std::array<const char*,7> BoneInputs{
  "source.angle","source.position.x","source.position.y","source.position.z",
  "source.scale.x","source.scale.y","source.scale.z"};
inline constexpr std::array<const char*,7> BoneOutputs{
  "target.rotation_offset","target.position_offset.x","target.position_offset.y","target.position_offset.z",
  "target.scale_multiplier.x","target.scale_multiplier.y","target.scale_multiplier.z"};
struct BonePoseRule {
  using Values=std::array<double,BoneOutputs.size()>;
  using Limits=std::pair<double,double>;
  inline static constexpr Values Rest{0,0,0,0,1,1,1};
  std::string id,skeleton,source,target;
  EiemAuthorBoneAnimation::Axis sourceAxis,targetAxis;
  std::array<Limits,3> limits{};
  unsigned reads=0,writes=0;
  bool conditionUsesSource=false;
  std::optional<EiemAuthorBoneAnimation::PlaneTrack> planeTrack;
  Expr influence;
  bool ReadsRotation() const {return planeTrack.has_value()||(reads&1);}
  bool ReadsPosition() const {return planeTrack.has_value()||(reads&0x0e);}
  size_t InputCount() const {
    size_t count=0;
    for(size_t i=0;i<BoneInputs.size();++i)if(reads&(1u<<i))++count;
    return count;
  }
  Expr condition;
  Block block;
  std::vector<std::string> parameters;

  Values Evaluate(const std::vector<double>& inputs) const {
    auto values=Rest;
    if (!condition->EvaluateSlots(inputs)) return values;
    block.Run(inputs.size(),[&](size_t slot){return inputs[slot];},[&](size_t output,double value){
      const auto [minimum,maximum]=limits[output==0?0:output<4?1:2];
      values[output]=std::clamp(value,minimum,maximum);
    });
    return values;
  }
  double Offset(const std::vector<double>& inputs) const {return Evaluate(inputs)[0];}
};
inline constexpr std::array<const char*,12> GlobalBoneInputs{
  "source.angle","source.position.x","source.position.y","source.position.z",
  "source.scale.x","source.scale.y","source.scale.z",
  "source2.angle","runtime.stage_active","runtime.custom_animation","target.authored_physics",
  "runtime.story_active"};
struct GlobalBonePoseRule {
  using Values=BonePoseRule::Values;
  using Limits=BonePoseRule::Limits;
  inline static constexpr Values Rest=BonePoseRule::Rest;
  struct SkirtCapsuleConfig {
    std::string pelvisPattern="bip001_pelvis";
    std::string thighLPattern="bip001_l_thigh";
    std::string thighRPattern="bip001_r_thigh";
    std::string calfLPattern="bip001_l_calf";
    std::string calfRPattern="bip001_r_calf";
    std::string footLPattern="bip001_l_foot";
    std::string footRPattern="bip001_r_foot";
    bool chainRootsOnly=true;
    int chainDepth=1;
    Expr thighRadius,kneeRadius,calfRadius,pelvisRadius,margin;
    Expr frontLift,backLift,sideLift,followRatio,leadIn,clearanceShift,ringCoupling,includeCalf,maxAngle,smoothing;
    Expr nativeCollider,nativeColliderScale,nativeColliderMode,nativeColliderFriction;
  };
  std::string id;
  int priority=0;
  std::string sourcePattern,source2Pattern;
  std::vector<std::string> targetPatterns;
  std::vector<std::string> excludeTargetPatterns;
  std::vector<std::string> characters;
  EiemAuthorBoneAnimation::Axis sourceAxis{0.f,0.f,1.f};
  EiemAuthorBoneAnimation::Axis source2Axis{0.f,0.f,1.f};
  EiemAuthorBoneAnimation::Axis targetAxis{0.f,0.f,1.f};
  std::array<Limits,3> limits{};
  unsigned reads=0,writes=0;
  bool conditionUsesSource=false;
  std::optional<EiemAuthorBoneAnimation::PlaneTrack> planeTrack;
  std::optional<SkirtCapsuleConfig> skirtCapsule;
  Expr influence;
  Expr condition;
  Block block;
  std::vector<std::string> parameters;

  bool ReadsRotation() const {return planeTrack.has_value()||(reads&1);}
  bool ReadsPosition() const {return planeTrack.has_value()||(reads&0x0e);}
  bool ReadsScale() const {return (reads&0x70)!=0;}
  bool ReadsSource2() const {return (reads&0x80)!=0;}
  bool ReadsStageActive() const {return (reads&0x100)!=0;}
  bool ReadsCustomAnimation() const {return (reads&0x200)!=0;}
  bool ReadsTargetAuthoredPhysics() const {return (reads&0x400)!=0;}
  bool ReadsStoryActive() const {return (reads&0x800)!=0;}
  size_t InputCount() const {
    size_t count=0;
    for(size_t i=0;i<GlobalBoneInputs.size();++i)if(reads&(1u<<i))++count;
    return count;
  }
  static bool WildcardMatch(std::string_view text,std::string_view pat) noexcept {
    size_t ti=0,pi=0,star=std::string_view::npos,match=0;
    while(ti<text.size()){
      if(pi<pat.size()&&pat[pi]==text[ti]){++ti;++pi;}
      else if(pi<pat.size()&&pat[pi]=='*'){star=pi++;match=ti;}
      else if(star!=std::string_view::npos){pi=star+1;ti=++match;}
      else return false;
    }
    while(pi<pat.size()&&pat[pi]=='*')++pi;
    return pi==pat.size();
  }
  static bool MatchesBonePattern(std::string_view fullPathLower,std::string_view leafLower,std::string_view patLower) noexcept {
    if(patLower.empty())return false;
    if(patLower.size()>=3&&patLower.substr(0,3)=="**/")patLower.remove_prefix(3);
    if(patLower.find('/')==std::string_view::npos)return WildcardMatch(leafLower,patLower);
    if(WildcardMatch(fullPathLower,patLower))return true;
    // Also allow suffix path match at any '/' boundary (e.g. bip001_pelvis/eff_skirt_*).
    for(size_t pos=fullPathLower.find('/');pos!=std::string_view::npos;pos=fullPathLower.find('/',pos+1)){
      if(WildcardMatch(fullPathLower.substr(pos+1),patLower))return true;
    }
    return false;
  }
  bool MatchesCharacter(const std::string& character) const {
    if(characters.empty())return true;
    if(character.empty())return false;
    const auto normalized=FaceRule::NormalizeCharacter(character);
    const auto shortName=FaceRule::ShortCharacter(normalized);
    for(const auto& pattern:characters){
      if(pattern==normalized||pattern==shortName||FaceRule::ShortCharacter(pattern)==shortName)return true;
    }
    return false;
  }
  bool MatchesTarget(std::string_view fullPathLower,std::string_view leafLower) const noexcept {
    bool matched=false;
    for(const auto& pat:targetPatterns){
      if(MatchesBonePattern(fullPathLower,leafLower,pat)){matched=true;break;}
    }
    if(!matched)return false;
    for(const auto& ex:excludeTargetPatterns){
      if(MatchesBonePattern(fullPathLower,leafLower,ex))return false;
    }
    return true;
  }
  Values Evaluate(const std::vector<double>& inputs) const {
    auto values=Rest;
    if(!condition->EvaluateSlots(inputs))return values;
    block.Run(inputs.size(),[&](size_t slot){return inputs[slot];},[&](size_t output,double value){
      const auto [minimum,maximum]=limits[output==0?0:output<4?1:2];
      values[output]=std::clamp(value,minimum,maximum);
    });
    return values;
  }
};
struct Executable {
  struct Step {Instruction::Op op;size_t operand;Expr expression;};
  struct Slot {std::string name;std::optional<Parameter> parameter;};
  struct ActionCode {std::vector<Step> steps;size_t locals=0;};
  std::vector<Slot> slots;
  std::vector<std::string> clips;
  std::vector<ActionCode> actions;
  struct Derived {size_t slot;std::vector<size_t> inputs;};
  std::vector<Derived> derived;
  size_t duration=0, eventOld=0, eventNew=0;
};
struct Program {
  struct Timeline {
    std::vector<std::string> clips;
    bool loop=false;
    std::string master;
    std::string label;
    std::string stage;
    std::map<std::string,std::string> slotClips; // ActorSlotId -> clip or Variant id
  };
  struct Variant {
    std::string id,label,defaultClip;
    std::map<std::string,std::string> byProfile; // normalized lowercase profile -> clip id
    std::string Resolve(const std::string& activeProfile) const {
      if(!activeProfile.empty()){
        const auto key=EiemRigProfile::NormalizeKey(activeProfile);
        if(auto it=byProfile.find(key);it!=byProfile.end())return it->second;
      }
      return defaultClip;
    }
    std::set<std::string> Candidates() const {
      std::set<std::string> result;
      if(!defaultClip.empty())result.insert(defaultClip);
      for(const auto& [k,v]:byProfile)result.insert(v);
      return result;
    }
    bool operator==(const Variant& other) const {
      return id==other.id&&defaultClip==other.defaultClip&&byProfile==other.byProfile;
    }
  };
  struct ActorPrefab {
    std::string id,name,label,skeleton,bundleResource,bundleAsset,sourcePackage;
    std::vector<std::string> parts;
    bool global=false;
  };
  struct ActorSlot {
    std::string id,name,label;
    std::string defaultSource="squad:0";
    bool allowSquad=true,allowGame=true;
    std::vector<std::string> allowAuthor;
    std::array<float,3> offset{0.f,0.f,0.f};
    float yaw=0.f;
    std::map<std::string,std::string> gamePrefabs; // char_id -> logical .prefab path
    bool global=false;
  };
  struct Stage {
    enum class Mode { Free, Replace } mode=Mode::Replace;
    enum class MissingLead { Wait, Spawn, Skip } missingLead=MissingLead::Wait;
    enum class StoryPolicy { KeepLive, Yield } inStory=StoryPolicy::KeepLive;
    std::string id,name,label;
    std::string anchor="player";
    std::vector<std::string> slots;
    bool gizmo=true;
    bool groundSnap=true;
    bool allowTransform=false;
    unsigned maxGroups=0; // 0 = unlimited; INI max_groups sets per-stage cap
    bool explicitMissingLead=false;
    bool explicitInStory=false;
    bool explicitAllowTransform=false;
    bool global=false;

    MissingLead EffectiveMissingLead(bool isReplaceMode) const noexcept {
      return explicitMissingLead?missingLead:(isReplaceMode?MissingLead::Wait:MissingLead::Spawn);
    }
    StoryPolicy EffectiveInStory(bool isReplaceMode) const noexcept {
      return explicitInStory?inStory:(isReplaceMode?StoryPolicy::KeepLive:StoryPolicy::Yield);
    }
    bool EffectiveAllowTransform(bool isReplaceMode) const noexcept {
      return explicitAllowTransform?allowTransform:!isReplaceMode;
    }
  };
  struct StageRule {
    std::string id,slot,overlay,whenText;
    EiemContactIk::BlendMode blend=EiemContactIk::BlendMode::Override;
    std::array<float,3> offset{0.f,0.f,0.f};
    float yaw=0.f;
    bool hasOffset=false,hasYaw=false;
    Expr weight;
    std::shared_ptr<const EiemStageCondition::Condition> condition;
    int priority=0;
    size_t order=0;
  };
  struct ContactRule {
    std::string id,sourceSlot,effector,targetSlot,targetBone,whenText;
    std::array<float,3> offset{0.f,0.f,0.f},poleOffset{0.f,0.f,0.f};
    bool hasPole=false,matchRotation=false;
    Expr weight;
    std::shared_ptr<const EiemStageCondition::Condition> condition;
    int priority=0;
    size_t order=0;
  };
  unsigned scriptVersion=0;
  std::map<std::string,Parameter> parameters;
  std::map<std::string,Action> actions;
  std::vector<Event> events;
  std::map<std::string,std::vector<ParameterEvent>> parameterEvents;
  std::vector<Binding> bindings;
  std::vector<EiemControlRenderRules::DissolveRule> dissolves;
  std::vector<EiemControlRenderRules::CharacterSurface> surfaces;
  std::vector<GlobalCloth> globalCloths;
  std::vector<FaceRule> faceRules;
  std::vector<BonePoseRule> bonePoses;
  std::vector<GlobalBonePoseRule> globalBonePoses;
  std::vector<EiemRigProfile::Rule> rigProfiles;
  std::map<std::string,Variant> variants;
  std::map<std::string,ActorPrefab> actorPrefabs;
  std::map<std::string,ActorSlot> actorSlots;
  std::map<std::string,Stage> stages;
  std::vector<StageRule> stageRules;
  std::vector<ContactRule> contacts;
  std::set<std::string> externalActorSlots;
  std::set<std::string> externalStages;
  bool usesGlobalRigProfiles=false;
  bool hasActionsHostUi=false;
  std::map<std::string,Timeline> timelines;
  std::map<std::string,Ui> ui;
  std::map<std::string,std::vector<std::string>> children;
  std::set<std::string> placedParameters;
  std::vector<std::string> derivedOrder;
  std::map<std::string,std::string> rawSections;
  Executable executable;

  std::string ResolvePlaybackId(const std::string& id,const std::string& activeProfile) const {
    if(auto it=variants.find(id);it!=variants.end())return it->second.Resolve(activeProfile);
    return id;
  }
  std::set<std::string> PlaybackCandidates(const std::string& id) const {
    if(auto it=variants.find(id);it!=variants.end())return it->second.Candidates();
    return {id};
  }
};
inline const Binding* MaterialBinding(const Program* program,const char* id){
  if(!program)return nullptr;
  for(const auto& binding:program->bindings)
    if(!binding.sampled&&binding.id==id&&Starts(binding.target,"material."))return &binding;
  return nullptr;
}
inline const std::string* WritableMaterialVariable(const Binding& binding){
  const auto& expr=binding.value.expression;
  return expr&&expr->op==EiemExpression::Variable?&expr->variable:nullptr;
}
inline bool Boolean(const std::string& s){Check(s=="1"||s=="0"||s=="true"||s=="false","expected true/false: "+s);return s=="1"||s=="true";}
inline double Number(const std::string& s){double n=0;Check(EiemNumber(s,&n),"expected finite number: "+s);return n;}
template<class Section>std::shared_ptr<Program> Declare(const std::vector<Section>& sections,EiemVariables& defaults,std::set<std::string>& persistent){
  auto p=std::make_shared<Program>();
  for(const auto& section:sections)if(section.id=="Mod")p->scriptVersion=ReadScriptVersion(section.values);
  for(const auto& section:sections)if(Starts(section.id,"Parameter")){
    try{const auto& v=section.values;Parameter d;d.id=section.id;d.variable=v.at("variable");Check(EiemVariableName(d.variable)&&d.variable!="$dt","invalid parameter variable");
      auto get=[&](const char* k,const std::string& fallback){auto f=v.find(k);return f==v.end()?fallback:f->second;};
      auto type=get("type","float");Check(type=="float"||type=="int"||type=="bool","unsupported parameter type: "+type);d.type=type=="bool"?Type::Boolean:type=="int"?Type::Integer:Type::Float;
      d.label=get("label",d.variable);d.description=get("description","");d.group=get("group","");d.exposed=Boolean(get("public","false"));d.persistent=Boolean(get("persist",persistent.count(d.variable)?"true":"false"));
      d.uiType=get("ui.type","");Check(d.uiType.empty()||((d.uiType=="slider"||d.uiType=="number")&&d.type!=Type::Boolean),"unsupported parameter UI type: "+d.uiType);
      Check(!persistent.count(d.variable)||d.persistent,"parameter persistence disagrees with Constants: "+d.variable);
      auto reload=get("reload","preserve");Check(reload=="preserve"||reload=="reset","invalid parameter reload policy");d.retain=reload=="preserve";
      if(d.type==Type::Boolean){d.minimum=0;d.maximum=1;}if(v.count("min"))d.minimum=Number(v.at("min"));if(v.count("max"))d.maximum=Number(v.at("max"));Check(d.minimum<=d.maximum,"invalid parameter range");
      d.initial=v.count("default")?Number(v.at("default")):(defaults.count(d.variable)?defaults.at(d.variable):0.0);d.Validate(d.initial);
      d.softMin=v.count("ui.min")?Number(v.at("ui.min")):(v.count("min")?d.minimum:0.0);
      d.softMax=v.count("ui.max")?Number(v.at("ui.max")):(v.count("max")?d.maximum:std::max(1.0,d.initial));
      Check(d.softMin<=d.softMax&&d.softMin>=d.minimum&&d.softMax<=d.maximum,"invalid UI soft range");
      Check(!defaults.count(d.variable)||defaults.at(d.variable)==d.initial,"parameter default disagrees with Constants: "+d.variable);defaults[d.variable]=d.initial;
      if(d.persistent)persistent.insert(d.variable);Check(p->parameters.emplace(d.variable,std::move(d)).second,"duplicate parameter variable");
    }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  }return p;
}
inline void PrepareDerived(Program& p){
  std::map<std::string,size_t> count;std::map<std::string,std::vector<std::string>> users;
  for(const auto& row:p.parameters)if(row.second.computed){count[row.first]=0;for(const auto& dep:row.second.computed.Dependencies())if(p.parameters.count(dep)&&p.parameters.at(dep).computed){++count[row.first];users[dep].push_back(row.first);}}
  std::vector<std::string> ready;for(const auto& row:count)if(!row.second)ready.push_back(row.first);
  for(size_t i=0;i<ready.size();++i){p.derivedOrder.push_back(ready[i]);for(const auto& user:users[ready[i]])if(--count[user]==0)ready.push_back(user);}
  Check(ready.size()==count.size(),"computed parameter dependency cycle");
}
inline EiemVariables Evaluate(const Program& p,EiemVariables values){for(const auto& name:p.derivedOrder){const auto& d=p.parameters.at(name);auto value=d.computed.Evaluate(values);d.Validate(value);values[name]=value;}return values;}
inline void PrepareExecutable(Program& p,const EiemVariables& defaults,const std::set<std::string>& clips){
  if(p.actions.empty())return;
  auto& executable=p.executable;
  std::map<std::string,size_t> slots;
  for(const auto& row:defaults)slots.emplace(row.first,0);
  slots.emplace("$dt",0);
  if(p.scriptVersion){slots.emplace("event.old",0);slots.emplace("event.new",0);}
  for(auto& [name,index]:slots){
    index=executable.slots.size();
    auto parameter=p.parameters.find(name);
    Executable::Slot slot{name};
    if(parameter!=p.parameters.end())slot.parameter=parameter->second;
    executable.slots.push_back(std::move(slot));
  }
  executable.duration=slots.at("$dt");
  if(p.scriptVersion){executable.eventOld=slots.at("event.old");executable.eventNew=slots.at("event.new");}
  const auto index=[&](const EiemExpression& node){
    return node.localSlot==size_t(-1)?slots.at(node.variable):slots.size()+node.localSlot;
  };
  for(const auto& name:p.derivedOrder){
    const auto slot=slots.at(name);
    const auto& formula=executable.slots[slot].parameter->computed;
    Executable::Derived derived{slot};
    for(const auto& input:formula.inputs)derived.inputs.push_back(slots.at(input));
    executable.derived.push_back(std::move(derived));
  }
  executable.clips.assign(clips.begin(),clips.end());
  size_t next=0;
  for(auto& row:p.actions)row.second.index=next++;
  for(const auto& row:p.actions){
    auto& action=executable.actions.emplace_back();
    action.locals=row.second.locals;
    action.steps.reserve(row.second.code.size());
    for(const auto& instruction:row.second.code){
      auto operand=instruction.jump;
      if(instruction.op==Instruction::Assign)operand=slots.at(instruction.target);
      else if(instruction.op==Instruction::Call)operand=p.actions.at(instruction.target).index;
      else if(instruction.op==Instruction::Play||instruction.op==Instruction::Pause||instruction.op==Instruction::Stop)
        operand=size_t(std::lower_bound(executable.clips.begin(),executable.clips.end(),instruction.target)-executable.clips.begin());
      if(instruction.expression)instruction.expression->CompileSlots(index);
      action.steps.push_back({instruction.op,operand,instruction.expression});
    }
  }
}
enum class BlockKind { Event, Bone, Binding };
inline Action ReadAction(Action a,const std::string& source,EiemVariables declared,
                         const std::set<std::string>& clips,unsigned scriptVersion=0,
                         BlockKind kind=BlockKind::Event,const std::string& bindingField={},
                         const std::string& guard={},bool elseTrue=false){
      std::istringstream input(source);std::string line;size_t lineNumber=0;
      struct Branch{size_t condition;size_t scope;std::vector<size_t> exits;bool hasElse=false;};
      std::vector<Branch> branches;
      std::map<std::string,size_t> locals;
      std::vector<std::string> localNames;
      const bool v2=scriptVersion>=2;
      const auto leave=[&](size_t depth){
        while(localNames.size()>depth){
          declared.erase(localNames.back());
          locals.erase(localNames.back());
          localNames.pop_back();
        }
      };
      const auto expression=[&](const std::string& text,const std::string& where){
        auto value=Expression(text,declared,where,v2);
        if(!locals.empty())value->VisitNodes([&](EiemExpression& node){
          if(node.op!=EiemExpression::Variable)return;
          const auto local=locals.find(node.variable);
          if(local!=locals.end())node.localSlot=local->second;
        });
        return value;
      };
      size_t guardIndex=size_t(-1);
      if(!guard.empty()){
        Instruction n;
        n.op=Instruction::If;
        n.where="["+a.id+"] when";
        n.expression=expression(guard,n.where);
        guardIndex=a.code.size();
        a.code.push_back(std::move(n));
      }
      const size_t bodyStart=a.code.size();
      while(std::getline(input,line)){++lineNumber;line=Trim(line);if(line.empty()||line[0]=='#'||line[0]==';')continue;Instruction n;n.where="["+a.id+"] code line "+std::to_string(lineNumber);
        if(StartsWord(line,"if")){n.op=Instruction::If;n.expression=expression(Trim(line.substr(2)),n.where);branches.push_back({a.code.size(),localNames.size()});}
        else if(line=="else"||(scriptVersion&&StartsWord(line,"elseif"))){
          Check(!branches.empty()&&!branches.back().hasElse,n.where+": unexpected branch");
          auto& branch=branches.back();
          leave(branch.scope);
          a.code[branch.condition].jump=a.code.size()+1;
          branch.exits.push_back(a.code.size());
          n.op=Instruction::Jump;
          if(line=="else")branch.hasElse=true;
          else{
            a.code.push_back(n);
            branch.condition=a.code.size();
            n.op=Instruction::If;
            n.expression=expression(Trim(line.substr(6)),n.where);
          }
        }
        else if(line=="endif"){
          Check(!branches.empty(),n.where+": unexpected endif");
          const auto& branch=branches.back();
          leave(branch.scope);
          if(!branch.hasElse)a.code[branch.condition].jump=a.code.size();
          for(auto exit:branch.exits)a.code[exit].jump=a.code.size();
          branches.pop_back();continue;
        }
        else if(StartsWord(line,"call")||StartsWord(line,"play")||StartsWord(line,"pause")||StartsWord(line,"stop")){
          Check(kind==BlockKind::Event,n.where+": commands require an event action");
          auto at=line.find_first_of(" \t");auto op=line.substr(0,at);n.target=Trim(line.substr(at+1));n.op=op=="call"?Instruction::Call:op=="play"?Instruction::Play:op=="pause"?Instruction::Pause:Instruction::Stop;if(n.op!=Instruction::Call)Check(clips.count(n.target),n.where+": animation absent: "+n.target);
        }else{
          auto at=line.find('=');Check(at!=line.npos,n.where+": expected assignment");
          const bool local=StartsWord(line,"let");
          if(local)Check(v2,n.where+": let requires script_version=2");
          n.target=Trim(line.substr(local?3:0,local?at-3:at));
          n.expression=expression(Trim(line.substr(at+1)),n.where);
          if(local){
            Check(EiemVariableName("$"+n.target)&&!ReservedLocal(n.target)&&
                  !declared.count(n.target),n.where+": invalid or duplicate local: "+n.target);
            n.op=Instruction::Let;
            a.locals=(std::max)(a.locals,localNames.size()+1);
            n.jump=localNames.size();
            locals.emplace(n.target,n.jump);
            localNames.push_back(n.target);
            declared.emplace(n.target,0);
          }else if(kind==BlockKind::Event)
            Check(EiemVariableName(n.target)&&declared.count(n.target)&&n.target!="$dt",n.where+": undeclared assignment: "+n.target);
          else if(kind==BlockKind::Bone){
            const auto field=std::find(BoneOutputs.begin(),BoneOutputs.end(),n.target);
            Check(field!=BoneOutputs.end(),n.where+": unknown Bone output: "+n.target);
            n.jump=size_t(field-BoneOutputs.begin());
          }else Check(n.target==bindingField,n.where+": binding must write "+bindingField);
        }
        a.code.push_back(std::move(n));
      }
      if(!branches.empty())Check(false,a.code[branches.back().condition].where+": missing endif");
      Check(a.code.size()>bodyStart,a.id+": empty action");
      if(guardIndex!=size_t(-1)){
        if(elseTrue){
          Instruction jump;jump.op=Instruction::Jump;
          const size_t exitIndex=a.code.size();
          a.code.push_back(std::move(jump));
          a.code[guardIndex].jump=a.code.size();
          Instruction fallback;
          fallback.op=Instruction::Assign;
          fallback.target=bindingField;
          fallback.where="["+a.id+"] when fallback";
          fallback.expression=EiemExpression::Make();
          fallback.expression->op=EiemExpression::Number;
          fallback.expression->number=1;
          a.code.push_back(std::move(fallback));
          a.code[exitIndex].jump=a.code.size();
        }else{
          a.code[guardIndex].jump=a.code.size();
        }
      }
      return a;
}
template<class Index> void CompileBlock(Block& block,size_t inputCount,const Index& index){
  for(auto& step:block.code)if(step.expression)step.expression->CompileSlots([&](const EiemExpression& node){
    return node.localSlot==size_t(-1)?index(node.variable):inputCount+node.localSlot;
  });
}
inline Formula ReadBindingBlock(const std::string& id,const std::string& source,const std::string& field,
                                const EiemVariables& declared,unsigned scriptVersion,const std::string& guard={}){
  auto action=ReadAction({id,id},source,declared,{},scriptVersion,BlockKind::Binding,field,guard,!guard.empty());
  // Every branch must assign the binding's sole output before execution ends.
  std::vector<bool> assigns(action.code.size()+1);
  for(size_t i=action.code.size();i--!=0;){
    const auto& step=action.code[i];
    switch(step.op){
      case Instruction::Assign:assigns[i]=true;break;
      case Instruction::Jump:assigns[i]=assigns[step.jump];break;
      case Instruction::If:assigns[i]=assigns[i+1]&&assigns[step.jump];break;
      default:assigns[i]=assigns[i+1];break;
    }
  }
  Check(assigns[0],id+": every binding path must write "+field);
  std::set<std::string> names;
  for(const auto& step:action.code)names.merge(Dependencies(step.expression));
  Formula result;
  result.inputs.assign(names.begin(),names.end());
  result.block=std::make_shared<Block>(Block{std::move(action.code),action.locals});
  CompileBlock(*result.block,result.inputs.size(),[&](const std::string& name){
    return size_t(std::lower_bound(result.inputs.begin(),result.inputs.end(),name)-result.inputs.begin());
  });
  return result;
}
inline void AddBinding(Program& p,Binding b,EiemVariables& defaults){
      const bool component=b.target=="material.color"||b.target=="material.vector";
      Check(b.target=="material.float"||component||b.target=="part.visible"||b.target=="shape.weight","unsupported binding target: "+b.target);
      if(component){
        const std::string channels=b.target=="material.color"?"rgba":"xyzw";
        Check(b.channel.size()==1&&channels.find(b.channel)!=channels.npos,"invalid material component: "+b.channel);
        b.component=unsigned(channels.find(b.channel));
      }
      if(b.sampled){
        Check(EiemVariableName(b.source)&&defaults.count(b.source),
              "animation.sampled requires a declared scalar channel: "+b.source);
        b.variable=b.source;
      }else{
        if(!b.value){
          b.value=Expression(b.source,defaults,b.id,p.scriptVersion>=2);
          b.value.IndexExpression();
        }
        b.variable="$binding_"+b.id;
        Check(!defaults.count(b.variable),"generated binding variable collision");defaults[b.variable]=0;
        Parameter d;d.variable=b.variable;d.computed=b.value;
        if(b.target=="shape.weight"){
          d.minimum=-MaxShapeWeight;d.maximum=MaxShapeWeight;
        }else if(Starts(b.target,"material.")){
          d.minimum=-(std::numeric_limits<float>::max)();d.maximum=(std::numeric_limits<float>::max)();
        }
        p.parameters.emplace(b.variable,std::move(d));
      }
      p.bindings.push_back(std::move(b));
}
using RuleFields=std::map<std::string,std::string>;
inline std::string Field(const RuleFields& fields,const char* name,const char* fallback=""){
  auto found=fields.find(name);return found==fields.end()?fallback:found->second;
}
inline std::pair<std::string,std::string> Assignment(const std::string& command){
  auto at=command.find('=');
  Check(at!=command.npos,"expected target field assignment in do");
  return {Trim(command.substr(0,at)),Trim(command.substr(at+1))};
}
inline unsigned EventSourceFilter(std::string& condition,unsigned scriptVersion=ScriptVersion){
  constexpr char field[]="event.source";
  if(!Starts(condition,field))return AllSources;
  condition=Trim(condition.substr(sizeof(field)-1));
  Check(Starts(condition,"=="),"event.source requires == followed by a quoted source");
  condition=Trim(condition.substr(2));
  const auto end=condition.find('"',1);
  Check(!condition.empty()&&condition.front()=='"'&&end!=condition.npos,"expected quoted event.source");
  const auto source=condition.substr(1,end-1);
  unsigned mask=0;
  if(source=="keyboard")mask=SourceBit(EventSource::Keyboard);
  else if(source=="panel"){Check(scriptVersion>=2,"event.source == \"panel\" requires script_version=2");mask=SourceBit(EventSource::Panel)|SourceBit(EventSource::PanelShortcut);}
  else if(source=="animation"){Check(scriptVersion>=2,"event.source == \"animation\" requires script_version=2");mask=SourceBit(EventSource::Animation);}
  else if(source=="external"){Check(scriptVersion>=2,"event.source == \"external\" requires script_version=2");mask=SourceBit(EventSource::External)|SourceBit(EventSource::ExternalShortcut);}
  Check(mask!=0,"unsupported event.source value: "+source);
  condition=Trim(condition.substr(end+1));
  if(condition.empty())return mask;
  Check(Starts(condition,"&&"),"event.source filter must be followed by &&");
  condition=Trim(condition.substr(2));
  Check(!condition.empty(),"missing condition after &&");
  return mask;
}
inline Expr RuleCondition(const std::string& condition,const EiemVariables& defaults,
                          const std::string& id,unsigned scriptVersion){
  return Expression(condition.empty()?"true":condition,defaults,id,scriptVersion>=2);
}
inline std::string ShaderFilter(std::string condition){
  if(condition.size()>1&&condition.front()=='('&&condition.back()==')')
    condition=Trim(condition.substr(1,condition.size()-2));
  std::string shaders;
  for(;;){
    constexpr char selector[]="target.shader";
    Check(Starts(condition,selector),"transition when requires target.shader == \"Shader name\"");
    condition=Trim(condition.substr(sizeof(selector)-1));
    Check(Starts(condition,"=="),"expected == after target.shader");
    condition=Trim(condition.substr(2));
    auto end=condition.find('"',1);
    Check(!condition.empty()&&condition.front()=='"'&&end!=condition.npos,"expected quoted Shader name");
    auto shader=condition.substr(1,end-1);
    Check(!shader.empty()&&shader.find_first_of(",\r\n")==shader.npos,"invalid Shader name");
    if(!shaders.empty())shaders+=',';
    shaders+=shader;
    condition=Trim(condition.substr(end+1));
    if(condition.empty())return shaders;
    Check(Starts(condition,"||"),"Shader selectors must be separated by ||");
    condition=Trim(condition.substr(2));
  }
}
inline RuleFields TransitionProfile(const RuleFields& values){
  RuleFields profile;
  for(const auto& [field,value]:values){
    if(field=="show"||field=="hide"){
      Check(value==(field=="show"?"begin":"end"),"transition requires show=begin and hide=end");
    }else if(Starts(field,"keyword.")){
      Check(Boolean(value)&&profile.emplace("keyword",field.substr(8)).second,"transition requires one enabled Shader keyword");
    }else if(Starts(field,"texture.")){
      Check(Starts(value,"game:")&&profile.emplace("mask",field.substr(8)).second,"transition texture requires one game: logical path");
      profile.emplace("texture",value.substr(5));
    }else if(Starts(field,"sweep.")){
      profile.emplace("cutoff."+field.substr(6),value);
    }else{
      Check(field=="seconds"||field=="progress"||field=="visible"||field=="hidden"||
            Starts(field,"float.")||Starts(field,"color."),"unknown Transition field: "+field);
      profile.emplace(field,value);
    }
  }
  return profile;
}
inline ClothProfileInputs ReadClothProfile(const RuleFields& fields,const EiemVariables& declared,const std::string& id,unsigned scriptVersion=0){
  for(const auto& row:fields)
    Check(row.first=="gravity"||row.first=="damping"||row.first=="animation_pose_ratio"||row.first=="angle_restoration"||
          row.first=="angle_limit"||row.first=="angle_limit_stiffness"||
          row.first=="world_inertia"||row.first=="local_inertia"||row.first=="world_inertia_smoothing"||
          row.first=="preview_world_inertia"||row.first=="max_distance"||row.first=="preview_max_distance",
          "unknown ClothProfile field: "+row.first);
  const bool hasLimit=fields.count("angle_limit")!=0;
  Check(hasLimit||!fields.count("angle_limit_stiffness"),"angle_limit_stiffness requires angle_limit");
  const auto read=[&](const char* field,const char* fallback){
    return Expression(Field(fields,field,fallback),declared,id+"."+field,scriptVersion>=2);
  };
  const auto optional=[&](const char* field){return fields.count(field)?read(field,""):Expr{};};
  return {read("gravity","0"),read("damping","0.15"),read("animation_pose_ratio","1"),
          optional("angle_restoration"),optional("angle_limit"),
          hasLimit?read("angle_limit_stiffness","0.5"):Expr{},
          optional("world_inertia"),optional("local_inertia"),optional("world_inertia_smoothing"),
          optional("preview_world_inertia"),optional("max_distance"),optional("preview_max_distance")};
}
struct BoneAlias {std::string skeleton,path;std::optional<EiemAuthorBoneAnimation::Axis> axis;};
inline EiemAuthorBoneAnimation::Axis UnitBoneAxis(EiemAuthorBoneAnimation::Axis axis){
  const double length=std::hypot(double(axis[0]),double(axis[1]),double(axis[2]));
  Check(length>0,"Bone axis cannot be zero");
  for(auto& component:axis)component=float(component/length);
  return axis;
}
inline BoneAlias ReadBoneAlias(const RuleFields& fields,const std::map<std::string,const RuleFields*>& index){
  for(const auto& [name,value]:fields)
    Check(name=="skeleton"||name=="path"||name=="axis","unknown Bone field: "+name);
  Check(fields.count("skeleton")&&fields.count("path"),"Bone requires skeleton and path");
  const auto& skeleton=fields.at("skeleton");
  const auto declaration=index.find(skeleton);
  Check(Starts(skeleton,"Skeleton")&&declaration!=index.end()&&
        Field(*declaration->second,"type")=="skeleton","Bone Skeleton declaration absent: "+skeleton);
  const auto& path=fields.at("path");
  Check(EiemAuthorBoneAnimation::ValidPath(path)&&path.find_first_of("*?\r\n")==path.npos,
        "Bone requires an exact Skeleton path: "+path);
  BoneAlias alias{skeleton.substr(8),path,{}};
  if(!fields.count("axis"))return alias;
  alias.axis=UnitBoneAxis(EiemControlRenderRules::Vector<3>(fields.at("axis")));
  return alias;
}
inline void AddBonePose(Program& p,const std::string& id,const RuleFields& fields,
                        const std::map<std::string,BoneAlias>& bones,const EiemVariables& declared){
  Check(p.scriptVersion>=2,"bone pose requires script_version=2");
  for(const auto* name:{"source","target","do"})
    Check(fields.count(name),"bone pose requires "+std::string(name));
  const auto& sourceId=fields.at("source");
  const auto& targetId=fields.at("target");
  Check(bones.count(sourceId)&&bones.count(targetId),"bone pose requires two Bone aliases");
  const auto& source=bones.at(sourceId);
  const auto& target=bones.at(targetId);
  Check(source.skeleton==target.skeleton&&source.path!=target.path,"bone pose requires distinct bones in one Skeleton");
  for(const auto& previous:p.bonePoses)
    Check(previous.skeleton!=target.skeleton||previous.target!=target.path,"multiple pose rules write the same Bone");
  Check(!fields.count("when")||!Trim(fields.at("when")).empty(),"empty bone pose when condition");
  auto inputs=declared;
  for(const auto* field:BoneInputs)inputs.emplace(field,0);
  const auto command=Trim(fields.at("do"));
  BonePoseRule rule;
  rule.id=id;rule.skeleton=source.skeleton;rule.source=source.path;rule.target=target.path;
  rule.sourceAxis=source.axis.value_or(EiemAuthorBoneAnimation::Axis{});
  rule.targetAxis=target.axis.value_or(EiemAuthorBoneAnimation::Axis{});
  auto condition=Field(fields,"when","true");
  std::replace(condition.begin(),condition.end(),'\n',' ');
  rule.condition=Expression(condition,inputs,id,p.scriptVersion>=2);
  if(IsTrackPlane(command)){
    Check(source.axis&&fields.count("plane.direction")&&fields.count("plane.point")&&
          fields.count("plane.offset"),"track plane requires script_version=2, source axis, plane direction, point and offset");
    Check(!fields.count("limits")&&!fields.count("limits.position")&&!fields.count("limits.scale"),
          "track plane uses plane.rotation_limits");
    const auto parent=[](const std::string& path){return path.substr(0,path.find_last_of('/')+1);};
    const auto sourceParent=parent(source.path);
    Check(!sourceParent.empty()&&parent(target.path)==sourceParent,
          "track plane requires source and target with the same parent");
    auto direction=UnitBoneAxis(EiemControlRenderRules::Vector<3>(fields.at("plane.direction")));
    auto point=EiemControlRenderRules::Vector<3>(fields.at("plane.point"));
    Check(point[0]!=0||point[1]!=0||point[2]!=0,"plane.point cannot be zero");
    auto offset=Number(fields.at("plane.offset"));
    Check(std::abs(offset)<=FLT_MAX,"plane.offset is out of range");
    auto entries=EiemControlRenderRules::List(Field(fields,"plane.rotation_limits","-180,180,-180,180,-180,180"));
    Check(entries.size()==6,"plane.rotation_limits requires three lower and upper angle pairs");
    std::array<BonePoseRule::Limits,3> limits;
    for(size_t i=0;i<3;++i){
      const auto low=Number(entries[2*i]),high=Number(entries[2*i+1]);
      Check(-180<=low&&low<=0&&0<=high&&high<=180,"plane.rotation_limits must include zero and stay within ±180 degrees");
      limits[i]={low,high};
    }
    rule.planeTrack=EiemAuthorBoneAnimation::PlaneTrack{*source.axis,direction,point,float(offset),limits};
    rule.influence=Expression(Field(fields,"plane.influence","1"),inputs,id,true);
  }else{
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){return Starts(entry.first,"plane.");}),
          "plane fields require do=track plane");
    auto action=ReadAction({id,id},command,inputs,{},p.scriptVersion,BlockKind::Bone);
    rule.block={std::move(action.code),action.locals};
    for(const auto& step:rule.block.code)if(step.op==Instruction::Assign)rule.writes|=1u<<step.jump;
    Check(rule.writes!=0,"bone pose requires at least one target assignment");
  }
  const auto readLimits=[&](const char* key,size_t slot,double neutral,double lb,double ub){
    Check(fields.count(key),"bone pose requires "+std::string(key));
    const auto list=EiemControlRenderRules::List(fields.at(key));
    Check(list.size()==2,std::string(key)+" requires minimum,maximum");
    const double minimum=Number(list[0]),maximum=Number(list[1]);
    Check(lb<=minimum&&minimum<=neutral&&neutral<=maximum&&maximum<=ub,
          std::string(key)+" must include the neutral value and stay within its domain");
    rule.limits[slot]={minimum,maximum};
  };
  if(rule.writes&1){
    Check(bool(target.axis),"rotation_offset requires an axis on the target Bone");
    readLimits("limits",0,0,-180,180);
  }else Check(!fields.count("limits"),"limits requires target.rotation_offset");
  if(rule.writes&0x0e)readLimits("limits.position",1,0,-FLT_MAX,FLT_MAX);
  else Check(!fields.count("limits.position"),"limits.position requires target.position_offset");
  if(rule.writes&0x70)readLimits("limits.scale",2,1,std::numeric_limits<float>::min(),FLT_MAX);
  else Check(!fields.count("limits.scale"),"limits.scale requires target.scale_multiplier");
  auto condNames=Dependencies(rule.condition);
  for(size_t i=0;i<8;++i)if(condNames.count(GlobalBoneInputs[i])){rule.conditionUsesSource=true;break;}
  auto names=std::move(condNames);
  names.merge(Dependencies(rule.influence));
  for(const auto& step:rule.block.code)names.merge(Dependencies(step.expression));
  std::map<std::string,size_t> slots;
  for(size_t i=0;i<BoneInputs.size();++i)if(names.erase(BoneInputs[i])){
    rule.reads|=1u<<i;
    const auto slot=slots.size();
    slots.emplace(BoneInputs[i],slot);
  }
  Check(!(rule.reads&1)||bool(source.axis),"source.angle requires an axis on the source Bone");
  rule.parameters.assign(names.begin(),names.end());
  for(const auto& parameter:rule.parameters){
    const auto slot=slots.size();
    slots.emplace(parameter,slot);
  }
  rule.condition->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});
  if(rule.influence)rule.influence->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});
  CompileBlock(rule.block,slots.size(),[&](const std::string& name){return slots.at(name);});
  p.bonePoses.push_back(std::move(rule));
}
inline void AddGlobalBonePose(Program& p,const std::string& id,const RuleFields& fields,const EiemVariables& declared){
  Check(p.scriptVersion>=3,"global bone pose requires script_version=3");
  Check(p.globalBonePoses.size()<256,"too many global bone pose rules");
  for(const auto& [name,value]:fields)
    Check(name=="scope"||name=="target"||name=="priority"||name=="match.source"||name=="match.source2"||
          name=="match.target"||name=="exclude.target"||name=="match.character"||
          name=="match.pelvis"||name=="match.thigh_l"||name=="match.thigh_r"||
          name=="match.calf_l"||name=="match.calf_r"||name=="match.foot_l"||name=="match.foot_r"||
          name=="source.axis"||name=="source2.axis"||
          name=="target.axis"||name=="when"||name=="limits"||name=="limits.position"||name=="limits.scale"||
          name=="do"||name=="plane.direction"||name=="plane.point"||name=="plane.offset"||
          name=="plane.influence"||name=="plane.rotation_limits"||
          name=="capsule.chain_roots_only"||name=="capsule.chain_depth"||
          name=="capsule.thigh_radius"||name=="capsule.knee_radius"||name=="capsule.calf_radius"||
          name=="capsule.pelvis_radius"||
          name=="capsule.margin"||name=="capsule.front_lift"||name=="capsule.back_lift"||
          name=="capsule.side_lift"||name=="capsule.follow_ratio"||name=="capsule.lead_in"||
          name=="capsule.clearance_shift"||name=="capsule.ring_coupling"||
          name=="capsule.include_calf"||name=="capsule.max_angle"||name=="capsule.smoothing"||
          name=="capsule.native_collider"||name=="capsule.native_collider_scale"||
          name=="capsule.native_collider_mode"||name=="capsule.native_collider_friction",
          "unknown global bone pose Rule field: "+name);
  Check(fields.count("match.target")&&fields.count("do"),"global bone pose requires match.target and do");
  const auto command=Trim(fields.at("do"));
  const bool isSkirtCapsule=IsSolveSkirtCapsule(command);
  if(!isSkirtCapsule)Check(fields.count("match.source"),"global bone pose requires match.source");
  auto normBonePat=[](std::string s){
    s=Trim(s);
    std::replace(s.begin(),s.end(),'\\','/');
    std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return char(std::tolower(c));});
    Check(!s.empty()&&s.size()<=256&&s.find("..")==s.npos&&s.find_first_of("\r\n")==s.npos,
          "invalid global bone selector: "+s);
    return s;
  };
  GlobalBonePoseRule rule;
  rule.id=id;
  rule.priority=EiemControlRenderRules::Priority(Field(fields,"priority","0"));
  if(fields.count("match.source")&&!Trim(fields.at("match.source")).empty())
    rule.sourcePattern=normBonePat(fields.at("match.source"));
  if(fields.count("match.source2")&&!Trim(fields.at("match.source2")).empty())
    rule.source2Pattern=normBonePat(fields.at("match.source2"));
  {
    const auto items=EiemControlRenderRules::List(fields.at("match.target"));
    Check(!items.empty(),"global bone pose requires at least one match.target bone pattern");
    std::set<std::string> unique;
    for(const auto& raw:items){
      auto pat=normBonePat(raw);
      Check(unique.insert(pat).second,"duplicate global bone pose target selector: "+raw);
      rule.targetPatterns.push_back(std::move(pat));
    }
  }
  if(fields.count("exclude.target")&&!Trim(fields.at("exclude.target")).empty()){
    const auto items=EiemControlRenderRules::List(fields.at("exclude.target"));
    std::set<std::string> unique;
    for(const auto& raw:items){
      auto pat=normBonePat(raw);
      if(unique.insert(pat).second)rule.excludeTargetPatterns.push_back(std::move(pat));
    }
  }
  if(fields.count("match.character")){
    const auto items=EiemControlRenderRules::List(fields.at("match.character"));
    std::set<std::string> unique;
    for(const auto& raw:items){
      auto item=FaceRule::NormalizeCharacter(raw);
      if(item=="*"){
        Check(items.size()==1,"wildcard character match cannot be combined with specific characters");
        rule.characters.clear();
        break;
      }
      Check(!item.empty()&&item.size()<=128&&
            std::all_of(item.begin(),item.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}),
            "invalid global bone pose character selector: "+raw);
      Check(unique.insert(item).second,"duplicate global bone pose character selector: "+raw);
      rule.characters.push_back(std::move(item));
    }
  }
  const bool hasSourceAxis=fields.count("source.axis")!=0;
  if(hasSourceAxis)rule.sourceAxis=UnitBoneAxis(EiemControlRenderRules::Vector<3>(fields.at("source.axis")));
  if(fields.count("source2.axis"))rule.source2Axis=UnitBoneAxis(EiemControlRenderRules::Vector<3>(fields.at("source2.axis")));
  else rule.source2Axis=rule.sourceAxis;
  const bool hasTargetAxis=fields.count("target.axis")!=0;
  if(hasTargetAxis)rule.targetAxis=UnitBoneAxis(EiemControlRenderRules::Vector<3>(fields.at("target.axis")));

  Check(!fields.count("when")||!Trim(fields.at("when")).empty(),"empty global bone pose when condition");
  auto inputs=declared;
  for(const auto* field:GlobalBoneInputs)inputs.emplace(field,0);
  auto condition=Field(fields,"when","true");
  std::replace(condition.begin(),condition.end(),'\n',' ');
  rule.condition=Expression(condition,inputs,id,true);
  if(isSkirtCapsule){
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){return Starts(entry.first,"plane.");}),
          "plane fields cannot be used with do=solve skirt_capsule");
    Check(!fields.count("limits")&&!fields.count("limits.position")&&!fields.count("limits.scale"),
          "skirt_capsule uses capsule.max_angle instead of limits");
    GlobalBonePoseRule::SkirtCapsuleConfig cfg;
    if(fields.count("match.pelvis"))cfg.pelvisPattern=normBonePat(fields.at("match.pelvis"));
    if(fields.count("match.thigh_l"))cfg.thighLPattern=normBonePat(fields.at("match.thigh_l"));
    if(fields.count("match.thigh_r"))cfg.thighRPattern=normBonePat(fields.at("match.thigh_r"));
    if(fields.count("match.calf_l"))cfg.calfLPattern=normBonePat(fields.at("match.calf_l"));
    if(fields.count("match.calf_r"))cfg.calfRPattern=normBonePat(fields.at("match.calf_r"));
    if(fields.count("match.foot_l"))cfg.footLPattern=normBonePat(fields.at("match.foot_l"));
    if(fields.count("match.foot_r"))cfg.footRPattern=normBonePat(fields.at("match.foot_r"));
    if(fields.count("capsule.chain_roots_only"))cfg.chainRootsOnly=Boolean(fields.at("capsule.chain_roots_only"));
    if(fields.count("capsule.chain_depth")){
      const int d=int(std::llround(Number(fields.at("capsule.chain_depth"))));
      Check(d>=1&&d<=8,"capsule.chain_depth must be between 1 and 8");
      cfg.chainDepth=d;
    }
    auto capExpr=[&](const char* key,const char* fallback){
      return Expression(Field(fields,key,fallback),inputs,id+"."+key,true);
    };
    cfg.thighRadius=capExpr("capsule.thigh_radius","0.105");
    cfg.kneeRadius=capExpr("capsule.knee_radius","0.082");
    cfg.calfRadius=capExpr("capsule.calf_radius","0.064");
    cfg.pelvisRadius=capExpr("capsule.pelvis_radius","0.095");
    cfg.margin=capExpr("capsule.margin","0.032");
    cfg.frontLift=capExpr("capsule.front_lift","1");
    cfg.backLift=capExpr("capsule.back_lift","1");
    cfg.sideLift=capExpr("capsule.side_lift","1");
    cfg.followRatio=capExpr("capsule.follow_ratio","1.12");
    cfg.leadIn=capExpr("capsule.lead_in","8");
    cfg.clearanceShift=capExpr("capsule.clearance_shift","0.020");
    cfg.ringCoupling=capExpr("capsule.ring_coupling","0.62");
    cfg.includeCalf=capExpr("capsule.include_calf","0");
    cfg.maxAngle=capExpr("capsule.max_angle","128");
    cfg.smoothing=capExpr("capsule.smoothing","0.10");
    cfg.nativeCollider=capExpr("capsule.native_collider","1");
    cfg.nativeColliderScale=capExpr("capsule.native_collider_scale","0.90");
    cfg.nativeColliderMode=capExpr("capsule.native_collider_mode","2");
    cfg.nativeColliderFriction=capExpr("capsule.native_collider_friction","0.06");
    rule.skirtCapsule=std::move(cfg);
  }else if(IsTrackPlane(command)){
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){return Starts(entry.first,"capsule.");}),
          "capsule fields require do=solve skirt_capsule");
    Check(fields.count("plane.direction")&&fields.count("plane.point")&&fields.count("plane.offset"),
          "track plane requires plane.direction, plane.point and plane.offset");
    Check(!fields.count("limits")&&!fields.count("limits.position")&&!fields.count("limits.scale"),
          "track plane uses plane.rotation_limits");
    auto direction=UnitBoneAxis(EiemControlRenderRules::Vector<3>(fields.at("plane.direction")));
    auto point=EiemControlRenderRules::Vector<3>(fields.at("plane.point"));
    Check(point[0]!=0||point[1]!=0||point[2]!=0,"plane.point cannot be zero");
    auto offset=Number(fields.at("plane.offset"));
    Check(std::abs(offset)<=FLT_MAX,"plane.offset is out of range");
    auto entries=EiemControlRenderRules::List(Field(fields,"plane.rotation_limits","-180,180,-180,180,-180,180"));
    Check(entries.size()==6,"plane.rotation_limits requires three lower and upper angle pairs");
    std::array<BonePoseRule::Limits,3> limits;
    for(size_t i=0;i<3;++i){
      const auto low=Number(entries[2*i]),high=Number(entries[2*i+1]);
      Check(-180<=low&&low<=0&&0<=high&&high<=180,"plane.rotation_limits must include zero and stay within ±180 degrees");
      limits[i]={low,high};
    }
    rule.planeTrack=EiemAuthorBoneAnimation::PlaneTrack{rule.sourceAxis,direction,point,float(offset),limits};
    rule.influence=Expression(Field(fields,"plane.influence","1"),inputs,id,true);
  }else{
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){return Starts(entry.first,"plane.");}),
          "plane fields require do=track plane");
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){return Starts(entry.first,"capsule.");}),
          "capsule fields require do=solve skirt_capsule");
    auto action=ReadAction({id,id},command,inputs,{},p.scriptVersion,BlockKind::Bone);
    rule.block={std::move(action.code),action.locals};
    for(const auto& step:rule.block.code)if(step.op==Instruction::Assign)rule.writes|=1u<<step.jump;
    Check(rule.writes!=0,"global bone pose requires at least one target assignment");
  }
  const auto readLimits=[&](const char* key,size_t slot,double neutral,double lb,double ub){
    Check(fields.count(key),"global bone pose requires "+std::string(key));
    const auto list=EiemControlRenderRules::List(fields.at(key));
    Check(list.size()==2,std::string(key)+" requires minimum,maximum");
    const double minimum=Number(list[0]),maximum=Number(list[1]);
    Check(lb<=minimum&&minimum<=neutral&&neutral<=maximum&&maximum<=ub,
          std::string(key)+" must include the neutral value and stay within its domain");
    rule.limits[slot]={minimum,maximum};
  };
  if(rule.writes&1)readLimits("limits",0,0,-180,180);
  else Check(!fields.count("limits"),"limits requires target.rotation_offset");
  if(rule.writes&0x0e)readLimits("limits.position",1,0,-FLT_MAX,FLT_MAX);
  else Check(!fields.count("limits.position"),"limits.position requires target.position_offset");
  if(rule.writes&0x70)readLimits("limits.scale",2,1,std::numeric_limits<float>::min(),FLT_MAX);
  else Check(!fields.count("limits.scale"),"limits.scale requires target.scale_multiplier");

  auto condNames=Dependencies(rule.condition);
  for(size_t i=0;i<8;++i)if(condNames.count(GlobalBoneInputs[i])){rule.conditionUsesSource=true;break;}
  auto names=std::move(condNames);
  names.merge(Dependencies(rule.influence));
  if(rule.skirtCapsule){
    const auto& cfg=*rule.skirtCapsule;
    for(const auto* e:{&cfg.thighRadius,&cfg.kneeRadius,&cfg.calfRadius,&cfg.pelvisRadius,&cfg.margin,
                       &cfg.frontLift,&cfg.backLift,&cfg.sideLift,&cfg.followRatio,&cfg.leadIn,
                       &cfg.clearanceShift,&cfg.ringCoupling,
                       &cfg.includeCalf,&cfg.maxAngle,&cfg.smoothing,
                       &cfg.nativeCollider,&cfg.nativeColliderScale,&cfg.nativeColliderMode,&cfg.nativeColliderFriction})
      names.merge(Dependencies(*e));
  }
  for(const auto& step:rule.block.code)names.merge(Dependencies(step.expression));
  std::map<std::string,size_t> slots;
  for(size_t i=0;i<GlobalBoneInputs.size();++i)if(names.erase(GlobalBoneInputs[i])){
    rule.reads|=1u<<i;
    const auto slot=slots.size();
    slots.emplace(GlobalBoneInputs[i],slot);
  }
  Check(!rule.ReadsSource2()||!rule.source2Pattern.empty(),"source2.angle requires match.source2");
  if(rule.skirtCapsule){
    Check(!(rule.reads&0xffu),"skirt_capsule cannot read source.* or source2.angle");
  }
  rule.parameters.assign(names.begin(),names.end());
  for(const auto& parameter:rule.parameters){
    const auto slot=slots.size();
    slots.emplace(parameter,slot);
  }
  rule.condition->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});
  if(rule.influence)rule.influence->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});
  if(rule.skirtCapsule){
    auto& cfg=*rule.skirtCapsule;
    auto bind=[&](Expr& e){if(e)e->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});};
    bind(cfg.thighRadius);bind(cfg.kneeRadius);bind(cfg.calfRadius);bind(cfg.pelvisRadius);bind(cfg.margin);
    bind(cfg.frontLift);bind(cfg.backLift);bind(cfg.sideLift);bind(cfg.followRatio);bind(cfg.leadIn);
    bind(cfg.clearanceShift);bind(cfg.ringCoupling);
    bind(cfg.includeCalf);bind(cfg.maxAngle);bind(cfg.smoothing);
    bind(cfg.nativeCollider);bind(cfg.nativeColliderScale);bind(cfg.nativeColliderMode);bind(cfg.nativeColliderFriction);
  }
  CompileBlock(rule.block,slots.size(),[&](const std::string& name){return slots.at(name);});
  p.globalBonePoses.push_back(std::move(rule));
}
inline bool ValidFaceControl(const std::string& name){
  return !name.empty()&&name.size()<=128&&(Starts(name,"eye_")||Starts(name,"brow_")||Starts(name,"mouth_"))&&
         std::all_of(name.begin(),name.end(),[](unsigned char c){return std::isalnum(c)||c=='_';});
}
inline bool ValidFaceExpression(const std::string& value){
  if(value.empty()||value.size()>512)return false;
  if(value.find('\\')!=value.npos||value.find("..")!=value.npos)return false;
  for(unsigned char c:value)if(c<32||c>=127)return false;
  if(Starts(value,"assets/")){
    if(!EiemRelativeFilePath(value))return false;
    return value.size()>13&&value.compare(value.size()-6,6,".asset")==0;
  }
  const auto slash=value.find('/');
  if(slash!=value.npos){
    const auto folder=value.substr(0,slash),leaf=value.substr(slash+1);
    if(leaf.empty()||leaf.find('/')!=leaf.npos)return false;
    if(folder!="emotion"&&folder!="pose"&&folder!="morphanimation")return false;
    return std::all_of(leaf.begin(),leaf.end(),[](unsigned char c){return std::isalnum(c)||c=='_'||c=='.'||c=='-';});
  }
  return std::all_of(value.begin(),value.end(),[](unsigned char c){return std::isalnum(c)||c=='_'||c=='.'||c=='-';});
}
inline void AddFaceRule(Program& p,const std::string& id,bool global,const RuleFields& fields,
                        const std::string& condition,const std::string& command,EiemVariables& defaults){
  Check(p.scriptVersion>=2,"game.character.face requires script_version=2");
  Check(p.faceRules.size()<128,"too many character face rules");
  FaceRule rule;
  rule.global=global;
  rule.id=id;
  rule.priority=global?EiemControlRenderRules::Priority(Field(fields,"priority","0")):0;
  const auto mode=Field(fields,"mode","override");
  if(mode=="override")rule.mode=FaceRule::Mode::Override;
  else if(mode=="replace")rule.mode=FaceRule::Mode::Replace;
  else if(mode=="additive")rule.mode=FaceRule::Mode::Additive;
  else Check(false,"unsupported face Rule mode: "+mode);
  if(global&&fields.count("match")){
    const auto items=EiemControlRenderRules::List(fields.at("match"));
    std::set<std::string> unique;
    for(const auto& raw:items){
      auto item=FaceRule::NormalizeCharacter(raw);
      if(item=="*"){
        Check(items.size()==1,"wildcard character match cannot be combined with specific characters");
        rule.characters.clear();
        break;
      }
      Check(!item.empty()&&item.size()<=128&&
            std::all_of(item.begin(),item.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}),
            "invalid face character selector: "+raw);
      Check(unique.insert(item).second,"duplicate face character selector: "+raw);
      rule.characters.push_back(std::move(item));
    }
  }
  rule.enabled=RuleCondition(condition,defaults,id,p.scriptVersion);
  if(StartsWord(command,"expression")){
    rule.kind=FaceRule::Kind::Expression;
    const auto arguments=Trim(command.substr(10));
    Check(!arguments.empty(),"expression requires a native facial preset name or asset path");
    const auto separator=arguments.find_first_of(" \t");
    rule.expression=arguments.substr(0,separator);
    Check(ValidFaceExpression(rule.expression),"invalid facial expression preset or path: "+rule.expression);
    const auto weight=separator==arguments.npos?"1":Trim(arguments.substr(separator));
    rule.value=Formula(Expression(weight,defaults,id,true));
    rule.value.IndexExpression();
  }else{
    rule.kind=FaceRule::Kind::Control;
    const bool scripted=command.find('\n')!=command.npos||StartsWord(command,"if")||StartsWord(command,"let");
    std::string field,value;
    if(scripted){
      std::istringstream lines(command);
      std::string line;
      while(std::getline(lines,line)){
        line=Trim(line);
        if(Starts(line,"target.")){field=Assignment(line).first;break;}
      }
      Check(!field.empty(),"face Rule block requires a target.face.<control> assignment");
    }else std::tie(field,value)=Assignment(command);
    Check(Starts(field,"target.face."),"face Rule requires expression <preset> or target.face.<control> = <value>");
    rule.control=field.substr(12);
    Check(ValidFaceControl(rule.control),"invalid facial control name: "+rule.control);
    if(scripted){
      rule.value=ReadBindingBlock(id,command,field,defaults,p.scriptVersion);
    }else{
      rule.value=Formula(Expression(value,defaults,id,true));
      rule.value.IndexExpression();
    }
  }
  p.faceRules.push_back(std::move(rule));
}
inline void AddRule(Program& p,const std::string& id,const RuleFields& fields,
                    const std::map<std::string,const RuleFields*>& index,
                    const std::map<std::string,ClothProfileInputs>& clothProfiles,
                    const std::map<std::string,BoneAlias>& bones,
                    EiemVariables& defaults,const EiemVariables& declared,const std::set<std::string>& clips){
  if(Field(fields,"scope","mod")=="global"&&Field(fields,"target")=="game.character.bone_pose"){
    auto mod=index.find("Mod");
    Check(mod!=index.end()&&Field(*mod->second,"type")=="logic","global Rules require a Mod with type=logic");
    AddGlobalBonePose(p,id,fields,defaults);
    return;
  }
  if(fields.count("source")||fields.count("limits")||Starts(Field(fields,"target"),"Bone")){
    for(const auto& [name,value]:fields)
      Check(name=="scope"||name=="source"||name=="target"||name=="when"||name=="limits"||
            name=="limits.position"||name=="limits.scale"||name=="do"||name=="plane.direction"||
            name=="plane.point"||name=="plane.offset"||name=="plane.influence"||name=="plane.rotation_limits",
            "unknown bone pose Rule field: "+name);
    Check(Field(fields,"scope","mod")=="mod","bone pose requires Mod scope");
    AddBonePose(p,id,fields,bones,defaults);
    return;
  }
  for(const auto& field:fields)
    Check(field.first=="scope"||field.first=="on"||field.first=="when"||field.first=="enabled"||
          field.first=="target"||field.first=="do"||field.first=="priority"||field.first=="match"||
          field.first=="mode",
          "unknown Rule field: "+field.first);
  const auto scope=Field(fields,"scope","mod"),on=Field(fields,"on"),target=Field(fields,"target");
  auto condition=Trim(Field(fields,"when"));
  Check(!fields.count("when")||!condition.empty(),"empty Rule when condition");
  std::replace(condition.begin(),condition.end(),'\n',' ');
  const auto command=Trim(fields.at("do"));
  Check(!command.empty(),"missing Rule do command");
  Check(scope=="mod"||scope=="global","Rule scope must be mod or global");
  const bool globalBones=scope=="global"&&target=="game.character.bones";
  const bool faceTarget=target=="game.character.face";
  Check(!fields.count("mode")||faceTarget,"mode requires target=game.character.face");
  Check(!fields.count("match")||globalBones||(scope=="global"&&faceTarget),
        "match requires scope=global with target=game.character.bones or game.character.face");
  Check(!fields.count("enabled")||(scope=="global"&&on=="part.visibility.changed"),
        "enabled requires a global visibility transition Rule");
  if(scope=="global"){
    auto mod=index.find("Mod");
    Check(mod!=index.end()&&Field(*mod->second,"type")=="logic","global Rules require a Mod with type=logic");
    if(faceTarget){
      Check(on.empty(),"global face Rule does not use an event");
      AddFaceRule(p,id,true,fields,condition,command,defaults);
      return;
    }
    if(globalBones){
      Check(on.empty()&&fields.count("match"),"global cloth requires match and does not use an event");
      const auto match=Trim(fields.at("match"));
      Check(!match.empty()&&match.back()!=',',"empty cloth bone path");
      std::istringstream list(match);
      std::set<std::string> paths;
      std::string path;
      while(std::getline(list,path,',')){
        path=Trim(path);
        const auto relative=Starts(path,"**/")?path.substr(3):path;
        Check(relative.find('/')!=relative.npos&&EiemAuthorBoneAnimation::ValidPath(relative)&&
              relative.find_first_of("*?\r\n")==relative.npos,
              "expected a prefab-relative path or **/parent/bone selector: "+path);
        Check(paths.insert(path).second,"duplicate cloth bone selector: "+path);
      }
      Check(StartsWord(command,"simulate"),"bone target requires simulate ClothProfile [blend]");
      const auto arguments=Trim(command.substr(8));
      const auto separator=arguments.find_first_of(" \t");
      const auto section=arguments.substr(0,separator);
      auto profile=clothProfiles.find(section);
      Check(profile!=clothProfiles.end(),"ClothProfile section absent: "+section);
      const auto blend=separator==arguments.npos?"1":Trim(arguments.substr(separator));
      p.globalCloths.push_back({profile->second,
        RuleCondition(condition,defaults,id,p.scriptVersion),Expression(blend,defaults,id,p.scriptVersion>=2),
        {paths.begin(),paths.end()},EiemControlRenderRules::Priority(Field(fields,"priority","0")),id});
      return;
    }
    if(on=="part.visibility.changed"){
      Check(target=="event.part.material_slots"&&StartsWord(command,"transition"),"visibility event requires event.part.material_slots and transition");
      const auto name=Trim(command.substr(10));
      auto transition=index.find(name);
      Check(Starts(name,"Transition")&&transition!=index.end(),"Transition section absent: "+name);
      auto profile=TransitionProfile(*transition->second);
      auto sources=EventSourceFilter(condition,p.scriptVersion);
      if(p.scriptVersion<2&&sources==AllSources)sources=EiemControlRenderRules::ShortcutSources;
      profile.emplace("shaders",ShaderFilter(condition));
      profile.emplace("priority",Field(fields,"priority","0"));
      Check(p.dissolves.size()<16,"too many dissolve rules");
      auto rule=EiemControlRenderRules::ReadDissolve(profile);
      rule.id=id;
      rule.sources=sources;
      if(fields.count("enabled")){
        Check(!Trim(fields.at("enabled")).empty(),"empty Rule enabled condition");
        rule.enabled=RuleCondition(fields.at("enabled"),defaults,id,p.scriptVersion);
      }
      p.dissolves.push_back(std::move(rule));
      return;
    }
    Check(on.empty()&&target=="game.character.renderers","unsupported global event or target");
    using Surface=EiemControlRenderRules::CharacterSurface;
    const auto [field,value]=Assignment(command);
    Check(field=="target.per_draw.character_wetness"||field=="target.per_draw.character_snow","unsupported character per_draw channel");
    Check(p.surfaces.size()<16,"too many character surface rules");
    p.surfaces.push_back({field=="target.per_draw.character_wetness"?Surface::Wetness:Surface::Snow,
      RuleCondition(condition,defaults,id,p.scriptVersion),Expression(value,defaults,id,p.scriptVersion>=2),
      EiemControlRenderRules::Priority(Field(fields,"priority","0")),id});
    return;
  }
  Check(!fields.count("priority"),"priority is supported for global Rules");
  if(faceTarget){
    Check(on.empty(),"face Rule does not use an event");
    AddFaceRule(p,id,false,fields,condition,command,defaults);
    return;
  }
  if(!on.empty()){
    Check(target.empty(),"local event Rules operate on the Mod; omit target");
    auto at=on.find('(');
    Check(at!=on.npos&&on.back()==')',"event requires a key chord or variable in parentheses");
    auto event=on.substr(0,at),argument=Trim(on.substr(at+1,on.size()-at-2));
    auto actionVariables=declared;
    if(event=="parameter.changed"){
      Check(EiemVariableName(argument)&&declared.count(argument)&&argument!="$dt","parameter.changed requires a declared variable");
      const auto sources=EventSourceFilter(condition,p.scriptVersion);
      Check(sources==AllSources||p.scriptVersion>=2,"parameter.changed event.source requires script_version=2");
      Check(!(sources&SourceBit(EventSource::Animation))||sources==AllSources,
            "parameter.changed observes committed values; animation is only available for part.visibility.changed");
      p.parameterEvents[argument].push_back({id,sources});
      if(p.scriptVersion){actionVariables.emplace("event.old",0);actionVariables.emplace("event.new",0);}
    }else{
      Event key;key.id=id;key.action=id;
      Check(Starts(event,"key."),"unsupported Rule event: "+event);
      key.trigger=event.substr(4);
      Check(key.trigger=="press"||key.trigger=="release"||key.trigger=="hold","unsupported key event");
      Check(EiemParseKeyChord(argument,&key.key),"invalid event key");
      Check(key.trigger=="press"||!EiemInputCode::Wheel(key.key.vk),"mouse wheel only supports press events");
      p.events.push_back(std::move(key));
    }
    p.actions.emplace(id,ReadAction({id,id},command,actionVariables,clips,p.scriptVersion,BlockKind::Event,{},condition,false));
    return;
  }
  const bool scripted=p.scriptVersion>=2&&(command.find('\n')!=command.npos||
                       StartsWord(command,"if")||StartsWord(command,"let"));
  std::string field,value;
  if(scripted){
    std::istringstream lines(command);
    std::string line;
    while(std::getline(lines,line)){
      line=Trim(line);
      if(Starts(line,"target.")){field=Assignment(line).first;break;}
    }
    Check(!field.empty(),"binding block requires a target assignment");
  }else std::tie(field,value)=Assignment(command);
  Binding b;b.id=id;b.source=value;
  constexpr char authoredSlot[]=".material_slots[0]";
  const auto slot=target.rfind(authoredSlot);
  const bool partSlot=slot!=target.npos&&slot+sizeof(authoredSlot)-1==target.size();
  if(!partSlot&&Starts(target,"Material"))
    Check(p.scriptVersion>=2,"Material Rule target requires script_version=2");
  if(partSlot||(p.scriptVersion>=2&&Starts(target,"Material"))){
    if(partSlot){
      b.part=target.substr(0,slot);
      auto part=index.find(b.part);
      Check(Starts(b.part,"Part")&&part!=index.end(),"material Rule Part absent: "+b.part);
      b.material=Field(*part->second,"material");
    }else b.material=target;
    Check(Starts(b.material,"Material")&&!Starts(b.material,"MaterialTrack")&&!Starts(b.material,"MaterialAnimation")&&
          index.count(b.material),"material Rule requires a declared author Material");
    if(!condition.empty()){
      constexpr char sampled[]="animation.sampled(";
      Check(p.scriptVersion>=2&&!partSlot&&!scripted&&Starts(condition,sampled)&&condition.back()==')'&&
            Trim(condition.substr(sizeof(sampled)-1,condition.size()-sizeof(sampled)))==value,
            "material Rule when requires a Material target, animation.sampled($channel), and a direct assignment from that channel");
      b.sampled=true;
    }
    Check(Starts(field,"target."),"material Rule assignment must start with target.");
    auto dot=field.find('.',7);
    Check(dot!=field.npos,"material Rule requires a Shader property");
    b.target="material."+field.substr(7,dot-7);
    Check(b.target=="material.float"||b.target=="material.color"||b.target=="material.vector","unsupported material Rule field");
    b.property=field.substr(dot+1);
    if(b.target!="material.float"){
      auto component=b.property.rfind('.');
      Check(component!=b.property.npos,"material Rule requires a component");
      b.channel=b.property.substr(component+1);
      b.property.resize(component);
    }
    Check(!b.property.empty(),"empty Shader property");
  }else{
    Check(Starts(target,"Part")&&index.count(target),"continuous Rule target Part absent: "+target);
    b.part=target;
    if(field=="target.visible"){
      b.target="part.visible";
      if(!condition.empty()&&!scripted)b.source="!("+condition+") || ("+value+")";
    }else{
      Check(Starts(field,"target.shape.")&&field.size()>13&&condition.empty(),"unsupported conditional or non-shape Part field");
      b.target="shape.weight";b.channel=field.substr(13);
    }
  }
  if(scripted){
    b.source=command;
    b.value=ReadBindingBlock(id,command,field,defaults,p.scriptVersion,condition);
  }
  AddBinding(p,std::move(b),defaults);
}
template<class Section>void Compile(Program& p,const std::vector<Section>& sections,EiemVariables& defaults,const std::set<std::string>& clips){
  auto declared=defaults;declared["$dt"]=0;
  auto playback=clips;
  std::map<std::string,const RuleFields*> index;
  std::map<std::string,ClothProfileInputs> clothProfiles;
  std::map<std::string,BoneAlias> bones;
  for(const auto& section:sections){
    index.emplace(section.id,&section.values);
    if(Starts(section.id,"ClothProfile"))try{
      clothProfiles.emplace(section.id,ReadClothProfile(section.values,defaults,section.id,p.scriptVersion));
    }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  }
  for(const auto& section:sections)if(Starts(section.id,"Bone"))try{
    Check(p.scriptVersion>=2,"Bone requires script_version=2");
    bones.emplace(section.id,ReadBoneAlias(section.values,index));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::set<std::string> audioIds;
  for(const auto& section:sections)if(Starts(section.id,"Audio"))try{
    Check(p.scriptVersion>=3&&section.id.size()>5,"Audio requires script_version=3 and a named section");
    Check(audioIds.insert(section.id).second,"duplicate Audio playback id: "+section.id);
    playback.insert(section.id);
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  auto readGlobalScope=[&](const RuleFields& fields,const char* what)->bool{
    const auto scope=Field(fields,"scope","mod");
    Check(scope=="mod"||scope=="global",std::string(what)+" scope must be mod or global: "+scope);
    if(scope=="global"){
      auto mod=index.find("Mod");
      Check(mod!=index.end()&&Field(*mod->second,"type")=="logic",
            std::string("global ")+what+" requires a Mod with type=logic");
      return true;
    }
    return false;
  };
  auto validNamedId=[](const std::string& s,const char* prefix){
    const size_t n=std::strlen(prefix);
    if(s.size()<=n||s.compare(0,n,prefix)!=0)return false;
    return std::all_of(s.begin(),s.end(),[](unsigned char c){return std::isalnum(c)||c=='_'||c=='-';});
  };
  std::set<std::string> profileKeys;
  for(const auto& section:sections)if(Starts(section.id,"RigProfile"))try{
    Check(p.scriptVersion>=3&&section.id.size()>10,"RigProfile requires script_version=3 and a named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="when"||name=="priority"||name=="scope","unknown RigProfile field: "+name);
    Check(fields.count("when"),"RigProfile requires when condition");
    EiemRigProfile::Rule rule;
    rule.id=section.id;
    rule.name=section.id.substr(10);
    Check(std::all_of(rule.name.begin(),rule.name.end(),[](unsigned char c){return std::isalnum(c)||c=='_'||c=='-';}),
          "invalid RigProfile name: "+rule.name);
    const auto key=EiemRigProfile::NormalizeKey(rule.name);
    Check(profileKeys.insert(key).second,"duplicate RigProfile name: "+rule.name);
    rule.priority=EiemControlRenderRules::Priority(Field(fields,"priority","0"));
    rule.order=p.rigProfiles.size();
    rule.global=readGlobalScope(fields,"RigProfile");
    rule.whenText=Trim(fields.at("when"));
    rule.condition=EiemRigProfile::Parse(rule.whenText);
    Check(p.rigProfiles.size()<128,"too many RigProfile sections");
    p.rigProfiles.push_back(std::move(rule));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::stable_sort(p.rigProfiles.begin(),p.rigProfiles.end(),[](const auto& a,const auto& b){
    return std::tie(b.priority,a.order)<std::tie(a.priority,b.order);
  });
  std::set<std::string> variantIds;
  for(const auto& section:sections)if(Starts(section.id,"Variant"))try{
    Check(p.scriptVersion>=3&&section.id.size()>7&&playback.insert(section.id).second,
          "Variant requires script_version=3 and a unique named section");
    const auto& fields=section.values;
    Program::Variant variant;
    variant.id=section.id;
    variant.label=Field(fields,"label",section.id.substr(7).c_str());
    for(const auto& [name,value]:fields){
      if(name=="label")continue;
      if(name=="default"){
        Check(clips.count(value)||audioIds.count(value),"unknown Variant default clip: "+value);
        variant.defaultClip=value;
      }else if(Starts(name,"profile.")){
        const auto rawProfile=name.substr(8);
        Check(!rawProfile.empty()&&std::all_of(rawProfile.begin(),rawProfile.end(),[](unsigned char c){
          return std::isalnum(c)||c=='_'||c=='-';
        }),"invalid Variant profile key: "+rawProfile);
        const auto norm=EiemRigProfile::NormalizeKey(rawProfile);
        if(!profileKeys.empty()){
          Check(profileKeys.count(norm),"Variant references undeclared RigProfile: "+rawProfile);
        }else{
          p.usesGlobalRigProfiles=true;
        }
        Check(clips.count(value)||audioIds.count(value),"unknown Variant clip: "+value);
        Check(variant.byProfile.emplace(norm,value).second,"duplicate Variant profile entry: "+rawProfile);
      }else{
        Check(false,"unknown Variant field: "+name);
      }
    }
    Check(!variant.defaultClip.empty()||!variant.byProfile.empty(),"Variant requires at least one default or profile clip");
    variantIds.insert(section.id);
    p.variants.emplace(section.id,std::move(variant));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::set<std::string> actorPrefabIds;
  for(const auto& section:sections)if(Starts(section.id,"ActorPrefab"))try{
    Check(p.scriptVersion>=3&&section.id.size()>11,"ActorPrefab requires script_version=3 and a named section");
    const auto& fields=section.values;
    Program::ActorPrefab prefab;
    prefab.id=section.id;
    prefab.name=section.id.substr(11);
    prefab.label=Field(fields,"label",prefab.name.c_str());
    prefab.global=readGlobalScope(fields,"ActorPrefab");
    for(const auto& [name,value]:fields)
      Check(name=="label"||name=="skeleton"||name=="parts"||name=="bundle"||name=="asset"||name=="scope",
            "unknown ActorPrefab field: "+name);
    if(fields.count("skeleton")){
      prefab.skeleton=fields.at("skeleton");
      const auto sk=index.find(prefab.skeleton);
      Check(Starts(prefab.skeleton,"Skeleton")&&sk!=index.end()&&Field(*sk->second,"type")=="skeleton",
            "ActorPrefab Skeleton declaration absent: "+prefab.skeleton);
    }
    if(fields.count("parts")){
      prefab.parts=EiemControlRenderRules::List(fields.at("parts"));
      for(const auto& partId:prefab.parts)
        Check(Starts(partId,"Part")&&index.count(partId),"ActorPrefab Part absent: "+partId);
    }
    if(fields.count("bundle")){
      prefab.bundleResource=fields.at("bundle");
      const auto res=index.find(prefab.bundleResource);
      Check(res!=index.end()&&Field(*res->second,"type")=="actor-prefab","ActorPrefab bundle resource absent: "+prefab.bundleResource);
      prefab.bundleAsset=Field(fields,"asset");
    }
    Check(!prefab.bundleResource.empty()||(!prefab.skeleton.empty()&&!prefab.parts.empty()),
          "ActorPrefab requires bundle=<Resource> or skeleton+parts");
    Check(actorPrefabIds.insert(section.id).second,"duplicate ActorPrefab: "+section.id);
    p.actorPrefabs.emplace(section.id,std::move(prefab));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  auto validActorSource=[&](const std::string& src){
    if(src.empty()||src=="none"||src=="hidden")return true;
    if(src=="squad:0"||src=="squad:1"||src=="squad:2"||src=="squad:3")return true;
    if(Starts(src,"author:")){
      const auto ref=src.substr(7);
      return actorPrefabIds.count(ref)!=0||actorPrefabIds.count("ActorPrefab"+ref)!=0;
    }
    if(Starts(src,"game:")){
      const auto ref=src.substr(5);
      return !ref.empty()&&ref.size()<=256&&ref.find('\\')==ref.npos&&ref.find("..")==ref.npos;
    }
    return false;
  };
  std::set<std::string> actorSlotIds;
  for(const auto& section:sections)if(Starts(section.id,"ActorSlot"))try{
    Check(p.scriptVersion>=3&&section.id.size()>9,"ActorSlot requires script_version=3 and a named section");
    const auto& fields=section.values;
    Program::ActorSlot slot;
    slot.id=section.id;
    slot.name=section.id.substr(9);
    slot.label=Field(fields,"label",slot.name.c_str());
    slot.defaultSource=Field(fields,"default","squad:0");
    slot.allowSquad=Boolean(Field(fields,"allow_squad","true"));
    slot.allowGame=Boolean(Field(fields,"allow_game","true"));
    slot.global=readGlobalScope(fields,"ActorSlot");
    for(const auto& [name,value]:fields){
      if(name=="label"||name=="default"||name=="allow_squad"||name=="allow_game"||
         name=="allow_author"||name=="offset"||name=="yaw"||name=="scope")continue;
      if(Starts(name,"game_prefab.")){
        const auto code=name.substr(12);
        Check(!code.empty()&&!value.empty()&&value.find('\\')==value.npos&&value.find("..")==value.npos,
              "invalid ActorSlot game_prefab mapping: "+name);
        slot.gamePrefabs.emplace(EiemRigProfile::NormalizeKey(code),value);
        continue;
      }
      Check(false,"unknown ActorSlot field: "+name);
    }
    Check(validActorSource(slot.defaultSource),"invalid ActorSlot default source: "+slot.defaultSource);
    if(fields.count("allow_author")&&!Trim(fields.at("allow_author")).empty()){
      for(const auto& raw:EiemControlRenderRules::List(fields.at("allow_author"))){
        const std::string resolved=actorPrefabIds.count(raw)?raw:("ActorPrefab"+raw);
        Check(actorPrefabIds.count(resolved)!=0,"ActorSlot allow_author references absent ActorPrefab: "+raw);
        slot.allowAuthor.push_back(resolved);
      }
    }
    if(fields.count("offset"))slot.offset=EiemControlRenderRules::Vector<3>(fields.at("offset"));
    if(fields.count("yaw"))slot.yaw=EiemControlRenderRules::Float(fields.at("yaw"));
    Check(actorSlotIds.insert(section.id).second,"duplicate ActorSlot: "+section.id);
    p.actorSlots.emplace(section.id,std::move(slot));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::set<std::string> stageIds;
  for(const auto& section:sections)if(Starts(section.id,"Stage")&&!Starts(section.id,"StageRule"))try{
    Check(p.scriptVersion>=3&&section.id.size()>5&&playback.insert(section.id).second,
          "Stage requires script_version=3 and a unique named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="label"||name=="anchor"||name=="slots"||name=="mode"||name=="gizmo"||name=="ground_snap"||
            name=="scope"||name=="missing_lead"||name=="in_story"||name=="allow_transform"||name=="max_groups",
            "unknown Stage field: "+name);
    Check(fields.count("slots"),"Stage requires slots");
    Program::Stage stage;
    stage.id=section.id;
    stage.name=section.id.substr(5);
    stage.label=Field(fields,"label",stage.name.c_str());
    const auto modeText=Field(fields,"mode","replace");
    if(modeText=="free")stage.mode=Program::Stage::Mode::Free;
    else if(modeText=="replace")stage.mode=Program::Stage::Mode::Replace;
    else Check(false,"invalid Stage mode (expected free or replace): "+modeText);
    stage.missingLead=stage.mode==Program::Stage::Mode::Replace?Program::Stage::MissingLead::Wait:Program::Stage::MissingLead::Spawn;
    stage.inStory=stage.mode==Program::Stage::Mode::Replace?Program::Stage::StoryPolicy::KeepLive:Program::Stage::StoryPolicy::Yield;
    stage.allowTransform=(stage.mode==Program::Stage::Mode::Free);
    if(fields.count("missing_lead")){
      const auto& ml=fields.at("missing_lead");
      if(ml=="wait")stage.missingLead=Program::Stage::MissingLead::Wait;
      else if(ml=="spawn")stage.missingLead=Program::Stage::MissingLead::Spawn;
      else if(ml=="skip")stage.missingLead=Program::Stage::MissingLead::Skip;
      else Check(false,"invalid Stage missing_lead (expected wait, spawn, or skip): "+ml);
      stage.explicitMissingLead=true;
    }
    if(fields.count("in_story")){
      const auto& st=fields.at("in_story");
      if(st=="keep_live")stage.inStory=Program::Stage::StoryPolicy::KeepLive;
      else if(st=="yield")stage.inStory=Program::Stage::StoryPolicy::Yield;
      else Check(false,"invalid Stage in_story (expected keep_live or yield): "+st);
      stage.explicitInStory=true;
    }
    if(fields.count("allow_transform")){
      stage.allowTransform=Boolean(fields.at("allow_transform"));
      stage.explicitAllowTransform=true;
    }
    if(fields.count("max_groups")){
      const auto mg=Number(fields.at("max_groups"));
      Check(std::isfinite(mg)&&mg==std::trunc(mg)&&mg>=0&&mg<=1000000,
            "Stage max_groups must be a non-negative integer (0 = unlimited)");
      stage.maxGroups=unsigned(mg);
    }
    stage.gizmo=Boolean(Field(fields,"gizmo","true"));
    stage.groundSnap=Boolean(Field(fields,"ground_snap","true"));
    stage.global=readGlobalScope(fields,"Stage");
    stage.anchor=Field(fields,"anchor","player");
    Check(stage.anchor=="player"||stage.anchor=="latched"||actorSlotIds.count(stage.anchor)||
          validNamedId(stage.anchor,"ActorSlot"),
          "invalid Stage anchor (expected player, latched, or ActorSlot*): "+stage.anchor);
    if(Starts(stage.anchor,"ActorSlot")&&!actorSlotIds.count(stage.anchor))
      p.externalActorSlots.insert(stage.anchor);
    std::set<std::string> uniqueSlots;
    stage.slots=EiemControlRenderRules::List(fields.at("slots"));
    Check(!stage.slots.empty()&&stage.slots.size()<=8,"Stage requires 1 to 8 ActorSlots");
    for(const auto& slotId:stage.slots){
      Check((actorSlotIds.count(slotId)||validNamedId(slotId,"ActorSlot"))&&uniqueSlots.insert(slotId).second,
            "unknown or duplicate Stage ActorSlot: "+slotId);
      if(!actorSlotIds.count(slotId))p.externalActorSlots.insert(slotId);
    }
    stageIds.insert(section.id);
    p.stages.emplace(section.id,std::move(stage));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  for(const auto& section:sections)if(Starts(section.id,"Timeline"))try{
    Check(p.scriptVersion>=2&&section.id.size()>8&&playback.insert(section.id).second,
          "Timeline requires script_version=2 and a unique named section");
    const auto& fields=section.values;
    std::map<std::string,std::string> slotClips;
    for(const auto& [name,value]:fields){
      if(name=="clips"||name=="loop")continue;
      if(p.scriptVersion>=3&&(name=="master"||name=="label"||name=="stage"))continue;
      if(p.scriptVersion>=3&&Starts(name,"slot.")){
        const auto slotId=name.substr(5);
        Check(actorSlotIds.count(slotId)||validNamedId(slotId,"ActorSlot"),
              "Timeline slot binding references invalid ActorSlot: "+slotId);
        if(!actorSlotIds.count(slotId))p.externalActorSlots.insert(slotId);
        Check(clips.count(value)||variantIds.count(value),"Timeline slot binding references unknown clip/variant: "+value);
        Check(slotClips.emplace(slotId,value).second,"duplicate Timeline slot binding: "+slotId);
        continue;
      }
      Check(false,"unknown Timeline field: "+name);
    }
    std::string stageId=Field(fields,"stage");
    if(!stageId.empty()){
      if(stageIds.count(stageId)){
        const auto& stSlots=p.stages.at(stageId).slots;
        for(const auto& [slotId,cid]:slotClips)
          Check(std::find(stSlots.begin(),stSlots.end(),slotId)!=stSlots.end(),
                "Timeline slot binding is not a member of Stage "+stageId+": "+slotId);
      }else{
        Check(validNamedId(stageId,"Stage"),"Timeline stage references invalid Stage: "+stageId);
        p.externalStages.insert(stageId);
        playback.insert(stageId);
      }
    }
    std::vector<std::string> members;
    if(fields.count("clips"))members=EiemControlRenderRules::List(fields.at("clips"));
    std::set<std::string> unique;
    for(const auto& id:members)
      Check((clips.count(id)||audioIds.count(id)||variantIds.count(id))&&unique.insert(id).second,"unknown or duplicate Timeline clip: "+id);
    for(const auto& [slotId,cid]:slotClips)if(unique.insert(cid).second)members.push_back(cid);
    Check(members.size()>=(p.scriptVersion>=3?1u:2u),
          p.scriptVersion>=3?"Timeline requires at least one clip":"Timeline requires at least two clips");
    std::string master=Field(fields,"master");
    if(!master.empty()){
      bool validMaster=unique.count(master)!=0&&audioIds.count(master)!=0;
      if(!validMaster&&unique.count(master)&&variantIds.count(master)){
        const auto candidates=p.variants.at(master).Candidates();
        validMaster=!candidates.empty()&&std::all_of(candidates.begin(),candidates.end(),
          [&](const auto& c){return audioIds.count(c)!=0;});
      }
      Check(p.scriptVersion>=3&&validMaster,"Timeline master must reference a member Audio clip: "+master);
    }
    p.timelines.emplace(section.id,Program::Timeline{
      std::move(members),Boolean(Field(fields,"loop","false")),std::move(master),Field(fields,"label"),
      std::move(stageId),std::move(slotClips)});
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::set<std::string> knownActorSlots=actorSlotIds;
  knownActorSlots.insert(p.externalActorSlots.begin(),p.externalActorSlots.end());
  for(const auto& section:sections)if(Starts(section.id,"StageRule"))try{
    Check(p.scriptVersion>=3&&section.id.size()>9,"StageRule requires script_version=3 and a named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="when"||name=="slot"||name=="offset"||name=="yaw"||name=="overlay"||
            name=="blend"||name=="weight"||name=="priority","unknown StageRule field: "+name);
    Check(fields.count("slot"),"StageRule requires slot");
    Program::StageRule rule;
    rule.id=section.id;
    rule.slot=fields.at("slot");
    Check(knownActorSlots.count(rule.slot)||validNamedId(rule.slot,"ActorSlot"),
          "StageRule references absent ActorSlot: "+rule.slot);
    if(!actorSlotIds.count(rule.slot)){p.externalActorSlots.insert(rule.slot);knownActorSlots.insert(rule.slot);}
    rule.whenText=Trim(Field(fields,"when","true"));
    rule.condition=EiemStageCondition::Parse(rule.whenText,knownActorSlots);
    rule.priority=EiemControlRenderRules::Priority(Field(fields,"priority","0"));
    rule.order=p.stageRules.size();
    if(fields.count("offset")){rule.offset=EiemControlRenderRules::Vector<3>(fields.at("offset"));rule.hasOffset=true;}
    if(fields.count("yaw")){rule.yaw=EiemControlRenderRules::Float(fields.at("yaw"));rule.hasYaw=true;}
    if(fields.count("overlay")){
      rule.overlay=fields.at("overlay");
      Check(clips.count(rule.overlay)||variantIds.count(rule.overlay),"StageRule overlay references unknown clip/variant: "+rule.overlay);
    }
    const auto blend=Field(fields,"blend","override");
    Check(blend=="override"||blend=="additive","StageRule blend must be override or additive: "+blend);
    rule.blend=blend=="additive"?EiemContactIk::BlendMode::Additive:EiemContactIk::BlendMode::Override;
    rule.weight=Expression(Field(fields,"weight","1"),defaults,section.id+".weight",true);
    Check(rule.hasOffset||rule.hasYaw||!rule.overlay.empty(),"StageRule requires offset, yaw, or overlay");
    Check(p.stageRules.size()<256,"too many StageRule sections");
    p.stageRules.push_back(std::move(rule));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::stable_sort(p.stageRules.begin(),p.stageRules.end(),[](const auto& a,const auto& b){
    return std::tie(b.priority,a.order)<std::tie(a.priority,b.order);
  });
  for(const auto& section:sections)if(Starts(section.id,"Contact"))try{
    Check(p.scriptVersion>=3&&section.id.size()>7,"Contact requires script_version=3 and a named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="source_slot"||name=="effector"||name=="target_slot"||name=="target_bone"||
            name=="offset"||name=="pole_offset"||name=="weight"||name=="when"||
            name=="match_rotation"||name=="priority","unknown Contact field: "+name);
    Check(fields.count("source_slot")&&fields.count("effector"),"Contact requires source_slot and effector");
    Program::ContactRule contact;
    contact.id=section.id;
    contact.sourceSlot=fields.at("source_slot");
    Check(knownActorSlots.count(contact.sourceSlot)||validNamedId(contact.sourceSlot,"ActorSlot"),
          "Contact source_slot absent: "+contact.sourceSlot);
    if(!actorSlotIds.count(contact.sourceSlot)){p.externalActorSlots.insert(contact.sourceSlot);knownActorSlots.insert(contact.sourceSlot);}
    contact.effector=Trim(fields.at("effector"));
    Check(!contact.effector.empty(),"Contact effector cannot be empty");
    if(fields.count("target_slot")){
      contact.targetSlot=fields.at("target_slot");
      Check(knownActorSlots.count(contact.targetSlot)||validNamedId(contact.targetSlot,"ActorSlot"),
            "Contact target_slot absent: "+contact.targetSlot);
      if(!actorSlotIds.count(contact.targetSlot)){p.externalActorSlots.insert(contact.targetSlot);knownActorSlots.insert(contact.targetSlot);}
      Check(fields.count("target_bone")&&!Trim(fields.at("target_bone")).empty(),"Contact with target_slot requires target_bone");
      contact.targetBone=Trim(fields.at("target_bone"));
    }
    if(fields.count("offset"))contact.offset=EiemControlRenderRules::Vector<3>(fields.at("offset"));
    if(fields.count("pole_offset")){contact.poleOffset=EiemControlRenderRules::Vector<3>(fields.at("pole_offset"));contact.hasPole=true;}
    contact.matchRotation=Boolean(Field(fields,"match_rotation","false"));
    contact.weight=Expression(Field(fields,"weight","1"),defaults,section.id+".weight",true);
    contact.whenText=Trim(Field(fields,"when","true"));
    contact.condition=EiemStageCondition::Parse(contact.whenText,knownActorSlots);
    contact.priority=EiemControlRenderRules::Priority(Field(fields,"priority","0"));
    contact.order=p.contacts.size();
    Check(p.contacts.size()<128,"too many Contact sections");
    p.contacts.push_back(std::move(contact));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::stable_sort(p.contacts.begin(),p.contacts.end(),[](const auto& a,const auto& b){
    return std::tie(b.priority,a.order)<std::tie(a.priority,b.order);
  });
  for(const auto& section:sections)try{
    const auto& v=section.values;auto get=[&](const char* k,const std::string& fallback=std::string{}){auto f=v.find(k);return f==v.end()?fallback:f->second;};
    if(Starts(section.id,"Parameter")){
      auto& d=p.parameters.at(v.at("variable"));
      if(v.count("value")){
        Check(!d.persistent,"computed parameter cannot be persisted");
        d.computed=Expression(v.at("value"),defaults,section.id,p.scriptVersion>=2);
        d.computed.IndexExpression();
      }
    }
    else if(Starts(section.id,"Action")){
      p.actions.emplace(section.id,ReadAction({section.id,get("label",section.id),Boolean(get("public","false"))},v.at("code"),declared,playback,p.scriptVersion));
    }else if(Starts(section.id,"Event")){Event e;e.id=section.id;e.action=v.at("action");e.trigger=get("trigger","press");Check(e.trigger=="press"||e.trigger=="release"||e.trigger=="hold","invalid event trigger");Check(EiemParseKeyChord(v.at("key"),&e.key),"invalid event key");Check(e.trigger=="press"||!EiemInputCode::Wheel(e.key.vk),"mouse wheel only supports press events");p.events.push_back(std::move(e));}
    else if(Starts(section.id,"Binding")){Binding b;b.id=section.id;b.target=v.at("target");b.part=Starts(b.target,"material.")?std::string{}:get("part");b.material=get("material");b.property=get("property");b.channel=get("channel");b.source=v.at("value");
      AddBinding(p,std::move(b),defaults);
    }else if(Starts(section.id,"Rule")){
      AddRule(p,section.id,v,index,clothProfiles,bones,defaults,declared,playback);
    }else if(Starts(section.id,"Transition")){
      TransitionProfile(v);
    }else if(Starts(section.id,"UI")){Ui u;u.id=section.id;u.type=get("type");u.parent=get("parent");u.variable=get("variable");u.action=get("action");u.description=get("description");
      const auto parameter=p.parameters.find(u.variable);
      if(!v.count("type")){
        Check(bool(u.variable.empty())!=bool(u.action.empty()),"UI requires a type or one parameter/action reference");
        if(!u.action.empty())u.type="button";
        else {
          Check(parameter!=p.parameters.end(),"UI parameter is absent: "+u.variable);
          const auto& value=parameter->second;
          u.type=value.type==Type::Boolean?"checkbox":value.uiType.empty()?"slider":value.uiType;
        }
      }
      u.label=get("label",u.id);
      if(!v.count("label")){
        if(parameter!=p.parameters.end())u.label=parameter->second.label;
        else if(Starts(u.action,"Action")&&index.count(u.action)){
          const auto& action=*index.at(u.action);
          u.label=action.count("label")?action.at("label"):u.action;
        }
      }
      auto order=Number(get("order","0"));Check(order==std::trunc(order)&&order>=(std::numeric_limits<int>::min)()&&order<=(std::numeric_limits<int>::max)(),"UI order requires a 32-bit integer");u.order=int(order);u.expanded=Boolean(get("expanded","false"));
      u.scope=get("scope");
      if(!u.scope.empty()){
        Check(p.scriptVersion>=3&&(u.scope=="mod"||u.scope=="actions"),"UI scope must be mod or actions: "+u.scope);
        if(u.scope=="actions"){
          auto mod=index.find("Mod");
          Check(mod!=index.end()&&Field(*mod->second,"type")=="logic",
                "UI scope=actions requires a Mod with type=logic");
          Check(u.parent.empty(),"UI scope=actions must be set on a root UI section without parent");
          p.hasActionsHostUi=true;
        }else{
          u.scope.clear();
        }
      }
      const bool v3StageWidget=p.scriptVersion>=3&&(u.type=="dropdown"||u.type=="timeline_bar"||u.type=="actor_picker"||
          u.type=="action_selector"||u.type=="stage_mode_picker"||u.type=="stage_groups"||
          u.type=="stage_camera_toggle"||u.type=="stage_follow_toggle"||u.type=="stage_audio_controls"||u.type=="stage_audio_mix");
      Check(u.type=="group"||u.type=="row"||u.type=="tabs"||u.type=="tab"||u.type=="slider"||u.type=="number"||u.type=="checkbox"||u.type=="button"||u.type=="text"||v3StageWidget,"unsupported UI type: "+u.type);
      if(u.type=="dropdown"){
        Check(v.count("options"),"UI dropdown requires options=A|B|...");
        std::string raw=v.at("options");
        size_t pos=0;
        while(pos<=raw.size()){
          const auto bar=raw.find('|',pos);
          const auto item=Trim(raw.substr(pos,bar==raw.npos?raw.size()-pos:bar-pos));
          Check(!item.empty(),"UI dropdown option cannot be empty");
          u.options.push_back(item);
          if(bar==raw.npos)break;
          pos=bar+1;
        }
        Check(u.options.size()>=2&&u.options.size()<=256,"UI dropdown requires 2 to 256 options");
      }
      if(u.type=="actor_picker"){
        u.slot=get("slot");
        Check(p.actorSlots.count(u.slot)||validNamedId(u.slot,"ActorSlot"),
              "UI actor_picker requires a declared ActorSlot: "+u.slot);
        if(!p.actorSlots.count(u.slot))p.externalActorSlots.insert(u.slot);
        if(!v.count("label")&&p.actorSlots.count(u.slot))u.label=p.actorSlots.at(u.slot).label;
      }
      if(u.type=="timeline_bar"||u.type=="stage_groups"){
        u.timeline=get("timeline");
        u.stage=get("stage");
        Check(u.timeline.empty()||u.stage.empty(),"UI "+u.type+" cannot specify both timeline and stage");
        if(!u.timeline.empty())Check(p.timelines.count(u.timeline),"UI "+u.type+" references absent Timeline: "+u.timeline);
        if(!u.stage.empty()){
          Check(p.stages.count(u.stage)||validNamedId(u.stage,"Stage"),
                "UI "+u.type+" references absent Stage: "+u.stage);
          if(!p.stages.count(u.stage))p.externalStages.insert(u.stage);
        }
        u.showProfile=Boolean(get("show_profile","true"));
        u.showSpeed=Boolean(get("show_speed","true"));
        u.showCamera=Boolean(get("show_camera","true"));
        u.showAudio=Boolean(get("show_audio","true"));
        u.showMix=Boolean(get("show_mix","true"));
        u.showFollow=Boolean(get("show_follow","true"));
      }
      if(v.count("visible"))u.visible=Expression(v.at("visible"),defaults,section.id,p.scriptVersion>=2);if(v.count("enabled"))u.enabled=Expression(v.at("enabled"),defaults,section.id,p.scriptVersion>=2);p.ui.emplace(u.id,std::move(u));
    }else if(Starts(section.id,"Dissolve")){
      Check(p.dissolves.size()<16,"too many dissolve rules");
      auto rule=EiemControlRenderRules::ReadDissolve(v);
      rule.id=section.id;
      if(!rule.profiles.empty())p.dissolves.push_back(std::move(rule));
    }else if(Starts(section.id,"CharacterSurface")){
      using Surface=EiemControlRenderRules::CharacterSurface;
      Check(p.surfaces.size()<16,"too many character surface rules");
      const auto& channel=v.at("channel");
      Check(channel=="wetness"||channel=="snow","character surface channel must be wetness or snow");
      for(const auto& field:v)Check(field.first=="channel"||field.first=="enabled"||
        field.first=="value"||field.first=="priority","unknown character surface field: "+field.first);
      p.surfaces.push_back({channel=="wetness"?Surface::Wetness:Surface::Snow,
        Expression(get("enabled","true"),defaults,section.id,p.scriptVersion>=2),Expression(v.at("value"),defaults,section.id,p.scriptVersion>=2),
        EiemControlRenderRules::Priority(get("priority","0")),section.id});
    }
    if(Starts(section.id,"Parameter")||Starts(section.id,"Action")||Starts(section.id,"Event")||Starts(section.id,"Binding")||Starts(section.id,"UI")||Starts(section.id,"Audio")||EiemControlRenderRules::IsSection(section.id)||EiemControlRenderRules::IsRuleSection(section.id))p.rawSections[section.id]=section.source;
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  PrepareDerived(p);
  for(const auto& a:p.actions)for(const auto& n:a.second.code){if(n.op==Instruction::Call)Check(Starts(n.target,"Action")&&p.actions.count(n.target),n.where+": action absent: "+n.target);if(n.op==Instruction::Assign&&p.parameters.count(n.target))Check(!p.parameters.at(n.target).computed,n.where+": computed parameter is read only");}
  // Validate call and UI-parent graphs before any execution or drawing.
  auto acyclic=[](const std::map<std::string,std::vector<std::string>>& edges){std::map<std::string,size_t> degree;for(const auto& row:edges){degree.emplace(row.first,0);for(const auto& to:row.second)++degree[to];}std::vector<std::string> ready;for(const auto& row:degree)if(!row.second)ready.push_back(row.first);for(size_t i=0;i<ready.size();++i){auto f=edges.find(ready[i]);if(f!=edges.end())for(const auto& to:f->second)if(--degree[to]==0)ready.push_back(to);}return ready.size()==degree.size();};
  std::map<std::string,std::vector<std::string>> calls;for(const auto& a:p.actions){calls[a.first];for(const auto& n:a.second.code)if(n.op==Instruction::Call)calls[a.first].push_back(n.target);}Check(acyclic(calls),"action call cycle");
  for(const auto& e:p.events)Check(p.actions.count(e.action)&&(Starts(e.action,"Action")||e.action==e.id),e.id+": action absent");
  size_t parameterEventCount=0;
  for(const auto& row:p.parameterEvents){
    auto parameter=p.parameters.find(row.first);
    Check(parameter==p.parameters.end()||!parameter->second.computed,"parameter.changed requires a writable variable: "+row.first);
    parameterEventCount+=row.second.size();
  }
  Check(parameterEventCount<=64,"too many parameter change rules");
  std::map<std::string,std::vector<std::string>> parents;
  for(const auto& row:p.ui){const auto& u=row.second;
    if(!u.parent.empty()){Check(p.ui.count(u.parent),u.id+": UI parent absent");const auto& type=p.ui.at(u.parent).type;Check(type=="group"||type=="row"||type=="tabs"||type=="tab",u.id+": parent is not a layout");Check((type=="tabs")== (u.type=="tab"),u.id+": tab must belong to tabs");}
    else Check(u.type!="tab",u.id+": tab requires tabs parent");
    if(u.type=="slider"||u.type=="number"||u.type=="checkbox"||u.type=="dropdown"){Check(p.parameters.count(u.variable)&&p.parameters.at(u.variable).exposed,u.id+": parameter must be public");Check(u.type!="checkbox"||p.parameters.at(u.variable).type==Type::Boolean,u.id+": checkbox requires bool");Check(u.type!="dropdown"||(p.parameters.at(u.variable).type==Type::Integer&&!p.parameters.at(u.variable).computed),u.id+": dropdown requires a writable int parameter");p.placedParameters.insert(u.variable);}
    if(u.type=="button")Check(p.actions.count(u.action)&&p.actions.at(u.action).exposed,u.id+": action must be public");
    if(u.type=="text"&&!u.variable.empty())Check(defaults.count(u.variable),u.id+": display variable absent");
    parents[u.id];if(!u.parent.empty())parents[u.parent].push_back(u.id);p.children[u.parent].push_back(u.id);
  }Check(acyclic(parents),"UI parent cycle");
  for(const auto& row:p.ui){size_t depth=0;auto node=&row.second;while(!node->parent.empty()){Check(++depth<=64,"UI nesting exceeds 64 levels");node=&p.ui.at(node->parent);}if(row.second.type=="row")Check(p.children[row.first].size()<=64,"UI row exceeds 64 columns");}
  for(auto& row:p.children)std::stable_sort(row.second.begin(),row.second.end(),[&](const auto& a,const auto& b){return std::tie(p.ui.at(a).order,a)<std::tie(p.ui.at(b).order,b);});
  const auto byId=[](const auto& a,const auto& b){return a.id<b.id;};
  std::sort(p.dissolves.begin(),p.dissolves.end(),byId);
  std::sort(p.surfaces.begin(),p.surfaces.end(),byId);
  std::sort(p.globalCloths.begin(),p.globalCloths.end(),byId);
  std::sort(p.faceRules.begin(),p.faceRules.end(),byId);
  auto initial=Evaluate(p,defaults);for(const auto& row:p.parameters)row.second.Validate(initial.at(row.first));
  for(const auto& binding:p.bindings)defaults.at(binding.variable)=initial.at(binding.variable);
  for(const auto& section:sections)if(auto profile=clothProfiles.find(section.id);profile!=clothProfiles.end())try{
    profile->second.Evaluate(initial);
    if(profile->second.HasPreviewOverrides())profile->second.Evaluate(initial,true);
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  PrepareExecutable(p,defaults,playback);
}
struct Result {EiemVariables updates;std::vector<std::pair<Instruction::Op,std::string>> commands;};
struct ParameterChange {double oldValue,newValue;};
inline Result Execute(const Program& p,const std::string& action,const EiemVariables& base,double elapsed,
                      const EiemVariables* effective=nullptr,const ParameterChange* change=nullptr){
  Check(std::isfinite(elapsed)&&elapsed>=0,"invalid event duration");
  Result out;
  const auto& executable=p.executable;
  const auto& input=effective?*effective:base;
  std::vector<double> values(executable.slots.size());
  for(size_t i=0;i<values.size();++i)
    if(i!=executable.duration&&(!p.scriptVersion||(i!=executable.eventOld&&i!=executable.eventNew))){
      const auto& slot=executable.slots[i];
      if(!slot.parameter||!slot.parameter->computed)values[i]=input.at(slot.name);
    }
  values.at(executable.duration)=elapsed;
  if(p.scriptVersion&&change){
    values[executable.eventOld]=change->oldValue;
    values[executable.eventNew]=change->newValue;
  }
  const auto evaluateDerived=[&]{
    for(auto index:executable.derived){
      const auto& parameter=*executable.slots[index.slot].parameter;
      const auto& formula=parameter.computed;
      auto value=formula.EvaluateIndexed([&](size_t slot){return values[index.inputs[slot]];});
      parameter.Validate(value);
      values[index.slot]=value;
    }
  };
  evaluateDerived();
  struct Frame{size_t action;size_t pc=0;size_t scratch=0;};
  std::vector<Frame> stack;
  const size_t inputCount=values.size();
  const auto enter=[&](size_t id){
    stack.push_back({id,0,values.size()});
    values.resize(values.size()+executable.actions[id].locals);
  };
  enter(p.actions.at(action).index);
  std::vector<size_t> written;
  std::vector<bool> modified(values.size());
  size_t budget=65536;
  while(!stack.empty()){
    Check(budget--!=0,"action instruction budget exceeded");
    auto& frame=stack.back();
    const auto& code=executable.actions[frame.action].steps;
    if(frame.pc==code.size()){values.resize(frame.scratch);stack.pop_back();continue;}
    const auto& n=code[frame.pc++];
    const auto read=[&](size_t slot){return values[slot<inputCount?slot:frame.scratch+slot-inputCount];};
    if(n.op==Instruction::If){if(!n.expression->EvaluateIndexed(read))frame.pc=n.operand;}
    else if(n.op==Instruction::Jump)frame.pc=n.operand;
    else if(n.op==Instruction::Call)enter(n.operand);
    else if(n.op==Instruction::Let)values[frame.scratch+n.operand]=n.expression->EvaluateIndexed(read);
    else if(n.op==Instruction::Assign){
      auto value=n.expression->EvaluateIndexed(read);
      const auto& parameter=executable.slots[n.operand].parameter;
      if(parameter)parameter->Validate(value);
      values[n.operand]=value;
      if(!modified[n.operand]){
        modified[n.operand]=true;
        written.push_back(n.operand);
      }
      evaluateDerived();
    }
    else out.commands.emplace_back(n.op,executable.clips[n.operand]);
  }
  for(auto index:written){
    const auto& name=executable.slots[index].name;
    if(effective&&!base.count(name))throw std::out_of_range("assignment missing from base state");
    out.updates.insert_or_assign(name,values[index]);
  }
  return out;
}
} // namespace EiemControlProgram

#pragma once
#include "eiem_author_bone_animation.h"
#include "eiem_expression.h"
#include "eiem_control_render_rules.h"
#include "eiem_keys.h"
#include "eiem_rig_profile.h"
#include "eiem_contact_ik.h"
#include "eiem_chain_pose.h"
#include "eiem_pointer_interact.h"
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
    "true","false","if","else","elseif","endif","let","call","play","pause","stop",
    "min","max","clamp","lerp","abs","sqrt","smoothstep"
  };
  return reserved.count(name)!=0;
}
inline bool IsTrackPlane(const std::string& command){
  return StartsWord(command,"track")&&Trim(command.substr(5))=="plane";
}
inline bool IsSolveChainPose(const std::string& command){
  return StartsWord(command,"solve")&&Trim(command.substr(5))=="chain_pose";
}
inline bool IsPullPose(const std::string& command){
  return StartsWord(command,"pull");
}
inline bool IsLookAtPose(const std::string& command){
  return StartsWord(command,"look_at");
}
using PointerLookupFn = double (*)(void* user, const std::string& token);
struct InteractEventPayload {
  double x = 0.0, y = 0.0, z = 0.0, distance = 0.0, ratio = 0.0, stroke = 0.0;
};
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
  enum Op { Assign, Call, Play, Pause, Stop, If, Jump, Let, Gizmo, ConfirmPlacement, SnapGround, Place, TogglePlay, NextAction, PrevAction, StopChannel } op=Assign;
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
    return EvaluateWithPointer(values,nullptr,nullptr);
  }
  double EvaluateWithPointer(const EiemVariables& values,PointerLookupFn lookup,void* user)const{
    auto readName=[&](const std::string& name)->double{
      if(auto it=values.find(name);it!=values.end())return it->second;
      if(EiemPointerInteract::IsPointerOrInteractToken(name))return lookup?lookup(user,name):0.0;
      return values.at(name);
    };
    if(expression&&!expression->Indexed()){
      return expression->EvaluateWith([&](const EiemExpression& node){return readName(node.variable);});
    }
    return EvaluateIndexed([&](size_t slot){return readName(inputs[slot]);});
  }
};
struct Parameter {
  std::string id,variable,label,description,group,uiType;
  Type type=Type::Float;
  double initial=0,minimum=-(std::numeric_limits<double>::max)(),maximum=(std::numeric_limits<double>::max)(),softMin=0,softMax=1;
  bool exposed=false,persistent=false,retain=true,springDriven=false;
  Formula computed;
  bool IsReadOnly()const noexcept{return bool(computed)||springDriven;}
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
  bool expanded=false,alignRight=false;
  Expr visible,enabled;
  std::vector<std::string> options;
  std::string timeline,slot,stage,scope;
  bool showProfile=true,showSpeed=true,showCamera=true,showAudio=true,showMix=true,showFollow=true,grouped=false;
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
struct ClothColliderDef {
  enum class Shape { Capsule, Sphere } shape=Shape::Capsule;
  std::string id;
  bool twoBone=false;
  std::string bone,fallbackA,boneB,fallbackB;
  float radius=0.04f,endRadius=0.04f,span=0.f;
  float extendA=0.f,extendB=0.f;
  int32_t direction=1; // 0=X, 1=Y, 2=Z
  bool reverseDirection=false;
  bool alignedOnCenter=true;
  std::array<float,3> offset{0.f,0.f,0.f};
  std::array<float,3> rotation{0.f,0.f,0.f};
  bool operator==(const ClothColliderDef& o) const {
    return shape==o.shape&&id==o.id&&twoBone==o.twoBone&&
           bone==o.bone&&fallbackA==o.fallbackA&&boneB==o.boneB&&fallbackB==o.fallbackB&&
           radius==o.radius&&endRadius==o.endRadius&&span==o.span&&
           extendA==o.extendA&&extendB==o.extendB&&direction==o.direction&&
           reverseDirection==o.reverseDirection&&alignedOnCenter==o.alignedOnCenter&&
           offset==o.offset&&rotation==o.rotation;
  }
};
struct ClothProfile {
  float gravity=0,damping=.15f,animationPoseRatio=1;
  std::optional<float> radius;
  std::optional<float> angleRestoration;
  std::optional<ClothAngleLimit> angleLimit;
  ClothInertia inertia;
  std::optional<float> maxDistance;
  bool operator==(const ClothProfile& other) const {
    return gravity==other.gravity&&damping==other.damping&&animationPoseRatio==other.animationPoseRatio&&
           radius==other.radius&&
           angleRestoration==other.angleRestoration&&angleLimit==other.angleLimit&&inertia==other.inertia&&
           maxDistance==other.maxDistance;
  }
};
struct ClothProfileInputs {
  Expr gravity,damping,animationPoseRatio,radius,angleRestoration;
  Expr angleLimit,angleLimitStiffness;
  Expr worldInertia,localInertia,worldInertiaSmoothing,previewWorldInertia;
  Expr maxDistance,previewMaxDistance;
  std::vector<std::string> colliderRefs;
  int32_t colliderMode=1; // 1=Point, 2=Edge
  bool chain=false;
  int32_t chainDepth=0; // 0=unlimited when chain=true
  bool HasPreviewOverrides() const {return previewWorldInertia||previewMaxDistance;}
  ClothProfile Evaluate(const EiemVariables& values,bool preview=false,bool clampRuntime=false) const {
    const auto read=[&](const Expr& expr,double maximum,const char* field){
      const auto value=expr->Evaluate(values);
      if(clampRuntime){
        Check(std::isfinite(value),std::string("ClothProfile field non-finite: ")+field);
        return float(std::clamp(value,0.0,maximum));
      }
      Check(std::isfinite(value)&&value>=0&&value<=maximum,
            std::string("ClothProfile field outside supported range: ")+field);
      return float(value);
    };
    ClothProfile result{read(gravity,10,"gravity"),read(damping,1,"damping"),
                        read(animationPoseRatio,1,"animation_pose_ratio")};
    if(radius)result.radius=read(radius,1,"radius");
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
  bool usesRuntimeVars=false;
  bool requiresCustomAnimation=false;
  std::vector<ClothColliderDef> colliders;
  int32_t colliderMode=1;
  bool chain=false;
  int32_t chainDepth=0;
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
enum class BonePosePhase : uint8_t {
  Auto = 0,       // default backward-compatible policy (pre-cloth for cloth bones, both/auto for non-cloth)
  PreCloth = 1,   // strictly before game physics solving (feeds physics input, never overwrites post-cloth)
  PostCloth = 2,  // strictly after game physics solving (waits for CompleteMasterJob, overrides solved pose)
  Both = 3,       // runs both before physics (feeds input) and after physics (re-enforces solved pose)
};
inline BonePosePhase ParseBonePosePhase(const std::string& raw) {
  std::string s = Trim(raw);
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  if (s.empty() || s == "auto") return BonePosePhase::Auto;
  if (s == "pre_cloth" || s == "pre") return BonePosePhase::PreCloth;
  if (s == "post_cloth" || s == "post") return BonePosePhase::PostCloth;
  if (s == "both") return BonePosePhase::Both;
  Check(false, "invalid bone pose phase (expected auto, pre_cloth, post_cloth, or both): " + raw);
  return BonePosePhase::Auto;
}
struct BonePoseRule {
  using Values=std::array<double,BoneOutputs.size()>;
  using Limits=std::pair<double,double>;
  inline static constexpr Values Rest{0,0,0,0,1,1,1};
  std::string id,skeleton,source,target;
  EiemAuthorBoneAnimation::Axis sourceAxis,targetAxis;
  std::array<Limits,3> limits{};
  unsigned reads=0,writes=0;
  bool conditionUsesSource=false;
  BonePosePhase phase=BonePosePhase::Auto;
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
  uint8_t pointerTokenMask=0;  // bit 0 = mouse.*, bit 1 = interact.*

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
inline constexpr std::array<const char*,13> GlobalBoneInputs{
  "source.angle","source.position.x","source.position.y","source.position.z",
  "source.scale.x","source.scale.y","source.scale.z",
  "source2.angle","runtime.stage_active","runtime.custom_animation","target.authored_physics",
  "runtime.story_active","target.in_cloth_chain"};
struct ColliderCapsuleDef {
  std::string id;
  std::string group;
  bool singleBone=false;
  std::string boneA,fallbackA,boneB,fallbackB;
  EiemChainPose::CapsuleSpec spec;
  ClothColliderDef nativeDef;
};
struct ChainDriverDef {
  std::string id;
  std::string frameRoot,frameLeft,frameRight;
  std::string frameDownLeft,frameDownRight,frameUpRef;
  std::string frameFwdA,frameFwdB,frameFwdFallbackA,frameFwdFallbackB;
  std::string limbLeftA,limbLeftB,limbRightA,limbRightB;
  std::string secondaryLeftA,secondaryLeftB,secondaryRightA,secondaryRightB;
  EiemChainPose::DriverConfig cfg;
};
struct GlobalBonePoseRule {
  using Values=BonePoseRule::Values;
  using Limits=BonePoseRule::Limits;
  inline static constexpr Values Rest=BonePoseRule::Rest;
  struct ChainPoseConfig {
    std::vector<std::string> anchorBones;
    std::vector<std::string> stopAncestors;
    bool allowUnanchored=false;
    std::string scaleRefA,scaleRefB;
    float scaleRefLength=0.f;
    std::string scaleRefFallbackA,scaleRefFallbackB;
    float scaleRefFallbackLength=0.f;
    std::vector<std::string> driverIds;
    std::vector<std::string> colliderIds;
    bool groundEnabled=false;
    std::vector<std::string> groundFallbackBones;
    float groundFallbackDrop=0.05f;
    bool splitRadialHubs=true;
    bool skinnedOnly=true;
    float teleportResetDist=1.5f;
    int maxDepth=6;
    int colliderDepth=-1;
    bool postClothClamp=false;
    int minLinks=1;
    float minLength=0.f;
    bool clothOnly=false;
    Expr gravity,gravityRoot,gravityTip,gravityMaxAngle,preserveRestTilt;
    Expr driverWeight,frontLift,backLift,sideLift,leadIn,clearanceShift;
    Expr colliderScale,colliderMargin,groundOffset,ringCoupling;
    Expr maxAngle,childMaxAngle,smoothing,postSmoothing,maxAngularSpeed;
    std::vector<std::string> interactHandles;
    float interactRadius=0.30f;
    Expr interactStrength;
  };
  struct PullPoseConfig {
    enum class Mode : uint8_t { Rotate=0, Translate=1, Both=2 };
    std::string interactName;
    std::string chainRootPattern;
    Mode mode=Mode::Rotate;
    Expr weight,scale;
    float maxAngleDeg=35.f;
    float maxTranslate=0.20f;
  };
  struct LookAtPoseConfig {
    bool targetMouse=true;
    std::string interactName;
    Expr weight;
    float maxAngleDeg=25.f;
    float refDistance=1.8f;
    float smoothing=0.16f;
    std::array<float,3> forwardAxis{0.f,0.f,1.f};
    bool hasForwardAxis=false;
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
  bool requiresCustomAnimation=false;
  bool exactTarget=false;
  bool global=true;
  BonePosePhase phase=BonePosePhase::Auto;
  std::optional<EiemAuthorBoneAnimation::PlaneTrack> planeTrack;
  std::optional<ChainPoseConfig> chainPose;
  std::optional<PullPoseConfig> pullPose;
  std::optional<LookAtPoseConfig> lookAtPose;
  Expr influence;
  Expr condition;
  Block block;
  std::vector<std::string> parameters;
  uint8_t pointerTokenMask=0;  // bit 0 = mouse.*, bit 1 = interact.*

  static bool ConditionRequiresCustomAnim(const EiemExpression* node) noexcept {
    if(!node)return false;
    switch(node->op){
      case EiemExpression::Variable:
        return node->variable=="runtime.custom_animation"||node->variable=="runtime.stage_active";
      case EiemExpression::And:
        return ConditionRequiresCustomAnim(node->left.get())||ConditionRequiresCustomAnim(node->right.get());
      case EiemExpression::Or:
        return ConditionRequiresCustomAnim(node->left.get())&&ConditionRequiresCustomAnim(node->right.get());
      case EiemExpression::Truth:
        return ConditionRequiresCustomAnim(node->left.get());
      case EiemExpression::NotEqual:
        if(node->left&&node->right){
          if(node->right->op==EiemExpression::Number&&node->right->number==0.0)
            return ConditionRequiresCustomAnim(node->left.get());
          if(node->left->op==EiemExpression::Number&&node->left->number==0.0)
            return ConditionRequiresCustomAnim(node->right.get());
        }
        return false;
      case EiemExpression::Equal:
        if(node->left&&node->right){
          if(node->right->op==EiemExpression::Number&&node->right->number==1.0)
            return ConditionRequiresCustomAnim(node->left.get());
          if(node->left->op==EiemExpression::Number&&node->left->number==1.0)
            return ConditionRequiresCustomAnim(node->right.get());
        }
        return false;
      case EiemExpression::Greater:
        return node->left&&node->right&&node->right->op==EiemExpression::Number&&node->right->number>=0.0&&
               ConditionRequiresCustomAnim(node->left.get());
      case EiemExpression::GreaterEqual:
        return node->left&&node->right&&node->right->op==EiemExpression::Number&&node->right->number>0.0&&
               ConditionRequiresCustomAnim(node->left.get());
      default:
        return false;
    }
  }
  bool ReadsRotation() const {return planeTrack.has_value()||(reads&1);}
  bool ReadsPosition() const {return planeTrack.has_value()||(reads&0x0e);}
  bool ReadsScale() const {return (reads&0x70)!=0;}
  bool ReadsSource2() const {return (reads&0x80)!=0;}
  bool ReadsStageActive() const {return (reads&0x100)!=0;}
  bool ReadsCustomAnimation() const {return (reads&0x200)!=0;}
  bool ReadsTargetAuthoredPhysics() const {return (reads&0x400)!=0;}
  bool ReadsStoryActive() const {return (reads&0x800)!=0;}
  bool ReadsTargetInClothChain() const {return (reads&0x1000)!=0;}
  size_t InputCount() const {
    size_t count=0;
    for(size_t i=0;i<GlobalBoneInputs.size();++i)if(reads&(1u<<i))++count;
    return count;
  }
  static bool WildcardMatch(std::string_view text,std::string_view pat) noexcept {
    return EiemStringUtil::WildcardMatch(pat,text,true);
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
  size_t duration=0, eventOld=0, eventNew=0, eventVisible=0;
  size_t eventX=size_t(-1), eventY=size_t(-1), eventZ=size_t(-1);
  size_t eventDist=size_t(-1), eventRatio=size_t(-1), eventStroke=size_t(-1);
  std::vector<size_t> pointerSlots;
};
struct Program {
  struct Timeline {
    std::vector<std::string> clips;
    bool loop=false;
    std::string master;
    std::string label;
    std::string stage;
    std::map<std::string,std::string> slotClips; // ActorSlotId -> clip or Variant id
    std::string collection; // Optional author-defined INI collection/pack name for 2-level UI grouping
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
    Expr visible;
    bool global=false;
  };
  struct ActorSlot {
    enum class Role { Actor, Attach, Prop };
    std::string id,name,label,collection;
    std::string defaultSource="squad:0";
    Role role=Role::Actor;
    bool explicitRole=false;
    bool allowSquad=true,allowGame=true;
    std::vector<std::string> allowAuthor;
    std::array<float,3> offset{0.f,0.f,0.f};
    float yaw=0.f;
    std::string parentSlot,parentBone;
    Expr visible;
    std::map<std::string,std::string> gamePrefabs; // char_id -> logical .prefab path
    bool global=false;

    bool IsHumanActor() const noexcept { return role==Role::Actor; }
    bool IsAttachment() const noexcept { return role==Role::Attach; }
    bool IsProp() const noexcept { return role==Role::Prop; }
  };
  struct Stage {
    enum class Mode { Free, Replace } mode=Mode::Replace;
    enum class MissingLead { Wait, Spawn, Skip } missingLead=MissingLead::Wait;
    enum class StoryPolicy { KeepLive, Yield } inStory=StoryPolicy::KeepLive;
    std::string id,name,label,collection;
    std::string anchor="player";
    std::vector<std::string> slots;
    bool gizmo=true;
    bool gizmoAxes=true;
    bool autoGizmo=false;
    bool placementPreview=false;
    bool groundSnap=true;
    bool allowTransform=false;
    unsigned maxGroups=0; // 0 = unlimited; INI max_groups sets per-stage cap
    bool explicitMissingLead=false;
    bool explicitInStory=false;
    bool explicitAllowTransform=false;
    bool explicitAutoGizmo=false;
    bool explicitPlacementPreview=false;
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
    bool EffectiveAutoGizmo(bool isReplaceMode) const noexcept {
      if(!gizmo||!EffectiveAllowTransform(isReplaceMode))return false;
      return explicitAutoGizmo?autoGizmo:!isReplaceMode;
    }
    bool EffectivePlacementPreview(bool isReplaceMode) const noexcept {
      if(!EffectiveAutoGizmo(isReplaceMode))return false;
      return explicitPlacementPreview?placementPreview:false;
    }
  };
  struct ActorPool {
    std::string id,name,label;
    std::vector<std::string> prefer;
    std::vector<std::string> exclude;
    int priority=0;
    size_t order=0;
    bool global=false;
  };
  struct StageRule {
    std::string id,slot,overlay,whenText;
    std::set<std::string> stages,timelines;
    EiemContactIk::BlendMode blend=EiemContactIk::BlendMode::Override;
    std::array<float,3> offset{0.f,0.f,0.f};
    std::array<float,3> scale{1.f,1.f,1.f};
    float yaw=0.f;
    bool hasOffset=false,hasYaw=false,hasScale=false;
    Expr weight;
    std::shared_ptr<const EiemStageCondition::Condition> condition;
    int priority=0;
    size_t order=0;
  };
  struct ContactRule {
    enum class Mode { TwoBone, AimChain };
    enum class AnchorKind { Bone, Pelvis, Mouth, Palm, Chest };
    std::string id,sourceSlot,chainRoot,effector,targetSlot,targetBone,whenText;
    std::set<std::string> stages,timelines;
    Mode mode=Mode::TwoBone;
    AnchorKind targetAnchor=AnchorKind::Bone;
    std::array<float,3> offset{0.f,0.f,0.f},poleOffset{0.f,0.f,0.f};
    Expr offsetX,offsetY,offsetZ;
    float maxDistance=0.f,maxAngleDeg=65.f;
    bool hasPole=false,matchRotation=false;
    Expr weight;
    std::shared_ptr<const EiemStageCondition::Condition> condition;
    int priority=0;
    size_t order=0;
  };
  struct AnchorDef {
    std::string id;
    ContactRule::AnchorKind kind=ContactRule::AnchorKind::Bone;
    bool leftSide=false;
    std::vector<std::string> bones;
    bool global=false;
  };
  struct AudioBank {
    enum class Mode { Random, RandomNoRepeat, Sequence };
    std::string id, channel;
    Mode mode = Mode::RandomNoRepeat;
    std::vector<std::string> clips;
    bool global = false;
  };
  struct PartVisibilityEvent {
    std::string part, action;
    unsigned sources = AllSources;
  };
  struct AudioRule {
    std::string id, targetAudio;
    std::shared_ptr<const EiemRendererQuery::Expr> whenExpr, playingExpr, volumeExpr, pitchExpr, mutedExpr;
    int priority = 0;
    bool global = false;
  };
  unsigned scriptVersion=0;
  std::map<std::string,Parameter> parameters;
  std::map<std::string,Action> actions;
  std::vector<Event> events;
  std::map<std::string,std::vector<ParameterEvent>> parameterEvents;
  std::map<std::string,std::vector<PartVisibilityEvent>> partVisibilityEvents;
  std::map<std::string,EiemPointerInteract::InteractDef> interacts;
  std::vector<EiemPointerInteract::InteractEventBinding> interactEvents;
  std::vector<EiemPointerInteract::SpringDef> springs;
  std::set<std::string> externalInteracts;
  std::set<std::string> pointerInputs;
  bool usesPointer=false;
  bool usesMouseTokens=false;
  bool usesInteractTokens=false;
  bool usesLookAtMouse=false;
  bool hasMouseFaceRules=false;
  bool hasInteractFaceRules=false;
  std::map<std::string,AudioBank> audioBanks;
  std::vector<AudioRule> audioRules;
  std::vector<Binding> bindings;
  std::vector<EiemControlRenderRules::DissolveRule> dissolves;
  std::vector<EiemControlRenderRules::CharacterSurface> surfaces;
  std::vector<EiemControlRenderRules::RendererRule> rendererRules;
  std::vector<GlobalCloth> globalCloths;
  std::vector<FaceRule> faceRules;
  std::vector<BonePoseRule> bonePoses;
  std::vector<GlobalBonePoseRule> globalBonePoses;
  std::map<std::string,ColliderCapsuleDef> colliders;
  std::map<std::string,ChainDriverDef> chainDrivers;
  std::vector<EiemRigProfile::Rule> rigProfiles;
  std::map<std::string,Variant> variants;
  std::map<std::string,ActorPrefab> actorPrefabs;
  std::map<std::string,Expr> partVisible;
  std::map<std::string,ActorSlot> actorSlots;
  std::map<std::string,Stage> stages;
  std::vector<ActorPool> actorPools;
  std::vector<StageRule> stageRules;
  std::vector<ContactRule> contacts;
  std::map<std::string,AnchorDef> anchors;
  std::set<std::string> externalActorPrefabs;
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
  }
  for(const auto& section:sections)if(Starts(section.id,"Spring")){
    try{
      Check(p->scriptVersion>=3&&section.id.size()>6,"Spring requires script_version=3 and a named section");
      const auto& v=section.values;
      for(const auto& [k,val]:v)
        Check(k=="variable"||k=="input"||k=="stiffness"||k=="damping"||k=="default"||k=="initial"||
              k=="min"||k=="max"||k=="public"||k=="label"||k=="description"||k=="group",
              "unknown Spring field: "+k);
      Check(!(v.count("default")&&v.count("initial")),"Spring cannot set both default and initial");
      Check(v.count("variable")&&v.count("input"),"Spring requires variable and input");
      auto get=[&](const char* k,const std::string& fallback){auto f=v.find(k);return f==v.end()?fallback:f->second;};
      Parameter d;
      d.id=section.id;
      d.variable=v.at("variable");
      Check(EiemVariableName(d.variable)&&d.variable!="$dt","invalid Spring variable");
      d.type=Type::Float;
      d.springDriven=true;
      d.exposed=Boolean(get("public","false"));
      d.persistent=false;
      d.retain=false;
      d.label=get("label",d.variable);
      d.description=get("description","");
      d.group=get("group","");
      if(v.count("min"))d.minimum=Number(v.at("min"));
      if(v.count("max"))d.maximum=Number(v.at("max"));
      Check(d.minimum<=d.maximum,"invalid Spring range");
      d.initial=v.count("default")?Number(v.at("default")):(v.count("initial")?Number(v.at("initial")):0.0);
      d.Validate(d.initial);
      d.softMin=v.count("min")?d.minimum:0.0;
      d.softMax=v.count("max")?d.maximum:(std::max)(1.0,d.initial);
      Check(!defaults.count(d.variable),"Spring variable collides with existing variable: "+d.variable);
      defaults[d.variable]=d.initial;
      Check(p->parameters.emplace(d.variable,std::move(d)).second,"duplicate Spring variable");
    }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  }
  return p;
}
enum class BlockKind { Event, Bone, Binding };
using RuleFields=std::map<std::string,std::string>;
struct BoneAlias {std::string skeleton,path;std::optional<EiemAuthorBoneAnimation::Axis> axis;};
inline std::string Field(const RuleFields& fields,const char* name,const char* fallback=""){
  auto found=fields.find(name);return found==fields.end()?fallback:found->second;
}
inline void InjectPointerSymbols(EiemVariables& target,const std::string& text,unsigned scriptVersion,Program& p){
  if(scriptVersion<3)return;
  for(const char* mf:EiemPointerInteract::kMouseFieldNames)target.emplace(mf,0.0);
  for(const auto& [hid,def]:p.interacts){
    for(const char* suf:EiemPointerInteract::kInteractFieldSuffixes)
      target.emplace("interact."+def.name+"."+suf,0.0);
  }
  // Scan text for external global `interact.<Name>.<field>` tokens (validated strictly).
  for(size_t pos=text.find("interact.");pos!=std::string::npos;pos=text.find("interact.",pos+9)){
    if(pos>0&&(std::isalnum(static_cast<unsigned char>(text[pos-1]))||text[pos-1]=='_'||text[pos-1]=='.'||text[pos-1]=='$'))
      continue;
    size_t end=pos+9;
    while(end<text.size()){
      const unsigned char c=static_cast<unsigned char>(text[end]);
      if(std::isalnum(c)||c=='_'||c=='.')++end;
      else break;
    }
    const auto tok=text.substr(pos,end-pos);
    std::string hName;
    EiemPointerInteract::InteractField field{};
    if(EiemPointerInteract::SplitInteractToken(tok,hName,field)&&
       std::all_of(hName.begin(),hName.end(),[](unsigned char c){return std::isalnum(c)||c=='_';})){
      target.emplace(tok,0.0);
      const std::string fullId="Interact"+hName;
      if(!p.interacts.count(fullId))p.externalInteracts.insert(fullId);
    }
  }
}
inline void RecordUsedPointerSymbols(const Expr& e,Program& p){
  if(!e)return;
  e->VisitNodes([&](const EiemExpression& node){
    if(node.op==EiemExpression::Variable&&node.localSlot==size_t(-1)&&
       EiemPointerInteract::IsPointerOrInteractToken(node.variable)){
      p.pointerInputs.insert(node.variable);
      p.usesPointer=true;
      if(Starts(node.variable,"mouse."))p.usesMouseTokens=true;
      else if(Starts(node.variable,"interact."))p.usesInteractTokens=true;
    }
  });
}
inline void RecordUsedPointerSymbols(const Block& b,Program& p){
  for(const auto& step:b.code)RecordUsedPointerSymbols(step.expression,p);
}
#if defined(EIEM_SPLIT_TU_BUILD) && !defined(EIEM_IMPL_CORE_CONTROLS)
void PrepareDerived(Program& p);
EiemVariables Evaluate(const Program& p,EiemVariables values,
                       PointerLookupFn pointerLookup=nullptr,void* pointerUser=nullptr);
void PrepareExecutable(Program& p,const EiemVariables& defaults,const std::set<std::string>& clips);
Action ReadAction(Action a,const std::string& source,EiemVariables declared,
                  const std::set<std::string>& clips,unsigned scriptVersion=0,
                  BlockKind kind=BlockKind::Event,const std::string& bindingField={},
                  const std::string& guard={},bool elseTrue=false);
void AddBinding(Program& p,Binding b,EiemVariables& defaults);
RuleFields TransitionProfile(const RuleFields& values);
ClothProfileInputs ReadClothProfile(const RuleFields& fields,const EiemVariables& declared,const std::string& id,unsigned scriptVersion=0);
BoneAlias ReadBoneAlias(const RuleFields& fields,const std::map<std::string,const RuleFields*>& index);
void AddRule(Program& p,const std::string& id,const RuleFields& fields,
             const std::map<std::string,const RuleFields*>& index,
             const std::map<std::string,ClothProfileInputs>& clothProfiles,
             const std::map<std::string,BoneAlias>& bones,
             EiemVariables& defaults,const EiemVariables& declared,const std::set<std::string>& clips);
#else
#if defined(EIEM_SPLIT_TU_BUILD)
#define EIEM_CP_LINKAGE
#else
#define EIEM_CP_LINKAGE inline
#endif
EIEM_CP_LINKAGE void PrepareDerived(Program& p){
  std::map<std::string,size_t> count;std::map<std::string,std::vector<std::string>> users;
  for(const auto& row:p.parameters)if(row.second.computed){count[row.first]=0;for(const auto& dep:row.second.computed.Dependencies())if(p.parameters.count(dep)&&p.parameters.at(dep).computed){++count[row.first];users[dep].push_back(row.first);}}
  std::vector<std::string> ready;for(const auto& row:count)if(!row.second)ready.push_back(row.first);
  for(size_t i=0;i<ready.size();++i){p.derivedOrder.push_back(ready[i]);for(const auto& user:users[ready[i]])if(--count[user]==0)ready.push_back(user);}
  Check(ready.size()==count.size(),"computed parameter dependency cycle");
}
EIEM_CP_LINKAGE EiemVariables Evaluate(const Program& p,EiemVariables values,
                                       PointerLookupFn pointerLookup=nullptr,void* pointerUser=nullptr){
  for(const auto& name:p.derivedOrder){
    const auto& d=p.parameters.at(name);
    auto value=d.computed.EvaluateWithPointer(values,pointerLookup,pointerUser);
    d.Validate(value);
    values[name]=value;
  }
  return values;
}
EIEM_CP_LINKAGE void PrepareExecutable(Program& p,const EiemVariables& defaults,const std::set<std::string>& clips){
  if(p.actions.empty())return;
  auto& executable=p.executable;
  std::map<std::string,size_t> slots;
  for(const auto& row:defaults)slots.emplace(row.first,0);
  for(const auto& ptrName:p.pointerInputs)slots.emplace(ptrName,0);
  slots.emplace("$dt",0);
  if(p.scriptVersion){slots.emplace("event.old",0);slots.emplace("event.new",0);}
  if(p.scriptVersion>=3){
    slots.emplace("event.visible",0);
    if(!p.interactEvents.empty()){
      slots.emplace("event.x",0);slots.emplace("event.y",0);slots.emplace("event.z",0);
      slots.emplace("event.distance",0);slots.emplace("event.ratio",0);slots.emplace("event.stroke",0);
    }
  }
  for(auto& [name,index]:slots){
    index=executable.slots.size();
    auto parameter=p.parameters.find(name);
    Executable::Slot slot{name};
    if(parameter!=p.parameters.end())slot.parameter=parameter->second;
    executable.slots.push_back(std::move(slot));
    if(EiemPointerInteract::IsPointerOrInteractToken(name))executable.pointerSlots.push_back(index);
  }
  executable.duration=slots.at("$dt");
  if(p.scriptVersion){executable.eventOld=slots.at("event.old");executable.eventNew=slots.at("event.new");}
  if(p.scriptVersion>=3){
    executable.eventVisible=slots.at("event.visible");
    if(!p.interactEvents.empty()){
      executable.eventX=slots.at("event.x");executable.eventY=slots.at("event.y");executable.eventZ=slots.at("event.z");
      executable.eventDist=slots.at("event.distance");executable.eventRatio=slots.at("event.ratio");executable.eventStroke=slots.at("event.stroke");
    }
  }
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
  std::set<std::string> allClips=clips;
  for(const auto& row:p.actions)for(const auto& instruction:row.second.code){
    if(instruction.target=="active"&&
       (instruction.op==Instruction::Gizmo||instruction.op==Instruction::ConfirmPlacement||
        instruction.op==Instruction::SnapGround||instruction.op==Instruction::TogglePlay||
        instruction.op==Instruction::NextAction||instruction.op==Instruction::PrevAction))
      allClips.insert(instruction.target);
    else if(instruction.op==Instruction::StopChannel||
            ((instruction.op==Instruction::Play||instruction.op==Instruction::Stop)&&instruction.target.find('?')!=std::string::npos))
      allClips.insert(instruction.target);
  }
  executable.clips.assign(allClips.begin(),allClips.end());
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
      else if(instruction.op==Instruction::Play||instruction.op==Instruction::Pause||instruction.op==Instruction::Stop||
              instruction.op==Instruction::StopChannel||
              instruction.op==Instruction::Gizmo||instruction.op==Instruction::ConfirmPlacement||
              instruction.op==Instruction::SnapGround||instruction.op==Instruction::Place||
              instruction.op==Instruction::TogglePlay||instruction.op==Instruction::NextAction||
              instruction.op==Instruction::PrevAction)
        operand=size_t(std::lower_bound(executable.clips.begin(),executable.clips.end(),instruction.target)-executable.clips.begin());
      if(instruction.expression)instruction.expression->CompileSlots(index);
      action.steps.push_back({instruction.op,operand,instruction.expression});
    }
  }
}
EIEM_CP_LINKAGE Action ReadAction(Action a,const std::string& source,EiemVariables declared,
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
        else if(StartsWord(line,"call")||StartsWord(line,"play")||StartsWord(line,"pause")||StartsWord(line,"stop")||
                StartsWord(line,"stop_channel")||
                StartsWord(line,"gizmo")||StartsWord(line,"confirm_placement")||StartsWord(line,"snap_ground")||StartsWord(line,"place")||
                StartsWord(line,"toggle_play")||StartsWord(line,"next_action")||StartsWord(line,"prev_action")){
          Check(kind==BlockKind::Event,n.where+": commands require an event action");
          auto at=line.find_first_of(" \t");
          Check(at!=line.npos,n.where+": command requires a target");
          auto op=line.substr(0,at);auto rest=Trim(line.substr(at+1));
          if(op=="call")n.op=Instruction::Call;
          else if(op=="play")n.op=Instruction::Play;
          else if(op=="pause")n.op=Instruction::Pause;
          else if(op=="stop")n.op=Instruction::Stop;
          else if(op=="stop_channel"){
            Check(scriptVersion>=3,n.where+": stop_channel requires script_version=3");
            n.op=Instruction::StopChannel;
          }
          else{
            Check(scriptVersion>=3,n.where+": "+op+" requires script_version=3");
            n.op=op=="gizmo"?Instruction::Gizmo:op=="confirm_placement"?Instruction::ConfirmPlacement:
                 op=="snap_ground"?Instruction::SnapGround:op=="place"?Instruction::Place:
                 op=="toggle_play"?Instruction::TogglePlay:op=="next_action"?Instruction::NextAction:
                 Instruction::PrevAction;
          }
          // Parse optional inline audio arguments (e.g. `play AudioHit volume=0.8 pitch=1.1` / `stop AudioBgm fade=0.5` / `stop_channel sfx fade=0.3`).
          auto sp=rest.find_first_of(" \t");
          std::string baseTarget=(sp==rest.npos)?rest:rest.substr(0,sp);
          std::string encodedArgs;
          if(sp!=rest.npos){
            Check(scriptVersion>=3&&(n.op==Instruction::Play||n.op==Instruction::Stop||n.op==Instruction::StopChannel),
                  n.where+": inline arguments are only supported on play/stop/stop_channel in script_version=3");
            std::istringstream argStream(rest.substr(sp+1));
            std::string tok;
            while(argStream>>tok){
              auto eq=tok.find('=');
              Check(eq!=tok.npos&&eq>0&&eq+1<tok.size(),n.where+": invalid inline argument: "+tok);
              auto ak=tok.substr(0,eq),av=tok.substr(eq+1);
              const double num=Number(av);
              if(ak=="volume"){
                Check(n.op==Instruction::Play&&num>=0.0&&num<=2.0,n.where+": volume must be in 0..2");
              }else if(ak=="pitch"){
                Check(n.op==Instruction::Play&&num>=0.25&&num<=4.0,n.where+": pitch must be in 0.25..4");
              }else if(ak=="fade"){
                Check((n.op==Instruction::Stop||n.op==Instruction::StopChannel)&&num>=0.0&&num<=30.0,
                      n.where+": fade must be in 0..30");
              }else{
                Check(false,n.where+": unsupported inline audio argument: "+ak);
              }
              if(!encodedArgs.empty())encodedArgs.push_back('&');
              encodedArgs+=ak+"="+av;
            }
          }
          n.target=encodedArgs.empty()?baseTarget:(baseTarget+"?"+encodedArgs);
          if(n.op==Instruction::StopChannel){
            Check(baseTarget=="sfx"||baseTarget=="bgm"||baseTarget=="voice"||baseTarget=="timeline"||baseTarget=="all",
                  n.where+": stop_channel expects sfx, bgm, voice, timeline, or all: "+baseTarget);
          }else{
            const bool allowActive=(n.op==Instruction::Gizmo||n.op==Instruction::ConfirmPlacement||
                                    n.op==Instruction::SnapGround||n.op==Instruction::TogglePlay||
                                    n.op==Instruction::NextAction||n.op==Instruction::PrevAction);
            if(n.op!=Instruction::Call)
              Check((allowActive&&baseTarget=="active")||clips.count(baseTarget),
                    n.where+": playback or stage target absent: "+baseTarget);
          }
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
EIEM_CP_LINKAGE void AddBinding(Program& p,Binding b,EiemVariables& defaults){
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
          auto exprVars=defaults;
          InjectPointerSymbols(exprVars,b.source,p.scriptVersion,p);
          b.value=Expression(b.source,exprVars,b.id,p.scriptVersion>=2);
          b.value.IndexExpression();
        }
        if(b.value.expression)RecordUsedPointerSymbols(b.value.expression,p);
        if(b.value.block)RecordUsedPointerSymbols(*b.value.block,p);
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
EIEM_CP_LINKAGE RuleFields TransitionProfile(const RuleFields& values){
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
EIEM_CP_LINKAGE ClothProfileInputs ReadClothProfile(const RuleFields& fields,const EiemVariables& declared,const std::string& id,unsigned scriptVersion=0){
  for(const auto& row:fields)
    Check(row.first=="gravity"||row.first=="damping"||row.first=="animation_pose_ratio"||
          row.first=="radius"||row.first=="angle_restoration"||
          row.first=="angle_limit"||row.first=="angle_limit_stiffness"||
          row.first=="world_inertia"||row.first=="local_inertia"||row.first=="world_inertia_smoothing"||
          row.first=="preview_world_inertia"||row.first=="max_distance"||row.first=="preview_max_distance"||
          row.first=="colliders"||row.first=="collider_mode"||
          row.first=="chain"||row.first=="chain_depth",
          "unknown ClothProfile field: "+row.first);
  const bool hasLimit=fields.count("angle_limit")!=0;
  Check(hasLimit||!fields.count("angle_limit_stiffness"),"angle_limit_stiffness requires angle_limit");
  const auto read=[&](const char* field,const char* fallback){
    return Expression(Field(fields,field,fallback),declared,id+"."+field,scriptVersion>=2);
  };
  const auto optional=[&](const char* field){return fields.count(field)?read(field,""):Expr{};};
  std::vector<std::string> colliderRefs;
  if(fields.count("colliders")&&!Trim(fields.at("colliders")).empty()){
    colliderRefs=EiemControlRenderRules::List(fields.at("colliders"));
  }
  int32_t colliderMode=1;
  if(fields.count("collider_mode")&&!Trim(fields.at("collider_mode")).empty()){
    std::string mode=Trim(fields.at("collider_mode"));
    std::transform(mode.begin(),mode.end(),mode.begin(),[](unsigned char c){return char(std::tolower(c));});
    if(mode=="point")colliderMode=1;
    else if(mode=="edge")colliderMode=2;
    else Check(false,"ClothProfile collider_mode must be point or edge: "+mode);
  }
  bool chain=false;
  const bool hasChainField=fields.count("chain")&&!Trim(fields.at("chain")).empty();
  if(hasChainField){
    std::string raw=Trim(fields.at("chain"));
    std::transform(raw.begin(),raw.end(),raw.begin(),[](unsigned char c){return char(std::tolower(c));});
    chain=Boolean(raw);
  }
  int32_t chainDepth=0;
  if(fields.count("chain_depth")&&!Trim(fields.at("chain_depth")).empty()){
    const double d=Number(Trim(fields.at("chain_depth")));
    Check(std::isfinite(d)&&d==std::trunc(d)&&d>=0&&d<=32,"ClothProfile chain_depth must be an integer between 0 and 32");
    chainDepth=int32_t(d);
    Check(!(hasChainField&&!chain&&chainDepth>0),"ClothProfile cannot set chain=false with chain_depth > 0");
    if(chainDepth>0)chain=true;
  }
  return {read("gravity","0"),read("damping","0.15"),read("animation_pose_ratio","1"),
          optional("radius"),optional("angle_restoration"),optional("angle_limit"),
          hasLimit?read("angle_limit_stiffness","0.5"):Expr{},
          optional("world_inertia"),optional("local_inertia"),optional("world_inertia_smoothing"),
          optional("preview_world_inertia"),optional("max_distance"),optional("preview_max_distance"),
          std::move(colliderRefs),colliderMode,chain,chainDepth};
}
inline EiemAuthorBoneAnimation::Axis UnitBoneAxis(EiemAuthorBoneAnimation::Axis axis){
  const double length=std::hypot(double(axis[0]),double(axis[1]),double(axis[2]));
  Check(length>0,"Bone axis cannot be zero");
  for(auto& component:axis)component=float(component/length);
  return axis;
}
EIEM_CP_LINKAGE BoneAlias ReadBoneAlias(const RuleFields& fields,const std::map<std::string,const RuleFields*>& index){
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
  auto condition=Field(fields,"when","true");
  std::replace(condition.begin(),condition.end(),'\n',' ');
  InjectPointerSymbols(inputs,condition,p.scriptVersion,p);
  InjectPointerSymbols(inputs,command,p.scriptVersion,p);
  if(fields.count("plane.influence"))InjectPointerSymbols(inputs,fields.at("plane.influence"),p.scriptVersion,p);
  BonePoseRule rule;
  rule.id=id;rule.skeleton=source.skeleton;rule.source=source.path;rule.target=target.path;
  if(fields.count("phase"))rule.phase=ParseBonePosePhase(fields.at("phase"));
  rule.sourceAxis=source.axis.value_or(EiemAuthorBoneAnimation::Axis{});
  rule.targetAxis=target.axis.value_or(EiemAuthorBoneAnimation::Axis{});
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
    if(EiemPointerInteract::IsPointerOrInteractToken(parameter)){
      if(Starts(parameter,"mouse."))rule.pointerTokenMask|=1u;
      else if(Starts(parameter,"interact."))rule.pointerTokenMask|=2u;
    }
  }
  rule.condition->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});
  if(rule.influence)rule.influence->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});
  CompileBlock(rule.block,slots.size(),[&](const std::string& name){return slots.at(name);});
  RecordUsedPointerSymbols(rule.condition,p);
  RecordUsedPointerSymbols(rule.influence,p);
  RecordUsedPointerSymbols(rule.block,p);
  p.bonePoses.push_back(std::move(rule));
}
inline std::vector<std::pair<std::string,std::string>> ParseInlineKeyValueOptions(const std::string& rawRest,const char* what){
  std::vector<std::pair<std::string,std::string>> out;
  const std::string s=Trim(rawRest);
  if(s.empty())return out;
  struct Header {size_t keyStart;size_t eqPos;std::string key;};
  std::vector<Header> headers;
  int parenDepth=0;
  for(size_t i=0;i<s.size();++i){
    const char ch=s[i];
    if(ch=='('){++parenDepth;continue;}
    if(ch==')'){Check(parenDepth>0,std::string("unmatched ')' in ")+what+" options: "+s);--parenDepth;continue;}
    if(parenDepth!=0)continue;
    if(i>0&&!std::isspace(static_cast<unsigned char>(s[i-1])))continue;
    const unsigned char c0=static_cast<unsigned char>(ch);
    if(!std::isalpha(c0)&&ch!='_')continue;
    size_t k=i+1;
    while(k<s.size()&&(std::isalnum(static_cast<unsigned char>(s[k]))||s[k]=='_'))++k;
    if(k<s.size()&&s[k]=='='&&(k+1>=s.size()||s[k+1]!='=')){
      headers.push_back({i,k,s.substr(i,k-i)});
      i=k;
    }
  }
  Check(parenDepth==0,std::string("unclosed '(' in ")+what+" options: "+s);
  Check(!headers.empty()&&headers.front().keyStart==0,std::string("invalid ")+what+" option: "+s);
  for(size_t hi=0;hi<headers.size();++hi){
    const size_t valStart=headers[hi].eqPos+1;
    const size_t valEnd=(hi+1<headers.size())?headers[hi+1].keyStart:s.size();
    const std::string val=Trim(s.substr(valStart,valEnd-valStart));
    Check(!val.empty(),std::string("invalid ")+what+" option: "+headers[hi].key+"=");
    out.emplace_back(headers[hi].key,val);
  }
  return out;
}
inline void AddGlobalBonePose(Program& p,const std::string& id,const RuleFields& fields,const EiemVariables& declared,bool isGlobal=true){
  Check(p.scriptVersion>=3,"global bone pose requires script_version=3");
  Check(p.globalBonePoses.size()<256,"too many global bone pose rules");
  for(const auto& [name,value]:fields)
    Check(name=="scope"||name=="target"||name=="priority"||name=="phase"||name=="match.source"||name=="match.source2"||
          name=="match.target"||name=="exclude.target"||name=="match.character"||
          name=="source.axis"||name=="source2.axis"||
          name=="target.axis"||name=="when"||name=="limits"||name=="limits.position"||name=="limits.scale"||
          name=="do"||name=="plane.direction"||name=="plane.point"||name=="plane.offset"||
          name=="plane.influence"||name=="plane.rotation_limits"||
          name=="pull.chain_root"||name=="pull.mode"||name=="pull.weight"||name=="pull.scale"||name=="pull.max_angle"||name=="pull.max_translate"||
          name=="look.weight"||name=="look.max_angle"||name=="look.smoothing"||name=="look.distance"||name=="look.forward"||
          name=="chain.max_depth"||name=="chain.min_links"||name=="chain.min_length"||
          name=="chain.cloth_only"||name=="chain.anchor_bones"||name=="chain.stop_ancestors"||
          name=="chain.allow_unanchored"||name=="chain.scale_ref"||name=="chain.scale_ref_fallback"||
          name=="chain.drivers"||name=="chain.colliders"||
          name=="chain.interact"||name=="chain.interact_radius"||name=="chain.interact_strength"||
          name=="chain.ground"||name=="chain.ground_fallback_bones"||name=="chain.ground_fallback_drop"||
          name=="chain.split_radial_hubs"||name=="chain.skinned_only"||name=="chain.teleport_reset"||
          name=="chain.gravity"||name=="chain.gravity_root"||name=="chain.gravity_tip"||
          name=="chain.gravity_max_angle"||name=="chain.preserve_rest_tilt"||
          name=="chain.driver_weight"||name=="chain.front_lift"||name=="chain.back_lift"||
          name=="chain.side_lift"||name=="chain.lead_in"||name=="chain.clearance_shift"||
          name=="chain.collider_scale"||name=="chain.collider_margin"||name=="chain.ground_offset"||
          name=="chain.ring_coupling"||name=="chain.max_angle"||name=="chain.child_max_angle"||
          name=="chain.smoothing"||name=="chain.post_smoothing"||name=="chain.max_angular_speed"||
          name=="chain.collider_depth"||name=="chain.post_cloth_clamp",
          "unknown global bone pose Rule field: "+name);
  Check(fields.count("match.target")&&fields.count("do"),"global bone pose requires match.target and do");
  const auto command=Trim(fields.at("do"));
  const bool isChainPose=IsSolveChainPose(command);
  const bool isPullPose=IsPullPose(command);
  const bool isLookAtPose=IsLookAtPose(command);
  if(!isChainPose&&!isPullPose&&!isLookAtPose)Check(fields.count("match.source"),"global bone pose requires match.source");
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
  rule.global=isGlobal;
  rule.priority=EiemControlRenderRules::Priority(Field(fields,"priority","0"));
  if(fields.count("phase"))rule.phase=ParseBonePosePhase(fields.at("phase"));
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
  InjectPointerSymbols(inputs,condition,p.scriptVersion,p);
  InjectPointerSymbols(inputs,command,p.scriptVersion,p);
  for(const auto& [fk,fv]:fields)if(Starts(fk,"chain.")||Starts(fk,"pull.")||Starts(fk,"look.")||Starts(fk,"plane."))
    InjectPointerSymbols(inputs,fv,p.scriptVersion,p);
  rule.condition=Expression(condition,inputs,id,true);
  if(isChainPose){
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){
            return Starts(entry.first,"plane.")||Starts(entry.first,"pull.")||Starts(entry.first,"look.");
          }),
          "plane/pull/look fields cannot be used with do=solve chain_pose");
    Check(!fields.count("limits")&&!fields.count("limits.position")&&!fields.count("limits.scale"),
          "chain_pose uses chain.max_angle instead of limits");
    GlobalBonePoseRule::ChainPoseConfig cfg;
    if(fields.count("chain.anchor_bones")&&!Trim(fields.at("chain.anchor_bones")).empty()){
      std::set<std::string> uniq;
      for(const auto& raw:EiemControlRenderRules::List(fields.at("chain.anchor_bones"))){
        auto pat=normBonePat(raw);
        if(uniq.insert(pat).second)cfg.anchorBones.push_back(std::move(pat));
      }
    }
    if(fields.count("chain.stop_ancestors")&&!Trim(fields.at("chain.stop_ancestors")).empty()){
      std::set<std::string> uniq;
      for(const auto& raw:EiemControlRenderRules::List(fields.at("chain.stop_ancestors"))){
        auto pat=normBonePat(raw);
        if(uniq.insert(pat).second)cfg.stopAncestors.push_back(std::move(pat));
      }
    }
    if(fields.count("chain.allow_unanchored"))cfg.allowUnanchored=Boolean(fields.at("chain.allow_unanchored"));
    auto parseScaleRef=[&](const char* key,std::string& a,std::string& b,float& refLen){
      if(!fields.count(key)||Trim(fields.at(key)).empty())return;
      const auto items=EiemControlRenderRules::List(fields.at(key));
      Check(items.size()==3,std::string(key)+" requires boneA, boneB, refLength");
      a=normBonePat(items[0]);
      b=normBonePat(items[1]);
      const double rl=Number(items[2]);
      Check(rl>0.01&&rl<=10.0,std::string(key)+" refLength must be in (0.01, 10]");
      refLen=float(rl);
    };
    parseScaleRef("chain.scale_ref",cfg.scaleRefA,cfg.scaleRefB,cfg.scaleRefLength);
    parseScaleRef("chain.scale_ref_fallback",cfg.scaleRefFallbackA,cfg.scaleRefFallbackB,cfg.scaleRefFallbackLength);
    if(fields.count("chain.max_depth")){
      const int d=int(std::llround(Number(fields.at("chain.max_depth"))));
      Check(d>=1&&d<=12,"chain.max_depth must be between 1 and 12");
      cfg.maxDepth=d;
    }
    if(fields.count("chain.min_links")){
      const int m=int(std::llround(Number(fields.at("chain.min_links"))));
      Check(m>=1&&m<=8,"chain.min_links must be between 1 and 8");
      cfg.minLinks=m;
    }
    if(fields.count("chain.min_length")){
      const double ml=Number(fields.at("chain.min_length"));
      Check(ml>=0.0&&ml<=2.0,"chain.min_length must be between 0 and 2 meters");
      cfg.minLength=float(ml);
    }
    if(fields.count("chain.cloth_only"))cfg.clothOnly=Boolean(fields.at("chain.cloth_only"));
    if(fields.count("chain.ground"))cfg.groundEnabled=Boolean(fields.at("chain.ground"));
    if(fields.count("chain.ground_fallback_bones")&&!Trim(fields.at("chain.ground_fallback_bones")).empty()){
      std::set<std::string> uniq;
      for(const auto& raw:EiemControlRenderRules::List(fields.at("chain.ground_fallback_bones"))){
        auto pat=normBonePat(raw);
        if(uniq.insert(pat).second)cfg.groundFallbackBones.push_back(std::move(pat));
      }
    }
    if(fields.count("chain.ground_fallback_drop")){
      const double drop=Number(fields.at("chain.ground_fallback_drop"));
      Check(drop>=0.0&&drop<=1.0,"chain.ground_fallback_drop must be between 0 and 1 meter");
      cfg.groundFallbackDrop=float(drop);
    }
    if(fields.count("chain.split_radial_hubs"))cfg.splitRadialHubs=Boolean(fields.at("chain.split_radial_hubs"));
    if(fields.count("chain.skinned_only"))cfg.skinnedOnly=Boolean(fields.at("chain.skinned_only"));
    if(fields.count("chain.teleport_reset")){
      const double tr=Number(fields.at("chain.teleport_reset"));
      Check(tr>=0.0&&tr<=100.0,"chain.teleport_reset must be between 0 and 100 meters");
      cfg.teleportResetDist=float(tr);
    }
    auto lowerToken=[](std::string s){
      s=Trim(s);
      std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return char(std::tolower(c));});
      return s;
    };
    if(fields.count("chain.drivers")&&!Trim(fields.at("chain.drivers")).empty()){
      std::set<std::string> uniq;
      for(const auto& raw:EiemControlRenderRules::List(fields.at("chain.drivers"))){
        const auto tok=lowerToken(raw);
        if(tok=="none"||tok=="off")continue;
        Check(p.chainDrivers.count(raw),"chain.drivers references undeclared ChainDriver section: "+raw);
        if(uniq.insert(raw).second){
          Check(cfg.driverIds.size()<EiemChainPose::kMaxDrivers,"chain.drivers exceeds maximum driver count");
          cfg.driverIds.push_back(raw);
        }
      }
    }
    if(fields.count("chain.colliders")&&!Trim(fields.at("chain.colliders")).empty()){
      std::set<std::string> uniq;
      for(const auto& raw:EiemControlRenderRules::List(fields.at("chain.colliders"))){
        const auto tok=lowerToken(raw);
        if(tok=="none"||tok=="off")continue;
        if(p.colliders.count(raw)){
          Check(!p.colliders.at(raw).singleBone,"chain.colliders requires two-bone Collider (bone_a + bone_b): "+raw);
          if(uniq.insert(raw).second){
            Check(cfg.colliderIds.size()<EiemChainPose::kMaxCapsules,"chain.colliders exceeds maximum capsule count");
            cfg.colliderIds.push_back(raw);
          }
          continue;
        }
        bool matchedGroup=false;
        for(const auto& [cid,cdef]:p.colliders){
          if(cdef.singleBone)continue;
          if(tok=="all"||(!cdef.group.empty()&&cdef.group==tok)){
            matchedGroup=true;
            if(uniq.insert(cid).second){
              Check(cfg.colliderIds.size()<EiemChainPose::kMaxCapsules,"chain.colliders exceeds maximum capsule count");
              cfg.colliderIds.push_back(cid);
            }
          }
        }
        Check(matchedGroup,"chain.colliders references undeclared Collider or group: "+raw);
      }
    }
    auto chExpr=[&](const char* key,const char* fallback){
      return Expression(Field(fields,key,fallback),inputs,id+"."+key,true);
    };
    cfg.gravity=chExpr("chain.gravity","0.55");
    cfg.gravityRoot=chExpr("chain.gravity_root","0.15");
    cfg.gravityTip=chExpr("chain.gravity_tip","0.85");
    cfg.gravityMaxAngle=chExpr("chain.gravity_max_angle","85");
    cfg.preserveRestTilt=chExpr("chain.preserve_rest_tilt","1");
    cfg.driverWeight=chExpr("chain.driver_weight","0.85");
    cfg.frontLift=chExpr("chain.front_lift","1");
    cfg.backLift=chExpr("chain.back_lift","1");
    cfg.sideLift=chExpr("chain.side_lift","0.85");
    cfg.leadIn=chExpr("chain.lead_in","6");
    cfg.clearanceShift=chExpr("chain.clearance_shift","0");
    cfg.colliderScale=chExpr("chain.collider_scale","0.95");
    cfg.colliderMargin=chExpr("chain.collider_margin","0.018");
    cfg.groundOffset=chExpr("chain.ground_offset","0.025");
    cfg.ringCoupling=chExpr("chain.ring_coupling","0");
    cfg.maxAngle=chExpr("chain.max_angle","88");
    cfg.childMaxAngle=chExpr("chain.child_max_angle","65");
    cfg.smoothing=chExpr("chain.smoothing","0.16");
    cfg.postSmoothing=chExpr("chain.post_smoothing","0");
    cfg.maxAngularSpeed=chExpr("chain.max_angular_speed","0");
    if(fields.count("chain.collider_depth")){
      const double cd=Number(fields.at("chain.collider_depth"));
      Check(cd>=-1.0&&cd<=16.0&&std::floor(cd)==cd,"chain.collider_depth must be an integer in [-1, 16]");
      cfg.colliderDepth=int(cd);
    }
    if(fields.count("chain.post_cloth_clamp"))cfg.postClothClamp=Boolean(fields.at("chain.post_cloth_clamp"));
    Check(!(rule.phase==BonePosePhase::PreCloth&&cfg.postClothClamp),
          "phase=pre_cloth conflicts with chain.post_cloth_clamp=true (use phase=auto or phase=both)");
    if(fields.count("chain.interact")&&!Trim(fields.at("chain.interact")).empty()){
      std::set<std::string> uniqH;
      for(const auto& raw:EiemControlRenderRules::List(fields.at("chain.interact"))){
        std::string tok=Trim(raw);
        if(Starts(tok,"interact."))tok=tok.substr(9);
        else if(Starts(tok,"Interact")&&tok.size()>8)tok=tok.substr(8);
        Check(!tok.empty()&&std::all_of(tok.begin(),tok.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}),
              "invalid chain.interact handle name: "+raw);
        if(uniqH.insert(tok).second){
          Check(cfg.interactHandles.size()<8,"chain.interact supports at most 8 Interact handles");
          cfg.interactHandles.push_back(tok);
          const std::string fullId="Interact"+tok;
          if(!p.interacts.count(fullId))p.externalInteracts.insert(fullId);
        }
      }
      if(!cfg.interactHandles.empty()){p.usesPointer=true;p.usesInteractTokens=true;}
    }
    if(fields.count("chain.interact_radius")){
      const double ir=Number(fields.at("chain.interact_radius"));
      Check(ir>=0.05&&ir<=3.0,"chain.interact_radius must be in [0.05, 3.0]");
      cfg.interactRadius=float(ir);
    }
    cfg.interactStrength=chExpr("chain.interact_strength","1");
    rule.chainPose=std::move(cfg);
  }else if(isPullPose){
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){return Starts(entry.first,"plane.")||Starts(entry.first,"chain.")||Starts(entry.first,"look.");}),
          "pull rule cannot mix plane/chain/look fields");
    GlobalBonePoseRule::PullPoseConfig cfg;
    std::istringstream ss(Trim(command.substr(4)));
    std::string handleTok;
    Check(bool(ss>>handleTok),"pull requires interact.<Name> or Interact<Name>");
    if(Starts(handleTok,"interact."))handleTok=handleTok.substr(9);
    else if(Starts(handleTok,"Interact")&&handleTok.size()>8)handleTok=handleTok.substr(8);
    Check(!handleTok.empty()&&std::all_of(handleTok.begin(),handleTok.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}),
          "invalid pull interact target: "+handleTok);
    cfg.interactName=handleTok;
    if(!p.interacts.count("Interact"+handleTok))p.externalInteracts.insert("Interact"+handleTok);
    std::string weightText=Field(fields,"pull.weight","1"), scaleText=Field(fields,"pull.scale","1");
    if(fields.count("pull.chain_root")&&!Trim(fields.at("pull.chain_root")).empty())
      cfg.chainRootPattern=normBonePat(fields.at("pull.chain_root"));
    if(fields.count("pull.mode")){
      const auto av=Trim(fields.at("pull.mode"));
      if(av=="rotate")cfg.mode=GlobalBonePoseRule::PullPoseConfig::Mode::Rotate;
      else if(av=="translate")cfg.mode=GlobalBonePoseRule::PullPoseConfig::Mode::Translate;
      else if(av=="both")cfg.mode=GlobalBonePoseRule::PullPoseConfig::Mode::Both;
      else Check(false,"pull.mode must be rotate, translate, or both: "+av);
    }
    if(fields.count("pull.max_angle")){
      const double ma=Number(fields.at("pull.max_angle"));
      Check(ma>0.0&&ma<=180.0,"pull.max_angle must be in (0, 180]");
      cfg.maxAngleDeg=float(ma);
    }
    if(fields.count("pull.max_translate")){
      const double mt=Number(fields.at("pull.max_translate"));
      Check(mt>=0.0&&mt<=2.0,"pull.max_translate must be in [0, 2]");
      cfg.maxTranslate=float(mt);
    }
    std::string restPullOpts;
    std::getline(ss,restPullOpts,'\0');
    for(const auto& [ak,av]:ParseInlineKeyValueOptions(restPullOpts,"pull")){
      if(ak=="weight")weightText=av;
      else if(ak=="max_angle"){
        const double ma=Number(av);
        Check(ma>0.0&&ma<=180.0,"pull max_angle must be in (0, 180]");
        cfg.maxAngleDeg=float(ma);
      }else if(ak=="max_translate"){
        const double mt=Number(av);
        Check(mt>=0.0&&mt<=2.0,"pull max_translate must be in [0, 2]");
        cfg.maxTranslate=float(mt);
      }else if(ak=="scale")scaleText=av;
      else if(ak=="mode"){
        if(av=="rotate")cfg.mode=GlobalBonePoseRule::PullPoseConfig::Mode::Rotate;
        else if(av=="translate")cfg.mode=GlobalBonePoseRule::PullPoseConfig::Mode::Translate;
        else if(av=="both")cfg.mode=GlobalBonePoseRule::PullPoseConfig::Mode::Both;
        else Check(false,"pull mode must be rotate, translate, or both: "+av);
      }else Check(false,"unknown pull option: "+ak);
    }
    InjectPointerSymbols(inputs,weightText,p.scriptVersion,p);
    InjectPointerSymbols(inputs,scaleText,p.scriptVersion,p);
    cfg.weight=Expression(weightText,inputs,id+".pull.weight",true);
    cfg.scale=Expression(scaleText,inputs,id+".pull.scale",true);
    rule.pullPose=std::move(cfg);
    p.usesPointer=true;
    p.usesInteractTokens=true;
  }else if(isLookAtPose){
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){return Starts(entry.first,"plane.")||Starts(entry.first,"chain.")||Starts(entry.first,"pull.");}),
          "look_at rule cannot mix plane/chain/pull fields");
    GlobalBonePoseRule::LookAtPoseConfig cfg;
    std::istringstream ss(Trim(command.substr(7)));
    std::string targetTok;
    Check(bool(ss>>targetTok),"look_at requires mouse or interact.<Name>");
    if(targetTok=="mouse"){
      cfg.targetMouse=true;
    }else{
      cfg.targetMouse=false;
      if(Starts(targetTok,"interact."))targetTok=targetTok.substr(9);
      else if(Starts(targetTok,"Interact")&&targetTok.size()>8)targetTok=targetTok.substr(8);
      Check(!targetTok.empty()&&std::all_of(targetTok.begin(),targetTok.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}),
            "invalid look_at target (expected mouse or interact.<Name>): "+targetTok);
      cfg.interactName=targetTok;
      if(!p.interacts.count("Interact"+targetTok))p.externalInteracts.insert("Interact"+targetTok);
    }
    std::string weightText=Field(fields,"look.weight","1");
    if(fields.count("look.max_angle")){
      const double ma=Number(fields.at("look.max_angle"));
      Check(ma>0.0&&ma<=120.0,"look.max_angle must be in (0, 120]");
      cfg.maxAngleDeg=float(ma);
    }
    if(fields.count("look.smoothing")){
      const double sm=Number(fields.at("look.smoothing"));
      Check(sm>=0.0&&sm<=0.95,"look.smoothing must be in [0, 0.95]");
      cfg.smoothing=float(sm);
    }
    if(fields.count("look.distance")){
      const double dist=Number(fields.at("look.distance"));
      Check(dist>=0.2&&dist<=20.0,"look.distance must be in [0.2, 20]");
      cfg.refDistance=float(dist);
    }
    if(fields.count("look.forward")){
      cfg.forwardAxis=UnitBoneAxis(EiemControlRenderRules::Vector<3>(fields.at("look.forward")));
      cfg.hasForwardAxis=true;
    }
    std::string restLookOpts;
    std::getline(ss,restLookOpts,'\0');
    for(const auto& [ak,av]:ParseInlineKeyValueOptions(restLookOpts,"look_at")){
      if(ak=="weight")weightText=av;
      else if(ak=="max_angle"){
        const double ma=Number(av);
        Check(ma>0.0&&ma<=120.0,"look_at max_angle must be in (0, 120]");
        cfg.maxAngleDeg=float(ma);
      }else if(ak=="distance"){
        const double dist=Number(av);
        Check(dist>=0.2&&dist<=20.0,"look_at distance must be in [0.2, 20]");
        cfg.refDistance=float(dist);
      }else if(ak=="smoothing"){
        const double sm=Number(av);
        Check(sm>=0.0&&sm<=0.95,"look_at smoothing must be in [0, 0.95]");
        cfg.smoothing=float(sm);
      }else Check(false,"unknown look_at option: "+ak);
    }
    InjectPointerSymbols(inputs,weightText,p.scriptVersion,p);
    cfg.weight=Expression(weightText,inputs,id+".look_at.weight",true);
    rule.lookAtPose=std::move(cfg);
    p.usesPointer=true;
    if(rule.lookAtPose->targetMouse){p.usesLookAtMouse=true;p.usesMouseTokens=true;}
    else p.usesInteractTokens=true;
  }else if(IsTrackPlane(command)){
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){
            return Starts(entry.first,"chain.")||Starts(entry.first,"pull.")||Starts(entry.first,"look.");
          }),
          "chain/pull/look fields cannot be used with do=track plane");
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
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){return Starts(entry.first,"chain.");}),
          "chain fields require do=solve chain_pose");
    Check(std::none_of(fields.begin(),fields.end(),[](const auto& entry){return Starts(entry.first,"pull.")||Starts(entry.first,"look.");}),
          "pull/look fields require do=pull or do=look_at");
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
  rule.requiresCustomAnimation=GlobalBonePoseRule::ConditionRequiresCustomAnim(rule.condition.get());
  rule.exactTarget=!rule.targetPatterns.empty()&&std::all_of(
      rule.targetPatterns.begin(),rule.targetPatterns.end(),[](const std::string& pat){
        return pat.find('*')==std::string::npos&&pat.find('?')==std::string::npos;
      });
  auto names=std::move(condNames);
  names.merge(Dependencies(rule.influence));
  if(rule.chainPose){
    const auto& cfg=*rule.chainPose;
    for(const auto* e:{&cfg.gravity,&cfg.gravityRoot,&cfg.gravityTip,&cfg.gravityMaxAngle,&cfg.preserveRestTilt,
                       &cfg.driverWeight,&cfg.frontLift,&cfg.backLift,&cfg.sideLift,&cfg.leadIn,&cfg.clearanceShift,
                       &cfg.colliderScale,&cfg.colliderMargin,&cfg.groundOffset,&cfg.ringCoupling,
                       &cfg.maxAngle,&cfg.childMaxAngle,&cfg.smoothing,&cfg.postSmoothing,&cfg.maxAngularSpeed,
                       &cfg.interactStrength})
      names.merge(Dependencies(*e));
  }
  if(rule.pullPose){
    names.merge(Dependencies(rule.pullPose->weight));
    names.merge(Dependencies(rule.pullPose->scale));
  }
  if(rule.lookAtPose){
    names.merge(Dependencies(rule.lookAtPose->weight));
  }
  for(const auto& step:rule.block.code)names.merge(Dependencies(step.expression));
  std::map<std::string,size_t> slots;
  for(size_t i=0;i<GlobalBoneInputs.size();++i)if(names.erase(GlobalBoneInputs[i])){
    rule.reads|=1u<<i;
    const auto slot=slots.size();
    slots.emplace(GlobalBoneInputs[i],slot);
  }
  Check(!rule.ReadsSource2()||!rule.source2Pattern.empty(),"source2.angle requires match.source2");
  if(rule.chainPose||rule.pullPose||rule.lookAtPose){
    Check(!(rule.reads&0xffu),"chain_pose/pull/look_at cannot read source.* or source2.angle");
  }
  rule.parameters.assign(names.begin(),names.end());
  for(const auto& parameter:rule.parameters){
    const auto slot=slots.size();
    slots.emplace(parameter,slot);
    if(EiemPointerInteract::IsPointerOrInteractToken(parameter)){
      p.pointerInputs.insert(parameter);
      p.usesPointer=true;
      if(Starts(parameter,"mouse.")){
        p.usesMouseTokens=true;
        rule.pointerTokenMask|=1u;
      }else if(Starts(parameter,"interact.")){
        p.usesInteractTokens=true;
        rule.pointerTokenMask|=2u;
      }
    }
  }
  rule.condition->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});
  if(rule.influence)rule.influence->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});
  if(rule.chainPose){
    auto& cfg=*rule.chainPose;
    auto bind=[&](Expr& e){if(e)e->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});};
    bind(cfg.gravity);bind(cfg.gravityRoot);bind(cfg.gravityTip);bind(cfg.gravityMaxAngle);bind(cfg.preserveRestTilt);
    bind(cfg.driverWeight);bind(cfg.frontLift);bind(cfg.backLift);bind(cfg.sideLift);bind(cfg.leadIn);bind(cfg.clearanceShift);
    bind(cfg.colliderScale);bind(cfg.colliderMargin);bind(cfg.groundOffset);bind(cfg.ringCoupling);
    bind(cfg.maxAngle);bind(cfg.childMaxAngle);bind(cfg.smoothing);bind(cfg.postSmoothing);bind(cfg.maxAngularSpeed);
    bind(cfg.interactStrength);
  }
  if(rule.pullPose){
    auto bind=[&](Expr& e){if(e)e->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});};
    bind(rule.pullPose->weight);
    bind(rule.pullPose->scale);
  }
  if(rule.lookAtPose){
    if(rule.lookAtPose->weight)rule.lookAtPose->weight->CompileSlots([&](const EiemExpression& node){return slots.at(node.variable);});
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
  auto faceInputs=defaults;
  InjectPointerSymbols(faceInputs,condition,p.scriptVersion,p);
  InjectPointerSymbols(faceInputs,command,p.scriptVersion,p);
  rule.enabled=RuleCondition(condition,faceInputs,id,p.scriptVersion);
  RecordUsedPointerSymbols(rule.enabled,p);
  if(StartsWord(command,"expression")){
    rule.kind=FaceRule::Kind::Expression;
    const auto arguments=Trim(command.substr(10));
    Check(!arguments.empty(),"expression requires a native facial preset name or asset path");
    const auto separator=arguments.find_first_of(" \t");
    rule.expression=arguments.substr(0,separator);
    Check(ValidFaceExpression(rule.expression),"invalid facial expression preset or path: "+rule.expression);
    const auto weight=separator==arguments.npos?"1":Trim(arguments.substr(separator));
    rule.value=Formula(Expression(weight,faceInputs,id,true));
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
      rule.value=ReadBindingBlock(id,command,field,faceInputs,p.scriptVersion);
    }else{
      rule.value=Formula(Expression(value,faceInputs,id,true));
      rule.value.IndexExpression();
    }
  }
  auto markFacePtr=[&](const Expr& ex){
    if(!ex)return;
    ex->VisitNodes([&](const EiemExpression& node){
      if(node.op==EiemExpression::Variable&&node.localSlot==size_t(-1)){
        if(Starts(node.variable,"mouse."))p.hasMouseFaceRules=true;
        else if(Starts(node.variable,"interact."))p.hasInteractFaceRules=true;
      }
    });
  };
  markFacePtr(rule.enabled);
  if(rule.value.expression){RecordUsedPointerSymbols(rule.value.expression,p);markFacePtr(rule.value.expression);}
  if(rule.value.block){
    RecordUsedPointerSymbols(*rule.value.block,p);
    for(const auto& step:rule.value.block->code)markFacePtr(step.expression);
  }
  p.faceRules.push_back(std::move(rule));
}
inline bool ParseRendererRuleAction(const std::string& field,
                                    EiemControlRenderRules::RendererRule::ActionKind& action,
                                    std::string& prop, unsigned& comp,
                                    bool* isWholeVec = nullptr) {
  using AK = EiemControlRenderRules::RendererRule::ActionKind;
  prop.clear();
  comp = 0;
  if (isWholeVec) *isWholeVec = false;
  if (field == "target.per_draw.character_wetness") { action = AK::PerDrawWetness; return true; }
  if (field == "target.per_draw.character_snow") { action = AK::PerDrawSnow; return true; }
  if (field == "target.per_draw.character_rain") { action = AK::PerDrawRain; return true; }
  if (field == "target.per_draw.character_wet_local") { action = AK::PerDrawWetLocal; return true; }
  if (field == "target.visible") { action = AK::Visible; return true; }
  if (field == "target.material.shader" || field == "target.shader") { action = AK::MaterialShader; return true; }
  if (!Starts(field, "target.")) return false;
  std::string rest = field.substr(7);
  if (Starts(rest, "material.")) rest = rest.substr(9);
  if (Starts(rest, "float.")) {
    prop = rest.substr(6);
    Check(EiemRendererQuery::ValidShaderSymbol(prop), "invalid Shader property symbol: " + prop);
    action = AK::MaterialFloat;
    return true;
  }
  if (Starts(rest, "keyword.")) {
    prop = rest.substr(8);
    Check(EiemRendererQuery::ValidShaderSymbol(prop), "invalid Shader keyword symbol: " + prop);
    action = AK::MaterialKeyword;
    return true;
  }
  if (Starts(rest, "color.") || Starts(rest, "vector.")) {
    const bool isColor = Starts(rest, "color.");
    const auto sub = rest.substr(isColor ? 6 : 7);
    const auto dot = sub.rfind('.');
    if (dot == sub.npos) {
      Check(isWholeVec != nullptr && EiemRendererQuery::ValidShaderSymbol(sub),
            "material color/vector Rule requires .r/.g/.b/.a or 3/4-component vector value: " + field);
      prop = sub;
      action = isColor ? AK::MaterialColorComp : AK::MaterialVectorComp;
      comp = 0;
      *isWholeVec = true;
      return true;
    }
    int parsedComp = 0;
    Check(EiemRendererQuery::ParseColorComponent(sub.substr(dot + 1), parsedComp),
          "material color/vector Rule requires .r/.g/.b/.a or .x/.y/.z/.w component: " + field);
    prop = sub.substr(0, dot);
    Check(EiemRendererQuery::ValidShaderSymbol(prop), "invalid Shader property symbol: " + prop);
    action = isColor ? AK::MaterialColorComp : AK::MaterialVectorComp;
    comp = unsigned(parsedComp);
    return true;
  }
  return false;
}
inline std::vector<std::string> SplitRendererDoStatements(const std::string& command) {
  std::vector<std::string> stmts;
  std::string cur;
  bool inQuotes = false;
  int parenDepth = 0;
  auto flush = [&]() {
    auto t = Trim(cur);
    if (!t.empty() && t.front() != ';') stmts.push_back(std::move(t));
    cur.clear();
  };
  for (size_t i = 0; i < command.size(); ++i) {
    const char c = command[i];
    if (c == '"') {
      inQuotes = !inQuotes;
      cur.push_back(c);
    } else if (!inQuotes && c == '(') {
      ++parenDepth;
      cur.push_back(c);
    } else if (!inQuotes && c == ')' && parenDepth > 0) {
      --parenDepth;
      cur.push_back(c);
    } else if (!inQuotes && parenDepth == 0 && (c == '\n' || c == ';')) {
      flush();
    } else if (c != '\r') {
      cur.push_back(c);
    }
  }
  flush();
  return stmts;
}
inline std::vector<std::string> SplitTopLevelCommas(const std::string& text) {
  std::vector<std::string> parts;
  std::string cur;
  bool inQuotes = false;
  int parenDepth = 0;
  for (char c : text) {
    if (c == '"') {
      inQuotes = !inQuotes;
      cur.push_back(c);
    } else if (!inQuotes && c == '(') {
      ++parenDepth;
      cur.push_back(c);
    } else if (!inQuotes && c == ')' && parenDepth > 0) {
      --parenDepth;
      cur.push_back(c);
    } else if (!inQuotes && parenDepth == 0 && c == ',') {
      auto t = Trim(cur);
      Check(!t.empty(), "empty vector component expression");
      parts.push_back(std::move(t));
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  auto t = Trim(cur);
  Check(!t.empty(), "empty vector component expression");
  parts.push_back(std::move(t));
  return parts;
}
inline void ParseRendererRuleActions(const std::string& command, int scriptVersion,
                                     const EiemVariables& defaults,
                                     const std::set<std::string>* knownParts,
                                     const std::set<std::string>* knownMaterials,
                                     std::vector<EiemControlRenderRules::RendererRule::Action>& outActions) {
  using AK = EiemControlRenderRules::RendererRule::ActionKind;
  using Act = EiemControlRenderRules::RendererRule::Action;
  const auto stmts = SplitRendererDoStatements(command);
  Check(!stmts.empty(), "missing Rule do command");
  if (stmts.size() > 1) Check(scriptVersion >= 3, "multi-action renderer Rule do block requires script_version=3");
  for (const auto& stmt : stmts) {
    const auto [field, value] = Assignment(stmt);
    AK kind = AK::PerDrawWetness;
    std::string prop;
    unsigned comp = 0;
    bool isWholeVec = false;
    Check(ParseRendererRuleAction(field, kind, prop, comp, &isWholeVec),
          "unsupported renderer Rule target field: " + field);
    const bool legacyChannel = (kind == AK::PerDrawWetness || kind == AK::PerDrawSnow);
    if (!legacyChannel) Check(scriptVersion >= 3, "extended renderer Rule actions require script_version=3");
    if (kind == AK::MaterialShader) {
      const auto sv = Trim(value);
      Check(sv.size() >= 3 && sv.front() == '"' && sv.back() == '"',
            "target.material.shader requires a quoted shader name string");
      Act a;
      a.kind = kind;
      a.stringValue = sv.substr(1, sv.size() - 2);
      Check(!a.stringValue.empty(), "empty target.material.shader name");
      Check(outActions.size() < 64, "too many actions in a single renderer Rule");
      outActions.push_back(std::move(a));
    } else if (isWholeVec) {
      Check(scriptVersion >= 3, "4-component color/vector renderer Rule requires script_version=3");
      const auto comps = SplitTopLevelCommas(value);
      Check(comps.size() == 3 || comps.size() == 4,
            "material color/vector assignment requires 3 or 4 comma-separated components: " + field);
      for (size_t c = 0; c < comps.size(); ++c) {
        Act a;
        a.kind = kind;
        a.property = prop;
        a.component = unsigned(c);
        a.valueExpr = EiemRendererQuery::Parse(comps[c], defaults, knownParts, knownMaterials, true);
        Check(outActions.size() < 64, "too many actions in a single renderer Rule");
        outActions.push_back(std::move(a));
      }
    } else {
      if (scriptVersion < 3) Check(!EiemRendererQuery::ContainsRuntimeQuery(value), "runtime query in do requires script_version=3");
      Act a;
      a.kind = kind;
      a.property = prop;
      a.component = comp;
      a.valueExpr = EiemRendererQuery::Parse(value, defaults, knownParts, knownMaterials, true);
      Check(outActions.size() < 64, "too many actions in a single renderer Rule");
      outActions.push_back(std::move(a));
    }
  }
}
EIEM_CP_LINKAGE void AddRule(Program& p,const std::string& id,const RuleFields& fields,
                    const std::map<std::string,const RuleFields*>& index,
                    const std::map<std::string,ClothProfileInputs>& clothProfiles,
                    const std::map<std::string,BoneAlias>& bones,
                    EiemVariables& defaults,const EiemVariables& declared,const std::set<std::string>& clips){
  if(Field(fields,"target")=="game.character.bone_pose"){
    const auto sc=Field(fields,"scope","mod");
    Check(sc=="mod"||sc=="global","Rule scope must be mod or global");
    if(sc=="global"){
      auto mod=index.find("Mod");
      Check(mod!=index.end()&&Field(*mod->second,"type")=="logic","global Rules require a Mod with type=logic");
    }
    AddGlobalBonePose(p,id,fields,defaults,sc=="global");
    return;
  }
  if(fields.count("source")||fields.count("limits")||Starts(Field(fields,"target"),"Bone")){
    for(const auto& [name,value]:fields)
      Check(name=="scope"||name=="source"||name=="target"||name=="when"||name=="phase"||name=="limits"||
            name=="limits.position"||name=="limits.scale"||name=="do"||name=="plane.direction"||
            name=="plane.point"||name=="plane.offset"||name=="plane.influence"||name=="plane.rotation_limits",
            "unknown bone pose Rule field: "+name);
    Check(Field(fields,"scope","mod")=="mod","bone pose requires Mod scope");
    AddBonePose(p,id,fields,bones,defaults);
    return;
  }
  for(const auto& field:fields)
    Check(field.first=="scope"||field.first=="on"||field.first=="when"||field.first=="where"||field.first=="enabled"||
          field.first=="target"||field.first=="do"||field.first=="priority"||field.first=="match"||
          field.first=="mode",
          "unknown Rule field: "+field.first);
  const auto scope=Field(fields,"scope","mod"),on=Field(fields,"on"),target=Field(fields,"target");
  auto condition=Trim(Field(fields,"when"));
  Check(!fields.count("when")||!condition.empty(),"empty Rule when condition");
  std::replace(condition.begin(),condition.end(),'\n',' ');
  auto whereText=Trim(Field(fields,"where"));
  Check(!fields.count("where")||!whereText.empty(),"empty Rule where selector");
  std::replace(whereText.begin(),whereText.end(),'\n',' ');
  const auto command=Trim(fields.at("do"));
  Check(!command.empty(),"missing Rule do command");
  Check(scope=="mod"||scope=="global","Rule scope must be mod or global");
  const bool globalBones=scope=="global"&&target=="game.character.bones";
  const bool faceTarget=target=="game.character.face";
  const bool globalRendererTarget=scope=="global"&&(target=="game.renderers"||target=="game.character.renderers");
  if(fields.count("where")){
    Check(p.scriptVersion>=3,"Rule where selector requires script_version=3");
    Check(globalRendererTarget||(scope=="mod"&&(Starts(target,"Part")||Starts(target,"Material"))),
          "where requires a renderer, Part, or Material Rule target");
  }
  Check(!fields.count("mode")||faceTarget,"mode requires target=game.character.face");
  Check(!fields.count("match")||globalBones||(scope=="global"&&faceTarget),
        "match requires scope=global with target=game.character.bones or game.character.face");
  Check(!fields.count("enabled")||(scope=="global"&&on=="part.visibility.changed"),
        "enabled requires a global visibility transition Rule");
  const bool audioTarget=Starts(target,"Audio")&&!Starts(target,"AudioBank");
  if(audioTarget){
    Check(p.scriptVersion>=3&&on.empty(),"continuous Audio Rule requires script_version=3 and omits on");
    Check(index.count(target),"Audio Rule references absent Audio section: "+target);
    if(scope=="global"){
      auto mod=index.find("Mod");
      Check(mod!=index.end()&&Field(*mod->second,"type")=="logic","global Audio Rule requires a Mod with type=logic");
    }
    Program::AudioRule rule;
    rule.id=id;
    rule.targetAudio=target;
    rule.global=(scope=="global");
    rule.priority=fields.count("priority")?EiemControlRenderRules::Priority(fields.at("priority")):0;
    if(!condition.empty())rule.whenExpr=EiemRendererQuery::Parse(condition,defaults,nullptr,nullptr,true);
    const auto stmts=SplitRendererDoStatements(command);
    Check(!stmts.empty(),"Audio Rule requires at least one target.* assignment");
    for(const auto& st:stmts){
      const auto [f,val]=Assignment(st);
      auto parsed=EiemRendererQuery::Parse(val,defaults,nullptr,nullptr,true);
      if(f=="target.playing")rule.playingExpr=std::move(parsed);
      else if(f=="target.volume")rule.volumeExpr=std::move(parsed);
      else if(f=="target.pitch")rule.pitchExpr=std::move(parsed);
      else if(f=="target.muted")rule.mutedExpr=std::move(parsed);
      else Check(false,"unsupported Audio Rule assignment (expected target.playing/volume/pitch/muted): "+f);
    }
    Check(p.audioRules.size()<64,"too many Audio Rules");
    if((rule.whenExpr&&rule.whenExpr->usesPointer)||
       (rule.playingExpr&&rule.playingExpr->usesPointer)||
       (rule.volumeExpr&&rule.volumeExpr->usesPointer)||
       (rule.pitchExpr&&rule.pitchExpr->usesPointer)||
       (rule.mutedExpr&&rule.mutedExpr->usesPointer))
      p.usesPointer=true;
    p.audioRules.push_back(std::move(rule));
    return;
  }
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
      auto condInputs=defaults;
      condInputs.emplace("runtime.stage_active",0.0);
      condInputs.emplace("runtime.custom_animation",0.0);
      condInputs.emplace("runtime.story_active",0.0);
      auto condExpr=RuleCondition(condition,condInputs,id,p.scriptVersion);
      bool usesRuntimeVars=false;
      if(condExpr)condExpr->VisitNodes([&](const EiemExpression& n){
        if(n.op==EiemExpression::Variable&&(n.variable=="runtime.stage_active"||
           n.variable=="runtime.custom_animation"||n.variable=="runtime.story_active"))
          usesRuntimeVars=true;
      });
      const bool reqCustom=condExpr&&GlobalBonePoseRule::ConditionRequiresCustomAnim(condExpr.get());
      std::vector<ClothColliderDef> resolvedColliders;
      if(!profile->second.colliderRefs.empty()){
        std::set<std::string> uniqCol;
        auto pushCollider=[&](const std::string& cid,const ColliderCapsuleDef& cdef){
          if(uniqCol.insert(cid).second){
            Check(resolvedColliders.size()<32,"ClothProfile colliders exceeds maximum count (32)");
            resolvedColliders.push_back(cdef.nativeDef);
          }
        };
        for(const auto& raw:profile->second.colliderRefs){
          std::string tok=Trim(raw);
          std::transform(tok.begin(),tok.end(),tok.begin(),[](unsigned char c){return char(std::tolower(c));});
          if(tok.empty()||tok=="none"||tok=="off")continue;
          if(auto direct=p.colliders.find(raw);direct!=p.colliders.end()){
            pushCollider(direct->first,direct->second);
            continue;
          }
          if(auto prefixed=p.colliders.find("Collider"+raw);prefixed!=p.colliders.end()){
            pushCollider(prefixed->first,prefixed->second);
            continue;
          }
          bool matched=false;
          for(const auto& [cid,cdef]:p.colliders){
            if(tok=="all"||(!cdef.group.empty()&&cdef.group==tok)){
              matched=true;
              pushCollider(cid,cdef);
            }
          }
          Check(matched,"ClothProfile colliders references undeclared Collider or group: "+raw);
        }
      }
      p.globalCloths.push_back({profile->second,
        std::move(condExpr),Expression(blend,defaults,id,p.scriptVersion>=2),
        {paths.begin(),paths.end()},EiemControlRenderRules::Priority(Field(fields,"priority","0")),id,
        usesRuntimeVars,reqCustom,std::move(resolvedColliders),profile->second.colliderMode,
        profile->second.chain,profile->second.chainDepth});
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
    if(Starts(on,"interact.")){
      // Fall through to unified interact.* event Rule handler below (global scope already verified type=logic).
    } else {
    Check(on.empty()&&globalRendererTarget,"unsupported global event or target");
    if(target=="game.renderers")Check(p.scriptVersion>=3,"target=game.renderers requires script_version=3");
    EiemControlRenderRules::RendererRule rule;
    rule.id=id;
    rule.global=true;
    rule.priority=EiemControlRenderRules::Priority(Field(fields,"priority","0"));
    ParseRendererRuleActions(command,p.scriptVersion,defaults,nullptr,nullptr,rule.actions);
    rule.SyncPrimaryFromActions();
    using AK=EiemControlRenderRules::RendererRule::ActionKind;
    const bool legacyChannel=(rule.actions.size()==1&&(rule.action==AK::PerDrawWetness||rule.action==AK::PerDrawSnow));
    if(!whereText.empty()){
      rule.whereExpr=EiemRendererQuery::Parse(whereText,defaults,nullptr,nullptr,true);
    }else if(target=="game.character.renderers"){
      rule.legacyCharacterDefault=true;
    }
    if(!condition.empty()){
      if(p.scriptVersion<3)Check(!EiemRendererQuery::ContainsRuntimeQuery(condition),"runtime query in when requires script_version=3");
      rule.whenExpr=EiemRendererQuery::Parse(condition,defaults,nullptr,nullptr,true);
    }
    const bool pureLegacySurface=(target=="game.character.renderers"&&whereText.empty()&&legacyChannel&&
                                  !rule.UsesDynamic()&&
                                  !(rule.whenExpr&&rule.whenExpr->usesTarget)&&
                                  !(rule.valueExpr&&rule.valueExpr->usesTarget));
    if(pureLegacySurface){
      const auto [legacyField,legacyValue]=Assignment(command);
      (void)legacyField;
      using Surface=EiemControlRenderRules::CharacterSurface;
      Check(p.surfaces.size()<16,"too many character surface rules");
      p.surfaces.push_back({rule.action==AK::PerDrawWetness?Surface::Wetness:Surface::Snow,
        RuleCondition(condition,defaults,id,p.scriptVersion),Expression(legacyValue,defaults,id,p.scriptVersion>=2),
        rule.priority,id});
    }
    Check(p.rendererRules.size()<128,"too many renderer rules");
    if(rule.UsesPointer())p.usesPointer=true;
    p.rendererRules.push_back(std::move(rule));
    return;
    }
  }
  if(scope!="global")Check(!fields.count("priority"),"priority is supported for global Rules");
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
    }else if(event=="part.visibility.changed"){
      Check(p.scriptVersion>=3,"local part.visibility.changed Rule requires script_version=3");
      Check(Starts(argument,"Part")&&index.count(argument),"part.visibility.changed requires a declared Part: "+argument);
      const auto sources=EventSourceFilter(condition,p.scriptVersion);
      p.partVisibilityEvents[argument].push_back({argument,id,sources});
      actionVariables.emplace("event.old",0);
      actionVariables.emplace("event.new",0);
      actionVariables.emplace("event.visible",0);
    }else if(Starts(event,"interact.")){
      Check(p.scriptVersion>=3,"interact.* event Rule requires script_version=3");
      const auto sub=event.substr(9);
      EiemPointerInteract::InteractEventKind ek=EiemPointerInteract::InteractEventKind::Press;
      if(sub=="press")ek=EiemPointerInteract::InteractEventKind::Press;
      else if(sub=="release")ek=EiemPointerInteract::InteractEventKind::Release;
      else if(sub=="drag")ek=EiemPointerInteract::InteractEventKind::Drag;
      else if(sub=="hover_enter")ek=EiemPointerInteract::InteractEventKind::HoverEnter;
      else if(sub=="hover_exit")ek=EiemPointerInteract::InteractEventKind::HoverExit;
      else Check(false,"unsupported interact event (expected press/release/drag/hover_enter/hover_exit): "+event);
      std::string hName=argument;
      if(Starts(hName,"interact."))hName=hName.substr(9);
      else if(Starts(hName,"Interact")&&hName.size()>8)hName=hName.substr(8);
      Check(!hName.empty()&&std::all_of(hName.begin(),hName.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}),
            "invalid interact event handle: "+argument);
      const std::string fullId="Interact"+hName;
      if(!p.interacts.count(fullId))p.externalInteracts.insert(fullId);
      Check(p.interactEvents.size()<128,"too many interact event rules");
      p.interactEvents.push_back({fullId,hName,id,ek});
      p.usesPointer=true;
      actionVariables.emplace("event.x",0);
      actionVariables.emplace("event.y",0);
      actionVariables.emplace("event.z",0);
      actionVariables.emplace("event.distance",0);
      actionVariables.emplace("event.ratio",0);
      actionVariables.emplace("event.stroke",0);
    }else{
      Event key;key.id=id;key.action=id;
      Check(Starts(event,"key."),"unsupported Rule event: "+event);
      key.trigger=event.substr(4);
      Check(key.trigger=="press"||key.trigger=="release"||key.trigger=="hold","unsupported key event");
      Check(EiemParseKeyChord(argument,&key.key),"invalid event key");
      Check(key.trigger=="press"||!EiemInputCode::Wheel(key.key.vk),"mouse wheel only supports press events");
      p.events.push_back(std::move(key));
    }
    InjectPointerSymbols(actionVariables,condition,p.scriptVersion,p);
    InjectPointerSymbols(actionVariables,command,p.scriptVersion,p);
    auto act=ReadAction({id,id},command,actionVariables,clips,p.scriptVersion,BlockKind::Event,{},condition,false);
    for(const auto& step:act.code)RecordUsedPointerSymbols(step.expression,p);
    p.actions.emplace(id,std::move(act));
    return;
  }
  const bool hasControlFlow=StartsWord(command,"if")||StartsWord(command,"let")||
                            command.find("\nif ")!=command.npos||command.find("\nlet ")!=command.npos;
  const bool multiLineRendererAssigns=(p.scriptVersion>=3&&!hasControlFlow&&command.find('\n')!=command.npos&&
      [&](){
        const auto stmts=SplitRendererDoStatements(command);
        if(stmts.size()<2)return false;
        for(const auto& st:stmts){
          if(!Starts(st,"target."))return false;
          const auto [f,v]=Assignment(st);(void)v;
          EiemControlRenderRules::RendererRule::ActionKind k;std::string pr;unsigned c=0;bool w=false;
          if(!ParseRendererRuleAction(f,k,pr,c,&w))return false;
        }
        return true;
      }());
  const bool scripted=!multiLineRendererAssigns&&p.scriptVersion>=2&&(command.find('\n')!=command.npos||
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
  }else if(multiLineRendererAssigns){
    field=Assignment(SplitRendererDoStatements(command).front()).first;
  }else std::tie(field,value)=Assignment(command);
  constexpr char authoredSlot[]=".material_slots[0]";
  const auto slot=target.rfind(authoredSlot);
  const bool partSlot=slot!=target.npos&&slot+sizeof(authoredSlot)-1==target.size();
  const bool isRuntimeQueryModRule=!Starts(field,"target.shape.")&&(multiLineRendererAssigns||(!scripted&&(
      !whereText.empty()||
      Starts(field,"target.per_draw.")||
      Starts(field,"target.keyword.")||
      Starts(field,"target.material.keyword.")||
      field=="target.material.shader"||
      field=="target.shader"||
      (!Starts(condition,"animation.sampled(")&&
       (EiemRendererQuery::ContainsRuntimeQuery(condition)||EiemRendererQuery::ContainsRuntimeQuery(value))))));
  if(isRuntimeQueryModRule){
    Check(p.scriptVersion>=3,"mod-local renderer/material/game runtime queries require script_version=3");
    std::set<std::string> knownParts,knownMaterials;
    for(const auto& [secId,secFields]:index){
      if(Starts(secId,"Part"))knownParts.insert(secId);
      else if(Starts(secId,"Material")&&!Starts(secId,"MaterialTrack")&&!Starts(secId,"MaterialAnimation"))
        knownMaterials.insert(secId);
    }
    EiemControlRenderRules::RendererRule rule;
    rule.id=id;
    rule.global=false;
    if(partSlot){
      rule.partId=target.substr(0,slot);
      auto part=index.find(rule.partId);
      Check(Starts(rule.partId,"Part")&&part!=index.end(),"renderer Rule Part absent: "+rule.partId);
      rule.materialId=Field(*part->second,"material");
    }else if(Starts(target,"Material")){
      Check(knownMaterials.count(target),"renderer Rule Material absent: "+target);
      rule.materialId=target;
    }else{
      Check(knownParts.count(target),"renderer Rule Part absent: "+target);
      rule.partId=target;
    }
    ParseRendererRuleActions(command,p.scriptVersion,defaults,&knownParts,&knownMaterials,rule.actions);
    rule.SyncPrimaryFromActions();
    if(!whereText.empty())rule.whereExpr=EiemRendererQuery::Parse(whereText,defaults,&knownParts,&knownMaterials,true);
    if(!condition.empty())rule.whenExpr=EiemRendererQuery::Parse(condition,defaults,&knownParts,&knownMaterials,true);
    Check(p.rendererRules.size()<128,"too many renderer rules");
    if(rule.UsesPointer())p.usesPointer=true;
    p.rendererRules.push_back(std::move(rule));
    return;
  }
  Binding b;b.id=id;b.source=value;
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
    auto bindVars=defaults;
    InjectPointerSymbols(bindVars,command,p.scriptVersion,p);
    InjectPointerSymbols(bindVars,condition,p.scriptVersion,p);
    b.source=command;
    b.value=ReadBindingBlock(id,command,field,bindVars,p.scriptVersion,condition);
  }
  AddBinding(p,std::move(b),defaults);
}
#undef EIEM_CP_LINKAGE
#endif  // !EIEM_SPLIT_TU_BUILD || EIEM_IMPL_CORE_CONTROLS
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
  auto normBonePatSection=[](std::string s){
    s=Trim(s);
    std::replace(s.begin(),s.end(),'\\','/');
    std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return char(std::tolower(c));});
    Check(!s.empty()&&s.size()<=256&&s.find("..")==s.npos&&s.find_first_of("\r\n")==s.npos,
          "invalid bone selector: "+s);
    return s;
  };
  for(const auto& section:sections)if(Starts(section.id,"Collider"))try{
    Check(section.id.size()>8,"Collider requires a named section");
    Check(p.colliders.size()<128,"too many Collider sections");
    const auto& fields=section.values;
    const bool hasSingleBone=fields.count("bone")!=0;
    const bool hasTwoBone=fields.count("bone_a")!=0||fields.count("bone_b")!=0;
    Check(hasSingleBone!=hasTwoBone,"Collider requires either bone (native cloth collider) or bone_a + bone_b");
    if(hasTwoBone&&!hasSingleBone)Check(p.scriptVersion>=3||!clothProfiles.empty(),"two-bone Collider requires script_version=3 or a ClothProfile");
    for(const auto& [name,value]:fields)
      Check(name=="group"||name=="bone"||name=="shape"||name=="radius"||
            name=="end_radius"||name=="endRadius"||name=="endradius"||
            name=="span"||name=="aligned_on_center"||name=="alignedOnCenter"||name=="alignedoncenter"||
            name=="direction"||name=="reverse"||name=="reverseDirection"||name=="reversedirection"||
            name=="offset"||name=="rotation"||
            name=="bone_a"||name=="fallback_a"||name=="bone_b"||name=="fallback_b"||
            name=="extend_a"||name=="extend_b"||name=="radius_a"||name=="radius_b"||
            name=="scale_bias"||name=="lever_slope"||name=="outward_guard",
            "unknown Collider field: "+name);
    ColliderCapsuleDef def;
    def.id=section.id;
    def.singleBone=hasSingleBone;
    if(fields.count("group")&&!Trim(fields.at("group")).empty()){
      def.group=Trim(fields.at("group"));
      std::transform(def.group.begin(),def.group.end(),def.group.begin(),[](unsigned char c){return char(std::tolower(c));});
    }
    if(hasSingleBone){
      def.boneA=normBonePatSection(fields.at("bone"));
      def.nativeDef.id=def.id;
      def.nativeDef.twoBone=false;
      def.nativeDef.bone=def.boneA;
      if(fields.count("fallback_a")&&!Trim(fields.at("fallback_a")).empty())def.nativeDef.fallbackA=normBonePatSection(fields.at("fallback_a"));
      if(fields.count("shape")&&!Trim(fields.at("shape")).empty()){
        std::string sh=Trim(fields.at("shape"));
        std::transform(sh.begin(),sh.end(),sh.begin(),[](unsigned char c){return char(std::tolower(c));});
        if(sh=="capsule")def.nativeDef.shape=ClothColliderDef::Shape::Capsule;
        else if(sh=="sphere")def.nativeDef.shape=ClothColliderDef::Shape::Sphere;
        else Check(false,"Collider shape must be CAPSULE or SPHERE: "+sh);
      }
      if(fields.count("radius")){
        const double r=Number(fields.at("radius"));
        Check(r>=0.001&&r<=2.0,"Collider radius must be in [0.001, 2]");
        def.nativeDef.radius=float(r);
      }
      def.nativeDef.endRadius=def.nativeDef.radius;
      const std::string* endRadVal=nullptr;
      if(fields.count("end_radius"))endRadVal=&fields.at("end_radius");
      else if(fields.count("endRadius"))endRadVal=&fields.at("endRadius");
      else if(fields.count("endradius"))endRadVal=&fields.at("endradius");
      if(endRadVal){
        const double r=Number(*endRadVal);
        Check(r>=0.001&&r<=2.0,"Collider end_radius must be in [0.001, 2]");
        def.nativeDef.endRadius=float(r);
      }
      if(fields.count("span")){
        const double s=Number(fields.at("span"));
        Check(s>=0.0&&s<=5.0,"Collider span must be in [0, 5]");
        def.nativeDef.span=float(s);
      }
      const std::string* alignedVal=nullptr;
      if(fields.count("aligned_on_center"))alignedVal=&fields.at("aligned_on_center");
      else if(fields.count("alignedOnCenter"))alignedVal=&fields.at("alignedOnCenter");
      else if(fields.count("alignedoncenter"))alignedVal=&fields.at("alignedoncenter");
      if(alignedVal)def.nativeDef.alignedOnCenter=Boolean(*alignedVal);
      if(fields.count("direction")&&!Trim(fields.at("direction")).empty()){
        std::string dir=Trim(fields.at("direction"));
        std::transform(dir.begin(),dir.end(),dir.begin(),[](unsigned char c){return char(std::tolower(c));});
        if(dir=="x"||dir=="0")def.nativeDef.direction=0;
        else if(dir=="y"||dir=="1")def.nativeDef.direction=1;
        else if(dir=="z"||dir=="2")def.nativeDef.direction=2;
        else Check(false,"Collider direction must be x, y, or z: "+dir);
      }
      const std::string* revVal=nullptr;
      if(fields.count("reverse"))revVal=&fields.at("reverse");
      else if(fields.count("reverseDirection"))revVal=&fields.at("reverseDirection");
      else if(fields.count("reversedirection"))revVal=&fields.at("reversedirection");
      if(revVal)def.nativeDef.reverseDirection=Boolean(*revVal);
      if(fields.count("offset"))def.nativeDef.offset=EiemControlRenderRules::Vector<3>(fields.at("offset"));
      if(fields.count("rotation"))def.nativeDef.rotation=EiemControlRenderRules::Vector<3>(fields.at("rotation"));
    }else{
      Check(fields.count("bone_a")&&fields.count("bone_b"),"Collider requires bone_a and bone_b");
      def.boneA=normBonePatSection(fields.at("bone_a"));
      if(fields.count("fallback_a")&&!Trim(fields.at("fallback_a")).empty())def.fallbackA=normBonePatSection(fields.at("fallback_a"));
      def.boneB=normBonePatSection(fields.at("bone_b"));
      if(fields.count("fallback_b")&&!Trim(fields.at("fallback_b")).empty())def.fallbackB=normBonePatSection(fields.at("fallback_b"));
      if(fields.count("extend_a"))def.spec.extendA=float(Number(fields.at("extend_a")));
      if(fields.count("extend_b"))def.spec.extendB=float(Number(fields.at("extend_b")));
      if(fields.count("radius_a")){
        const double r=Number(fields.at("radius_a"));
        Check(r>=0.0&&r<=2.0,"Collider radius_a must be in [0, 2]");
        def.spec.radiusA=float(r);
      }
      if(fields.count("radius_b")){
        const double r=Number(fields.at("radius_b"));
        Check(r>=0.0&&r<=2.0,"Collider radius_b must be in [0, 2]");
        def.spec.radiusB=float(r);
      }
      if(fields.count("scale_bias")){
        const double sb=Number(fields.at("scale_bias"));
        Check(sb>=0.0&&sb<=1.0,"Collider scale_bias must be in [0, 1]");
        def.spec.scaleBias=float(sb);
      }
      if(fields.count("lever_slope")){
        const double ls=Number(fields.at("lever_slope"));
        Check(ls>=0.05&&ls<=2.0,"Collider lever_slope must be in [0.05, 2]");
        def.spec.leverSlope=float(ls);
      }
      if(fields.count("outward_guard")){
        const double og=Number(fields.at("outward_guard"));
        Check(og>=0.0&&og<=2.0,"Collider outward_guard must be in [0, 2]");
        def.spec.outwardGuard=float(og);
      }
      def.nativeDef.id=def.id;
      def.nativeDef.shape=ClothColliderDef::Shape::Capsule;
      def.nativeDef.twoBone=true;
      def.nativeDef.bone=def.boneA;
      def.nativeDef.fallbackA=def.fallbackA;
      def.nativeDef.boneB=def.boneB;
      def.nativeDef.fallbackB=def.fallbackB;
      def.nativeDef.radius=std::max(0.001f,def.spec.radiusA);
      def.nativeDef.endRadius=std::max(0.001f,def.spec.radiusB);
      def.nativeDef.extendA=def.spec.extendA;
      def.nativeDef.extendB=def.spec.extendB;
      def.nativeDef.alignedOnCenter=true;
    }
    Check(p.colliders.emplace(def.id,std::move(def)).second,"duplicate Collider section: "+section.id);
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  for(const auto& section:sections)if(Starts(section.id,"ChainDriver"))try{
    Check(p.scriptVersion>=3&&section.id.size()>11,"ChainDriver requires script_version=3 and a named section");
    Check(p.chainDrivers.size()<32,"too many ChainDriver sections");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="frame_root"||name=="frame_left"||name=="frame_right"||
            name=="frame_down_left"||name=="frame_down_right"||name=="frame_up_ref"||
            name=="frame_fwd_a"||name=="frame_fwd_b"||name=="frame_fwd_fallback_a"||name=="frame_fwd_fallback_b"||
            name=="limb_left_a"||name=="limb_left_b"||name=="limb_right_a"||name=="limb_right_b"||
            name=="secondary_left_a"||name=="secondary_left_b"||name=="secondary_right_a"||name=="secondary_right_b"||
            name=="secondary_weight"||name=="secondary_back_only"||
            name=="gain_scale"||name=="max_angle_ratio"||name=="lead_in_ramp_deg"||
            name=="shift_start_deg"||name=="shift_full_deg"||name=="shift_up_ratio"||
            name=="root_share"||name=="seam_height_range"||name=="seam_bridge_range"||name=="seam_child_split"||
            name=="directional_lift"||name=="ring_coupled"||
            name=="side_bias"||name=="side_slope"||
            name=="eligible_root_range"||name=="eligible_tip_max"||name=="eligible_span",
            "unknown ChainDriver field: "+name);
    Check(fields.count("frame_root")&&fields.count("frame_left")&&fields.count("frame_right")&&
          fields.count("limb_left_a")&&fields.count("limb_left_b")&&
          fields.count("limb_right_a")&&fields.count("limb_right_b"),
          "ChainDriver requires frame_root, frame_left/right and limb_left/right_a/b");
    ChainDriverDef def;
    def.id=section.id;
    def.frameRoot=normBonePatSection(fields.at("frame_root"));
    def.frameLeft=normBonePatSection(fields.at("frame_left"));
    def.frameRight=normBonePatSection(fields.at("frame_right"));
    if(fields.count("frame_down_left")&&!Trim(fields.at("frame_down_left")).empty())def.frameDownLeft=normBonePatSection(fields.at("frame_down_left"));
    if(fields.count("frame_down_right")&&!Trim(fields.at("frame_down_right")).empty())def.frameDownRight=normBonePatSection(fields.at("frame_down_right"));
    if(fields.count("frame_up_ref")&&!Trim(fields.at("frame_up_ref")).empty())def.frameUpRef=normBonePatSection(fields.at("frame_up_ref"));
    if(fields.count("frame_fwd_a")&&!Trim(fields.at("frame_fwd_a")).empty())def.frameFwdA=normBonePatSection(fields.at("frame_fwd_a"));
    if(fields.count("frame_fwd_b")&&!Trim(fields.at("frame_fwd_b")).empty())def.frameFwdB=normBonePatSection(fields.at("frame_fwd_b"));
    if(fields.count("frame_fwd_fallback_a")&&!Trim(fields.at("frame_fwd_fallback_a")).empty())def.frameFwdFallbackA=normBonePatSection(fields.at("frame_fwd_fallback_a"));
    if(fields.count("frame_fwd_fallback_b")&&!Trim(fields.at("frame_fwd_fallback_b")).empty())def.frameFwdFallbackB=normBonePatSection(fields.at("frame_fwd_fallback_b"));
    def.limbLeftA=normBonePatSection(fields.at("limb_left_a"));
    def.limbLeftB=normBonePatSection(fields.at("limb_left_b"));
    def.limbRightA=normBonePatSection(fields.at("limb_right_a"));
    def.limbRightB=normBonePatSection(fields.at("limb_right_b"));
    if(fields.count("secondary_left_a")&&!Trim(fields.at("secondary_left_a")).empty())def.secondaryLeftA=normBonePatSection(fields.at("secondary_left_a"));
    if(fields.count("secondary_left_b")&&!Trim(fields.at("secondary_left_b")).empty())def.secondaryLeftB=normBonePatSection(fields.at("secondary_left_b"));
    if(fields.count("secondary_right_a")&&!Trim(fields.at("secondary_right_a")).empty())def.secondaryRightA=normBonePatSection(fields.at("secondary_right_a"));
    if(fields.count("secondary_right_b")&&!Trim(fields.at("secondary_right_b")).empty())def.secondaryRightB=normBonePatSection(fields.at("secondary_right_b"));
    auto parsePair=[&](const char* key,float& a,float& b){
      if(!fields.count(key)||Trim(fields.at(key)).empty())return;
      const auto items=EiemControlRenderRules::List(fields.at(key));
      Check(items.size()==2,std::string(key)+" requires 2 numeric values");
      a=float(Number(items[0]));
      b=float(Number(items[1]));
    };
    if(fields.count("secondary_weight"))def.cfg.secondaryWeight=float(Number(fields.at("secondary_weight")));
    if(fields.count("secondary_back_only"))def.cfg.secondaryBackOnly=Boolean(fields.at("secondary_back_only"));
    if(fields.count("gain_scale"))def.cfg.gainScale=float(Number(fields.at("gain_scale")));
    if(fields.count("max_angle_ratio"))def.cfg.maxAngleRatio=float(Number(fields.at("max_angle_ratio")));
    if(fields.count("lead_in_ramp_deg"))def.cfg.leadInRampDeg=float(Number(fields.at("lead_in_ramp_deg")));
    if(fields.count("shift_start_deg"))def.cfg.shiftStartDeg=float(Number(fields.at("shift_start_deg")));
    if(fields.count("shift_full_deg"))def.cfg.shiftFullDeg=float(Number(fields.at("shift_full_deg")));
    if(fields.count("shift_up_ratio"))def.cfg.shiftUpRatio=float(Number(fields.at("shift_up_ratio")));
    if(fields.count("root_share"))def.cfg.rootShare=float(Number(fields.at("root_share")));
    parsePair("seam_height_range",def.cfg.seamHeightLow,def.cfg.seamHeightHigh);
    parsePair("seam_bridge_range",def.cfg.seamBridgeMin,def.cfg.seamBridgeHeightMin);
    parsePair("seam_child_split",def.cfg.seamChild1Share,def.cfg.seamChild2Share);
    if(fields.count("directional_lift"))def.cfg.useDirectionalLift=Boolean(fields.at("directional_lift"));
    if(fields.count("ring_coupled"))def.cfg.ringCoupled=Boolean(fields.at("ring_coupled"));
    if(fields.count("side_bias"))def.cfg.sideBias=float(Number(fields.at("side_bias")));
    if(fields.count("side_slope"))def.cfg.sideSlope=float(Number(fields.at("side_slope")));
    parsePair("eligible_root_range",def.cfg.eligibleRootMin,def.cfg.eligibleRootMax);
    if(fields.count("eligible_tip_max"))def.cfg.eligibleTipMax=float(Number(fields.at("eligible_tip_max")));
    parsePair("eligible_span",def.cfg.eligibleSpanBelow,def.cfg.eligibleSpanAbove);
    Check(p.chainDrivers.emplace(def.id,std::move(def)).second,"duplicate ChainDriver section: "+section.id);
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::set<std::string> audioIds;
  for(const auto& section:sections)if(Starts(section.id,"Audio")&&!Starts(section.id,"AudioBank"))try{
    Check(p.scriptVersion>=3&&section.id.size()>5,"Audio requires script_version=3 and a named section");
    Check(audioIds.insert(section.id).second,"duplicate Audio playback id: "+section.id);
    playback.insert(section.id);
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  for(const auto& section:sections)if(Starts(section.id,"AudioBank"))try{
    Check(p.scriptVersion>=3&&section.id.size()>9,"AudioBank requires script_version=3 and a named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="clips"||name=="mode"||name=="channel"||name=="scope","unknown AudioBank field: "+name);
    Check(fields.count("clips"),"AudioBank requires clips");
    Program::AudioBank bank;
    bank.id=section.id;
    const auto modeText=Trim(Field(fields,"mode","random_no_repeat"));
    if(modeText=="random")bank.mode=Program::AudioBank::Mode::Random;
    else if(modeText=="random_no_repeat")bank.mode=Program::AudioBank::Mode::RandomNoRepeat;
    else if(modeText=="sequence")bank.mode=Program::AudioBank::Mode::Sequence;
    else Check(false,"AudioBank mode must be random, random_no_repeat or sequence: "+modeText);
    if(fields.count("channel")){
      bank.channel=Trim(fields.at("channel"));
      Check(bank.channel=="bgm"||bank.channel=="sfx"||bank.channel=="voice"||bank.channel=="timeline",
            "AudioBank channel must be bgm, sfx, voice or timeline: "+bank.channel);
    }
    const auto scopeText=Field(fields,"scope","mod");
    Check(scopeText=="mod"||scopeText=="global","AudioBank scope must be mod or global: "+scopeText);
    if(scopeText=="global"){
      auto mod=index.find("Mod");
      Check(mod!=index.end()&&Field(*mod->second,"type")=="logic","global AudioBank requires a Mod with type=logic");
      bank.global=true;
    }
    for(const auto& rawClip:EiemControlRenderRules::List(fields.at("clips"))){
      Check(audioIds.count(rawClip)!=0,"AudioBank references unknown Audio section: "+rawClip);
      bank.clips.push_back(rawClip);
    }
    Check(!bank.clips.empty(),"AudioBank requires at least one clip");
    Check(p.audioBanks.size()<64,"too many AudioBank sections");
    Check(p.audioBanks.emplace(bank.id,std::move(bank)).second,"duplicate AudioBank id: "+section.id);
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
  std::set<std::string> declaredInteractNames;
  for(const auto& section:sections)if(Starts(section.id,"Interact")&&section.id.size()>8){
    const auto nm=section.id.substr(8);
    if(std::all_of(nm.begin(),nm.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}))
      declaredInteractNames.insert(nm);
  }
  for(const auto& section:sections)if(Starts(section.id,"Interact"))try{
    Check(p.scriptVersion>=3&&section.id.size()>8,"Interact requires script_version=3 and a named section");
    Check(p.interacts.size()<64,"too many Interact sections");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="scope"||name=="match.character"||name=="bone"||name=="bone_a"||name=="bone_b"||
            name=="offset"||name=="offset_a"||name=="offset_b"||name=="radius"||name=="radius_b"||
            name=="key"||name=="trigger"||name=="button"||name=="modifier"||name=="modifiers"||
            name=="require_cursor"||name=="cursor_mode"||name=="modifier_match"||
            name=="allow_in"||name=="block_over_ui"||name=="max_hit_distance"||name=="drag_sensitivity"||
            name=="capture"||name=="drag_space"||name=="max_distance"||name=="spring_stiffness"||
            name=="spring_damping"||name=="stroke_decay"||name=="priority"||name=="enabled"||name=="when",
            "unknown Interact field: "+name);
    Check(!(fields.count("bone")&&fields.count("bone_a")),"Interact cannot set both bone and bone_a");
    Check(!(fields.count("offset")&&fields.count("offset_a")),"Interact cannot set both offset and offset_a");
    Check(!(fields.count("modifier")&&fields.count("modifiers")),"Interact cannot set both modifier and modifiers");
    Check(!(fields.count("key")&&fields.count("trigger")),"Interact cannot set both key and trigger");
    const bool hasKeyField=fields.count("key")||fields.count("trigger");
    Check(!(hasKeyField&&(fields.count("button")||fields.count("modifier")||fields.count("modifiers"))),
          "Interact key/trigger cannot be combined with button or modifier/modifiers");
    Check(!(fields.count("cursor_mode")&&fields.count("require_cursor")),
          "Interact cannot set both cursor_mode and require_cursor");
    const bool hasBoneA=fields.count("bone_a")||fields.count("bone");
    Check(hasBoneA,"Interact requires bone or bone_a");
    EiemPointerInteract::InteractDef def;
    def.id=section.id;
    def.name=section.id.substr(8);
    Check(std::all_of(def.name.begin(),def.name.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}),
          "invalid Interact name: "+def.name);
    def.global=readGlobalScope(fields,"Interact");
    if(fields.count("match.character")){
      const auto items=EiemControlRenderRules::List(fields.at("match.character"));
      std::set<std::string> uniq;
      for(const auto& raw:items){
        auto item=FaceRule::NormalizeCharacter(raw);
        if(item=="*"){
          Check(items.size()==1,"wildcard character match cannot be combined with specific characters");
          def.characters.clear();
          break;
        }
        Check(!item.empty()&&item.size()<=128&&
              std::all_of(item.begin(),item.end(),[](unsigned char c){return std::isalnum(c)||c=='_';}),
              "invalid Interact match.character: "+raw);
        if(uniq.insert(item).second)def.characters.push_back(std::move(item));
      }
    }
    def.boneA=normBonePatSection(fields.count("bone_a")?fields.at("bone_a"):fields.at("bone"));
    if(fields.count("bone_b")&&!Trim(fields.at("bone_b")).empty())def.boneB=normBonePatSection(fields.at("bone_b"));
    if(fields.count("offset_a"))def.offsetA=EiemControlRenderRules::Vector<3>(fields.at("offset_a"));
    else if(fields.count("offset"))def.offsetA=EiemControlRenderRules::Vector<3>(fields.at("offset"));
    if(fields.count("offset_b"))def.offsetB=EiemControlRenderRules::Vector<3>(fields.at("offset_b"));
    if(fields.count("radius")){
      const double r=Number(fields.at("radius"));
      Check(r>=0.01&&r<=2.0,"Interact radius must be in [0.01, 2.0]");
      def.radius=float(r);
      def.radiusB=float(r);
    }
    if(fields.count("radius_b")){
      const double rb=Number(fields.at("radius_b"));
      Check(rb>=0.01&&rb<=2.0,"Interact radius_b must be in [0.01, 2.0]");
      def.radiusB=float(rb);
    }
    if(hasKeyField){
      const std::string rawKey=Trim(fields.count("key")?fields.at("key"):fields.at("trigger"));
      EiemKeyChord chord{};
      Check(EiemParseKeyChord(rawKey,&chord),"invalid Interact key/trigger: "+rawKey);
      Check(chord.vk>=1u&&chord.vk<=0xFEu,
            "Interact key/trigger requires a mouse button or keyboard key (wheel/gamepad not supported): "+rawKey);
      def.triggerVk=chord.vk;
      def.button=EiemPointerInteract::ButtonForVk(chord.vk);
      def.modifiers=0u;
      if(chord.modifiers&MOD_ALT)def.modifiers|=EiemPointerInteract::kModAlt;
      if(chord.modifiers&MOD_CONTROL)def.modifiers|=EiemPointerInteract::kModCtrl;
      if(chord.modifiers&MOD_SHIFT)def.modifiers|=EiemPointerInteract::kModShift;
      if(chord.modifiers&MOD_WIN)def.modifiers|=EiemPointerInteract::kModWin;
    }else if(fields.count("button")){
      const auto bt=EiemRigProfile::NormalizeKey(Trim(fields.at("button")));
      if(bt=="mouse1"||bt=="mouseleft"||bt=="left"){
        def.triggerVk=EiemPointerInteract::kVkLButton;
        def.button=EiemPointerInteract::InteractButton::Left;
      }else if(bt=="mouse2"||bt=="mouseright"||bt=="right"){
        def.triggerVk=EiemPointerInteract::kVkRButton;
        def.button=EiemPointerInteract::InteractButton::Right;
      }else if(bt=="mouse3"||bt=="mousemiddle"||bt=="middle"){
        def.triggerVk=EiemPointerInteract::kVkMButton;
        def.button=EiemPointerInteract::InteractButton::Middle;
      }else if(bt=="mouse4"||bt=="mousex1"||bt=="x1"||bt=="xbutton1"||
               bt=="side1"||bt=="xmb1"||bt=="mb4"||bt=="back"){
        def.triggerVk=EiemPointerInteract::kVkXButton1;
        def.button=EiemPointerInteract::InteractButton::X1;
      }else if(bt=="mouse5"||bt=="mousex2"||bt=="x2"||bt=="xbutton2"||
               bt=="side2"||bt=="xmb2"||bt=="mb5"||bt=="forward"){
        def.triggerVk=EiemPointerInteract::kVkXButton2;
        def.button=EiemPointerInteract::InteractButton::X2;
      }else Check(false,"Interact button must be MOUSE1..MOUSE5 (left/right/middle/x1/x2/side1/side2): "+fields.at("button"));
    }
    if(fields.count("modifier")||fields.count("modifiers")){
      const auto mt=EiemRigProfile::NormalizeKey(Trim(fields.count("modifier")?fields.at("modifier"):fields.at("modifiers")));
      if(!mt.empty()&&mt!="none"){
        size_t pos=0;
        while(pos<=mt.size()){
          const auto plus=mt.find('+',pos);
          auto part=Trim(mt.substr(pos,plus==mt.npos?mt.size()-pos:plus-pos));
          if(part=="alt")def.modifiers|=EiemPointerInteract::kModAlt;
          else if(part=="ctrl"||part=="control")def.modifiers|=EiemPointerInteract::kModCtrl;
          else if(part=="shift")def.modifiers|=EiemPointerInteract::kModShift;
          else if(part=="win")def.modifiers|=EiemPointerInteract::kModWin;
          else Check(false,"unknown Interact modifier (expected none, ALT, CTRL, SHIFT, WIN): "+part);
          if(plus==mt.npos)break;
          pos=plus+1;
        }
      }
    }
    if(fields.count("cursor_mode")){
      const auto cm=EiemRigProfile::NormalizeKey(Trim(fields.at("cursor_mode")));
      if(cm=="cursor")def.cursorMode=EiemPointerInteract::CursorMode::Cursor;
      else if(cm=="crosshair"||cm=="locked"||cm=="hidden")def.cursorMode=EiemPointerInteract::CursorMode::Crosshair;
      else if(cm=="any"||cm=="auto")def.cursorMode=EiemPointerInteract::CursorMode::Any;
      else Check(false,"Interact cursor_mode must be cursor, crosshair, or any: "+fields.at("cursor_mode"));
      def.requireCursor=(def.cursorMode==EiemPointerInteract::CursorMode::Cursor);
    }else if(fields.count("require_cursor")){
      def.requireCursor=Boolean(fields.at("require_cursor"));
      def.cursorMode=def.requireCursor?EiemPointerInteract::CursorMode::Cursor:EiemPointerInteract::CursorMode::Any;
    }else{
      const bool primaryMouse=(def.triggerVk==EiemPointerInteract::kVkLButton||
                               def.triggerVk==EiemPointerInteract::kVkRButton);
      def.cursorMode=primaryMouse?EiemPointerInteract::CursorMode::Cursor:EiemPointerInteract::CursorMode::Any;
      def.requireCursor=primaryMouse;
    }
    if(fields.count("modifier_match")){
      const auto mm=EiemRigProfile::NormalizeKey(Trim(fields.at("modifier_match")));
      if(mm=="auto")def.modifierMatch=EiemPointerInteract::ModifierMatch::Auto;
      else if(mm=="exact"||mm=="strict")def.modifierMatch=EiemPointerInteract::ModifierMatch::Exact;
      else if(mm=="loose"||mm=="subset")def.modifierMatch=EiemPointerInteract::ModifierMatch::Loose;
      else Check(false,"Interact modifier_match must be auto, exact, or loose: "+fields.at("modifier_match"));
    }
    if(fields.count("allow_in")){
      const auto items=EiemControlRenderRules::List(fields.at("allow_in"));
      Check(!items.empty(),"Interact allow_in requires at least one scene (world, ui, story, all)");
      uint8_t mask=0u;
      for(const auto& raw:items){
        const auto sc=EiemRigProfile::NormalizeKey(Trim(raw));
        if(sc=="world"||sc=="open_world"||sc=="openworld")mask|=EiemPointerInteract::kSceneWorld;
        else if(sc=="ui"||sc=="preview")mask|=EiemPointerInteract::kSceneUi;
        else if(sc=="story"||sc=="cutscene")mask|=EiemPointerInteract::kSceneStory;
        else if(sc=="all"||sc=="*")mask|=EiemPointerInteract::kSceneAll;
        else Check(false,"unknown Interact allow_in scene (expected world, ui, story, all): "+raw);
      }
      Check(mask!=0u,"Interact allow_in cannot be empty");
      def.allowScenes=mask;
    }
    if(fields.count("block_over_ui")){
      const auto bu=EiemRigProfile::NormalizeKey(Trim(fields.at("block_over_ui")));
      if(bu=="auto")def.blockOverUi=EiemPointerInteract::BlockOverUi::Auto;
      else if(bu=="true"||bu=="1"||bu=="yes"||bu=="on")def.blockOverUi=EiemPointerInteract::BlockOverUi::True;
      else if(bu=="false"||bu=="0"||bu=="no"||bu=="off")def.blockOverUi=EiemPointerInteract::BlockOverUi::False;
      else Check(false,"Interact block_over_ui must be false, true, or auto: "+fields.at("block_over_ui"));
    }
    if(fields.count("capture")){
      const auto cap=EiemRigProfile::NormalizeKey(Trim(fields.at("capture")));
      if(cap=="none")def.capture=EiemPointerInteract::CaptureMode::None;
      else if(cap=="hover")def.capture=EiemPointerInteract::CaptureMode::Hover;
      else if(cap=="drag")def.capture=EiemPointerInteract::CaptureMode::Drag;
      else Check(false,"Interact capture must be none, hover, or drag: "+fields.at("capture"));
    }
    if(fields.count("drag_space")){
      const auto ds=EiemRigProfile::NormalizeKey(Trim(fields.at("drag_space")));
      if(ds=="actor")def.dragSpace=EiemPointerInteract::DragSpace::Actor;
      else if(ds=="bone")def.dragSpace=EiemPointerInteract::DragSpace::Bone;
      else if(ds=="camera")def.dragSpace=EiemPointerInteract::DragSpace::Camera;
      else if(ds=="screen")def.dragSpace=EiemPointerInteract::DragSpace::Screen;
      else Check(false,"Interact drag_space must be actor, bone, camera, or screen: "+fields.at("drag_space"));
    }
    if(fields.count("max_distance")){
      const double md=Number(fields.at("max_distance"));
      Check(md>=0.01&&md<=5.0,"Interact max_distance must be in [0.01, 5.0]");
      def.maxDistance=float(md);
    }
    if(fields.count("max_hit_distance")){
      const double mhd=Number(fields.at("max_hit_distance"));
      Check(mhd>=0.2&&mhd<=100.0,"Interact max_hit_distance must be in [0.2, 100.0]");
      def.maxHitDistance=float(mhd);
    }
    if(fields.count("drag_sensitivity")){
      const double sens=Number(fields.at("drag_sensitivity"));
      Check(sens>=0.1&&sens<=5.0,"Interact drag_sensitivity must be in [0.1, 5.0]");
      def.dragSensitivity=float(sens);
    }
    if(fields.count("spring_stiffness")){
      const double k=Number(fields.at("spring_stiffness"));
      Check(k>=0.0&&k<=2000.0,"Interact spring_stiffness must be in [0, 2000]");
      def.springStiffness=float(k);
    }
    if(fields.count("spring_damping")){
      const double c=Number(fields.at("spring_damping"));
      Check(c>=0.0&&c<=200.0,"Interact spring_damping must be in [0, 200]");
      def.springDamping=float(c);
    }
    if(fields.count("stroke_decay")){
      const double sd=Number(fields.at("stroke_decay"));
      Check(sd>=0.0&&sd<=50.0,"Interact stroke_decay must be in [0, 50]");
      def.strokeDecay=float(sd);
    }
    def.priority=EiemControlRenderRules::Priority(Field(fields,"priority","0"));
    auto parseInteractCond=[&](const char* fieldName)->Expr{
      if(!fields.count(fieldName)||Trim(fields.at(fieldName)).empty())return {};
      auto condText=Trim(fields.at(fieldName));
      std::replace(condText.begin(),condText.end(),'\n',' ');
      auto condVars=defaults;
      for(const char* mf:EiemPointerInteract::kMouseFieldNames)condVars.emplace(mf,0.0);
      for(const char* gs:EiemPointerInteract::kInteractGameStateTokens)condVars.emplace(gs,0.0);
      for(const auto& nm:declaredInteractNames){
        for(const char* suf:EiemPointerInteract::kInteractFieldSuffixes)
          condVars.emplace("interact."+nm+"."+suf,0.0);
      }
      InjectPointerSymbols(condVars,condText,p.scriptVersion,p);
      auto expr=Expression(condText,condVars,section.id+"."+fieldName,true);
      const auto deps=Dependencies(expr);
      if(deps.count("mouse.over_ui"))def.usesOverUi=true;
      if(deps.count("mouse.wheel"))def.usesMouseWheel=true;
      for(const auto& dep:deps){
        if(!dep.empty()&&dep[0]=='$')def.condUsesVars=true;
      }
      return expr;
    };
    def.enabled=parseInteractCond("enabled");
    def.when=parseInteractCond("when");
    if(def.blockOverUi!=EiemPointerInteract::BlockOverUi::False)def.usesOverUi=true;
    Check(p.interacts.emplace(def.id,std::move(def)).second,"duplicate Interact section: "+section.id);
    p.usesPointer=true;
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  for(const auto& [hid,_def]:p.interacts)p.externalInteracts.erase(hid);
  for(const auto& section:sections)if(Starts(section.id,"Spring"))try{
    Check(p.scriptVersion>=3&&section.id.size()>6,"Spring requires script_version=3 and a named section");
    Check(p.springs.size()<64,"too many Spring sections");
    const auto& fields=section.values;
    const auto& param=p.parameters.at(fields.at("variable"));
    EiemPointerInteract::SpringDef sp;
    sp.id=section.id;
    sp.variable=param.variable;
    sp.label=param.label;
    sp.description=param.description;
    sp.initial=param.initial;
    sp.minimum=param.minimum;
    sp.maximum=param.maximum;
    sp.exposed=param.exposed;
    if(fields.count("stiffness")){
      const double k=Number(fields.at("stiffness"));
      Check(k>=0.0&&k<=2000.0,"Spring stiffness must be in [0, 2000]");
      sp.stiffness=float(k);
    }
    if(fields.count("damping")){
      const double c=Number(fields.at("damping"));
      Check(c>=0.0&&c<=200.0,"Spring damping must be in [0, 200]");
      sp.damping=float(c);
    }
    auto inVars=defaults;
    const auto inText=Trim(fields.at("input"));
    InjectPointerSymbols(inVars,inText,p.scriptVersion,p);
    sp.input=Expression(inText,inVars,section.id+".input",true);
    const auto deps=Dependencies(sp.input);
    Check(!deps.count(sp.variable),"Spring cannot directly reference its own variable: "+sp.variable);
    sp.inputs.assign(deps.begin(),deps.end());
    for(const auto& dep:sp.inputs){
      if(EiemPointerInteract::IsPointerOrInteractToken(dep)){
        sp.usesPointer=true;
        p.pointerInputs.insert(dep);
        if(Starts(dep,"mouse."))p.usesMouseTokens=true;
        else if(Starts(dep,"interact."))p.usesInteractTokens=true;
      }
    }
    sp.input->CompileSlots([&](const EiemExpression& node){
      return size_t(std::lower_bound(sp.inputs.begin(),sp.inputs.end(),node.variable)-sp.inputs.begin());
    });
    p.springs.push_back(std::move(sp));
    p.usesPointer=true;
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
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
      Check(name=="label"||name=="skeleton"||name=="parts"||name=="bundle"||name=="asset"||name=="scope"||name=="visible",
            "unknown ActorPrefab field: "+name);
    if(fields.count("visible"))
      prefab.visible=Expression(fields.at("visible"),defaults,"["+section.id+"].visible",p.scriptVersion>=2);
    if(fields.count("skeleton")){
      prefab.skeleton=fields.at("skeleton");
      const auto sk=index.find(prefab.skeleton);
      Check(Starts(prefab.skeleton,"Skeleton")&&sk!=index.end()&&Field(*sk->second,"type")=="skeleton",
            "ActorPrefab Skeleton declaration absent: "+prefab.skeleton);
    }
    if(fields.count("parts")){
      prefab.parts=EiemControlRenderRules::List(fields.at("parts"));
      for(const auto& partId:prefab.parts){
        Check(Starts(partId,"Part")&&index.count(partId),"ActorPrefab Part absent: "+partId);
        const auto& pFields=*index.at(partId);
        if(pFields.count("visible")&&!p.partVisible.count(partId))
          p.partVisible.emplace(partId,Expression(pFields.at("visible"),defaults,"["+partId+"].visible",p.scriptVersion>=2));
      }
    }
    if(fields.count("bundle")){
      prefab.bundleResource=fields.at("bundle");
      const auto res=index.find(prefab.bundleResource);
      Check(res!=index.end()&&Field(*res->second,"type")=="actor-prefab","ActorPrefab bundle resource absent: "+prefab.bundleResource);
      prefab.bundleAsset=Field(fields,"asset");
    }
    Check(!prefab.bundleResource.empty()||!prefab.parts.empty()||!prefab.skeleton.empty(),
          "ActorPrefab requires bundle=<Resource>, parts=<Part...>, or skeleton=<Skeleton>");
    Check(actorPrefabIds.insert(section.id).second,"duplicate ActorPrefab: "+section.id);
    p.actorPrefabs.emplace(section.id,std::move(prefab));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  auto resolveAuthorRef=[&](const std::string& raw)->std::string{
    if(actorPrefabIds.count(raw))return raw;
    if(actorPrefabIds.count("ActorPrefab"+raw))return "ActorPrefab"+raw;
    if(validNamedId(raw,"ActorPrefab"))return raw;
    if(!raw.empty()&&std::all_of(raw.begin(),raw.end(),[](unsigned char c){return std::isalnum(c)||c=='_'||c=='-';}))
      return "ActorPrefab"+raw;
    return {};
  };
  auto validActorSource=[&](const std::string& src){
    if(src.empty()||src=="none"||src=="hidden")return true;
    if(src=="squad:0"||src=="squad:1"||src=="squad:2"||src=="squad:3")return true;
    if(Starts(src,"author:")){
      const auto resolved=resolveAuthorRef(src.substr(7));
      return !resolved.empty();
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
    const bool authorDefault=Starts(slot.defaultSource,"author:");
    slot.allowSquad=Boolean(Field(fields,"allow_squad",authorDefault?"false":"true"));
    slot.allowGame=Boolean(Field(fields,"allow_game",authorDefault?"false":"true"));
    slot.global=readGlobalScope(fields,"ActorSlot");
    for(const auto& [name,value]:fields){
      if(name=="label"||name=="default"||name=="role"||name=="allow_squad"||name=="allow_game"||
         name=="allow_author"||name=="offset"||name=="yaw"||name=="scope"||
         name=="parent_slot"||name=="parent_bone"||name=="visible")continue;
      if(Starts(name,"game_prefab.")){
        const auto code=name.substr(12);
        Check(!code.empty()&&!value.empty()&&value.find('\\')==value.npos&&value.find("..")==value.npos,
              "invalid ActorSlot game_prefab mapping: "+name);
        slot.gamePrefabs.emplace(EiemRigProfile::NormalizeKey(code),value);
        continue;
      }
      Check(false,"unknown ActorSlot field: "+name);
    }
    if(fields.count("visible"))
      slot.visible=Expression(fields.at("visible"),defaults,"["+section.id+"].visible",p.scriptVersion>=2);
    if(fields.count("parent_slot")){
      slot.parentSlot=Trim(fields.at("parent_slot"));
      Check(validNamedId(slot.parentSlot,"ActorSlot")&&slot.parentSlot!=section.id,
            "invalid ActorSlot parent_slot: "+slot.parentSlot);
    }
    if(fields.count("parent_bone")){
      slot.parentBone=Trim(fields.at("parent_bone"));
      Check(!slot.parentBone.empty()&&slot.parentBone.size()<=256,
            "invalid ActorSlot parent_bone: "+slot.parentBone);
      Check(!slot.parentSlot.empty(),"ActorSlot parent_bone requires parent_slot");
    }
    Check(validActorSource(slot.defaultSource),"invalid ActorSlot default source: "+slot.defaultSource);
    if(Starts(slot.defaultSource,"author:")){
      const auto resolved=resolveAuthorRef(slot.defaultSource.substr(7));
      if(!resolved.empty()&&!actorPrefabIds.count(resolved))
        p.externalActorPrefabs.insert(resolved);
    }
    if(fields.count("allow_author")&&!Trim(fields.at("allow_author")).empty()){
      for(const auto& raw:EiemControlRenderRules::List(fields.at("allow_author"))){
        const std::string resolved=resolveAuthorRef(raw);
        Check(!resolved.empty(),"ActorSlot allow_author references invalid ActorPrefab: "+raw);
        if(!actorPrefabIds.count(resolved))p.externalActorPrefabs.insert(resolved);
        slot.allowAuthor.push_back(resolved);
      }
    }
    if(fields.count("role")){
      const auto r=EiemRigProfile::NormalizeKey(fields.at("role"));
      if(r=="actor")slot.role=Program::ActorSlot::Role::Actor;
      else if(r=="attach")slot.role=Program::ActorSlot::Role::Attach;
      else if(r=="prop")slot.role=Program::ActorSlot::Role::Prop;
      else Check(false,"invalid ActorSlot role (expected actor, attach, or prop): "+fields.at("role"));
      slot.explicitRole=true;
    }else if(!slot.parentSlot.empty()){
      slot.role=Program::ActorSlot::Role::Attach;
    }else if(!slot.allowGame&&!slot.allowSquad){
      slot.role=Program::ActorSlot::Role::Prop;
    }else{
      slot.role=Program::ActorSlot::Role::Actor;
    }
    if(fields.count("offset"))slot.offset=EiemControlRenderRules::Vector<3>(fields.at("offset"));
    if(fields.count("yaw"))slot.yaw=EiemControlRenderRules::Float(fields.at("yaw"));
    Check(actorSlotIds.insert(section.id).second,"duplicate ActorSlot: "+section.id);
    p.actorSlots.emplace(section.id,std::move(slot));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  for(const auto& [slotId,slot]:p.actorSlots){
    if(!slot.parentSlot.empty()&&!actorSlotIds.count(slot.parentSlot))
      p.externalActorSlots.insert(slot.parentSlot);
  }
  std::set<std::string> stageIds;
  for(const auto& section:sections)if(Starts(section.id,"Stage")&&!Starts(section.id,"StageRule"))try{
    Check(p.scriptVersion>=3&&section.id.size()>5&&playback.insert(section.id).second,
          "Stage requires script_version=3 and a unique named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="label"||name=="collection"||name=="anchor"||name=="slots"||name=="mode"||name=="gizmo"||name=="gizmo_axes"||
            name=="auto_gizmo"||name=="placement_preview"||name=="ground_snap"||
            name=="scope"||name=="missing_lead"||name=="in_story"||name=="allow_transform"||name=="max_groups",
            "unknown Stage field: "+name);
    Check(fields.count("slots"),"Stage requires slots");
    Program::Stage stage;
    stage.id=section.id;
    stage.name=section.id.substr(5);
    stage.label=Field(fields,"label",stage.name.c_str());
    stage.collection=Trim(Field(fields,"collection"));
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
    stage.gizmoAxes=Boolean(Field(fields,"gizmo_axes","true"));
    if(fields.count("auto_gizmo")){
      const auto v=Trim(fields.at("auto_gizmo"));
      if(v!="auto"){stage.autoGizmo=Boolean(v);stage.explicitAutoGizmo=true;}
    }
    if(fields.count("placement_preview")){
      const auto v=Trim(fields.at("placement_preview"));
      if(v!="auto"){stage.placementPreview=Boolean(v);stage.explicitPlacementPreview=true;}
    }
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
    Check(!stage.slots.empty()&&stage.slots.size()<=16,"Stage requires 1 to 16 ActorSlots");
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
      if(p.scriptVersion>=3&&(name=="master"||name=="label"||name=="stage"||name=="collection"))continue;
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
      std::move(stageId),std::move(slotClips),Trim(Field(fields,"collection"))});
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::set<std::string> knownActorSlots=actorSlotIds;
  knownActorSlots.insert(p.externalActorSlots.begin(),p.externalActorSlots.end());
  for(const auto& section:sections)if(Starts(section.id,"StageRule"))try{
    Check(p.scriptVersion>=3&&section.id.size()>9,"StageRule requires script_version=3 and a named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="when"||name=="slot"||name=="offset"||name=="yaw"||name=="scale"||name=="overlay"||
            name=="stage"||name=="stages"||name=="timeline"||name=="timelines"||
            name=="blend"||name=="weight"||name=="priority","unknown StageRule field: "+name);
    Check(fields.count("slot"),"StageRule requires slot");
    Program::StageRule rule;
    rule.id=section.id;
    rule.slot=fields.at("slot");
    Check(knownActorSlots.count(rule.slot)||validNamedId(rule.slot,"ActorSlot"),
          "StageRule references absent ActorSlot: "+rule.slot);
    if(!actorSlotIds.count(rule.slot)){p.externalActorSlots.insert(rule.slot);knownActorSlots.insert(rule.slot);}
    for(const char* sf:{"stage","stages"}){
      if(!fields.count(sf)||Trim(fields.at(sf)).empty())continue;
      for(const auto& stId:EiemControlRenderRules::List(fields.at(sf))){
        Check(stageIds.count(stId)||validNamedId(stId,"Stage"),"StageRule stage absent: "+stId);
        if(!stageIds.count(stId))p.externalStages.insert(stId);
        rule.stages.insert(stId);
      }
    }
    for(const char* tf:{"timeline","timelines"}){
      if(!fields.count(tf)||Trim(fields.at(tf)).empty())continue;
      for(const auto& tlId:EiemControlRenderRules::List(fields.at(tf))){
        Check(p.timelines.count(tlId),"StageRule timeline absent: "+tlId);
        rule.timelines.insert(tlId);
      }
    }
    rule.whenText=Trim(Field(fields,"when","true"));
    rule.condition=EiemStageCondition::Parse(rule.whenText,knownActorSlots);
    rule.priority=EiemControlRenderRules::Priority(Field(fields,"priority","0"));
    rule.order=p.stageRules.size();
    if(fields.count("offset")){rule.offset=EiemControlRenderRules::Vector<3>(fields.at("offset"));rule.hasOffset=true;}
    if(fields.count("yaw")){rule.yaw=EiemControlRenderRules::Float(fields.at("yaw"));rule.hasYaw=true;}
    if(fields.count("scale")){
      rule.scale=EiemControlRenderRules::Vector<3>(fields.at("scale"));
      Check(rule.scale[0]>0.05f&&rule.scale[1]>0.05f&&rule.scale[2]>0.05f,"StageRule scale components must be > 0.05");
      rule.hasScale=true;
    }
    if(fields.count("overlay")){
      rule.overlay=fields.at("overlay");
      Check(clips.count(rule.overlay)||variantIds.count(rule.overlay),"StageRule overlay references unknown clip/variant: "+rule.overlay);
    }
    const auto blend=Field(fields,"blend","override");
    Check(blend=="override"||blend=="additive","StageRule blend must be override or additive: "+blend);
    rule.blend=blend=="additive"?EiemContactIk::BlendMode::Additive:EiemContactIk::BlendMode::Override;
    rule.weight=Expression(Field(fields,"weight","1"),defaults,section.id+".weight",true);
    Check(rule.hasOffset||rule.hasYaw||rule.hasScale||!rule.overlay.empty(),"StageRule requires offset, yaw, scale, or overlay");
    Check(p.stageRules.size()<256,"too many StageRule sections");
    p.stageRules.push_back(std::move(rule));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::stable_sort(p.stageRules.begin(),p.stageRules.end(),[](const auto& a,const auto& b){
    return std::tie(b.priority,a.order)<std::tie(a.priority,b.order);
  });
  for(const auto& section:sections)if(Starts(section.id,"ActorPool"))try{
    Check(p.scriptVersion>=3&&section.id.size()>9,"ActorPool requires script_version=3 and a named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="scope"||name=="label"||name=="prefer"||name=="exclude"||name=="priority",
            "unknown ActorPool field: "+name);
    Program::ActorPool pool;
    pool.id=section.id;
    pool.name=section.id.substr(9);
    pool.label=Trim(Field(fields,"label"));
    pool.global=readGlobalScope(fields,"ActorPool");
    pool.priority=EiemControlRenderRules::Priority(Field(fields,"priority","0"));
    pool.order=p.actorPools.size();
    if(fields.count("prefer")&&!Trim(fields.at("prefer")).empty()){
      for(const auto& raw:EiemControlRenderRules::List(fields.at("prefer"))){
        Check(validActorSource(raw)&&!raw.empty()&&raw!="none"&&raw!="hidden",
              "invalid ActorPool prefer source: "+raw);
        pool.prefer.push_back(raw);
      }
    }
    if(fields.count("exclude")&&!Trim(fields.at("exclude")).empty()){
      for(const auto& raw:EiemControlRenderRules::List(fields.at("exclude"))){
        const auto norm=EiemRigProfile::NormalizeKey(raw);
        Check(!norm.empty(),"invalid ActorPool exclude token: "+raw);
        pool.exclude.push_back(norm);
      }
    }
    Check(!pool.prefer.empty()||!pool.exclude.empty(),"ActorPool requires prefer or exclude");
    Check(p.actorPools.size()<64,"too many ActorPool sections");
    p.actorPools.push_back(std::move(pool));
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  std::stable_sort(p.actorPools.begin(),p.actorPools.end(),[](const auto& a,const auto& b){
    return std::tie(b.priority,a.order)<std::tie(a.priority,b.order);
  });
  for(const auto& section:sections)if(Starts(section.id,"Anchor"))try{
    Check(p.scriptVersion>=3&&section.id.size()>6,"Anchor requires script_version=3 and a named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="scope"||name=="kind"||name=="side"||name=="bones",
            "unknown Anchor field: "+name);
    Check(fields.count("kind")&&fields.count("bones"),"Anchor requires kind and bones");
    Program::AnchorDef anchor;
    anchor.id=section.id;
    anchor.global=readGlobalScope(fields,"Anchor");
    const auto kindText=EiemRigProfile::NormalizeKey(Trim(fields.at("kind")));
    if(kindText=="bone")anchor.kind=Program::ContactRule::AnchorKind::Bone;
    else if(kindText=="pelvis")anchor.kind=Program::ContactRule::AnchorKind::Pelvis;
    else if(kindText=="mouth")anchor.kind=Program::ContactRule::AnchorKind::Mouth;
    else if(kindText=="palm")anchor.kind=Program::ContactRule::AnchorKind::Palm;
    else if(kindText=="chest")anchor.kind=Program::ContactRule::AnchorKind::Chest;
    else throw std::runtime_error("Anchor kind must be bone, pelvis, mouth, palm or chest");
    if(fields.count("side")){
      const auto sideText=EiemRigProfile::NormalizeKey(Trim(fields.at("side")));
      Check(sideText=="left"||sideText=="right","Anchor side must be left or right");
      anchor.leftSide=(sideText=="left");
    }
    for(const auto& raw:EiemControlRenderRules::List(fields.at("bones"))){
      const auto bone=Trim(raw);
      Check(!bone.empty(),"Anchor bones cannot contain empty name");
      anchor.bones.push_back(bone);
    }
    Check(!anchor.bones.empty(),"Anchor requires at least one bone");
    Check(p.anchors.size()<64,"too many Anchor sections");
    Check(p.anchors.emplace(anchor.id,std::move(anchor)).second,"duplicate Anchor section: "+section.id);
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  for(const auto& section:sections)if(Starts(section.id,"Contact"))try{
    Check(p.scriptVersion>=3&&section.id.size()>7,"Contact requires script_version=3 and a named section");
    const auto& fields=section.values;
    for(const auto& [name,value]:fields)
      Check(name=="source_slot"||name=="chain_root"||name=="effector"||name=="target_slot"||name=="target_bone"||
            name=="mode"||name=="target_anchor"||name=="max_distance"||name=="max_angle"||
            name=="offset"||name=="offset_x"||name=="offset_y"||name=="offset_z"||
            name=="pole_offset"||name=="weight"||name=="when"||
            name=="stage"||name=="stages"||name=="timeline"||name=="timelines"||
            name=="match_rotation"||name=="priority","unknown Contact field: "+name);
    Check(fields.count("source_slot")&&fields.count("effector"),"Contact requires source_slot and effector");
    Program::ContactRule contact;
    contact.id=section.id;
    contact.sourceSlot=fields.at("source_slot");
    Check(knownActorSlots.count(contact.sourceSlot)||validNamedId(contact.sourceSlot,"ActorSlot"),
          "Contact source_slot absent: "+contact.sourceSlot);
    if(!actorSlotIds.count(contact.sourceSlot)){p.externalActorSlots.insert(contact.sourceSlot);knownActorSlots.insert(contact.sourceSlot);}
    if(fields.count("chain_root"))contact.chainRoot=Trim(fields.at("chain_root"));
    contact.effector=Trim(fields.at("effector"));
    Check(!contact.effector.empty(),"Contact effector cannot be empty");
    const auto modeText=EiemRigProfile::NormalizeKey(Trim(Field(fields,"mode","two_bone")));
    if(modeText=="two_bone")contact.mode=Program::ContactRule::Mode::TwoBone;
    else if(modeText=="aim_chain")contact.mode=Program::ContactRule::Mode::AimChain;
    else throw std::runtime_error("Contact mode must be two_bone or aim_chain");
    const auto anchorText=EiemRigProfile::NormalizeKey(Trim(Field(fields,"target_anchor","bone")));
    if(anchorText=="bone")contact.targetAnchor=Program::ContactRule::AnchorKind::Bone;
    else if(anchorText=="pelvis")contact.targetAnchor=Program::ContactRule::AnchorKind::Pelvis;
    else if(anchorText=="mouth")contact.targetAnchor=Program::ContactRule::AnchorKind::Mouth;
    else if(anchorText=="palm")contact.targetAnchor=Program::ContactRule::AnchorKind::Palm;
    else if(anchorText=="chest")contact.targetAnchor=Program::ContactRule::AnchorKind::Chest;
    else throw std::runtime_error("Contact target_anchor must be bone, pelvis, mouth, palm or chest");
    for(const char* sf:{"stage","stages"}){
      if(!fields.count(sf)||Trim(fields.at(sf)).empty())continue;
      for(const auto& stId:EiemControlRenderRules::List(fields.at(sf))){
        Check(stageIds.count(stId)||validNamedId(stId,"Stage"),"Contact stage absent: "+stId);
        if(!stageIds.count(stId))p.externalStages.insert(stId);
        contact.stages.insert(stId);
      }
    }
    for(const char* tf:{"timeline","timelines"}){
      if(!fields.count(tf)||Trim(fields.at(tf)).empty())continue;
      for(const auto& tlId:EiemControlRenderRules::List(fields.at(tf))){
        Check(p.timelines.count(tlId),"Contact timeline absent: "+tlId);
        contact.timelines.insert(tlId);
      }
    }
    if(fields.count("target_slot")){
      contact.targetSlot=fields.at("target_slot");
      Check(knownActorSlots.count(contact.targetSlot)||validNamedId(contact.targetSlot,"ActorSlot"),
            "Contact target_slot absent: "+contact.targetSlot);
      if(!actorSlotIds.count(contact.targetSlot)){p.externalActorSlots.insert(contact.targetSlot);knownActorSlots.insert(contact.targetSlot);}
      if(fields.count("target_bone"))contact.targetBone=Trim(fields.at("target_bone"));
      if(contact.targetAnchor==Program::ContactRule::AnchorKind::Bone)
        Check(!contact.targetBone.empty(),"Contact with target_slot and target_anchor=bone requires target_bone");
    }
    if(fields.count("offset"))contact.offset=EiemControlRenderRules::Vector<3>(fields.at("offset"));
    if(fields.count("offset_x"))contact.offsetX=Expression(fields.at("offset_x"),defaults,section.id+".offset_x",true);
    if(fields.count("offset_y"))contact.offsetY=Expression(fields.at("offset_y"),defaults,section.id+".offset_y",true);
    if(fields.count("offset_z"))contact.offsetZ=Expression(fields.at("offset_z"),defaults,section.id+".offset_z",true);
    if(fields.count("max_distance")){
      double md=Number(fields.at("max_distance"));
      Check(std::isfinite(md)&&md>=0.0&&md<=10.0,"Contact max_distance must be in [0, 10]");
      contact.maxDistance=float(md);
    }
    if(fields.count("max_angle")){
      double ma=Number(fields.at("max_angle"));
      Check(std::isfinite(ma)&&ma>0.0&&ma<=180.0,"Contact max_angle must be in (0, 180]");
      contact.maxAngleDeg=float(ma);
    }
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
        auto exprVars=defaults;
        InjectPointerSymbols(exprVars,v.at("value"),p.scriptVersion,p);
        d.computed=Expression(v.at("value"),exprVars,section.id,p.scriptVersion>=2);
        d.computed.IndexExpression();
        RecordUsedPointerSymbols(d.computed.expression,p);
      }
    }
    else if(Starts(section.id,"Action")){
      auto actVars=declared;
      InjectPointerSymbols(actVars,v.at("code"),p.scriptVersion,p);
      auto act=ReadAction({section.id,get("label",section.id),Boolean(get("public","false"))},v.at("code"),actVars,playback,p.scriptVersion);
      for(const auto& step:act.code)RecordUsedPointerSymbols(step.expression,p);
      p.actions.emplace(section.id,std::move(act));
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
      if(v.count("align")){
        Check(u.type=="button"||u.type=="checkbox","UI align requires a button or checkbox");
        const auto& align=v.at("align");
        Check(align=="left"||align=="right","UI align must be left or right");
        u.alignRight=align=="right";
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
          u.type=="stage_camera_toggle"||u.type=="stage_follow_toggle"||u.type=="stage_audio_controls"||u.type=="stage_audio_mix"||
          u.type=="audio_controls");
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
      if(u.type=="action_selector"){
        u.grouped=Boolean(get("grouped","false"));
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
      const auto prio=EiemControlRenderRules::Priority(get("priority","0"));
      const auto enabledText=get("enabled","true");
      p.surfaces.push_back({channel=="wetness"?Surface::Wetness:Surface::Snow,
        Expression(enabledText,defaults,section.id,p.scriptVersion>=2),Expression(v.at("value"),defaults,section.id,p.scriptVersion>=2),
        prio,section.id});
      EiemControlRenderRules::RendererRule rule;
      rule.id=section.id;
      rule.global=true;
      rule.legacyCharacterDefault=true;
      rule.priority=prio;
      rule.action=channel=="wetness"?EiemControlRenderRules::RendererRule::ActionKind::PerDrawWetness
                                    :EiemControlRenderRules::RendererRule::ActionKind::PerDrawSnow;
      rule.whenExpr=EiemRendererQuery::Parse(enabledText,defaults,nullptr,nullptr,true);
      rule.valueExpr=EiemRendererQuery::Parse(v.at("value"),defaults,nullptr,nullptr,true);
      rule.EnsureActions();
      Check(p.rendererRules.size()<128,"too many renderer rules");
      p.rendererRules.push_back(std::move(rule));
    }
    if(Starts(section.id,"Parameter")||Starts(section.id,"Action")||Starts(section.id,"Event")||Starts(section.id,"Binding")||Starts(section.id,"UI")||Starts(section.id,"Audio")||EiemControlRenderRules::IsSection(section.id)||EiemControlRenderRules::IsRuleSection(section.id))p.rawSections[section.id]=section.source;
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  PrepareDerived(p);
  for(const auto& a:p.actions)for(const auto& n:a.second.code){if(n.op==Instruction::Call)Check(Starts(n.target,"Action")&&p.actions.count(n.target),n.where+": action absent: "+n.target);if(n.op==Instruction::Assign&&p.parameters.count(n.target))Check(!p.parameters.at(n.target).IsReadOnly(),n.where+": computed or spring parameter is read only");}
  // Validate call and UI-parent graphs before any execution or drawing.
  auto acyclic=[](const std::map<std::string,std::vector<std::string>>& edges){std::map<std::string,size_t> degree;for(const auto& row:edges){degree.emplace(row.first,0);for(const auto& to:row.second)++degree[to];}std::vector<std::string> ready;for(const auto& row:degree)if(!row.second)ready.push_back(row.first);for(size_t i=0;i<ready.size();++i){auto f=edges.find(ready[i]);if(f!=edges.end())for(const auto& to:f->second)if(--degree[to]==0)ready.push_back(to);}return ready.size()==degree.size();};
  std::map<std::string,std::vector<std::string>> calls;for(const auto& a:p.actions){calls[a.first];for(const auto& n:a.second.code)if(n.op==Instruction::Call)calls[a.first].push_back(n.target);}Check(acyclic(calls),"action call cycle");
  for(const auto& e:p.events)Check(p.actions.count(e.action)&&(Starts(e.action,"Action")||e.action==e.id),e.id+": action absent");
  size_t parameterEventCount=0;
  for(const auto& row:p.parameterEvents){
    auto parameter=p.parameters.find(row.first);
    Check(parameter==p.parameters.end()||!parameter->second.IsReadOnly(),"parameter.changed requires a writable variable: "+row.first);
    parameterEventCount+=row.second.size();
  }
  Check(parameterEventCount<=64,"too many parameter change rules");
  std::map<std::string,std::vector<std::string>> parents;
  for(const auto& row:p.ui){const auto& u=row.second;
    if(!u.parent.empty()){Check(p.ui.count(u.parent),u.id+": UI parent absent");const auto& type=p.ui.at(u.parent).type;Check(type=="group"||type=="row"||type=="tabs"||type=="tab",u.id+": parent is not a layout");Check((type=="tabs")== (u.type=="tab"),u.id+": tab must belong to tabs");}
    else Check(u.type!="tab",u.id+": tab requires tabs parent");
    if(u.type=="slider"||u.type=="number"||u.type=="checkbox"||u.type=="dropdown"){Check(p.parameters.count(u.variable)&&p.parameters.at(u.variable).exposed,u.id+": parameter must be public");Check(u.type!="checkbox"||p.parameters.at(u.variable).type==Type::Boolean,u.id+": checkbox requires bool");Check(u.type!="dropdown"||(p.parameters.at(u.variable).type==Type::Integer&&!p.parameters.at(u.variable).IsReadOnly()),u.id+": dropdown requires a writable int parameter");p.placedParameters.insert(u.variable);}
    if(u.type=="button")Check(p.actions.count(u.action)&&p.actions.at(u.action).exposed,u.id+": action must be public");
    if(u.type=="text"&&!u.variable.empty())Check(defaults.count(u.variable),u.id+": display variable absent");
    parents[u.id];if(!u.parent.empty())parents[u.parent].push_back(u.id);p.children[u.parent].push_back(u.id);
  }Check(acyclic(parents),"UI parent cycle");
  for(const auto& row:p.ui){size_t depth=0;auto node=&row.second;while(!node->parent.empty()){Check(++depth<=64,"UI nesting exceeds 64 levels");node=&p.ui.at(node->parent);}if(row.second.type=="row")Check(p.children[row.first].size()<=64,"UI row exceeds 64 columns");}
  for(auto& row:p.children)std::stable_sort(row.second.begin(),row.second.end(),[&](const auto& a,const auto& b){return std::tie(p.ui.at(a).order,a)<std::tie(p.ui.at(b).order,b);});
  const auto byId=[](const auto& a,const auto& b){return a.id<b.id;};
  std::sort(p.dissolves.begin(),p.dissolves.end(),byId);
  std::sort(p.surfaces.begin(),p.surfaces.end(),byId);
  std::sort(p.rendererRules.begin(),p.rendererRules.end(),byId);
  std::sort(p.globalCloths.begin(),p.globalCloths.end(),byId);
  std::sort(p.faceRules.begin(),p.faceRules.end(),byId);
  std::stable_sort(p.audioRules.begin(),p.audioRules.end(),[](const auto& a,const auto& b){
    return std::tie(b.priority,a.id)<std::tie(a.priority,b.id);
  });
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
#if defined(EIEM_SPLIT_TU_BUILD) && !defined(EIEM_IMPL_CORE_CONTROLS)
Result Execute(const Program& p,const std::string& action,const EiemVariables& base,double elapsed,
               const EiemVariables* effective=nullptr,const ParameterChange* change=nullptr,
               PointerLookupFn pointerLookup=nullptr,void* pointerUser=nullptr,
               const InteractEventPayload* interactEv=nullptr);
#else
#if defined(EIEM_SPLIT_TU_BUILD)
Result Execute(const Program& p,const std::string& action,const EiemVariables& base,double elapsed,
               const EiemVariables* effective=nullptr,const ParameterChange* change=nullptr,
               PointerLookupFn pointerLookup=nullptr,void* pointerUser=nullptr,
               const InteractEventPayload* interactEv=nullptr){
#else
inline Result Execute(const Program& p,const std::string& action,const EiemVariables& base,double elapsed,
                      const EiemVariables* effective=nullptr,const ParameterChange* change=nullptr,
                      PointerLookupFn pointerLookup=nullptr,void* pointerUser=nullptr,
                      const InteractEventPayload* interactEv=nullptr){
#endif
  Check(std::isfinite(elapsed)&&elapsed>=0,"invalid event duration");
  Result out;
  const auto& executable=p.executable;
  const auto& input=effective?*effective:base;
  struct Frame{size_t action;size_t pc=0;size_t scratch=0;};
  // Thread-local reusable buffers eliminate 4 heap allocations per action/hold tick (with re-entrancy fallback).
  struct ExecScratch {
    bool inUse=false;
    std::vector<double> values;
    std::vector<Frame> stack;
    std::vector<size_t> written;
    std::vector<uint8_t> modified;
  };
  static thread_local ExecScratch tlScratch;
  ExecScratch localFallback;
  ExecScratch& sc=tlScratch.inUse?localFallback:tlScratch;
  sc.inUse=true;
  struct ScratchGuard{ExecScratch& s;~ScratchGuard(){s.inUse=false;}} scGuard{sc};

  auto& values=sc.values;
  values.assign(executable.slots.size(),0.0);
  for(size_t i=0;i<values.size();++i)
    if(i!=executable.duration&&(!p.scriptVersion||(i!=executable.eventOld&&i!=executable.eventNew))&&
       (p.scriptVersion<3||(i!=executable.eventVisible&&i!=executable.eventX&&i!=executable.eventY&&
        i!=executable.eventZ&&i!=executable.eventDist&&i!=executable.eventRatio&&i!=executable.eventStroke))){
      const auto& slot=executable.slots[i];
      if(EiemPointerInteract::IsPointerOrInteractToken(slot.name))
        values[i]=pointerLookup?pointerLookup(pointerUser,slot.name):0.0;
      else if(!slot.parameter||!slot.parameter->computed)
        values[i]=input.at(slot.name);
    }
  values.at(executable.duration)=elapsed;
  if(p.scriptVersion&&change){
    values[executable.eventOld]=change->oldValue;
    values[executable.eventNew]=change->newValue;
    if(p.scriptVersion>=3)values[executable.eventVisible]=change->newValue;
  }
  if(p.scriptVersion>=3&&interactEv&&executable.eventX!=size_t(-1)){
    values[executable.eventX]=interactEv->x;
    values[executable.eventY]=interactEv->y;
    values[executable.eventZ]=interactEv->z;
    values[executable.eventDist]=interactEv->distance;
    values[executable.eventRatio]=interactEv->ratio;
    values[executable.eventStroke]=interactEv->stroke;
  }
  const bool hasDerived=!executable.derived.empty();
  bool derivedDirty=hasDerived;
  const auto ensureDerived=[&]{
    if(!derivedDirty)return;
    derivedDirty=false;
    for(auto index:executable.derived){
      const auto& parameter=*executable.slots[index.slot].parameter;
      const auto& formula=parameter.computed;
      auto value=formula.EvaluateIndexed([&](size_t slot){return values[index.inputs[slot]];});
      parameter.Validate(value);
      values[index.slot]=value;
    }
  };
  ensureDerived();
  auto& stack=sc.stack;stack.clear();
  const size_t inputCount=values.size();
  const auto enter=[&](size_t id){
    stack.push_back({id,0,values.size()});
    values.resize(values.size()+executable.actions[id].locals);
  };
  enter(p.actions.at(action).index);
  auto& written=sc.written;written.clear();
  auto& modified=sc.modified;modified.assign(values.size(),0);
  size_t budget=65536;
  while(!stack.empty()){
    Check(budget--!=0,"action instruction budget exceeded");
    auto& frame=stack.back();
    const auto& code=executable.actions[frame.action].steps;
    if(frame.pc==code.size()){values.resize(frame.scratch);stack.pop_back();continue;}
    const auto& n=code[frame.pc++];
    const auto read=[&](size_t slot){return values[slot<inputCount?slot:frame.scratch+slot-inputCount];};
    if(n.op==Instruction::If){ensureDerived();if(!n.expression->EvaluateIndexed(read))frame.pc=n.operand;}
    else if(n.op==Instruction::Jump)frame.pc=n.operand;
    else if(n.op==Instruction::Call)enter(n.operand);
    else if(n.op==Instruction::Let){ensureDerived();values[frame.scratch+n.operand]=n.expression->EvaluateIndexed(read);}
    else if(n.op==Instruction::Assign){
      ensureDerived();
      auto value=n.expression->EvaluateIndexed(read);
      const auto& parameter=executable.slots[n.operand].parameter;
      if(parameter)parameter->Validate(value);
      values[n.operand]=value;
      if(!modified[n.operand]){
        modified[n.operand]=1;
        written.push_back(n.operand);
      }
      if(hasDerived)derivedDirty=true;
    }
    else out.commands.emplace_back(n.op,executable.clips[n.operand]);
  }
  ensureDerived();
  for(auto index:written){
    const auto& name=executable.slots[index].name;
    if(effective&&!base.count(name))throw std::out_of_range("assignment missing from base state");
    out.updates.insert_or_assign(name,values[index]);
  }
  return out;
}
#endif  // !EIEM_SPLIT_TU_BUILD || EIEM_IMPL_CORE_CONTROLS
} // namespace EiemControlProgram

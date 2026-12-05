#pragma once
#include "eiem_author_bone_animation.h"
#include "eiem_expression.h"
#include "eiem_control_render_rules.h"
#include "eiem_keys.h"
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
using Expr=std::shared_ptr<EiemExpression>;
inline void Check(bool ok,const std::string& error){if(!ok)throw std::runtime_error(error);}
inline void Check(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
inline std::string Trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");return a==s.npos?std::string{}:s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);}
inline bool Starts(const std::string& s,const char* prefix){return s.rfind(prefix,0)==0;}
inline std::set<std::string> Dependencies(const Expr& e){std::set<std::string> result;std::vector<const EiemExpression*> todo;if(e)todo.push_back(e.get());while(!todo.empty()){auto n=todo.back();todo.pop_back();if(n->op==EiemExpression::Variable)result.insert(n->variable);if(n->left)todo.push_back(n->left.get());if(n->right)todo.push_back(n->right.get());}return result;}
inline Expr Expression(const std::string& text,const EiemVariables& declared,const std::string& where){std::string error;auto e=EiemExpressionParser(text,error,declared.count("event.new")!=0).Parse();Check(e&&e->Validate(declared,error),where+": "+error);return e;}
inline constexpr unsigned ScriptVersion=1;
template<class Settings> unsigned ReadScriptVersion(const Settings& mod){
  const auto field=mod.find("script_version");
  if(field==mod.end())return 0;
  Check(field->second==std::to_string(ScriptVersion),"[Mod] unsupported script_version: "+field->second);
  const auto controls=mod.find("controls");
  Check(controls!=mod.end()&&controls->second=="ini","[Mod] script_version requires controls=ini");
  return ScriptVersion;
}
enum class Type { Float, Integer, Boolean };
struct Parameter {
  std::string id,variable,label,description,group,uiType;
  Type type=Type::Float;
  double initial=0,minimum=-(std::numeric_limits<double>::max)(),maximum=(std::numeric_limits<double>::max)(),softMin=0,softMax=1;
  bool exposed=false,persistent=false,retain=true;
  Expr computed;
  void Validate(double value)const{
    if(!std::isfinite(value)||value<minimum||value>maximum)
      throw std::runtime_error("parameter outside domain: "+variable);
    if(type!=Type::Float&&value!=std::trunc(value))
      throw std::runtime_error("parameter requires integral value: "+variable);
    if(type==Type::Boolean&&value!=0&&value!=1)
      throw std::runtime_error("parameter requires boolean value: "+variable);
  }
};
struct Instruction {
  enum Op { Assign, Call, Play, Pause, Stop, If, Jump } op=Assign;
  std::string target,where;Expr expression;size_t jump=0;
};
struct Action {std::string id,label;bool exposed=false;std::vector<Instruction> code;size_t index=0;};
struct Event {std::string id,action,trigger="press";EiemKeyChord key;};
struct ParameterEvent {std::string action;bool keyboardOnly=false;};
struct Binding {std::string id,target,part,material,property,channel,variable;Expr value;unsigned component=0;std::string source;};
struct Ui {std::string id,type,parent,label,variable,action,description;int order=0;bool expanded=false;Expr visible,enabled;};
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
struct Executable {
  struct Step {Instruction::Op op;size_t operand;Expr expression;};
  struct Slot {std::string name;std::optional<Parameter> parameter;};
  std::vector<Slot> slots;
  std::vector<std::string> clips;
  std::vector<std::vector<Step>> actions;
  std::vector<size_t> derived;
  size_t duration=0, eventOld=0, eventNew=0;
};
struct Program {
  unsigned scriptVersion=0;
  std::map<std::string,Parameter> parameters;
  std::map<std::string,Action> actions;
  std::vector<Event> events;
  std::map<std::string,std::vector<ParameterEvent>> parameterEvents;
  std::vector<Binding> bindings;
  std::vector<EiemControlRenderRules::DissolveRule> dissolves;
  std::vector<EiemControlRenderRules::CharacterSurface> surfaces;
  std::vector<GlobalCloth> globalCloths;
  std::map<std::string,Ui> ui;
  std::map<std::string,std::vector<std::string>> children;
  std::set<std::string> placedParameters;
  std::vector<std::string> derivedOrder;
  std::map<std::string,std::string> rawSections;
  Executable executable;
};
inline const Binding* MaterialBinding(const Program* program,const char* id){
  if(!program)return nullptr;
  for(const auto& binding:program->bindings)
    if(binding.id==id&&Starts(binding.target,"material."))return &binding;
  return nullptr;
}
inline const std::string* WritableMaterialVariable(const Binding& binding){
  return binding.value&&binding.value->op==EiemExpression::Variable?&binding.value->variable:nullptr;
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
  for(const auto& row:p.parameters)if(row.second.computed){count[row.first]=0;for(const auto& dep:Dependencies(row.second.computed))if(p.parameters.count(dep)&&p.parameters.at(dep).computed){++count[row.first];users[dep].push_back(row.first);}}
  std::vector<std::string> ready;for(const auto& row:count)if(!row.second)ready.push_back(row.first);
  for(size_t i=0;i<ready.size();++i){p.derivedOrder.push_back(ready[i]);for(const auto& user:users[ready[i]])if(--count[user]==0)ready.push_back(user);}
  Check(ready.size()==count.size(),"computed parameter dependency cycle");
}
inline EiemVariables Evaluate(const Program& p,EiemVariables values){for(const auto& name:p.derivedOrder){const auto& d=p.parameters.at(name);auto value=d.computed->Evaluate(values);d.Validate(value);values[name]=value;}return values;}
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
  const auto indexExpression=[&](const Expr& expression){
    if(!expression)return;
    std::vector<EiemExpression*> pending{expression.get()};
    while(!pending.empty()){
      auto node=pending.back();pending.pop_back();
      if(node->op==EiemExpression::Variable)node->variableSlot=slots.at(node->variable);
      if(node->left)pending.push_back(node->left.get());
      if(node->right)pending.push_back(node->right.get());
    }
  };
  for(const auto& name:p.derivedOrder){
    auto index=slots.at(name);
    indexExpression(executable.slots[index].parameter->computed);
    executable.derived.push_back(index);
  }
  executable.clips.assign(clips.begin(),clips.end());
  size_t next=0;
  for(auto& row:p.actions)row.second.index=next++;
  for(const auto& row:p.actions){
    auto& code=executable.actions.emplace_back();
    code.reserve(row.second.code.size());
    for(const auto& instruction:row.second.code){
      auto operand=instruction.jump;
      if(instruction.op==Instruction::Assign)operand=slots.at(instruction.target);
      else if(instruction.op==Instruction::Call)operand=p.actions.at(instruction.target).index;
      else if(instruction.op==Instruction::Play||instruction.op==Instruction::Pause||instruction.op==Instruction::Stop)
        operand=size_t(std::lower_bound(executable.clips.begin(),executable.clips.end(),instruction.target)-executable.clips.begin());
      indexExpression(instruction.expression);
      code.push_back({instruction.op,operand,instruction.expression});
    }
  }
}
inline Action ReadAction(Action a,const std::string& source,const EiemVariables& declared,const std::set<std::string>& clips,unsigned scriptVersion=0){
      std::istringstream input(source);std::string line;size_t lineNumber=0;
      struct Branch{size_t condition;std::vector<size_t> exits;bool hasElse=false;};std::vector<Branch> branches;
      while(std::getline(input,line)){++lineNumber;line=Trim(line);if(line.empty()||line[0]=='#'||line[0]==';')continue;Instruction n;n.where="["+a.id+"] code line "+std::to_string(lineNumber);
        if(Starts(line,"if ")){n.op=Instruction::If;n.expression=Expression(Trim(line.substr(3)),declared,n.where);branches.push_back({a.code.size()});}
        else if(line=="else"||(scriptVersion&&Starts(line,"elseif "))){
          Check(!branches.empty()&&!branches.back().hasElse,n.where+": unexpected branch");
          auto& branch=branches.back();
          a.code[branch.condition].jump=a.code.size()+1;
          branch.exits.push_back(a.code.size());
          n.op=Instruction::Jump;
          if(line=="else")branch.hasElse=true;
          else{
            a.code.push_back(n);
            branch.condition=a.code.size();
            n.op=Instruction::If;
            n.expression=Expression(Trim(line.substr(7)),declared,n.where);
          }
        }
        else if(line=="endif"){
          Check(!branches.empty(),n.where+": unexpected endif");
          const auto& branch=branches.back();
          if(!branch.hasElse)a.code[branch.condition].jump=a.code.size();
          for(auto exit:branch.exits)a.code[exit].jump=a.code.size();
          branches.pop_back();continue;
        }
        else if(Starts(line,"call ")||Starts(line,"play ")||Starts(line,"pause ")||Starts(line,"stop ")){auto at=line.find(' ');auto op=line.substr(0,at);n.target=Trim(line.substr(at+1));n.op=op=="call"?Instruction::Call:op=="play"?Instruction::Play:op=="pause"?Instruction::Pause:Instruction::Stop;if(n.op!=Instruction::Call)Check(clips.count(n.target),n.where+": animation absent: "+n.target);}
        else{auto at=line.find('=');Check(at!=line.npos,n.where+": expected assignment or command");n.target=Trim(line.substr(0,at));Check(EiemVariableName(n.target)&&declared.count(n.target)&&n.target!="$dt",n.where+": undeclared assignment: "+n.target);n.expression=Expression(Trim(line.substr(at+1)),declared,n.where);}
        a.code.push_back(std::move(n));
      }if(!branches.empty())Check(false,a.code[branches.back().condition].where+": missing endif");Check(!a.code.empty(),a.id+": empty action");return a;
}
inline void AddBinding(Program& p,Binding b,EiemVariables& defaults){
      const bool component=b.target=="material.color"||b.target=="material.vector";
      Check(b.target=="material.float"||component||b.target=="part.visible"||b.target=="shape.weight","unsupported binding target: "+b.target);
      if(component){
        const std::string channels=b.target=="material.color"?"rgba":"xyzw";
        Check(b.channel.size()==1&&channels.find(b.channel)!=channels.npos,"invalid material component: "+b.channel);
        b.component=unsigned(channels.find(b.channel));
      }
      b.value=Expression(b.source,defaults,b.id);b.variable="$binding_"+b.id;
      Check(!defaults.count(b.variable),"generated binding variable collision");defaults[b.variable]=0;Parameter d;d.variable=b.variable;d.computed=b.value;p.parameters.emplace(b.variable,std::move(d));p.bindings.push_back(std::move(b));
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
inline bool KeyboardCondition(std::string& condition){
  constexpr char source[]="event.source";
  constexpr char keyboard[]="\"keyboard\"";
  if(!Starts(condition,source))return false;
  condition=Trim(condition.substr(sizeof(source)-1));
  Check(Starts(condition,"=="),"event.source requires == \"keyboard\"");
  condition=Trim(condition.substr(2));
  Check(Starts(condition,keyboard),"unsupported event.source value");
  condition=Trim(condition.substr(sizeof(keyboard)-1));
  if(condition.empty())return true;
  Check(Starts(condition,"&&"),"event.source filter must be followed by &&");
  condition=Trim(condition.substr(2));
  Check(!condition.empty(),"missing condition after &&");
  return true;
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
inline ClothProfileInputs ReadClothProfile(const RuleFields& fields,const EiemVariables& declared,const std::string& id){
  for(const auto& row:fields)
    Check(row.first=="gravity"||row.first=="damping"||row.first=="animation_pose_ratio"||row.first=="angle_restoration"||
          row.first=="angle_limit"||row.first=="angle_limit_stiffness"||
          row.first=="world_inertia"||row.first=="local_inertia"||row.first=="world_inertia_smoothing"||
          row.first=="preview_world_inertia"||row.first=="max_distance"||row.first=="preview_max_distance",
          "unknown ClothProfile field: "+row.first);
  const bool hasLimit=fields.count("angle_limit")!=0;
  Check(hasLimit||!fields.count("angle_limit_stiffness"),"angle_limit_stiffness requires angle_limit");
  const auto read=[&](const char* field,const char* fallback){
    return Expression(Field(fields,field,fallback),declared,id+"."+field);
  };
  const auto optional=[&](const char* field){return fields.count(field)?read(field,""):Expr{};};
  return {read("gravity","0"),read("damping","0.15"),read("animation_pose_ratio","1"),
          optional("angle_restoration"),optional("angle_limit"),
          hasLimit?read("angle_limit_stiffness","0.5"):Expr{},
          optional("world_inertia"),optional("local_inertia"),optional("world_inertia_smoothing"),
          optional("preview_world_inertia"),optional("max_distance"),optional("preview_max_distance")};
}
inline void AddRule(Program& p,const std::string& id,const RuleFields& fields,
                    const std::map<std::string,const RuleFields*>& index,
                    const std::map<std::string,ClothProfileInputs>& clothProfiles,
                    EiemVariables& defaults,const EiemVariables& declared,const std::set<std::string>& clips){
  for(const auto& field:fields)
    Check(field.first=="scope"||field.first=="on"||field.first=="when"||field.first=="enabled"||
          field.first=="target"||field.first=="do"||field.first=="priority"||field.first=="match",
          "unknown Rule field: "+field.first);
  const auto scope=Field(fields,"scope","mod"),on=Field(fields,"on"),target=Field(fields,"target");
  auto condition=Trim(Field(fields,"when"));
  Check(!fields.count("when")||!condition.empty(),"empty Rule when condition");
  const auto command=Trim(fields.at("do"));
  Check(!command.empty(),"missing Rule do command");
  Check(scope=="mod"||scope=="global","Rule scope must be mod or global");
  const bool globalBones=scope=="global"&&target=="game.character.bones";
  Check(!fields.count("match")||globalBones,"match requires target=game.character.bones and scope=global");
  Check(!fields.count("enabled")||(scope=="global"&&on=="part.visibility.changed"),
        "enabled requires a global visibility transition Rule");
  if(scope=="global"){
    auto mod=index.find("Mod");
    Check(mod!=index.end()&&Field(*mod->second,"type")=="logic","global Rules require a Mod with type=logic");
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
      Check(Starts(command,"simulate "),"bone target requires simulate ClothProfile [blend]");
      const auto arguments=Trim(command.substr(9));
      const auto separator=arguments.find_first_of(" \t");
      const auto section=arguments.substr(0,separator);
      auto profile=clothProfiles.find(section);
      Check(profile!=clothProfiles.end(),"ClothProfile section absent: "+section);
      const auto blend=separator==arguments.npos?"1":Trim(arguments.substr(separator));
      p.globalCloths.push_back({profile->second,
        Expression(condition.empty()?"true":condition,defaults,id),Expression(blend,defaults,id),
        {paths.begin(),paths.end()},EiemControlRenderRules::Priority(Field(fields,"priority","0")),id});
      return;
    }
    if(on=="part.visibility.changed"){
      Check(target=="event.part.material_slots"&&Starts(command,"transition "),"visibility event requires event.part.material_slots and transition");
      const auto name=Trim(command.substr(11));
      auto transition=index.find(name);
      Check(Starts(name,"Transition")&&transition!=index.end(),"Transition section absent: "+name);
      auto profile=TransitionProfile(*transition->second);
      const bool keyboard=KeyboardCondition(condition);
      profile.emplace("trigger",keyboard?"keyboard":"shortcut");
      profile.emplace("shaders",ShaderFilter(condition));
      profile.emplace("priority",Field(fields,"priority","0"));
      Check(p.dissolves.size()<16,"too many dissolve rules");
      auto rule=EiemControlRenderRules::ReadDissolve(profile);
      rule.id=id;
      if(fields.count("enabled"))rule.enabled=Expression(fields.at("enabled"),defaults,id);
      p.dissolves.push_back(std::move(rule));
      return;
    }
    Check(on.empty()&&target=="game.character.renderers","unsupported global event or target");
    using Surface=EiemControlRenderRules::CharacterSurface;
    const auto [field,value]=Assignment(command);
    Check(field=="target.per_draw.character_wetness"||field=="target.per_draw.character_snow","unsupported character per_draw channel");
    Check(p.surfaces.size()<16,"too many character surface rules");
    p.surfaces.push_back({field=="target.per_draw.character_wetness"?Surface::Wetness:Surface::Snow,
      Expression(condition.empty()?"true":condition,defaults,id),Expression(value,defaults,id),
      EiemControlRenderRules::Priority(Field(fields,"priority","0")),id});
    return;
  }
  Check(!fields.count("priority"),"priority is supported for global Rules");
  if(!on.empty()){
    Check(target.empty(),"local event Rules operate on the Mod; omit target");
    auto at=on.find('(');
    Check(at!=on.npos&&on.back()==')',"event requires a key chord or variable in parentheses");
    auto event=on.substr(0,at),argument=Trim(on.substr(at+1,on.size()-at-2));
    auto actionVariables=declared;
    if(event=="parameter.changed"){
      Check(EiemVariableName(argument)&&declared.count(argument)&&argument!="$dt","parameter.changed requires a declared variable");
      const bool keyboard=KeyboardCondition(condition);
      p.parameterEvents[argument].push_back({id,keyboard});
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
    std::replace(condition.begin(),condition.end(),'\n',' ');
    const auto code=condition.empty()?command:"if "+condition+"\n"+command+"\nendif";
    p.actions.emplace(id,ReadAction({id,id},code,actionVariables,clips,p.scriptVersion));
    return;
  }
  const auto [field,value]=Assignment(command);
  Binding b;b.id=id;b.source=value;
  constexpr char authoredSlot[]=".material_slots[0]";
  const auto slot=target.rfind(authoredSlot);
  if(slot!=target.npos&&slot+sizeof(authoredSlot)-1==target.size()){
    b.part=target.substr(0,slot);
    auto part=index.find(b.part);
    Check(Starts(b.part,"Part")&&part!=index.end(),"material Rule Part absent: "+b.part);
    b.material=Field(*part->second,"material");
    Check(Starts(b.material,"Material")&&!Starts(b.material,"MaterialTrack")&&!Starts(b.material,"MaterialAnimation")&&
          index.count(b.material),"material Rule requires an authored Material on its Part");
    Check(condition.empty(),"material Rule currently requires an unconditional binding");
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
      if(!condition.empty())b.source="!("+condition+") || ("+value+")";
    }else{
      Check(Starts(field,"target.shape.")&&field.size()>13&&condition.empty(),"unsupported conditional or non-shape Part field");
      b.target="shape.weight";b.channel=field.substr(13);
    }
  }
  AddBinding(p,std::move(b),defaults);
}
template<class Section>void Compile(Program& p,const std::vector<Section>& sections,EiemVariables& defaults,const std::set<std::string>& clips){
  auto declared=defaults;declared["$dt"]=0;
  std::map<std::string,const RuleFields*> index;
  std::map<std::string,ClothProfileInputs> clothProfiles;
  for(const auto& section:sections){
    index.emplace(section.id,&section.values);
    if(Starts(section.id,"ClothProfile"))try{
      clothProfiles.emplace(section.id,ReadClothProfile(section.values,defaults,section.id));
    }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  }
  for(const auto& section:sections)try{
    const auto& v=section.values;auto get=[&](const char* k,const std::string& fallback=std::string{}){auto f=v.find(k);return f==v.end()?fallback:f->second;};
    if(Starts(section.id,"Parameter")){auto& d=p.parameters.at(v.at("variable"));if(v.count("value")){Check(!d.persistent,"computed parameter cannot be persisted");d.computed=Expression(v.at("value"),defaults,section.id);}}
    else if(Starts(section.id,"Action")){
      p.actions.emplace(section.id,ReadAction({section.id,get("label",section.id),Boolean(get("public","false"))},v.at("code"),declared,clips,p.scriptVersion));
    }else if(Starts(section.id,"Event")){Event e;e.id=section.id;e.action=v.at("action");e.trigger=get("trigger","press");Check(e.trigger=="press"||e.trigger=="release"||e.trigger=="hold","invalid event trigger");Check(EiemParseKeyChord(v.at("key"),&e.key),"invalid event key");Check(e.trigger=="press"||!EiemInputCode::Wheel(e.key.vk),"mouse wheel only supports press events");p.events.push_back(std::move(e));}
    else if(Starts(section.id,"Binding")){Binding b;b.id=section.id;b.target=v.at("target");b.part=Starts(b.target,"material.")?std::string{}:get("part");b.material=get("material");b.property=get("property");b.channel=get("channel");b.source=v.at("value");
      AddBinding(p,std::move(b),defaults);
    }else if(Starts(section.id,"Rule")){
      AddRule(p,section.id,v,index,clothProfiles,defaults,declared,clips);
    }else if(Starts(section.id,"Transition")){
      TransitionProfile(v);
    }else if(Starts(section.id,"UI")){Ui u;u.id=section.id;u.type=v.at("type");u.parent=get("parent");u.label=get("label",u.id);u.variable=get("variable");u.action=get("action");u.description=get("description");auto order=Number(get("order","0"));Check(order==std::trunc(order)&&order>=(std::numeric_limits<int>::min)()&&order<=(std::numeric_limits<int>::max)(),"UI order requires a 32-bit integer");u.order=int(order);u.expanded=Boolean(get("expanded","false"));
      Check(u.type=="group"||u.type=="row"||u.type=="tabs"||u.type=="tab"||u.type=="slider"||u.type=="number"||u.type=="checkbox"||u.type=="button"||u.type=="text","unsupported UI type: "+u.type);
      if(v.count("visible"))u.visible=Expression(v.at("visible"),defaults,section.id);if(v.count("enabled"))u.enabled=Expression(v.at("enabled"),defaults,section.id);p.ui.emplace(u.id,std::move(u));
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
        Expression(get("enabled","true"),defaults,section.id),Expression(v.at("value"),defaults,section.id),
        EiemControlRenderRules::Priority(get("priority","0")),section.id});
    }
    if(Starts(section.id,"Parameter")||Starts(section.id,"Action")||Starts(section.id,"Event")||Starts(section.id,"Binding")||Starts(section.id,"UI")||EiemControlRenderRules::IsSection(section.id)||EiemControlRenderRules::IsRuleSection(section.id))p.rawSections[section.id]=section.source;
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  PrepareDerived(p);
  for(const auto& a:p.actions)for(const auto& n:a.second.code){if(n.op==Instruction::Call)Check(Starts(n.target,"Action")&&p.actions.count(n.target),n.where+": action absent: "+n.target);if(n.op==Instruction::Assign&&p.parameters.count(n.target))Check(!p.parameters.at(n.target).computed,n.where+": computed parameter is read only");}
  // Validate call and UI-parent graphs before any execution or drawing.
  auto acyclic=[](const std::map<std::string,std::vector<std::string>>& edges){std::map<std::string,size_t> degree;for(const auto& row:edges){degree.emplace(row.first,0);for(const auto& to:row.second)++degree[to];}std::vector<std::string> ready;for(const auto& row:degree)if(!row.second)ready.push_back(row.first);for(size_t i=0;i<ready.size();++i){auto f=edges.find(ready[i]);if(f!=edges.end())for(const auto& to:f->second)if(--degree[to]==0)ready.push_back(to);}return ready.size()==degree.size();};
  std::map<std::string,std::vector<std::string>> calls;for(const auto& a:p.actions){calls[a.first];for(const auto& n:a.second.code)if(n.op==Instruction::Call)calls[a.first].push_back(n.target);}Check(acyclic(calls),"action call cycle");
  for(const auto& e:p.events)Check(p.actions.count(e.action),e.id+": action absent");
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
    if(u.type=="slider"||u.type=="number"||u.type=="checkbox"){Check(p.parameters.count(u.variable)&&p.parameters.at(u.variable).exposed,u.id+": parameter must be public");Check(u.type!="checkbox"||p.parameters.at(u.variable).type==Type::Boolean,u.id+": checkbox requires bool");p.placedParameters.insert(u.variable);}
    if(u.type=="button")Check(p.actions.count(u.action)&&p.actions.at(u.action).exposed,u.id+": action must be public");
    if(u.type=="text"&&!u.variable.empty())Check(defaults.count(u.variable),u.id+": display variable absent");
    parents[u.id];if(!u.parent.empty())parents[u.parent].push_back(u.id);p.children[u.parent].push_back(u.id);
  }Check(acyclic(parents),"UI parent cycle");
  for(const auto& row:p.ui){size_t depth=0;auto node=&row.second;while(!node->parent.empty()){Check(++depth<=64,"UI nesting exceeds 64 levels");node=&p.ui.at(node->parent);}if(row.second.type=="row")Check(p.children[row.first].size()<=64,"UI row exceeds 64 columns");}
  for(auto& row:p.children)std::stable_sort(row.second.begin(),row.second.end(),[&](const auto& a,const auto& b){return std::tie(p.ui.at(a).order,a)<std::tie(p.ui.at(b).order,b);});
  std::sort(p.dissolves.begin(),p.dissolves.end(),[](const auto& a,const auto& b){return a.id<b.id;});
  std::sort(p.surfaces.begin(),p.surfaces.end(),[](const auto& a,const auto& b){return a.id<b.id;});
  auto initial=Evaluate(p,defaults);for(const auto& row:p.parameters)row.second.Validate(initial.at(row.first));
  for(const auto& section:sections)if(auto profile=clothProfiles.find(section.id);profile!=clothProfiles.end())try{
    profile->second.Evaluate(initial);
    if(profile->second.HasPreviewOverrides())profile->second.Evaluate(initial,true);
  }catch(const std::exception& e){throw std::runtime_error("["+section.id+"] line "+std::to_string(section.line)+": "+e.what());}
  PrepareExecutable(p,defaults,clips);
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
      const auto& parameter=*executable.slots[index].parameter;
      auto value=parameter.computed->EvaluateSlots(values);
      parameter.Validate(value);
      values[index]=value;
    }
  };
  evaluateDerived();
  struct Frame{size_t action;size_t pc=0;};
  std::vector<Frame> stack{{p.actions.at(action).index}};
  std::vector<size_t> written;
  std::vector<bool> modified(values.size());
  size_t budget=65536;
  while(!stack.empty()){
    Check(budget--!=0,"action instruction budget exceeded");
    auto& frame=stack.back();
    const auto& code=executable.actions[frame.action];
    if(frame.pc==code.size()){stack.pop_back();continue;}
    const auto& n=code[frame.pc++];
    if(n.op==Instruction::If){if(!n.expression->EvaluateSlots(values))frame.pc=n.operand;}
    else if(n.op==Instruction::Jump)frame.pc=n.operand;
    else if(n.op==Instruction::Call)stack.push_back({n.operand});
    else if(n.op==Instruction::Assign){
      auto value=n.expression->EvaluateSlots(values);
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

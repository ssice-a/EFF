#pragma once
#include "eiem_custom_gui.h"
#include "eiem_expression.h"
#include "eiem_lua_sandbox.h"
#include "eiem_lua_mod_api.h"
#include "eiem_sampled_animation.h"
#include <cfloat>
#include <cstring>
#include <array>
#include <functional>
#include <optional>

namespace EiemLuaLogic {
struct Declaration {
  struct Key {std::string id,action,trigger;EiemKeyChord chord;};
  std::string id, path, error;
  std::vector<Key> keys;
  std::shared_ptr<const std::string> source;
  bool enabled=true, global=false, environment=false;
  int priority=0;
  template<class Fields> static Declaration Read(const Fields& fields) {
    Declaration script;
    auto path=fields.find("lua_script");
    if(path==fields.end())return script;
    script.path=path->second;
    if(script.path.size()>512||!EiemRelativeFilePath(script.path)||
       std::filesystem::u8path(script.path).extension()!=".lua")
      script.error="lua_script must be a Mod-relative .lua path";
    if(auto enabled=fields.find("lua_enabled");enabled!=fields.end()){
      if(enabled->second=="0"||enabled->second=="false")script.enabled=false;
      else if(enabled->second!="1"&&enabled->second!="true")script.error="lua_enabled expects 0 or 1";
    }
    if(auto scope=fields.find("lua_scope");scope!=fields.end()){
      script.global=scope->second=="global";
      if(!script.global&&scope->second!="mod")script.error="lua_scope expects mod or global";
    }
    if(auto priority=fields.find("lua_priority");priority!=fields.end()){
      double value=0;
      if(!EiemNumber(priority->second,&value)||value!=std::trunc(value)||value < -1000||value > 1000)
        script.error="lua_priority expects an integer between -1000 and 1000";
      else script.priority=int(value);
    }
    return script;
  }
};
struct Shortcut {
  std::string mod, author, id, kind, key;
  bool enabled;
};
struct PartChange {std::string id; bool visible;};
struct Event {
  Shortcut shortcut;
  std::vector<PartChange> parts;
  double elapsed=0;
  const char* source="keyboard";
};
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
using Playback=std::map<std::string,EiemSampledAnimation::Playback>;
struct MaterialOverride {
  enum Kind { Float, Color, Vector };
  std::string shader,mesh,path,property;
  Kind kind=Float;
  std::array<float,4> values{};
};
struct Environment {
  std::optional<float> wetness,snow;
  std::vector<MaterialOverride> materials;
  bool Empty()const{return !wetness&&!snow&&materials.empty();}
};
using ListShortcuts=std::function<const std::vector<Shortcut>&()>;
using ShapeVariable=std::function<const std::string*(const std::string&,const std::string&)>;
struct Context {
  const EiemVariables& values;
  const EiemVariables& defaults;
  const Playback& playback;
  const ListShortcuts& shortcuts;
  int* frameBudget=nullptr;
  const ShapeVariable* shapeVariable=nullptr;
  bool environment=false;
  const EiemControlProgram::Program* program=nullptr;
};
struct Result {
  EiemCustomGui::Requests requests;
  std::vector<std::shared_ptr<const Dissolve>> dissolves;
  Environment environment;
};
class Script {
  static inline size_t aggregateMemory=0; // The logic VM is only used on the game thread.
  lua_State* vm=nullptr;
  size_t used=0;
  int budget=0, handlers=LUA_NOREF, observer=LUA_NOREF, environment=LUA_NOREF;
  int* frameBudget=nullptr;
  const Context* context=nullptr;
  const Event* event=nullptr;
  const std::string* action=nullptr;
  Result pending;
  EiemVariables writes;
  std::map<std::string,std::shared_ptr<const Dissolve>> profiles;
  bool listedShortcuts=false;
  enum Op {Get, Default, Set, Invoke, Trigger, Play, Pause, Stop, AnimationState, Shortcuts, DissolveProfile, Transition, GetShape, SetShape, SetEnvironment,
    GetMaterial, SetMaterial, TweenMaterial, ClearMaterial, OverrideMaterial};
  static Script& Self(lua_State* L){return **static_cast<Script**>(lua_getextraspace(L));}
  static void* Alloc(void* data,void* pointer,size_t before,size_t after){
    auto& used=static_cast<Script*>(data)->used;
    const auto previous=used;
    const auto growth=after>(pointer?before:0)?after-(pointer?before:0):0;
    if(growth&&aggregateMemory+growth>128*1024*1024)return nullptr;
    auto result=EiemLuaSandbox::Allocate(used,pointer,before,after);
    aggregateMemory=aggregateMemory-previous+used;
    return result;
  }
  static void Interrupt(lua_State* L,lua_Debug*){
    auto& self=Self(L);
    if(self.frameBudget)--*self.frameBudget;
    if(--self.budget<=0)luaL_error(L,"Lua callback instruction budget exceeded");
  }
  static int Trace(lua_State* L){luaL_traceback(L,L,lua_tostring(L,1),1);return 1;}
  static const char* Name(lua_State* L,int index){
    size_t length=0;auto name=luaL_checklstring(L,index,&length);
    if(!length||length>256||strlen(name)!=length)luaL_error(L,"invalid Lua target name");
    return name;
  }
  static std::string Symbol(lua_State* L,int index){
    std::string name=Name(L,index);
    if(name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_")!=name.npos)
      luaL_error(L,"invalid Shader symbol");
    return name;
  }
  static double Number(lua_State* L,int index){
    auto value=luaL_checknumber(L,index);
    if(!std::isfinite(value))luaL_error(L,"expected finite number");
    return value;
  }
  static float Float(lua_State* L,int index){
    auto value=Number(L,index);
    if(std::abs(value)>FLT_MAX)luaL_error(L,"number exceeds Shader float range");
    return float(value);
  }
  static void Field(lua_State* L,int index,const char* name){
    lua_pushstring(L,name);lua_rawget(L,index);
  }
  static void Text(lua_State* L,const char* name,const std::string& value){
    lua_pushlstring(L,value.data(),value.size());lua_setfield(L,-2,name);
  }
  static void PushShortcut(lua_State* L,const Shortcut& shortcut){
    lua_createtable(L,0,6);
    Text(L,"mod",shortcut.mod);Text(L,"author",shortcut.author);Text(L,"id",shortcut.id);
    Text(L,"kind",shortcut.kind);Text(L,"key",shortcut.key);
    lua_pushboolean(L,shortcut.enabled);lua_setfield(L,-2,"enabled");
  }
  void RegisterProfile(lua_State* L){
    if(context||handlers!=LUA_NOREF)luaL_error(L,"declare dissolve profiles at script load");
    auto name=Name(L,1);luaL_checktype(L,2,LUA_TTABLE);
    if(profiles.size()>=16||profiles.count(name))luaL_error(L,"invalid or duplicate dissolve profile");
    Dissolve profile;
    Field(L,2,"seconds");profile.seconds=Float(L,-1);lua_pop(L,1);
    if(profile.seconds<.05f||profile.seconds>2)luaL_error(L,"dissolve seconds must be 0.05 to 2");
    Field(L,2,"keyword");profile.keyword=Symbol(L,-1);lua_pop(L,1);
    Field(L,2,"shader");if(!lua_isnil(L,-1))profile.shader=Name(L,-1);lua_pop(L,1);
    if(profile.shader.empty())luaL_error(L,"dissolve profile requires the target Shader name");
    Field(L,2,"progress");profile.progress=Symbol(L,-1);lua_pop(L,1);
    Field(L,2,"mask");if(!lua_isnil(L,-1))profile.mask=Symbol(L,-1);lua_pop(L,1);
    Field(L,2,"texture");
    if(!lua_isnil(L,-1)){
      size_t length=0;auto path=luaL_checklstring(L,-1,&length);profile.texture.assign(path,length);
      if(length>512||!EiemRelativeFilePath(profile.texture)||profile.texture.rfind("assets/",0)!=0)
        luaL_error(L,"dissolve texture requires a game logical assets/ path");
    }
    lua_pop(L,1);
    if(!profile.texture.empty()&&profile.mask.empty())luaL_error(L,"dissolve texture requires a mask property");
    Field(L,2,"visible");profile.visible=Float(L,-1);lua_pop(L,1);
    Field(L,2,"hidden");profile.hidden=Float(L,-1);lua_pop(L,1);
    Field(L,2,"floats");
    if(!lua_isnil(L,-1)){
      luaL_checktype(L,-1,LUA_TTABLE);lua_pushnil(L);
      while(lua_next(L,-2)){
        if(lua_type(L,-2)!=LUA_TSTRING||profile.floats.size()>=16)luaL_error(L,"invalid dissolve float properties");
        auto key=Symbol(L,-2);
        if(key==profile.progress||key==profile.mask)luaL_error(L,"duplicate dissolve property");
        profile.floats.emplace(std::move(key),Float(L,-1));lua_pop(L,1);
      }
    }
    lua_pop(L,1);
    Field(L,2,"colors");
    if(!lua_isnil(L,-1)){
      luaL_checktype(L,-1,LUA_TTABLE);lua_pushnil(L);
      while(lua_next(L,-2)){
        if(lua_type(L,-2)!=LUA_TSTRING||profile.colors.size()>=4)luaL_error(L,"invalid dissolve color properties");
        auto key=Symbol(L,-2);
        if(key==profile.progress||key==profile.mask||profile.floats.count(key))luaL_error(L,"duplicate dissolve property");
        luaL_checktype(L,-1,LUA_TTABLE);
        std::array<float,4> color;
        for(int i=0;i<4;++i){lua_rawgeti(L,-1,i+1);color[i]=Float(L,-1);lua_pop(L,1);}
        profile.colors.emplace(std::move(key),color);lua_pop(L,1);
      }
    }
    lua_pop(L,1);
    Field(L,2,"cutoff");
    if(!lua_isnil(L,-1)){
      luaL_checktype(L,-1,LUA_TTABLE);
      const int table=lua_gettop(L);
      auto& cutoff=profile.cutoff.emplace();
      Field(L,table,"position");cutoff.position=Symbol(L,-1);lua_pop(L,1);
      Field(L,table,"direction");cutoff.direction=Symbol(L,-1);lua_pop(L,1);
      for(const auto* key:{&cutoff.position,&cutoff.direction})
        if(*key==profile.progress||*key==profile.mask||profile.floats.count(*key)||profile.colors.count(*key))
          luaL_error(L,"duplicate dissolve property");
      if(cutoff.position==cutoff.direction)luaL_error(L,"duplicate cutoff property");
      Field(L,table,"axis");luaL_checktype(L,-1,LUA_TTABLE);
      double lengthSquared=0;
      for(int i=0;i<3;++i){
        lua_rawgeti(L,-1,i+1);
        cutoff.axis[i]=Float(L,-1);
        lengthSquared+=double(cutoff.axis[i])*cutoff.axis[i];
        lua_pop(L,1);
      }
      lua_pop(L,1);
      if(lengthSquared==0)luaL_error(L,"cutoff axis must be nonzero");
      const double length=std::sqrt(lengthSquared);
      for(auto& value:cutoff.axis)value=float(value/length);
      Field(L,table,"space");
      if(!lua_isnil(L,-1)){
        const auto space=Symbol(L,-1);
        if(space!="local"&&space!="world")luaL_error(L,"cutoff space must be local or world");
        cutoff.worldSpace=space=="world";
      }
      lua_pop(L,1);
      Field(L,table,"padding");
      if(!lua_isnil(L,-1))cutoff.padding=Float(L,-1);
      lua_pop(L,1);
      if(cutoff.padding<0||cutoff.padding>1)luaL_error(L,"cutoff padding must be 0 to 1");
      Field(L,table,"reverse");
      if(!lua_isnil(L,-1)){
        luaL_checktype(L,-1,LUA_TBOOLEAN);cutoff.reverse=lua_toboolean(L,-1)!=0;
      }
      lua_pop(L,1);
    }
    lua_pop(L,1);
    if(!profile.cutoff&&profile.visible==profile.hidden)luaL_error(L,"dissolve endpoints must differ without a cutoff");
    profiles.emplace(name,std::make_shared<const Dissolve>(std::move(profile)));
  }
  static int Dispatch(lua_State* L) try {
    auto& self=Self(L);auto op=Op(lua_tointeger(L,lua_upvalueindex(1)));
    if(op==DissolveProfile){self.RegisterProfile(L);return 0;}
    if(!self.context)return luaL_error(L,"Mod API requires a Lua callback");
    const auto& context=*self.context;
    if(context.environment&&op!=Get&&op!=Default&&op!=SetEnvironment&&op!=OverrideMaterial&&op!=GetMaterial)
      return luaL_error(L,"on_environment can only read parameters and set character surface effects");
    if(op>=GetMaterial&&op<=ClearMaterial)
      return EiemLuaModApi::Material(L,EiemLuaModApi::MaterialOp(op-GetMaterial),context.program,
                                    context.values,self.writes,self.pending.requests);
    if(op==OverrideMaterial){
      if(!context.environment)return luaL_error(L,"material overrides require on_environment");
      auto& rows=self.pending.environment.materials;
      if(rows.size()>=32)return luaL_error(L,"too many material overrides in one callback");
      luaL_checktype(L,1,LUA_TTABLE);
      auto& row=rows.emplace_back();
      Field(L,1,"shader");row.shader=Name(L,-1);lua_pop(L,1);
      Field(L,1,"mesh");if(!lua_isnil(L,-1))row.mesh=Name(L,-1);lua_pop(L,1);
      Field(L,1,"path");
      if(!lua_isnil(L,-1)){
        size_t length=0;
        auto path=luaL_checklstring(L,-1,&length);
        if(length>512)return luaL_error(L,"material logical path exceeds 512 bytes");
        row.path.assign(path,length);
        if(!EiemRelativeFilePath(row.path)||row.path.rfind("assets/",0)!=0)
          return luaL_error(L,"material path must be a logical assets/ path");
      }
      lua_pop(L,1);
      std::transform(row.path.begin(),row.path.end(),row.path.begin(),[](unsigned char c){return char(std::tolower(c));});
      std::replace(row.path.begin(),row.path.end(),'\\','/');
      Field(L,1,"property");row.property=Symbol(L,-1);lua_pop(L,1);
      Field(L,1,"kind");
      if(!lua_isnil(L,-1)){
        const auto kind=Name(L,-1);
        if(strcmp(kind,"color")==0)row.kind=MaterialOverride::Color;
        else if(strcmp(kind,"vector")==0)row.kind=MaterialOverride::Vector;
        else if(strcmp(kind,"float")!=0)return luaL_error(L,"unknown material override kind: %s",kind);
      }
      lua_pop(L,1);
      Field(L,1,"value");
      if(row.kind==MaterialOverride::Float)row.values[0]=Float(L,-1);
      else{
        luaL_checktype(L,-1,LUA_TTABLE);
        for(int i=0;i<4;++i){lua_rawgeti(L,-1,i+1);row.values[i]=Float(L,-1);lua_pop(L,1);}
      }
      lua_pop(L,1);
      return 0;
    }
    if(op==SetEnvironment){
      if(!context.environment)return luaL_error(L,"set_environment requires on_environment");
      const auto channel=Name(L,1);
      auto& out=self.pending.environment;
      auto* value=strcmp(channel,"snow")==0?&out.snow:
          strcmp(channel,"wetness")==0?&out.wetness:nullptr;
      if(!value)return luaL_error(L,"unknown character surface channel: %s",channel);
      const double intensity=Number(L,2);
      if(intensity<0||intensity>1)return luaL_error(L,"character surface intensity must be 0 to 1");
      *value=float(intensity);
      return 0;
    }
    if(op==Shortcuts){
      if(self.listedShortcuts)return luaL_error(L,"mod.shortcuts may be read once per callback");
      self.listedShortcuts=true;
      auto first=luaL_optinteger(L,1,1);
      if(first<1)return luaL_error(L,"shortcut page offset must be positive");
      const auto& shortcuts=context.shortcuts();
      const auto begin=static_cast<uint64_t>(first-1);
      const auto count=begin<shortcuts.size()?std::min<uint64_t>(256,shortcuts.size()-begin):0;
      lua_createtable(L,int(count),0);
      for(size_t i=0;i<count;++i){PushShortcut(L,shortcuts[begin+i]);lua_rawseti(L,-2,i+1);}
      if(count&&begin+count<shortcuts.size())lua_pushinteger(L,first+count);
      else lua_pushnil(L);
      return 2;
    }
    auto name=Name(L,1);
    int valueIndex=2;
    if(op==GetShape||op==SetShape){
      const auto channel=Name(L,2);
      auto variable=context.shapeVariable?(*context.shapeVariable)(name,channel):nullptr;
      if(!variable)return luaL_error(L,"undeclared shape channel: %s / %s",name,channel);
      name=variable->c_str();valueIndex=3;op=op==GetShape?Get:Set;
    }
    if(op==Transition){
      if(!self.event||self.action)return luaL_error(L,"transition requires on_switch");
      auto profile=self.profiles.find(name);
      if(profile==self.profiles.end())return luaL_error(L,"unknown dissolve profile: %s",name);
      if(self.pending.dissolves.size()>=4)return luaL_error(L,"too many dissolve candidates in callback");
      self.pending.dissolves.push_back(profile->second);return 0;
    }
    if(op==AnimationState){
      auto clip=context.playback.find(name);
      if(clip==context.playback.end())return luaL_error(L,"unknown animation: %s",name);
      const auto& state=clip->second;
      lua_pushstring(L,!state.playing?"stopped":state.paused?"paused":"playing");
      lua_pushnumber(L,state.time);return 2;
    }
    if(op==Get||op==Default||op==Set){
      const auto& values=op==Default?context.defaults:context.values;
      auto value=values.find(name);
      if(value==values.end())return luaL_error(L,"undeclared variable: %s",name);
      if(op!=Set){
        auto pending=self.writes.find(name);
        lua_pushnumber(L,op==Get&&pending!=self.writes.end()?pending->second:value->second);return 1;
      }
    }
    if(self.pending.requests.size()>=64)return luaL_error(L,"too many Mod operations in Lua callback");
    auto value=op==Set?Number(L,valueIndex):0;
    if(op==Set)self.writes[name]=value;
    self.pending.requests.push_back({EiemCustomGui::Operation(op-Set),name,value});
    return 0;
  } catch(const std::exception& error) {return luaL_error(L,"%s",error.what());}
  static int Init(lua_State* L){
    EiemLuaSandbox::Open(L);
    lua_createtable(L,0,17);
    for(const auto& entry : {std::pair<const char*,Op>{"get",Get},{"default",Default},{"set",Set},
      {"invoke",Invoke},{"trigger",Trigger},{"play",Play},{"pause",Pause},{"stop",Stop},
      {"animation_state",AnimationState},{"shortcuts",Shortcuts},{"dissolve_profile",DissolveProfile},{"transition",Transition},
      {"get_shape",GetShape},{"set_shape",SetShape},{"set_environment",SetEnvironment},{"override_material",OverrideMaterial}}){
      lua_pushinteger(L,entry.second);lua_pushcclosure(L,Dispatch,1);lua_setfield(L,-2,entry.first);
    }
    for(int i=0;i<4;++i){
      lua_pushinteger(L,GetMaterial+i);lua_pushcclosure(L,Dispatch,1);
      lua_setfield(L,-2,EiemLuaModApi::MaterialNames[i]);
    }
    lua_pushinteger(L,3);lua_setfield(L,-2,"api_version");
    lua_pushliteral(L,"logic");lua_setfield(L,-2,"context");
    lua_setglobal(L,"mod");
    return 0;
  }
  static int Register(lua_State* L){
    auto& self=Self(L);
    luaL_checktype(L,1,LUA_TTABLE);
    Field(L,1,"actions");
    if(!lua_isnil(L,-1)){luaL_checktype(L,-1,LUA_TTABLE);self.handlers=luaL_ref(L,LUA_REGISTRYINDEX);}
    else lua_pop(L,1);
    Field(L,1,"on_switch");
    if(!lua_isnil(L,-1)){luaL_checktype(L,-1,LUA_TFUNCTION);self.observer=luaL_ref(L,LUA_REGISTRYINDEX);}
    else lua_pop(L,1);
    Field(L,1,"on_environment");
    if(!lua_isnil(L,-1)){luaL_checktype(L,-1,LUA_TFUNCTION);self.environment=luaL_ref(L,LUA_REGISTRYINDEX);}
    return 0;
  }
  static int InvokeCallback(lua_State* L){
    auto& self=Self(L);
    if(self.context->environment){
      lua_rawgeti(L,LUA_REGISTRYINDEX,self.environment);
      lua_call(L,0,0);
      return 0;
    }
    if(self.action){
      if(self.handlers==LUA_NOREF)return luaL_error(L,"script has no actions table");
      lua_rawgeti(L,LUA_REGISTRYINDEX,self.handlers);
      Field(L,lua_gettop(L),self.action->c_str());
      if(!lua_isfunction(L,-1))return luaL_error(L,"unknown Lua action: %s",self.action->c_str());
    }else lua_rawgeti(L,LUA_REGISTRYINDEX,self.observer);
    PushShortcut(L,self.event->shortcut);
    lua_pushstring(L,self.event->source);lua_setfield(L,-2,"source");
    lua_pushnumber(L,self.event->elapsed);lua_setfield(L,-2,"elapsed");
    lua_createtable(L,int(self.event->parts.size()),0);
    for(size_t i=0;i<self.event->parts.size();++i){
      const auto& part=self.event->parts[i];
      lua_createtable(L,0,2);Text(L,"id",part.id);
      lua_pushboolean(L,part.visible);lua_setfield(L,-2,"visible");lua_rawseti(L,-2,i+1);
    }
    lua_setfield(L,-2,"parts");
    lua_call(L,1,0);
    return 0;
  }
  bool Call(int args,int results){
    budget=100;
    int fn=lua_gettop(vm)-args;
    lua_pushcfunction(vm,Trace);lua_insert(vm,fn);
    auto status=lua_pcall(vm,args,results,fn);
    if(status!=LUA_OK){const auto message=lua_tostring(vm,-1);error=message?message:"Lua error";lua_pop(vm,1);}
    lua_remove(vm,fn);
    return status==LUA_OK;
  }
public:
  std::string error;
  Script()=default;
  Script(const Script&)=delete;
  Script& operator=(const Script&)=delete;
  ~Script(){if(vm)lua_close(vm);}
  void Disable(std::string reason){
    error=std::move(reason);
    if(vm){lua_close(vm);vm=nullptr;}
    profiles.clear();writes.clear();pending={};
  }
  bool Load(const std::string& source,const std::string& path,int* remaining=nullptr){
    if(vm||source.size()>256*1024){error="Invalid Lua script extent or state";return false;}
    vm=lua_newstate(Alloc,this);
    if(!vm){error="Cannot allocate Lua state";return false;}
    *static_cast<Script**>(lua_getextraspace(vm))=this;
    lua_sethook(vm,Interrupt,LUA_MASKCOUNT,1000);
    frameBudget=remaining;
    struct Reset {int*& current;~Reset(){current=nullptr;}} reset{frameBudget};
    lua_pushcfunction(vm,Init);if(!Call(0,0))return false;
    if(luaL_loadbufferx(vm,source.data(),source.size(),path.c_str(),"t")!=LUA_OK){
      error=lua_tostring(vm,-1);lua_pop(vm,1);return false;
    }
    if(!Call(0,1))return false;
    lua_pushcfunction(vm,Register);lua_insert(vm,-2);
    return Call(1,0);
  }
  bool Observes()const{return observer!=LUA_NOREF;}
  bool SetsEnvironment()const{return environment!=LUA_NOREF;}
  std::optional<Result> Run(const Context& current,const Event& input,const std::string* actionName=nullptr){
    if(!error.empty()||(current.environment?!SetsEnvironment():!actionName&&!Observes()))return {};
    context=&current;event=&input;action=actionName;
    frameBudget=current.frameBudget;
    writes.clear();pending={};listedShortcuts=false;
    lua_pushcfunction(vm,InvokeCallback);
    const bool success=Call(0,0);
    context=nullptr;event=nullptr;action=nullptr;frameBudget=nullptr;
    if(!success){Disable(std::move(error));return {};}
    return std::move(pending);
  }
};
}

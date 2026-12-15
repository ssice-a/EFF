#pragma once
#include "eiem_control_program.h"
#include "eiem_custom_gui.h"
#include "eiem_lua_sandbox.h"
#include <cfloat>
#include <cstring>

namespace EiemLuaModApi {
enum MaterialOp { GetMaterial, SetMaterial, TweenMaterial, ClearMaterial };
inline constexpr const char* MaterialNames[]={"get_material","set_material","tween_material","clear_material"};
inline const char* Name(lua_State* L,int index){
  size_t length=0;
  const char* name=luaL_checklstring(L,index,&length);
  if(!length||length>256||strlen(name)!=length)luaL_error(L,"invalid Lua target name");
  return name;
}
inline double Number(lua_State* L,int index){
  const auto value=luaL_checknumber(L,index);
  if(!std::isfinite(value)||std::abs(value)>FLT_MAX)luaL_error(L,"expected a finite Shader float");
  return value;
}
inline int Material(lua_State* L,MaterialOp op,const EiemControlProgram::Program* program,
                    const EiemVariables& values,EiemVariables& pending,EiemCustomGui::Requests& requests){
  const auto id=Name(L,1);
  const auto binding=EiemControlProgram::MaterialBinding(program,id);
  if(!binding)return luaL_error(L,"undeclared material binding: %s",id);
  if(op==GetMaterial){
    const auto variable=EiemControlProgram::WritableMaterialVariable(*binding);
    auto staged=variable?pending.find(*variable):pending.end();
    lua_pushnumber(L,staged==pending.end()?values.at(binding->variable):staged->second);
    return 1;
  }
  const auto value=op==ClearMaterial?0:Number(L,2);
  const auto seconds=op==TweenMaterial?Number(L,3):0;
  if(op==TweenMaterial&&(seconds<=0||seconds>60))
    return luaL_error(L,"material tween duration must be greater than 0 and at most 60 seconds");
  const auto variable=op==SetMaterial?EiemControlProgram::WritableMaterialVariable(*binding):nullptr;
  if(op==SetMaterial&&(!variable||!program->parameters.count(*variable)||program->parameters.at(*variable).IsReadOnly()))
    return luaL_error(L,"material binding requires a writable parameter: %s",id);
  if(requests.size()>=64)return luaL_error(L,"too many Mod operations in Lua callback");
  using Request=EiemCustomGui::Operation;
  const auto operation=op==SetMaterial?Request::SetMaterial:
      op==TweenMaterial?Request::TweenMaterial:Request::ClearMaterial;
  requests.push_back({operation,id,value,seconds});
  if(variable)pending[*variable]=value;
  return 0;
}
}

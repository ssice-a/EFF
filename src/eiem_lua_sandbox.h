#pragma once
#include "../deps/lua/lua.h"
#include "../deps/lua/lauxlib.h"
#include "../deps/lua/lualib.h"
#include <cstdlib>
#include <initializer_list>

namespace EiemLuaSandbox {
inline void* Allocate(size_t& used, void* pointer, size_t before, size_t after) {
  if (!pointer) before = 0;
  if (!after) { used -= before; free(pointer); return nullptr; }
  constexpr size_t limit = 16 * 1024 * 1024;
  if (after > limit || used - before > limit - after) return nullptr;
  auto next = realloc(pointer, after);
  if (next) used = used - before + after;
  return next;
}
inline void Open(lua_State* vm) {
  const struct { const char* name; lua_CFunction open; } libraries[] = {
    {LUA_GNAME, luaopen_base}, {LUA_MATHLIBNAME, luaopen_math}, {LUA_STRLIBNAME, luaopen_string},
    {LUA_TABLIBNAME, luaopen_table}, {LUA_UTF8LIBNAME, luaopen_utf8}
  };
  for (const auto& lib : libraries) { luaL_requiref(vm, lib.name, lib.open, 1); lua_pop(vm, 1); }
  // Only the host can catch exhaustion of the instruction budget.
  for (const auto* name : {"dofile","loadfile","load","collectgarbage","pcall","xpcall","print",
                          "setmetatable","getmetatable","warn"}) {
    lua_pushnil(vm); lua_setglobal(vm, name);
  }
}
}

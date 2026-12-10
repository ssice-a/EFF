# Lua 逻辑迁移到 INI

Mod 逻辑由 [INI 控制程序](ini-control-program.md) 执行。旧 `[LuaScript…]`、`[LuaKey…]` 和 `[Mod]` 中的 `lua_script`、`lua_enabled`、`lua_scope`、`lua_priority` 已停止支持。

- 将按键处理写成 `[Event…]` 和 `[Action…]`，继续用 `[Parameter…]` 共享状态。
- 换装消融使用 `[Dissolve…]`，角色湿润和积雪使用 `[CharacterSurface…]`。可参考 [EFF-Functions](../examples/EFF-Functions/)（如 [Outfit-Dissolve](../examples/EFF-Functions/Outfit-Dissolve/mod.ini) 与 [Character-Weather](../examples/EFF-Functions/Character-Weather/mod.ini)）。保留原 Mod ID、变量名和兼容的值域后，原有 `state.ini` 仍可读取。
- `gui_script` 仍可用于 [可选的旧版作者窗口](custom-mod-gui.md)。作者窗口通过已有接口调用 INI 动作和参数。

此前的接口见 [v2.0.23 的 Lua 说明](https://github.com/ssice-a/EFF/blob/v2.0.23/docs/lua-mod-logic.md)。

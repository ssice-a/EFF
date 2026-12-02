# Lua 运行时逻辑

将 [EFF-Functions](../examples/EFF-Functions) 文件夹复制到 `plugin/mods`，然后按 F10。它的 `mod.ini` 声明两个独立的 Lua 入口，各自可用 `enabled=0` 停用。若已安装旧的独立 `Hotkey-Dissolve`，请移走旧目录，避免两个脚本同时提交消融过渡。

- `dissolve.lua` 订阅已安装 Mod 的快捷键切换，对兼容的部件应用自下而上的消融。冷遮罩由游戏异步读取，最多等待 250 毫秒，读取成功后自动开始本次消融。超时或加载失败时应用按键选择的显隐状态。脚本开头的 `seconds` 是完整过渡的秒数，默认 `0.78`，可设为 `0.05` 到 `2`。发光强度用 `_DissolveEmissiveEdge` 调节，颜色用 `_DissolveEmissiveColor` 调节。保存后按 F10。
- `weather.lua` 控制角色材质的湿润和积雪。在 **Ins → 功能 Mod → 参数** 打开「覆盖角色雨雪材质」，用两个开关和 0–1 强度滑块独立调节。原版和 Mod 角色都能生效，条件是当前 Renderer 的材质支持游戏的角色雨雪通道。关闭某个开关后，该效果恢复使用游戏提供的强度。场景天气仍由游戏控制。

参数页按所选 Mod 显示控件。有多个 Mod 提供参数时，可用参数页顶部的下拉框切换。

## INI 入口

```ini
[Mod]
format=3
id=MyMod
lua_script=scripts/logic.lua
lua_enabled=1
lua_scope=mod
lua_priority=0

[LuaKeyOutfit]
key=Ctrl+F8
action=outfit
trigger=press
```

`lua_script` 是 Mod 目录内的相对路径。`lua_enabled=0` 停用这个入口，编辑后按 F10。`lua_scope` 默认 `mod`，仅接收本 Mod 的切换。`global` 允许观察所有已安装实例。纯逻辑包用 `type=logic`，可声明参数、键和面板。已有模型包保留原来的 Mod 类型。

同一个 Mod 可以在 `[Mod]` 中保留上述 Lua 入口，并为每个额外脚本加一个 `[LuaScript…]`。每段可设置 `path`、`enabled`、`scope` 和 `priority`。需要覆盖角色材质湿润或积雪的全局功能脚本声明 `environment=1`，并返回 `on_environment` 回调。回调按参数变化刷新，调用 `mod.set_environment(channel, value)` 控制 `wetness` 或 `snow`，值域为 0–1。省略通道表示交回游戏。同一个通道有多个脚本声明时，优先级高者胜出。实际表现取决于材质所用的 Shader 和游戏的渲染设置。

`LuaKey` 可声明 `press`、`release` 或 `hold`，沿用 EFF 总面板里该 Mod 的「按键切换」开关。`hold` 回调可从 `event.elapsed` 读取帧间隔。旧 `gui_script` 可继续返回绘制函数。同一个文件也可由两个入口加载并返回 `{ draw=..., actions=..., on_switch=... }`。`mod.context` 可区分 `gui` 与 `logic`，逻辑入口的 `mod.api_version` 为 `3`。两个入口各有独立 Lua 状态，共用 EFF 的 Mod 参数和动画状态。在同 ID 的输出目录重导模型时，Blender 会保留已有 Lua 声明。

## 回调和接口

```lua
return {
    actions = {
        outfit = function(event)
            local pose = mod.get_shape("PartBody", "Expression")
            mod.set_shape("PartBody", "Expression", 1 - pose)
            mod.invoke("ActionOutfit")
            mod.play("Entry")
        end,
    },
    on_switch = function(event)
        for _, part in ipairs(event.parts) do
            -- part.id is the Part section ID, part.visible is its new state.
        end
    end,
}
```

| 接口 | 作用 |
| --- | --- |
| `mod.get(name)`、`mod.default(name)`、`mod.set(name, value)` | 读取、写入本 Mod 的声明参数和作者默认值。材质参数沿用 INI 的 `material.float`、`material.color`、`material.vector` 绑定。 |
| `mod.get_shape(part, channel)`、`mod.set_shape(part, channel, value)` | 通过本 Mod 已声明的形态键绑定读写同一参数。 |
| `mod.invoke(id)`、`mod.trigger(id)` | 调用本 Mod 的 INI Action 或 cycle/press 按键切换。 |
| `mod.play(id)`、`mod.pause(id)`、`mod.stop(id)`、`mod.animation_state(id)` | 控制本 Mod 的动画组，以及查询播放状态和时间。 |
| `mod.shortcuts(first)` | 返回 `entries, next`。`first` 默认 `1`，每页最多 256 项，每项含 `mod`（安装实例 ID）、`author`（作者 ID）、`id`、`kind`、`key`、`enabled`。`next` 为下一页起点或 `nil`。每个回调可读取一页。 |
| `mod.dissolve_profile(id, profile)`、`mod.transition(id)` | 加载脚本时声明过渡，在 `on_switch` 为当前变化的部件提交候选。 |

`on_switch` 在 EFF 提交切换且 Part 的显隐表达式发生变化后收到事件。事件包含快捷键列表同名字段、`source`（`keyboard`、`panel` 或 `external`）和 `parts`。模型装配、F10 状态迁移、单独改滑块均不会触发。基于显隐 Part 的贴图或材质切换可使用此事件。直接驱动材质数值的 Action 可以由 Lua 自行编排。

## 本 Mod 的材质

Lua 逻辑和自定义面板都可用 `[Binding…]` 的段名访问 Float、颜色分量和向量分量。Blender 公开材质参数时会生成这种绑定。

| 接口 | 作用 |
| --- | --- |
| `mod.get_material("BindingWet")` | 读取当前绑定求值。 |
| `mod.set_material("BindingWet", 0.6)` | 写入绑定直接引用的可写 `[Parameter…]`，与 Ins 滑块共用数值、范围和持久化规则。 |
| `mod.tween_material("BindingWet", 1, 0.4)` | 从当前绑定值或同一过渡的当前值出发，按秒线性推进。到达目标后恢复当时的绑定值。 |
| `mod.clear_material("BindingWet")` | 立即结束该绑定的过渡。 |

过渡时长为大于 0 且不超过 60 秒，F10 或隐藏全部 Mod 时结束。需要多段或可编辑曲线时，使用该 Mod 声明的材质动画组。

## 全局材质

在 `scope=global`、`environment=1` 的脚本中，`on_environment` 可用 `mod.override_material` 提交临时材质参数。适用于原版和 Mod 模型。每次回调提交本轮的完整覆盖，开关关闭时省略对应规则。

```lua
return {
    on_environment = function()
        if mod.get("$enabled") == 0 then return end
        mod.override_material({
            shader = "HGRP/CharacterNPR_Skin",
            property = "_DissolveEmissiveEdge",
            kind = "float",
            value = mod.get("$intensity"),
        })
    end,
}
```

必须提供精确 Shader 名。可加 `mesh` 匹配精确 Mesh 名，也可加 `path` 匹配模型 Prefab 的逻辑资源路径。作用范围包括游戏已登记的世界、角色页和 NPC 模型，以及指定路径经游戏 Prefab 加载流程实例化的场景网格。已存在且尚未登记的场景物件需要重新加载。支持的属性类型是 `float`、`color`、`vector`，颜色和向量用四个数值。效果由对应 Shader 对逐 Renderer 属性的读取方式决定。

同一 Renderer 材质槽的同一属性优先采用最高优先级的规则，同优先级沿用安装实例及脚本 ID 顺序。覆盖在游戏的原始属性块和当前 Mod 材质输出上应用。去掉规则或换槽时恢复底层数值。

## 多脚本共存

每个已安装实例拥有独立 Lua 状态。写入沿用 EFF 的参数校验和事务提交。全局脚本可以读取其他 Mod 的快捷键与显隐事件，写入权限只涵盖自己声明的参数和动画，以及本次显隐的过渡候选。回调或事务校验失败时，丢弃该回调的全部待提交操作，释放这个实例的逻辑虚拟机。修复脚本后按 F10 可重新启用。F10 重建订阅和 Lua 状态，并按 EFF 原有规则迁移持久参数。

Lua 快捷键与全局观察者各自使用每帧调用次数、指令数和耗时预算。预算涵盖首次运行脚本、回调和提交，累计耗时达到约 2 ms 后，这组本帧不再开始新调用。已经开始的调用可以运行到它的指令上限。错过的事件不会重放，下一次从先前跳过的观察者或快键绑定开始，已提交的 INI 切换照常执行。日志以 `[LUA-LOGIC-BUDGET]` 记录限额。多个 Mod 可以复用同一个按键、变量名或配方 ID，各自按所属实例执行。Lua 快捷键精确匹配修饰键，例如 `F8` 与 `Ctrl+F8` 可以分别绑定。

同一次切换先采用部件所属 Mod 提交的候选，其次采用已收到事件的全局观察者提交的候选。全局候选按 `lua_priority` 从高到低排序，同优先级按安装实例 ID 排序。每个 Renderer 采用第一个兼容且能取得遮罩请求的方案。遮罩仍在加载时，部件暂时保留当前显隐。其余观察者仍可处理自己的参数和动画。过渡完成、原生材质换槽、部件回收或热重载时，通过原有材质输出恢复路径收尾。

过渡配置包含当前 Shader 名、keyword、阈值字段 `progress`、首尾阈值 `visible` 和 `hidden`、时长 `seconds`。也可声明 `floats`、`colors`、`mask` 和 `texture`。遮罩使用当前游戏的 `assets/...` 逻辑路径，由 ResourceManager 解析。更换消融配方时按目标 Shader 提供对应字段，无须重新编 DLL。源贴图、渲染队列和阴影代理沿用原有装配。兼容检查或资源请求失败时部件按原节奏切换。

可选的 `cutoff` 表为过渡增加一个扫过网格的裁切平面。EFF 在过渡期间沿指定的世界空间方向投影 Renderer 当前的包围盒。快速反按时从当前进度回退。

| 字段 | 含义 |
| --- | --- |
| `position` | 接收裁切平面位置的浮点 Shader 属性，例如 `_CutOffPosY`。 |
| `direction` | 接收世界空间方向的 Vector4 Shader 属性，例如 `_CutOffDirection`，W 为 0。 |
| `space` | `local` 使用 Renderer 的局部轴，由 EFF 转到世界空间。`world` 直接使用世界轴。默认 `local`。 |
| `axis` | 三个分量组成的方向。`space = "world"` 时，`{0, -1, 0}` 沿世界竖轴，`{1, 0, 0}` 沿世界横轴。EFF 会将方向归一化。 |
| `padding` | 包围盒两端各外扩的比例，取值 0–1，默认 0。 |
| `reverse` | 交换显示与隐藏使用的裁切位置端点，供裁切极性不同的 Shader 使用，默认 `false`。 |

使用裁切时，可以让 `visible` 和 `hidden` 取同一个值，使噪声阈值保持固定。`dissolve.lua` 的角色 Shader 配方用世界轴 `{0, -1, 0}` 让隐藏从底部开始，用 `0.75` 把噪声分布居中到前沿。示例在 `floats` 中用 `_UseCutOff = 1` 打开裁切，用 `_UseDissolve` 设置前沿的噪声强度。

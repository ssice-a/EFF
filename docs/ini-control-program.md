# INI 参数、执行逻辑与 Ins 面板

`mod.ini` 是资源装配与控制逻辑的入口。DLL 编译其中的声明，按键和 Ins 面板调用同一个执行器；材质、显隐、形态键和已有动画播放器使用同一套 Mod 变量。Blender 导出、导入和再次导出保留这些声明，不生成另一份 `controls.effres`。

触发、匹配、目标和动作语法见 [INI 规则](ini-rule-syntax.md)。

本轮提供的是通用执行层。强度、UV 速度等是作者选用的参数名称，不是独立的控制器类型。需要随时间变化的数值交给已有动画时间轴；按键动作适合切换、赋值、运算及播放控制。

## 复杂逻辑与运行成本

用变量保存状态，用条件和可复用的 Action 描述状态变化。按键和 Ins 控件共用同一控制状态。材质、显隐和形态键通过绑定消费生效值，时间相关的变化通过现有动画播放器求值。

打开游戏或按 F10 时，DLL 解析逻辑并校验动作、依赖和目标。运行时执行已准备的动作，只返回本次写入和播放器命令。合并生效值与校验成功后才提交。原 `[LuaScript…]` 和 `[LuaKey…]` 逻辑入口已移除。独立的旧版作者窗口可用 `legacy_lua_panels=true` 启用。

动作在编译阶段把变量、跳转、调用目标和动画 ID 转为索引。骨骼规则、事件动作和持续绑定共用局部变量、分支与数学函数，表达式在加载时生成指令。材质和形态键继续使用控制状态的生效值缓存。同一帧引用同一原生骨的辅助骨规则共享 Transform 读取，写回沿用变化检测。目标加载仍沿用逻辑 Mesh 命中和 PFB 生命周期。动画、材质过渡和特效由各自的执行器推进。

目前跨 Mod 的 INI 渲染规则支持换装消融和角色表面湿润、积雪。INI 面板的控件见下文，旧版图片按钮仍由可选作者窗口提供。后续扩展应分别量测控制计算、资源准备和 Unity 提交，并用同一逻辑的原生 C++ 实现作为对照。

## 全局换装消融与角色表面

在功能 Mod 的 `[Mod]` 中设置 `format=3`、`type=logic` 和 `controls=ini`。作者可用 `[Rule…]` 和 `[Transition…]` 配置换装消融、湿润和积雪，游戏启动或 F10 时编译。已有 `[Dissolve…]` 与 `[CharacterSurface…]` 配置仍可读取。示例见 [Outfit-Dissolve](../examples/EFF-Functions/Outfit-Dissolve/mod.ini) 与 [Character-Weather](../examples/EFF-Functions/Character-Weather/mod.ini)。

- `[Dissolve…]` 根据 `shaders` 列表匹配当前材质。`trigger=keyboard` 针对键盘切换，`trigger=shortcut` 也接受面板及外部的切换请求。`seconds` 为过渡时长，范围 0.05–2 秒。`keyword`、`progress`、`visible`、`hidden`、`float.*` 和 `color.*` 定义 Shader 属性。`mask` 与 `texture` 可指定原生遮罩，`texture` 使用游戏的 `assets/…` 逻辑路径。`cutoff.position`、`cutoff.direction`、`cutoff.space`、`cutoff.axis` 和 `cutoff.padding` 配置扫过网格的平面。`cutoff.space=world` 和 `cutoff.axis=0, -1, 0` 配合示例中的 Shader 让隐藏从底部开始。
- `[CharacterSurface…]` 选择 `channel=wetness` 或 `channel=snow`，由 `enabled` 表达式决定是否覆盖当前通道，`value` 表达式提供 0–1 的强度。可通过 `[Parameter…]` 和 `[UI…]` 暴露开关及滑块。规则应用于游戏支持该表面通道的角色材质，包括未安装角色 Mod 的模型；两个效果各自决定是否覆盖。
- 多条规则适用时，`priority` 高的先应用。同优先级按加载顺序处理。F11 暂停全局效果，重新启用后按当前控制值恢复。

## Blender 作者操作

作者继续使用已有可视控件，不需要创建变量、填写内部参数名或编辑文本：

- 网格显隐和款式：在 3D 视图侧栏的 EFF 网格切换面板中设置分组、款式和按键。
- 材质切换：在对象的材质切换控件中设置槽位、选项和按键。
- 形态键：在形态键控制面板中接管当前形态键，设置显示名称、默认值、范围和按键；内部通道标识由插件维护。
- 在 EFF「材质参数」面板查看、新增、编辑或删除已公开的字段。也可以从材质字段右侧直接公开一个分量。
- 动画：继续使用统一动画面板与 Blender 时间轴，设置片段、采样和播放方式。
- 特效：继续使用特效根对象的挂载、默认播放和快捷键控件。

导出时插件自动生成相应的 INI 声明，与资源装配一起校验。导入时恢复可编辑的控件，并保留其余自定义逻辑。修改已恢复控件的默认值、名称或范围后再次导出，作者设置会更新对应的声明。

以下文法用于说明运行时协议和开发适配器，并非 Blender 作者的操作步骤。任意 INI 动作或 Ins 布局并未自动转换成一个可视化脚本/布局设计器；现有面板负责其已支持的操作。

## 执行层最小例子

下面展示自动装配层可使用的声明结构。实际输出在 `[Mod]` 中使用 `controls=ini`，同一变量只有一份默认值声明。

```ini
[ParameterEnabled]
variable=$enabled
type=bool
default=true
public=true
persist=true
label=显示流光

[ParameterSpeed]
variable=$speed
type=float
default=1
min=0
max=10
ui.min=0
ui.max=3
public=true
label=流动速度
description=此变量由下面的绑定写入作者选择的材质参数。

[ParameterEffectiveSpeed]
variable=$effective_speed
value=$enabled * $speed
public=true
min=0
max=10
label=当前速度

[ActionToggle]
public=true
label=切换流光
code=
    if $enabled
        $enabled = false
    else
        $enabled = true
    endif

[EventToggle]
key=F7
trigger=press
action=ActionToggle

[UISettings]
type=group
label=流光设置
expanded=true

[UIEnabled]
parent=UISettings
variable=$enabled
order=1

[UISpeed]
parent=UISettings
variable=$speed
order=2

[UIEffective]
type=text
parent=UISettings
variable=$effective_speed
label=当前速度
order=3
```

参数声明和 UI 不会自动改变 Shader。作者需要绑定到实际资源，例如：

```ini
[BindingFlowSpeed]
target=material.float
material=MaterialFlow
property=_ExampleSpeed
value=$effective_speed

[BindingFlowVisibility]
target=part.visible
part=PartFlow
value=$enabled
```

这里的 `MaterialFlow`、`PartFlow` 必须是同一 INI 已声明的资源标识；`_ExampleSpeed` 是占位参数名，须改为该 Shader 实际支持的 float 属性。DLL 不猜测哪个 Shader 字段代表速度。材质绑定通过已有的实例属性块适配器应用，保留原游戏属性和共享材质身份。`part.visible` 与 Part 已有 `visible=` 条件同时成立时才显示。

## 参数与实际值

`[Parameter…]` 以节 ID 和 `variable=$名称` 声明参数。支持 `float`、`int`、`bool`；默认类型为 `float`。

| 字段 | 含义 |
| --- | --- |
| `default` | 作者默认值；缺省为兼容 Constants 值或 0 |
| `min` / `max` | 硬范围；动作、UI 与状态恢复都必须满足 |
| `ui.min` / `ui.max` | 滑块软范围；必须在硬范围之内 |
| `ui.type` | `slider` 或 `number`。公开参数未被布局中的输入控件引用时，也会按此形式显示在面板 |
| `public` | 是否公开给 Ins 的参数控件；默认 false。派生参数始终只读 |
| `persist` | 是否跨进程保存；默认 false，兼容已有 Constants 持久化声明 |
| `reload` | `preserve`（默认）保留兼容的运行值；`reset` 在 F10 后恢复作者默认 |
| `value` | 只读派生表达式；不能被动作、滑块或动画直接写入，也不能持久化 |
| `label` / `description` | 显示名称与说明 |

F10 按旧默认值、当前运行值、新默认值合并：运行值仍等于旧默认时采用作者的新默认；运行值已被按键、动作或面板修改且仍兼容时保留。此规则也适用于兼容 Constants 的持久变量和动画倍率；`reload=reset` 始终使用新默认值。兼容的动画相位继续保留，修改倍率不重置相位。

硬范围可省略；UI 可用软范围缩小操作区间。整数必须是整数，布尔值必须为 0 或 1。没有指定 UI 软范围时优先使用硬范围，未指定的下界默认为 0，上界默认为 `max(1, default)`；负数或大范围参数应显式设置合适的 `ui.min/ui.max`。缺省值直接继承原数值精度。与旧 Constants/Control 声明不一致的重复定义会报错。

按键、面板滑块、动画速度和动作写入都经过同一状态提交入口。写入先校验类型、硬范围、只读状态及原有动画速度限制，再提交数值并接管动画通道；失败保留原值与原动画。旧 Key 目标也必须满足声明，连续 `hold` 只用于 float 参数，不能写入派生参数。同一批面板命令按顺序执行，后一个动作读取前一个成功提交后的生效值。生效值按 Mod 分别缓存，一个 Mod 的变化不重算其他未变化 Mod。

动画采样的首次文件读取或校验失败按 Mod 隔离，面板显示该 Mod 的动画错误，其余 Mod 的时间轴继续推进。同一代采样资源的失败会缓存，避免每帧重复读取；替换资源后通过 F10 发布新代。

EFF 的片段时间轴可以随游戏进入或退出过场。同一动画组仍可用按键、面板或作者动作启停、暂停和拖动时间轴。游戏角色的世界位置和朝向由游戏控制。片段采样驱动显示骨架、适用的表情和形态键以及已绑定的附加模型。新 F10、F11 和外观切换请求在游戏结束剧情接管后提交。

作者骨架的动画姿态先于布料求解写入，作者物理链沿用导出的模拟与混合权重。游戏自己的 IK 和布料继续驱动原生骨架，显示骨架按片段采样。显示姿态暂无独立实时 IK 求解。

运行时区分两种值：

- **设定值**：按键、动作、面板或持久化保存的基础值。
- **生效值**：叠加当前动画采样，并计算派生表达式后的值。属性绑定和显隐读取它。

面板滑块编辑设定值；被动画驱动时另显示生效值，悬停可查看变量名、两种值以及驱动动画。派生参数只读。动作表达式从当时的生效值读取，只提交动作显式赋值的变量，避免把其他动画通道全部写回设定值。手动写入某个动画通道会通过原有播放器的通道接管规则停止冲突片段。

## 表达式和动作

表达式支持数值、`true/false`、`$变量`、括号、取负、`!`、`+ - * / %`、比较、`&&` 和 `||`。逻辑运算短路。除零、非有限结果和参数越界均报错。派生参数按依赖顺序计算，循环依赖在加载时拒绝。

`[Action…]` 使用 `code=`，后续指令缩进写入；支持赋值、嵌套 `if/else/endif`、`call ActionId`，以及 `play/pause/stop ClipId`。Clip ID 是 `[Animation…]` 节名去掉 `Animation` 前缀后的 ID。不要求给动作公开 UI；`public=true` 才能被面板按钮调用。

```ini
[ActionStart]
code=
    $enabled = true
    play Flow

[ActionStop]
code=
    stop Flow
    $enabled = false
```

上例要求实际存在 `[AnimationFlow]`。动画的数值轨道、骨骼轨道、时间轴和采样文件继续使用现有格式；本轮未增加另一套动画系统。动画速度变量可以声明为公开参数，仍受现有播放器“速度必须大于 0”等校验约束。

动作先在临时变量集执行；全部成功才提交变量与播放器命令。失败不会只完成前半段赋值。调用环在编译时拒绝，每次执行最多 65,536 条指令；无任意脚本、文件访问或网络操作。

`[Event…]` 用 `key`、`trigger`、`action` 绑定输入。触发方式为 `press`（默认）、`release`、`hold`。只有动作表达式可以读取 `$dt`：hold 为本次输入处理的秒数，press/release 和面板按钮为 0。hold 是底层输入事件；连续动画通常直接使用时间轴。打开面板或游戏失焦时停止物理按键动作，但继续观察按键状态，恢复焦点不会凭空产生一次按下事件。Ins、F10 等全局保留键不能被 Mod 占用。

## 属性绑定

属性绑定适配器见下表。

| `target` | 其他字段 | 用途 |
| --- | --- | --- |
| `material.float` | `material`、`property`、`value` | 写入一个材质 float 属性 |
| `material.color` | `material`、`property`、`channel`、`value` | 写入颜色的 `r`、`g`、`b` 或 `a` 分量 |
| `material.vector` | `material`、`property`、`channel`、`value` | 写入四分量向量的 `x`、`y`、`z` 或 `w` 分量 |
| `part.visible` | `part`、`value` | 为已有 Part 增加显隐条件 |
| `shape.weight` | `part`、`channel`、`value` | 驱动一个形态键通道 |

绑定的 `value` 可以是变量或表达式。同一个属性不能同时声明多个写入者。内部合成通道由编译器生成，不是作者要维护的变量，也不会再导出为另一套声明。

已有 EffectAttachment 的启用变量继续读取统一生效值。特效时序使用原有挂载与动画机制。

## 声明式 UI

在 Ins 的「参数」页选中 Mod，即可查看 `[UI…]` 定义的布局，以及未摆入布局的公开参数。作者摆入布局的参数只在指定位置显示，继续遵循布局的显隐和启用条件。其余公开参数根据 `ui.type` 或参数类型生成控件，并兼容旧控件。内部变量可以用 `public=false` 留给动作和规则使用，是否保存由 `persist` 单独决定。

「按键切换」页显示 Mod 的快捷键。绑定按下或松开事件的公开动作可直接点击执行，调用的动作和 `[UI…]` 中对应按钮一致。兼容模式下提供独立 Lua 窗口的 Mod，可在该 Mod 的「参数」页展开「作者窗口」来授权并打开。

支持 `group`（折叠组）、`row`（等宽列）、`tabs/tab`、`slider`、`number`、`checkbox`、`button`、`text`。使用 `parent` 组织层级，`order` 指定同级整数顺序，同序按节 ID 排列；`visible` 和 `enabled` 可以写表达式。slider/number/checkbox 引用公开参数，checkbox 要求 bool，button 引用公开动作。text 可显示变量的生效值。

`[UI…]` 只引用 `variable` 时，控件类型默认取参数的 `ui.type`，布尔值用复选框，其余数值用滑块。只引用 `action` 时使用按钮。省略 `label` 则继承参数或动作的标签。没有自定义布局时，`public=true` 已足够在 Ins 显示参数。

按钮和复选框可设置 `align=right`，使控件右边缘对齐当前列或内容区的右边缘。默认值为 `left`。按钮文字变化时，右对齐的按钮向左伸缩。折叠组中的直接子行使用双列布局时，将右列按钮或复选框设为右对齐，可使它与组标题右边缘齐平。空间不足时从列首绘制。下面的示例假设已声明公开动作 `ActionCycle`。

```ini
[UIStyleGroup]
type=group
label=服装

[UIStyleRow]
type=row
parent=UIStyleGroup

[UIStyleName]
type=text
parent=UIStyleRow
order=1
label=款式

[UIStyleButton]
type=button
parent=UIStyleRow
order=2
action=ActionCycle
label=款式一
align=right
```

UI 按钮产生与按键相同的动作命令，UI 线程不直接修改游戏对象。父子环、缺失参数/动作、非法控件组合在加载时拒绝；布局最多嵌套 64 层，单 row 最多 64 列。运行期 UI 表达式出错会显示诊断，不破坏其他控件的绘制。

## F10 与作者往返

只修改控制/UI/绑定等声明、且资源文件与资源/目标声明未变化时，F10 发布控制代际，避免重建模型资源。同一 Mod 安装目录内以 `variable=$名称` 作为参数的稳定状态身份，Parameter 节 ID、标签或布局改名不重置状态。变量仍可写、类型未改变且旧值满足新范围时，默认保留运行值；`reload=reset`、只读转可写、类型改变或旧值越出新范围时使用作者默认值。兼容的整个动画集合保留播放相位及暂停/停止状态；轨道内容、采样资源身份/通道映射或播放定义改变时重新准备播放器，尚未实现逐片段迁移。

加载出错时保留该 Mod 上一次有效程序，面板显示原因；修正 INI 后再按 F10。若同时改动了不安全的资源载荷，候选代际会被拒绝。真正删除 `mod.ini` 仍表示移除 Mod。旧面板排队的命令不能跨代际写入新程序。

Blender 将导入的执行层声明保存在包内部；选择 LOD 子集合内的网格仍可找到所属包。不会额外创建控制文本。新建工程从正常可视控件生成声明，作者不手工添加参数变量。多个包合并导出时仍校验相同声明 ID、默认值和按键设置是否冲突。

新导出会把同一受控变量的默认值、范围、标签、公开和持久化设置合并到一条 `[Parameter…]` 声明。简单内部变量可以继续用 `[Constants]`，循环和按住可以直接用 `[Key…]`。复杂条件与命令集中写在 `[Action…]` 和 `[Rule…]` 中。

导入的 Part ID 保留，不因改对象名而改变；复制对象产生重复 Part ID 时导出会明确拒绝，需要独立标识。INI 材质绑定会保留被驱动的材质资源，即使材质静态参数没有编辑。被 INI 绑定接管的形态通道不会再生成自动控制。可视控件只更新它实际负责的参数字段，其他动作、事件、表达式和 Ins 布局保留。

在 Blender 的 EFF 材质编辑器里，点击字段右侧的「公开为参数」，选择分量与显示形式。导出使用当前材质值生成 `[Parameter…]` 的 `default`，用 `[Rule…]` 的 `target=Material…` 选择材质。例如 `do=target.color._BaseColor.a = $alpha` 只改 A 分量。滑块的作者范围同时约束拖动和直接输入。材质关键帧也通过规则连接到同一套动画采样，见 [材质与动画规则](ini-rule-syntax.md#材质与动画使用同一套规则)。

## 验证边界

覆盖共享 C++ 编译/执行器、Python 调用同一原生编译器、运行时按键/面板/动画/材质适配器、F10 保留与恢复、真实 ImGui/D3D 控件输入，以及 Blender 5.2 的导入/编辑/再导出。自动化使用受控运行时接口，不等于已验证实际游戏 Shader 画面；本轮没有实机画面验收。

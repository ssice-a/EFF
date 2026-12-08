# EFF INI 脚本语言

本页定义 INI 脚本的语法、作用域和执行顺序。已发布的 v2.0.25 支持 `script_version=1`、参数变更规则的 `event.old` / `event.new` 和嵌套分支。当前源码支持事件动作、骨骼规则和持续绑定共用的 `let`、分支及 `min`、`max`、`clamp`、`lerp`。通用字符串比较、缺值传播和 `known()` 仍为草案。实现入口见 [INI 控制程序](ini-control-program.md) 和 [INI 规则](ini-rule-syntax.md)。

`script_version=2` 扩展材质规则。`target=Material…` 指定已声明的作者材质，`when=animation.sampled($channel)` 将其属性绑定到播放器的当前采样输出。原有部件材质槽与骨骼规则见 [INI 规则](ini-rule-syntax.md#材质与动画使用同一套规则)。

## 1. 范围与文件格式

`mod.ini` 继续承载 Format 3 的资源、装配和控制声明。网格、材质、贴图、动画、挂点和物理沿用现有资源格式。脚本用资源 ID 引用它们。

```ini
[Mod]
format=3
id=CoatExample
controls=ini
script_version=2
```

- `script_version` 适用于该 Mod 的控制语法。`script_version=1` 从 EFF v2.0.25 起可用。`script_version=2` 需要配套更新游戏 DLL 与作者工具。省略时使用旧版兼容语义。支持此字段的 DLL 对未知版本报告错误。
- 文件使用 UTF-8，可带 BOM，接受 LF 和 CRLF。节标题与字段从行首开始。节名沿用 ASCII 字母、数字、下划线、点和连字符。节名和字段名区分大小写，重复声明报错。
- `do`、`code`、`when` 可写为一行，或在字段之后使用缩进续行。空格和 Tab 都可续行，推荐每层四空格。`when` 的续行合成一个表达式，`do` 与 `code` 保留语句换行。新增的多行语法仅影响这三个字段，旧过渡及骨链配置沿用原续行规则。
- 行首第一个非空白字符为 `#` 或 `;` 时为整行注释。字符串内的这两个字符是字面内容。一条动作语句占一个逻辑行。最后一行可省略换行。

首版使用已有输入、参数、部件、材质槽和动画播放器。只开放下文列出的事件及条件。原生 Animator 状态、具体剧情片段、装备、移动和任务等留待各自的数据入口验证后扩充。既有全局消融、雨雪与骨链示例继续按其领域语义解释。

## 2. 声明如何配合

| 节 | 负责的内容 | 常用写法 |
| --- | --- | --- |
| `[Parameter…]` | 保存状态，或者计算派生值 | `variable=$style`、`default=0`、`value=$strength * 0.5` |
| `[Action…]` | 声明一段可复用的动作 | `code=play Entry`，或写多行分支 |
| `[Rule…]` | 连接触发、目标、条件和操作，也可声明持续绑定 | `on=parameter.changed($style)`、`target=PartCoat`、`when=…`、`do=…` |
| `[UI…]` | 公开作者选择的参数和动作 | `type=slider`、`variable=$strength`，或 `type=button`、`action=ActionEntry` |

`[Key…]` 继续用于简单显隐和循环款式。`[Event…]` 继续用于把按键映射到已有 Action。`[Binding…]` 和 Part 的 `visible=`、`shape.*` 仍按现有语义处理。每个功能可以采用适合的入口。只用一次的动作直接写进规则，多处共用时再提取 Action。

## 3. 参数、设定值与公开控件

```ini
[ParameterStrength]
variable=$strength
type=float
default=0.45
min=0
max=1
public=true
ui.type=slider
persist=true
label=亮度

[ParameterGlow]
variable=$glow
value=$strength * 0.6
```

- 数值参数为 `float`、`int` 或 `bool`，默认 `float`。整数写入必须是精确整数。布尔写入接受 `true`、`false` 或数值 `0`、`1`。硬范围通过 `min/max` 定义，越界写入报错。滑块的 `ui.min/ui.max` 可缩小操作范围。
- `public=true` 允许 Ins 提供控件。`persist=true` 跨进程保存设定值。`reload=preserve` 是默认策略，保留仍兼容的非默认设置。未改过的值采用新默认。`reload=reset` 在 F10 恢复新默认值。
- `value=` 定义只读派生参数。变量依赖在编译时明确，循环报错。派生值可公开为文本读数。
- 设定值由动作、旧式按键或面板提交。生效值叠加现有动画采样，再计算派生参数。表达式默认读取生效值。一次动作内，后续语句可读取前面暂存的参数值和受其影响的派生值。参数身份继续使用安装实例与 `$变量名`。

## 4. 规则和事件

| 字段 | 要求与默认行为 |
| --- | --- |
| `do` | 必填。事件规则执行动作，持续规则计算目标字段，骨骼规则可写姿势偏移。 |
| `on` | 省略时为持续绑定。有值时，由对应事件触发。 |
| `target` | 局部持续规则明确指定目标。局部事件规则省略目标，在本 Mod 内执行动作。全局事件使用该事件支持的目标。 |
| `when` | 选填。条件能读取的字段取决于事件和目标。材质采样绑定使用 `animation.sampled($channel)`。 |
| `scope` / `priority` | 默认作用域为本 Mod。全局功能沿用 `scope=global`、`type=logic` 及现有优先级。 |

### 首版事件

| `on` 写法 | 触发时机与能读取的字段 |
| --- | --- |
| `key.press(F7)` | 一次按下。支持现有组合键写法，例如 `key.press(Ctrl+F7)`。 |
| `key.release(F7)` | 按键从按下变为松开，并且当时允许处理该快捷键。 |
| `key.hold(F7)` | 按住且允许输入期间，沿用现有 `$dt` 秒数。面板单次动作的 `$dt` 为 0。 |
| `parameter.changed($style)` | 基础设定值成功提交并发生变化后。可读取 `event.old`、`event.new`，以及现有调用链能确认的 `event.source`。动画逐帧采样和 F10 状态迁移沿用现有静默边界。 |
| `part.visibility.changed` | EFF 提交状态或采样动画，使一个 Part 的显隐条件发生变化时。当前由全局材质过渡消费。F10 状态迁移不触发。 |

`when=` 开头可用 `event.source == "…"` 筛来源，再用 `&&` 接其余条件。`"keyboard"` 包含物理键盘、鼠标和手柄快捷键，`"panel"` 包含 Ins 直接编辑和快捷键按钮，`"external"` 表示外部控制入口。`"animation"` 供显隐规则匹配动画逐帧采样。点击播放或拖动时间轴得到的即时变化按操作来源归类。省略来源时，v1 的显隐规则接受这些来源，旧版显隐规则继续接受快捷键入口。物理按键继续受游戏焦点、Ins、保留键及 Mod 按键授权约束。普通模型 Mod 的物理按键继续要求画面中有该 Mod 实例，款式值仍由同一安装实例的模型共享。

参数规则用这次提交前后的设定值作为 `event.old` 和 `event.new`。一次输入级联中同一参数规则最多执行一次。每批新提交的规则依节 ID 排序，排在已待执行的规则之后。`event.new` 保留原事件的值，直接读取 `$变量` 会取得当前生效值。

### 规则目标和条件字段

| 写法 | 用途 |
| --- | --- |
| `target=PartCoat` | 选已声明部件的实际实例，可写显隐或形态键。 |
| `target=PartCoat.material_slots[0]` | 选作者 Part 的材质槽。索引从 0 开始，首版沿用每个作者 Part 对应一个材质槽。 |
| `target=MaterialCoat` | v2，作用于使用该作者材质的部件。可持续计算数值或连接动画采样。 |
| `target=game.character.face` | v2，驱动角色原生 `SkeletalMorph` 表情通道（`target.face.<ctrl>`）或原生表情预设（`do=expression <preset> [weight]`），支持 `scope=mod` / `scope=global`、`match=`、`mode=override\|replace\|additive` 与视觉层剧情覆盖。 |
| `source=BoneThigh` 与 `target=BoneGuide` | 读取同一实例的源骨姿势，写入目标辅助骨的姿势偏移。 |
| `target=event.part.material_slots` | 选这次换装事件携带的材质槽，供现有全局过渡使用。 |
| `target.shader` | 材质槽兼容判断，可用 `==`、`!=` 和布尔组合。 |

对象范围来自既有 Mod 装配和事件。事件规则携带目标时只作用于对应实例与代际。持续绑定也应用于后来注册的相关实例。匹配不到运行时对象时，记录可聚合的诊断，其他有效绑定继续工作。未声明的目标 ID、未知事件、错误属性或上下文缺失由编译器报告。

## 5. 动作、嵌套和引用

动作由顺序语句、赋值和分支组成。用 `endif` 关闭每一层。`elseif` 和 `else` 归最近一层未关闭的 `if`。同层从上到下只执行第一个成立的分支。`else` 最多一个且放最后。缩进只影响 INI 续行，分支层级由关键字决定。

```ini
[RuleCoatEntry]
on=parameter.changed($style)
do=
    if event.new == 2
        let strength = clamp($strength, 0, 1)
        if strength > 0
            play Entry
        endif
    elseif event.new == 3
        play Alternate
    else
        stop Entry
        stop Alternate
    endif
```

上例假定已在现有资源节声明 `Entry` 与 `Alternate`，切换时的片段互斥关系沿用播放器配置。若两段片段可以同时播放、作者希望换款时强制互斥，可以在对应 `play` 前显式写 `stop`。

### 并播与共享时间轴

同一个动作中的多条 `play` 会一起提交。互不冲突的片段可以各自播放。需要共用定位、暂停和速度时，给它们声明一条时间轴。以下假定已有 `[AnimationBody]` 和 `[AnimationProp]`：

```ini
[TimelineEntry]
clips=Body, Prop
loop=false

[RulePlayEntry]
on=key.press(NUMPAD0)
do=play TimelineEntry
```

`clips` 第一段提供速度，时间轴总长取最长段。短段按自身 `loop` 设置循环或保持末帧，整组结束同时清除输出。也可以在 Ins 的动画下拉框启动时间轴，拖动时间、暂停或继续都会作用于整组。拖到末端时，与时间轴等长的片段显示自己的最后一帧。单独停止某段后，其余成员继续。要停止整组，用 `stop TimelineEntry` 或 Ins 的「停止整组」。

两段作者骨骼动画写到同一骨骼时，条目顺序靠后的段优先，剩余轨道继续各自播放。占用同一标量通道、作者 Transform 或原生特效层级的片段有独占关系。同一时间轴内最多允许一段接管游戏身体骨骼的动画与一段独立的表情动画配对并播，不允许两段同时接管游戏身体或两段同时写入表情轨道。跟随游戏 Animator 状态的片段使用游戏时钟。

| 语句 | 语义 |
| --- | --- |
| `$strength = 0.5` | 暂存一个可写参数的设定值。 |
| `let gain = $strength * 0.6` | 定义只读局部值，供当前动作块内后续语句使用。 |
| `call ActionEntry` | 调用完整 Action 节 ID，沿用当前事件和目标。 |
| `play Entry` | 引用 `[AnimationEntry]` 对应 Clip ID，开始、重播或恢复暂停，沿用播放器行为。 |
| `pause Entry` | 沿用现有的暂停/继续切换行为。 |
| `stop Entry` | 停止片段并交还其播放通道。 |
| `transition TransitionOutfit` | 引用已有过渡配置，适用目标由显隐事件与过渡适配器验证。 |

`let` 从声明结束至当前块结束可用。内层可读取外层值，禁止遮蔽当前可见名称。每个分支有自己的块作用域。Action 调用的局部变量独立，所需的事件/目标字段在编译时检查调用入口。递归和调用环报错。首版使用无参调用，资源和目标引用静态解析。

## 6. 表达式与正式语法

以下 EBNF 适用于已经从 INI 提取的脚本文本。`NL` 为逻辑行结束。标记之间可以有空格或 Tab。动作中的表达式写在同一行。`when` 的续行以空格连接。

```ebnf
action        = statement, { statement } ;
block         = { statement } ;
statement     = assignment, NL
              | "let", identifier, "=", expression, NL
              | "call", section_id, NL
              | ("play" | "pause" | "stop"), clip_id, NL
              | "transition", section_id, NL
              | conditional ;
conditional   = "if", expression, NL, block,
                { "elseif", expression, NL, block },
                [ "else", NL, block ], "endif", NL ;
assignment    = destination, "=", expression ;
destination   = parameter | writable_path ;
binding       = writable_path, "=", expression ;
parameter     = "$", identifier ;

expression    = disjunction ;
disjunction   = conjunction, { "||", conjunction } ;
conjunction   = equality, { "&&", equality } ;
equality      = comparison, [ ("==" | "!="), comparison ] ;
comparison    = sum, [ ("<" | "<=" | ">" | ">="), sum ] ;
sum           = product, { ("+" | "-"), product } ;
product       = unary, { ("*" | "/" | "%"), unary } ;
unary         = ("!" | "+" | "-"), unary | primary ;
primary       = literal | parameter | local_name | readable_path | query
              | "(", expression, ")" ;
query         = function_name, "(", [ expression, { ",", expression } ], ")" ;
```

- 标识符首字符为英文字母或下划线，其余可含 ASCII 数字。字符串、数值与关键字是独立词元。完整节 ID 和 Clip ID 按各自的命令参数读取。点分属性路径先确定目标根及字段类型。现有允许特殊字符的形态键名继续从完整目标字段末尾解析。
- 支持有限十进制数值和科学计数法、布尔量与双引号字符串。字符串区分大小写，可用反斜杠转义双引号与反斜杠自身。数值允许在逻辑条件中按零判假。布尔量参与现有数值语义时映射到 0/1。字符串参与同类型的相等比较。
- 常用纯函数为 `min(a,b)`、`max(a,b)`、`clamp(x,min,max)`、`lerp(a,b,t)` 和 `known(x)`。其中 `clamp` 要求下界不高于上界。`lerp` 计算 `a + (b - a) * t`，允许有限的区间外值。运算结果必须有限。
- 算术同级从左到右。`&&` 和 `||` 短路，区间写作 `a < b && b < c`。第一版保留旧写法的独立解析入口，用于兼容已经存在的表达式。
- 字段已声明但当前没有值时视为 `unknown`。比较、算术与取反传播未知。`false && unknown` 为假，`true || unknown` 为真，反过来也成立。`known(x)` 总返回布尔值。`when` 仅在结果为真时命中。`if` 或 `elseif` 读到未知时跳过该组剩余分支，继续下一条语句。需要备用行为时，先显式检查 `known(x)`。

## 7. 持续绑定

持续规则省略 `on`。其 `do` 可以是一条赋值，也可以用 `let` 和分支计算一个输出。同块所有赋值必须写同一目标字段，每条分支路径都必须给出该字段的值。材质与形态键在参与的实例上写入，部件显隐与该 Part 本身的 `visible=` 同时满足时显示。

```ini
[RuleCoatOpacity]
target=PartCoat.material_slots[0]
do=
    let strength = clamp($strength, 0, 1)
    if $style == 2
        target.color._BaseColor.a = lerp(0.5, 1, strength)
    else
        target.color._BaseColor.a = 1
    endif

[RuleCoatVisible]
target=PartCoat
do=target.visible = $style != 0

[RuleCoatShape]
target=PartCoat
do=target.shape.Fold = $fold
```

材质字段沿用 `float.<属性>`、`color.<属性>.<rgba>`、`vector.<属性>.<xyzw>`。示例的属性和形态通道须由目标实际提供。特效可继续通过挂载声明的 `variable=$开关` 驱动，动作赋值或 UI 都写同一份状态。网格款式由既有 Part 和开关管理。V1 中资源结构仍由声明决定。切换贴图、Mesh 或物理结构的命令留在后续能力设计。

规则根据控制状态变化和目标注册等现有生命周期更新。部件显隐的 `when` 为假时由 Part 自身的条件决定。持续写入材质和形态键时，用 `if / else` 给出各分支的输出。DLL 可以让多条材质规则读取同一个动画通道，播放结束或停播后撤回各自的覆盖。一个 Mod 对同一材质分量或形态通道只能声明一个写入来源。

## 8. 快捷键与 Ins

`[Key…]`、`[Event…]`、`on=key.*(...)` 和动画的 `key=` 使用相同的输入名称，大小写均可。一个快捷键由一个主输入和可选的 `Ctrl`、`Shift`、`Alt`、`Win` 组成。

| 输入 | 常用名称 |
| --- | --- |
| 键盘 | `A`–`Z`、`0`–`9`、`F1`–`F24`、`NUMPAD0`–`NUMPAD9`、`NUMPADENTER`、`MAINENTER`、`LEFTCTRL`、`RIGHTSHIFT`、`SEMICOLON`、`PRINTSCREEN`、`MEDIAPLAYPAUSE`、`VOLUMEUP`。其他 Windows 虚拟键可写 `VK` 加十进制或十六进制码，例如 `VK0xE2`。 |
| 鼠标 | `MOUSE1`–`MOUSE5`（主键、副键、中键、两个侧键），`WHEELUP`、`WHEELDOWN`、`WHEELLEFT`、`WHEELRIGHT`。 |
| 标准手柄 | `PAD_A/B/X/Y`、`PAD_LB/RB/LT/RT`、`PAD_BACK/START`、`PAD_LS/RS`、`PAD_DPAD_UP/DOWN/LEFT/RIGHT`、摇杆方向如 `PAD_LS_UP`、`PAD_RS_LEFT`。也支持 `PAD_CROSS`、`PAD_L1` 等别名。系统与分享键为 `PAD_GUIDE`、`PAD_SHARE`，取决于设备和 Windows 是否提供。 |
| 通用控制器 | Windows GameInput 暴露的按钮、轴和帽开关，例如 `JOY_BUTTON1`、`JOY_AXIS2_NEG`、`JOY_AXIS2_POS`、`JOY_HAT1_UP`。编号从 1 开始，按设备的报告顺序，分别支持 256 个按钮、32 根轴和 16 个帽开关。 |

滚轮是瞬时输入，`[Key…]` 支持 `press` 和 `cycle`，事件使用 `key.press`。同方向的多个滚动报告在一次输入采样中按一次触发。鼠标按钮、手柄按钮和轴方向可用于按下、松开及按住。扳机和方向轴达到 60% 时视为按下，回落到 45% 以下时松开。多台同类设备共用对应输入，例如任一手柄都可触发 `PAD_LB`。Windows 缺少 GameInput 时，标准手柄可使用 XInput。滚轮、通用控制器和两个独立的 Enter 依赖 GameInput，`ENTER` 继续匹配普通 Windows Enter。

原有的焦点、Ins 与可见实例约束也适用于新增输入。既有消融规则中的 `event.source == "keyboard"` 继续表示物理快捷键触发，也包含鼠标和手柄。Blender 可以录制键盘与鼠标，通过切换组旁的编辑按钮输入手柄或其他设备的键名。完整短键名见 [输入表](../tools/nativepack/input_keys.def)。

例如用手柄左肩键循环换装，并用鼠标侧键播放同包的入场动画。

```ini
[KeyCoatStyle]
key=PAD_LB
type=cycle
$coat_style=0,1

[RulePreviewEntry]
on=key.press(Ctrl+MOUSE4)
do=play Entry
```

常见写法是先声明一个公开 Action，再让快捷键和面板调用它。参数是否显示由 `public` 决定，是否保存由 `persist` 决定。

```ini
[ActionPreviewEntry]
label=预览入场
public=true
code=play Entry

[RulePreviewKey]
on=key.press(F7)
do=call ActionPreviewEntry

[UIAppearance]
type=group
label=外观
expanded=true

[UIStrength]
type=slider
parent=UIAppearance
variable=$strength
order=1

[UIEntry]
type=button
parent=UIAppearance
action=ActionPreviewEntry
order=2
```

`[UI…]` 沿用 `group`、`row`、`tabs/tab`、`slider`、`number`、`checkbox`、`button`、`text`。共用字段为 `parent`、`order`、`label`、`visible` 和 `enabled`。同顺序时沿用节 ID 排序。公开但未放进布局的参数继续出现在参数页。UI 条件可以读取 Mod 参数及派生值。需要从现行导出入口显示到「按键切换」时，也可用 `[Event…]` 绑定公开动作。

## 9. 执行、错误与兼容

- 启动或 F10 解析语法、静态绑定和依赖，将字段、动作、参数和跳转解析成索引。已有按键、参数事件和对象回调按索引触发求值。维持执行与级联保护，限制针对实际执行工作量。
- 一次事件和一个目标构成一个控制提交。动作暂存赋值与命令，校验失败时放弃本次控制提交。命令按顺序提交给现有适配器，异步结果由该适配器在资源就绪和目标仍有效时应用。事件上下文在该次求值中保持一致。
- 诊断包含文件、节、字段和原始行列。缺少 `endif` 指向未关闭的 `if`。同一动作中的调用环、重复参数、无效引用及不可写目标在编译阶段拒绝。运行时记录动态缺值、越界及适配器错误。
- F10 编译失败时保留最近可用程序。只修改脚本时沿用兼容参数和已有资源。旧式 Key/Event/Binding/Action 与新语法同时存在时，复用各自明确的触发和动作；作者给同一输入声明两个入口，就有两次订阅。Blender 导入和再导出应保存版本、手写语句、引用 ID 与布局，不重复生成已有规则。

验收至少覆盖普通换装、多层分支、同一 Action 从键盘与 Ins 调用、多个实例的绑定及撤回、错误行定位、旧格式，及新 INI 的 Blender 往返。新增游戏匹配数据以后通过增加事件载荷或目标字段接入，继续沿用这套语法。

| 例子 | 预期 |
| --- | --- |
| `when=event.source == "panel" && event.new == 2`，用于参数事件 | 只接受该参数通过面板提交的新值 2。 |
| `when=event.new == 2`，用于持续绑定 | 编译报错，持续绑定没有事件上下文。 |
| `do=$strength = 0.5`，缺少 `on` | 编译报错，持续绑定要求目标属性。 |
| `if` 内嵌套 `if`，内层少一个 `endif` | 编译报错，定位还未关闭的分支。 |
| 规则生效后撤下当前材质覆盖 | 重新取得当前游戏值或仍生效的规则值，其他材质槽不受影响。 |

## 10. Blender 导出与往返

Blender 的可视控件生成本规范的 Format 3 `mod.ini`。作者可以在导出的文件中补写规则。网格、贴图、动画采样和特效使用现有资源导出链路，脚本引用同一份 INI 中的声明。作者工具和游戏 DLL 使用同一套 C++ 编译规则。Python 作者工具通过 `EFF_ControlProgram_Describe` 调用共享编译器。

| Blender 作者操作 | 默认导出 |
| --- | --- |
| 设置网格款式、显隐或循环按键 | 用 `[Parameter…]` 保存款式状态，用 `[Key…]` 提交切换值，Part 通过 `visible=` 读取它。快捷键和 Ins 的款式控件写同一个变量。 |
| 设置同一槽位的材质选项 | 继续生成引用不同材质的 Part 变体，各自用 `visible=` 匹配材质选项值。更换材质与播放动画可由同一个切换组触发。 |
| 给某个款式添加动画或挂载特效 | 追加 `on=parameter.changed($款式变量)` 规则。用 `event.new` 选择动作，动画用 `play` / `stop`，特效沿用 `[AttachEffect…]` 的 `variable=` 开关。 |
| 新建独立的动画或特效快捷键组 | 用 `on=key.press(...)` 或 `on=key.release(...)` 触发动作。需要共用动作时生成 `[Action…]`。若该快捷键还要沿用 Ins 的「按键切换」入口，使用 `[Event…]` 引用同一个 Action。一个操作只生成一个物理按键入口。 |
| 公开材质或形态键参数 | 用 `[Parameter…]` 声明默认值、范围与公开方式。v2 用持续 `[Rule…]` 绑定到材质或指定 Part 槽。形态键可直接沿用 `shape.<通道>=`。需要显式安排 Ins 布局时才生成对应 `[UI…]`。 |
| 导出材质关键帧 | v2 用 `when=animation.sampled($channel)` 和 `do=target.<属性> = $channel` 将属性连接到 `[Animation…]` 的标量轨道。采样资源、时间轴与骨骼轨道沿用现有声明。 |
| 选择要导出的资源 | 动画、网格、材质、挂载与物理保持各自的声明。切换组依赖的导出资源按已有范围规则收集，最终校验所有引用。 |

例如在 Blender 建一个 F7 循环的外套款式组，给款式 1 添加入场动画和挂载光效。下面是导出的控制部分，假定包内已声明 `PartCoat`、`AnimationEntry`，且 `AttachEffectCoatGlow` 的 `variable=$coat_glow`。

```ini
[Mod]
format=3
id=CoatExample
controls=ini
script_version=2

[ParameterCoatStyle]
variable=$coat_style
type=int
default=0
min=0
max=1

[ParameterCoatGlow]
variable=$coat_glow
type=bool
default=false

[KeyCoatStyle]
key=F7
type=cycle
label=外套款式
$coat_style=0,1

[RuleCoatStyle]
on=parameter.changed($coat_style)
do=
    if event.new == 1
        play Entry
        $coat_glow = true
    else
        stop Entry
        $coat_glow = false
    endif
```

`[PartCoat]` 另外写 `visible=$coat_style == 1`。动画和特效依赖由作者显式添加到该组，动画片段仍须属于作者选择的导出范围。光效默认关闭，款式实际切换时才执行该动作。读档、F10 迁移与动画采样沿用第 4 节的静默规则。

### 生成内容与手写内容

- Blender 恢复它能表达的控件，并保留对应节 ID、变量 ID、资源引用和控件布局。停留在文本中的复杂分支或自定义布局按原节往返，保留注释、字符串和语句缩进。导入时只有能够完整映射到现有控件的行为才转入控件，避免再导出时为同一个快捷键多生成一份逻辑。
- 导入的材质采样规则随其动画通道一起导出。完整导出时，如果该通道已停用或未选入，导出会移除对应的采样规则。覆盖原目录时，若规则已在导入后被手动修改，导出会指出冲突。
- 生成 ID 在作者项目中保存。改标签、排序或增添同名条目时，已有引用仍指向同一个对象。确需改 ID 时，引用更新依据解析后的类型和源位置，字符串、注释与逻辑资源路径均按原文本保存。无法安全解析或改写的引用应报告所属节。
- 覆盖同一个 Mod 目录时，先读取现有 `mod.ini`。手写的独立节一并保留。对能够映射到同一控件的节，用项目保存的上次导出值区分文件改动和 Blender 改动。只有一侧变更时采用其值，双方对同一字段写入不同值时报告冲突。旧工程缺少对照值且两侧字段值不同时，提示作者选择。另存新目录时，以当前项目携带的规则为输入。
- 全量和选中导出都在暂存目录校验最终生成的 `mod.ini`。随包保留的规则若引用了未随范围发布的动画、挂点或 Part，提示缺少的 ID 及引用位置。通过校验后沿用既有的发布顺序，最后替换 `mod.ini`。C++ 编译器报告语法和引用错误，定位到文件、节、字段、行和列。一个可视控件只生成一套输入绑定。作者显式声明的两个独立入口仍按第 9 节执行。

### 版本与验收

- Blender 统一导出 `script_version=2`，从旧 `.blend` 重新导出也使用 v2。共享作者工具和游戏 DLL 均须支持此版本。覆盖旧包时，已有声明仍经过合并校验，无法对应的旧控制组会报告冲突。
- 首批端到端验收使用同一个普通模型 Mod。全量导出后验证 F7 和 Ins 触发同一款式及动画/特效逻辑，然后在 INI 加一条多层分支和一个自定义控件。导入后改材质或网格并再次导出，再以未导入成品 Mod 的旧 `.blend` 覆盖同一目录。核对手写规则文本、ID、触发次数与布局。另检查选中导出、同字段冲突、缺失引用、旧版导出和 F10。全量与选中样本使用同一游戏 DLL 和对应的共享作者编译器。

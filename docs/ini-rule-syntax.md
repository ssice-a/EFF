# INI 规则

`[Rule…]` 写在已有 Format 3 的 `mod.ini` 中。普通 Mod 可以直接追加规则，原版按键切换、资源声明与 Ins 参数继续使用原写法。其他控制节见 [INI 控制程序](ini-control-program.md)。

## 一条规则如何读

规则只需要四个常用字段。每条规则有一个 `do`，其他三个按需要填写。

| 字段 | 含义 |
| --- | --- |
| `on` | 有 `on` 时，收到指定事件后执行一次，例如 `key.press(F7)`、`parameter.changed($style)` 或 `part.visibility.changed`。省略时建立持续绑定。 |
| `target` | 操作对象，例如本 Mod 的 Part、事件携带的部件材质槽、沿游戏流程登记的角色 Renderer。只改本 Mod 参数或播放本 Mod 动画时可省略。 |
| `when` | 用同一套表达式判断事件来源、目标属性和 Mod 状态。省略时视为 `true`。 |
| `do` | 写入字段、调用已声明的动作、播放动画或运行过渡。单条命令可写一行，组合动作可以缩进或者 `call ActionId`。 |

规则默认属于本 Mod 的安装实例。独立功能 Mod 使用 `type=logic`，可声明 `scope=global`。全局规则用 `priority` 指定优先级，高值优先，同值按安装次序与规则 ID 决定。

在 `parameter.changed` 或 `part.visibility.changed` 的 `when` 开头可用 `event.source == "keyboard"`、`"panel"` 或 `"external"` 筛触发来源。显隐规则另支持 `"animation"`，当前由全局材质过渡消费。换装过渡使用 `target.shader == "HGRP/CharacterNPR"` 筛当前材质。部件来自现有逻辑 Mesh 命中和 PFB 装配，过渡用到的原生贴图仍按当前版本的游戏逻辑路径准备。来源与版本语义见 [INI 脚本语言](ini-script-language.md#首版事件)。

省略 `on` 的规则建立一个数据绑定。部件显隐和角色雨雪可用 `when` 设定覆盖条件，材质与形态键接受数值表达式。播放动画和改写变量使用显式事件，`do` 复用 `[Action…]` 的赋值、`if / else / endif`、`call` 与播放命令。现有特效挂载可通过它原先的启用变量控制。

## 常用例子

按 F7 时，只有当前款式为 2 才播放已有 `[AnimationEntry]`，同时记录用户已经触发过该动作。以下变量和资源 ID 由同一个 Mod 声明。

```ini
[RulePlayEntry]
on=key.press(F7)
when=$style == 2
do=
    $entry_used = true
    play Entry
```

把一个 0–1 的 Ins 滑块绑定到外套所声明的材质槽。`$coat_alpha` 变化时只更新 `_BaseColor` 的 A 分量。同一材质由多个 Part 共用时，这条规则只影响 `PartCoat`。一个 Part 对应一个作者材质槽，多材质网格导出为多个 Part。

```ini
[RuleCoatOpacity]
target=PartCoat.material_slots[0]
do=target.color._BaseColor.a = $coat_alpha
```

## 材质与动画使用同一套规则

使用 `script_version=2` 时，`target=MaterialCoat` 将规则应用到使用该作者材质的部件。需要单独控制某个部件时，使用 `PartCoat.material_slots[0]`。材质沿用当前装配所绑定的逻辑来源，一个规则只需引用材质或部件 ID。

下例假定 `[AnimationEntry]` 的一个采样轨道写入已声明的 `$emission`。材质只在播放器有该通道的当前样本时覆盖 `_EmissionBrightness`。暂停会保留当前样本，停播或播放结束清除样本时撤回覆盖。骨骼、形态键和材质轨道可由同一个片段时钟驱动。

```ini
[RulePlayEntry]
on=key.press(F7)
do=play Entry

[RuleEntryEmission]
target=MaterialCoat
when=animation.sampled($emission)
do=target.float._EmissionBrightness = $emission
```

`animation.sampled($变量)` 当前用于材质资源规则，右侧直接读取同一个动画采样通道。规则在加载时解析到已有的采样和材质写入路径。Blender v2 导出用此写法表达材质关键帧；公开到 Ins 的材质参数也使用材质规则，省略采样条件。动画文件及轨道、Skeleton 和逻辑目标继续用各自的资源声明。骨骼驱动使用下节的 `source`、`target` 与 `do`，并在原生物理前写回。

### 部件显隐

给围巾增加显隐条件。款式为 2 时保留原有的 `visible=` 结果，其余款式隐藏围巾。

```ini
[RuleScarf]
target=PartScarf
do=target.visible = $style == 2
```

## 骨骼姿势绑定

用同一个 Skeleton 的游戏骨骼驱动 Mod 的辅助骨。下面的脚本在大腿前抬超过 5° 时驱动前摆的固定根。大腿回到中立或向后摆时，辅助骨目标偏移回到 0°。

```ini
[BoneRightThigh]
skeleton=SkeletonRig
path=Root/Pelvis/RightThigh
axis=0,1,0

[BoneFrontSkirtGuide]
skeleton=SkeletonRig
path=Root/Pelvis/FrontSkirtGuide
axis=0,1,0

[RuleFrontSkirtLift]
source=BoneRightThigh
target=BoneFrontSkirtGuide
limits=0,50
do=
    if source.angle > 5
        target.rotation_offset = (source.angle - 5) * 0.9
    endif
```

- `skeleton` 填本 Mod 中的 Skeleton 节名，`path` 填导出的完整骨骼路径。源必须是同实例原生蒙皮引用的游戏骨骼，目标必须是该 Mod 新增且被网格骨骼层级引用的骨骼。每根目标骨由一条规则独占。动画、骨骼重定向与原生物理活动节点也不能同时写这根目标骨。
- 读取 `source.angle` 或写入 `target.rotation_offset` 时，在对应的 Bone 节指定 `axis`。它是该骨骼**父骨局部坐标系**中的旋转轴，使用导出的 Unity 坐标，符号决定方向，轴会自动归一化。`source.angle` 是相对 Skeleton 绑定姿势的有符号扭转角，单位为度，范围约为 ±180°。
- `do` 支持单行赋值和嵌套 `if / elseif / else / endif`。`script_version=2` 可用 `let` 复用中间结果，例如 `let lift = max(0, source.angle)`。表达式可以读取源骨与本 Mod 的参数，包括当前动画输出到参数的数值。`when` 为假时恢复绑定姿势。同一个输出以最后实际执行的赋值为准。每帧都以绑定姿势为基准计算。
- 播放动画和修改参数使用事件动作。骨骼规则在原生 BeyondDynamicBone 更新前执行，普通帧出口为未进入该求解入口的实例补算。同一帧只执行一次。输入来自原生动画骨架。F10 可更新参数、轴或公式，路径变更会重新装配骨骼路由。F11 隐藏或实例解绑时恢复辅助骨。

| 输入或输出 | 含义 |
| --- | --- |
| `source.position.x/y/z` | 源骨在父骨局部空间中的位置分量，使用游戏单位。 |
| `source.scale.x/y/z` | 源骨在父骨局部空间中的缩放分量。 |
| `target.rotation_offset` | 绑定旋转的角度偏移。用 `limits=最小,最大` 指定包含 0 的范围，上下限在 ±180° 内。 |
| `target.position_offset.x/y/z` | 加到绑定位置的偏移，用 `limits.position=最小,最大` 设置包含 0 的范围。 |
| `target.scale_multiplier.x/y/z` | 乘到绑定缩放的系数，用 `limits.scale=最小,最大` 设置包含 1 的正数范围。 |

只需声明实际写入的通道所用的限幅。同一组位置或缩放分量共用对应的限幅。每条规则绑定同一个已命中 Skeleton 实例内的一根原生源骨和一根作者目标骨。跨骨架、多源约束、读作者动画显示骨架与按时间缓动是后续扩展。

### 平面避让

`do=track plane` 将一个探测点沿单向平面推出，再让辅助骨转向这个点。源骨与辅助骨必须同父级。可以让前、后摆各列共用一根大腿，每列声明自己的辅助骨及探测点。辅助骨旋转由规则输出，活动子骨继续走原生物理。

```ini
[RuleFrontSkirtClearance]
source=BoneRightThigh
target=BoneFrontSkirtGuide
plane.direction=-1,0,0
plane.point=0,0,-0.33
plane.offset=0.12
plane.influence=clamp(source.angle / 10, 0, 1)
plane.rotation_limits=0,77,-8,8,-8,8
do=track plane
```

`plane.direction` 是源骨局部的参考方向。游戏每帧转换到父空间，与源骨别名中的 `axis` 叉乘得到平面法线。`plane.offset` 是沿法线相对源骨原点的有符号距离，`plane.point` 是从目标骨根到探测点的目标骨局部向量。上述坐标使用导出的 Unity 空间。`plane.influence` 默认为 1，可用脚本表达式从 0 到 1 渐进启用。`plane.rotation_limits` 可选，依次填写 Blender 局部 XYZ 的最小和最大角度，单位为度。

把两个轴的上下限都设为 `0`，例如 `plane.rotation_limits=0,89,0,0,0,0`，可约束辅助骨只沿 Blender 局部 X 轴旋转。游戏沿允许的角度求出能够让探测点达到避让距离的最小旋转。旋转范围不够时，使用范围内能达到最大避让距离的角度。

### 在 Blender 制作零权重辅助骨

1. 在骨架编辑模式把 `FrontGuide` 父级设成骨盆，关闭「连接」，把骨头放在前摆的固定点。辅助骨没有任何顶点权重。把现有前摆活动骨挂到它下面，保持编辑姿势和子骨原有权重。物理组将 `FrontGuide` 作为固定根或固定根的父骨，由活动子骨带动前摆。
2. 在姿态模式给辅助骨负责前摆的旋转通道添加 Driver。变量选大腿骨的 Transform Channel，空间选 Local Space，旋转模式选对应轴的 Twist。把中立姿势校成零，检查前抬为正。若方向相反，变更变量或输出轴的符号。Blender Driver 的旋转单位是弧度，可先用 `min(0.872665, max(0, (lift - 0.087266) * 0.9))` 预览带 5° 死区、50° 上限的动作。
3. 大腿向后时，Driver 输出会立即回到零或沿角度曲线回零。想让固定根随时间慢慢回落，需要烘焙带回落的动画，或使用能保存上一帧状态的运行时约束。Blender 的普通 Driver 和上面的 INI 姿势绑定都逐次求值。游戏中的活动子骨仍可由物理解算产生滞后。
4. 游戏里使用 INI 驱动时，填导出的完整骨骼路径和父空间轴，并核对零权重辅助骨随带权重子骨或物理固定根进入已装配层级。先在中立、前抬和后摆三种姿势核对辅助骨方向，再看活动子骨的摆动。

## 换装消融

物理快捷键只触发游戏当前正在渲染实例的模型 Mod。同一个 Mod 的实例仍共用换装状态，远近 LOD 和下次进场会读取最近一次切换。独立功能 Mod 的快捷键和 Ins 内的手动操作仍可直接触发。消融只为在渲染中的实例准备临时材质，画面外的实例直接应用最终显隐。

```ini
[RuleOutfitDissolve]
scope=global
on=part.visibility.changed
target=event.part.material_slots
enabled=$dissolve_enabled
when=
    event.source == "keyboard" && (
        target.shader == "HGRP/CharacterNPR" ||
        target.shader == "HGRP/CharacterNPR_Skin" ||
        target.shader == "HGRP/CharacterNPR_VFX" ||
        target.shader == "HGRP/CharacterNPR_Hair"
    )
do=transition TransitionOutfit

[ParameterDissolveEnabled]
variable=$dissolve_enabled
type=bool
default=true
persist=true
public=true
label=换装消融

[TransitionOutfit]
seconds=0.88
show=begin
hide=end
keyword.VFX_CHARACTER_DISSOLVE=true
texture._DissolveTex=game:assets/beyond/arts/effects/commonassets/arts/t_texture/mask/science/t_fx_flow_144_m.png
progress=_DissolveScheduleOffset
visible=0.75
hidden=0.75
float._UseCutOff=1
float._UseDissolve=0.02
float._DissolveEdgeSharp=1
float._DissolveEmissiveEdge=0.08
color._DissolveEmissiveColor=0, 35, 115, 1
sweep.position=_CutOffPosY
sweep.direction=_CutOffDirection
sweep.space=world
sweep.axis=0, -1, 0
sweep.padding=0.05
```

这条事件在 EFF 接受快捷键造成的显隐变更后、应用到 Renderer 前发出。上例限定物理键。省略键盘条件时也接受 Ins 中的快捷键按钮。显示在过渡开头提交，隐藏等过渡结束提交。Shader 不支持这些字段或资源无法准备时，按原换装逻辑提交显隐。快速反按从当前进度转向。`game:` 引用由游戏资源加载器按逻辑路径准备。修改 `seconds` 可调整时间，修改 `color._DissolveEmissiveColor` 和 `float._DissolveEmissiveEdge` 可调整边缘。改完按 F10 生效。

全局换装消融规则可以用 `enabled` 表达式控制启停，省略时规则默认启用。在 Ins 关闭示例中的「换装消融」会立即结束该规则正在播放的过渡并应用目标显隐，换装快捷键继续可用。「角色雨雪材质」和「附加物理」各有独立开关。示例见 [EFF-Functions](../examples/EFF-Functions/)（[Outfit-Dissolve](../examples/EFF-Functions/Outfit-Dissolve/mod.ini)、[Character-Weather](../examples/EFF-Functions/Character-Weather/mod.ini)、[Secondary-Physics](../examples/EFF-Functions/Secondary-Physics/mod.ini)）。

## 角色材质湿润与积雪

```ini
[RuleCharacterWetness]
scope=global
target=game.character.renderers
when=$weather_override && $wetness
do=target.per_draw.character_wetness = $wetness_intensity

[RuleCharacterSnow]
scope=global
target=game.character.renderers
when=$weather_override && $snow
do=target.per_draw.character_snow = $snow_intensity
```

这两条规则读取现有的 `[Parameter…]`，因此按键、Ins 和作者面板都使用同一份值。持续覆盖由条件或数值依赖变化、模型就绪及材质换槽驱动。新进场的角色符合条件时自动取得当前值。条件变为假、F11、F10 移除规则或实例退休时，撤回本规则拥有的覆盖，露出尚生效的其他规则或底层游戏值。

`per_draw.character_wetness` 和 `per_draw.character_snow` 是 Renderer 的原生逐绘制通道。DLL 负责识别当前游戏的通道布局和兼容 Renderer。普通 Shader 浮点参数通过材质槽的 `float.<属性名>` 写入。INI 决定写入目标、值和生效条件，材质字段和逐绘制通道都有各自明确的写入类型。

## 与现有装配和控制衔接

`[Rule…]` 直接写在普通 Format 3 Mod 的同一份 `mod.ini` 中，沿用 `controls=ini`。只用现有装配、按键和参数的 Mod 可以原样加载。现有导出继续生成熟悉的节，导入和再次导出时保留手写规则及其引用的 ID。

| 普通 Mod 中已有内容 | 加入规则后的职责 |
| --- | --- |
| `[Replace…]`、`[Part…]`、`[Mesh…]`、`[Material…]`、`[Texture…]` | 继续声明逻辑 Mesh 命中、LOD、网格、材质槽与资源来源。规则引用 Part 或资源的现有 ID，作用到游戏已装配的实例。 |
| `[Constants]`、`[Parameter…]`、`[Control…]`、`[UI…]` | 继续使用同一份变量、Ins 控件和持久化状态。规则直接读取这些变量，跨 F10 仍以安装实例和变量名迁移兼容的值。 |
| `[Key…]`、`[Event…]`、`[Action…]` | 保留原按键开关、`cycle`、`press` 和 `hold` 的行为，复用同一控制提交路径。规则可以观察状态变更，也可以调用已有动作。 |
| `visible=`、`shape.*`、`[Binding…]`、`[Animation…]` | 保留原来的显隐条件、形态键和动画。过渡读取已求得的显隐变化，结束时提交原有切换的结果。新增持续显隐条件沿用 `part.visible` 与原 `visible=` 同时满足的语义。 |

例如本机 `mifu` 已用 `NUMPAD4` 循环切换 `$switch_2`。作者已经导出 `[AnimationEntry]` 后，可以在同一份 INI 追加下面的规则，让数字键或 Ins 执行原切换后，在进入款式 2 时同步播放动画。

```ini
[RuleMifuEntry]
on=parameter.changed($switch_2)
when=$switch_2 == 2
do=play Entry
```

`parameter.changed` 在可写变量提交了不同值后触发。加载存档、F10 状态迁移和动画逐帧采样不产生事件。一次输入内，每条参数规则最多执行一次，避免相互写入的规则形成循环。一批值同时发生变化时，已命中的规则按节 ID 排序。

- `[Key…]` 和 `[Event…]` 复用输入索引和状态提交，`[Binding…]` 和持续规则复用依赖索引。普通 Mod 不声明规则时可以继续作为全局规则的事件来源，只有该事件存在订阅者时才分发。
- 使用 `controls=resource` 的旧 Format 3 保持现有读取方式。作者若要在该 Mod 内添加新规则，可先走现有控制数据转换流程，再在 `controls=ini` 中扩展。全局规则继续按运行时事件和已绑定实例工作。
- F10 编译失败时保留最后一次成功的控制代际。错误包含规则节和行号。只修改规则时复用资源代际。
- 材质的规则字段目前支持 `float.<属性>`、`color.<属性>.<rgba 分量>` 和 `vector.<属性>.<xyzw 分量>`。形态键使用 `target.shape.<通道>`。局部贴图与 Mesh 资源切换、按 PFB 路径筛选、作者过渡贴图和任意特效对象字段仍待接入。

## 全局角色骨骼物理

设为 `type=logic` 的 Mod 可以对当前加载的角色启用游戏的 `BeyondBoneCloth`。规则通过骨架结构选取目标，穿原版服装的角色也能命中。在 `match` 中可写完整的 PFB 相对路径，或用 `**/父骨骼/目标骨骼` 匹配连续的层级后缀。路径区分大小写。新增角色如果沿用这些层级，就会自动命中。新骨架命名可在 INI 中追加。 [Secondary-Physics 示例](../examples/EFF-Functions/Secondary-Physics/mod.ini)

Ins 按适用范围组织 Mod。「全局规则」显示声明了跨角色生效的消融、材质或物理规则的包。单个角色的动画、模型和控制项在该角色下。EFF-Functions 的「附加物理」提供胸部物理参数。动画的追加模型可从 Blender 随骨架和蒙皮导出原生物理组。 [Physics 作者资源](physics-authoring-v5.md)

```ini
[RuleSecondaryPhysics]
scope=global
target=game.character.bones
match=**/Bip001_Spine2/xiong_L_0_skin_jnt, **/Bip001_Spine2/xiong_R_0_skin_jnt
when=$motion_enabled
do=simulate ClothProfileSecondary $cloth_blend

[ClothProfileSecondary]
gravity=0
damping=$cloth_damping
animation_pose_ratio=1
world_inertia=$cloth_world_inertia
preview_world_inertia=$cloth_preview_world_inertia
local_inertia=$cloth_local_inertia
world_inertia_smoothing=$cloth_world_inertia_smoothing
angle_restoration=$cloth_restoration
angle_limit=$cloth_max_angle
angle_limit_stiffness=0.55
preview_max_distance=0.012
```

- `gravity` 对应原生重力强度，范围 0～10。`damping` 是原生阻尼的基础值，范围 0～1。阻尼越低，摆动持续越久。
- `world_inertia` 控制角色整体平移和转动对模拟的影响。可用 `preview_world_inertia` 单独设置角色预览模型的整体惯性，省略时预览沿用 `world_inertia`。`local_inertia` 控制角色局部动画带来的惯性。`world_inertia_smoothing` 平滑整体运动输入。各项范围均为 0～1，省略的原生字段沿用游戏原生配置。示例在场景中关闭整体惯性，在预览中设为 0.40。
- `animation_pose_ratio` 的范围是 0～1。设为 1 时，原生约束使用当前动画姿态作为恢复参考。可选的 `angle_restoration` 启用原生角度恢复并指定其强度，范围 0～1。省略时沿用原生角度恢复配置。
- `angle_limit` 启用游戏的角度约束，单位为度，范围 0～180。超出设定角度时，求解器按 `angle_limit_stiffness` 拉回骨段。刚度范围为 0～1，默认 0.5。省略 `angle_limit` 时沿用原生角度限制配置。
- `max_distance` 启用原生运动约束，限制骨骼相对当帧动画位置的位移，范围 0～5 米。`preview_max_distance` 可以为角色详情页单独指定上限。示例把详情页上限设为 0.012 米。
- Profile 字段可写常量或参数表达式。将所引用的参数标记为 `public=true` 即可在 Ins 中调整。示例公开混合权重、场景与预览整体惯性、局部惯性、整体惯性平滑、阻尼、回弹强度和最大摆角。首次修改 INI 后按 F10 读取控件定义。此后滑块的数值通过游戏的参数更新接口即时应用，无需按 F10。
- `simulate` 的最后一个参数是可选的原生混合权重表达式，默认 1。权重为 0 或条件为假时撤下物理组件。

每条链以目标骨骼的父级为固定点，仅模拟目标骨骼。相同实例的多个 Renderer 共用一条链。歧义选择器会跳过，多条规则命中同一骨骼时取已启用且混合权重大于零的最高优先级。由游戏或作者的布料链驱动的骨骼保留原组。全局规则应用于当前已加载的逻辑角色 PFB。停用及模型释放时由 Unity 注销对应原生组。复杂曲线、分支、碰撞和作者骨骼继续使用 Blender 导出的 Physics 资源。[Physics 作者资源](physics-authoring-v5.md)

## 角色原生表情控制

使用 `script_version=2` 时，`target=game.character.face` 可在普通 Mod（`scope=mod`，默认作用于本 Mod 角色）或独立逻辑 Mod（`type=logic` + `scope=global`，可按 `match=` 指定角色）中直接驱动游戏的原生 `SkeletalMorph` 表情通道或调用游戏原生表情资源。表情覆盖在大世界、剧情/演出和角色预览页面均生效；在剧情中只覆盖最终视觉姿势，不中断原生 `SkeletalMorphCore.Update`、Timeline 与剧情状态机，因此剧情逻辑照常推进、且不会回退为剧情表情。

```ini
[Mod]
format=3
id=FaceExample
type=logic
controls=ini
script_version=2

[ParameterSmile]
variable=$smile
type=float
default=0
min=0
max=1
public=true
label=微笑强度

[ParameterHappyPreset]
variable=$happy_preset
type=bool
default=false
public=true
label=原生开心表情

[RuleFaceSmile]
scope=global
target=game.character.face
match=endminf, chen
mode=override
priority=10
when=$smile > 0
do=
    let s = clamp($smile, 0, 1)
    target.face.eye_happy_m_ctrl = s

[RuleFaceMouth]
scope=global
target=game.character.face
match=*
mode=override
priority=10
when=$smile > 0
do=target.face.mouth_happy_m_ctrl = $smile

[RuleNativeEmotion]
scope=global
target=game.character.face
match=endminf
mode=replace
priority=20
when=$happy_preset
do=expression emotion_happy_01 1.0
```

- **单通道写入**：`do=target.face.<控制名> = <表达式>`（或缩进多行 `let` / `if` / `else` 块，所有分支写入同一控制名）。控制名使用游戏原生 `SkeletalMorphAvatarData` 名称（以 `eye_`、`brow_`、`mouth_` 开头），权重自动钳制到 `0`–`1`。省略 `_L_ctrl` / `_R_ctrl` 侧边后缀的 `eye_*_ctrl` / `brow_*_ctrl`（如 `eye_happy_m_ctrl`）会在角色 Avatar 中自动展开到左右两侧通道。
- **原生表情预设/动画**：`do=expression <预设名或逻辑路径> [权重表达式]`，省略权重时默认 `1`。简短名称会依次在游戏原生 `assets/beyond/dynamicassets/gamedata/skeletalmorph/skeletalmorphanim/` 的 `emotion/`、`pose/`、`morphanimation/` 下查找 `.asset`（支持 `SkeletalMorphEmotionSO`、`SkeletalMorphPoseSO` 与循环采样的 `SkeletalMorphAnimSO`）；也可直接填写完整逻辑路径（如 `assets/.../xxx.asset`）。
- **混合模式（`mode`）**：
  - `override`（默认）：覆盖本次规则涉及的表情分区（眉/眼/嘴），未涉及的分区保留底层姿势（例如可保留剧情口型或眨眼）。
  - `replace`：将角色整个面部从 Avatar 中立基准姿势重置后再叠加当前规则输出，完全接管表情。
  - `additive`：在当前面部姿势上叠加通道偏移。
- **角色筛选与优先级**：`scope=global` 支持 `match=`（逗号分隔角色代号如 `endminf, chen`，或省略/`*` 匹配全部角色）与 `priority`（高值覆盖低值）。普通 Mod 内省略 `scope` 时默认 `scope=mod`，自动限定为本 Mod 所属角色；本 Mod 的 `.effanim` 表情轨道（`faceTracks`）可与身体动画及 INI 表情规则同帧叠加（同一通道按「身体动画 < 独立表情动画 < Mod INI < 全局 INI（高优先级）」覆盖）。

## 执行与性能验证

EFMI 的 `[KeyToggleMods]` 用 `run` 关联 `[CommandListToggleMods]`。其 XXMI DLL 在加载配置时解析命令列表，运行时遍历预建的 C++ 命令对象并调用 `run(state)`。这个结构可以作为 EFF 的编译与执行分层参考。[EFMI 按键](https://github.com/SpectrumQT/EFMI-Package/blob/45e0ca07af9db81b0907c537c413d281db4f235b/EFMI/Core/EFMI/KeyBindings.ini#L11-L13) · [XXMI 解析器](https://github.com/SpectrumQT/XXMI-Libs-Package/blob/1a411cd9b15f41c81df01b1eda2031aea5840912/DirectX11/IniHandler.cpp#L2306) · [XXMI 执行器](https://github.com/SpectrumQT/XXMI-Libs-Package/blob/1a411cd9b15f41c81df01b1eda2031aea5840912/DirectX11/CommandList.cpp#L140-L165)

EFF 在启动和 F10 时编译规则。动作执行使用带数字操作数的指令表，变量暂存在连续数组，条件跳转和 `call` 的目标已在编译时确定。参数提交按变化变量查订阅；没有订阅的旧 Mod 继续使用原有提交成本。进入运行时执行器和写回生效状态时仍需要 Mod、参数与 Clip 的公开 ID。

部件字段继续用已有材质属性块、显隐和形态键适配器。雨雪配置在所属 Mod 的生效状态变化时求值，动画或过渡由现有播放器推进。Blender 作者工具与游戏运行时共用规则编译器。

目前已验证编译和事件提交。比较实机性能时分别记录控制求值、资源首次准备、Renderer 提交和活动过渡，再核对同画面的中位数与 P95 帧耗时。

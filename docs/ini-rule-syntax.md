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
- 播放动画和修改参数使用事件动作。默认（`phase=auto`）在原生 BeyondDynamicBone / MagicaCloth 更新前执行，普通帧出口为未进入布料求解的实例补算。需要显式控制相对物理解算的写入时机时，可在规则节指定 `phase=`：
  - `phase=auto`（默认）：由运行时按骨骼类型自动决定（普通骨骼物理前写入，不与布料结果竞争）。
  - `phase=pre_cloth`（别名 `pre`）：仅在原生物理解算前写入，作为布料/物理求解器的输入姿态，解算后不回写。
  - `phase=post_cloth`（别名 `post`）：仅在原生物理解算完成后写入（运行时自动先等待布料异步任务完成再强制写入 Transform，避免写回竞争），用于显式覆写物理最终姿态。
  - `phase=both`：物理解算前写入一次，物理解算完成后再同步强制写入一次。
- 输入来自原生动画骨架（`post_cloth` / `both` 在解算后读取并覆盖最终 Transform）。F10 可更新参数、轴、相位或公式，路径变更会重新装配骨骼路由。F11 隐藏或实例解绑时恢复辅助骨。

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

### 全局链式基础姿势轨（`[Collider*]`、`[ChainDriver*]` 与 `do=solve chain_pose`，`script_version=3`）

`eff.dll` 仅提供与具体游戏骨架和部位无关的纯通用链式求解原语；所有具体骨骼名、胶囊尺寸、肢体驱动参数、锚点层级与防穿模策略均在逻辑 Mod 的 INI 中声明（完整示例见 [Skirt-Auxiliary](../examples/EFF-Functions/Skirt-Auxiliary/mod.ini)）：

```ini
[ColliderThighL]
group=legs
bone_a=bip001_l_thigh
bone_b=bip001_l_calf
extend_a=-0.045
radius_a=0.106
radius_b=0.080
lever_slope=0.80
outward_guard=0.45

[ChainDriverLegs]
frame_root=bip001_pelvis
frame_left=bip001_l_thigh
frame_right=bip001_r_thigh
frame_down_left=bip001_l_calf
frame_down_right=bip001_r_calf
limb_left_a=bip001_l_thigh
limb_left_b=bip001_l_calf
limb_right_a=bip001_r_thigh
limb_right_b=bip001_r_calf
root_share=0.65
seam_height_range=0.135, 0.160
seam_bridge_range=0.12, 0.05
seam_child_split=0.72, 0.28
directional_lift=true
ring_coupled=true

[RuleSkirtChainGlobal]
scope=global
priority=18
target=game.character.bone_pose
match.target=*skirt*, *dress*
chain.anchor_bones=bip001_pelvis, bip001_spine2
chain.stop_ancestors=bip001_head, bip001_l_thigh, bip001_r_thigh
chain.scale_ref=bip001_l_thigh, bip001_l_calf, 0.40
chain.drivers=ChainDriverLegs
chain.colliders=torso, legs
chain.ground=true
chain.ground_fallback_bones=bip001_l_foot, bip001_r_foot
chain.gravity=$skirt_gravity
chain.collider_scale=$rig_collider_scale
when=$skirt_anticlip && !runtime.story_active && (runtime.custom_animation || target.authored_physics)
do=solve chain_pose
```

- **`[Collider*]`（INI 声明的通用锥形胶囊碰撞体）**：`bone_a` / `bone_b`（可选 `fallback_a` / `fallback_b`）指定任意两根骨骼，`extend_a/b` 沿轴向延伸，`radius_a/b` 指定两端半径，`scale_bias` 控制相对 `chain.scale_ref` 的缩放权重（`0` 为等比，`0.55` 为 `0.55+0.45*s`），`lever_slope` 限制链根进入胶囊时的杠杆推角，`outward_guard` 控制前向半球防反穿偏置，`group` 可自定义任意分组名供 `chain.colliders` 批量引用。
- **`[ChainDriver*]`（INI 声明的通用双侧肢体驱动器）**：由 `frame_root`/`frame_left`/`frame_right`（及 `frame_down_left/right` 或 `frame_up_ref`、`frame_fwd_a/b`）构建参考系，`limb_left/right_a/b`（及可选 `secondary_*`）驱动骨骼链；支持 `gain_scale`、`max_angle_ratio`、`root_share`、`seam_height_range`、`seam_bridge_range`、`seam_child_split`、`directional_lift`、`ring_coupled`、`side_bias/slope`、`eligible_root_range`、`eligible_tip_max`、`eligible_span` 全部在 INI 调参。
- **拓扑筛选与求解参数**：`chain.anchor_bones` / `chain.stop_ancestors` / `chain.allow_unanchored` 按骨架父子层级精确圈定生效子树；`chain.scale_ref` / `chain.scale_ref_fallback` 按两骨距离自动归一化体型缩放；`chain.cloth_only=true` 仅绑定原生布料链；`chain.split_radial_hubs` 自动拆分 360° 放射容器枢纽骨；所有全局规则自动避让皮肤 Mod 局部 `[Rule…]` 与自定义动画已 K 帧的骨骼。
- **物理解算相位（`phase=`）**：所有 `target=game.character.bone_pose` 规则（单骨姿势、`solve chain_pose`、`pull`、`look_at`，含普通骨架与舞台 `DisplayPose` 双骨架）均支持可选字段 `phase=auto | pre_cloth (pre) | post_cloth (post) | both`（默认 `auto`）。`pre_cloth` 仅在布料求解前写入（与 `chain.post_cloth_clamp=true` 互斥）；`post_cloth` 在布料求解完成后先同步 `BeyondDynamicBone` / `MagicaCloth` 任务再强制覆写；`both` 前后各执行一次。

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

`per_draw.character_wetness` 和 `per_draw.character_snow` 是 Renderer 的原生逐绘制通道。DLL 负责提供可恢复的底层读写与状态查询原语，而筛选条件、作用对象和生效逻辑由 INI 声明。

### 统一渲染查询与 `target=game.renderers`（`script_version=3`）

在 `script_version=3` 下，全局逻辑 Mod 可使用 `target=game.renderers` 配合 `where=` 声明精确的 Renderer 选择器，且全局规则与 Mod 局部规则（`PartX` / `PartX.material_slots[0]` / `MaterialX`）共享同一套只读查询表达式与可恢复写入原语：

```ini
[RuleCharacterWetness]
scope=global
target=game.renderers
where=target.has_property("_DisableRainEffectOnMaterial") && !target.has_shader("*/Lit*") && ($include_enemies || target.entity.type != "Enemy") && ($include_stage || !target.is_stage_spawn)
when=$weather_override && $wetness
do=target.per_draw.character_wetness = $wetness_intensity
```

- **目标结构查询（适用于 `where=` / `when=`）**：
  - `target.name`、`target.path`、`target.shader`、`target.source`（`"part"` / `"ui"` / `"clone"` / `"stage_game"` / `"stage_author"` / `"helper"`）、`target.entity.type`（原生 `ObjectType` 名称如 `"Character"` / `"Enemy"` / `"Npc"` / `"AuthorPrefab"`）、`target.entity.code`、`target.render_helper_type`、`target.layer`、`target.material_count`、`target.is_stage_spawn`
  - `target.has_property("_Prop")`、`target.all_has_property("_Prop")`、`target.has_shader("*/Lit*")`、`target.has_keyword("_KW")`、`target.slot_shader(i)`，支持字符串通配符运算符 `~=`（`*` / `?`，大小写不敏感）
- **实时状态与跨部件读取（适用于 `when=` / `do=`）**：
  - 当前 Renderer：`target.visible`、`target.native_visible`、`target.author_visible`、`target.is_visible`、`target.material.float._Prop`（或 `target.float._Prop`）、`target.material.color._Prop.r/g/b/a`、`target.material.vector._Prop.x/y/z/w`、`target.per_draw.character_wetness/character_snow/character_rain/character_wet_local`
  - 同实体跨 Mesh：`entity.mesh_visible("Pattern")`、`entity.mesh_exists("Pattern")`、`entity.material_float("Pattern", "_Prop")`、`entity.material_color("Pattern", "_Prop", "r")`、`entity.material_vector("Pattern", "_Prop", "x")`
  - Mod 局部跨部件/材质：`PartX.visible`、`PartX.native_visible`、`PartX.author_visible`、`PartX.material_slots[0].float._Prop`、`MaterialX.float._Prop`（含 `.color.*.r/g/b/a`、`.vector.*.x/y/z/w`）
  - 全局游戏状态：`game.in_combat`、`game.in_boss_fight`、`game.in_ui`、`game.in_cutscene`、`game.weather.raining`、`game.weather.rain_intensity`、`game.weather.snowing`、`game.weather.snow_intensity`、`game.frame`、`game.dt`
- **可恢复写入通道（`do=`，支持多行或 `;` 分隔批量语句，单条规则最多 64 条）**：
  - `target.per_draw.character_wetness` / `character_snow` / `character_rain` / `character_wet_local`（`0..1`）
  - `target.material.float._Prop = expr`、`target.material.color._Prop.r/g/b/a = expr`、`target.material.vector._Prop.x/y/z/w = expr`
  - 整量简写：`target.material.color._Prop = r, g, b[, a]`、`target.material.vector._Prop = x, y, z[, w]`（每分量均为独立表达式，自动展开为 3 或 4 个分量写入）
  - `target.material.shader = "HGRP/..."`、`target.material.keyword._KW = true/false`（静态规则统一烘焙进**共享克隆材质池**，免 MPB 并保留 SRP Batcher；动态/逐帧规则仅在需要时走隔离 `MaterialPropertyBlock`；关闭/F11/F10 时自动还原）
  - `target.visible = true/false`（保留底层游戏可见意图并在退出时还原）
  - 同一批 `where=` / `when=` 条件只需声明并求值一次，将多个材质属性、keyword 与 shader 覆写合并到一个 `do=` 块中即可：
    ```ini
    [RuleBatchExample]
    scope=global
    target=game.renderers
    where=target.shader == "HGRP/CharacterNPR_Skin" && !target.has_keyword("_SDFLIGHTMAP")
    when=$body_water_streaks
    do=
        target.material.shader = "HGRP/CharacterNPR"
        target.material.keyword._CLEARCOAT = true
        target.material.float._ClearCoatIntensity = 0.0
        target.material.color._BaseColor = 0.97, 0.97, 0.97, 1.0
    ```
  - 旧写法 `target=game.character.renderers` 不带 `where=` 时等价于兼容默认筛选（含 `_DisableRainEffectOnMaterial` 且无 `Lit` Shader），不硬编码排除敌人。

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
- 材质的规则字段支持 `float.<属性>`、`color.<属性>.<rgba 分量>`、`vector.<属性>.<xyzw 分量>`、`keyword.<宏>`、`shader` 以及 `per_draw.*`；形态键使用 `target.shape.<通道>`。表达式内建数学函数支持 `min`、`max`、`clamp`、`lerp`、`abs`、`sqrt`、`smoothstep`。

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
- `max_distance` 启用原生运动约束，限制骨骼相对当帧动画位置的位移，范围 0～5 米（单节骨骼未显式指定时默认上限为 0.06 米；多级骨链未显式指定时不强加 0.06 米截断）。`preview_max_distance` 可以为角色详情页单独指定上限。示例把详情页上限设为 0.012 米。
- `chain` / `chain_depth`（可选，面向用户自定义多级骨链）：`chain=true` 开启自动多级骨链展开，`chain_depth=0..32` 指定在命中骨骼之下最多向下吸收的连续子骨层级（`0` 表示不限，设为 `>0` 时隐式开启 `chain=true`）。此外，即使不设 `chain=true`，只要在同一条 `[Rule*]` 的 `match=` 中显式列出父子连续骨骼（例如伊冯的两段胸骨 `breast_L_01_jnt` 与 `breast_L_02_jnt`），运行时也会自动合并为连续多级骨链——仅把外部父骨设为固定根骨，并把未包含的旁支子骨写入 `ignoreFromRootBones`。自动展开遇到已被其他原生/作者布料链驱动、被骨骼约束占用或属于碰撞体/辅助节点的子骨时会自动截断，绝不抢占原版飘带。
- `radius` 设置质点碰撞球半径，范围 0～1 米（省略时沿用原生模板值 0.015 米）。在 `script_version=3` 下，还可配合 `[Collider*]`（支持单骨骼球体 `bone=...` 或双骨骼胶囊 `bone_a=...` + `bone_b=...`）指定 `colliders=<节名或分组>` 与 `collider_mode=point|edge`（默认 `point`），为手掌、手臂等提供原生 `BeyondDynamicBone` 实体碰撞推挤；修改碰撞体定义后按 F10 即可热重载生效。
- UI 详情页预览模型（`uimodel`）的原版头发/飘带继续完全交由游戏原生 `MagicaCloth` / 动画曲线控制，EFF 不插手未纳管的原版物理组件；而 EFF 注入的自定义 `type=physics` 与 `[ClothProfile]`（如乳摇、自定义多级骨链）统一走大世界的 `BeyondDynamicBone`，并在预览或未绑定独立时钟的场景下自动切换到 `Unscaled` / 独立步进模式，避免受游戏 `MagicaClothWeight = -1` 归零曲线或时钟暂停影响。
- 若目标骨骼下挂载了原生下游布料链的**固定锚点根骨**（例如部分角色胸部骨骼下挂有衣襟/飘带布料链的 `Fixed` 根骨），运行时仍允许对父骨骼附加 `[ClothProfile]`，并自动剥离下游链对固定锚点根骨的姿态回写标志，使父级乳摇（含两段胸骨）与下游飘带自然串联。
- Profile 字段可写常量或参数表达式。将所引用的参数标记为 `public=true` 即可在 Ins 中调整。示例公开混合权重、场景与预览整体惯性、局部惯性、整体惯性平滑、阻尼、回弹强度和最大摆角。首次修改 INI 后按 F10 读取控件定义。此后滑块的数值通过游戏的参数更新接口即时应用，无需按 F10。
- `simulate` 的最后一个参数是可选的原生混合权重表达式，默认 1。权重为 0 或条件为假时撤下物理组件。

每条链仅把不在模拟集合内的外部父级作为固定点，同一条规则命中的连续父子骨或启用 `chain=true` 展开的子骨自动组成多级骨链，未纳入集合的旁支继续保留各自原生模拟。相同实例的多个 Renderer 共用一条链。歧义选择器会跳过，多条规则命中同一骨骼时取已启用且混合权重大于零的最高优先级。由游戏或作者的布料链驱动的骨骼保留原组。全局规则应用于当前已加载的逻辑角色 PFB。停用及模型释放时由 Unity 注销对应原生组。复杂曲线、布面拓扑和逐节点权重继续使用 Blender 导出的 Physics 资源。[Physics 作者资源](physics-authoring-v5.md)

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

## 通用音频组件（`script_version=3`）

`[Audio*]` 与 `[AudioBank*]` 不再绑定于舞台/时间轴，可作为独立通用组件在按键、`[Action*]`、部件显隐事件、特效挂载、游戏状态规则与自定义 Lua GUI 中随时触发。底层由统一单线程事件驱动 WASAPI 混音器驱动（自动乘以游戏 `Beyond.GameSetting` 对应通道音量、短音效 96 MiB LRU 零延迟缓存、长音轨低内存流式解码、预渲染 CG 自动挂起）。

```ini
[ResourceEquipSfx]
type=audio
path=assets/equip.wav

[AudioEquip]
resource=ResourceEquipSfx
channel=sfx              ; bgm | sfx | voice | timeline
play_mode=oneshot        ; oneshot | single | sustain（duration 可省略）
volume=0.85
pitch=1.0
pitch_jitter=0.06        ; 0..0.5 随机音高抖动
fade_in=0.02
fade_out=0.15
cooldown=0.12            ; 防连发冷却秒数
max_voices=4             ; 1..16 同源最大并发声部
spatial=actor            ; 2d | actor | stage | effect | world
max_distance=20
duck_bgm=0.35            ; 0..1 播放时压低背景音乐
in_story=allow           ; allow | duck | pause | stop（预渲染视频 CG 始终挂起）
in_menu=pause            ; allow | pause | stop

[AudioBankHit]
clips=AudioHit1,AudioHit2,AudioHit3
mode=random_no_repeat    ; random | random_no_repeat | sequence
channel=sfx

; 1. 部件显隐切换音效（如换装/展开翅膀时触发）
[RuleWingSfx]
on=part.visibility.changed(PartWings)
when=event.visible
do=play AudioEquip volume=0.9 pitch=1.05

; 2. 游戏状态驱动持续音效/战斗 BGM
[RuleCombatBgm]
scope=global
target=AudioBossBgm
when=game.in_combat
do=target.playing = true; target.volume = 0.8

; 3. 特效挂载联动音效（在 [AttachEffect*] / [ReplaceEffect*] 内）
; audio.spawn=AudioSpark
; audio.loop=AudioFlameLoop
; audio.stop=AudioFlameOut

; 4. [Action*] 动作指令与 [UI*] 面板控件
; play AudioEquip volume=0.8 pitch=1.1
; stop AudioBossBgm fade=0.5
; stop_channel sfx fade=0.2
; [UIAudio] type=audio_controls

; 5. Lua GUI 调用：mod.play_audio("AudioEquip", 0.8, 1.05) / mod.stop_audio("AudioBossBgm", 0.5) / mod.stop_channel("sfx", 0.2)
```

## 鼠标指针、3D 角色拖拽交互与弹簧物理（`script_version=3`）

在 `script_version=3` 下，EFF 提供完全由 INI 声明的**鼠标指针输入**、**3D 骨骼拖拽手柄（`[Interact*]`）**、**声明式二阶弹簧（`[Spring*]`）**，以及**骨骼拉动（`do=pull`）、视线追踪（`do=look_at`）和物理链吸引子（`chain.interact`）**。

- **零空载开销与大场景分帧裁剪**：当没有任何启用 Mod 使用 `mouse.*`、`[Interact*]` 或相关交互规则时，运行时完全跳过 Win32 指针采样、相机射线与窗口消息钩子（`0 ns` 开销）；大世界多模型复杂场景下采用**射线前早期剪枝**（如战斗 `when=!game.in_combat`、修饰键未按下、场景不匹配时直接跳过相机与骨骼查询）、**角色级包围球宽相裁剪**（背面/超距/偏离射线角色一次位置读取直接剔除）、**按需增量骨骼绑定（每帧最多扫描 2 个新近距根且仅缓存命中骨骼句柄）**与**单根骨骼变换帧内复用**，不随 NPC 数量与骨骼复杂度线性掉帧。
- **防卡死仲裁**：F11 隐藏、切窗失焦、文本输入、预渲染 CG、场景加载或 3D 舞台 Gizmo 激活时，自动立即释放鼠标捕获并让所有拖拽偏移通过内置弹簧平滑回弹，绝不吞死游戏输入。
- **GPU / Shader 联动**：拖拽与射线命中在 CPU 端完成（单角色约 0.01–0.05 ms，无 GPU 回读停顿）；可通过 `target.material.vector.*` 将 `interact.<Name>.world_x/y/z`、`ratio`、`mouse.u/v` 实时写入 Shader Uniform（经由零克隆 `MaterialPropertyBlock` 提交），驱动自定义 Shader 的局部按压、水波纹、光晕与微变形效果。

### 1. 全局只读鼠标字段（`mouse.*`）

可用于 `[Parameter*].value`、`[Binding*]`、`[Action*]`、`[Rule*]`（含材质/表情/音频/骨骼规则）及 `[Spring*].input`：

| 字段 | 含义 |
| --- | --- |
| `mouse.u`, `mouse.v` | 归一化视口坐标（左上 `0..1`） |
| `mouse.x`, `mouse.y` | 游戏客户区像素坐标（左上角原点） |
| `mouse.dx`, `mouse.dy` | 当帧像素位移增量 |
| `mouse.wheel` | 当帧滚轮增量（格数，向上为正） |
| `mouse.lmb`, `mouse.rmb`, `mouse.mmb` | 左/右/中键按下状态（`0` / `1`，自动适配系统左右手键位） |
| `mouse.xmb1`, `mouse.xmb2` | 鼠标侧键 1（`MOUSE4`/后退）/ 侧键 2（`MOUSE5`/前进）按下状态（`0` / `1`） |
| `mouse.cursor_visible` | 系统光标当前是否可见（`0` / `1`，大世界按住 `Alt` 呼出光标或处于 UI 预览界面时为 `1`） |
| `mouse.over_viewport` | 指针/准星位于游戏视口内且未被 EFF 面板或外部窗口遮挡（`0` / `1`） |
| `mouse.over_ui` | 光标当前是否悬停在游戏 2D UI（`EventSystem.IsPointerOverGameObject`）之上（`0` / `1`，仅在被规则或 `block_over_ui` 引用时惰性采样；注意大世界部分透明 HUD 层可能返回 `1`） |

此外，`game.*` 新增 `game.in_world`（`!game.in_ui && !game.in_cutscene`，处于大世界时为 `1`），与 `game.in_ui`、`game.in_combat`、`game.in_boss_fight`、`game.in_cutscene`、`game.weather.*` 一并支持在 `[Rule*]` 和 `[Interact*]` 的 `when=` / `enabled=` 中直接读取。

### 2. 3D 角色交互手柄（`[Interact*]`）与事件（`on=interact.*`）

`[Interact<Name>]` 在角色指定骨骼（球体或双骨胶囊）上声明可悬停/拖拽的 3D 热区，**大世界、舞台、角色预览界面以及可选剧情场景均由 Mod INI 自行决定触发规则**，不再由插件硬编码一刀切屏蔽大世界交互：

- **任意按键与侧键触发**：除传统的 `button=left/right/middle/x1/x2/side1/side2` 外，新增统一组合键字段 `key=`（别名 `trigger=`），支持 **鼠标五键（`MOUSE1`–`MOUSE5` / `SIDE1` / `SIDE2` / `X1` / `X2`）及任意键盘键位（`A`–`Z`、`0`–`9`、`F1`–`F24`、`SPACE`、`LEFTALT` 等）与修饰键组合（如 `Ctrl+MOUSE4`、`Shift+G`）**；侧键触发并拦截时自动阻止系统默认“浏览器后退/前进”行为。
- **隐藏光标（准星）3D 拖拽与左键完全一致**：大世界未按 `Alt` 隐藏/锁定光标时，支持以屏幕中心准星发射 3D 射线命中骨骼；按下触发键拖拽期间自动冻结游戏视角并累加原始鼠标相对位移（`WM_INPUT`）驱动虚拟屏幕光标在 3D 拖拽平面上实时求解，产出的 `x/y/z`、`world_x/y/z`、`distance`、`ratio`、`stroke` 与可见光标左键拖拽完全一致。
- **收紧的触发防误触与多键仲裁**：默认严格拒绝多余的 `Ctrl`/`Shift`/`Win` 修饰键，并支持在同一骨骼上同时绑定不同触发键的手柄（例如左键 + 侧键 + 键盘键共存时，按对应键直接命中各自手柄而互不遮挡）。

```ini
[InteractHeadPat]
scope=global                     ; mod（默认，仅命中本 Mod 所属角色）| global（跨角色）
match.character=chen, pelica     ; 可选，限定角色代号（支持多行缩进）
bone=Bip001_Head                 ; 或 bone_a / bone_b 构成双骨胶囊（支持通配符）
offset=0, 0.08, 0                ; 局部偏移（胶囊另有 offset_a / offset_b）
radius=0.14                      ; 命中半径（米，胶囊另有 radius_b）
; 触发键（二选一：新版 key=/trigger= 完整组合键，或旧版 button=+modifiers=）
key=MOUSE4                       ; 或 Alt+MOUSE1 / Ctrl+SIDE2 / Shift+G（与 button/modifiers 互斥）
; button=left                    ; 兼容旧写法：left|right|middle|x1|x2|side1|side2|MOUSE1..MOUSE5
; modifiers=                     ; 兼容旧写法：none | ALT | CTRL | SHIFT | WIN（可 + 组合）
cursor_mode=any                  ; cursor（仅可见光标）| crosshair（仅隐藏光标准星）| any（两者皆可）
                                 ; 省略时智能默认：MOUSE1/MOUSE2 默认 cursor 防战斗误触；侧键/中键/键盘默认 any
; require_cursor=true            ; 兼容旧写法（与 cursor_mode 互斥）
modifier_match=auto              ; auto（默认：严拒多余 Ctrl/Shift/Win，仅大世界 Alt 呼出光标时容忍 Alt）
                                 ; exact/strict（完全精确匹配）| loose/subset（旧版子集匹配）
allow_in=world, ui               ; 允许生效的场景：world | ui | story（或 cutscene）| all（默认 world, ui）
block_over_ui=false              ; false（默认，不被大世界透明 HUD 误拦）| true | auto（仅无修饰左键避让 UI）
max_hit_distance=12.0            ; 射线最大命中距离（米，范围 0.2..100，默认 12.0，防大世界远处误触）
drag_sensitivity=1.0             ; 隐藏光标准星拖拽灵敏度（0.1..5.0，默认 1.0）
capture=drag                     ; none | hover | drag（命中后拦截触发键/侧键/键盘与视角输入）
drag_space=actor                 ; actor | bone | camera | screen
max_distance=0.25                ; 最大拖拽位移（米；screen 空间为视口比例）
spring_stiffness=140             ; 内置 3D 二阶弹簧刚度（释放后自动 Q 弹回弹）
spring_damping=16                ; 内置 3D 弹簧阻尼
stroke_decay=1.0                 ; 松手后累计抚摸里程每秒衰减速率
priority=10                      ; 多个手柄重叠时高值优先（同优先级精确修饰键优先）
enabled=$pat_enabled             ; 可选启用条件（支持 $var、game.*、mouse.*、interact.*）
when=!game.in_combat             ; 可选动态触发条件（与 enabled 均需为真，如 !game.in_combat && !mouse.over_ui）
```

> **大世界实战示例**：
> - **鼠标侧键随时交互（战斗自动禁用）**：`key=MOUSE4`（自动 `cursor_mode=any`）+ `allow_in=world, ui` + `when=!game.in_combat` + `max_hit_distance=6.0`。大世界直接准星对准角色按住侧键拖拽即可，按住 `Alt` 呼出光标后按侧键同样生效，进战斗自动禁用、绝不误触普攻或触发浏览器后退。
> - **仅大世界准星键盘触发**：`key=G` + `cursor_mode=crosshair` + `allow_in=world` + `when=!game.in_combat`。
> - **兼容旧版左键交互**：保持 `button=left`（自动 `cursor_mode=cursor`），大世界按住 `Alt` 呼出光标即可直接左键拖拽，不再被游戏透明 HUD 层误拦截。

声明 `[InteractHeadPat]`（短名 `<Name>` 仅允许字母、数字与下划线 `[A-Za-z0-9_]+`）后，自动暴露只读字段 `interact.HeadPat.<field>`（去掉 `Interact` 前缀的短名），命中胶囊与最大拖拽距离会自动按角色当前世界缩放比例自适应：

- 状态：`hovered`、`dragging`、`hit_t`（胶囊轴向命中比例 `0..1`）
- 弹簧平滑位移：`x`、`y`、`z`、`distance`、`ratio`（`distance / max_distance`、`0..1`）、`speed`
- 原始位移与速度：`raw_x/y/z`、`vel_x/y/z`
- 累计里程与世界坐标：`stroke`（累计拖动距离）、`world_x`、`world_y`、`world_z`（当前拖拽点世界坐标，可直接喂给 Shader Uniform）

离散交互事件支持 `on=interact.press(<Name>)`、`release`、`drag`、`hover_enter`、`hover_exit`，在事件 `do=` / `when=` 中额外可读 `event.x`、`event.y`、`event.z`、`event.distance`、`event.ratio`、`event.stroke`：

```ini
[RuleHeadPatSfx]
on=interact.press(HeadPat)
do=play AudioPatSfx

[RuleHeadPatReward]
on=interact.drag(HeadPat)
when=event.stroke > 0.4
do=$happy = 1
```

### 3. 声明式 1D 弹簧变量（`[Spring*]`）

将任意离散开关、鼠标输入或 `interact.*` 指标平滑为带惯性与弹性回弹的只读 `$var`（可驱动表情、材质、形态键、骨骼规则；初始值字段支持 `default=` 或等价别名 `initial=`，底层采用无条件 L-稳定隐式耦合积分，高刚度/高阻尼或帧率波动下绝不发散）：

```ini
[SpringBlush]
variable=$blush
input=smoothstep(0.05, 0.5, interact.HeadPat.stroke)
stiffness=90
damping=14
initial=0
min=0
max=1
public=true
label=害羞度（弹簧）
```

### 4. 3D 骨骼拉动、视线追踪与物理链吸引子

三者均声明在 `target=game.character.bone_pose` 规则中（既可在 `type=logic` 包中用 `scope=global` 跨角色生效，也可在普通角色/服装 Mod 中直接用默认 `scope=mod` 自动限定到本 Mod 所属角色；均支持可选 `phase=auto | pre_cloth | post_cloth | both` 控制在物理解算前/后覆写），采用无反馈累加姿态合成，支持**同一骨骼同时叠加 `do=pull` 与 `do=look_at`**（以及多条不同 `when=` 优先级的回退仲裁），并与原生动画、舞台动画、`[ClothProfile]` 附加物理及双后端布料（`BeyondBoneCloth` / `MagicaCloth`）无缝串联、松手平滑复原：

```ini
; 1) 拖拽头部/肢体联动（可选 pull.chain_root 启用多骨骼链分布拉动，行内选项支持带空格的复合表达式）
[RulePullHead]
scope=global                     ; 普通服装 Mod 内可省略（默认 scope=mod）
target=game.character.bone_pose
match.target=Bip001_Head
pull.chain_root=Bip001_Neck      ; 可选：多骨链分布跟随（both/translate 模式下末端同步支持位移上限）
pull.mode=rotate                 ; rotate | translate | both
pull.max_angle=28                ; 最大偏转角（度）
pull.max_translate=0.15          ; translate/both 模式最大位移（米）
; pull.weight=1.0                ; 也可写为节字段，行内选项优先级高于节字段
; pull.scale=1.0
do=pull interact.HeadPat weight=clamp($pull_w, 0, 1) scale=1.1

; 2) 头部/视线追踪鼠标光标或交互手柄（自动识别骨骼绑定朝向 + 背面自动淡出，可与同骨骼 do=pull 同帧叠加）
[RuleLookAtMouse]
scope=global
target=game.character.bone_pose
match.target=Bip001_Head
look.smoothing=0.18              ; 0..0.95 帧率无关球面平滑
look.distance=1.8                ; 光标在角色前方的参考焦距（米）
look.max_angle=25                ; 最大转角（1..120 度）
; look.weight=0.65               ; 可写为节字段或行内 weight=...
; look.forward=0, 0, 1           ; 可选，省略时自动从 T-Pose 推导骨骼前向轴
do=look_at mouse weight=0.65 max_angle=25

; 3) 拖拽吸引发丝/裙摆物理链（仍在胶囊防穿模前求值，拉扯不穿模）
[RuleHairChainInteract]
scope=global
target=game.character.bone_pose
match.target=*hair*
chain.interact=HairL, HeadPat    ; 绑定 1..8 个交互手柄作为局部吸引子
chain.interact_radius=0.35       ; 吸引影响半径（米）
chain.interact_strength=1.2      ; 吸引强度表达式
do=solve chain_pose

; 4) 将 3D 拖拽点直接传入 Shader（经由零克隆 MaterialPropertyBlock）
[RuleSkinTouchUniform]
scope=global
target=game.renderers
where=target.has_property("_TouchPos")
when=interact.HeadPat.dragging || interact.HeadPat.ratio > 0.01
do=target.material.vector._TouchPos = interact.HeadPat.world_x, interact.HeadPat.world_y, interact.HeadPat.world_z, interact.HeadPat.ratio
```

# Format 3：INI 装配与资源复用

`mod.ini` 管理目标、资源位置、绑定和控制逻辑。DDS 保存图像，Mesh 保存几何和作者快照，动画文件保存编号采样通道，原生特效包保存游戏需要的特效对象。修改目标、按键或绑定无需重新编码这些资源。

Blender 默认导出 `format=3`、`assembly_version=1`。最小的网格与材质替换由 Replace、Part 和两份资源组成。

```ini
[Mod]
format=3
id=ExampleCoat
assembly_version=1
controls=ini

[ReplaceCoat]
target.path=assets/example/coat.fbx
target.asset=Coat_LOD0
parts=PartCoat

[PartCoat]
mesh=MeshCoat
material=MaterialCoat

[MeshCoat]
path=meshes/Coat.effres

[MaterialCoat]
path=materials/Coat.effres
```

`Replace` 用游戏逻辑路径和 Mesh 资产名命中目标。`Part` 决定装上哪些作者资源。`material=MaterialCoat` 将材质用于命中的可见 Renderer，`path` 只写 Mod 内的资源文件位置。无条件显示可省略 `visible=1`，原版材质槽默认使用 0。普通换装可以共用同一份材质或 Part。

Blender 对新导出的长网格名生成较短的 Part ID，以便在规则中直接引用。导入的网格保留其 Part ID。覆盖同一 Mod 目录时，按当前网格名能匹配到的旧 Part ID 继续沿用。游戏资源的匹配字段继续写完整逻辑路径和 Mesh 资产名。

完整导出和 Format 2 迁移均可让相同目标、骨架和几何数据的 Part 共用一份 Mesh。每个 Part 仍保留自己的材质、显隐和按键规则。

### 换装时共用 Renderer

同一条 `Replace` 中，首个替换原版 Mesh 的 Part 可以与同网格、同材质槽的互斥换色共用原版 Renderer。各选项的显隐条件使用同一变量的不同值，例如 `$outfit == 0` 和 `$outfit == 1`，也可在等式前加相同的显隐条件。规则内的其他部件继续各自渲染，并可随同一个键显隐。单独绑定材质动画、形态键或特效的部件继续使用自己的 Renderer。

共用 Renderer 的款式由游戏异步加载选中的材质和贴图。首次冷切换期间保留已有款式，成功装配后切换。支持消融的换色可在过渡期间同时绘制新旧款式。几何不同的 Part 可以复用同一材质资源，各自保留骨骼绑定、裁剪范围和显隐。一个 Renderer 的实际 draw 次数还取决于子网格、Shader Pass 和游戏的渲染调度。

材质 `.effres` 保存游戏模板身份和作者的稀疏修改。DLL 在需要装配时用模板补齐未改字段。模板藏在某个 Prefab 资源闭包时，用 `source.prefab=assets/…/effect.prefab` 提供查找入口。旧材质声明里的 `source.path` 和 `source.asset` 仍可读取并用于核对。

通用变量、算术/if 动作、输入事件、属性绑定和 Ins 布局见 [INI 控制程序](ini-control-program.md)。旧包的装配语义继续生效。F10 比较解析后的装配关系，省略的默认值、等价的 LOD 路径写法和物理绑定写法共用一份比较结果。修改实际贴图绑定或资源文件仍会刷新相应资源。

## 独立骨架跟随角色骨骼

给已导出的独立骨架增加固定挂点时，在现有 `[Skeleton…]` 节里加一行 `mount_bone`。保留原有的节名和资源路径。下面的示例把背部附件挂在 Spine 上。

```ini
[SkeletonBack]
type=skeleton
path=skeletons/Back.effres
mount_bone=Bip001/Bip001_Pelvis/Spine
```

- 对应 Mesh 使用 `skeleton=Back`，引用该 Mesh 的 Part 使用 `additive=true`。作者骨架保留自己的动画和蒙皮索引，命名节点均为新增骨。不要同时声明 `retarget.*`。
- 路径从原独立骨架的装配根开始，逐级写出游戏骨名，大小写须一致。装配根是目标 Renderer 所在节点与原生根骨的最近公共祖先。每个角色单独查找。路径缺失或不唯一时装配会报错。
- 按原来的角色空间摆放并导出，装配时会抵消挂点的初始变换，之后附件跟随该骨运动。省略 `mount_bone` 仍挂到原装配根。此选项由新版 DLL 读取，Blender 暂未提供对应控件，重新导出后请核对该行。

## 更换武器目标

更换 `Replace` 的 `target.path`、`target.asset` 和相应 LOD 目标，即可复用作者资源。多级 LOD 共用 FBX 时写一行 `lod.path`，再写每级的 `lod.N.asset`。单级使用独立路径时用 `lod.N.path` 覆盖。仅由依赖包提供的 Mesh 仍可保留 Bundle 定位提示。

按 Part 挂载的常态特效跟随当前 Part。普通物理装配通过 `bind.N.rule` 和 `bind.N.lod` 指定 Replace/LOD，来源默认取该目标。重定向时，Manager 会在改动目标前把原来源写入 `bind.N.source.path/asset`。手工改目标时也要保留这两个旧值。详细示例见 [武器目标重定向](weapon-retargeting.md)。

## DDS 与采样设置

新导出不为每张 DDS 再生成 Texture `.effres`。例如：

```ini
[TextureFlow]
dds=textures/dao_Roll.dds
source.path=assets/example/source_texture.png
source.asset=SourceTexture
linear=false

[MaterialFlow]
path=materials/Flow.effres
texture._MainTex=TextureFlow
```

示例中的游戏来源路径、资源名和 Shader 槽应替换成实际值。Texture 的 `source.path` 和 `source.asset` 指定 Texture2D 模板。像素、尺寸、压缩格式和 mip 数据来自 DDS。省略采样字段时使用双线性（`filter=1`）、重复（`wrap=0`）、`aniso=1` 和 `mip_bias=0`。`filter=0/2` 分别对应点采样和三线性，`wrap=1/2/3` 分别对应钳制、镜像和单次镜像。

可以用 Photoshop 导出的受支持标准二维 DDS 覆盖该文件，也可以修改 `dds=` 指向另一张 Mod 内的贴图。无需同步更新旁边的 `.effres`。旧包已有的 Texture scaffold 仍兼容；旧文件缺失或旧 DDS 损坏，不应阻止 Blender 将完整的新导出事务式覆盖到该输出目录。

### DDS 制作与显存

当实际提交的 DDS 只含一级 mip 且编码数据达到 32 MiB 时，默认日志会出现 `[MOD-DDS-WARNING]`。同一共享键只提示一次，每次运行最多记录 64 个键。`encodedBytes` 表示本次提交的像素数据大小。评估多套配色的显存压力时，可结合详细日志中的 `[GAME-TEXTURE-MEMORY]` 与 `[BOUND-TEXTURE-MIPS]` 检查全局预算及绑定贴图的实际加载级别。

- 按画面中的尺寸与 UV 覆盖率分配像素。遮罩、小饰件和只在远处出现的部件可以先试 1K–2K，常近看的角色细节再按需用 4K。会同时显示的部位可以合图。若多个配色互斥，优先复用法线、遮罩等共用贴图，避免把每套配色的像素都放进同一张 8K 图。
- 彩色或带 Alpha 的贴图可用 BC7，双通道法线可用线性 BC5。Alpha 裁剪贴图生成 mip 时应检查细枝、发丝等边缘是否保住覆盖率。
- 完整 mip 链改善远处采样，也让 EFF 能在加载时跳过最大的 mip。整链常驻时，完整 mip 链反而比单独最高一级多约三分之一的空间。单张 8K 方形 BC7 或 BC5 的完整链约 85.3 MiB，从 4K 一级开始约 21.3 MiB。
- 玩家可在 `plugin/eff.ini` 的 `[Graphics]` 中设置 `mod_texture_max_size=4096`，从 8K mip 链中选用 4K 或更低的已有级别。没有合适 mip 时，有逻辑来源的作者 DDS 会改用该游戏贴图，并在日志中记录文件和原因。仅有 scaffold、无逻辑来源的旧资源保留最低可用级别并记录 `capUnmet=1`。默认值 `0` 保留作者分辨率。导出时可选择目标分辨率并生成完整 mip 链。
- DDS 继承模板的像素存储方式。游戏模板使用外置 `.resS` 时，EFF 也将像素放进 `.resS`。如果模板允许 mip 流式调度、贴图不可读且替换 DDS 提供完整 mip 链，替换贴图也沿用游戏的 mip 流式调度。外置像素存储本身并不保证高分辨率 mip 能按距离退出显存。
- 同一个 Mod 内，多条无旧版 scaffold 的 Texture 声明如果引用同一 DDS 文件、同一游戏模板及相同采样设置，可共用一个 Texture2D。不同的采样参数或游戏模板保留独立 Texture2D，同时可共享同一 DDS 的只读像素快照。

## 按键、变量和显隐

新导出声明 `controls=ini`，不生成 `controls.effres`：

```ini
[Mod]
format=3
id=Example
assembly_version=1
controls=ini
key_switch_enabled=1

[Constants]
persist $style=0
$enabled=1

[KeyStyle]
key=F7
type=cycle
$style=0,1

[PartFlow]
mesh=MeshFlow
material=MaterialFlow
visible=($style == 1) && ($enabled != 0)
```

`MeshFlow`、`MaterialFlow` 必须是同一 INI 中的资源声明。`cycle` 在多个值之间切换，`press` 写入一个目标值，`hold` 按住时以 `speed` 指定的速度接近目标值。显隐条件写在 `visible=`，支持算术、比较、`&&`、`||`、`!` 和括号；命令式 `if/else/endif` 放在 `[Action…] code=` 中，由 `[Event…]` 或面板按钮调用。

形态键通过 `Part` 中的 `shape.<通道名>=$变量` 绑定。材质动画通过 `[MaterialTrack…]` 的变量、材质、Shader 参数、类型和分量绑定。采样资源只保存数值通道，`[Animation…]` 在 INI 中指定通道对应的变量或骨骼路径，以及播放速度、循环、自动播放和快捷键。形态键、材质和骨骼轨道可使用同一个动画 ID 和时间轴。

### 显式限制材质应用范围

需要进一步限制原版 Renderer 时，可用 `material_scope` 引用 `[SourceSlots…]`，让多个 Part 共用显式筛选。每行匹配项由原版 Mesh 和原版 Material 各自的逻辑路径、资源名组成。近远 LOD 可用 `binding.1.*`、`binding.2.*` 等逐个声明。表的 `scope` 可填 `visible` 或 `shadows`。

```ini
[PartCoat]
mesh=MeshCoat
material=MaterialCoat
material_scope=SourceSlotsCloth

[PartTrim]
mesh=MeshTrim
material=MaterialTrim
material_scope=SourceSlotsCloth

[SourceSlotsCloth]
scope=visible
binding.0.mesh.path=assets/game/coat.asset
binding.0.mesh.asset=CoatLOD0
binding.0.material.path=assets/game/coat.mat
binding.0.material.asset=OriginalCoat
```

Blender 不再根据来源 Renderer 自动生成筛选，已显式定义的筛选在导入和再导出时保留。旧 Part 内联的 `material_binding.*` 继续可读。需要保留旧版无范围声明的行为时，使用 `material_scope=legacy`。改贴图时，在对应 `[Material…]` 下编辑 `texture.<Shader槽名>`。

特效通过装配语法表达用途。`[AttachEffect…]` 给命中的 Mesh 或其作者挂点添加常态特效；`[ReplaceEffect…]` 替换游戏逻辑 Prefab，沿用游戏原来的调用时机，影响该 Prefab 的全部调用。同一 `[ResourceEffect…]` 可被多条关系引用，资源本身不声明用途。旧 `EffectAttachment` 和 `mode` 仍兼容读取，新导出不再生成它们。

```ini
[ResourceEffectGlow]
type=effect
path=effects/柔光.effres
bundles=ResourceEffectGlow
author.0.resource=MaterialGlow
author.0.type=Material

[ResourceEffectAuthorGlow]
type=effect-author
path=effects/author/柔光.effres

[AttachEffectSwordGlow]
effect=ResourceEffectGlow
author=ResourceEffectAuthorGlow
label=刀身粒子
variable=$glow
target.prefab=assets/example/sword.prefab
target.path=assets/example/sword.fbx
target.asset=Sword_lod0
renderer=Meshes/lod0/Sword
position=0,0,0
rotation=0,0,0,1
scale=1,1,1

[ReplaceEffectSkillRing]
effect=ResourceEffectGlow
author=ResourceEffectAuthorGlow
label=技能头环
variable=$glow
target.path=assets/example/skill_ring.prefab
```

**替换范围**　`[ReplaceEffect…]` 替换 `target.path` 指向的特效 Prefab。如果节点的 `EffectSetting.effectEntityRenderVfxCfg.vfxNames` 引用了名字，游戏还会单独加载 `assets/beyond/dynamicassets/gameplay/effects/vfx/<名字>.asset`。角色残影的渐变、闪避分身的叠加材质、大招遮罩和溶解边缘色可能来自这份配置。当前没有 `[ReplaceRenderVfx…]` 入口。修改 Prefab 内的粒子或材质不会改写这份外部配置。

**静态颜色被覆盖时**　特效的 AnimationClip 能在播放时写入材质属性，恒定轨道也会生效。在 Blender 的特效时间轴中生成「原始资源 / 动画报告」，在文本编辑器搜索 `animatedMaterialProperties`，按片段、节点、材质槽和属性核对颜色通道。报告只列出能唯一定位节点并解析当前材质引用的绑定。导出特效编辑和构建特效资源时也会提示命中的属性，原片段的颜色曲线保持不变。

示例的 `$glow` 可用同一 INI 的 `[Parameter…]` 声明。Blender 可从作者控件生成这些关系和参数。存在作者 Empty 时，挂载关系另引用 `hierarchy` / `node`，路径取作者可读名称，与导出的 AnimationClip 绑定保持一致。独立特效 Mod 可以声明普通 Mesh、Material 和 DDS，粒子组件引用这些公共资源 ID。原生 Prefab 的内部字段位置、CAB/PathID、校验和与重定位偏移保存在资源内部。新导出的资源重名时采用数字后缀。

一个特效根拆成多个骨骼挂载时，每个挂载引用自己的运行包，并用 `author=` 共享同一份可编辑快照。主挂载默认使用序号 0，其他挂载用 `author_mount=` 指明序号。新版 Blender 插件也能读取把 `author=` 写在运行资源里的旧包。

仅使用游戏贴图时可声明一个纯逻辑引用，供普通材质和特效共同使用：

```ini
[TextureGameStar]
source.path=assets/example/star.png
source.asset=Star
```

不写 `dds` / `path` 就表示游戏持有该资源；不复制贴图，也不为它创建作者 Texture2D。作者 DDS 的声明方式保持上文规则。

Blender 导出角色、模型及独立特效 Mod 时，`.effanim` 用 ACL 压缩统一保存骨骼 TRS、作者 Transform、表情、材质和形态键样本。EFF 负责片段的绑定和播放，按活动实例读取动画，并共享解码后的样本。原有未压缩的 `.effanim` 和旧版原生 `.ab` 挂点输入仍可读取。ACL 文件需要支持 `EFF_ANIMATION_ACL/1` 的 DLL 和共享作者工具。

## Blender 往返与兼容

导入新的 INI 控制包时，形态键控制和快捷键恢复为 Blender 控件，形态键、材质和骨骼采样恢复为可编辑 Action。原变量名、动画 ID、显隐表达式和自定义按键关系随导入包保留；修改控件后再次导出会使用修改后的数值和按键。骨骼导出逐片段求值各自 Action，不把当前激活的一个 Action 当作全部动画。

一般显隐表达式和额外自定义按键关系由 INI 编辑，不承诺将任意表达式反推为 Blender 款式集合。资源位置由 INI 决定，文件名使用可读名称，重名采用数字后缀，内部资源 ID 不要求与文件名相同。

旧包显式声明 `controls=resource`，或保留 `ResourceControls` 而未声明控制模式时，DLL 仍读取旧控制资源；已有用户包不自动批量改写。运行时加载、游戏内 F10 和画面表现需要另行实测，离线往返测试不代替游戏验收。

设计依据见 [ADR-0002](adr/0002-runtime-resource-files.md)。

## 本轮本机验证（2026-11-12）

- DLL 已安装到 `D:\Hypergryph Launcher\games\Endfield Game\plugin\eff.dll`，3,169,792 字节，SHA256 `E8AAF988400BC2CDCF23A2B6B02B65A99ABC2B3B0222DE42CFB1B07217F7116B`，与正式构建产物相同。部署回执：`bin/local-deployments/20261112-012850-345/Dll.json`。
- Blender 已事务式安装到固定的 Blender 5.2 插件目录，59 个文件与当前源码和安装清单逐一校验一致。最终部署回执：`bin/local-deployments/20261112-013103-754/Blender.json`。回执 revision 是本地 `main` 的 HEAD；本轮修改仍在工作区，文件哈希反映实际安装内容，尚未提交、推送或发布。
- 作者/更新回归运行 136 项，1 项旧 Format 2 发布测试按既有规则跳过；其余通过。另有 21 项贴图/特效导出测试及 40 项 nativepack 目录测试通过。
- 已安装插件在 Blender 5.2.3 后台实例中通过 4 项控制往返测试和 8 项材质导入测试；材质编辑器检查通过。控制测试覆盖共享形态变量、改键后旧绑定移除、默认值修改、原材质变量保持、父子骨骼及同骨架多个 Action 分别导出。
- 原生 manifest、catalog、DDS 与完整 F10 模拟 API 测试通过；catalog 覆盖无 Texture scaffold 的 DDS 装配。未执行本轮游戏画面验收，也未批量改写用户已有 Mods。

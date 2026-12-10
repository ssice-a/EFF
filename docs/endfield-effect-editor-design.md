# 终末地动作特效编辑器方案

2026-12-10 · 预研设计

当前实现方向、数据契约、逐样本研究回执和实施依赖统一记录在主设计中。本文保留动作事件、序列编辑和 EFF 发布的领域设计，以及早期宿主比较。[特效查看器与编辑器主设计](effect-viewer-design.md)

## 交付目标

选择角色和动作后，在同一个时间轴上看见角色、武器、特效何时出现、绑到哪里、何时停止。可以逐层显隐、独显、暂停、逐帧查看和修改发射器、曲线、材质与挂点。编辑能保存和重开。发布后由 EFF 在游戏里验证原事件替换、常驻挂载或新增视觉事件各自的播放行为。

设计需要同时满足离线编辑预览和游戏原生对照。离线预览关注操作响应、可重复跳帧和场景对照。游戏内对照关注 Beyond 脚本、真实事件、实例池以及 HG 渲染管线的最终画面。用户已选择 C++ 应用与 AnimeStudio 导出接入，原生 Vulkan 和原始 SPIR-V 为当前调研主路线。粒子行为、人形求值位置与界面框架按主设计中的证据和提案继续落实。数据流向如下。

```mermaid
flowchart LR
    Game[本机游戏 VFS] --> Studio[AnimeStudio 与 EFF 索引]
    Studio --> Source[模型、特效来源、动作和事件证据]
    Source --> Edit[编辑器与离线预览]
    Edit --> Build[EFF 原生构建与发布]
    Build --> EFF[游戏内 EFF]
    EFF --> Check[事件记录与实际画面]
    Check --> Edit
```

## 现有能力和现场证据

| 已核对 | 对编辑器的意义 |
| --- | --- |
| AnimeStudio 可按逻辑路径得到 `.efffx`，包括 GameObject、组件、TypeTree、PPtr、原生快照及未解析诊断。Blender 已有原生层级、粒子参数、曲线、视口显隐与若干预览实现。 | 保留现有来源格式、编辑和编译入口。独立编辑器共用这些契约。 |
| 本机索引包含 `A_actor_zhuangfy_battle_attack_05`、同段命名的 `start`、`lightning`、`wpn`、`canying` 特效 Prefab，以及 `effects/vfx/p_fxbat_zhuangfy_attack_05_canying.asset`。 | 同一动作可以牵涉多个资源和不同对象类型。这些是待核实的候选。 |
| 本机 `p_fxbat_zhuangfy_ult_ring.efffx/effect.json` 有 6 个 GameObject、4 对粒子系统与渲染器、一个 `EffectSetting`。该来源也有网格、材质和 Shader 依赖。 | 有一个可立即用于 Prefab 编辑往返的独立样本。攻击和大招的触发关系分别取证。 |
| AnimeStudio `AnimationClip` 读取 `m_Events`，终末地事件含额外 `hashCodeType`。EFF 源码有 `PlayEffectHandler.OnFastAnimationEvent` 和 Animator 入状态的调用边界，目前用于预览时抑制原效果，且有独立的剧情 Timeline 绑定代码。 | 静态事件导出和实机观察都有现成入口。完整的事件参数解析、调用链关联和序列导入仍需做。 |
| Format 3 已定义 `ResourceEffect`、`AttachEffect` 和 `ReplaceEffect`，有实际来源的离线装配证据。 | 正式发布继续走 EFF。离线构建、资源加载成功、真实画面通过分别记录。 |

索引证据来自本机 2026-11-27 生成的缓存，扫描了 4,501,264 条资产记录。开始验证前需核对所测客户端与该索引的 VFS 指纹。`.fbx` 是某些 `AnimationClip` 的逻辑容器路径。庄方宜、林诺和汤汤也都有 `snapshot_action_config_*.json` 条目，其用途和与战斗事件的关联待核实。当前 `--export-eff-animations` 是面部动画入口，动作序列需要新增导出适配。[来源格式](../tools/AnimeStudio/docs/endfield-effects-source.md) · [AnimationClip 读取](../tools/AnimeStudio/AnimeStudio/Classes/AnimationClip.cs#L1982) · [EFF 游戏动作](../src/eiem_entry_game_bone_animation.h#L1945) · [剧情绑定](../src/eiem_entry_story.h#L160) · [Format 3 装配](format3-ini-assembly.md)

### 2026-12-10 的 Attack05 追踪结果

| 环节 | 已核验范围与剩余输入 |
| --- | --- |
| 角色与蒙皮 | Prefab 的 565 个 GameObject/Transform、52 个 SkinnedMeshRenderer 和 49 个 Mesh 已建立关系，全部 1,820 个 Renderer 骨骼槽与 Mesh hash 顺序匹配。游戏最终姿态与蒙皮顶点仍需对照 |
| 动画 | ACL 2.1.0 的 C++ 探针解出 331 帧、60 Hz、410 条 qvvf、151 条 scalar 和 28 条 rootMotion，路径、TRS masks 与常量已核对。22 个人形映射骨骼需要与直接动画合成。AnimeStudio 烘焙和 C++ 动态求值仍待比较 |
| 技能来源 | 提取的 121 份配置与 StringPool 载荷匹配当前 VFS。SkillData 的 `.json` 载荷使用 MemoryPack 和 StringPool 索引，原生契约关联当前 GameAssembly/metadata 摘要 |
| 连续时间轴 | Attack5 的 20 条 Timeline 已连续解析并重编码核对 `[0,10128)`，覆盖动画、转向、根运动、移动输入、条件/子技能、相机、霸体、武器、语音/声音、输入缓存、允许后续技能及八条特效。配置时基为磁盘普通路径的 30 fps。父技能总长 10,558 字节，末尾 430 字节已消费并重编码核对，48 个父字段读取顺序均已具名核验；九个嵌套 wrapper 的 32 个具名字段完成原生 setter/Deserialize 写入的静态映射。样本中的 16 个集合为空，非空元素布局及实际触发仍待验证 |
| 特效引用 | 八条 EffectAction 的 21 字段、Cfg 的 86 字段和当前嵌套形状均已消费。直接引用包括 `attack_05`、`attack_05_pp`、`attack_05_start`、`attack_05_canying`、`attack_05_wpn`、`attack_05_02`、`bash`、`attack_03_asset`，共同前缀为 `P_fxbat_zhuangfy_`。配置区间、释放开关与主控条件已取得，实际创建/绘制/停止/回收继续对照 |
| 挂点和跟随 | 当前 metadata 与原生注册类型确认 VBHit=52、WepR=63，FollowTarget 移动/旋转枚举值均为 1，方向 None/Target/Source 为 -1/0/1。角色/武器的实际 Transform 映射、偏移合成和失效回退继续取证 |
| 程序与材质 | VFXBaseV2 解出 3,012 个 SPIR-V 阶段，抽检八个通过验证。两次拖尾绘制与资源程序逐字节匹配，一个 464 字节材质 UBO 与反射匹配。离线运行仍需对应绘制输入和 Pass 调度 |
| 普通与 HG 粒子 | start/lightning 的 17 对 ParticleSystem/Renderer 完整读取，公式、随机与模块顺序待实机数值对照。两类 HG Shader 各含 requiredRuntimeCaps=113/0 的两个 Vulkan 包，共 22 个 SPIR-V 阶段通过 Vulkan 1.1 静态验证。选包规则、pipeline 执行、计算调度、状态和碰撞输入待补 |

旧索引和当前 VFS 的全局指纹有差异，上表使用逐样本摘要匹配记录当前适用范围。20 个研究脚本各运行两次，40 次成功，30 份报告摘要两轮一致，HG 静态契约另有重复回执。研究文件位于本机忽略目录，正式适配时整理版本化契约与可再生成回执。[完整研究与证据链接](effect-viewer-design.md#5-定案前调研与已有抓帧证据) · [时间轴与八个效果的详细结果](effect-viewer-design.md#56-r3-技能动作和特效引用) · [父技能尾部解码](../bin/vfx-research-20261210/config-current/skill-tail-payload-probe.json) · [嵌套具名字段映射](../bin/vfx-research-20261210/config-current/skill-tail-nested-native-probe.json) · [枚举契约](../bin/vfx-research-20261210/config-current/effect-enum-contract.json) · [实施依赖](effect-viewer-design.md#9-实施依赖与待取得的证据)

## 文件和编辑边界

| 层 | 约定 |
| --- | --- |
| 游戏来源 | VFS 中的 Unity 原生对象与游戏配置。特效常见入口是 PFB，沿着 GameObject、Transform、ParticleSystem、Renderer、Material、Mesh、Texture、Shader、Clip 及游戏组件引用读取。具体资源也可能是 `.asset` 或剧情 `.playable`。 |
| 编辑来源 | `.efffx` 仍是特效来源底稿，角色可沿现有 `.eff` 来源导入。使用逻辑路径、类型、资产名及必要的所属 Prefab 标识资源，节点用完整层级定位并处理重名。CAB/PathID、VFS 指纹和内容摘要用于在当前来源核验。 |
| 作者工程 | 特效字段和新增资源继续写 `.effedit.json`。新增一个版本化的动作序列文档，引用角色、场景、动作、特效与证据，并保存轨道和作者事件。相机、视口显隐、独显属于编辑器状态。作者新节点及事件分配稳定 ID。 |
| 发布 | 使用现有编译器生成改写后的原生 Bundle 与 Format 3 `mod.ini`，作者 Mesh、材质和纹理走现有资源声明。游戏资产由游戏解析。材质等内嵌资源在需要时携带可加载的所属 Prefab，保留依赖租约。 |

未知对象保留原始数据及其依赖证据，已有安全编辑适配的字段才可写。来源指纹或目标身份变化时重新解析。出现多个候选或缺引用时，界面显示具体来源和受影响的轨道，发布前校验挂点、序列化类型、引用及资源归属。仅修改一个发射器时保留其他组件的原生内容，增量处理受影响包。[原生往返](effect-roundtrip-architecture-review-20261107.md) · [游戏资源依赖](effect-game-dependencies-20261114.md) · [现有资源装配](effect-resource-architecture-audit-20261115.md)

序列文档拟包含来源版本、角色与动作绑定、轨道、预览场景输入及证据引用。每条特效轨道有稳定 ID、特效资源引用、目标角色或武器、挂点和有序事件。事件保存触发类型、时基、时间、同刻顺序、条件和停止策略。区间型轨道在开始和结束时分别应用状态，离散轨道按事件顺序求值。已有采样动画仍用 `.effanim` 及相应的运行时绑定，序列文档保存各轨道之间的关联。[动画发布格式](format3-ini-assembly.md)

### 三种游戏播放方式

1. **改现有效果**。`ReplaceEffect` 指向游戏逻辑 Prefab，沿用原调用时机和挂点语义，同一逻辑 Prefab 的所有调用都会受影响。验证候选在这条动作以外是否被复用。
2. **制作常驻特效**。创建或复制原生发射器，指定 Mesh 或精确骨骼挂点，用 `AttachEffect` 发布。验证从空白创建、材质解析、世界与 UI owner、LOD、F10 以及卸载。
3. **改变某一次触发或新增视觉轨道**。需要验证原事件配置的定向写回，或实现 EFF 的动作绑定与视觉事件播放器。优先立一个按真实角色 owner、动作、状态与循环序号触发的作者轨道，验证中断、重复进入、目标缺失和释放。编辑器将超出已验证发布能力的轨道标为仅预览。音频、伤害与命中等游戏逻辑继续由原游戏处理。

## 动作、事件与跳帧

1. **定位资源**。从角色 Prefab 的 Animator、Avatar、Controller 或 OverrideController 查角色状态、混合层、重定向和 Clip。针对剧情另查 PlayableDirector、TimelineAsset、Track、Clip 和实际绑定。战斗从技能或动作配置查已知引用，读取 Clip `m_Events`、自定义快速事件、状态行为、EffectActionCfg 或等价实际配置。每条已解析引用记录来源。事件配置和 Clip 分开导出，再组成可查的动作序列。[触发和实例研究](effects-authoring-research-20261019.md) · [剧情资源参考](https://github.com/Variante/endfield_research_kit)
2. **实机确认一次完整动作**。记录真实 Animator 状态、Clip、层、循环和归一化时间、时间倍率，以及原事件、实际请求的特效路径、挂点、owner、实例创建和停止。用同一条时间线关联静态证据、实际触发及异步资源可用时刻。重复播放、命中与未命中、打断各采一次，保留无法解释的分支。观察优先复用现有 EFF 诊断边界。开发试播只对指定的本地预览实例生效。[现有调试基座](archive/effects/effects-runtime-debug.md)
3. **规范时间数据**。工程用秒作时间轴，帧号按选定帧率显示。保留原始秒、归一化时间、事件顺序和来源证据。记录轨道时基、动作层、挂点、跟随规则、可见性、开始、结束、循环与释放。标记事件是来源已解析、实机已观察、作者新增还是仍待确认。实际目标位置、地面、相机、速度和随机种子是预览场景输入。
4. **让跳帧可重复**。先求角色姿态和挂点，再按事件顺序施加动画、触发和粒子模拟。暂停、单步、拖动用同一评估器，逆向拖动从有效检查点或序列起点固定步长重演。检查点只有在可重建粒子、子发射、拖尾和必要历史时才使用。实机提供重播和对照。仅能前向运行的组件标明范围。[Unity 粒子 Simulate](https://docs.unity3d.com/ScriptReference/ParticleSystem.Simulate.html) · [现有 Clip 采样器](../tools/Blender/eiem_effect_timeline.py)

庄方宜 `A_actor_zhuangfy_battle_attack_05` 已用于当前追踪，有同段命名的发射器、武器和残影资源可供对照。连续记录覆盖范围见上表。案例需要分别记录效果自行延迟、动画通知时间、加载完成时间和首次绘制时间。

## 游戏的定制分别落在哪一层

| 层 | 已有证据 | 选型前要厘清的问题 |
| --- | --- | --- |
| 普通粒子模拟 | 来源有 `ParticleSystem`（classID 198）及标准模块名。 | 固定发射器、种子、步长和形状，比较生成数量、寿命、位置、速度、随机、曲线和子发射。字段同名只能说明数据结构相近。普通模拟能否复用取决于行为对照。 |
| HG GPU 粒子模拟 | 原生枫叶堆使用独立的 `HGGPUParticleSystem`（classID 1196445779），引用计算材质、渲染材质和 Mesh，部分碰撞依赖深度或地形输入。 | 查计算程序、输入缓冲、纹理、调度、粒子状态和生成的绘制数据。独立完整编辑需要适配这种系统，具体实现可能是移植必要计算 Pass、重实现行为或调用可验证的原生路径。 |
| 游戏调度和其他效果组件 | `EffectSetting`、`EffectAnimation`、`VFXTrailRenderer`、`VFXAutoEmissiveRate` 分别参与控制、动画、拖尾和发射率。 | 追每个组件何时写入参数、生命周期与挂点。将普通 `TrailModule` 与 HG 武器拖尾作为两种来源验证。 |
| 绘制和合成 | EFF 源码绑定 `ParticleSystemRenderer.renderInUI`，已有实机设置与回读记录。HGRP 花瓣的 Vulkan 抓帧记录了分 Pass 绘制、运动输出及 TAA。 | 核对顶点流、队列、混合、深度、UI 合成及历史缓冲。粒子运动相同仍可能产生不同画面。 |

当前 C++ 方案需要按模块重建普通粒子求值，并分别核验调度、Renderer 和 HGRP 输入。`HGGPUParticleSystem` 有独立的资产和计算契约，需要单独估算离线预览及 EFF 新建发布能力。本机庄方宜环的 15 个来源序列化文件均记录 `2021.3.34f5`，这是文件版本证据，行为兼容性待验证。[特效组件调查](effects-authoring-research-20261019.md) · [HG GPU 粒子与碰撞](effect-ground-collision-research-20261021.md) · [UI 渲染记录](effect-recovery-20261021.md) · [花瓣 Vulkan 抓帧](petal-taa-frame-analysis-20261021.md)

## 早期预览宿主与后端比较

用户选择 C++ 后，当前方案沿原生 Vulkan 和原始 SPIR-V 推进。下面保留选择前的宿主比较及成本依据。游戏的 Vulkan 绘制路径已有抓帧证据，直接使用 Vulkan 可以控制 Shader、缓冲布局、渲染目标、Pass 顺序和同步。仍需取得或重建 descriptor 对应资源、动态 uniform offset、顶点与粒子输入、深度和场景颜色、运动向量与历史缓冲。花瓣的运动输出和 TAA resolve 由不同步骤完成，其结果取决于游戏实际提供的逐帧顶点数据。[花瓣 Vulkan 抓帧](petal-taa-frame-analysis-20261021.md) · [当前决策状态](effect-viewer-design.md#6-决策状态)

| 路线 | 可复用的能力 | 主要待验证与成本 |
| --- | --- | --- |
| 标准 Unity 宿主，可选 Vulkan 后端 | ParticleSystem、蒙皮、动画和场景工具。可考虑 C# 与 UI Toolkit 构建界面。 | 普通粒子行为是否兼容。HG GPU 模拟、自定义组件和 HGRP Pass 需要对应适配。Unity 使用 Vulkan 时，渲染顺序和资源布局仍取决于选用的管线。 |
| 自建 Vulkan 预览 | 可按终末地抓帧复原资源绑定、计算与渲染 Pass，精确控制离屏、时间历史及调试视图。 | 需要取得或生成角色动画、蒙皮和粒子数据，恢复 Shader 契约、渲染通道与资源生命周期。普通粒子模拟也需选定来源。界面技术可独立比较。 |
| EFF 游戏内原生预览，可外接创作界面 | 复用本机游戏实际的普通粒子、HG 模拟、Beyond 行为和渲染管线，适合作为画面基准。 | 需查选中实例能否安全隔离、单步、调参和恢复。依赖游戏会话与版本。独立跳帧、撤销和外部视口的可行性需各自验证。 |

当前职责划分为 AnimeStudio 导出与原生构建、C++ 离线编辑与求值、EFF 游戏内发布和对照。普通粒子、自定义计算与历史回放各自登记模拟驱动、绘制输入和状态保存范围。独立界面的 Win32、Dear ImGui docking 与 CMake 组合仍为主设计中的提案。

界面按创作操作设计。左侧是角色、武器、特效实例与 Prefab 子层级，中央是可切换机位的实时视口，右侧是原生组件、可编辑属性、共享资源影响范围及诊断，底部是动作、事件、显隐、挂点、粒子和材质轨道。眼睛和独显只改变该次视口绘制，保持依赖节点和模拟。停止模拟、编辑原生启用状态和删除各有明确操作。正式发布前可查看作用范围、回滚上次成功版本及冲突位置。

本地编辑直接更新受影响的预览对象。实机实时调参先从已证实可用的标量和曲线参数做白名单更新，限定到预览 owner 和包代际。拓扑变更、材质资源引用和纹理更换走受影响特效重编与异步换代。构建或加载失败保留上一可用实例。每项分别测从提交到画面变化的 P50/P95、首次准备、稳定播放帧时间和多次换代后的资源数量。正式 Mod 使用既有发布和 F10 路径，开发试播的能力和性能单独验收。[EFF 生命周期](../CONTEXT.md) · [F10 现场记录](effect-f10-live-owner-20261115.md)

## Shader 和复杂画面

**解包用于恢复材质和 Shader 资产，反编译用于分析已编译的变体，实际绘制抓帧用于确认使用了哪一个 Pass。** 从原生 Material 读纹理、采样、HDR 值、关键词、队列，用 Shader 资产的属性、Pass 和编译程序分析输入输出。抓帧补齐深度、混合、裁剪、模板、顶点流、常量、RT、运动向量、注入顺序及后处理。根据证据为离线宿主实现对应的材质适配。正式 Mod 优先引用游戏 Shader 与其已验证的关键词组合。自定义 Shader 或全屏 Pass 需另外建立运行时兼容验证。

| 样本或能力 | 需要还原的输入与校验 |
| --- | --- |
| 普通 Billboard、Mesh 粒子 | 渲染朝向、pivot、坐标系、出生空间、随机种子、曲线、子发射、顶点色与 CustomData、渐变、图集帧、排序和混合。隔离发射器比较数量、存活、姿态与边缘。 |
| 汤汤水花 | 已知 Softbody VAT 使用 `RGBAHalf` 与 UV1，原 Clip 含 `_displayFrame` 和溶解 UV 曲线，且存在多材质层与独立拖尾槽。逐项核对贴图数值、变形顶点、播放帧、拖尾历史。已有样本材质 `_UseRefract=0`，折射作为另一组受控变量验证。 |
| 花瓣与软粒子 | 控制相机和深度，区分穿插边缘、透明混合、TAA 历史和运动向量。仓库 Vulkan 帧已确认某次花瓣绘制的逐粒子运动未进入运动输出，单改 Renderer 字段不足以修复。 |
| 残影、碰撞、命中特效 | 验证角色姿态捕获、真实 owner、LOD、武器节点、碰撞体、命中分支、重播和清理。残影先查同名 `.asset` 与 Prefab 的实际关系和调用，再录制或者适配。 |
| Beyond 自定义行为与管线效果 | 每种按真实类、资产、渲染输入和生命周期逐个适配。能稳定记录的状态可做限定场景的回放。未知行为继续保留数据并在游戏内对照。 |

现有研究记录提供了可比较的具体字段和画面失败证据。[汤汤 VAT 与拖尾](tangtang-water-effect-research-20261105.md) · [花瓣 Vulkan 抓帧](petal-taa-frame-analysis-20261021.md) · [软粒子对照](soft-particle-preview-parity-20261114.md) · [人物残影](character-afterimage-diagnosis-20261117.md)

### 社区资料怎么用

- 非官方网页版 HGRP 的作者说明其 TypeScript/WebGPU 渲染参考第三方 Uber Shader 反编译结果，并使用自建粒子系统。沿用其材质契约和色彩空间研究思路，粒子与实时触发继续按 EFF 样本验证。[作者技术说明](https://www.bilibili.com/video/BV1SWCwz2Ej1/) · [更新演示](https://www.bilibili.com/video/BV1U8CBzEExp/)
- `endfield-godot` 可见 Rossi 的皮肤、头发、眼睛、描边、Bloom、色调映射等对应源文件，用作角色与后处理参考。公开仓库元数据未列出许可证，设计以可独立核验的输入和输出为准。[Godot Shader 目录](https://github.com/EvanLuo42/endfield-godot/tree/master/shaders) · [莱万汀二测还原展示](https://www.bilibili.com/video/BV19e9VYvELX/)
- Endfield Research Kit 的公开目录列出技能、动作引用、投射物和数据脚本，适合寻找候选配置。用本机游戏版本和实际事件序列核对。[Endfield Research Kit](https://github.com/Variante/endfield_research_kit)

## 后续验证所需证据

| 维度 | 需要补齐 | 用来判断什么 |
| --- | --- | --- |
| 模拟复用 | 同一组标准粒子的固定种子与步长对照，加一个 HG GPU 枫叶案例，记录状态、绘制顶点、拖尾与碰撞输入。 | 普通模块复用程度、HG 专有模拟适配量。若只能获得逐帧画面，则把该案例的模拟一致性保留为未知。 |
| 绘制还原 | 同一时刻的顶点和材质输入用于 C++ 离线视口与实机对照。汤汤水花检查 VAT、材质层和拖尾，花瓣检查深度、透明和 TAA 历史。 | 确定 Vulkan 资源绑定、全局环境、Pass 调度及历史恢复的实现范围。 |
| 动作和交互 | 找到一条真实状态、Clip、触发、资源、挂点和释放链。按相同输入比较拖动、逐帧、显隐、参数更新和台前延迟。 | 序列格式能记录到什么粒度，哪些交互适合在离线宿主求值或在游戏会话中观察。 |
| EFF 发布 | 分别评估原动作替换、从空白创建的挂载和自定义视觉事件。核对实际画面、重播、F10、错误回退、切换和卸载。 | 可发布的源类型、属性和事件，及其对资源依赖和实例生命周期的要求。 |

后续沿主设计的分阶段交付推进，使用同一组实机样本对照模拟、绘制和编辑交互，按覆盖范围、保真度、交互延迟及维护成本调整实现。人形求值位置、UI 依赖、角色材质范围与时间轴性能参数保留明确的待定或提案状态。[实施顺序与验收](effect-viewer-design.md#7-实施顺序提案)

# 终末地特效查看器与编辑器设计

> [!NOTE]
> 2026-12-13 决策定稿更新（基于 2026-12-10 预研基线）。本文记录功能范围、数据契约、引擎对标 UI 设计、已确认决策与实施顺序。事实附来源及样本范围，社区资料注明版本，新增接口、时间语义和性能预算在实测中校准。
> 动作事件、Timeline 序列文档与 EFF 发布契约的预研设计见 [动作特效编辑器方案](endfield-effect-editor-design.md)。

## 1. 目标

- 还原、预览和编辑游戏特效；支持分层隐藏、单独显示、拖时间轴，做到所见即所得。
- 查看人物动作和对应的特效，理解技能逻辑。
- 编辑结果通过 EFF 导出，再进游戏验收（F10）。

发布沿用 EFF 已验证的游戏着色器引用与材质参数编辑能力。新增游戏着色器的加载和生命周期另有依赖，当前设计围绕现有游戏程序建立预览和发布契约。

## 2. 功能清单

| 模块 | 功能 | 优先级 |
|---|---|---|
| A 资源 | 按角色/技能/名称检索特效；加载 Prefab、材质、着色器、贴图、Mesh、角色、动画、技能配置；缓存 | P0 |
| B 层级 | 节点树；组件列表；显隐、单独显示、锁定；同时加载多个特效；挂到骨骼 | P0 |
| C 播放 | 播放、暂停、单帧步进、拖动、循环、倍速；可确定性回溯到任意时刻 | P0 |
| D 时间视图 | 每个发射器的时间条（startDelay、持续时间、Burst、子发射器）；技能轨道（动作、特效、音效事件） | P1 |
| E 粒子模拟 | 普通 ParticleSystem 全部模块按使用率逐步实现，覆盖游戏新增字段（如 `limitAliveDistance`）、子发射器和拖尾。独立调查 `HGGPUParticleSystem` 的计算模拟与渲染数据 | P0 起步，逐步补齐 |
| F 非粒子元素 | MeshRenderer 加材质动画、特效节点上的 AnimationClip 和 Animator、Trail/Line Renderer，以及 VAT、扭曲、贴花等 | P0–P1 |
| G 游戏脚本 | `EffectSetting`、`EffectAnimation`、`VFXAutoEmissiveRate` 等逐个复刻（按反编译结果） | P1–P2 |
| H 渲染 | Unity 式材质系统（属性、关键字、渲染队列、各 Pass 的混合/深度/剔除状态）；HDR；泛光和色调映射；深度图（软粒子）；抓屏（扭曲） | P0 |
| I 调试视图 | 线框、Overdraw、粒子数、包围盒、发射形状 Gizmo、单个 Pass 和 Buffer 查看 | P1 |
| J 角色 | 蒙皮网格；角色着色器（卡通渲染，范围待定）；普通骨骼和人形骨骼动画；骨骼列表、挂点 | P1 |
| K 技能逻辑 | 解析技能/动作配置 → 时间轴和逻辑视图，能回答"这个特效为什么在这里播放" | P2 实现，R3 提前调研 |
| L 编辑 | 按 TypeTree 自动生成的通用属性面板，加上曲线、渐变、MinMax 等专用控件；撤销/重做；复制粘贴模块和发射器；增删发射器；替换材质/贴图引用；导入贴图；和原版对比差异 | P0–P1 |
| M 导出集成 | 写出 EFF 编辑格式 → 调 AnimeStudio 构建 → 部署到 mods → 触发 F10；以后可选接 EFF 的 `effects-debug` 管道做实时联动 | P0 |
| N 还原度验证 | 和游戏截图或抓帧并排对比；数值采样对照（EFF 已有 `[EFFECT-PARAMETERS]`） | P1 |

## 3. 分层框架（和具体技术选型无关）

```mermaid
flowchart TD
  UI["界面层 · 停靠面板、属性面板、时间轴、视口"] --> DOC
  DOC["文档层 · TypeTree 对象图、编辑记录、撤销与差异"] --> RT
  RT["运行时层 · 场景、粒子、动画、组件行为"] --> RD
  RD["渲染层 · 材质、Pass、后处理、调试视图"] --> GFX["Vulkan"]
  AS["AnimeStudio · VFS 检索、解析、导出"] --> DATA["数据层 · 导出资源、依赖和派生缓存"] --> DOC
  DOC --> EXP["集成层 · EFF 编辑、构建、部署、F10"]
```

各层遵循以下约定。

1. **资源编辑以游戏原生的 TypeTree 对象图为权威数据**，和 EFF 的 `effect.json` 一致，未知字段与不透明原生数据随来源保留。运行时从对象图生成类型化缓存、模拟状态和 GPU 数据。
2. **运行时层不依赖界面**：可以离线跑模拟，再和游戏采样对比，方便写回归测试。
3. **渲染层显式定义着色器所需的数据和 Pass 调度**，主路径运行原始 SPIR-V，反编译辅助理解参数、关键字和算法。
4. **工程保存完整编辑上下文**，多特效装配、角色动作绑定、时间轴事件、预览环境和编辑器状态与资源对象图建立稳定引用，见 3.6。

### 3.1 C++ 查看器与 AnimeStudio 的职责

2026-12-10 用户选择 C++ 作为查看器主方案，数据接入采用 AnimeStudio 导出资源。

| 部分 | 职责 |
|---|---|
| AnimeStudio | 检索游戏 VFS，解析原生资源，导出对象图、依赖、着色器、纹理、网格、动画及已查明的动作事件数据。消费 EFF 编辑数据并构建原生特效资源 |
| C++ 查看器 | 读取导出资源、保存工程与编辑记录、执行粒子模拟和动画求值、管理时间轴和场景、生成绘制数据、调用 Vulkan 渲染、写出 EFF 编辑数据并协调构建与部署 |
| EFF | 在游戏内解析发布资源，执行替换或挂载，管理实例和资源生命周期，提供实际播放与画面对照 |

复用现有 `.efffx` 来源包、`effect.json` 和 `.effedit.json` 的往返约定。查看器可读取用户预先导出的资源，也可在用户打开新资源时调用 AnimeStudio 的导出命令。现有命令和需要扩展的进度、取消行为见 3.8。

### 3.2 导出数据约定

现有 `.efffx` 已包含来源快照、对象图、schema、引用和部分预览数据。提议在包内增加版本化的 `runtime/manifest.json` 及二进制载荷，沿用原对象身份和引用。该路径及以下新增字段均为待实现契约。

| 数据 | 导出内容与待补能力 |
|---|---|
| 清单与来源 | 格式版本、导出器版本、游戏资源指纹、逻辑资源路径、原生来源身份、依赖关系、文件摘要与未解析项。作者新增对象使用稳定 ID，原生对象保留来源映射 |
| 对象图 | 层级、组件、完整 TypeTree 字段和 schema、对象引用、未知字段及不透明原生载荷，支持编辑和原生重建 |
| Mesh 与蒙皮 | 顶点布局、全部使用的 UV 通道、颜色、法线、切线、索引、拓扑、子网格、骨骼索引与权重、bindpose、Renderer 骨骼顺序与 rootBone、骨架绑定。导出应用过的解压和坐标转换记录，包含已支持的 `dimension=0x31` 压缩法线/切线 |
| Texture | 维度、层和面、mip、格式、色彩空间及对应像素。VAT 等数据纹理保留浮点精度与采样语义。现有预览写入器会将纹理转成 PNG，`RGBAHalf` / `RGBAFloat` 已标记为预览用途，需要补充保真载荷 |
| Shader 与 Material | 原始 SPIR-V 阶段、入口、关键字到阶段程序的映射、Pass 与渲染状态、描述符及缓冲成员反射、属性默认值、材质属性和资源引用。R1 探针成果需接入正式导出接口 |
| 动画 | 原始 ACL 三段载荷、generic bindings、TRS masks、常量与默认值索引、首末帧数值、Avatar 完整骨架与人形配置、Prefab 局部姿态、材质/组件轨道、AnimationEvent 和 managed references。派生采样注明求值器与插值约定，具体契约见 3.2.4 |
| 动作与技能 | SkillData、AnimationConfig、配套 StringPool、原配置字节范围、union/formatter 版本及已解析字段。触发时刻、执行顺序、条件、挂点、空间和停止策略分别记录解析依据与实机观察。当前有界结果见 5.6 |

C++ 在加载和编辑后生成适合连续计算的运行时数据与 GPU 缓冲。曲线、纹理转换和 shader 解析可生成派生缓存，缓存关联来源摘要与格式版本。每帧模拟、动画求值和绘制使用已准备的数据。

#### 3.2.1 清单、身份与兼容

- 现有 `effect.json` 为 `EFF_EFFECT_SOURCE` v1，`source/manifest.json` 为 `EFFSOURCE` v1。新运行时清单独立保存格式版本、导出器构建、源清单 SHA-256、源对象数据摘要、VFS 指纹、适配器版本、依赖和逐资源诊断。
- 原生身份沿用小写 CAB 与有符号 int64 PathID 组成的现有字符串。C++ JSON 读取器保留整数精度，既有数字字段直接读取 int64。新增跨语言身份字段采用十进制字符串。数组偏移和长度使用带溢出校验的 uint64。
- 逻辑游戏引用保存路径、类型、名称及必要的所属 Prefab。CAB/PathID 与内容摘要承担本次来源核验。游戏更新后的重新定位展示候选与冲突，用户工程保留原绑定证据。
- 作者对象、场景实例、轨道和事件各有独立稳定 ID。同一原生发射器可以生成多个实例，每个实例分别保存挂点、种子和寿命。复制资源生成作者 ID，复制实例继续引用选定资源。
- 现有层级条目的 `identity` 对应 GameObject，`transform`、`parent`、`children` 对应 Transform。适配器先建立 GameObject 与 Transform 双向表，再生成场景树。
- `referenceCoverage=all-typed-pointers` 表示该对象已扫描 TypeTree PPtr。`native-snapshot-only` 表示快照保留。新的类型化依赖扫描继续记录 bulk 资源和配置引用的实际覆盖范围。
- 逐资源记录解析、预览求值、原生编辑、构建和实机验收能力，以及具体缺失项。旧包通过当前 PNG/JSON 预览入口打开，完整功能按已携带数据启用。编辑后以原生数据重新派生受影响缓存。

以上现状来自 [来源写入器](../tools/AnimeStudio/AnimeStudio.GUI/EiemEffectSourceWriter.cs) 和 [来源格式](../tools/AnimeStudio/docs/endfield-effects-source.md)。

#### 3.2.2 数组、Mesh 与 Texture

| 项目 | 提议契约 |
|---|---|
| 通用数组 | 小端。清单给出相对文件、SHA-256、字节范围、标量类型、元素数、分量数、步长、归一化规则和语义。向量数组建议 16 字节起始对齐。载入检查范围、乘法溢出和依赖摘要 |
| Mesh | 明确导出的索引缓冲及每个子网格的 `firstIndex`、`indexCount`、拓扑、`baseVertex`、材质槽。拓扑转换后同时重写全部对应范围。保留顶点通道维度及格式、UV0–7、法线、切线和颜色 |
| 蒙皮 | 导出每顶点影响数、骨骼索引与权重、bindpose、Renderer 的骨骼列表与 rootBone、网格和骨架关系。通道截断或重归一化有显式转换记录 |
| Texture | 保存维度、数组层、立方体面、各 mip 偏移和尺寸、像素格式、色彩空间、行距与块压缩布局。支持原压缩载荷或注明格式的无损解码载荷 |
| 数据纹理 | VAT 等保留 Half/Float 数值、通道和采样器信息。预览缩略图独立生成。采样约定覆盖 wrap、filter、mip、各向异性和 UV 变换 |
| 材质常量 | 按 shader 反射中的偏移、矩阵步长、数组步长和标量宽度写缓冲。动态 UBO 偏移另按 Vulkan 设备对齐限制分配 |

当前 `Mesh.GetTriangles()` 会拼接三角化索引，并改写部分子网格 `indexCount`。预览写入器同时输出 `m_Indices` 和原生 `firstByte`、拓扑，因此新导出需要统一索引语义。当前纹理预览为 PNG，完整 mip、浮点数据和采样语义需要扩展。[Mesh 处理](../tools/AnimeStudio/AnimeStudio/Classes/Mesh.cs#L1332) · [预览写入器](../tools/AnimeStudio/AnimeStudio.GUI/EiemEffectPreviewWriter.cs)

#### 3.2.3 坐标与数值

提议源数据和 CPU 场景统一使用 Unity 的 Y-up、Z-forward 坐标约定，距离保留游戏原单位并记录 `metersPerUnit` 的验证状态。矩阵采用列向量，清单明确存储顺序，四元数分量固定为 xyzw。原始资源与导出转换分别记录，避免重复应用坐标变换。

Vulkan 投影、屏幕 Y、正反面、深度范围和 reversed-Z 由对应渲染配置声明，并与已取证的 shader 矩阵输入核对。转换同时覆盖法线、切线手性、bindpose、根运动、速度、碰撞输入和运动向量。用非对称网格、已知三角形、单骨骼姿态及深度采样分别验收。颜色插值和混合在声明的线性空间执行，展示输出使用对应色彩转换。

#### 3.2.4 动画与行为载荷

Attack05 的实测表明，连续预览需要同时携带直接 Transform 通道、人形肌肉通道及其合成信息。以下为正式导出扩展的提议，已有数据映射结果见 5.5。

| 载荷 | 字段与求值约定 |
|---|---|
| Clip 原始数据 | 保留 transforms、scalars、rootMotion ACL 各自的有效长度、容器填充、轨道数、采样数、采样率、压缩版本与 hash。记录 generic bindings 的原顺序、属性和路径 hash，以及 masks、constant/default indices 和首末帧数据 |
| 绑定展开表 | 每项给出来源 binding、通道类别、分量数、ACL 轨道或常量索引、目标 Transform/组件身份。保留可核验的消费计数。样本 masks 使用三个 MSB-first TRS 平面，正式适配逐 Clip 校验布局 |
| 骨架与蒙皮 | 分别保存 Prefab 局部 TRS、Avatar default pose、Avatar skeleton pose、完整父索引、TOS、human-to-full 映射、肌肉轴配置、Renderer 骨骼顺序、rootBone 和 Mesh bindpose。缺省姿态来源随求值器明确记录 |
| 人形与根运动 | 原样保留 muscle、Body/Root、IK/TDoF 候选属性及 Avatar 数据，记录已解释通道。派生骨骼动画附求值器版本、输入摘要、采样/插值、根运动、IK 与约束配置及姿态验收状态 |
| 行为与事件 | 保留普通 AnimationEvent、游戏扩展字段、managed reference 类型与 registry、阈值、快速事件开关及 handler 配置。事件数据和运行触发各自关联证据 |
| 技能动作树 | 保留 Timeline、Sequence、条件、成功/失败分支及嵌套 action 的原始顺序、union tag、字段范围、priority 和来源索引。每个节点关联原配置、父节点及解析证据，逻辑视图与时间轴引用同一动作树 |
| 子技能与上下文 | 递归收集 SpawnAbilityEntity 的实体定义、子 SkillData、配套配置和资源引用，记录依赖循环与未解析项。导出 context、黑板键、目标组的读写位置、目标查询参数及父子实例关系。预览场景另存实际查询输入和采用的分支 |
| 转换来源 | 导出器、ACL 库、坐标转换、网格解压和候选人形求值器分别记录版本与摘要。重算依赖覆盖上述配置，旧缓存随受影响项失效 |

AnimeStudio 可烘焙已验证的最终骨骼采样，也可导出供 C++ 动态求值的原始通道。两条方案都需要保留来源数据，烘焙方案还需定义速度变化、混合及任意时刻插值，动态方案还需实现并验证人形求值。当前两条方案保留为待定选择。

### 3.3 着色器输入与渲染调度

每类着色器及其变体需要记录以下运行条件。

- 顶点属性、粒子自定义顶点流、实例数据的布局与生成方式。
- 材质属性、Shader 默认值、材质动画、脚本及逐对象覆盖合成最终参数的规则。
- 各阶段的描述符、UBO / SSBO 布局、数组容量、采样器和特殊化常量。
- Pass 的执行时机、渲染目标格式、深度与混合状态，以及深度图、场景颜色、阴影、光照和历史纹理的来源。
- 动态数据更新顺序、计算调度、资源同步和透明物体排序。
- 全局环境的默认值、实际实现范围，以及近似输入对已验证效果的影响。

`HGGPUParticleSystem` 另行记录计算程序、输入输出缓冲、调度参数、碰撞环境和绘制数据的关系。VAT、Trail / Ribbon 和特效脚本按真实样本补充状态及依赖。相关已有证据见 [GPU 粒子与碰撞](effect-ground-collision-research-20261021.md) 和 [水特效与 VAT](tangtang-water-effect-research-20261105.md)。

原始 SPIR-V 路径按以下契约展开。

1. 导出每个 SubShader、LOD、Pass、平台和阶段的程序映射。阶段关键字分别解析，导出解析结果及证据，找不到阶段时显示对应诊断。
2. 每个描述符同时记录结构与语义，包括类型、set/binding、数组长度、阶段可见性、缓冲成员、图像格式、采样器和资源提供者。提供者可以是材质、实例、相机、光照、场景深度、颜色或历史资源。反射结构与人工确认的语义映射分别版本化。
3. Vulkan 创建设备前汇总模块 capabilities、扩展和限制，检查 `maxUniformBufferRange`、存储缓冲、采样格式与工作组要求。当前两类 HG Shader 的 22 个 SPIR-V 1.3 阶段已通过 Vulkan 1.1 静态验证，应用 API 基线随完整渲染需求确定。导出同时保留 HG 包序号、`requiredRuntimeCaps` 和阶段映射，运行包选择须核验能力位与游戏规则。已见的 64 KiB 实例 UBO 纳入设备检查。
4. 每个效果登记真实 Pass 依赖图，包含渲染目标、清除、读写、深度/模板、混合、排序、颜色拷贝、计算和 barrier。已有样本逐项加入深度、透明、折射、运动、TAA、Bloom 与色调映射。顺序由对应样本与 HGRP 证据确定。
5. 每帧形成不可变绘制快照。变体、材质和渲染状态组成 pipeline key，来源及驱动标识参与缓存版本。新资源完成上传后在帧边界替换，旧 GPU 资源在对应 fence 完成后释放。
6. 属性面板显示参数来源与当前值，覆盖 shader 默认值、材质保存值、动画、组件脚本和实例输入。覆盖优先级按组件调查登记，共享材质编辑展示全部受影响实例。

本机 RTX 4070 Laptop GPU 的 `maxUniformBufferRange=65536`、`minUniformBufferOffsetAlignment=64`、subgroupSize=32，支持 compute BASIC/BALLOT。抓帧中 VFXBaseV2 的 64 KiB UBO 达到本机单次 UBO range 上限，实际 backing buffer、动态偏移、实例批次和设备准入各自校验。HG 模块的验证与已检查限制通过后，还需创建 pipeline、绑定真实资源并执行，补齐图像格式、缓冲长度、工作组内存、dispatch 与同步的证据。[设备记录](../bin/vfx-research-20261210/vulkan-device-profile.json) · [HG 静态契约](../bin/vfx-research-20261210/evidence-current/hg-vulkan-contract-report.json)

复杂效果按实际依赖建模。软粒子需要对应投影下的场景深度，扭曲需要指定时刻的场景颜色，VAT 需要数据纹理与动画帧，拖尾需要采样历史，残影需要该时刻的姿态或变形网格快照。HG GPU 粒子还需要计算状态和碰撞输入。当前证据范围及剩余工作见 5.6–5.8。

### 3.4 时间轴状态与回溯

以下为作者时间轴的语义提案。游戏导入轨道同时保存原始字段、解释依据和实测状态。

#### 3.4.1 时基和事件

| 时钟 | 约定 |
|---|---|
| 序列 | 工程使用 double 秒，固定步进使用整数 tick。源帧号和有理帧率另存，帧率待确认时保留原值与未解析状态 |
| 动作 | 动作起点、Clip 起点、速度、循环、混合和根运动共同决定局部时间。动作层和骨骼遮罩分别保存 |
| 特效 | 每个实例从创建时刻累计局部时间，再应用发射器延迟、循环和 `simulationSpeed`。shader 时间的来源按组件映射 |
| 渲染 | 历史帧号、抖动、曝光、上一姿态和运动输出使用可重建的渲染采样序列。界面刷新频率独立调度 |

当前客户端磁盘原生普通路径已确认 Timeline 帧号除以 30 得到秒，Attack05 的首条 Timeline 为 0–165 帧，对应 0–5.5 秒。该 Clip 的 ACL 则有 331 个 60 Hz 采样。导入同时保留技能有理帧率 `30/1` 与 ACL 采样率 `60/1`，速度和混合在各自局部时间求值。游戏实际调度、暂停及热修分支仍随运行观察核对。[当前原生契约](../bin/vfx-research-20261210/config-current/current-skill-native-contract.json)

- 作者轨道的区间采用左闭右开。离散事件按时间、显式顺序、稳定事件 ID 排序，起点事件在首次推进前处理一次。循环以循环序号识别事件，处理结束边界后进入下一轮起点。零长度事件执行一次。
- 游戏来源保留原配置顺序、priority、条件和结束行为。当前尚未确认的顺序以推定状态展示。命中、目标、黑板和中断等条件成为显式预览输入，并记录一次求值采用的分支。
- 技能实例持有 context、黑板、具名目标组、父实例和子实例。目标查询记录 owner、候选实体、位置与半径、地面/导航输入、结果顺序和实际选中项。每次分支求值关联动作来源、输入版本和结果，父技能停止、子技能停止与继承时间倍率按各字段和实测规则执行。
- Attack05 第五条记录在 20–23 帧内含嵌套条件、`abiPos` 目标组及四个分支中的子技能生成配置，第六条在 0–22 帧声明相机参数。预览需要可保存的目标/场景输入和相机状态，并显示尚待观察的枚举、查询和调度语义。手动指定查询结果时保存该覆盖及其作用范围。[条件树](../bin/vfx-research-20261210/config-current/fifth-timeline-probe.json) · [相机记录](../bin/vfx-research-20261210/config-current/sixth-timeline-probe.json)
- Attack05 的 20 条 Timeline 已连续解析，其中八条直接引用特效。序列保存各条配置帧区间、释放开关、来源条件和挂点枚举，并给实测创建、首次绘制、停止发射及实例回收分别留出记录。第 11–12 条声明输入缓存和后续技能，预览中断或切换时需带上采用的输入及后续技能。武器显隐及其 VFX override 作为间接依赖继续收集，语音和声音事件保留来源轨道与支持状态。[后续技能与特效记录](../bin/vfx-research-20261210/config-current/effect-timeline-probe.json) · [输入缓存](../bin/vfx-research-20261210/config-current/eleventh-timeline-probe.json) · [武器与语音](../bin/vfx-research-20261210/config-current/eighth-ninth-timeline-probe.json)
- 提议初始模拟步长为 1/60 秒，用于离线可重复计算。遇到区间内事件时在事件点分段推进，随后继续到同一 tick 边界。动作切换后先重算相关姿态，挂点创建和发射使用该时刻的结果。源游戏更新频率与子步规则由实测补齐。
- 暂停、步进、播放和拖动共用求值器。播放倍速改变序列推进量，Clip 与粒子局部速度仍按各自参数求值。率随距离发射使用连续挂点运动轨迹。
- 自动种子在创建实例时生成并保存。每个发射器保存实际 RNG 状态与出生序号。调度和并行分块使用稳定遍历及合并顺序，游戏 RNG 算法通过样本进一步确认。

#### 3.4.2 检查点与修改

检查点建立在固定 tick 边界，保存已处理该边界事件后的状态。定位目标时从最近有效检查点恢复，沿固定边界和事件点重演。目标处剩余的不足一个 tick 的区间在工作副本求值，后续定位继续使用规范边界状态。这样可在不同拖动路径下复用同一组检查点。

完整状态覆盖实例代际、时间与循环序号、事件游标和条件输入、动画层与混合、根运动、挂点前后变换、全部存活粒子、RNG、出生计数与发射余量、子发射事件队列、拖尾点与 UV 累计、脚本状态、残影姿态快照，以及 HG GPU 粒子的缓冲、计数器和间接参数。相机、碰撞场和外部目标按对应版本引用。GPU 状态可通过显式复制保存，完整复制成本需要测量。

检查点间隔建议从 0.5 秒开始测量，按重演成本和内存预算调整。未具备完整状态序列化的组件从可验证的起点重演。长时间线的后台重建支持取消，视口标注当前显示的已完成时间。

| 修改 | 失效和重算提案 |
|---|---|
| 材质标量、颜色、纹理 | 按反向依赖更新材质或 GPU 资源，并重建相关渲染历史。参与模拟、顶点变形或脚本求值时同步失效对应模拟状态 |
| 寿命、发射、随机、Shape、模块开关 | 从最早受影响的实例起点重演。编辑模式下保守使用起点，后续依据依赖证明缩小范围 |
| 动作、挂点、速度、根运动、条件或事件 | 从最早受影响事件前的有效状态重演，连带依赖该轨迹的子发射、拖尾和残影 |
| 相机、深度、地形或风场 | 更新受其影响的碰撞和计算状态，并重建相应渲染历史 |
| 增删节点、资源重导出、适配器版本变化 | 失效相关对象图和所有派生状态，按来源摘要重新解析 |

TAA、运动向量和曝光历史与模拟检查点分别保存其依赖。用于画面对照的定位使用固定渲染采样序列及明确预热起点。交互拖动可先显示当前时刻的即时画面，历史准备完成状态在视口可查。验收分别测模拟一致性、历史画面一致性和响应延迟。

HG 枫叶计算程序含原子分配，同一输入下的粒子槽位顺序和绘制顺序需要重复执行验证。检查点保存粒子状态、有效槽位/空闲列表、计数器、间接参数及其关联，验收同时比较按稳定出生身份对应的粒子属性和实际输出顺序。若原程序重复执行出现分配差异，支持记录注明可重复范围，再评估状态回放或经验证的调度调整。[HG 指令与限制核验](../bin/vfx-research-20261210/evidence-current/hg-vulkan-contract-report.json)

#### 3.4.3 层级操作

| 操作 | 行为 |
|---|---|
| 眼睛与独显 | 保存为当前视口的绘制筛选。父子变换、动画、粒子、事件和依赖继续求值，恢复显示得到相同时刻的状态 |
| 暂停某实例 | 保存为显式预览控制。冻结其局部时钟和模拟，工程记录该覆盖，便于重演 |
| 停止发射 | 调用实例的停止发射语义，现有粒子按寿命退场。停止并清空提供独立操作 |
| 修改原生 enabled 或 active | 写入对应资源编辑，按原生启停与生命周期语义求值，触发受影响检查点失效 |
| 删除或移除发射器 | 形成可撤销的文档命令，并经现有 emitter 构建约束验证 |

独显同时显示深度、碰撞和场景颜色等依赖环境的状态。需要隔离环境时使用独立的预览环境开关，随工程保存。

### 3.5 编辑操作与 EFF 发布

| 编辑操作 | 发布约定与边界（2026-12-13 确认） |
|---|---|
| 修改已有 Prefab | 通过现有 `.effedit.json` 重建原生资源。使用 `ReplaceEffect` 时明确目标逻辑 Prefab 的全部调用都会受到影响 |
| 装配和骨骼挂载 | 通过 `AttachEffect` 对应目标 Mesh、Part 或作者 Empty，核对挂点、空间、显隐和生命周期 |
| 新建特效 | 覆盖对象图初始化、材质绑定、游戏逻辑依赖、原生构建、保存重开与真实游戏可见性 |
| 动作触发与替换时机 | **运行期动作检测与触发控制全部由 EFF 负责**（利用既有或后续扩展的动作/状态检测钩子）。查看器只读取 `SkillData` / 动作数据做时间轴逻辑对齐与预览，不写回或篡改原生 `SkillData` 文件 |
| 角色动画 | **只读预览，不编辑、不重导游戏原生 `AnimationClip`**；同时支持加载 EFF 自己导出的 `.effanim`（`EFF_ANIMATION_ACL/1`）动作包，与特效同轴预览 |

构建与资源装配沿用现有 AnimeStudio / EFF 链路。具体规则见 [特效资源装配](effect-resource-architecture-audit-20261115.md) 和 [新建特效与往返](effect-roundtrip-architecture-review-20261107.md)。

截至本次源码审计，现有构建能力如下。

| 操作 | 现有能力和发布边界 |
|---|---|
| 编辑来源对象 | `EFF_EFFECT_EDIT` v1 支持已解析的 class 4、198、199、114、21。检查来源 SHA、字段类型、曲线、PPtr 和 managed registry 等约束，所有权及通用拓扑受专门校验 |
| 增删发射器 | 已有模板、所有权和身份约束下的 emitter 新增、移除及选择能力。编辑器命令生成对应的已有 edit 字段 |
| 作者资源与游戏引用 | 已有作者资源、作者 Mesh、游戏资源引用与依赖租约路径。部分游戏引用通过逻辑重定位完成，资源需要时携带真实所属 Prefab |
| LOD | 已有来源 LOD 与 all-LOD 策略。编辑器展示实际发布覆盖范围 |
| 原生重建 | 当前构建器处理完整小端 v22 来源，重建后逐对象、逐 Bundle 成员重新读取并校验内容，输出 `build.json` |
| 常驻挂载与原效果替换 | 复用 `AttachEffect`、`ReplaceEffect` 及既有 Format 3 装配。实际 owner、挂点、热重载和卸载继续沿资源生命周期契约验收 |
| 按动作触发新特效 / 改时机 | **不改写游戏原生配置**，由 EFF 侧在游戏内检测角色动作/状态并调度触发（缺口能力后续在 EFF 补齐）；查看器仅记录时间轴对齐预览 |

来源包中的 `capabilities` 是来源导出阶段的记录，界面结合当前构建器与适配器版本计算操作能力。界面逐条展示发布差异和受影响范围，构建成功、安装成功、实机画面通过各有独立状态。现有回执已含 `offlineVerified`、`installed`、`gameVerified`。[构建器](../tools/AnimeStudio/AnimeStudio.GUI/EiemEffectBuildCommand.cs) · [Emitter 编辑](../tools/AnimeStudio/AnimeStudio.GUI/EiemEffectEmitterEdits.cs) · [游戏引用](../tools/AnimeStudio/AnimeStudio.GUI/EiemEffectGameReferences.cs)

### 3.6 工程、编辑命令与界面（对标成熟引擎特效工作台）

提议工程入口为版本化 `project.json`，保存资源包相对路径与摘要、角色和武器实例、只读动作绑定（游戏采样动画或 EFF `.effanim`）、作者预览条件、环境预设、种子与编辑器状态。来源包和 `.effedit.json` 仍使用已有格式。保存由临时文件替换完成，撤销命令记录对象身份、字段路径、旧值、新值和依赖变化。

共享资源字段编辑作用于资源本身，实例参数覆盖作用于指定实例。需要局部派生时提供复制为作者资源的命令，并显示新增依赖和发布支持。源文件更新时核对摘要，按原生身份和字段差异尝试重放编辑，冲突保留给用户审阅。

#### 3.6.1 界面工作区与交互规范（参考 Unity Shuriken + Unreal Niagara / Sequencer）

放弃类似 Blender Properties 窄栏嵌套的交互，直接采用成熟游戏引擎特效编辑器的经典五区停靠布局（ImGui Docking + ImPlot + ImGuizmo）：

1. **左上：层级大纲（Hierarchy / Layer Outliner）**
   - 按原 `GameObject` 父子树展示节点（以 `cab:pathId` 区分重名节点），支持关键词过滤和只看 Emitter 切换。
   - **每行右侧常驻三枚独立开关**：**👁 视口显隐**（仅屏蔽绘制、不中断模拟与时序）、**S 独显 Solo**、**☑ 原生激活 `m_IsActive`**（用醒目色彩区分，表明会写入导出文件）。
   - 行内显示渲染模式徽标（Billboard / Mesh / Trail / HG GPU）与当前存活粒子数。
2. **左下：资产抽屉（Asset & Preset Browser）**
   - 浏览已导出的 `.efffx` 来源、角色/武器模型、只读动作片段（游戏采样或 EFF `.effanim`）、纹理缩略图与材质资产；支持按角色/动作快速过滤并触发 AnimeStudio 按需导出。
3. **中上：3D Vulkan 视口（Viewport）**
   - 顶部工具条：播放/暂停、单帧步进（30/60fps）、时间码（`秒 + 30fps 技能帧` 双显）、倍速（`0.1x–2.0x`）、固定/随机种子切换。
   - 环境预设下拉：纯黑棚 / 灰棚 / 白昼地面 / 战斗逆光（避免加法混合与微弱透明在单一背景色下失真）。
   - 调试可视化：Shape 发射范围线框、`bboxMin/Max` 包围盒、Overdraw 热力图、Depth/Alpha 通道直视、3D Transform / Shape Gizmo。
   - 右上角：**EFF 一键构建与热重载状态胶囊**（无改动 / 已改 N 项 / 构建中 / 已部署待游戏 F10），直接点击触发 `--build-eff-effects` 与包部署。
4. **中下：多轨道时间轴与曲线工作区（Sequencer + Curve/Gradient 面板）**
   - **Timeline 切页（参考 Unreal Sequencer）**：
     - 顶轨：角色只读动作轨（`PlayAnimation`、武器显隐、挂点切换、`SkillData` 触发区间与事件标记点）与条件模拟勾选条（命中/距离/主控状态，用于预览不同分支）。
     - 控制轨：`EffectSetting` 整体延迟（`delay`）、周期（`duration`）、淡出与 `lodSetting` 激活区间。
     - 发射器轨：每个节点的甘特条，直观画出 `startDelay` 虚线、循环节拍线、`m_Bursts` 爆发菱形标记、SubEmitter 触发连线与内部 `EffectAnimation` 区间；可直接拖拽修改 `startDelay` / `lengthInSec` / Burst 时刻。
   - **Curve & Gradient 切页（参考 Unity Curve Editor）**：
     - 点击任意参数旁的缩略曲线/渐变条即可在此全宽展开，支持多条曲线同屏叠加对比（如同时看 `Size` 与 `Color.Alpha`）、X 轴在 `0..1 寿命` 与 `真实秒` 间切换、Y 轴显示乘以 `scalar`/角度转换后的实数、拖拽切线手柄、以及常用曲线预设；渐变条直接支持拖动 RGB 色标和 Alpha 标，无需手动换算 `0–65535`。
5. **右侧：堆叠式模块检查器（Module Stack Inspector，参考 Unity Shuriken + Unreal Niagara Details）**
   - **选中节点即单栏到底，禁止跳转到外部空对象**：顶部为节点基础（Transform + 挂载骨骼/挂点 + 原生 `m_IsActive`）→ `ParticleSystem` 系统字段 → **可勾选启停/可折叠的模块栈**（`Initial`、`Emission`、`Shape`、`Velocity`、`Color`、`Size`、`Rotation`、`UV`、`CustomData`、`SubModule`、`Trail` 等），保留 Unity 原生“单行常量/双常量+右侧模式下拉切曲线/双曲线”的紧凑控件。
   - **Renderer 折叠块**：解码 `m_VertexStreams` 二进制字节为可读的顶点流勾选列表（如 `Position / Normal / Color / UV / UV2 / Custom1.xy`）。
   - **Material 内嵌面板**：由 `Shader.m_PropInfo` 自动驱动属性顺序、Range 滑条、`[HDR]` 颜色与强度滑条、**浮点开关（如 `_UseDissolve`）自动联动 `m_ValidKeywords`**、贴图槽缩略图及 RGBA 单通道预览。
   - **脚本与字段置信度标签**：所有字段按 **`[已验证]`** / **`[近似]`** / **`[只读原值]`** 显式标注；检查器顶部提供搜索框、**`Modified Only`（仅看已改项）**过滤开关与一键还原原版。
   - **安全告警**：当 `VFXAutoEmissiveRate` 覆盖 `rateOverTime`、或 `maxNumParticles` 截断存活粒子、或 `scalar == 0` 时直接在对应模块头高亮提示。

### 3.7 角色、动画与挂点（2026-12-13 定稿：只读消费 + 统一采样）

**边界确认**：当前没有修改游戏原生 `AnimationClip` 的需求，EFF 自身已有作者动画导出（`.effanim` / `EFF_ANIMATION_ACL/1`）与播放管线。因此查看器内的角色与武器动画定位为**只读骨骼姿态驱动与挂点基准**，不构建原生 `AnimationClip` 编辑器。

角色与动作数据由两类只读输入统一提供给 C++ 端：

1. **游戏原生动作（AnimeStudio 离线采样导出）**：AnimeStudio 端在导出角色/技能包时，完成 ACL 解码、binding/常量展开、直接 Transform 通道与人形肌肉到骨骼的合成（按 5.5 节实测确认两者互不重叠，必须合并输出），输出统一的 60Hz 骨骼局部 TRS 采样轨 + rootMotion 轨 + 骨架/TOS/bindpose/Renderer 骨骼槽数据。C++ 查看器无需内嵌复杂的 Unity Humanoid 重定向/肌肉求解器，也不引入额外 AGPL 人形逻辑。
2. **EFF 作者动作（直读 `.effanim` / `EFF_ANIMATION_ACL/1`）**：查看器支持直接加载 EFF 导出的 `.effanim` 动画样本（沿用仓库既有的 [eiem_animation_acl.h](../src/eiem_animation_acl.h) 格式），用于预览作者自制动作与特效挂点的配合。

C++ 运行时只需一条精简的骨架求值链：**统一 TRS 采样与帧间插值 →（可选）根运动应用（支持原地查看 / 沿源轨迹移动切换）→ 层级全局矩阵 → 挂点变换（`MountPoint.VBHit=52`、`MountPoint.WepR=63` 及自定义骨骼）→ 蒙皮与特效发射空间输入**。特效内部自带的 `EffectAnimation`（`start/loop/endAnimationClip`，仅涉及局部 Transform 与材质 float 曲线）仍保留在 `.efffx` 内只读求值并作为时间轴轨道展示。角色 shader 的还原范围见 D6。

### 3.8 导出、后台任务与运行调度

现有 AnimeStudio 命令可作为独立进程入口。

```text
--export-eff-effects <game-or-vfs-root> <workspace> <logical-prefab> <output-root>
--build-eff-effects <efffx-directory> <edits.json> <output-directory>
```

当前导出提供文本输出及 `effect-export-status.txt`。拟补充版本化结构化进度，事件带请求 ID、阶段、完成量、诊断对象和结果路径。取消通过协作取消令牌或取消请求文件传递，生成阶段在边界检查，提交阶段完成或回滚后再返回结果。源检索、批量请求、角色与动作导出通过扩展 AnimeStudio 入口提供。

`EiemPackagePublication` 已有源包命名 mutex、staging、备份、回滚和生成文件回执，也支持文件级替换。查看器读取时持同一锁，将清单、对象和本次需要的载荷复制到按摘要命名的本地代际，再释放锁。确认完整性后可映射该代际，避免后台导出替换正在读的文件。缓存清理需等待 CPU 引用与 GPU fence 结束。[包发布](../tools/AnimeStudio/AnimeStudio.GUI/EiemPackagePublication.cs) · [导出入口](../tools/AnimeStudio/AnimeStudio.GUI/EndfieldEffectSourceCommand.cs)

线程调度提议采用一个拥有文档与命令的 UI 线程、后台 I/O/解码任务、固定步进求值任务和一个拥有 Vulkan 队列提交的渲染线程。首阶段允许 UI 与渲染同线程以测量简化实现。任务输出携带工程修订号及资源代际，提交时仅接收当前请求匹配的结果，上传和帧边界替换另行同步。连续拖动合并旧请求，保存和构建消费固定修订的快照。

缓存按源摘要、导出器、适配器、转换选项和运行时版本寻址。SPIR-V、反射、纹理、动画和预览状态各有依赖键，编辑只重建受影响项。内存预算覆盖来源副本、CPU 数组、GPU 常驻资源、检查点和历史帧，达到预算后按引用及重建成本淘汰。

## 4. 待定决策

当前主方案采用 C++ 查看器和 AnimeStudio 导出数据。着色器策略（D1）与图形 API（D2）共同约束渲染接口，数据接入方式（D5）决定导出覆盖范围与加载成本。

### D1 着色器策略

原始 SPIR-V 的运行输入由离线资源和查看器的运行状态共同提供。

- 材质常量结合 Material 属性、Shader 默认值、材质动画和脚本覆盖生成，并按反射布局写入。
- 每个物体的常量（矩阵等）由查看器的场景提供。
- 每帧的全局参数（相机、时间、曝光、光照等）由查看器自己计算。
- 抓帧用于理解布局、输入语义、Pass 调度及验证运行结果。

| 方案 | 做法 | 优点 | 缺点 |
|---|---|---|---|
| S1 原始 SPIR-V 直跑 | 解包着色器，还原绑定、输入与 Pass 调度，结合材质和运行状态填充参数 | 复用游戏着色器逻辑，已覆盖的数据与行为约定可复用于后续效果 | 必须正确实现变体、顶点流、实例数据和环境依赖，新行为需要扩展支持 |
| S2 反编译后重写 | 对照解包的着色器字段（属性、关键字、Pass、渲染状态）和反编译代码，手写等价着色器 | 可读、可调试，能理解每个参数的作用；不依赖特定图形 API | 每个着色器都要人工处理；有偏差风险，而且偏差很难发现；游戏更新后要跟着改 |
| S3 混合 | S2 产出可读的参考版本，用来理解着色器、给属性面板写说明、做后备；S1 作为对照基准，逐个着色器做像素差异对比 | 两种方式互相校验 | 前期工作量最大 |

> [!IMPORTANT]
> **反编译参与行为调查**，结合资源字段、反射和运行采样理解全局参数、关键字及属性含义。当前主路径执行原始 SPIR-V。

### D2 图形 API

| 方案 | 适用场景 | 说明 |
|---|---|---|
| 直接用 Vulkan | 选 S1 或 S3 | 和游戏同一 API，可直接消费适用的 SPIR-V 并逐绘制对照。设备创建、资源分配、描述符、pipeline、同步、交换链与驱动差异都需要实现和持续维护 |
| SDL3 GPU 层 | 选 S1 或 S3，想少写初始化代码 | 接受 SPIR-V，但对绑定编号有固定约定，需要改写 SPIR-V 里的绑定编号（只改编号，不改逻辑） |
| D3D11 + SPIRV-Cross | 只选 S2 | 调试方便；如果要跑原始着色器，就多了一层翻译 |
| Veldrid、wgpu 等抽象层 | 只选 S2 | wgpu 通过 naga 转译 SPIR-V，可能拒绝 Unity 生成的代码；Veldrid 基本停止维护 |

### D3 语言和运行时

**主方案采用 C++**。用户基于性能和底层控制需求作出选择，AnimeStudio 提供所需导出数据。性能收益通过实际粒子模拟、动画求值、资源上传、CPU / GPU 帧时间和回溯延迟测量。

| 方案 | 优点 | 缺点 |
|---|---|---|
| C# / .NET 9 | 直接复用 AnimeStudio（VFS、资源包、TypeTree、Mesh/贴图/动画解码、特效 JSON）；开发快 | 粒子模拟要注意 GC 和 SIMD；Vulkan 和 ImGui 都走绑定库 |
| C++（主方案） | 显式控制内存布局、分配和任务调度，便于 SIMD 与并行计算。直接使用原生 Vulkan / ImGui 接口，可复用合适的 EFF C++ 逻辑 | 需要实现导出包读取、资源调度和完整预览运行时，数据覆盖依赖 AnimeStudio 导出接口 |
| C++ 内核 + C# 外壳 | 模拟和渲染用 C++，资源和界面用 C# | 两种语言之间的接口复杂，调试成本高 |

**D5 采用导出文件接入**。资源检索和按需导出可通过调用 AnimeStudio 命令完成，接口能力列入 R6。运行时的数据布局、线程模型与 CPU / GPU 分工依据样本确定。

### D4 界面库与构建框架（2026-12-13 定稿）

- **主选：Dear ImGui（Docking 分支） + ImPlot + ImGuizmo，C++20 + CMake + Ninja/MSVC + GLFW/Win32 + Vulkan**。
- UI 交互范式直接对标成熟游戏引擎特效工具（Unity Shuriken 模块栈/曲线渐变编辑器 + Unreal Niagara 五区停靠与 Sequencer 时间轴），详细布局见 3.6.1。

仓库现有 `deps/imgui` 为 `1.92.9 WIP`，头文件缺少 docking API，构建脚本使用 Win32/DX11 backend。新查看器工程应**独立建于 `tools/EffectViewer/`**，通过 CMake 固定拉取匹配的 ImGui Docking 提交、ImPlot、ImGuizmo、GLFW 3.4 与 `nlohmann_json`，并与 `deps/imgui` 隔离，不破坏主 DLL 的 Win32/DX11 面板。[现有 ImGui](../deps/imgui/imgui.h) · [现有 UI 构建](../tools/build_imgui.cmd)

本机已核验 VS Community 2022 `17.14.30`（`E:/VisualStudio`）、CMake `3.31.6-msvc6`、Ninja `1.12.1` 与 `D:/DevEnv/Vulkan` SDK `1.4.350`；同时可抽取复用同机已有渲染工程 `E:/vscode/Vulkan_endfield` 中经过抓帧校验的 Vulkan 上下文、DynamicBufferArena、Reverse-Z 深度预通道、ShadowAtlas、ToneMapPass 与部分 Set 0 全局契约。

依赖优先复用 ACL/RTM（仅用于读取 EFF `.effanim` 与必要曲线）及既有可独立使用的数学/格式逻辑。SMOL-V、LZ4/Zstandard、SPIR-V 反射与人形动作采样由 AnimeStudio 正式导出适配消费，C++ 热路径直接读取准备好的数据。每项第三方依赖记录版本、许可证和使用范围。

### D5 数据接入

**采用读取 AnimeStudio 导出文件的方式**，具体数据覆盖见 3.2。现有导出资源可直接打开，新资源可经 AnimeStudio 预先导出或由查看器请求导出。清单、依赖解析、版本兼容和增量缓存约定列入 R6。

进程内直接调用与独立资源服务保留为先前讨论记录，后续按实际检索体验和导出成本评估。

### D6 角色着色器范围（2026-12-13 定稿：分阶段）

- **第 1 阶段（P0–P1）**：角色与武器使用轻量化可辨识着色器（基础漫反射/法线贴图 + 深度正确写入），重点确保骨骼姿态、武器挂点、角色与特效之间的空间遮挡与软粒子深度裁切准确。
- **第 2 阶段（P2）**：参考 `E:/vscode/Vulkan_endfield` 已还原的 `luoxi` G-Buffer / LateOpaque / Outline / DeferredComposition / ToneMap 管线，按需接入角色原始 SPIR-V 材质。[社区资料与已有研究](endfield-effect-editor-design.md)

## 5. 定案前调研与已有抓帧证据

| 编号 | 调研内容 | 影响哪个决策 |
|---|---|---|
| R1 | 资源包里 Shader 对象的 Vulkan 子程序格式：是不是直接的 SPIR-V、有没有压缩、绑定信息存在哪；特效着色器去重后有多少种、变体数量多少 | D1、D2 |
| R2 | 核对游戏序列化版本，对照官方粒子字段，调查随机数、发射时序、模块执行、缩放、子发射器、拖尾和碰撞行为。独立调查 HG GPU 粒子的计算与渲染约定 | E 的范围与还原工作量 |
| R3 | 提前追踪一个真实技能的“技能 → 动作 → 特效”触发链，查明格式、条件、顺序、挂点、停止和回收规则，并调查编辑后的发布方式 | 时间轴模型、K 与发布能力 |
| R4 | 角色动画是普通骨骼还是人形骨骼，以及 Avatar 数据是否可用 | J 的难度 |
| R5 | 统计各类特效 Prefab 的组件、脚本、材质、顶点流及环境依赖，并以 Prefab 为单位建立行为覆盖表，记录目录与游戏版本覆盖范围 | E、F、G 的优先级与样本选择 |
| R6 | 审计并扩展 AnimeStudio 导出接口，用代表性完整资源测量导出大小与耗时、C++ 冷热加载、缓存命中、内存和按需导出体验 | D5 的接口、数据布局与性能预算 |

## 5.1 R1 结果（2026-12-10，样本：`HGRP/Effect/VFXBaseV2`）

> [!IMPORTANT]
> 已完成该样本的 SPIR-V 提取，3,012 个阶段全部解出，抽检八个通过验证，两个实机拖尾绘制的阶段程序逐字节匹配。运行所需的输入语义与完整 Pass 调度继续逐样本核对。

| 项 | 结果 |
|---|---|
| 平台 | 同一个 Shader 同时带 D3D11 和 Vulkan 两套程序 |
| 压缩 | `m_CompressionType=3`，实际是 LZ4，可正常解压；程序存放在 `subShaderBlobs` 里（按 LOD 分块） |
| 变体规模 | VFXBaseV2 的 LOD600 Vulkan 块：2902 个条目 = 1506 个 SPIR-V 程序 + 1396 个反射参数块；36 个关键字 |
| 解码 | SMOL-V **v1** 编码。AnimeStudio 自带的 C# 解码器只支持旧版，全部失败；改用官方 smol-v 源码后 **3012/3012 个着色器阶段全部解出**，抽检 8 个全部通过 `spirv-val` |
| 绑定 | 已检查的 VFXBaseV2 程序带 set/binding。样本中 set 0 为全局 UBO、阴影图、光照 SSBO、采样器，set 1 为 `UnityPerMaterial` UBO、`_MainTex` 等，set 2 为 `UnityPerDraw`。其他程序按各自反射与绘制记录核对 |
| 名字 | SPIR-V 里的名字被去掉了；反射参数块里有完整的 cbuffer、成员、贴图、采样器和描述符集名字，要解析它来建立“名字 ↔ 绑定 ↔ 偏移”的对应 |
| 变体选择 | TypeTree 里有 `m_PlayerSubPrograms`（关键字索引 + blob 索引）和 `m_ParameterBlobIndices`；每个程序条目也自带关键字名 |
| 工具链状态 | AnimeStudio 硬编码的 Shader 解析已经跟不上当前游戏版本，解析时报错；按 TypeTree 通用读取可以，但 18 MB 的 Shader 要 40 秒，产品里需要专门的解析器 |

**对设计的影响**

- 已检查的 VFXBaseV2 片元程序会读阴影图、光照缓冲、云阴影等全局资源。查看器的环境模块记录对应输入的生成方式、默认值和画面影响，逐程序验证。
- 已核对样本的材质参数写入 set 1 的 `UnityPerMaterial`，偏移来自反射参数块，最终数值结合材质、默认值和运行时覆盖生成。
- 需要的组件：LZ4、smol-v v1 解码器、Shader TypeTree 解析、反射参数块解析。
- 已核对的 `VFXBaseV2` 拖尾绘制保留资源包中的绑定，见 5.2。后续样本继续记录各自的绑定与输入约定。

## 5.2 抓帧对照（2026-12-10）

用 RenderDoc 1.45 回放 EFF 之前留下的两份 Vulkan 抓帧：`mesh-cloth-draw/36944-1-ui/native_frame3449.rdc`（110 个绘制）和 `shape-draw/13888-20075828/active_frame63041.rdc`（113 个绘制）。把每个绘制传给 `vkCreateShaderModule` 的 SPIR-V 做 SHA-256，和资源包解出的 3012 个模块比对。

| 项 | 结果 |
|---|---|
| 命中 | 两份抓帧里各有 1 个 VFXBaseV2 的绘制（拖尾）。顶点和片元着色器**逐字节一致** |
| 结论 | 已核对的两处 `VFXBaseV2` 拖尾绘制使用资源包中的原始 SPIR-V 和绑定编号，支持直接提交给 Vulkan 的路线 |
| 变体 | 顶点着色器来自关键字更少的程序（`HG_ENABLE_MV SRP_INSTANCING_ON`），片元着色器来自 `... _USE_TRAIL`，说明不同变体会共用顶点阶段；变体查找要按阶段分别进行 |
| 运行时绑定 | set 1 binding 0 是 464 字节的材质 UBO，和资源包反射一致；set 2 binding 0 是 64 KB，因为开了 `SRP_INSTANCING_ON`，按实例存数据 |
| 材质 UBO | 已导出这次绘制的 464 字节原始数据，后面可以拿来校验“材质属性 → 偏移”的解析结果 |

第三份 2.7 GB 的大世界抓帧回放时被服务重启打断，尚待完成。当前一致性结论覆盖前两份抓帧中的上述绘制。

## 5.3 材质反射校验与 R5/R6 调研结果（2026-12-10）

### 材质参数反射校验（`UnityPerMaterial`）

解析了 `VFXBaseV2` 的二进制参数块（版本标记 `202506210`，`0x0C11FFE2`），与 `native_frame3449.rdc` 抓帧导出的 464 字节 `UnityPerMaterial` 逐字段核对。

- 偏移与成员完全吻合，例如 `+180 _NearCameraFadeDistanceStart = 0.001`、`+184 _NearCameraFadeDistanceEnd = 10`、`+188 _NearCameraFadeDistanceStart2 = 120`、`+192 _NearCameraFadeDistanceEnd2 = 100`、`+268 _WeightTexIntensity = 1`、`+272 _DissolveEdgeSharp = 1`、`+448 _InkWashDistortNoiseTex_ST = [1, 1, 0, 0]`。
- 此样本的离线 Shader 反射给出了材质 UBO 成员布局，可用于材质属性打包。最终成员值继续合成 shader 默认值、材质保存值及运行时覆盖，抓帧用于对照。

### R5 特效目录资产索引统计（来自 `endfield_assets.eidx`）

扫描全量索引（4,501,264 条资产记录、272,450 条 CAB 记录），获得 `assets/beyond/dynamicassets/gameplay/effects/` 目录下的下表计数。目录外资源、Prefab 可达依赖、游戏版本指纹和运行时行为继续核对。

| 项 | 数量 | 说明 |
|---|---:|---|
| 特效 Prefab | 11,742 | 覆盖 149,602 条资产记录 |
| `GameObject` | 100,102 | — |
| `MonoBehaviour` | 26,014 | 游戏自定义脚本（`EffectSetting`、`EffectAnimation`、`VFXAutoEmissiveRate` 等）需要继续按脚本类型和 Prefab 归属统计。已确认 `HGGPUParticleSystem` 使用独立 classID，计数覆盖需另按其类型统计，见 5.8 |
| `Material` | 14,044 | — |
| `Animator` / `AnimationClip` | 4,011 / 2,751 | 对象计数需要进一步映射到去重 Prefab，确定实际覆盖率。非粒子动画（F 模块）提前到 P0–P1 |
| `Mesh` / `Texture2D` | 1,558 / 1,121 | — |
| Shader（全游戏去重 / 特效相关） | 239 / 98 条记录 | 主要特效着色器包括 `vfxbasev2`、`vfxadvance`、`vfxditheralpha`、`vfxsmoke_vat`、`vfxsmoke_sixway`、`vfxrefract`、`vfxradialblur`、`vfxinkwashmask`、`vfxbasebatched`、`vfxcharactergrowing` 等 |

### R6：AnimeStudio 数据层性能基准

| 测试项 | 耗时 | 内存增量 | 结论 |
|---|---:|---:|---|
| 顺序扫描完整 `endfield_assets.eidx`（890.55 MB，450 万条记录） | 1,656 ms | 托管 6.95 MB / 私有 26 MB | 此样本的顺序索引扫描约 1.7 秒，可作为轻量路径和容器索引的性能依据 |
| `AssetsManager.LoadFiles` 加载单个特效（18 个 `.bytes` 依赖包，1,158 个对象） | 296 ms | 私有 63 MB | 此样本的资源加载约 0.3 秒，专门的 Shader 解析、导出和预览准备仍需单独测量 |

以上测量保留为 AnimeStudio 资源侧的性能依据。采用 C++ 与导出文件接入后，R6 继续测完整资源导出、C++ 解析与上传、缓存和多资源装配。现有结果覆盖索引扫描及单个特效加载，完整预览链路的预算需继续测量。

## 5.4 后续调研与验收样本

| 样本 | 需要查明并对照的内容 |
|---|---|
| 普通多发射器效果 | 曲线、随机种子、出生数量、位置与速度、材质参数、顶点流、变体和渲染状态 |
| 子发射器与拖尾 | 事件顺序、局部和世界空间、挂点移动、拖尾历史、跳转重放和停止策略 |
| VAT 与材质动画 | 浮点纹理、UV 查找、动画绑定、材质帧号、子网格和多材质槽 |
| HG GPU 粒子与碰撞 | 计算程序、状态缓冲、调度、深度与地形输入、恢复状态及绘制数据 |
| 一个完整人物技能 | 角色和武器动画、特效触发证据、挂点与生命周期、工程保存重开、修改后 EFF 发布与游戏回验 |

每个样本记录资源与游戏版本、导出完整性、模拟数值、绘制输入、Pass 输出、最终画面及发布结果。画面对照统一相机、时间、环境与历史状态。性能记录冷启动、首次打开、重复打开、编辑响应、正反向定位、CPU / GPU 帧时间和峰值内存，初始预算提案见第 8 节。

## 5.5 R4 动画压缩与 C++ 解码

样本为 `A_actor_zhuangfy_battle_attack_05`，来源 CAB `CAB-45666d19b4171fac94f03d0e0687eab2`、PathID `7981508734630762120`，原生对象大小 525,364 字节。仓库官方 ACL 2.1.0 与 RTM 的 C++ 探针已解出全部采样。

| 缓冲 | ACL 声明字节 | 轨道 | 采样 | 频率 | 容器额外填充 |
|---|---:|---:|---:|---:|---:|
| transforms | 400,237 | 410 qvvf | 331 | 60 Hz | 3 字节 |
| scalars | 51,628 | 151 float | 331 | 60 Hz | 4 字节 |
| rootMotion | 12,915 | 28 float | 331 | 60 Hz | 13 字节 |

三段 ACL 官方 hash 校验全部通过，输出值全部有限，四元数长度最大误差约 `1.19e-7`。容器额外字节已核对为零。探针比较了全部帧与研究用 Ruri C# 解码结果，transform 分量最大差 `6.56e-6`，rotation 分量 `9.98e-7`，scalar `2.56e-6`，rootMotion `2.46e-7`，scale 差值为零。C++ 使用 nearest rounding，C# 使用 `frame/60` 时间采样，任意时刻插值需要另行对照。[C++ 回执](../bin/vfx-research-20261210/evidence-current/acl-native-report.json) · [全帧比较](../bin/vfx-research-20261210/evidence-current/acl-native-comparison.json)

该 Clip 有 973 个 generic bindings，445 个 constant indices 消耗 1,326 个常量值。`OutputTrackCount=410`、`RootTrackCount=28`、`FloatCurveCount=151`，root TRS 索引均为 `65535`，TransformSubTrackMasks 长 160，constant masks 与 default indices 为空。四个 AnimationEvent 涉及脚步和衣物音效。

### 通道、路径与骨骼映射

| 检查 | 当前样本结果 |
|---|---|
| Avatar 路径 | 516 个 TOS 项全部匹配 UTF-8 路径 CRC32，410 个直接 Transform 路径全部解析到骨架 |
| TRS masks | 按 binding 路径首次出现顺序，position、rotation、scale 各占 52 字节，位序 MSB-first，末尾四字节为零。全部 mask 与绑定分量对应 |
| 首末帧 | 展开全部 3,027 个值，与 `m_Start` / `m_Stop` 比较，最大绝对误差约 `4.63e-8` |
| 常量 | 445 个 binding 消耗全部 1,326 个值，所有 331 帧的最大绝对差为 `2.950363153786384e-8` |
| rootMotion | 全部 331×28 个值等于 scalars 的前 28 条通道。Motion/Root/脚部候选属性的运行提取和 IK 语义继续核对 |
| 人形 | Avatar 有 24 个 human skeleton 节点、22 个映射骨骼，与直接 Transform 动画路径的交集为零。需要合成人形和直接动画的结果 |

上述检查完成数据展开和静态绑定核验。[绑定回执](../bin/vfx-research-20261210/character-current/avatar-binding-report.json)

### Prefab、蒙皮与事件数据

角色 Prefab `CAB-c4d0f9d259ab66b59d80ce49014e8f12` 有 565 个 GameObject/Transform、52 个 SkinnedMeshRenderer、56 个 MonoBehaviour 和一个 Animator。49 个 Mesh 的 1,803 个骨骼槽均解析成功并匹配 bindpose 数量，52 个 Renderer 的全部 1,820 个骨骼槽与对应 Mesh hash 顺序一致，skinning root 均为 `Root`。法线与切线的 `dimension=0x31` 已由 `Mesh.DecompressEndfieldFrame` 处理，正式导出需保留解压记录。[蒙皮回执](../bin/vfx-research-20261210/character-current/skin-binding-report.json) · [Mesh 解压](../tools/AnimeStudio/AnimeStudio/Classes/Mesh.cs)

Animator 序列化的 `ApplyRootMotion=false`、`Controller=null`。运行绑定、技能位移和武器跟随继续取证。将 516 个 Prefab 局部矩阵与 Avatar 姿态比较，default pose 有 116 项、skeleton pose 有 194 项的差值超过 `1e-5`。求值器需要明确各层缺省姿态的来源，并用游戏姿态与蒙皮顶点校验。[姿态比较](../bin/vfx-research-20261210/character-current/skin-binding-report.json)

根节点 MonoBehaviour `1627370348758795546` 的普通 reader 消耗 336/448 字节。`TypeTreeDocument` 配合文件 `m_RefTypes` 可完整读取并逐字节重编码全部 448 字节，当前样本的部分读取对象均已闭合。managed references 包含 `WeaponVisibleHandler`、`CharPerformHandler`、`FootStepHandler`、`PostAudioHandler`，权重阈值分别为 0、0、0.5、0.5，另有 `useFastAnimationEvent=1`、`swallowAllEvent=0`、`passthroughRootMotion=0`。正式动画导出需消费完整 registry，handler 的运行触发仍需调用链和观察日志。[完整对象往返回执](../bin/vfx-research-20261210/character-current/skin-binding-report.json)

### 人形求值候选与剩余证据

研究适配器使用 Ruri.RipperHook commit `c6e4fee010f84cfa9dcc9cd82722c0fe172124e5` 的人形求值逻辑，将 TypeTree Avatar 和本地肌肉名称接入 ACL 逐帧采样。331 帧、22 个骨骼、49 个映射自由度的结果全部有限，重复运行输出摘要一致。来源许可证为 AGPL-3.0，正式复用方式及其对发布工程的要求随依赖方案确定。当前候选仍需比较实际游戏姿态、IK、TDoF、根运动、混合、约束和物理附属骨骼。[候选结果](../bin/vfx-research-20261210/HumanoidProbe/candidate-report.json) · [重复运行](../bin/vfx-research-20261210/HumanoidProbe/repeat-verification.json) · [来源与改动](../bin/vfx-research-20261210/HumanoidProbe/provenance.json)

已读源码中的 Avatar 含骨架、默认姿态和 TOS hash-to-path，ModelConverter 含骨骼、权重、bindpose 与路径处理。目前 ModelConverter 的动作导出尚未消费本游戏的 `m_AclCompressedBuffer`。仓库 `eiem_animation_acl.h` 使用官方 ACL，并带 EFF 作者动画封装和特定布局校验。接入游戏缓冲时复用 ACL 库，保留各来源各自的布局校验。ACL 许可证为 MIT。[Clip 读取](../tools/AnimeStudio/AnimeStudio/Classes/AnimationClip.cs#L1835) · [Avatar](../tools/AnimeStudio/AnimeStudio/Classes/Avatar.cs) · [模型转换](../tools/AnimeStudio/AnimeStudio.Utility/ModelConverter.cs) · [EFF ACL](../src/eiem_animation_acl.h)

下一组证据是同版本 Attack05 起始、中间、结束及随机时刻的骨骼全局 TRS、Renderer 蒙皮顶点、根/技能位移和武器挂点，并记录 Animator 层、混合、IK 与约束状态。用该组证据评估 AnimeStudio 烘焙和 C++ 动态求值，再确定角色阶段采用的方案。

## 5.6 R3 技能、动作和特效引用

### 来源与格式

当前角色 Controller 硬编码解析在重复字典 key 11 处失败。TypeTree 完整读取可得到 19 层、343 个 Clip 指针、3,369 个 TOS 字符串，并消耗完整 541,828 字节。Attack05 未出现在其直接 Clip 列表中。角色 snapshot 配置覆盖待机、拍照、礼物，战斗配置继续从 SkillData 和 AnimationConfig 建立关联。上述 Controller 资源与角色 Prefab 上序列化的 Animator 引用分别记录。

已提取 40 份庄方宜 SkillData、一份 AnimationConfig 及 80 份 StringPool 相关载荷，121 份文件均匹配当前 VFS 摘要和长度。StringPool 有 78 页、311,300 个字符串。样本 SkillData 虽使用 `.json` 扩展名，载荷采用游戏 MemoryPack 格式，已解部分的字符串保存为配套 StringPool 的四字节有符号索引。[提取校验](../bin/vfx-research-20261210/config-current/extraction-validation.json) · [字符串引用](../bin/vfx-research-20261210/config-current/attack5-string-evidence.json)

社区 Research Kit 参考 commit 为 `7f299d1134012d693b6d636cb0de8363c196d0c9`，其 PlayAnimation union tag 为 `0x0115`。当前客户端使用 `0x012A`。本机探针以当前 GameAssembly 和 metadata 重新核对 union 跳表、分配类型、成员数、读取调用、对象存储及具名 setter，导出适配按二进制指纹选择契约。[当前原生契约](../bin/vfx-research-20261210/config-current/current-skill-native-contract.json) · [社区来源](https://github.com/Variante/endfield_research_kit)

### 当前客户端的有界解码

| 范围 | 已验证结果 |
|---|---|
| 父结构 | SkillData 48 个成员的磁盘普通路径读取顺序均已匹配具名 setter，首字段为 actionGroupData。ActionGroup 为 passiveEventActions、timelineActions。Timeline 为 `_endFrame`、`_sequenceActionData`、`_startFrame`、forceSyncAnimData。Sequence 为 actionData、两个来源条件开关 |
| 第一条 Timeline | 从文件起点连续消费 `[0,99)`，含父结构前缀和完整 PlayAnimation/Sequence/ForceSync。Timeline 数量 20，区间 0–165 帧，animName=`Attack05`，duration=5.5、speed=1、blend=0.1、blend-out=0.3 |
| PlayAnimation 身份 | tag `0x012A`、wrapper type 25627、16 个字段。union 分支与实际分配类型 cell 一致，读取顺序与具名 setter 存储对应 |
| 第二条 Timeline | 连续消费 `[99,262)`，完整 SelfRotate 及当前使用的 DirectionSettings、TargetSettings 和空 Selector 形状。区间 0–20 帧，serverActionIndex=1、rotateRate=720、overrideRotateRate=true、rootMotion=false |
| SelfRotate 身份 | tag `0x0163`、wrapper type 25741、19 个字段。嵌套 DirectionSettings 8 个、TargetSettings 13 个、SelectorData 3 个成员，非空多态分支按实际类型继续扩展 |
| 第三条 Timeline | 连续消费 `[262,537)`，完整 CustomRootMotion 及当前使用的 BlackboardDouble、Unity AnimationCurve、TargetSettings。区间 0–165 帧，serverActionIndex=2、animKey=`Attack05`、rootMotionCurveMask=5、scaleX/Y/Z=1、stopByCliff=true、updateDir=true |
| CustomRootMotion 身份 | tag `0xA0`、wrapper type 25339、25 个字段。字段读取顺序、实际分配类型、具名 setter 或对象存储已匹配，逐字段范围连续且重编码字节一致 |
| 第四条 Timeline | 连续消费 `[537,921)`，区间 0–18 帧。TogglableAction 包含 ReceiveMoveInputAction 与 CheckHasMoveInput，已解析本条使用的移动参数、队友参数、黑板值和速度曲线 |
| 第五条 Timeline | 连续消费 `[921,3558)`，区间 20–23 帧。完整嵌套树含 3 个 IfElseAction、1 个 CheckEntityNum、2 个 CheckDistanceCondition、8 个 FindTargetAction、4 个 SpawnAbilityEntity，共 18 个 action。距离字段为 3 和 10，lessThan 均为 false，运行判定另需观察 |
| 子技能依赖 | 四个 SpawnAbilityEntity 均引用 `abilityentity_chr_0030_zhuangfy_attack5` 与 `chr_0030_zhuangfy_attack5_abilityrange`，通过目标组 `abiPos` 取得生成位置。子 SkillData 已提取，9,315 字节，解析及父子生命周期待补 |
| 第六条 Timeline | 连续消费 `[3558,3952)`，区间 0–22 帧。AddDynamicCcsAction tag `0x08`、wrapper type 25227、50 个字段。配置启用 additiveFOV=6，blendInTime≈0.3、blendOutTime≈0.2，removeByActionEnd=true、removeByDuration=false。Sequence 的主控角色条件为 true，guard 条件为 false |
| 第七条 Timeline | 连续消费 `[3952,4088)`，区间 0–55 帧。SetSuperArmorAction tag `0x017B`，7 个成员。impactResistance 与 superArmorValue 的四成员嵌套载荷分别含整数 100、25，嵌套成员的语义命名继续核验 |
| 第八、九条 Timeline | 分别消费 `[4088,4187)`、`[4187,4325)`，区间为 0–165、0–43 帧。CharWeaponVisibleAction 设置 weaponIndex=0、visible=true，overrideVFX=false，18 字段 override 配置完整消费。VoiceTriggerAction 的 triggerKey 为 `combat_attack_last`、speakerType=1 |
| 第十条 Timeline | 连续消费 `[4325,4492)`，区间 0–70 帧。PlaySoundAction 的 soundEvent 为 `au_chr_0030_zhuangfy_attack5`，canInterruptTimeMs=2333、stopFadeDurationMs=500、stopOnEnd=false，22 个成员完整消费 |
| 第十一条 Timeline | 连续消费 `[4492,4563)`，区间 21–60 帧。ComboCacheAction tag `0x53`，一个 6 字段 mapping 元素引用 `chr_0030_zhuangfy_attack1`。cacheEndByAction=true、overrideCacheTime=false、cacheTime 常量为 0、cmdType=0 |
| 第十二条 Timeline | 连续消费 `[4563,4616)`，区间 50–60 帧。AllowNextSkillAction tag `0x0E`，5 个成员，serverActionIndex=30，allowedSkillIdList 为 `chr_0030_zhuangfy_attack1`。集合元素类型经原生泛型注册表确认为 String |
| 第十三至二十条 Timeline | 八个 EffectAction 连续消费 `[4616,10128)`，每条 689 字节。21 个 action 成员、86 个 Cfg 成员及每条使用的四份 TargetSettings 完整消费，配置帧区间见下表 |
| 时基 | `TimelineActionData.ToAction` 的磁盘原生普通路径将帧号除以 30，`SkillData.get_duration` 对普通路径帧数先取至少 1 再除以 30。配置时基与动画 60 Hz 采样分别保存 |

20 条记录的字段、字节范围、下一记录起点及来源摘要均已写入回执，各段重编码字节一致，共连续消费 `[0,10128)`。首条范围包含父结构前缀，整份 SkillData 为 10,558 字节。剩余 `[10128,10558)` 共 430 字节已按技能级原生字段顺序逐段消费并重编码核对。九个嵌套 MemoryPack wrapper 的 32 个具名字段与原生 setter/Deserialize 写入静态对应，未归属写入为零。该 Attack05 样本中的 16 个集合均为空，因此非空元素布局尚未验证。原生程序存在 iFix 分派，当前结论覆盖所查磁盘普通路径，游戏实际触发和热修分支另需观察。[第一条](../bin/vfx-research-20261210/config-current/first-animation-probe.json) · [第二条](../bin/vfx-research-20261210/config-current/second-timeline-probe.json) · [第三条](../bin/vfx-research-20261210/config-current/third-timeline-probe.json) · [第四条](../bin/vfx-research-20261210/config-current/fourth-timeline-probe.json) · [第五条](../bin/vfx-research-20261210/config-current/fifth-timeline-probe.json) · [第六条](../bin/vfx-research-20261210/config-current/sixth-timeline-probe.json) · [第七条](../bin/vfx-research-20261210/config-current/seventh-timeline-probe.json) · [第八、九条](../bin/vfx-research-20261210/config-current/eighth-ninth-timeline-probe.json) · [第十条](../bin/vfx-research-20261210/config-current/tenth-timeline-probe.json) · [第十一条](../bin/vfx-research-20261210/config-current/eleventh-timeline-probe.json) · [第十二至二十条](../bin/vfx-research-20261210/config-current/effect-timeline-probe.json) · [48 字段顺序](../bin/vfx-research-20261210/config-current/skill-tail-native-contract.json) · [430 字节载荷](../bin/vfx-research-20261210/config-current/skill-tail-payload-probe.json) · [32 个嵌套具名字段](../bin/vfx-research-20261210/config-current/skill-tail-nested-native-probe.json)

第三条的 BlackboardDouble 使用 3 成员对象头，依次保存 StringPool int32 索引、bool 字节和 float32 值。blockRadius=2、extraRadiusForInt=1.5、maxDistanceWhenMoveBack=5、playbackSpeed=1，这些值在本条均关闭黑板键读取。类型对应已用具名 setter 参数和 GetValue 返回类型核对。

该记录的 Unity AnimationCurve 使用 3 成员对象头、两个 int32 wrap mode、int32 keyCount，每个 Keyframe 占 28 字节，依次为 time、value、inTangent、outTangent、weightedMode、inWeight、outWeight，其中 weightedMode 为 int32，其余为 float32。formatter 的读取、写入、Keyframe 具名 getter 偏移及 pre/post wrap 和 SetKeys icall 均已核对。distance2ScaleZ 的 wrap mode 原值为 8/8，两个键为 `(0,0.7)`、`(9,0.3)`，enableScaleZWithDistanceCurve=false。曲线含义、枚举运行语义、位移提取和碰撞约束随实际动作继续对照。[嵌套读取证据](../bin/vfx-research-20261210/config-current/third-action-nested-native-contract.json) · [字段与字节范围](../bin/vfx-research-20261210/config-current/third-timeline-probe.json)

第五条的 FixedPointFinder 有位置/旋转偏移、BlackboardDouble 采样半径和 snapToNavmesh。当前树包含半径 1 且 snapToNavmesh=true 的查询，目标组 `abiPos` 在查询与生成之间传递。`alwaysNext`、条件组合、目标枚举、命中对象过滤和导航采样的实际语义需与游戏对照。子 SkillData 的 SHA-256 为 `54d50cccac45a5a83515e45a18136d9846993b32f3061ccdc4e06acb2d3ee456`，继续递归解析其动作与特效引用，关联实体定义并检查依赖闭包。[第五条字段契约](../bin/vfx-research-20261210/config-current/fifth-action-native-contract.json) · [子 SkillData](../bin/vfx-research-20261210/config-current/payload/Json/SkillData/chr_0030_zhuangfy_attack5_abilityrange.json)

第六条 BlackboardVector3 使用 3 成员对象头，x/y/z 各为一个 BlackboardDouble 对象。三个轴可分别携带黑板键。50 个相机字段的原生读取器与具名 setter 类型逐项匹配，并复用已核验的黑板值和曲线格式。实际 CCS 基础机位、优先级、混合样式枚举、参数合成、主控角色条件和移除时机需要运行观察，字段读取完整性与相机输出分别验收。[相机字段契约](../bin/vfx-research-20261210/config-current/sixth-action-native-contract.json) · [Vector3 类型](../bin/vfx-research-20261210/config-current/blackboard-vector3-type.json)

### EffectAction 与剩余解析

EffectAction 已确认 tag `0x00AB`、wrapper type 25361、21 个成员，union 类型与字段存储均完成具名 setter 核对。字段包含 effectActionCfg、effectSource、targetSettings、出生相位对齐、可见性条件、LOD 来源及黑板 ID。[EffectAction 契约](../bin/vfx-research-20261210/config-current/second-action-native-contract.json)

EffectActionCfg 的 formatter 入口 `0x533b620` 转到读取体 `0x43e8d70`，读取体要求 86 个成员。全部 86 项已按连续读取顺序与具名 setter 存储对应，覆盖位置偏移、缩放、旋转、挂点、武器、跟随、显隐、释放及黑板开关。Vector2 的两个存储和三个 Vector3 的成对存储分别归到同一成员。directionRef 按 int32 保存，类型为 EffectDirectionType；durationScaleBB 等黑板引用经通用读取器，effectName 经 StringPool 读取器，effectPosData 经集合读取器。八个样本的完整载荷已逐字段消费并重编码核对，其中地形效果数组为空，非空元素和其他嵌套形状随新样本扩展。[完整字段顺序](../bin/vfx-research-20261210/config-current/cfg-motion-native-contract.json) · [样本载荷](../bin/vfx-research-20261210/config-current/effect-timeline-probe.json) · [前 14 项独立复核](../bin/vfx-research-20261210/config-current/effect-cfg-prefix-native-contract.json)

已核验的 BlackboardDouble、BlackboardVector3、Unity AnimationCurve 与 TargetSettings 等对象通过对应原生读取器和 metadata 确定字段类型。其他黑板类型、非空条件集合及新的多态分支继续逐类型取得读取契约。[根运动字段契约](../bin/vfx-research-20261210/config-current/cfg-motion-native-contract.json) · [相机字段契约](../bin/vfx-research-20261210/config-current/sixth-action-native-contract.json)

八条直接特效记录如下。资源名均带 `P_fxbat_zhuangfy_` 前缀，表中区间保留配置原始帧号，时基为 `30/1`。真实可见区间由创建、组件延迟、显隐、停止和回收共同决定，继续关联实机观察。

| 记录 | 字节范围 | 配置帧区间 | effectName 后缀 | releaseByAction |
|---|---|---|---|---|
| 13 | `[4616,5305)` | 4–128 | `attack_05` | true |
| 14 | `[5305,5994)` | 6–90 | `attack_05_pp` | true |
| 15 | `[5994,6683)` | 18–84 | `attack_05_start` | true |
| 16 | `[6683,7372)` | 18–84 | `attack_05_canying` | true |
| 17 | `[7372,8061)` | 6–123 | `attack_05_wpn` | true |
| 18 | `[8061,8750)` | 0–18 | `attack_05_02` | false |
| 19 | `[8750,9439)` | 4–40 | `bash` | true |
| 20 | `[9439,10128)` | 4–28 | `attack_03_asset` | false |

`bash` 和 `attack_03_asset` 的引用由具体 action 字段确定。资源检索按引用图继续解析逻辑名称、类型和依赖，并保留原字段到资源身份的映射。第 14 条 EffectAction 的 isMainCharacterActive=true，第 12–20 条 Sequence 的 guard/main 开关均为 false，两个层级的条件各自保存。[完整记录与逐字段范围](../bin/vfx-research-20261210/config-current/effect-timeline-probe.json)

枚举通过当前 metadata 默认值表、压缩整数格式及 GameAssembly 注册类型核对。`EffectMoveType` 的 Stationary/FollowTarget/FollowCamera/FollowSlot/FollowSource 为 0/1/2/3/4，`EffectRotType` 的 Stationary/FollowTarget 为 0/1，`EffectDirectionType` 的 None/Target/Source 为 -1/0/1，`Beyond.Gameplay.PositionType` 的 Target/Source 为 0/1。字段类型通过注册表匹配到具体 type definition，保存命名空间和类型身份。`EffectSourceTag` 的 None/Battle/Potential/Performance/SkillSelf/WeaponGem 为 0/1/2/4/8/16，保留原始位值。[枚举常量与来源](../bin/vfx-research-20261210/config-current/effect-enum-contract.json)

第 13 条 mountPoint=52（VBHit）、directionRef=1（Source）、moveType=1（FollowTarget）。第 17 条 mountPoint 和 rotMountPoint 均为 63（WepR），moveType 和 rotType 均为 FollowTarget。第 19 条位置挂点也为 WepR。第 18 条 positionOffset=(0,0,4)、directionRef=None，旋转采用 FollowTarget。上述配置还需核验 target/source 实体选择、挂点查找、偏移空间、跟随更新与失效回退。释放开关、owner 时间倍率、跟随解除、组件停播与对象池回收分别关联原字段和实测记录。

父技能末尾 430 字节已解析，覆盖黑板、施放、技能标识、标签、目标查询与切换等技能级字段。当前样本有 16 个空集合，尚不能据此确定非空嵌套元素布局。下一步解析 9,315 字节子 SkillData，关联实体定义和 AnimationConfig，再采 action 请求、owner、挂点、创建、首次绘制、停止与回收的同钟日志。输入缓存和允许后续技能的记录为中断与连招对照提供配置入口。[父技能字段契约](../bin/vfx-research-20261210/config-current/skill-tail-native-contract.json) · [尾部载荷](../bin/vfx-research-20261210/config-current/skill-tail-payload-probe.json) · [嵌套字段映射](../bin/vfx-research-20261210/config-current/skill-tail-nested-native-probe.json) · [输入缓存](../bin/vfx-research-20261210/config-current/eleventh-timeline-probe.json)

自动导入提议为每条记录保存解析起止、成员/union 版本和逐字段证据。遇到未知类型时报告受影响范围，已验证的前缀可以生成对应轨道，未解释字节继续保存在来源包中。完整技能预览的验收还需覆盖普通播放、打断、重复进入、命中/未命中和目标变化。

## 5.7 R2 普通粒子与组件覆盖

庄方宜 attack05 的 start/lightning 两组来源共读取 17 个 ParticleSystem 与 17 个 Renderer，字段解析消费完整对象。

| 启用模块 | 样本数量 |
|---|---:|
| Initial、Emission | 各 17 |
| Size、Color | 各 16 |
| CustomData | 11 |
| Shape | 7 |
| ClampVelocity、Velocity | 各 6 |
| Rotation | 4 |
| Noise、Force | 各 3 |
| Trail、UV | 各 1 |

样本包含实际启用的 `limitAliveDistance`、多种 simulation space 和 scalingMode、自动与固定随机种子，以及顶点流 `[0,1,3,4,5,34]`。模块字段覆盖已建立，运行公式、随机分布、随机调用顺序、模块求值顺序和新增字段的游戏行为继续取证。[粒子与 Renderer 数据](../bin/vfx-research-20261210/particle-current/particle-coverage.json)

实现优先级从 Initial/Emission、曲线和随机范围、Size/Color、Shape、Velocity/Clamp、Rotation、CustomData 与 Renderer 顶点流开始，再扩展 Force/Noise、UV、Trail 和子发射器。Shape、Curve、Gradient 等序列化模式保留原值，逐模式验证。普通粒子每个模块的启用组合、采样空间和顺序进入对应 Prefab 的支持记录。

组件行为按真实脚本分类。`EffectSetting`、材质动画、发射率控制、自动停止和跟随逻辑分别登记输入、修改目标、执行阶段和生命周期。残影候选配置含 duration 0.3、interval 0.1、burst 0.03/0.1/0.13、lifetime 0.26，需要姿态或网格快照与历史状态，相关触发仍随完整动作链核对。

## 5.8 HG GPU 粒子程序取得情况

已确认独立 classID `HGGPUParticleSystem=1196445779`、`HGShader=1212633923`、`HGMaterial=1212632404`。当前枫叶样本 Burst 为 800。`V2/FallenLeaves` 与 `V2/GPUParticleOpaque` 的程序位于包相对 `.resS` 范围，压缩类型 6 对应 Zstandard。共提取 34 个 chunk，其中 12 个 DXBC、22 个 SPIR-V。进一步复核的 22 个 SPIR-V 1.3 阶段全部通过 Vulkan 1.1 静态验证，包含 4 个顶点、8 个片元、10 个计算阶段，计算 local size 均为 64×1×1。声明的 capabilities 为 Shader 与 GroupNonUniformBallot，使用 Logical/GLSL450，模块中未见 OpExtension。[解包报告](../bin/vfx-research-20261210/evidence-current/hg-decode-report.json) · [Vulkan 1.1 契约](../bin/vfx-research-20261210/evidence-current/hg-vulkan-contract-report.json)

| HG Shader | Vulkan 包 1 | Vulkan 包 2 |
|---|---|---|
| V2/GPUParticleOpaque | requiredRuntimeCaps=113，6 个阶段 | requiredRuntimeCaps=0，6 个阶段 |
| V2/FallenLeaves | requiredRuntimeCaps=113，5 个阶段 | requiredRuntimeCaps=0，5 个阶段 |

FallenLeaves 包 1 的 c0/c2 使用 subgroup ballot、elect、broadcast-first 与 AtomicIAdd，包 2 的对应阶段使用 Workgroup 存储、ControlBarrier 与 AtomicIAdd。两包的对应描述符布局相同，内部反射类型和程序字节有差异。正式导出保留两包和原始能力掩码，运行选择规则、能力位含义及两包行为等价性待查。

已反射到 descriptor sets 0–2，UBO 大小为 48、64、144、208、256、1088、1312、3328、17456、32864 字节。本机相关 UBO、local size 与 subgroup 限制检查通过。静态契约探针重复两次成功，输出 SHA-256 均为 `61d822a39e819d7bf990d99efafb240385f32c49a9f836a86453ab597337818a`。[重复核验回执](../bin/vfx-research-20261210/hg-vulkan-repeat-verification.json) · [设备记录](../bin/vfx-research-20261210/vulkan-device-profile.json)

结构反射可得到绑定和缓冲布局，语义名已剥离。pipeline 创建、图像/顶点格式、真实缓冲长度、工作组内存、dispatch 数量、artifact metadata 正文、程序职责、初始化、状态与计数器、生成/模拟/绘制调度、barrier、风场、深度/地形碰撞、随机和状态恢复仍待核对。原子槽位分配的重复性同时验证。该部分需要完整计算链的执行和绘制输入对照，再定义可编辑字段及检查点。实施顺序见第 7 节。

## 5.9 来源版本与正式适配问题

本地索引与当前 VFS 的全局指纹分别如下。

```text
index   EFF_VFS_LAYERS_V1:FFFE936AA64C29F2B186151C4636EAD29EA13A0051FF035905A8C3D2BC667118
current EFF_VFS_LAYERS_V1:C0E6C29256B07E307E50E4E63515216B4330DADF65F39EFA8842A73826FCEC0A
```

本次复核的资源样本按 Bundle 长度与内容 MD5 单独匹配。`evidence-current` 有 18 份 snapshot，`action-current` 和 `particle-current` 各有两份，跨样本可有重叠。提取的 121 份配置与 StringPool 文件全部匹配当前 VFS 的 FileDataMd5 与长度。5.3 的全目录计数保留旧索引的来源标记，正式导出前按现有命令的指纹校验更新索引。[配置校验](../bin/vfx-research-20261210/config-current/extraction-validation.json) · [资源校验](../bin/vfx-research-20261210/evidence-current/sample-report.json) · [动作校验](../bin/vfx-research-20261210/action-current/sample-report.json) · [粒子校验](../bin/vfx-research-20261210/particle-current/sample-report.json)

技能原生读取契约绑定到下列磁盘文件 SHA-256。metadata 使用当前样本已核验的 92 字节 type stride，MemoryPack.Beyond 模块 RVA 为 `0xe6cc0f0`。原生 RVA 和 union tag 随该组指纹保存。

```text
GameAssembly.dll
92a1dc8de00d43a18b62f4042f5d87df8a069d71ea9a71762c97677451a9e616
global-metadata.dat
37c838f5ec9f5bee914b2b88b0ea7684a1b61b87b1cf13d5fd5d86b9778d794f
```

原生技能契约、全部 20 条 Timeline、48 个父字段顺序、430 字节技能级载荷、32 个嵌套具名字段、枚举、Prefab/蒙皮核验及 Cfg 字段探针纳入重复验证。20 个脚本各运行两次，40 次均成功退出，30 份报告的 SHA-256 两轮一致。回执同时保存脚本摘要、Python 路径及工作目录。HG Vulkan 静态契约另有两次重复运行回执。上述结果核验磁盘解析和输出可重复性，运行行为另按对应样本验收。[技能与动画重复回执](../bin/vfx-research-20261210/design-research-repeat-verification.json) · [HG 重复回执](../bin/vfx-research-20261210/hg-vulkan-repeat-verification.json)

`EndfieldVfsArchive.NormalizeLogicalPath` 使用未锚定的 `(Data/|Assets/)` 正则，重复规范化时会匹配 `SkillData/` 内部的 `Data/`，从而丢失目录。研究探针通过反射直接读取选中 entry 的私有 `ReadPayload` 绕过该问题。正式配置导出需要修复路径入口，覆盖幂等性、SkillData、AnimationConfig、既有 Assets/Data 前缀和合法逻辑路径。[规范化实现](../tools/AnimeStudio/AnimeStudio.GUI/EndfieldVfsArchive.cs#L394)

本次研究探针与回执位于本机忽略目录 `bin/vfx-research-20261210/`，文档记录了路径与关键结果。进入可复现的正式工具时，将必要的版本、输入摘要、解析边界、命令和可再生成回执纳入相应适配器的验收资料。

## 6. 决策状态（2026-12-13 全部定稿）

| 决策 | 最终状态与依据 |
|---|---|
| D1 着色器策略 | **已定：S1 原始 SPIR-V 直跑**。已验证程序取得、实机字节匹配与 `UnityPerMaterial` 布局，反编译用于理解全局输入、关键字与属性说明 |
| D2 图形 API | **已定：原生 Vulkan 1.1+**。C++ 消费游戏 SPIR-V；优先抽取复用 `E:/vscode/Vulkan_endfield` 已验证的设备、Reverse-Z 深度、Set 0 环境与后处理框架 |
| D3 语言与工程 | **已定：C++20 + CMake + MSVC + Win32/GLFW**（新建于 `tools/EffectViewer/`） |
| D4 界面库与交互 | **已定：Dear ImGui（Docking）+ ImPlot + ImGuizmo**。UI 交互对标 Unity Shuriken + Unreal Niagara / Sequencer 五区停靠工作台（见 3.6.1） |
| D5 数据接入 | **已定：AnimeStudio 导出包（`.efffx` + 扩展 `runtime/` 载荷）**。查看器读取导出目录，也可后台调用 AnimeStudio CLI 按需导出与构建 |
| D6 角色着色器 | **已定：分阶段**。首阶段基础可辨识蒙皮/深度参与特效遮挡；后续按需对齐 HGRP 角色 NPR 管线 |
| 角色动作与人形求值 | **已定：只读消费，不修改原生 `AnimationClip`**。游戏原生动作由 AnimeStudio 离线合成输出统一 60Hz 骨骼 TRS 采样；同时支持加载 EFF 自有 `.effanim` 动作包 |
| 动作触发与替换 | **已定：由 EFF 负责运行时动作检测与触发调度**。查看器只读解析 `SkillData` / `AnimationConfig` 用于时间轴逻辑理解与预览，不写回原生配置 |
| 时间轴与回溯 | **已定：1/60s 固定步长 + 事件点分段 + 0.5s 检查点**。视口眼睛/Solo 仅作绘制筛选，不中断模拟 |
| 性能预算 | 第 8 节为初始验收目标，随样本实测逐步校准 |

> [!NOTE]
> `5.9` 与第 7–9 节中引用的 `../bin/vfx-research-20261210/` 临时研究目录目前已不在本机磁盘上（因 `bin/` 忽略），后续进入对应步骤实施时，需将关键契约测试/生成脚本固化至 `tools/` 与 `tests/`。

先前 `.NET 9 + 进程内直连 AnimeStudio` 的方案作为讨论记录保留，5.3 的资源侧测量继续使用其原始条件。

## 7. 实施顺序提案

每一步交付一个可独立验证的操作链。后续能力按自身依赖推进，首个 Prefab 编辑闭环可先使用已查明的粒子与材质样本。

| 顺序 | 交付内容 | 所需输入和完成依据 |
|---|---|---|
| 1 资源契约与导出适配 | 扩展 `.efffx` 类型化载荷，处理路径规范化、精确整数、mesh 子网格和保真纹理，加入 shader/反射正式导出与并发读取 | 输入为当前指纹索引、原生来源包和小型类型化载荷。新旧包可打开，全部引用可追踪。无编辑重建核对未修改对象字节，修改一个标量与一条曲线后重解析核对值和引用，保存重开与撤销可复现。输出可取消并正确提交/回滚 |
| 2 原始程序绘制 | C++/Vulkan 视口加载一个已知 VFXBaseV2 静态绘制，补齐阶段变体、材质、顶点、实例和全局输入，窗口宿主按 D4 落实 | 输入为已匹配的阶段程序、464 字节材质 UBO、顶点/索引、描述符、渲染状态及目标格式。先用抓帧输入核对 pipeline、Pass 输出和 Vulkan validation 诊断，再用导出资源生成输入，对照缓冲内容和画面差异 |
| 3 首个粒子编辑闭环 | 普通粒子按最小完整模块组合求值，支持层级显隐、拖动、字段/曲线编辑、撤销、保存重开、构建和 EFF 对照 | 输入为独立 Prefab 中覆盖已查明模块的发射器、固定 seed/步长及游戏逐粒子记录。比较出生/死亡、属性和顶点流，正反向定位核对完整状态。发布一个字段/曲线修改，回读原生值并核对目标范围、F10 和实机画面，再扩展到 17 个发射器组合 |
| 4 角色动作与骨骼挂点 | 基于已核验的 ACL、binding/常量、Avatar 和 Renderer 骨骼映射完成正式导出，选择人形求值方案，预览 Attack05、武器和挂点移动 | 补齐实机姿态、蒙皮顶点、根/技能位移、层混合与 IK 对照。起中末帧和随机时刻可定位差异，跳转后的挂点与发射轨迹可重复 |
| 5 完整技能序列 | 基于已验证的 20 条 Timeline、430 字节父技能尾部、八个直接特效引用、30 fps 时基、action 与枚举契约贯通 SkillData/AnimationConfig、嵌套条件树及子技能依赖，显示来源与逻辑视图 | 输入包括 9,315 字节子 SkillData、非空嵌套集合元素、实体定义、目标/黑板/导航、武器和相机输入及同钟运行日志。所有配置字节有消费或具名保留记录，引用闭包可追踪。逐分支核对触发/停止、挂点解析、父子生命周期、相机输出，测试输入缓存、技能切换、中断、重复进入、循环和目标变化。作者改时机的发布按实际扩展能力验收 |
| 6 历史与复杂画面 | Trail/Line、自定义拖尾、VAT、残影、软粒子、扭曲及对应后处理 | 每类建立状态、Pass 和依赖样本。检查点与从起点重演一致，同一渲染历史下对照游戏画面 |
| 7 HG GPU 粒子 | 枫叶计算链、绘制链、参数编辑、状态恢复和碰撞场景 | 输入为两包程序及选包规则、artifact/语义、初始化与后续帧 dispatch、buffer/counter、间接绘制、同步、风场及碰撞输入。验证 pipeline 创建与计算执行、800 粒子 burst、运动/碰撞、绘制输出和检查点恢复，并重复运行核对原子分配顺序及容差 |
| 8 覆盖扩展与性能 | 按 Prefab 覆盖率扩展模块、脚本、shader 和角色画面，测量多资源工作流 | 每个支持记录关联版本与验收样本。记录完整导出、冷暖加载、帧时间、回溯和换代资源数 |

第三步的游戏回验沿用 EFF 既有部署流程。实现阶段先完成离线结果和回执，再按具体样本验证游戏内行为。动作改写、原生 HG GPU 新建及完整角色管线各自记录所需的新增适配。

## 8. 验收与性能提案

### 8.1 正确性

| 项目 | 验收方法 |
|---|---|
| 来源与兼容 | 当前 VFS 指纹及逐文件摘要可追溯。覆盖旧预览包、新运行时包、缺依赖、未识别组件和精确 int64。诊断指向对应对象和功能 |
| 编辑往返 | 未编辑对象逐字节校验，已编辑对象重新解析验证字段、引用与作用范围。复制/增删/撤销、保存重开及共享资源修改各有样本 |
| 动画数据 | 以已通过的全帧 ACL、binding/常量、Avatar 和骨骼槽核验为基线，正式导出后重新校验。补充任意时刻插值、缺省姿态来源和人形/直接 Transform 合成 |
| 动画运行 | 对照游戏骨骼全局姿态、蒙皮顶点、武器挂点、根/技能位移、层混合与 IK。记录约束和物理状态，按各数据域给出单位、容差及受影响骨骼 |
| 技能与相机 | 每条导入记录指向源文件、字节范围、父动作及解释证据。比较分支输入/输出、目标组读写、父子实例创建和结束、相机参数与最终机位。切换主控/guard、目标数量/距离和中断条件，记录未覆盖分支 |
| 模拟 | 固定输入下比较粒子出生/死亡数、寿命、位置、速度、大小、颜色、旋转、CustomData 和拖尾点，按模块与组合对照游戏 |
| HG 计算 | 记录包选择、capabilities、pipeline 与 validation 结果，逐 dispatch 比较状态、计数器、间接参数和输出。重复执行及检查点恢复时分别核对粒子对应关系、槽位分配与绘制顺序，注明浮点容差、设备和驱动 |
| 定位 | 从起点前进、检查点恢复、逆向拖动、重复定位与保存重开到同一时刻，比较完整模拟状态和事件日志。边界、循环、同刻事件与参数修改均覆盖 |
| 渲染 | 先核对阶段模块、输入、常量和目标，再核对 Pass 输出与最终画面。相机、曝光、时间、环境、LOD 与历史固定，报告像素误差及可定位的差异区域 |
| 发布 | 核对 build 回执、安装代际、实际 Replace/Attach 目标、重播、F10、角色切换和卸载。实机通过结果关联具体包与样本 |
| 失败与并发 | 导出取消、文件替换失败、失效任务完成、构建报错及 GPU 资源换代均可恢复到可用文档和资源代际 |

内部可重复性首先在固定程序、硬件、驱动和数学配置下验证。CPU 状态按序列化后的离散字段与数值比较，GPU 数值按操作与精度定义容差。跨硬件和与游戏对照分别记录，后处理和随机算法的未知项有明确诊断。

### 8.2 初始性能预算

本机只读核验硬件为 i7-12800HX、16 核/24 逻辑处理器，RTX 4070 Laptop GPU，31.74 GiB RAM，Windows 显示驱动版本 `32.0.15.9174`。测试另记录电源/性能模式、实际显存、分辨率、游戏与工具版本及测量时其他负载。

基准场景提议采用一名角色及武器、一个动作、start/lightning 的 17 个发射器组合，1080p 视口。记录实际峰值存活粒子和资源尺寸，再通过显式修改发射量构造 20,000 存活普通粒子的压力场景。HG GPU、VAT、残影和完整后处理分别加入并报告增量。下列数字用于初次实现的性能评估，后续依据样本调整。

| 指标 | 初始目标提案 | 当前测量状态 |
|---|---|---|
| 稳定播放 | 基准场景总帧 P95 ≤16.7 ms，CPU 求值与提交 P95 ≤8 ms，GPU P95 ≤12 ms | C++ 全链路待测 |
| 暖材质参数修改 | 提交到显示 P95 ≤50 ms | 待测 |
| 暖定位 | 检查点可用且最多重演 0.5 秒时，目标状态显示 P95 ≤100 ms | 待测 |
| 冷定位 | 5.5 秒动作从起点重演，P95 ≤500 ms，记录历史准备另增耗时 | 待测 |
| 编辑器启动 | 到可交互界面 P95 ≤3 秒 | 待测 |
| 打开导出包 | ≤256 MiB 样本首次打开 P95 ≤5 秒，暖打开 ≤1.5 秒 | 现有测量为来源侧加载 18 包/1,158 对象 296 ms，完整导出和上传待测 |
| 首次完整导出 | 上述基准样本 P95 ≤10 秒，分开记录索引准备与 shader 解析 | 现有通用 18 MB shader 读取约 40 秒，需要专门解析路径后重测 |
| 内存与检查点 | 基准场景 CPU 工作集 ≤2 GiB，GPU 常驻 ≤2 GiB。检查点累计占用先以 512 MiB 为预算测量，并计入对应 CPU/GPU 总量 | 待测 |
| 检索准备 | 分别记录索引载入、检索首结果与增量导出 | 现有 890.55 MB 索引顺序扫描 1,656 ms |

基准记录 P50/P95、样本次数、CPU/GPU 分项、磁盘读写、工作集、显存和检查点占用。冷测标明工具缓存与 OS 文件缓存状态，暖测标明缓存命中。反复加载/关闭和至少 100 次资源换代后检查常驻资源数量与内存趋势。现有性能数据仅覆盖各表中注明的工作段。

## 9. 实施依赖与待取得的证据

第 7 节按交付顺序推进，各项证据对应表中阶段。资源契约与静态绘制可使用已核验样本开展，角色、自动技能和 HG GPU 阶段分别补齐其依赖。实际支持范围由通过验收的资源与行为记录确定。

| 内容与当前证据 | 还需取得的输入及获取方法 | 预期结果与影响阶段 |
|---|---|---|
| UI 与初始角色展示。C++ 已选择，Vulkan 和原始 SPIR-V 为调研主路线，本机工具链已核验 | 固定 Dear ImGui docking 核心与 backend、JSON 依赖、Win32/CMake 构建组合及版本与许可，明确首个角色视口的材质范围 | 可构建的依赖清单和首阶段验收画面。影响步骤 1–2 与角色展示 |
| 正式导出。第 3 节已有结构提案和来源往返基座 | 固化版本化 schema、小型载荷样本和新旧包兼容规则，覆盖精确整数、完整 Mesh、浮点纹理、managed references、来源指纹及配置路径幂等性 | 来源图、类型化载荷与原生重建可相互追溯，取消、并发与失败可恢复。影响步骤 1 |
| 普通粒子。start/lightning 的 17 对组件已完整读取 | 在固定发射器、种子、挂点轨迹和模拟步长下采逐粒子出生序号、seed、位置、速度、寿命、大小、颜色、旋转及 CustomData，并逐模块增加变量 | 得到 RNG、公式、模块顺序和组合行为的数值对照，支撑步骤 3。现有观察仅有播放后、1 秒、3 秒聚合样本，需补固定步进与逐粒子数据 |
| 角色动作。ACL、binding/常量、路径及蒙皮索引已核验 | 同版本 Attack05 采完整骨骼全局姿态、部分已知蒙皮顶点、根/技能位移和武器挂点，附 Animator 各层、混合、IK、约束状态。分别比较烘焙与动态求值输出 | 选择人形求值位置，确定缺省姿态、合成顺序、根运动和插值约定，定位数据误差。影响步骤 4 |
| 自动技能。20 条记录连续消费至 10128，八个直接特效、30 fps、Cfg 86 字段、条件树和具名枚举已核验，父技能 48 字段顺序和 430 字节尾部均已核验；九个嵌套 wrapper 的 32 个具名字段完成静态映射 | 解析已提取的子 SkillData，取得非空嵌套集合样本，关联实体定义、AnimationConfig、武器 VFX、输入缓存和后续技能。采 action 请求、owner、挂点 Transform、创建、首次绘制、停止与回收的同钟日志，覆盖释放开关和主控条件变化 | 八个引用及子技能依赖对应具体运行事件、挂点、条件和生命周期，父子轨道有逐条证据。影响步骤 5 |
| 目标与条件。第五条含实体数量/距离判断、目标查询、`abiPos` 读写和四个生成分支 | 核对目标/来源/比较枚举、alwaysNext、过滤规则、查询结果顺序、导航/地面采样和 context/黑板继承。用不同目标数量、距离与地形采分支日志，预览保存相同场景或显式查询结果 | 确定离线场景的输入、分支解释、依赖闭包和父子实例规则。影响步骤 5 与相关碰撞效果 |
| 技能相机。第六条 50 字段及当前黑板向量/曲线形状已核验 | 取得相同技能时的 CCS 基础状态、优先级/混合样式、FOV 与最终相机矩阵，附主控/guard 条件、进入/离开和中断日志 | 相机轨道可重放并与深度、折射、TAA 和碰撞输入关联。影响步骤 5–6 |
| 历史与复杂管线。已有 VFXBaseV2、VAT、拖尾和花瓣证据 | 每类补完整绘制/计算事件、输入缓冲、材质与全局常量、相机、RT、Pass 顺序、上一帧状态和预热起点。残影另采姿态快照与生成时间 | 能从离线数据生成对应输入，区分模拟、Pass 与历史误差，支持可重复定位。影响步骤 2、6 |
| HG GPU。两包共 22 个阶段通过 Vulkan 1.1 静态验证，本机已检查限制通过 | 查 requiredRuntimeCaps=113/0 的位含义与选包规则。采初始化和后续帧的 dispatch、descriptor、状态/计数器/间接缓冲及 barrier，附风场、深度/地形输入，对照 artifact metadata。执行 pipeline 与双包计算，并测原子分配的重复性 | 确定程序职责、双包兼容范围、恢复状态及可编辑字段。影响步骤 7 |
| EFF 发布。Replace/Attach 与原生重建已有基座 | 分别对修改 Prefab、新建挂载和单次动作事件建立完整样本。前两类走现有构建/部署，动作事件补源配置写回或 EFF 播放适配后测试 | 核对目标范围、真实播放、打断、F10、切换与卸载，工程逐条显示发布能力。影响步骤 3、5、7 |
| 性能。已有索引、单来源加载和解码测量 | 用第 8 节基准记录完整导出、C++ 解析/上传、动画/粒子、正反向定位、渲染历史、资源换代及检查点占用 | 调整步长、缓存间隔、线程和内存预算。影响各交付的性能验收 |

现有 `[EFFECT-PARAMETERS]` 在 `Observation::Capture` 中最多读取 256 个粒子并输出寿命、剩余寿命和速度的极值等聚合信息。当前 pipe 客户端提供 STATUS、OWNERS、NODES、PREPARE、PLAY、STOP、CLEAR。固定步进和逐粒子轨迹的采集接口需要在粒子取证阶段补充。[观察实现](../src/eiem_effect_observation.h) · [诊断客户端](../tools/diagnostics/eff_effect_debug.py)

现有动画顺序探针可观察 layer 0、归一化进度、过渡、IK/布料调用与部分骨骼，能作为采集入口。完整 Attack05 骨骼、Renderer 顶点、所有活动层及同帧关联需要扩展；候选 API 的当前签名和 icall ABI 随客户端复核。上述实机采集还需实际游戏会话。[顺序探针](../tools/diagnostics/game_animation_order_probe.h) · [动画验证记录](native-animation-clip-validation.md) · [API 静态审计](../tools/diagnostics/audit_native_animation_probe_api.py)

# Physics 作者资源 v5

Blender 和 C++ 的 `EFFPHYS` 作者文件使用 `authoring`，当前骨链导出使用 v5。旧作者 v1、v3、v4 须重新导出。`EFFPHYS` v2 用于原生源图。v6 网格布料实验已暂停，现有实验文件可保留，普通 Mod 导出和 DLL 装配均跳过逐顶点网格布料组。 [网格布料实验记录](mesh-cloth-authoring.md)

作者文档引用同包内的 EFFSKEL v2，保存组、节点、球体或胶囊碰撞体、基础参数、节点半径曲线以及有限的 `serializeData` 原生参数。拓扑、运行结果字段与无效骨骼引用在导出或解析时拒绝。胶囊的 `span` 表示两个端球心间距；原生长度是 `span + radius + endRadius`。

Blender 的 `eiem_physics_document.py` 负责作者资源的校验与编码，`src/eiem_physics_document.h` 提供 C++ 读取器，AnimeStudio 的 `EiemPackageValidator.cs` 检查资源包结构。Format 3 按需读取 INI 声明的 Physics 资源，在目标 Mesh 的消费者 Prefab 内装配原生 `BeyondBoneCloth`、骨骼和碰撞体。游戏负责模拟及组件生命周期。

角色动画控制器与 UI 预览控制器（`CharUIModelMono` / `CharacterAnimationBlackboard` 等）通过 `SetClothSimulateWeight*` 根据原版动画曲线（含 `-1` 归零曲线）控制原版布料权重。正式 DLL 使用与 Prefab 装配共用的组件命名规则（`__EFF_*`）识别 EFF 新增的布料组，跳过游戏曲线写入（`gameSetter=skipped`），保留 Physics 资源中的 `serializeData.clothSimulateWeight`，并对未配置瞬移重置的模板自动补设原生 `inertiaConstraint.teleportMode=Reset`；未纳管的原版布料（含 UI 页面的原生 `MagicaCloth` 与原版 `BeyondBoneCloth`）完全交由游戏控制。过期的缓存记录按弱引用回收。

LVT 的五个自定义组已在实机日志中命中这项策略，资源配置值为 1。最终物理姿态还受 `blendWeight`、速度和距离衰减等影响。详细计算见 [Physics 权重和动画分析](physics-ui-rework-analysis.md#116-动画影响量与最终位置混合2026-10-11只读)。

动画 Mod 的追加骨架也可使用原生物理。在 Blender 的追加骨架上建立物理组，确保组内参与模拟的骨骼影响一块随它导出的蒙皮，然后和游戏目标骨架一起导出所选 Mod。EFF 将骨架、网格和物理组装配到同一个追加实例，多个网格共用该实例的物理组。

播放自定义动画时，骨骼关键帧提供每帧求解的输入姿态。原生求解器按照物理组的模拟权重与混合权重输出最终姿态。追加物理组的碰撞体和曲线可在 Blender 中编辑后重新导出。

游戏已有的骨骼布料继续由原组件求解。播放 EFF 动画时，运行时分别在 BeyondDynamicBone 和 MagicaCloth 的 Transform 读取任务中提供当前动画姿态，再将求解结果应用到显示骨架。MagicaCloth 根据原生 BoneCloth / BoneSpring 的实际移动点识别骨骼。未给运动骨骼设置关键帧的原生链使用全量模拟及混合；作者组继续使用自身配置。流程完成后恢复游戏的 Transform 和临时调整的权重，剧情与 Animator 可继续运行。

新增的 EFF 物理在角色详情页、大世界和独立追加骨架上均由 BeyondDynamicBone 求解（当角色详情页自定义预览动画暂停 `Animator` 或原生未驱动预览 `BeyondBoneCloth` 时，运行时自动将其切换为 `Unscaled` 独立步进模式，并自动剥离固定锚点根骨的回写标志，使上游乳摇或程序化骨骼约束可自然传导至下游物理链）。作者物理节点完整保留 `FIXED`、`MOVE`、`IGNORE` 三态（`IGNORE` 子树写入原生 `ignoreFromRootBones` 与 `ClothSelectionData` 忽略态，不会退化为固定锚点）；若目标角色 `postmodel` 仅含胶囊碰撞体模板而无球体模板，编译器会自动用零跨度 `BeyondBoneCapsuleCollider` 等价合成作者导出的 `SPHERE` 碰撞体。在 Blender 的「物理 → 结构 → 连接方式」可选骨链、自动布面、闭合布面或开放布面。闭合和开放布面使用「固定」根骨的顺序，可用列表内的上移按钮调整。按正常流程导出含这组骨骼的蒙皮 Mod，游戏根据 `connectionMode` 构建代理拓扑。现有作者文件未指定该值时沿用骨链。这里的布面使用骨骼节点与蒙皮权重，逐顶点 MeshCloth 属于独立的原生组件输入。

全局附加物理可在当前剧情 Timeline 已完成绑定的动画轨道上发现角色，包括直接嵌在剧情 PFB 里的实例。EFF 用轨道绑定的 Animator 限定范围，只匹配它自己的蒙皮骨骼。同一条规则在同一骨架上命中多个候选，或目标骨骼已由另一条物理链求解时，EFF 跳过该目标。Timeline 换绑或结束后，EFF 释放只被旧轨道引用的物理链。

后续游戏接入要求见[三端设计契约](physics-authoring-design.md)，当前范围见[文档索引](README.md)。

# Physics 作者资源 v5

当前保留的 Blender 作者编解码与 C++ reader 格式是 `EFFPHYS` v5，purpose 为 `authoring`。旧作者 v1、v3、v4 不再读取，须重新导出。`EFFPHYS` v2 的 purpose 是原生源图，属于另一种文档类型；不能把它当作作者 v5 的旧版。

作者文档引用同包内的 EFFSKEL v2，保存组、节点、球体或胶囊碰撞体、基础参数、节点半径曲线以及有限的 `serializeData` 原生参数。拓扑、运行结果字段与无效骨骼引用在导出或解析时拒绝。胶囊的 `span` 表示两个端球心间距；原生长度是 `span + radius + endRadius`。

Blender 的 `eiem_physics_document.py` 负责作者资源的校验与编码，`src/eiem_physics_document.h` 提供 C++ 读取器，AnimeStudio 的 `EiemPackageValidator.cs` 检查资源包结构。Format 3 按需读取 INI 声明的 Physics 资源，在目标 Mesh 的消费者 Prefab 内装配原生 `BeyondBoneCloth`、骨骼和碰撞体。游戏负责模拟及组件生命周期。

角色动画控制器通过 `SetClothSimulateWeight` 更新模拟权重。正式 DLL 使用与 Prefab 装配共用的组件命名规则识别 EFF 新增的布料组。这些组使用 Physics 资源中的 `serializeData.clothSimulateWeight`，原生布料接收游戏传入的权重。过期的缓存记录按弱引用回收。

LVT 的五个自定义组已在实机日志中命中这项策略，资源配置值为 1。最终物理姿态还受 `blendWeight`、速度和距离衰减等影响。详细计算见 [Physics 权重和动画分析](physics-ui-rework-analysis.md#116-动画影响量与最终位置混合2026-10-11只读)。

动画 Mod 的追加骨架也可使用原生物理。在 Blender 的追加骨架上建立物理组，确保组内参与模拟的骨骼影响一块随它导出的蒙皮，然后和游戏目标骨架一起导出所选 Mod。EFF 将骨架、网格和物理组装配到同一个追加实例，多个网格共用该实例的物理组。

播放自定义动画时，骨骼关键帧提供每帧求解的输入姿态。原生求解器按照物理组的模拟权重与混合权重输出最终姿态。追加物理组的碰撞体和曲线可在 Blender 中编辑后重新导出。

全局附加物理可在当前剧情 Timeline 已完成绑定的动画轨道上发现角色，包括直接嵌在剧情 PFB 里的实例。EFF 用轨道绑定的 Animator 限定范围，只匹配它自己的蒙皮骨骼。同一条规则在同一骨架上命中多个候选，或目标骨骼已由另一条物理链求解时，EFF 跳过该目标。Timeline 换绑或结束后，EFF 释放只被旧轨道引用的物理链。

后续游戏接入要求见[三端设计契约](physics-authoring-design.md)，当前范围见[文档索引](README.md)。

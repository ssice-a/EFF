# 终末地表情系统、AnimeStudio 导出与 Blender 面部操控文档

本文档记录 EFF 当前（`EFF v2.0.33` / `EFF Blender v0.50.44` / `AnimeStudio`）的**完整表情数据链路**：游戏原生 `SkeletalMorph` 原理、AnimeStudio `EFFSOURCE/face/` 自动与参数化导出、Blender 实时面部解算与 3D 控制板、烘焙与 INI/动画导出，以及运行时接入边界与自动化验证范围。

---

## 1. 游戏原生面部驱动原理（`SkeletalMorph`）

《明日方舟：终末地》的角色表情不是纯网格形态键（BlendShape）方案，而是由游戏原生 `SkeletalMorphCore` 按 `SkeletalMorphAvatarDataSO` 驱动的**三路混合管线**：

1. **面部骨骼增量（主变形）**：
   - `allBoneNames` 与 `basePoseConfig` 定义每根面部骨骼的静止基姿 `(position, rotation, scale)`。
   - 每个控制器 `morphMappingCfgs[i]` 声明一组增量 `(dp, dr, ds)`；多控制器同时生效时先做线性加权累加，再用 **Maya XYZ 欧拉序**合成目标局部矩阵：
     $$R = R_z(-r_z)\,R_y(-r_y)\,R_x(+r_x)$$
   - Unity 左手坐标系与 Blender 右手坐标系通过固定基变换矩阵 `UNITY_TO_BLENDER_BASIS_NP` 互转；缩放增量以基姿 `base_scale` 归一，保证非单位基础缩放骨骼（如 `deepfin` 等变体）不会出现位移/缩放漂移。
2. **矫正形态键（Corrective BlendShapes）**：
   - `blendShapeNames` 与 `morphMappingCfgs[i].blendShapes` 定义随控制器联动的矫正形态键（例如陈的 `eye_happy_l_R_ctrl_tx_max`），总权重为 $\mathrm{clamp}(\sum_i w_i \cdot \mathrm{maxWeight}_i,\ 0,\ 1)$。
3. **材质情绪参数（Shader Params）**：
   - `partType == 32` 或 `shader_*` 控制器通过 `shaderParam` 引用材质属性名（如 `_EmotionBlend`、`_EmotionIndex`）、默认值（标量或 `Vector4`）与分量下标 `vectorIndex`，驱动面部材质的情绪贴图/叠加参数。

> **重要实证边界（VFS 存储位置）**：
> - `SkeletalMorphAvatarDataSO`（`data_facemorph_avatar_*`）与部分 `SkeletalMorphPoseSO` / `SkeletalMorphEmotionSO` 位于普通 AssetBundle（`.ab`）中，可由 AnimeStudio 索引直接读取。
> - 较新游戏客户端中，大量 `SkeletalMorphAnimSO` 曲线动画数据存放在自定义 VFS 的 `fileType=19` 数据块而非 `.ab` 中。因此 AnimeStudio 导出的 `presets.json` 覆盖当前 `.ab` 内可读的全部 `Pose`/`Emotion`/`Anim` 预设，不假定所有角色在 `.ab` 内均具备完整动态表情动画集。

---

## 2. AnimeStudio 表情导出链路

主要源码：

- [EiemFaceSourceWriter.cs](../tools/AnimeStudio/AnimeStudio.GUI/EiemFaceSourceWriter.cs)
- [EiemFacialAnimationExporter.cs](../tools/AnimeStudio/AnimeStudio.GUI/EiemFacialAnimationExporter.cs)
- [EndfieldIndexStore.cs](../tools/AnimeStudio/AnimeStudio.GUI/EndfieldIndexStore.cs)
- [EiemPackageWriter.cs](../tools/AnimeStudio/AnimeStudio.GUI/EiemPackageWriter.cs)
- [MainForm.cs](../tools/AnimeStudio/AnimeStudio.GUI/MainForm.cs)

### 2.1 随角色 EFF 源包自动导出（`EFFSOURCE/face/`）

当用户在 AnimeStudio 导出 EFF 源包时，`EiemPackageWriter` 自动调用 `EiemFaceSourceWriter.TryWrite`：

1. **角色代号解析**：综合检查蒙皮网格名（`*_face_*`）、`Animator.m_Avatar` 名称、面部锚点骨骼集合（`FacialAnchorBones`）以及对前缀/后缀/变体名的迭代剥离，定位对应角色代码。
2. **轻量索引加载**：通过 `EndfieldIndexStore.LoadAssetsOnly(path, containerPredicate)` 仅加载资产表并跳过 CAB 依赖表和反向依赖图，显著降低扫描耗时与内存占用。
3. **原子写出规范格式**：所有 JSON 均先写入临时文件（`.tmp`）再原子替换，避免中断留下损坏文件；若整体失败则由 `EiemPackageWriter` 自动清理半成品 `face/` 目录：
   - `face/avatar.json`（格式 `EFF_FACE_AVATAR/1`）：包含骨骼基姿、矫正形态键表及全部有效控制器（兼容 0 骨骼纯 BlendShape/Shader Avatar 及 `Vector4` 默认值）。
   - `face/presets.json`（格式 `EFF_FACE_PRESETS/1`）：包含可读的 `Pose`/`Emotion`/`Anim` 预设；保留中性姿态、过滤重复预设名、对曲线关键帧按时间升序排序，并正确处理 Unity `"Infinity"` 阶跃切线与 `weightedMode != 0` 保护。

### 2.2 参数化表情独立导出

`MainForm.ExportCheckedEndfieldParametricFaceAsync` 与 `EiemFacialAnimationExporter.ExportParametric` 支持直接批量导出选中角色的参数化表情资产：

- 自动过滤不相关的 `earmorph` 资产；
- 在进入后台 `Task.Run` 前捕获 `unityVersion`，并通过进度回调汇报状态；
- 对缺失数据或 0 预设选区显式报错返回，不静默产出空文件；
- 对共享静态标志 `ImportHelper.LoadTypes` 使用 `TypeFlagsLock` 互斥及 `CaptureTypes`/`SetTypes` 快照恢复，防止并发污染主界面解析状态。

---

## 3. Blender 实时面部解算与 N 面板操作

主要源码：

- [eiem_face_rig.py](../tools/Blender/eiem_face_rig.py)（解析、向量化实时解算、3D 控制板、烘焙与 INI 规则导出）
- [eiem_face_ui.py](../tools/Blender/eiem_face_ui.py)（`3D 视图 → N → EFF → 表情控制` 面板与操作器）
- [eiem_vmd_face.py](../tools/Blender/eiem_vmd_face.py)（通道名规范、`EFF 表情 · *` 路径约定与 VMD 表情映射）

### 3.1 绑定、存储与缓存隔离

- 导入包含 `face/` 目录的 EFF 源包时，`eiem_blender_addon.py` 会自动调用 `auto_import_package_face(rig, package_dir, require_match=True)`。
- `require_match=True` 会核对骨架上是否存在至少一根匹配的源面部骨骼，防止武器/道具骨架误绑定角色面部 Avatar；同时跳过外部链接（`library is not None`）数据块和同名歧义骨骼。
- 规范化后的 Avatar 与 Presets 经 `zlib + base64` 压缩存入骨架数据块自定义属性（`eiem_face_avatar_z`、`eiem_face_presets_z`），并配对单调递增的整型修订号（`eiem_face_avatar_rev`、`eiem_face_presets_rev`）维护内存缓存，随 `.blend` 工程便携保存，不再依赖外部 JSON 路径。

### 3.2 实时解算管线（`CompiledAvatar.evaluate`）

- 底层完全基于 NumPy 批量矩阵运算（单帧全脸 ~90 根骨骼评估 < 1 ms，单测阈值 < 2.5 ms）。
- 每次求值同时同步三路结果：
  1. 骨架 `pose.bones[name].matrix_basis`（可在面板勾选 **排除眼球骨骼** 跳过凝视骨，方便与眼睛追踪/其他动画共存）；
  2. 绑定网格上同名矫正 `ShapeKey` 的权重；
  3. 材质节点树中同名的 `ShaderNodeValue` 或节点组输入（仅作视口预览，**绝不修改**导出所用的 `eiem_float.*` 序列化基线）。
- `depsgraph_update_post` 回调结合 `depsgraph.updates` 提前过滤未触及表情骨架或其 3D 控制板的场景编辑（如网格雕刻、镜头移动），并由 `_EVALUATING` 重入保护防止更新循环。
- 交互拖动单个 `_L`/`_R` 滑块时可开启 **左右镜像**；在时间轴播放或切帧期间（`allow_mirror=False`）自动禁用镜像同步，避免破坏不对称眨眼或单侧表情曲线。

### 3.3 3D 视口表情控制板（Face Picker）

在 **N → EFF → 表情控制** 点击 **生成 3D 表情控制板** 会在角色头部旁生成一个独立的轻量化骨架（`*_FacePicker`，标记 `eiem_face_picker=True`）：

- **零 Driver 污染**：绝不在游戏骨架上添加任何 Blender Driver，避免干扰动作烘焙与 Mod 导出；
- **解剖学正面视图对齐**：角色面朝 `-Y` 时，控制板左侧（`-X`）对应角色右脸（`_R`），右侧（`+X`）对应角色左脸（`_L`），并设为角色骨架子级随骨架变换移动；
- **零帧滞后同步**：`sync_picker_to_rig` 返回本帧变更的控制器覆写表，直接叠入同帧 `evaluate_rig`，消除时间轴播放时的 1 帧滞后；支持通过 **烘焙控制板到表情曲线** 批量写入 FCurve；
- **导出隔离**：`eiem_shape_animation.py`、`eiem_blender_addon.py` 与 `eiem_animation_mod.py` 均自动忽略带 `eiem_face_picker` 标记的对象，不会误入动画组或导出清单。

### 3.4 预设、动画与四种产出路径

| 产出路径 | 入口函数 / 面板操作 | 适用场景与特点 |
| --- | --- | --- |
| **1. 原生表情轨道（推荐）** | 保持 `rig["EFF 表情 · *"]` FCurve，按普通动画 Mod 导出 | 导出为 Format 3 `faceTracks`，体积最小，游戏内由原生 `SkeletalMorphCore` 求值；`shader_*` 控制器自动排除以免污染原生通道。 |
| **2. 骨骼 Pose Action 烘焙** | `bake_face_curves_to_bone_action` | 将表情曲线离线烘焙为面部骨骼 TRS 曲线（兼容 Blender 5.2 Slotted Action，支持合并进当前 Action），适合独立预览或跨骨架使用。 |
| **3. 隔离式网格形态键烘焙** | `bake_current_pose_to_shapekey` | 通过 `_isolated_face_bake_env` 临时屏蔽身体姿势、无关形态键和非 Armature 修改器，仅将纯面部变形烘焙为目标网格的独立 `ShapeKey`，结束后无损恢复场景。 |
| **4. 静态 INI `[Rule]` 规则** | `export_face_rule_ini` | 生成 `script_version=2` 的 `target = game.character.face` 规则块；严格校验 `match` / `when` 防换行与节注入、清洗 `rule_id`，并强制不超过 128 条单规则上限。 |

---

## 4. 游戏运行时表情链路与生命周期约束

主要源码：

- [eiem_entry_game_face_animation.h](../src/eiem_entry_game_face_animation.h)
- [eiem_entry_game_bone_animation.h](../src/eiem_entry_game_bone_animation.h)

运行时的核心不变量：

1. **贴近游戏原生接口**：角色面部动画与规则（`target.face.*`）直接接入游戏 `SkeletalMorphCore` 权重通道，不直接对非 Component 的 `SkeletalMorphCore` 误调需要 Component 的标记函数（避免空/非法对象解引用崩溃）。
2. **控制修订缓存**：`DynamicDirectFacePose` 记录 `cachedControlRev`（来自 `RuntimeControls::revision`），确保仅在控制值变化时刷新覆盖缓存。
3. **在途异步租约安全退休**：`NativeFacePresets::Request` 与 `PreviewFace::Request` 均带有 `retiring` 标记；处于失败或退休态的请求不再续期 `used`，轮询失败时释放句柄，且绝不在在途异步任务 `lease.done` 完成前提前销毁或抹除记录。

---

## 5. 自动化测试与验证边界

### 已通过的自动化回归

- **纯 Python / NumPy 单元测试**（[test_eiem_face_rig.py](../tools/Blender/test_eiem_face_rig.py)）：
  - 与独立 Maya 矩阵参考实现逐元素对比（误差 `< 1e-10`）；
  - 非单位 `basePoseConfig.scale` 缩放比例校验；
  - `Vector4` 材质默认值及真实 `generic__data_facemorph_avatar_car.json` 载荷解析；
  - 真实 `chen` 矫正形态键与 `endminf` 向量化评估耗时回归（`< 2.5 ms`）；
  - Unity Hermite / `"Infinity"` 阶跃曲线与乱序关键帧排序；
  - INI 规则 `rule_id` 清洗、`match`/`when` 注入拒绝及 `> 128` 通道数上限拒绝。
- **Blender 5.2 实机集成测试**（[test_eiem_face_rig_blender.py](../tools/Blender/test_eiem_face_rig_blender.py)）：
  - `EFFSOURCE/face/` 目录自动导入与 `require_match=True` 武器骨架拒绝；
  - 与旧 `eiem_vmd_face.sample_face` 逐骨 `matrix_basis` 一致性（误差 `< 1e-5`）；
  - 矫正形态键同步与 `ShaderNodeValue` 预览（且 `eiem_float._EmotionBlend` 序列化基线保持不变）；
  - 交互 L/R 镜像与时间轴不对称眨眼动画隔离；
  - 3D 控制板父子挂载、正面左右布局、零滞后动画播放、FCurve 烘焙及导出清单忽略；
  - 存在身体姿势与无关开启形态键时的隔离式网格 `ShapeKey` 烘焙与原状态无损还原；
  - `context=None` 场景下 UI 枚举回调安全。

### 仍需实机验收的边界

- 游戏实机中多角色连续切换、大招/剧情接管与 F10 热重载交错时的原生 `SkeletalMorphCore` 权重归还与材质情绪参数复位；
- 从游戏自定义 VFS `fileType=19` 数据流解析动态 `SkeletalMorphAnimSO` 的扩展支持（当前仅读取 `.ab` 内资产）。

# EFF MMD VMD 舞蹈动作转换实战教程与避坑手册

本教程面向希望将 **MMD（`.vmd`）舞蹈动作、镜头、表情、BGM 与手持道具** 转换成 **明日方舟：终末地 EFF Format 3（`script_version=3`）动作 Mod** 的作者与玩家。

> **为什么需要这份避坑教程？**  
> EFF 的 Blender 插件已经内置了一键导入 VMD 的基础入口，但 MMD 与终末地之间存在 **骨架比例剧变（Loli/Girl/Lady 前臂比差近 50%）、手臂/腿部 IK 体系、镜头极坐标与身高基准、合掌防穿模与手指姿态、手持道具黑影与动态换手、表情空控制过滤** 等一系列深坑。直接“一键傻瓜转”往往只能达到 60~70 分；按本文的流程与检查清单处理后，可以稳定做出**全干员/全 NPC/全外观 Mod 通用、1:1 复刻原版镜头与手部细节**的成品舞蹈 Mod。

---

## 一、两条路线怎么选？

| 使用场景 | 推荐路线 | 特点 |
|---|---|---|
| 单首舞蹈、想在 Blender 里边看边手修穿模、快速试验 | **路线 A：Blender 插件图形化一键导入 + 手修导出** | 可视化预览、可手动调帧并用「提取防穿模局部覆盖」生成轻量补丁 |
| 正式发布单人/多人（2P~7P）舞蹈、需要三/四体型全自动适配、1:1 无损原版 VMD 镜头曲线、折扇等复杂道具、多曲合集 | **路线 B：无头 Blender 批量转换流水线（CLI）** | 全自动输出 `Loli/Girl/Lady` 变体 + `camera.curve=1` 无损镜头 + `MMD-Core` 规范 `mod.ini` + 自动校验 |

---

## 二、准备环境与素材

### 1. 运行环境要求
- 游戏内安装 **`EFF >= v2.0.32`**（已包含无损原版 VMD 镜头曲线 `camera.curve=1`、`y_only` 多人身高缩放、实时镜距/机位高度微调、`parent_bone.N` 动态换手绑定、表情 `SkeletalMorphCore` 修复）。
- 游戏内安装并启用 **`EFF-Functions`**（至少包含）：
  - `EFF-Functions/MMD-Core`：全局提供 `Loli / Girl / Lady / Male` 体型自动识别、1~7 人通用舞台与选角池、快捷键（`End / Home / PgUp / PgDn`）和统一动作面板。**你的舞蹈 Mod 不需要重复写这些内容！**
  - `EFF-Functions/Skirt-Auxiliary`：全局裙摆防穿模辅助骨（解决蹲下、高抬腿时裙摆穿模）。
- 安装最新版 **EFF Blender 插件**（`tools/Blender`）。

### 2. 建议备齐的源素材
1. **角色动作 `.vmd`**（单人 1 个；多人按站位每人 1 个）。
2. **对应的源模型 `.pmx`**（**极其重要！** 先看 VMD 文件头里的模型名，尽量准备同系列 PMX，例如 Tda / YYB / Izumi / カスタム少女 / 零式，不要盲目靠默认 Tda 兜底）。
3. **目标终末地标准骨架 `.effres`**（建议至少准备三套，同体型角色骨架完全通用，误差 `< 1 mm`）：
   - `Rig_Loli`：如 `chr_0034_typhoea` / `chr_0028_wulfa`（`HeadY = 1.269 m`，前臂/上臂比 `FA/UA = 0.83`）
   - `Rig_Girl`：如 `chr_0003_endminf` / `chr_0005_chen`（`HeadY = 1.470 m`，`FA/UA = 1.19`）
   - `Rig_Lady`：如 `chr_0016_laevat` / `chr_0030_zhuangfy`（`HeadY = 1.553 m`，`FA/UA = 1.25`）
   - `Rig_Male`（可选；没有时可在 `[Variant*]` 中让 `profile.male` 回退到 `Lady`）
4. **镜头 `.vmd`**（可选）。
5. **音频 BGM**：建议先用 FFmpeg 转成 **无压缩 PCM `.wav`**（44.1 kHz 或 48 kHz），避免 MP3 帧头填充导致 26~50 ms 音画偏移。
6. **表情 Avatar JSON**（可选但强烈推荐，如 `girl__data_facemorph_avatar_endminf.json`，用于自动过滤终末地 0 骨骼空表情）。
7. **手持道具 `.pmx` + 道具 `.vmd`**（可选，如折扇、团扇、话筒）。

---

## 三、路线 A：Blender 插件内一键导入与手修流程

EFF Blender 插件（`tools/Blender/eiem_animation_ui.py` & `eiem_vmd_import.py`）已经在侧边栏「动画」面板内置了 **5 个 VMD 核心按钮**（首选第一个一键向导）：

1. **`一键导入 VMD 舞蹈`（`eiem.import_vmd_dance`，推荐首选！）**：
   - 在同一个弹窗内一次选择 **舞蹈 VMD + 源 PMX + 镜头 VMD + 伴奏音频 + 表情 Avatar JSON**；
   - 支持同时选中 `Loli / Girl / Lady` 多套骨架批量导入；
   - **已内置全部舞蹈防坑默认值**：`原地播放=关`、`腿/臂 IK=开`、`合掌掌面防穿与自动闭合拍手缝隙=开`、`镜头无损曲线 (camera.curve=1)=开`、`身高缩放=y_only`、`参考身高自动按源 PMX 头高或 Tda 1.2204m 计算`、`音频主时钟 + 静音游戏 BGM=开`、`整曲循环=关`；
   - 导入完成后自动弹出**体检提示**（如未填源 PMX 时直接提示 VMD 头部声明的模型名、水平走位幅度与略过轨道统计）。
2. **`导入 VMD 到游戏骨架`（`eiem.import_vmd`）**：单骨架精细导入（默认给原地循环动作准备，舞蹈用请关掉 `原地播放`）。
3. **`导入 VMD 镜头`（`eiem.import_vmd_camera`）**：单独导入镜头 VMD，已默认开启 **无损原版 VMD 曲线 (`camera.curve=1`) + `y_only` + 自动防裁头参考身高**；如果后续在 Blender 手修了相机曲线，只需在动画组镜头框里取消勾选「无损原版 VMD 曲线」即可改走手修采样导出。
4. **`批量多体型导入 VMD`（`eiem.batch_retarget_vmd`）**：同时选中多套体型骨架并带手臂外展/锁骨外展/骨盆高度补偿滑条批量导入。
5. **`提取防穿模局部覆盖`（`eiem.extract_overlay_action`）**：手修完局部穿模后，只导出被改过的几根骨骼作为轻量局部覆盖轨道。

### 关键操作步骤
1. **导入角色骨架**：用 EFF 插件导入 `Girl`（或同时选中 `Loli / Girl / Lady` 多套本地骨架）。
2. **点击「一键导入 VMD 舞蹈」（`eiem.import_vmd_dance`）**：
   - 选中舞蹈 `.vmd`，并在右侧面板按需填入 **`源模型 PMX`（强烈推荐）**、**`镜头 VMD`**、**`伴奏音频 WAV`** 与 **`表情 Avatar JSON`**；
   - 默认参数已是舞蹈最优值，直接确认导入并查看顶部状态栏的体检提示即可。
3. **预览与局部手修（核心提质步骤）**：
   - 重点拉时间轴检查：**合掌/拍手帧、双手交叉胸前、深蹲、转身、大幅度挥臂**。
   - 如果只有局部几段轻微穿模：复制一份原始 `Action` → 只手修那几段穿模骨骼 → 运行 **`提取防穿模局部覆盖`（`eiem.extract_overlay_action`）**，它会把你修改的骨骼单独提取成极小的局部覆盖 `Action`，可以配合 `[StageRule*]` 按体型定向叠加，不用整首重导出。
   - 如果想手修镜头运镜：在侧边栏镜头设置框里取消勾选 **`无损原版 VMD 曲线 (camera.curve=1)`** 后再编辑 Blender 相机曲线并导出。
4. **导出并整合 `mod.ini`**：按第六节模板接入 `EFF-Functions/MMD-Core`（若要一次打包多曲合集或复杂换手道具，请使用路线 B）。

---

## 四、路线 B：无头批量高质量转换流水线（正式发布推荐）

对于需要同时输出 **Loli / Girl / Lady 三体型**、**无损原版 VMD 镜头曲线（`camera.curve=1`）**、**多角色编舞** 与 **合集打包** 的正式舞蹈 Mod，直接使用 `tools/Blender` 里的无头转换管线：

- **标准单人/多曲清单批转**：`tools/Blender/convert_vmd_batch.py`
  ```bat
  blender.exe -b --factory-startup --python-exit-code 1 --python E:\vscode\EIEM\tools\Blender\convert_vmd_batch.py -- --manifest batch.json
  ```
- **复杂多角色 / 镜头 / 音频 / 道具全功能合集批转**：参考 `tools/Blender/batch_convert_vmd_collection.py` 与 `tools/Blender/eiem_vmd_import.py` 中的 `build_vmd_camera_curve_clip()`。

无头管线的三大核心优势：
1. **自动启用全部最新重定向修正**：源 PMX 全阶段求值（含 `付与親` 与 Arm/Leg IK）+ `Bip001_Spine1` 脊柱分摊 + 终末地原生扭转骨 + 手指共轭旋转 + 地标加权 Arm IK + 掌面合掌防穿模（不畸变手指）。
2. **无损原版 VMD 镜头曲线（`EFF_CAMERA_VMD_CURVES/1` + `camera.curve=1`）**：把 VMD 原始关键帧、6 通道三次贝塞尔曲线、极坐标和 1 帧硬切原封不动交给 `eff.dll` 在游戏实时帧率（120/144/240 FPS）下解析，文件只有几 KB 且**零切镜拖影**。
3. **自动调用 `EFF_AuthorAssets_ValidateManifestW` 做清单校验**：打包前直接拦截所有语法错误或路径缺失。

---

## 五、我们踩过的十大坑与实测解法

### 坑 1：不给源 PMX，直接走默认 Tda 骨架
- **现象**：导入后所有角色莫名向前驼背 8°~10°，肩膀耸起或下垂过度，手碰不到胸/脸。
- **根因**：不同 MMD 模型的静态 Rest Pose 差异极大（例如 Tda `Spine2` 倾角 2.5° 而 Izumi 为 10.3°；锁骨角 Tda 为 `-14.4°` 而 SHK Haku 为 `+13.7°`；上臂下垂角 カスタム少女 为 `28.7°` 而终末地三体型高达 `48°~49°`）。
- **解法**：读取 VMD 头部的模型名，**必须传入真实对应的 `.pmx`**，让 `eiem_pmx_skeleton.py` 按 PMX 2.0/2.1 真实变形顺序 `(after_physics, deform_layer, bone_index)` 完整求解 `付与親`（如 `肩C = -肩P`）、`上半身3` 与 IK。

### 坑 2：只解腿部 IK，漏掉手臂 IK 和脚尖扩展骨
- **现象**：部分 MMD 动作手臂完全不动或飞到奇怪位置，或者踮脚动作脚背绷不直。
- **根因**：很多动作（尤其是带互动或精细手位动作）靠 `左腕IK / 右腕IK / IKLeftArm / IKRightArm / 左手首IK / 左ひじIK` 驱动手臂，FK 轨道几乎是空的；另有不少动作使用 `左足先EX / 右足先EX` 控制脚尖。
- **解法**：保持 `bake_ik=True` 且 `bake_arm_ik=True`（并传 `source_pmx`），同时保留 `Toe0` 相对 `Foot` 的原始形态与 `IK 开关跳变帧` 保护采样（`frame - 0.01` 与 `frame`）。

### 坑 3：终末地三体型前臂长度差近 50%，导致合掌穿模、悬空或手指变形抖动
- **现象**：
  - Girl（`FA/UA = 1.19`）和 Lady（`FA/UA = 1.25`）前臂比上臂长 19%~25%，拍手、合掌、双手交叉时手掌互相捅穿 4~10 cm；
  - Loli（`FA/UA = 0.83`）前臂短，同样动作合掌留出大缝；
  - **更隐蔽的二次坑**：如果粗暴按手腕距离推开或在后处理里硬拧手指角度，会导致**双手接触时剧烈抖动、手指姿态彻底畸变**！
- **解法**：使用 `eiem_vmd_retarget.py` 最新已验证方案：
  1. 开启 `preserve_hand_contact=True`、`landmark_arm_ik=True`、`close_facing_claps=True`、`conjugate_fingers=True`；
  2. 基于终末地真实手掌厚度（`measure_endfield_hand_thickness`）与掌面法向做**单次平滑 1×1 掌板防穿（Palm-Slab Clearance）**，再过**单次按帧间隔缩放的限速 EMA 平滑**；
  3. **绝不在后处理中直接篡改 `Finger*` 骨骼旋转**，只通过 2-Bone Arm IK 调整手腕中心目标，手指姿态完全交由 `conjugate_fingers=True` 忠实还原。

### 坑 4：手臂扭转骨名不对，手腕/手肘“拧麻花”
- **现象**：大臂或前臂旋转超过 90° 时，袖口/手腕处网格塌陷缩口。
- **根因**：终末地真实扭转骨名是 **`Bip001_LUpArmTwist` / `LUpArmTwist1`** 和 **`Bip001_L_ForeTwist` / `L_ForeTwist1`**（以及 `R` 侧），而不是旧版脚本里的 `*_SP_twist_1/2`。
- **解法**：确认 `use_endfield_twist=True`，由轴向 Swing-Twist 自动把 `腕捩 / 手捩` 分摊到真实扭转骨；同时保持 `split_spine1=True` 激活 `Bip001_Spine1`，消除腰部生硬折角。

### 坑 5：忘了关闭 `in_place`，或者盲目开启 `foot_ground_clamp`
- **现象**：单人走位舞角色像在跑步机上原地踏步，多人舞（如桃源恋歌 3P、随性慈悲 5P）所有人叠在一起或阵型错乱。
- **根因**：Blender 插件 UI 的 `原地播放 (in_place)` 默认是勾选的。
- **解法**：**所有舞台舞蹈必须设置 `in_place=False`**！另外，如果导出 Unity 四元数前忘了做相邻帧半球连续性修正（`dot(q_prev, q_cur) < 0` 取反），ACL 压缩会产生 1 帧 360° 甩肢爆闪——务必保证经过统一导出器处理。

### 坑 6：VMD 镜头裁头、看不全全身、硬切拖影、多人阵型被缩放搞歪
- **现象**：直接按 `0.08` 比例导入 MMD 镜头，进游戏发现镜头只照到 Girl/Lady 胸口、头被切掉，或者角色太近根本看不全全身动作；换 Loli 又太远；遇到 1 帧硬切镜头会高速横甩一下。
- **根因**：
  1. MMD 标准 Tda 头高约 `15.255 × 0.08 = 1.2204 m`，而终末地 Girl 为 `1.470 m`、Lady 为 `1.553 m`、男干员约 `1.70 m`——高出 25~50 cm！
  2. 如果只做 `uniform` 等比缩放，多人舞蹈（3P/5P）的水平 X/Z 目标位置也会被放大，导致镜位偏移阵型中心。
  3. 常规 30/60 fps 烘焙采样极易破坏 1 帧硬切和极坐标弧线。
- **解法（黄金四件套）**：
  1. 导出无损 VMD 曲线：**`camera.curve=1`**（`EFF_CAMERA_VMD_CURVES/1`）；
  2. 固定舞台空间：**`camera.space=stage`**；
  3. 设置参考头高：**`camera.height_ref=1.2204`**（公式 = `源模型头高_MMD单位 × curve.scale`，游戏运行时会自动按 `当前主角色头高 / height_ref` 等比缩放垂直机位与极坐标镜距）；
  4. 多人/通用舞蹈一律设为 **`camera.height_scale_mode=y_only`**（只缩放垂直 Y 高度和镜距 `sd`，保持水平 X/Z 舞台构图完全不跑偏）；
  5. 若使用 Blender 相机导出，切记 VMD FOV 是**垂直视场角（`sensor_fit='VERTICAL'`）**，不要误当水平 FOV。玩家在游戏内面板还随时可以用「镜距倍率 / 机位高度偏移」微调。

### 坑 7：折扇/团扇等手持道具出现大块黑影或杂物网格
- **现象**：折扇一面正常、另一面或扇折处一片漆黑，甚至飘出日文说明牌（如 `零式舞扇1.3_漆.pmx` 里的 `読んだら消してね素材`）。
- **根因**：
  1. MMD 道具经常把正反两面网格完全重合叠在一起（零厚度双面重叠面），进终末地延迟渲染/NPR 着色器必然产生法线冲突与自阴影黑块；
  2. 误借用了角色**皮肤材质**模板，或保留了角色自带的凹凸/阴影贴图。
- **解法**：
  1. 导出 PMX 前剔除作者隐藏/说明材质；
  2. **正反面图案不同时**（如千盏漆扇）：拆成独立网格与材质（`Front` / `Back`），保证法线各自朝外且无共面重叠，设置 **`_Cull=2`**（背面剔除）；**单层无重叠薄面**（如单面团扇）才用 **`_Cull=0`**；
  3. 借用游戏**非皮肤布料/道具材质**（如 `M_npc_major_chenpast_cloth_01`），强制配中性平坦法线 `(128,128,0,255)` + `_BumpScale=0` + 纯净粗糙度图 + 纯黑自发光 + `_EnableOutlineMask=0` + `_DisableRainEffectOnMaterial=0`（还能正常淋雨！）。

### 坑 8：转扇子、换手动作中，折扇漂浮脱手
- **现象**：寄明月、千盏等舞蹈里快速转扇或左右手交接时，扇子明显浮在手外几厘米，换个 Loli/Lady 体型脱手更严重。
- **根因**：把道具按世界/舞台坐标烘焙，没有强绑定到当前持扇的那根手骨上；换体型后手腕轨迹差 8+ cm，世界坐标必然脱节。
- **解法**：
  1. 分别针对 `Loli / Girl / Lady` 三套骨骼，把道具每帧烘焙到**当前握持手骨的局部坐标系**；
  2. 在道具 `[Animation*]` 中用 **`parent_bone.N=<秒数>:<骨骼名>`** 声明中途换手/指尖转扇，例如寄明月：
     ```ini
     parent_bone.0=0:Bip001_R_Hand
     parent_bone.1=103.3:Bip001_L_Hand
     parent_bone.2=105.6:Bip001_R_Finger12
     parent_bone.3=112.333333:Bip001_R_Hand
     ```
  3. 在 `[Timeline*]` 中默认绑定 Girl 扇子轨道，再用 `[StageRule*]` 按主角色体型切换 Loli/Lady 扇子轨道（`when=ActorSlotDanceLead.profile == "loli"` → `overlay=...`，`blend=override`），实现三体型 0 mm 强绑定！

### 坑 9：表情不动、嘴型炸裂或旧版 DLL 崩游戏
- **现象**：舞蹈全程面瘫、张嘴时下巴脱臼，或在 `EFF v2.0.30` 触发游戏崩溃。
- **根因**：
  1. 终末地很多角色 Avatar 里虽然列了表情名（如 `mouth_laugh_a` 在 47/74 个角色上），但内部是 **0 骨骼空控制（NO-OP）**；
  2. MMD 经常同时叠多个口型/眼型（`あ` + `笑い`），不归一化会超 1.0 叠加爆炸；
  3. 忘了导出 `両目/左目/右目` 眼球注视，导致眼神呆滞不看镜头。
- **解法**：转换时务必传入 `avatar_path`（自动跳过 0 骨骼空控制并走 `vmd_face_map.json` 备选链），保持互斥归一化与眼球轨道采样，并要求用户使用 **`EFF >= v2.0.32`**（已修复 `SkeletalMorphCore` 崩溃）。

### 坑 10：音画不同步、裙摆穿模、打包忘删 `state.ini`
- **音画同步**：音频转 `.wav`，`[Audio*]` 写 `mute_game_bgm=1`，`[Timeline*]` 务必写 **`master=Audio<Id>`** 锁死音频主时钟；整首舞建议 `loop=0`。
- **裙摆穿模**：**不要**靠改大腿动作躲穿模！保持动作原味，让用户开启 **`EFF-Functions/Skirt-Auxiliary`** 即可自动处理全角色裙摆碰撞与辅助骨。
- **清理与打包**：发布压缩包前**务必剔除所有 `state.ini`**（含 `props/*/` 子目录），并且**不要**在舞蹈包里重复塞 `MMD-Core` 或个人 `eff.ini`。

---

## 六、标准 Format 3 舞蹈 `mod.ini` 精简模板

只要用户装了 `EFF-Functions/MMD-Core`，你的舞蹈 `mod.ini` 不需要写任何体型识别规则、干员池、快捷键或动作总面板 UI，只需声明骨架、动画、镜头、音频、舞台、变体和时间轴：

```ini
[Mod]
format=3
id=MyDancePack
type=logic
controls=ini
assembly_version=1
key_switch_enabled=1
script_version=3

[Constants]
persist $anim_speed_MySong_Lead_Girl=1
persist $anim_speed_MySong_Lead_Lady=1
persist $anim_speed_MySong_Lead_Loli=1
persist $anim_speed_CamMySong=1

[SkeletonRig_Loli]
type=skeleton
path=skeletons/Rig_Loli.effres

[SkeletonRig_Girl]
type=skeleton
path=skeletons/Rig_Girl.effres

[SkeletonRig_Lady]
type=skeleton
path=skeletons/Rig_Lady.effres

; --- 角色动画（Loli / Girl / Lady 各一份） ---
[ResourceSamples_MySong_Lead_Girl]
type=animation-samples
path=animations/MySong_Lead_(Girl).effanim

[AnimationMySong_Lead_Girl]
label=MySong 主舞 (Girl)
duration=180.0
speed_variable=$anim_speed_MySong_Lead_Girl
speed=1
loop=0
autoplay=0
sample_rate=60
clock=clip
samples=ResourceSamples_MySong_Lead_Girl

; （同理声明 Lady 与 Loli 动画节）

; --- 无损原版 VMD 镜头曲线 ---
[ResourceSamples_CamMySong]
type=animation-samples
path=animations/MySong_镜头.effanim

[AnimationCamMySong]
label=MySong 镜头
duration=180.0
speed_variable=$anim_speed_CamMySong
speed=1
loop=0
autoplay=0
sample_rate=60
camera.curve=1
camera.space=stage
camera.height_ref=1.2204
camera.height_scale_mode=y_only
samples=ResourceSamples_CamMySong

; --- 伴奏音频 ---
[ResourceAudioMySong]
type=audio
path=audio/MySong_BGM.wav

[AudioMySong]
resource=ResourceAudioMySong
label=MySong BGM
duration=180.0
volume=0.9
loop=0
autoplay=0
mute_game_bgm=1

; --- 舞台与合集归组（collection=舞蹈 自动汇总到统一舞蹈合集） ---
[ActorSlotDanceLead]
label=主舞（女干员优先 / 可任选）
role=actor
default=game:chr_0003_endminf
visible=1
allow_squad=true
allow_game=true

[StageDanceSolo]
label=舞蹈单人舞台
collection=舞蹈
mode=replace
anchor=latched
gizmo=true
gizmo_axes=true
auto_gizmo=auto
placement_preview=auto
ground_snap=true
max_groups=12
slots=ActorSlotDanceLead

; 多人舞可直接复用 MMD-Core 全局槽位：
; slots=ActorSlotCenter, ActorSlotPartner
; slots=ActorSlotCenter, ActorSlotLeft, ActorSlotRight
; slots=ActorSlotCenter, ActorSlotLeft, ActorSlotRight, ActorSlotBackLeft, ActorSlotBackRight

[VariantMySong_Lead]
default=MySong_Lead_Girl
profile.loli=MySong_Lead_Loli
profile.lady=MySong_Lead_Lady
profile.male=MySong_Lead_Lady

[TimelineMySong]
label=我的第一支舞
stage=StageDanceSolo
slot.ActorSlotDanceLead=VariantMySong_Lead
clips=CamMySong, AudioMySong
master=AudioMySong
loop=0
```

---

## 七、发布前 5 步验收清单

1. **清单校验**：确认 `mod.ini` 所有相对路径文件存在，并通过 `EFF_AuthorAssets_ValidateManifestW` 校验（0 报错）。
2. **三体型实测（游戏内 `F10` 热重载）**：分别切换 **Loli（如提弗洛斯 / 洛茜）**、**Girl（如管理员（女）/ 陈千语）**、**Lady（如莱万汀 / 庄方宜）** 试跳完整一遍。
3. **关键帧盯防**：重点看拍手/合掌帧（有无穿模或手指抖动）、深蹲帧（裙摆与脚底）、1 帧切镜（有无甩屏）、转扇/换手瞬间（有无脱手或黑影）。
4. **双模式与日志检查**：测试 **替换模式** 和 **自由模式（3D 坐标轴摆放）**，检查 `plugin/eff_log.txt` 无 `[ERROR]` / `[CAMERA-ANIMATION-GAP]`。
5. **干净打包**：删除所有 `state.ini`，打成 ZIP 后验证 CRC 完整性，并在发帖说明中提示前置依赖 `EFF >= v2.0.32` + `EFF-Functions`。

---

## 八、附：Blender 插件内置能力状态与后续扩展方向

当前新版 `tools/Blender` 插件已经内置落地：
- ✅ **「一键导入 VMD 舞蹈」（`eiem.import_vmd_dance`）**：同弹窗挂载源 PMX + 镜头 + 音频 + Avatar，默认舞蹈最优防坑配置（`in_place=False`、`close_facing_claps=True`、自动体检提示）。
- ✅ **无损原版 VMD 镜头曲线导出**：UI 与导出器已完整支持 `camera.curve=1` + `camera.height_scale_mode=y_only` + 按源 PMX 头高自动计算 `camera.height_ref`（支持随时切回 Blender 采样手修）。
- ✅ **多体型批量导入与防穿模局部覆盖提取**：`eiem.batch_retarget_vmd`（含手臂/锁骨外展补偿与合掌防穿开关）+ `eiem.extract_overlay_action`。

后续如果继续深化插件的“零手写 INI 全自动打包”体验，可按需追加两项扩展：
1. **内置三体型自动套骨架直接输出 `Format 3` 完整目录向导**（无需先手动在场景导入 3 个角色，直接读取本地 `Loli/Girl/Lady` 参考 `.effres` 输出继承 `MMD-Core` 的成品文件夹）。
2. **道具一键打包与 `parent_bone.N` 时间轴换手标记器**（自动检测 PMX 重叠面/隐藏材质并生成换手关键帧声明）。

> **AI 辅助转换提示**：如果你使用支持 Workspace Skills 的 AI 编程助手（如 Antigravity），本仓库已同步内置 [eff-vmd-dance-conversion Skill](../.agents/skills/eff-vmd-dance-conversion/SKILL.md)，直接把 VMD / PMX / WAV 路径交给助手即可按整套规范自动完成检查、批转、修坑与打包。

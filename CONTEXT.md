# EFF 领域模型

本页只记录当前约束和领域语言。2026-11-12 整理前的完整工作日志、旧方案及部署记录保存在 [历史快照](docs/archive/snapshots/context-before-20261112.md)。日期报告是对应源码/构建的证据，不自动代表当前实机验收。

## 当前权威

- [ADR-0001](docs/adr/0001-authoritative-mod-directory.md)：Mod 目录权威、游戏请求驱动的资源准备。
- [ADR-0002](docs/adr/0002-runtime-resource-files.md)、[INI 装配](docs/format3-ini-assembly.md)、[INI 规则语法](docs/ini-rule-syntax.md)：Format 3 资源、来源、`script_version=2` 规则与绑定。
- [INI 控制程序](docs/ini-control-program.md)：变量、表达式、动作、按键和 Ins 面板共用执行层。
- [表情系统与控制](docs/facial-expression-rig-and-control.md)、[VMD 舞蹈动作转换](docs/vmd-dance-conversion-guide.md)：终末地 `SkeletalMorph` 表情链路与 MMD 动作制作规范。
- [四仓库边界](docs/repository-architecture.md)、[代码导航](docs/code-architecture.md)、[发布与固定本机部署](docs/release-management.md)。

## 核心对象

- **逻辑资源身份**：当前游戏的规范逻辑路径与资产名。CAB、PathID、旧内容哈希和源包位置不是作者修改目标时的永久身份。
- **作者 Mod / 安装实例**：作者 ID 标识可复用内容；安装目录标识一次安装。同一 Mod 可安装多份、命中不同目标，各自保有控制状态。
- **Replace / Part / Resource**：Replace 命中游戏 Mesh；Part 装配作者 Mesh、材质槽和附属关系；Resource 声明独立文件。多个目标/Part 可以复用相同只读资源。
- **原生来源 / 作者修改**：保留游戏原资源作模板，只替换明确声明的内容。未声明作者材质的 Part 保留当前命中 PFB 自己的材质。
- **Owner / 代际**：世界、UI 等真实游戏实例拥有活动资源；F10 发布新声明/资源代际，并通过游戏生命周期刷新相关实例。旧代资源的退休由真实使用者决定。
- **作者特效资源集合**：从当前或选中特效表现可达的作者 Material、Mesh、Texture，与其游戏逻辑引用。复制和导出共用可达性规则；历史资源、离线预览目录和解包缓存不代替该集合。

2026-11-15 特效装配已接入普通 Mesh/Material/DDS 与共享资源生命周期：新导出采用 `AttachEffect` / `ReplaceEffect` 关系块，不在资源里固定用途；公共资源名与 INI 不暴露 CAB、PathID、偏移或哈希。旧包保持读取兼容。0.50.26 已安装并在当前 Blender 热重载，生产 DLL 与 AnimeStudio 已部署固定本机目录；真实工程导出、独立 DDS/材质往返和运行时资源装配通过。新链路尚未实机画面/F10/长期内存验收，详见[特效资源装配审查](docs/effect-resource-architecture-audit-20261115.md)。

## 固定约束

1. `mod.ini` 是资源位置、装配关系和控制逻辑的核心，不要求用户维护生成缓存、消费者清单或哈希文件名。
2. DDS 是纹理像素来源；新导出通过 INI 声明 Texture2D 的游戏逻辑来源及采样参数，不要求每张 DDS 旁再有 `.effres`。已有 scaffold/控制资源兼容读取，不能因名称旧就删除兼容实现。
3. 几何、物理、数值动画样本及原生特效包各自独立；不把二进制采样值塞进 INI。动画复用统一播放/控制链路，按实际 owner 延后加载并共享只读样本。
4. 游戏的资源由游戏管理，作者资源由 Mod 管理。运行时按命中准备，不在启动/F10 全量预载所有 Mod；不扫描场景按同名骨骼猜绑定。
5. 常态 Mesh 挂载特效与按逻辑路径替换原游戏特效是两种明确模式。后者影响该资源的所有调用；前者归属指定 Mesh/实例。
6. 特效编辑遵循原 GameObject、组件、ParticleSystem Module 和 PPtr 结构。Billboard 是 Renderer 模式；材质/贴图引用留在真实引用字段下，不伪造每个模块的逻辑路径。
7. Blender 使用可视控件，内部生成变量与 INI；不要求用户手写脚本或手工建立参数。未覆盖的可视编辑能力必须明确说明。
8. 全部开发在四仓库 `main`，不另开分支/worktree。每次部署到固定本机目录并核对摘要；本机领先或等于远程。提交、推送、发布只按用户授权执行。

## 当前实现与未验收边界

- **2026-12-19 全量资产调研、物理/交互/渲染全面审查与修复（`EFF v2.0.35`）**：
  - **UIModels 与自定义物理边界（Issue #29）**：基于全角色 148 份 `postmodel`/`uimodel` 与 120 份 NPC 解包及 `GameAssembly.dll` 反汇编确认 38/38 `uimodel` 均采用 `MagicaBoneCloth` 与 `Normal (0)` `Animator`。UI 预览原版物理继续完全交由游戏管理；EFF 自建 `type=physics`（`__EFF_*`）与 `[ClothProfile]` 在 `Preview` 下统一切至 `Unscaled (2)`、跳过游戏归零曲线并保留序列化权重与 `blendWeight`，正确解构 `CheckSliderSerializeData` 关闭距离裁剪，支持 `[ClothProfile]` 自动/显式多级骨链（`chain=true` / `chain_depth` / 父子合并）与下游飘带固定根回写标志剥离（实机日志已确认决 `chr_0032_lizhiyan` 乳摇及 4 条下游飘带、2 组作者物理组件零错误生效，4884 帧总开销 `< 0.5 ms`）。
  - **骨骼约束、鼠标交互与渲染合成器**：修复 `overflowBones` 扩容悬垂改用 `std::deque`、双求解器逐节点协调与 `globalBonePoseNonCustomRevision` 去抖；加固 `[Interact*]`/`[Spring*]` 缩放、离屏相机过滤与 F10/F11 状态清理；加固冲刺材质替换/隐身与非切换 `sourceMaterials[0]` 自愈；修复 Blender 真实嵌套 `source/manifest.json` 槽位解析与表面翻转队列推导。

- **2026-12-17 全面代码审查、表情链路与热重载加固（`EFF v2.0.33` / `EFF Blender v0.50.44`）**：
  - **运行时与 F10**：修复 `v2.0.28` 引入的旧快照删改文件抛异常导致 F10 拒绝整包回归（上一代快照探测统一改为不抛异常的 `TryFileFingerprint()` / `FileMatchesFingerprint()`）；补齐复用 `Catalog` 时 `PrepareForReuse()` 驱逐借用贴图与清除失败动画缓存、`FileFingerprints()`/`ControlOnlyFiles()` 覆盖 `[CustomGUI]` 脚本、工作线程 `ThreadJoinGuard` 异常安全、`dds_digest_v2.cache` 魔数/PID 原子写盘与 `directLease_` 读取前 `VerifyStable()`、全局快捷键规则 `EiemShortcutOverlapsGlobal()` 在 `Prepare`/`FindGlobalShortcutConflicts`/独立特效间完全统一，以及 `NativeFacePresets` / `PreviewFace` 在途异步租约安全退休。
  - **Ins ImGui 面板**：确认为早期历史构建遗漏 `DrawCameraTuningControls` 的 `PushID` 导致 ID 冲突弹窗；现已在 `SliderWithNumber` 防御性压入 `action`/`name` ID、补齐 `DrawStandaloneClipControls`/`DrawFreeStageWorkspace` 的 `PushID`，并在生产构建关闭 `io.ConfigDebugHighlightIdConflicts`（`EIEM_PANEL_TEST` 回归仍保持开启）。
  - **Blender 与 AnimeStudio 表情链路**：完整落地 `EFFSOURCE/face/` 自动导出、参数化表情导出、Blender 5.2 NumPy 实时面部解算（含 Vector4 Shader 参数与非单位基础缩放）、零 Driver 3D 表情控制板（正面 L/R 对齐、父子跟随、零帧滞后、导出忽略）、隔离式形态键烘焙与 `<= 128` INI `[Rule]` 安全导出；同时修复 `EFFMESH` v7 压缩解压边界校验、ACL 标量精度上限（`0.002`）、`type_tree.fixed_stride` 对齐校验及打包器 AST 依赖闭包检查。详见 [表情系统文档](docs/facial-expression-rig-and-control.md) 与 [测试入口](docs/hot-reload-testing.md)。
  - **自动化验证与实机边界**：`build.bat` 8-TU 生产 DLL + `verify_production_dll.py`、`control_panel_smoke`（25 项）、`demand_generation_diff_smoke`、`demand_resource_regressions`（7 项）、`nativepack`（80 项）、Blender 纯 Python（296 项）及 Blender 5.2 实机测试（面部/动画 UI/注册 3 轮重载/VMD 重定向）、AnimeStudio `.NET 9 + .NET 10` 构建与 4 套回归（126+ 断言）全部通过。离线验证不替代实机多场景长测（大世界/帝江号/连续 F10/长时内存与显存回收、实机剧情与大招表情交接）；历史 15 份旧 smoke 脚本因未同步新架构签名已标注漂移状态，不作当前门禁依据。

- 2026-11-18 F10 资源代际复用与退休记录已接入生产入口。无资源变化时保留现有代际及 Catalog，仍发布控制并重试先前失败的路径。依赖就绪状态随共享输入驱逐，最后持有者释放的回归通过。实机确认禁用、启用及修改网格可原地刷新，观察到旧模型的游戏依赖引用释放。无变更代际复用由自动回归覆盖，真实旧代际最终回收与长时间驻留仍待测量。以下日期记录保留当时构建的状态。

- 2026-11-17 六字节对照在 PID 11036 再次出现相同七次脚本布局错误与最终越界，17:11:50 已回滚。随后完整从源码撤回 `GetEnabled` 的 Capture-scope 判断，重建 `3515eb5c…`：全文件仅构建时间、PE/debug 时间戳和 PDB age 与可用生产基线不同，机器码、TLS、数据、unwind、资源、重定位逐字节一致。生产隔离和两套运行库下实际加载通过，17:17 已事务部署固定 `plugin/eff.dll` 并核对摘要，Mod/INI/协议未改；当前等待完整撤回后同一 NPC/世界场景的加载结果，人物残影缺失仍保留，不是最终修复。若同代码仍失败，须复核当前输入/场景与依赖就绪顺序，不据此继续猜改脚本。证据为 `diagnostics/afterimage-cold-start-20261117-111310/source-control/`，详见[差异对照](docs/character-afterimage-diagnosis-20261117.md)。

- 2026-11-17 原生文件入口对照在 PID 32720 仍复现七次缺 MonoScript 与实例化越界，16:26 已恢复用户确认可进入场景的生产基线 `5c8ee8b8…`，固定安装摘要再次核对一致。九份 lx 材质及作者纹理按当前游戏来源重放后的直接引用/预加载项全部解析为 Material、Shader、Texture2D，无角色或脚本对象；这降低材质携带无关 PFB 预加载对象的嫌疑，不能证明原生加载时序正确。原 22 份提交快照只含版本化根输入，不含独立材质。首次脚本缺对象的具体插件根因与残影修复仍未验收；不把更换入口或保留脚本字节视为解决。见[最新诊断状态](docs/character-afterimage-diagnosis-20261117.md)。

- 2026-11-17 15:49 首次绑定观察版再次闪退，已取得未截断的 250 事件/16 次绑定：世界角色的六个 SphereCollider 与一个 EmotionShaderSyncMono 首次绑定缺 MonoScript 对象，稍后 NPC 的相同脚本 ID 绑定成功；最终实例化时源/目标脚本布局不一致。正常的显式 class 绑定已从缺对象分类中排除；完成日志来自请求轮询，不代表实际建好 Bundle 的精确时刻。16:21 已部署原生文件入口单变量对照 `e834a75c…`，只改变同字节世界根输入的提交入口，保留原依赖/游戏代理和残影代码；字节/文件持有退休、捕获桥接与两套运行库加载通过，等待实机首次绑定判据。原可进入同场景生产基线 `5c8ee8b8…` 回滚副本仍已核验。当前是诊断构建，尚未修复根因，不可发布；不再采大块堆或改脚本元数据。见[残影与崩溃诊断](docs/character-afterimage-diagnosis-20261117.md)。

- 2026-11-17 14:34 外部脚本延后绑定候选实机失败：PID 44004 保留原七次脚本布局错误与实例化越界，并新增 14 次递归序列化错误。该候选已从源代码撤回；14:41 安装恢复为用户此前确认能进入同场景的生产基线 `5c8ee8b8…`，不是本轮根因修复。PID 38276 的约 5.73 GB 堆快照及 22 份提交输入足够继续离线核查，暂不重复索要同类采集。当前优先检查首次脚本初始化、依赖时序和加载重入，保留按命中 Mesh 改写 PFB、由游戏创建 NPC/世界/UI 实例的架构；残影和 F10 画面仍未完成验收，不可发布。完整证据见[残影与崩溃诊断](docs/character-afterimage-diagnosis-20261117.md)。

- 2026-11-17 lx 人物普攻残影冷启动缺失已定位到 Capture 的 LOD 可见性查询冲突：现场人物 Capture 与真实骨骼就绪均成功，但作者隐藏衣物的 GetEnabled 被虚拟为原生启用意图，导致游戏因 isVisible=false 拒绝整组 LOD。实际 Capture/GetEnabled 调用边界 RED→GREEN；捕获 scope 内读取实际渲染状态，普通模型显隐保存/恢复继续保留原生意图。lx 实际 Format 3 Catalog 的 17 部件/34 实例回归、生产隔离及两套运行库下实际加载通过，12:00 已部署并核对生产 DLL，画面尚未验收。随后 PID 11680 在加载角色、尚未普攻时重复实例序列化断言，生产版没有观察代码，当前不可视为可发布。已确认正在实例化 wulfa postmodel；此前先有 6 次 56 字节及 1 次 64 字节脚本布局错误。当前原版 VFS 的 44 个组件脚本引用及 12 个脚本对象只读核验通过，错误数量与球形骨骼碰撞组件/EmotionShaderSyncMono 相符，修改输入与依赖生命周期仍待查。临时观察源码/构建入口已撤除，未增加游戏钩子，不归为已确认内存耗尽，见[残影诊断](docs/character-afterimage-diagnosis-20261117.md)。

- 2026-11-17 用户复现 F10 后 UI 更新、大世界未更新且普攻后持续异常。已修正仅武器变化遗漏其原生角色 owner、脱离层级武器被独立重建、已卸载历史 Prefab 代理误挡刷新，以及采集异常时跳过下一 owner。定向 RED→GREEN、完整资源/特效回归与生产加载检查通过，11:03 已部署生产 DLL；实机 F10/普攻画面仍待用户复测，见 [F10 武器归属修正](docs/f10-world-weapon-owner-fix-20261117.md)。

- 2026-11-17 冷加载来源发现已改为实际请求与已知目标输入起步、沿原生 Mesh/层级/嵌套 Prefab 引用追踪。替换与挂载来源核验共用遍历，不再把整组原生依赖逐一解析成 Mesh 候选；代际只缓存引用关系，部分失败不形成完整负命中。本地/跨包目标及三轮删除恢复、精确挂载证明、随机读取、完整热重载/入口/特效回归通过；同 10 Mod 场景的实际提速尚待实机复测，详见[来源发现修正](docs/cold-load-discovery-fix-20261117.md)。

- Format 3 是正式运行/作者路径；Format 2 由 Manager 单次迁移，DLL 不恢复旧运行时后端。当前状态见 [实现状态](docs/format3-transition-status.md)。
- 武器目标重定向、目录副本隔离与内嵌资源定位见 [武器重定向](docs/weapon-retargeting.md)。
- 控制提交、资源租约、Manager 离线索引和 Blender 往返的最新源码验证见 [架构修复](docs/architecture-repairs-20261112.md)。
- lino 模板、原生特效结构面板及本机部署见 [特效记录](docs/effect-native-structure-20261112.md)。跨来源游戏资源的逻辑 Prefab 依赖租约已补齐并离线验证，见 [特效游戏依赖](docs/effect-game-dependencies-20261114.md)；实机粒子显示、任意资源来源发现及跨游戏更新 PPtr 重定位仍未验收，离线/UI 验证不等于游戏内效果验收。
- 2026-11-13 动画方向调整为统一原生 AnimationClip：Transform、形态键、材质参数共用原生求值，EFF 保留统一控制与生命周期。04:30 实机已通过同一混合 Clip 的五点采样、已覆盖双实例/共享材质隔离及清理；Blender 编辑往返、真实 Mod 装配、连续播放控制及热重载生产迁移仍未完成，见 [原生动画验证](docs/native-animation-clip-validation.md)。不能把当前保留的逐轨道执行器当成最终架构，也不能将隔离探针通过写成完整动画功能已完成。
- 作者 Empty 挂点已接通 Mesh/基础骨骼选择、父级依赖自动导出、统一动画组、独立原生 Clip、作者往返和运行时共享/退休；真实 lino 特效包已通过生产 Catalog 装配检查，新挂点尚待实机验收，见 [作者特效挂点](docs/author-effect-mounts.md)。
- “覆盖全部 LOD”现同时导出精确目标 LOD 消费者；无骨骼挂点在 LOD 分支外建立带完整来源 TRS 的稳定基准，保留 Empty/Clip 路径并共用一次播放。四级 LOD、仅远 LOD、显隐、热重载、动画路径和释放已离线验证；实机切换尚待验收，见 [特效依赖与 LOD 挂点](docs/effect-game-dependencies-20261114.md)。
- 2026-11-14 静态武器特效补齐 Mesh/Transform 不同基的 +90° X 桥接，来源/全部 LOD、Empty 和非均匀缩放通过离线轴向回归。方框贴图与独立单 Mesh 自旋已保存场景并导出到 `mods/lizi`，真实 Mod 导入/保存/重开/再导出通过；0.50.14 已安装并核对 64 个包内文件。用户随后反馈柔光仍规则、方框不可见，确认轴向测试误从旧工程重新导出了旧柔光参数，已局部合回随机重建并逐字段核对实际原生对象。方框纠正 Sphere→Circle，并准备了增大/提亮/双面的可见性测试；原生像素存在，但游戏不可见的最终原因尚未确认。不得把日志有粒子或离线通过写成画面验收，见 [武器粒子与自旋](docs/sword-particle-axis-and-mesh-spin-20261114.md)。
- 软件更新检查、下载、进程退出后安装与游戏 F10 是不同链路，见 [软件更新诊断](docs/software-update-audit-20261112.md) 和 [游戏热重载测试](docs/hot-reload-testing.md)。
- 2026-11-14 的首次添加 Mod/F10 修复在 19:51 实机暴露人物消失：旧 owner 已释放，新输入被原版 Bundle 的合法引用挡住。当前源码改为内部 CAB/外部引用/流路径的完整代际隔离，保留游戏资源租约，并终止异步空请求；fixture 和当前五个游戏资源包已离线验证。随后修正已发布合成依赖错误重入原版发现；20:57 独立采样仍确认系统提交上限耗尽（最后余量约 35 MiB，采样器自身收到 Windows 1455）。用户确认无 EFF 对照也发生同类提交失败，不能据此量化或排除插件额外驻留。21:34 按用户授权清理约 5.09 GiB 崩溃报告/历史缓存，保留工程与软件设置，把可能被工程引用的特效源数据迁到 E 盘并保留原路径联接；固定纹理/索引/快照缓存也转到 E 盘。F 盘分页文件已实时启用 16 GiB、最大 32 GiB，提交上限由约 35.11 升到 51.11 GiB，无需重启，维护记录在 `diagnostics/system-maintenance-20261114/`。最新生产 DLL 已恢复并核对摘要，没有留下临时禁用状态。环境改善后的启动、完整 0→1→0→1 和轴向仍未实机验收，见 [Issue 6 回归与修正](docs/hot-reload-issue6-20261114.md)。
- 2026-11-12 更新器修复已本机安装：Manager 的 WinPS 5.1 脚本兼容与独立查询、Blender continuous 防降级及网络分类/重试通过回归；安装核对 9 个 Manager、60 个插件、126 个共享文件。公开旧包滞后与短时 API 限流分别记录，未推送或发布。
- Blender 更新任务状态恢复已补齐：注册恢复最新任务，等待 PID/失败原因/日志入口独立显示，有待处理任务才轮询，成功核对当前安装，helper 启动失败持久化；测试和本机部署回执见软件更新诊断。
- 实机跨场景资源退休、长期内存/GPU 成本、完整动画/特效组合仍需各自验证，不用构建成功、HTTP 200 或 mock 代替。
- 2026-11-17 动画基础修补集中同一 Unity 帧的共享时钟与输出顺序，F10 改为逐 Action 保留兼容播放，混合 Action 不因数值样本未激活而冻结原生挂点。Blender 0.50.37 已事务安装并通过 MCP 热重载；同一 Action 分次添加 owner 复用一组，不同 Mod 的同 ID 组隔离，单独导出保留原 INI ID。作者骨架的生产装配与 Bone TRS 写入仍未接通，不据此宣称完整骨骼动画已实现。刚才正常退出的实机日志确认冷依赖组最长 473 ms 阻塞主线程，缺少进程存活时的内存/GPU 数据；详见[本轮修补与会话检查](docs/animation-foundation-and-session-20261117.md)。
- 2026-11-17 更换武器目标后旧网格/紫材质：现场确认新加载复用旧未隔离 prepared input。已补无公开 Mesh 项的旧目标原版恢复、关闭生产源文件路由旁路、修正挂载改 PFB 替换的旧实例残留及 SharedScope 锁/路由退休；离线与生产二进制验证通过并已本机部署。用户已确认 A→B→A 恢复正常；日志两次 F10 均无活动 owner，不能扩大为所有活动实例即时刷新已验收，见 [重定向热重载审查](docs/retarget-hot-reload-20261117.md)。
- 2026-11-17 DLL 发布前审查复现的待退休通知滞留已修正：统一 preparation 退出处理，增加不阻塞 Unity 帧的兜底；负命中、特效准备/释放失败、重新激活和最终 scope/路由释放回归通过。详细粒子/渲染状态采样默认关闭，可在全局 INI 按需开启；正常日志有界缓冲并周期写盘，关键记录立即刷新。原生布局去掉一次实测重复复制，完整资源/特效/代际/共享/随机读取及生产加载验证通过，09:02 已部署固定 `plugin/eff.dll` 并核对摘要，未推送或发布。此前约 231 ms 的整组冷准备仍需新会话复测；长期内存/GPU 及 AMD/RTSS、Wine 实机未新验收，见[修正与部署](docs/dll-release-fixes-20261117.md)及[原审查](docs/dll-release-audit-20261117.md)。

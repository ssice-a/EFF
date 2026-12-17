# 游戏内 F10 热重载测试入口

本页指游戏 DLL 重新装配已安装 Mod；Mod Manager/Blender 下载并安装新软件是另一链路，见 [软件更新诊断](software-update-audit-20261112.md)。

旧逐次日志、DLL 摘要、已失败尝试与历史修复证据完整保存在 [截至 2026-11-05 的测试记录](archive/testing/hot-reload-testing-through-20261105.md)。它们只证明各自日期/源码/场景，不能当作当前 DLL 的全部验收。

## 当前权威回归清单（2026-12-17 核对）

以下脚本已核对与当前 Format 3 / `EFF v2.0.33` / `EFF Blender v0.50.44` / `AnimeStudio` 源码同步，是当前有效的自动化门禁：

| 层次 | 命令 / 入口 | 覆盖范围 |
| --- | --- | --- |
| **生产 DLL 门禁** | `build.bat` + `python tools/diagnostics/verify_production_dll.py bin/resource-directory-entry-format3/eff.dll` | 8-TU 生产 `eff.dll` 编译链接、独立静态 CRT、无诊断捕获探针、保留生命周期绑定 |
| **C++ 控制与 UI 回归** | `tools/diagnostics/build_control_panel_smoke.cmd` → `bin/resource-directory-entry/control_panel_smoke.exe` | 25 组端到端断言：F10 控制/动画相位迁移、多组舞台、INI 规则、`state.ini` 持久化、全局保留键冲突、`EIEM_PANEL_TEST`（开启 ImGui ID 冲突检查）、CustomGUI 与 4K 贴图面板 |
| **C++ 代际指纹回归** | `tools/diagnostics/build_demand_generation_diff_smoke.cmd` | Format 3 代际指纹 diff：无变更、同大小保时间戳覆写、INI DDS 编辑、增删换与**删/改名旧资源不抛异常** |
| **C++ 按需资源回归** | `tools/diagnostics/build_demand_resource_regressions.cmd` | 7 组断言：外部/逻辑 CAB 依赖解析、共享原生图多 PFB 去重与回滚、作者延迟读校验、稀疏 `EFFMAT` 重放 |
| **Python `nativepack`** | `PYTHONPATH=".;tools" python -m unittest nativepack.test_control_program nativepack.test_directory_package nativepack.test_effect_native nativepack.test_hashing nativepack.test_mesh nativepack.test_migrate_format2` | 80 项断言：Format 3 目录图、Mesh/Frame/Skin/Shape raw-array 对齐防护、哈希分块容器、Format 2 迁移 |
| **Blender 纯 Python** | `cd tools/Blender && PYTHONPATH=".;.." python -m unittest test_author_format3 ... test_eiem_face_rig`（共 19 模块） | 296 项断言：导出核心、动画/VMD/表情数学（Maya 矩阵、Vector4 Shader、非单位缩放、阶跃曲线、INI 规则上限）、特效预览与更新器 |
| **Blender 5.2 实机** | `blender --background --factory-startup --python-exit-code 1 --python <script>` | `test_eiem_face_rig_blender.py`（表情全链路/3D 控制板/隔离烘焙）、`test_eiem_animation_ui_blender.py`（共享 Action 动画组）、`test_eiem_vmd_retarget_blender.py`（VMD 重定向）、`test_eiem_registration.py -- <pkgDir>`（打包后发现与 3 轮热重载） |
| **Blender 分发包校验** | `tools/Blender/ci/package_update.py` | 自动排除开发脚本（如 `eiem_pmx_actor_packer.py`）并对全部入包 `.py` 做 AST 导入闭包校验 |
| **AnimeStudio C#** | `dotnet build AnimeStudio.GUI.csproj`（`net9.0-windows` & `net10.0-windows`）+ 4 套 `dotnet run` 回归（`FormatTests` / `IndexTests` / `UpdateTests` / `EffectsTests`） | 126+ 断言：VFS 分层、便携/增量索引、事务源包更新、原生特效与工作台回归 |

> **历史/漂移脚本说明**：`tools/diagnostics/` 中保留的 `build_full_resource_reload_smoke.cmd`、`build_entry_reload_smoke.cmd` 等约 15 份早期 smoke 脚本以及 `tools/EndfieldVfsProbe` 中引用的旧 `IncrementalIndexTests.cs` 签名尚未同步 `v2.0.28+` 的 `RendererCompositor` / `StageSlotKey` / 索引重构，运行会报编译签名漂移；在单独对齐前，**不应将它们视为有效验收门禁**，优先以上表为准。

## 历史回归记录（2026-11-14 ~ 2026-11-16）

2026-11-14 的首次添加/移除再添加修复、外部贡献采纳边界和自动验证证据见 [Issue 6 修复记录](hot-reload-issue6-20261114.md)。

2026-11-15 的“F10 后当前特效不变，切换角色才更新”涉及嵌套武器的准确 owner 被顶层枚举折叠，见[活动特效刷新修正](effect-f10-live-owner-20261115.md)。

2026-11-16 的另一条“切换后才更新”路径已确认等待 raw Prefab 引用约 20 秒；补齐角色 UI 原生武器列表的依赖捕获及重载顺序，见[共享武器 Prefab 交接](f10-shared-weapon-20261116.md)。这与仅刷新挂点的旧问题不同，实机仍需分别验证。

- `tools/diagnostics/build_ui_page_bind_smoke.cmd`：运行生产 Lua 适配器，覆盖待机回调重入、注视 IK、连续换模和已关闭页面的延迟完成。
- `tools/diagnostics/build_generation_native_identity_smoke.cmd`：内部 CAB、外部引用和资源流的代际隔离。
- `tools/diagnostics/build_native_random_access_smoke.cmd`：声明与按需资源/输入读取回归。
- 当前控制/动画租约及目标变更覆盖见 [架构修复](architecture-repairs-20261112.md) 和 [武器重定向](weapon-retargeting.md)。

## 实机验证矩阵

固定 DLL、游戏版本、Mod 内容与起始场景，保存日志和起止标记，分别测试：

1. 世界、UI 展示同时存在的实例，修改 Mesh/DDS 后 F10，确认两侧实际显示新内容。
2. 增加、删除、更改逻辑目标，以及**重新导出单个 Mod 且删除/改名旧 `.effres` 或换网格哈希文件名后按 F10**，及空 Mod 集合恢复原版；未命中资源不应全量预载。
3. 仅控制修改时保留兼容变量、选择与动画相位；资源改变时使用正确新代际。
4. 同 Mod 多目录安装、同作者资源多目标，确认状态与绑定相互隔离。
5. 连续 F10、切图/编队、UI 开关与 owner 退休，记录耗时、未完成加载和内存变化。
6. 无效 INI、缺失资源与原生加载失败分别验证拒绝/恢复边界，不只看“root complete”日志。
7. UI 同时加载两个相同 PFB 的实例，以及加载中切页、关页或取消。核对每个完成回调只交还游戏一次、未参与的页面不被重绑、后续 F10 仍能提交。
8. 播放 Mod 骨骼/表情动画时刷新同一角色，继续等到原生待机切换，再关闭角色页。检查原生 Animator Controller、布料、武器挂点和额外骨架，分别在 `Player.log` 中检查 `_CalClothAddParamater`、`GetCurrentAnimatorStateInfo` 和 `CHAR_INFO_PROFILE_CLOSE` 的空引用。

现有自动验证通过不等于上述全矩阵实机通过。不要用旧 DLL 的症状、旧 namespace 策略或单次成功推断当前所有场景。

## 2026-11-30 引用审查

- 崩溃会话 PID 42240 的 `Player.log` 记录了 312 次 `Can not find bundle hashName`，首次 F10 前已经出现。将有符号十进制键转成无符号十六进制后，238 个不同键都可在同会话 EFF 日志定位。异步树构建内联查原生清单，独立材质/贴图包此前直接使用 EFF 代际键。新路径只在原生查表期间借用当前清单中已证明没有直接依赖的条目，游戏调度、代理实例和释放仍按实际代际键区分。原生依赖项与 EFF 声明的额外依赖仍由 PFB 请求触发。
- UI 换模沿用新实例的原生 Animator Controller，只迁移兼容的参数和可用状态。F10 按加载器和请求 ID 匹配在途请求，页面关闭后取消 EFF 自己的请求，回调仍由游戏清理。路径结束后释放已完成 owner 的引用，保留仍需重试的 owner 和游戏合法持有的原生依赖。
- `DEMAND-F10-SETTLED` 只表示 EFF 的重载任务结束。该次崩溃前日志已经出现 `SETTLED`，随后仍有游戏动画、UI 回调的空引用，最后在 Unity 原生栈中崩溃。缺包和旧 UI 引用有可重复的代码回归，翻白眼与最后原生崩溃须在新 DLL 的同场景验收。当前剧情实例若只记录到渲染 helper、没有可重建的原生 owner，日志会报告 `DEMAND-F10-HELPER-GAP`，需要用可复现实例继续追踪其生命周期。
- 复现会话 PID 46484 已没有 `Can not find bundle hashName`，仍出现大世界布料更新与角色页待机回调空引用。MiFu 的世界模型在 `04:04:56.908` 开始释放，新 Animator 到 `04:04:57.348` 才重绑；同期 UI 从旧实例释放到新页面绑定约 0.56 秒。F10 现在在同一轮推进互相依赖的 PFB，独立世界模型到自己的调度轮才释放，并在原生同步加载返回后立即重绑。角色详情页换模前使用原生方法暂停捕获旧 Animator 的待机回调，并标记模型未就绪；接管后恢复待机，处理暂存的原生页面操作。
- 同会话 Liino 首次角色页请求从 EFF 收到 PFB 输入到模型回调约 1.28 秒。资源组准备占 427 毫秒，走过 63 个 Bundle 目录。新构建在同一游戏 Manifest 下复用已确认的路由，并在同一请求组内复用已组合的作者声明。`FULL-RELOAD-UI-SUBMIT` 与 `FULL-RELOAD-UI-READY` 可按 loader、request 对齐角色页提交及完成；F10 的 `releaseToBindMs` 单独量化旧模型释放到新模型接管的空窗。
- MiFu 会话 PID 36892 的两次角色页换模空窗分别为 391 和 468 毫秒。第一次仍在 `PhaseCharInfo:1392` 读到已销毁的 Animator。`OnJumpPage` 可在模型未就绪时进入待机回调注册，原生 `_ToggleChrSPMotionCor` 用 `phaseItem.go` 判断模型是否存在。释放前现在会注销待机回调、停止注视 IK，并从页面清空即将销毁的模型引用。原生加载完成后，同一页面项接管新实例并恢复当前页面所需的待机、注视状态和待执行动作。生产 Lua 回归覆盖释放后的回调重入。此构建的游戏内动作和表情仍待复测。
- 同一会话每次重建路由对同一个武器 FBX 容器重复查询八次。现在单轮路由解析共用相同容器路径的查询结果，继续分别解析每个 Mesh 名称，后续代际仍可重试找不到的资源。PID 46436 证实这条容器查询每轮降为一次。MiFu 角色页首次从提交 API 入口到模型回调约 394 毫秒，切回约 72 毫秒。与此前首次约 373 毫秒的单次观测相比，首次加载尚无明确提速。
- PID 46436 实际修改资源后 F10，世界与角色页两个 owner 均完成，页面释放到重新绑定 422 毫秒。此段 `Player.log` 未再记录原来的 Animator、布料或关闭页面空引用。仍需对照实际动作与表情画面，以及更多场景的加载性能。
- 后续审查发现角色详情页的 `PhaseCharItem` 会把页面状态与触发器同时交给角色和独立道具 Animator。只恢复角色 Animator 的播放位置会跳过这条链路。F10 重建当前详情页时现按游戏的页面切换流程初始化新实例，取完成时的当前页，后台页面保持暂停。回归覆盖在详情页刷新、加载中返回总览和后台暂停。该路径会从当前页的原生动作重新开始，实机仍需验收道具和表情。
- PID 46436 的 MiFu 世界与展示页分属两个 PFB。首次展示只新增展示根的改写，已准备的网格载体复用。同一代际切回时游戏返回同一个 Prefab 资产并创建新的展示实例。首次展示的 394 毫秒中，EFF 依赖组准备占 47 毫秒，之后原生异步资产读取到完成占约 186 毫秒。本轮让精确材质、贴图的查找复用同一请求里已有的原生容器和预加载表，离线回归确认连续查同包两条路径无需重读且引用保持隔离，实机耗时待重新量化。

## 2026-11-30 连续切换角色

- PID 30656 的 14 个角色页请求均有游戏完成回调。最后一个角色 Pelica 在 `05:03:57.163` 就绪，随后还有两条原生依赖卸载记录。转储记录 Unity 工作线程在 `UnityPlayer.dll+0x2977DD` 读空地址，无法仅凭栈将故障归因到某个 Mod 或某次释放。同会话此前执行过资源变化的 F10。
- 原生同步和异步 Bundle 树均调用 `RetainBundleRef`。EFF 在这两条加载路径记录合成父代理实际保留的子代理，游戏调用卸载时按记录逐一交给 `ReleaseBundleRef`。同一回收通知只释放一次，重新请求的 PFB 保留到游戏代理查找完成。游戏确认取用同一代理后取消前一次回收。最后一个使用者退出后回收不可达的输入视图和作者缓存。
- 实机验收先在一次新会话中连续点开多个有 Mod 的角色，再切回最先打开的角色并离开角色页。然后对当前生效的 Mod 触发一次有资源改动的 F10，重复同一组操作。检查模型和待机道具，并比对 `DEMAND-LIFETIME-RECLAIM` 的输入字节数、活动根与失败记录。进程和显存是否随游戏卸载回落须用多轮实测确认。
- 修正版在 PID 38004 的首次实机观察中记录到 36 次角色页完成回调，覆盖 21 名角色。同一观察窗口内 309 次原生卸载回调释放了 1,496 条实际依赖引用，未记录引用释放缺口，游戏仍响应。前 256 条 EFF 回收日志合计移除 256 个输入视图，视图逻辑大小约 277 MiB。该计数不等同于进程或显存释放量。这一窗口未执行 F10。
- 同一会话切回炼质炎时，角色页由 15 个 Mod 部件降为 6 个。原 PFB 已卸载，但游戏仍持有修改过的 Mesh 包，重新装配却丢失了目标和 Part 记录。`Player.log` 报告身体的 bindpose 数量与 Renderer 骨骼数不符。装配记录现在随共享图中的可达输入保留，游戏仍按原生生命周期卸载。回归覆盖 PFB 卸载、复用仍存活的跨包 Mesh、生成与首次一致的 PFB，以及最后一个 Mesh 包卸载后释放装配记录。本机 LZY 身体在当前游戏 PFB 的离线装配确认 84 个骨骼槽，修正后的画面仍待实机核对。

## 2026-12-17 F10 旧快照指纹逃逸回归（v2.0.28 引入）

- 症状：重导出 Mod 并删除或改名任一旧资源文件（如删除 `materials/M_actor_mimino_cloth_04.effres` 或网格重导换哈希名）后按 F10，触发 `[DEMAND-F10-REJECT] phase=prepare reason=cannot fingerprint declared resource file: ... previousGenerationRetained=1`，整包 36 个 Mod 全部无法热重载。
- 根因：`v2.0.28` (`b6ff2fc`) 在 `BuildInstalledGeneration` 新增 `reusedCatalog` 快速复用优化，直接用强抛异常的 `EiemDemandGenerationDiff::FileFingerprint()` 检查上一代 `snapshot.files` 且未捕获异常；旧文件已删除导致直接跳过新 `mod.ini` 加载，随后外层 `catch` 回退校验又对同一已删除文件裸调 `FileFingerprint()`，吞掉真实错误并冲出 `BuildInstalledGeneration()` 拒绝整个 F10。
- 防呆约束：凡拿**上一代快照**探测磁盘文件是否变化的路径（`reusedCatalog`、`InstalledGenerationFilesUnchanged`、无效编辑回退校验），一律强制调用不抛异常的 `TryFileFingerprint()` / `FileMatchesFingerprint()`；仅新 `mod.ini` 声明的现役文件允许使用强抛异常的 `FileFingerprint()`。并在回退拒绝消息中保留原始解析错误 `error.what()`。
- 离线回归：已在 `tools/diagnostics/demand_generation_diff_smoke.cpp` 增补 `DeletedOrRenamedPreviousResourceDoesNotThrow()`，由 `tools/diagnostics/build_demand_generation_diff_smoke.cmd` 验证。注：旧 `full_resource_reload_smoke.cpp` 尚未同步 `v2.0.28` 的 `RendererCompositor` / `StageSlotKey` 签名，需后续单独对齐，不可将其当成唯一热重载回归。
- 2026-12-17 续补加固：
  - 复用 `Catalog` 前新增 `PrepareForReuse()` 驱逐跨代借用纹理并清空失效动画样本记录；`FileFingerprints()` / `ControlOnlyFiles()` 补齐 `[CustomGUI]` 脚本跟踪。
  - 统一全局快捷键冲突判断 `EiemShortcutOverlapsGlobal()`（未修饰全局键如 `F10`/`Insert` 保留整个 VK，带修饰全局键按精确组合键匹配），并由 `FindGlobalShortcutConflicts` 同时扫描独立包，防止 `Prepare()` 抛异常阻断整轮 F10。
  - `dds_digest_v2.cache`（含魔数与 PID 原子写盘）+ `directLease_` 读取/命中前 `VerifyStable()` 校验，避免外部文件变更或并发写盘引发缓存污染。
  - 后台工作线程引入 RAII `ThreadJoinGuard` 与 `std::system_error` 捕获；`NativeFacePresets`/`PreviewFace` 异步租约增加 `retiring` 标记，防止在途请求未完成前被提前销毁。

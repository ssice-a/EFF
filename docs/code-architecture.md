# EFF 当前代码架构

本文描述 **2026-12-17** 工作区（`EFF v2.0.33` / `EFF Blender v0.50.44` / `AnimeStudio`）的生产路径。历史 compiled-set、v35/v36、旧调试面板和迁移中间态保存在 [旧架构快照](archive/snapshots/code-architecture-before-20261112.md)；不按旧文档重新启用旧运行后端。

## 运行时边界与 8-TU 拆分构建

生产 `eff.dll` 由 `build.bat` 以 8 个并行翻译单元（`/DEIEM_FORMAT3_RUNTIME=1 /DEIEM_SPLIT_TU_BUILD=1 /MT /LTCG`）编译并链接至 `bin/resource-directory-entry-format3/eff.dll`，静态链接独立 MSVC 运行库与 `bin/imgui-static/eiem_imgui.lib`（不依赖游戏目录自带旧版 CRT），并通过 `tools/diagnostics/verify_production_dll.py` 校验不含捕获探针且保留全部生命周期绑定。固定本机部署由 [部署脚本](release-management.md) 完成。

- 8 个生产翻译单元：`src/eff_core_controls.cpp`、`src/eff_native_demand.cpp`、`src/eff_audio_anim_math.cpp`、`src/eff_ui_panel.cpp`、`src/eff_runtime_demand.cpp`、`src/eff_runtime_surface.cpp`、`src/eff_runtime_animation.cpp`、`src/eff_runtime_stage.cpp`（单 TU 诊断构建入口仍为 `src/eiem_resource_entry.cpp`）。

| 责任 | 主要源码 |
| --- | --- |
| INI 规则、控制程序与校验 | `eiem_resource_directory.h`、`eiem_author_controls_ini.h`、`eiem_control_program.h`、`eiem_expression.h`、`eiem_global_settings.h` |
| 按需作者载荷、缓存复用与 DDS 直通租约 | `eiem_demand_author_resources.h`、`eiem_demand_texture_build.h`、`eiem_native_random_access.h`、`eiem_demand_shared_graph.h` |
| 当前游戏逻辑身份与共享输入解析 | `eiem_demand_logical_asset_lookup.h`、`eiem_demand_dependency_source.h`、`eiem_entry_demand_shared_inputs.h`、`eiem_entry_demand_loading_probe.h` |
| Mesh（v6/v7 快照）、材质与原生输入装配 | `eiem_author_mesh_bundle.h`、`eiem_demand_mesh_preparation.h`、`eiem_demand_material_assembly.h`、`eiem_demand_material_build.h`、`eiem_entry_demand_material_switch.h` |
| 游戏加载、代际刷新与 F10 热重载 | `eiem_entry_bundle_dependencies.h`、`eiem_entry_demand_generation_reload.h`、`eiem_entry_full_resource_reload.h`、`eiem_entry_demand_prefab_cache.h`、`eiem_entry_ui_page.h` |
| 控制状态、全局快捷键与 Ins ImGui 面板 | `eiem_entry_controls.h`、`eiem_entry_preferences.h`、`eiem_control_panel_win32.h`、`eiem_entry_story.h` |
| 统一渲染合成器、表面雨雪与动态规则 | `eiem_entry_renderer_compositor.h`、`eiem_entry_character_surface.h`、`eiem_entry_runtime_shapes.h`、`eiem_entry_material_animation.h` |
| 角色骨骼/表情动画、全局姿态与布料物理 | `eiem_shape_animation_types.h`、`eiem_shape_animation_player.h`、`eiem_animation_samples.h`、`eiem_entry_game_bone_animation.h`、`eiem_entry_game_face_animation.h`、`eiem_entry_global_bone_pose.h`、`eiem_entry_global_cloth.h`、`eiem_entry_game_animation_cloth.h`、`eiem_entry_physics_runtime.h` |
| 多组自由/替换舞台、3D 摆位轴、镜头与音频 | `eiem_entry_stage.h`、`eiem_entry_stage_catalog.h`、`eiem_entry_stage_spawn.h`、`eiem_entry_stage_pose.h`、`eiem_entry_stage_gizmo.h`、`eiem_entry_stage_placement.h`、`eiem_entry_stage_cloth.h`、`eiem_entry_stage_registry.h`、`eiem_entry_camera_animation.h`、`eiem_entry_audio.h` |
| 特效挂载与生命周期 | `eiem_entry_effect_attachments.h` |
| 作者 ABI / 原生文件写出与 ACL 动画压缩 | `tools/eff_author_assets.cpp`、`tools/eff_author_animation_acl.h`、`eiem_author_control_metadata.h` |

## 文件、资源缓存与 F10 代际所有权

- `mod.ini` 是资源位置、装配关系与控制逻辑的唯一权威（`script_version=2` 规则语法见 [INI 规则语法](ini-rule-syntax.md)）；实际游戏请求决定准备哪些输入，不在启动或 F10 全量预载未命中资源。
- **EFFMESH v7 压缩快照**：网格源包支持 `snapshotVer == 6`（未压缩）与 `snapshotVer == 7`（zlib 压缩、带严格长度/EOF 边界校验），大幅降低含大量形态键模型的导出体积与读写开销。
- **4K DDS 直通流式租约与磁盘摘要缓存**：大体积作者 DDS 通过 `EiemNativeRandomAccess` 直接流式读取（`directLease_` 在每次读取及摘要命中前校验 `VerifyStable()`），配合带魔数校验和 PID 原子写盘的 `dds_digest_v2.cache` 及 CAB 提示缓存，避免帝江号等多干员同场加载卡顿。
- **F10 代际复用与安全约束**：
  - 使用上一代快照探测磁盘变更的路径（`reusedCatalog`、`InstalledGenerationFilesUnchanged`、无效编辑回退校验）一律调用不抛异常的 `TryFileFingerprint()` / `FileMatchesFingerprint()`；
  - 复用 `Catalog` 前强制执行 `PrepareForReuse()` 驱逐跨代借用纹理/材质并清理过期的动画样本失败标记；
  - `FileFingerprints()` 与 `ControlOnlyFiles()` 均覆盖 `[CustomGUI]` 脚本；
  - 跨模块全局快捷键冲突统一调用 `EiemShortcutOverlapsGlobal()`（未修饰全局键如默认 `F10`/`Insert` 保留整个 VK，带修饰键的全局快捷键仅精确匹配），且 `FindGlobalShortcutConflicts` 同时检查独立动作/特效包；
  - 后台加载工作线程均由 RAII `ThreadJoinGuard` 守护并捕获 `std::system_error`，杜绝异常栈展开期间 `std::terminate`。
- **Ins ImGui 面板健壮性**：`SliderWithNumber` 防御性按 `action` 与 `name` 压入 ID 栈；循环内 `Selectable` / 独立控件均显式 `PushID`；生产构建关闭 `io.ConfigDebugHighlightIdConflicts`（`#ifndef EIEM_PANEL_TEST`），同时在 `control_panel_smoke` 测试构建保持开启以拦截真实 ID 冲突。

## Blender 作者状态、特效预览与面部操控

- **导出与打包**：`tools/Blender/eiem_blender_addon.py` 与 `tools/nativepack/` 负责 Format 3 资源与控制程序导出；`tools/Blender/ci/package_update.py` 打包持续构建 ZIP 时自动排除开发用临时脚本（如 `eiem_pmx_actor_packer.py`）并对每个入包 `.py` 执行 AST 导入闭包检查，防止缺失依赖进入分发包。
- **特效编辑与预览**：特效根上的原生编辑文档保存 GameObject、组件、ParticleSystem 模块和 PPtr；`EffectAuthorSync.flush()` 是投影进入原生编辑文档的统一入口，`PreviewSession` 基于依赖图失效标记缓存预览状态。
- **表情控制与 3D 控制板**：`tools/Blender/eiem_face_rig.py` 与 `tools/Blender/eiem_face_ui.py` 实现与游戏原生 `SkeletalMorph` 逐骨一致的 NumPy 实时面部解算、矫正形态键与材质情绪预览、零 Driver 3D 视口控制板（`eiem_face_picker`）、隔离式形态键/骨骼 Action 烘焙及 `[Rule]` INI 导出，配合 AnimeStudio `EiemFaceSourceWriter.cs` 的 `EFFSOURCE/face/` 自动导出链路，详见 [表情系统与控制文档](facial-expression-rig-and-control.md)。
- **VMD 舞蹈重定向**：`tools/Blender/eiem_vmd_retarget.py`、`eiem_vmd_face.py` 等负责腿长比例、IK、手指、表情曲线与镜头转换，详见 [VMD 舞蹈动作转换手册](vmd-dance-conversion-guide.md)。

## 保留代码与归档界限

旧格式 reader、迁移/作者工具与发布回归可能仍依赖 `compiled` 或 `offline` 命名的模块，不能按关键词批量删除。`compiled_mod_set_smoke` 仍由发布脚本构建；`inspect_payloads.exe` 仍服务贴图回归。无当前调用者的独立调查工具已归档至 [`tools/archive/compiled-pipeline`](../tools/archive/compiled-pipeline/README.md)。

当前四端关系见 [仓库边界](repository-architecture.md)，具体格式见 [INI 装配](format3-ini-assembly.md) 与 [INI 规则语法](ini-rule-syntax.md)，自动化测试与实机验收边界见 [测试入口](hot-reload-testing.md)。

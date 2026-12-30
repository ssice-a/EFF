# EFF：终末地资源替换框架

[English](README_EN.md) · [如何提交 Issue](#如何提交-issue)

EFF 在《明日方舟：终末地》创建资源和实例前应用 Mod。AnimeStudio 导出来源，Blender 制作并编译独立 Mod，EFF DLL 读取结果并完成游戏内加载与热重载。

配套发布：**EFF v2.0.35、EFF Blender v0.50.44、AnimeStudio**。DLL 仅接受 Format 3；旧格式由 EFF Mod Manager 离线迁移。

首次制作 Mod 可先阅读带截图的简易教程：[中文](Mod%20Tutorial.md) · [English](Mod%20Tutorial_EN.md)；角色表情导入与控制见 [表情系统与 Blender 面部操控文档](docs/facial-expression-rig-and-control.md)；制作 MMD VMD 舞蹈动作 Mod 请参考 [VMD 舞蹈动作转换实战教程与避坑手册](docs/vmd-dance-conversion-guide.md)（仓库同步提供 [Workspace Skill](.agents/skills/eff-vmd-dance-conversion/SKILL.md)）；编写高级规则见 [INI 规则语法](docs/ini-rule-syntax.md)。

## 功能

- 多角色各自加载 Mod，没有对应 Mod 的角色保持原版。
- 蒙皮 Mesh 和静态 MeshFilter＋MeshRenderer 使用同一 Replace、材质、贴图及显隐规则；静态 Renderer 不支持运行时形态键。
- 一个原 Renderer 可对应多个作者部件；未声明替换的目标保留原内容。材质和贴图可以借用游戏资源或由作者新建。
- 按键切换、形态键与玩家数值持久化；Ins 面板独立勾选各 Mod 是否接收按键，默认全部启用，可同时启用多个 Mod。
- Shape Keys 动画支持多网格同步播放、多个组共享频道；冲突组切换播放，Ins 支持暂停和实时倍率，调速保持进度。
- 特效可作为独立 Mod 或挂载角色 Mesh 骨骼；支持按键显隐、F10 统一重载和覆盖全部 LOD，并随所属模型的生命周期加载。
- 材质动态参数和特效资源参与同一 Mod 导出与热重载流程；支持递归发现 `plugin/mods` 下的独立 Mod 目录。
- F10 读取整个 mods 目录，统一处理增删改和空集合；沿已适配的游戏世界/展示模型生命周期重载，重新绑定动画、武器和角色音频。准备或提交失败保留当前代际。

## 安装

从 [EFF Releases](https://github.com/ssice-a/EFF/releases) 下载最新 `EFF_v2.0.35_dll.zip`。退出游戏，将 ZIP 解压到 `Endfield.exe` 所在目录。当前代理转发支持 Windows 系统目录为 `C:\Windows` 的安装；其他系统目录尚不支持。更新时保留自己的 `plugin/eff.ini`、`plugin/mods/` 和各 Mod 的 `state.ini`。

```text
d3dcompiler_47.dll
vulkan-1.dll
plugin/
  eff.dll
  eff.ini
  package-protocol.json
  mods/
    YourMod/
      mod.ini
      meshes/
      materials/
      textures/
```

正式 DLL 与代理静态链接自身的 C/C++ 运行实现，不依赖游戏目录中较旧的 MSVCP/VCRUNTIME；无需修改游戏运行库。DLL 包不包含编译器、AnimeStudio 运行库或来源工具。已有安装的 `plugin/tools/eff_resource_pack.exe` 和 `plugin/tools/static-sources/` 可删除；新版 DLL 不调用它们。若已有同名代理加载器，请先确认使用的图形后端与插件加载方式。

使用外部管理器时，可在 `plugin/eff.ini` 的 `[Compatibility]` 中设置 `allow_mod_junctions=true`（默认关闭），然后按 F10。仅对可信库开启。支持 `plugin/mods/` 下直接指向本地固定磁盘上单个 Mod 目录的 Windows 目录联接（Junction），可跨盘。目标必须直接包含 `mod.ini`。不会递归发现联接目标下的子 Mod。设置会写回目标目录的 `state.ini`。

把包含 `mod.ini` 的完整 Mod 文件夹直接放入 `plugin/mods/`。Format 3 资源文件必须随 mod.ini 一起分发，不再使用 compiled.bin 或 source-inputs.bin。文件夹可移动到其他安装，来源路径相对游戏目录。游戏更新后，玩家可使用 EFF Mod Manager 中的 Mod 修复功能；修复前会匹配当前游戏资源并备份原包，不要求 Blender 或手动解包。

作者也可用 AnimeStudio 更新原解包资源，再从原 Blender 工程重新导出。修复使用当前游戏的来源和消费者；资产删除、来源歧义或不受支持的结构会报告失败，保留原包。

## 游戏内使用

1. 放入完整 Mod 后启动游戏，资源请求使用当前替换规则。
2. 按 **Ins** 选择角色，在「外观」中可选原版、指定一个外观 Mod，或沿用现有 Mod 装配规则。外观选择会保存，并可与同一角色的独立动画 Mod 搭配。「动画」「按键」「参数」按来源 Mod 显示。有自定义界面时，可从「作者面板」打开，共用同一个 Mod 的参数。关闭 Ins 后，同一个键会触发所有已启用且绑定该键的 Mod。窗口支持拖动边缘调整大小、最大化和滚动。
3. 从 Blender 导出修改、添加或删除 Mod 后，按 **F10** 提交当前完整集合。空集合恢复原版；模型尚在异步加载时请待加载完成后重试。
4. 按 **F11** 临时隐藏全部 Mod，已由游戏模型加载器管理的角色和武器会刷新为原版。隐藏期间，EFF 同时停用 LOD0 锁定和远距布料、表情更新增强，交回游戏原生 LOD。再次按 F11 恢复 Mod 和当前的 LOD 设置。隐藏状态仅在本次游戏会话有效，按 F10 重载不会解除隐藏。

同一 Mod 的 UI 与大世界模型共用切换值。UI 原地刷新通过游戏加载器和页面项的模型绑定流程完成，保留旧人物直到候选校验、页面绑定和控制发布完成；无法确认页面归属的实例会在修改前拒绝刷新。

各 `mod.ini` 的 `[Mod]` 中用 `key_switch_enabled=1` 启用按键，`0` 停用；未填写时默认启用。手改后按 F10 生效，Ins 勾选立即生效并保存到同一字段。停用按键保留 Mod 资源与当前数值。

F10 更新 Mod 资源和规则；DLL 代码更新需要退出并重启游戏。全局设置位于 `plugin/eff.ini`：

```ini
[Hotkeys]
reload=F10
gui=INSERT
toggle_mods=F11

[Graphics]
disable_camera_fade=true
mod_texture_max_size=0
```

`mod_texture_max_size` 默认保留 Mod DDS 的原始分辨率。显存吃紧时可设为 `4096` 或 `2048`，按 F10 应用。EFF 从 DDS 已有的 mip 中选择符合上限的尺寸，只提交其余 mip。如果没有可用 mip 符合上限，带逻辑来源的作者 DDS 会改用声明的游戏原贴图并记录 `[MOD-DDS-SOURCE-FALLBACK]`；仅有旧版 scaffold、无逻辑来源的资源会保留最小可用级别并记录 `capUnmet=1`。此选项只作用于 Mod 自带的 DDS。

旧 Mod 的 BC5／BC7 DDS 如果原始宽或高小于 4 像素，EFF 会使用其声明的游戏原贴图并记录 `[MOD-DDS-SOURCE-FALLBACK]`。作者可以用更新后的 Blender 插件重新导出这些贴图，或将 DDS 转为 RGBA8，保留原有尺寸和 mip。

制作贴图时可以按用途选择分辨率、压缩格式和 mip 链，见 [DDS 制作与显存](docs/format3-ini-assembly.md#dds-制作与显存)。

## 如何提交 Issue

1. **先保存当次日志。** 重启游戏前，从游戏安装目录复制 `plugin/eff_log.txt`。如果已经重启且目录里有 `eff_log.previous.txt`，查看它是否对应出问题的那次会话。闪退时也可以附上同一会话的游戏 `Player.log`。如果日志为空或没有生成，在表单里注明。
2. **在 GitHub 搜索同类问题。** 如果已有同类 Issue，可以在原帖补充你的版本、复现步骤和日志。否则登录 GitHub，打开 **Issues → New issue**，选择 **EFF runtime bug / 游戏内问题**。[搜索已有 Issue](https://github.com/ssice-a/EFF/issues) · [打开问题表单](https://github.com/ssice-a/EFF/issues/new?template=runtime-bug.yml)
3. **填写表单并提交。** 写明 EFF 和游戏版本、受影响的 Mod 和场景、具体操作、预期与实际结果，以及大致发生时间和复现频率。例如「打开提丰角色详情页，按 F10 后人物消失，连续两次都出现」。若问题涉及 Ins 闪退或画面异常，也请注明系统和显卡。

把日志拖到表单的「日志」栏。也可以附上截图或短视频。提交前检查附件中的本地路径和 Mod 名称，删去不想公开的信息。`eff_log.txt` 足够提交首次报告，即使问题只出现过一次。如果维护者需要更多细节，再在 `plugin/eff.ini` 的 `[Diagnostics]` 下设 `detailed=true`，按 F10 后复现并保存新日志。

## 制作与四端职责

1. 使用 [AnimeStudio](https://github.com/ssice-a/AnimeStudio) 打开 VFS，选择 Prefab 并导出 EFF 源包。保留源包的字段模板、manifest 和作者索引。
2. 安装 [EFF Blender 插件](https://github.com/ssice-a/EFF-blender)，导入源包 `mod.ini`，编辑并导出所选网格。导出事务验证全部声明，发布时仅替换内容变化的文件。
3. Blender 从 EFF Release 获取共享作者工具，写出 Format 3 的 INI、作者几何/物理/动画/特效资源及 DDS。工具按 SHA256 缓存到用户选择的资源根目录；暂存结果完整验证后才发布，失败保留此前输出。
4. DLL 按当前请求读取 Format 3 资源，合并共用资源上的修改并提交原生输入；F10 使用同一规则并调用游戏模型生命周期。DLL 不编译作者资源，不查询全游戏索引，不全场景扫描 Renderer。

四端共享工具、AnimeStudio 索引位置、用户可选存储路径与构建发布流程见[共享工具与索引](docs/shared-tools-and-indexes.md)。Blender 5.2 插件在 **N → EFF → AnimeStudio 解包索引**中选择索引位置；无需在插件安装时选择索引，也无需指定解包输出目录。

导出到游戏 `plugin/mods/` 会自动识别安装路径；导出到其他目录请设置 `EFF_RELOAD_GAME`。玩家不需要作者索引、原游戏包快照或 Blender 工具。`mod.ini` 是规则入口，各 .effres 和 DDS 为独立资源；DLL 只读取 Format 3。

完整原包不会写入 Mod。Mod 保存作者资源和声明，DLL 在游戏实际请求时准备输入并复用原生反序列化。规则文件大小与 Unity 加载时的内存占用不同。详见[命中与加载流程](docs/runtime-resource-discovery.md)、[输出契约](docs/adr/0002-runtime-resource-files.md)。

## 验证边界

当前实现、自动回归、本机部署和游戏验收分别记录在[实现状态](docs/format3-transition-status.md)与[架构修复](docs/architecture-repairs-20261112.md)。Manager 已包含安装与迁移链路；玩家无需另装 Blender 或解包器，旧格式迁移仍需兼容工具集。

游戏 F10、软件更新下载和退出后安装是不同链路。当前回归入口与实机场景矩阵见[热重载测试](docs/hot-reload-testing.md)，软件检查/安装故障见[更新诊断](docs/software-update-audit-20261112.md)。实机跨场景、长时资源退休、GPU/活跃动画成本及全部特效组合仍需分别验收，历史单次耗时不代表当前所有场景。

## 致谢与许可

AnimeStudio 及其贡献者提供资源浏览、解包和导出基础。第三方依赖的许可见 [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES)。EFF 源码使用 AGPL-3.0；项目不包含游戏资源，游戏资产版权归鹰角网络所有。

## 用户协议与免责声明

<details>
<summary>在下载、安装或使用 EFF 之前，请仔细阅读本协议。使用 EFF 即代表你已阅读、理解并同意以下条款。</summary>

### 1. 开源许可与最终用户权利

- EFF 基于 **AGPL-3.0** 许可证开源。用户可以在遵守该许可证的前提下使用、修改和分发源代码。
- 最终用户可以在不修改 EFF 的前提下使用和分发软件本体。

### 2. 反欺诈声明

- 不得在网络销售平台单独售卖 EFF 软件本体而不提供本仓库地址和必要的售后服务。
- EFF 在 GitHub 免费开源。如果通过付费购买获得软件本体，请知悉它可以从 GitHub 免费获取。

### 3. 内容合规与行为约束

- EFF 不包含任何游戏美术资产。《明日方舟：终末地》的官方动画、场景、模型和其他游戏资产归鹰角网络所有，不适用 AGPL-3.0。
- 不得利用 EFF 或游戏官方资产制作、播放或传播违反法律法规、违反游戏规则或引起社区不适的内容。

### 4. 风险与免责声明

- EFF 仅供学习、技术研究和交流使用。使用本工具可能违反游戏服务条款并产生账号封禁、数据损坏或其他风险。
- 因使用 EFF 造成的直接或间接损失由使用者自行承担，项目不承担法律或经济责任。建议使用测试账号进行验证。

</details>

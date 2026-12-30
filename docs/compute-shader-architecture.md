# 独立 ComputeShader 如何接入 EFF

状态：设计提案与隔离验证，非已发布功能。基线 5b644f6039824c6cee376b4f14ec47c891a5f872。本文中的 compute 类型尚未加入解析器，不能直接写入当前 Mod。

**把计算程序视为 Format 3 的按需资源，把一次计算视为某个使用者在确定渲染阶段发出的请求。** 不引入另一套 Mod 扫描、索引、配置、设备或 F10 管理器。独立对象的导入仍待验证，不能用底层设备创建成功代替 Unity 对象创建成功。

## 资源和执行分开

遵守 [ADR-0001](adr/0001-authoritative-mod-directory.md) 与 [ADR-0002](adr/0002-runtime-resource-files.md)。在现有层次内分工：

| 层 | 需要提供的能力 | 不应该负责 |
|---|---|---|
| 作者工具 | 从一份 HLSL 离线生成两端程序和逐端反射，验证后输出一个可独立寻址的资源文件 | 在游戏线程编译，或要求作者手工维护 Shader 缓存 |
| [Format 3 清单](../src/eiem_runtime_author_manifest.h) | 扩展现有 Resource 声明，按资源 ID 和相对路径定位；消费规则描述使用者、入口、绑定和阶段 | 存放程序内容、设备句柄、CAB/PathID、偏移、生成的消费者列表 |
| [Catalog](../src/eiem_demand_author_resources.h) | 建立声明关系和文件指纹，首次有实际需求才准备内容 | 启动或按 F10 时全量读入 Shader |
| [准备与持有](../src/eiem_entry_demand_material_switch.h) | 合并同代需求，后台读文件和校验，主线程交接已验证的引擎对象，未完成前保留使用者 | 在后台调用 Unity，或把 Shader 当特效 Prefab 加载 |
| 相机与渲染阶段 | 从已确认的提交点取得当前设备、输出和依赖，按视图消费有效租约 | 在按键回调、脚本更新或普通帧泵中猜测 GPU 时机 |

计算程序、输入输出与执行条件应能独立变化。两个角色能共享只读程序，不能共用模拟历史或写入同一输出。每次派发明确绑定全部可变资源，不能依赖上一个角色留下的 ComputeShader 状态。每帧只推进一次的模拟与每相机绘制分开计数，避免 UI、反射或多视图导致重复推进。

## 现有代码的边界

1. 资源声明白名单、逻辑 Mod 白名单和 Catalog 构造都没有 compute。建议参照流式 audio / animation-samples 的声明与独立读取，未完成前继续拒绝未知类型。[作者资源包头](../src/eiem_author_resource_file.h)只接受 kind 1–8，不能直接塞新编号。游戏的 ClassID 72 不是作者资源 kind。
2. [作者验证](../tools/nativepack/author_format3.py)和 [Manifest ABI](../tools/eff_author_assets.cpp)须与运行时一致。Manager 复用该 ABI，不再写一个解析器。清单检查不替代内容、变体和绑定检查。普通作者文件不是游戏 EIDX 新条目。
3. [StandaloneInput](../src/eiem_native_standalone_input.h) 名称容易误解：现有构建依赖 ClassID 142 的 AssetBundle 目录并生成 .ab。无 Bundle 的对象不能伪造目录走这条路。可复用 [Reader](../src/eiem_native_input.h) 的范围校验和 [View](../src/eiem_input_span_view.h) 的不可变内容、按范围读取和摘要，不能把字节视图当作已加载对象。
4. [材质查找](../src/eiem_entry_character_surface.h) 解析已有图形 Shader。独立计算不走 target.shader，不改原材质，也不向 HG 的固定资源槽写入。普通 ComputeShader 与 HGShader 是不同类型。
5. 生产代码只使用游戏当前设备和已经验证的引擎资源接口。测试程序分别创建 DX11/Vulkan 设备是为了隔离校验字节码，不是生产架构。未取得可验证的对象导入和渲染阶段时，不提交任何计算，不改变原画面。

## 生命周期与 F10

- **需求来源**：沿用有效的场景、UI 或剧情实例归属。场景层级激活不等于可见；需要可见性时应有相机对应的显示证据。源 Prefab、未挂载资源和上一场景的对象都不产生需求。没有消费者时不创建、不派发。
- **程序身份**：使用现有清单代、Mod 与资源 ID，校验内容版本、设备代和目标后端。可复用已校验的不可变字节；跨设备或代际不复用未验证的引擎对象。摘要校验内容相等，不取代声明身份。可写输出与历史另按 owner 和执行域隔离。
- **准备和失效**：借鉴材质切换的 activeHolders。即使发布前需求消失也要排空已有请求，不再绑定。完成后重新验证代、设备、owner、目标内核与能力。阶段缺失、目标变体缺失、文件变化、反射不一致都跳过，不转用另一后端的程序。
- **F10**：保留 FileFingerprints 对程序文件的覆盖。仅当程序不烘焙进 Prefab 时，才把其路径纳入 ControlOnlyFiles，并在 ResourceDeclarations 烘焙计数和序列化两处同步排除。这样 [Compare](../src/eiem_demand_generation_diff.h) 仍报告包变化，[重载选择](../src/eiem_entry_demand_generation_reload.h) 可跳过角色重建。不能因此跳过程序失效：检查独立资源版本、依赖和执行规则，候选准备成功才发布。控制参数单改不重建程序。混合改动不能误判为仅控制变更。
- **发布和退役**：同一有效 owner 和设备上新候选失败时留旧，否则回到原始行为。接入 [NotifyOwnerReleasing](../src/eiem_resource_entry.cpp) 时覆盖仅绑定计算资源的 owner，区分临时退役、真正释放和死键清理。先阻止新提交，等最后一次图命令使用结束及引用归零后释放；不能只依据 CPU 帧号或超时销毁。

## 已验证到哪一步

本机两个 Player 文件的 7 个 ClassID 72 对象，按字段解码、重编码，逐一比较全长和每个字节，共 27 个平台记录、274 段程序。60 个 Vulkan 程序中，SPIR-V 的 set/binding 多重集与样本绑定字段一致。所有样本的 descriptorSets 数组均为空，未验证非空布局。不同平台的缓冲区大小和资源顺序可能不一致，不能按名称或另一端的数组序号推断布局。

隔离测试使用自写 8×1×1 内核，读写目标仅一个 32 字节输出缓冲区。将 DXBC、SPIR-V 及描述信息写为同一份 1,552 字节的裸对象载荷。测试使用现有 EFF Reader、View、文件指纹和 Compare，独立设备从同一载荷取出各自程序。DX11 与 Vulkan 在本机 NVIDIA 设备上分别派发 1 组，按 0x45464603 + 17 × i 核对全部 8 个值。另以合成快照检查未改动、只改程序、同时改模型、删除包；未运行游戏内 F10。

**仍需通过的验收**：在受控测试环境中，不依赖 AssetBundle，先取得真实的 Unity ComputeShader 对象，验证生命周期、内核、绑定、派发与读回；再分别验证两种启动方式、UI/场景切换、双 owner 隔离、设备重建、F10 失败回退和卸载。仅有原生工厂、FindKernel 或 IsSupported 命中，不算导入或执行成功。

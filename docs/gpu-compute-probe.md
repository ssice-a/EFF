# 游戏内 GPU 计算自检

目的：只验证 EFF 能否在**当前游戏设备**上独立提交一次计算、异步取回两个不同的结果并回收自有资源。它不是流体功能，也不接管相机或更改画面。

## 怎么测

1. 按平时方式启动游戏，进入稳定场景。按 **Ins → 设置 → GPU 计算自检 → 运行一次**。不需要安装测试 Mod。首次使用可能产生资源加载或驱动预热耗时。
2. 看面板上实际后端和最终结果。只认「通过：输入及两个输出均匹配」。`submitted` 只表示已交给引擎。每个游戏进程最多一次，不能用 F10 重置。
3. 正常退出后切换另一种图形 API 重启，再测一次。**同一后端测两次不算两端通过**。不要在运行时更换设备。两次都要确认原画面正常、可正常退出。
4. 在游戏的 `plugin` 目录检查当前和上一份日志。只需保留此次启动的自检行，不必分享完整日志或账号信息。

```powershell
Select-String -Path .\eff_log*.txt -SimpleMatch '[GPU-PROBE]'
```

以下为预期格式，不是实测游戏日志：

```text
[GPU-PROBE] backend=Vulkan device=21 status=PASS step=3x1024B
[GPU-PROBE] backend=DX11 device=2 status=PASS step=3x1024B
```

- `unsupported`：当前托管签名、后端或设备能力不支持。不会改走另一设备。
- `FAIL`：检查 `step`。例如 `Resources.Load` 指向资源查找，`Instantiate` 指向副本独立性，`data` 意味着完整读回但内容不符。出错时的 `mismatch slot` 依次为输入 0、输出 1 和输出 2。
- `quarantined`：提交或释放状态无法确认。停止新请求，保留这一批尚未确认的引用至退出。超时不是 GPU 已完成的证明。此状态不能算通过。

## 执行路径

[设置页](../src/eiem_control_panel_win32.h)只写[会话请求](../src/eiem_gpu_probe.h)。[现有帧入口](../src/eiem_entry_runtime_shapes.h)在主线程 TailGameLoop.LateUpdate 调用后驱动[检查服务](../src/eiem_entry_gpu_probe.h)。加载过渡期间只允许收尾，不开始新任务。请求与 F10 的 Mod 代无关，不持有任何角色、材质或场景资源。未触发时不加载计算资源、不解析新的托管方法、不调 GPU。

只认 SystemInfo 返回的 Direct3D11 (2) 和 Vulkan (21)，需支持计算与异步读回。不使用面板的 D3D11 设备、不创建设备、不从已加载 DLL 猜后端。通过游戏自身的 Resources.Load("meshwriter", typeof(ComputeShader)) 取资源。核验名称、类型及克隆实例 ID；只在独立副本上设置参数。无 AssetBundle，不写入游戏资源，不分发游戏字节码。

固定内核 MeshPositionUpdate。检查内核可用、线程组为 (64,1,1)，[派发](https://docs.unity3d.com/2021.3/Documentation/ScriptReference/ComputeShader.Dispatch.html)一组。3 个独立的 [Raw 缓冲](https://docs.unity3d.com/2021.3/Documentation/ScriptReference/ComputeBufferType.Raw.html)各 256 × 4 字节，均完整初始化。VertexCount/VertexCount2 为 1，步长均为 12 字节，ChunkStart/ChunkStart2 为 0 和 1，三个字节偏移为零。

| 缓冲 | 初始内容（其余为零） | 成功条件（其余仍须为零） |
|---|---|---|
| Positions | 1.25, -2, 4, 8, -16, 32 | 原样 |
| VertexBuffer | 全零 | 1.25, -2, 4 |
| VertexBuffer2 | 全零 | 8, -16, 32 |

对三个缓冲分别请求[异步读回](https://docs.unity3d.com/2021.3/Documentation/ScriptReference/Rendering.AsyncGPUReadbackRequest.html)。每次 LateUpdate 独立处理已完成的请求，在结果有效期内检查错误和布局、立即复制并逐字节比较，不等所有请求同时完成。无同步等待。三份结果均可用且没有其他消费者时，向引擎请求销毁副本并释放三个缓冲。异常采用单次限额隔离；不能据此证明通用围栏、同 API 设备重建或持续模拟时的退役已解决。

## 开发验证

- `python -B tools/diagnostics/test_gpu_probe.py`：MSVC 编译真实服务和模拟 Unity，验证正常与异常路径，不是硬件实测。
- `cmd /d /c tools\diagnostics\build_control_panel_smoke.cmd` 后运行 `.\bin\resource-directory-entry\control_panel_smoke.exe --game-ui`：中英文按钮与状态。
- 这个诊断只验证独立计算，不是正式的渲染图 Pass。自写 HLSL 的引擎导入、图内资源依赖、屏幕合成与持续工作负载另行验证，见[生命周期审查](gpu-pipeline-lifecycle.md)。

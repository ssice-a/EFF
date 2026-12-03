# Mod 自定义面板

本页适用于旧版 Lua 面板。新版默认使用 [INI 声明式面板](ini-control-program.md#声明式-ui)。在全局 `plugin/eff.ini` 的 `[Compatibility]` 节设 `legacy_lua_panels=true` 并按 F10，可启用独立的旧版 Lua 作者窗口。

Lua 5.4 编写布局和交互，EFF 用 Dear ImGui 绘制控件。作者面板以独立窗口绘制，并与 Ins 面板共享 ImGui 上下文及 Mod 控制参数。只打开作者面板时，EFF 会去掉外层窗口边框和空白区域；打开 Ins 后仍使用原控制面板窗口。各个 Mod 安装实例拥有自己的 Lua 状态、图片和控制值。

在已有 `mod.ini` 的 `[Mod]` 节加上以下字段。

```ini
gui_script=ui/panel.lua
gui_key=F8
gui_enabled=1
```

把脚本和图片放在 Mod 目录内。路径以 `mod.ini` 所在目录为起点。`gui_key` 可省略，也可写 `Ctrl+F8` 等组合键。组合键会精确匹配修饰键，例如 `Ctrl+Insert` 不会触发普通 `Insert`。打开 Ins，在「手动调整」中选择 Mod，即可打开面板或更改「允许作者面板」。该开关即时生效并写入 `gui_enabled`。Ins 的 Mod 按键开关也控制 `gui_key`，仍可用 Ins 手动打开已允许的面板。修改脚本、图片或 INI 后按 F10。对同一 Mod 输出目录重新导出时，Blender 会保留这三个字段和作者的 GUI 文件。

## 让快捷键和 Lua 按钮共用一个动作

在使用 `controls=ini` 的 Format 3 Mod 的 `mod.ini` 中加入下面三个节，保留原有资源声明。设好本页开头的 `gui_script` 后，把对应脚本保存为 `ui/panel.lua`。

```ini
[ParameterOutfitStyle]
variable=$outfit_style
type=int
default=0
min=0
max=1
public=true
ui.type=number
label=服装款式

[ActionToggleOutfitStyle]
public=true
label=切换服装款式
code=
    $outfit_style = 1 - $outfit_style

[EventToggleOutfitStyle]
key=F7
trigger=press
action=ActionToggleOutfitStyle
```

```lua
return function()
  if imgui.Begin("服装设置###OutfitSettings", true) then
    imgui.Text(string.format("款式 %d", mod.get("$outfit_style")))
    if imgui.Button("切换款式") then
      mod.invoke("ActionToggleOutfitStyle")
    end
  end
  imgui.End()
end
```

按 F10 重新加载。关闭所有面板后用 F7 切换款式值，再按 F8 打开作者面板查看。Lua 按钮和 Ins 参数页操作的是同一个值。此例可独立验证控制链路，实际服装还需在对应 Part 上设置 `visible=$outfit_style == 0` 或 `visible=$outfit_style == 1`。已有 Blender 材质切换组也可直接复用其导出的变量或按键节。

## 图片按钮、材质滑块与动画示例

下面的脚本使用已经绑定到材质的 `$opacity`、作者动作 `ActionOutfit` 和动画 ID `Idle`。替换成你的 INI 使用的名称，并把预览图存为 `ui/outfit.png`。

```lua
return function()
  imgui.SetNextWindowSize(440, 360, imgui.Cond.FirstUseEver)
  local visible = imgui.Begin("服装设置", true)
  if visible and imgui.BeginTabBar("设置") then
    if imgui.BeginTabItem("服装") then
      if imgui.ImageButton("outfit", "ui/outfit.png", 180, 100) then
        mod.invoke("ActionOutfit")
      end
      local changed, value = imgui.SliderFloat("透明度", mod.get("$opacity"), 0, 1)
      if changed then mod.set("$opacity", value) end
      if imgui.Button("恢复默认") then
        mod.set("$opacity", mod.default("$opacity"))
      end
      imgui.EndTabItem()
    end
    if imgui.BeginTabItem("动画") then
      if imgui.Button("播放") then mod.play("Idle") end
      imgui.SameLine()
      if imgui.Button("停止") then mod.stop("Idle") end
      imgui.EndTabItem()
    end
    imgui.EndTabBar()
  end
  imgui.End()
end
```

## 接口

| 接口 | 用法 |
| --- | --- |
| `mod.api_version` | 当前为 `2` |
| `mod.get(name)`、`mod.default(name)` | 读取当前生效值和作者默认值。同一帧的 `mod.set` 可立即读回 |
| `mod.set(name, value)` | 修改已声明的数值变量，布尔变量传 `0` 或 `1` |
| `mod.get_material(binding)`、`mod.set_material(binding, value)` | 读取或修改当前 Mod 的材质绑定。写入和 Ins 参数共用同一状态 |
| `mod.tween_material(binding, value, seconds)`、`mod.clear_material(binding)` | 开始或结束临时材质过渡。绑定使用 `[Binding…]` 的段名 |
| `mod.invoke(actionId)` | 执行 INI 中的 `[Action…]`，参数为完整节名 |
| `mod.trigger(keyId)` | 执行旧式 `[Key…]` 的 `press` 或 `cycle` 行为，参数为完整节名 |
| `mod.play(clip)`、`mod.pause(clip)`、`mod.stop(clip)` | 控制当前 Mod 的动画，参数为动画 ID。`pause` 在播放与暂停之间切换，`play` 可恢复暂停的动画 |
| `mod.animation_state(clip)` | 返回 `"stopped"`、`"playing"` 或 `"paused"`，第二个返回值为当前播放时间（秒） |
| `imgui.Image(path, width, height [, u0, v0, u1, v1])` | 显示 PNG、JPEG 或 DDS BC7。加载后，省略宽高时使用原始尺寸，只指定一边时保持比例 |
| `imgui.ImageButton(id, path, width, height [, u0, v0, u1, v1])` | 绘制图片按钮并返回是否点击。每个按钮使用独立的 `id` |
| `imgui.DrawList.AddImage(path, x0, y0, x1, y1 [, u0, v0, u1, v1, alpha])` | 在当前窗口的屏幕坐标中绘制图片。可自定坐标、裁切和透明度。它不占布局空间，也不接收点击。返回是否已绘制，读图失败时第二个返回值为错误原因 |
| `imgui.GetWindowContentRect()` | 返回当前窗口可用于画背景的内部矩形 `x0, y0, x1, y1`。坐标不随内容滚动 |
| `imgui.Checkbox(label, value)` | 返回 `changed, value`，值为 Lua 布尔值 |
| `imgui.SliderFloat(label, value, min, max)`、`DragFloat`、`InputFloat` | 返回 `changed, value` |
| `imgui.ColorEdit4(label, r, g, b, a)` | 返回 `changed, r, g, b, a` |
| `imgui.BeginCombo(label, preview)`、`Selectable(label, selected)` | 下拉选择，展开时调用 `EndCombo()` |
| `imgui.BeginTabBar(id)`、`BeginTabItem(label)` | 分页，返回 true 时调用对应的 `EndTabBar()` 或 `EndTabItem()` |

其余已开放控件包括文字、换行、分隔线、同一行布局、子窗口、组、表格、折叠标题、单选按钮、进度条、悬停提示和禁用区域。通过 `SetNextWindowSize`、`SetNextWindowPos`、`PushStyleColor`、`PushStyleVar` 等设置布局及样式。每次调用 `Begin` 和 `BeginChild` 都要调用对应的 `End` 和 `EndChild`。`Begin(title, true)` 显示关闭按钮。

可用 Lua 的函数、条件、表、字符串和数学运算组合控件。同一帧的修改按调用顺序交给游戏线程，复用 INI 的变量范围、显隐、材质和动画逻辑。执行结果在后续帧反映到读取值。Lua 可用基础函数、`math`、`string`、`table` 和 `utf8`，文件读取限于 EFF 提供的脚本与图片加载接口。脚本出错会关闭该作者面板，错误显示在相应 Mod 的 Ins 页面和 `eff_log.txt`。

### 脚本何时运行

打开作者面板时执行脚本顶层，取得它返回的绘制函数。面板显示期间，宿主逐帧调用该函数，`mod` 和 `imgui` 的函数在这里使用。关闭面板会释放 Lua 状态，F10 会重建已打开面板的脚本状态。需要跨面板或跨会话保留的值应使用 INI 参数，跨游戏重启可为可写参数设置 `persist=true`。

`gui_key` 用于打开和关闭面板。面板关闭时，`[Event…]`、`[Key…]` 和动画快捷键仍由 EFF 处理。已启动的动画继续由 EFF 播放器推进。

Lua 可以用函数、`math` 和多个数值参数做 HSL 到 RGB 等换算，结果通过现有的 `material.float`、`material.color`、`material.vector`、`part.visible` 或 `shape.weight` 绑定应用。更换贴图可通过选择已经导出的材质变体实现，面板图片接口只供 ImGui 绘制。材质纹理槽目前没有直接的 Lua 绑定。[INI 参数、动作与属性绑定](ini-control-program.md)

关闭作者面板或按 F10 会回收旧面板的临时 ImGui 控件状态。窗口位置和尺寸保存在游戏目录的 `plugin/eff_ui.ini`，相同 Mod 与稳定窗口 ID 会恢复原来的几何尺寸。`SetNextWindowSize` 和 `SetNextWindowPos` 建议使用 `imgui.Cond.FirstUseEver`，这样作者提供默认布局，用户之后仍能移动或调整窗口。标题中的 `###` 后缀可为改名的窗口或控件保留相同的 ID。EFF 最多保存 512 个作者窗口的几何设置。

游戏线程忙时，作者面板的待处理操作有上限，Ins 保留自己的队列空间。队列满时会提示该帧的操作未提交，等游戏恢复后可重试。脚本可在按钮触发或控件值变化时提交操作。

## 大量图片按钮

每套外观可以用独立缩略图，点击后调用相应的 `mod.invoke` 或 `mod.set`。给按钮指定宽高可保持布局稳定，并让滚动区外的图片推迟到可见时加载。后台线程读图并解码，面板线程分帧上传。等待时按钮仍可点击，读图失败时可悬停查看原因。

缓存按 GPU 纹理的数据量计费。每个 Mod 面板最多驻留 512 张纹理和 64 MiB，所有打开的面板共享 2,048 张和 128 MiB。单帧可显示的纹理额度按打开的面板数均分，每个面板仍适用自己的上限。缓存满时先释放近期未用且本帧还未提交的纹理。关闭面板释放对应缓存，F10 刷新会释放旧缓存并重新加载可见图片。

PNG 和 JPEG 上传为 RGBA8，256 × 256 一张占 256 KiB。批量缩略图可以用 **DDS BC7**，以直通方式上传压缩块，同样尺寸一张占 64 KiB，完整 mip 链约 85 KiB。DDS 使用普通二维 BC7 贴图、直通 Alpha，宽高为 4 的倍数。PNG/JPEG 每边最多 2048 像素、每文件最多 8 MiB。DDS 每边最多 4096 像素、每文件最多 24 MiB。

大图可以带完整 mip 链。EFF 根据绘制尺寸和 UV 区域选择上传层级，`Image`、`ImageButton` 和 `DrawList.AddImage` 共用这一机制。比如 3840 × 2160 的 BC7 图，完整链约 10.55 MiB，选用 960 × 540 起始层时约 0.66 MiB。作者可以先画背景，再放按钮或其他控件。以下写法会把整图铺到窗口内容区，UV、尺寸与透明度都可以由脚本调整。

```lua
if imgui.Begin("服装选择", true) then
  local x0, y0, x1, y1 = imgui.GetWindowContentRect()
  imgui.DrawList.AddImage("ui/background.dds", x0, y0, x1, y1, 0, 0, 1, 1, 0.85)
  if imgui.ImageButton("outfit", "ui/outfit.dds", 128, 128) then
    mod.invoke("ActionOutfit")
  end
end
imgui.End()
```

多张缩略图也可以放进同一张图集，所有按钮共用一份纹理。最后四个参数是归一化 UV 坐标，左上角为 `0, 0`，右下角为 `1, 1`。例如在一张左右两格的图集中，下面两个按钮分别使用左半和右半。

```lua
if imgui.ImageButton("outfit_a", "ui/outfits.png", 128, 128, 0, 0, 0.5, 1) then
  mod.invoke("ActionOutfitA")
end
imgui.SameLine()
if imgui.ImageButton("outfit_b", "ui/outfits.png", 128, 128, 0.5, 0, 1, 1) then
  mod.invoke("ActionOutfitB")
end
```

每个面板脚本限 256 KiB。

## 外部面板控制接口

同进程的外部面板可从 `eff.dll` 获取以下 C 导出，与 Ins 面板共用控制状态。

```cpp
unsigned EFF_ControlAbi();
bool EFF_InvokeModBinding(const char* mod, const char* binding, const char* root);
bool EFF_SetModControlValue(const char* mod, const char* variable, double value, const char* root);
```

当前 ABI 为 `2`。`mod` 可填运行时包 ID 或 `[Mod] id`。多个安装副本共用一个 ID 时，通过 `root` 传入 UTF-8 的 Mod 安装目录。能唯一识别时，`root` 可为空。

调用返回 `true` 表示请求已入队。游戏获得焦点时，控制线程按提交时的配置版本执行请求。F10 更新了配置版本后，旧请求失效。`Invoke` 支持 `cycle` 和 `press`，并遵守对应 Mod 的「启用按键切换」。`Set` 沿用 Ins 的可写参数和值域检查，也可在关闭按键切换时使用。

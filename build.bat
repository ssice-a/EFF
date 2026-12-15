@echo off
setlocal
pushd "%~dp0"
rem The installed DLL accepts Format 3 author directories only.
rem Usage: build.bat [mesh-cloth-preview|mesh-cloth-runtime-probe|capture|load-perf|effects-debug|animation-probe|mod-animation-probe|game-animation-order|script-binding-probe|prefab-route-probe|mesh-cloth-draw-probe|shape-draw-probe].
set "entry_folder=bin\resource-directory-entry-format3"
set "entry_capture="
set "entry_effects="
set "entry_option=%~1"
if not "%entry_option%"=="" if /i not "%entry_option%"=="mesh-cloth-preview" if /i not "%entry_option%"=="mesh-cloth-runtime-probe" if /i not "%entry_option%"=="capture" if /i not "%entry_option%"=="load-perf" if /i not "%entry_option%"=="effects-debug" if /i not "%entry_option%"=="animation-probe" if /i not "%entry_option%"=="mod-animation-probe" if /i not "%entry_option%"=="game-animation-order" if /i not "%entry_option%"=="script-binding-probe" if /i not "%entry_option%"=="prefab-route-probe" if /i not "%entry_option%"=="mesh-cloth-draw-probe" if /i not "%entry_option%"=="shape-draw-probe" (
 echo [ERROR] Unsupported diagnostic build option. See usage at the top of build.bat.
 goto entry_failed
)
if /i "%entry_option%"=="capture" (
 set "entry_capture=/DEIEM_DIAGNOSTICS /DEIEM_SHAPE_CAPTURE_GFXTRACE"
) else if /i "%entry_option%"=="load-perf" (
 set "entry_capture=/DEIEM_LOAD_PERF"
 set "entry_folder=%entry_folder%-load-perf"
) else if /i "%entry_option%"=="effects-debug" (
 set "entry_effects=/DEIEM_EFFECTS_DEBUG"
 set "entry_folder=%entry_folder%-effects-debug"
) else if /i "%entry_option%"=="animation-probe" (
 set "entry_effects=/DEIEM_NATIVE_ANIMATION_PROBE"
 set "entry_folder=%entry_folder%-animation-probe"
) else if /i "%entry_option%"=="mod-animation-probe" (
 set "entry_effects=/DEIEM_MOD_ANIMATION_PROBE /DEIEM_LOAD_PERF"
 set "entry_folder=%entry_folder%-mod-animation-probe"
) else if /i "%entry_option%"=="game-animation-order" (
 set "entry_effects=/DEIEM_GAME_ANIMATION_ORDER_PROBE"
 set "entry_folder=%entry_folder%-game-animation-order"
) else if /i "%entry_option%"=="script-binding-probe" (
 set "entry_effects=/DEIEM_SCRIPT_BINDING_PROBE"
 set "entry_folder=%entry_folder%-script-binding-probe"
) else if /i "%entry_option%"=="prefab-route-probe" (
 set "entry_effects=/DEIEM_PREFAB_ROUTE_PROBE"
 set "entry_folder=%entry_folder%-prefab-route-probe"
) else if /i "%entry_option%"=="mesh-cloth-preview" (
 set "entry_effects=/DEIEM_EXPERIMENTAL_MESH_CLOTH"
 set "entry_folder=%entry_folder%-mesh-cloth-preview"
) else if /i "%entry_option%"=="mesh-cloth-runtime-probe" (
 set "entry_effects=/DEIEM_EXPERIMENTAL_MESH_CLOTH /DEIEM_MESH_CLOTH_RUNTIME_PROBE"
 set "entry_folder=%entry_folder%-mesh-cloth-runtime-probe"
) else if /i "%entry_option%"=="mesh-cloth-draw-probe" (
 set "entry_effects=/DEIEM_MESH_CLOTH_DRAW_PROBE"
 set "entry_folder=%entry_folder%-mesh-cloth-draw-probe"
) else if /i "%entry_option%"=="shape-draw-probe" (
 set "entry_effects=/DEIEM_SHAPE_DRAW_PROBE"
 set "entry_folder=%entry_folder%-shape-draw-probe"
)
where cl >nul 2>nul
if errorlevel 1 (
 set "entry_vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
 call :entry_find_msvc
)
where cl >nul 2>nul
if errorlevel 1 (
 echo [ERROR] MSVC x64 tools unavailable. Install Visual Studio C++ Build Tools.
 goto entry_failed
)
if not exist "%entry_folder%" mkdir "%entry_folder%"
if errorlevel 1 goto entry_failed
echo [1/5] Building Format 3-only development eff.dll ...
rem Game installs may preload older app-local MSVC runtimes. Keep the plugin
rem and its UI implementation self-contained instead of sharing that runtime.
call tools\build_imgui.cmd static
if errorlevel 1 goto entry_failed
rc /nologo /fo "%entry_folder%\version.res" src\version.rc
if errorlevel 1 goto entry_failed
if "%entry_effects%"=="" if /i not "%entry_option%"=="capture" goto entry_split_build
cl /nologo /utf-8 /O2 /Oi /Gy /Gw /GL /Zi /MT /LD /EHsc /std:c++17 /bigobj /W4 ^
 /DEIEM_FORMAT3_RUNTIME=1 %entry_capture% %entry_effects% /DEIEM_STATIC_RUNTIME=1 /Ideps\minhook_lib\include ^
 /DEIEM_ANIMATION_ACL /I deps\acl\includes /I deps\rtm\includes ^
 /Fo"%entry_folder%\eff_resource_entry.obj" ^
 /Fd"%entry_folder%\eff_compile.pdb" ^
 src\eiem_resource_entry.cpp "%entry_folder%\version.res" ^
 deps\minhook_lib\lib\libMinHook.x64.lib ^
 /Fe"%entry_folder%\eff.dll" ^
 /link /DLL /DEBUG /LTCG /OPT:REF /OPT:ICF /INCREMENTAL:NO /NODEFAULTLIB:MSVCRT bcrypt.lib user32.lib ^
 /PDB:"%entry_folder%\eff.pdb"
if errorlevel 1 goto entry_failed
goto entry_after_dll

:entry_split_build
if not exist "%entry_folder%\obj" mkdir "%entry_folder%\obj"
if errorlevel 1 goto entry_failed
cl /nologo /MP /FS /utf-8 /c /O2 /Oi /Gy /Gw /GL /Zi /MT /EHsc /std:c++17 /bigobj /W4 ^
 /DEIEM_FORMAT3_RUNTIME=1 /DEIEM_SPLIT_TU_BUILD=1 %entry_capture% /DEIEM_STATIC_RUNTIME=1 /Ideps\minhook_lib\include ^
 /DEIEM_ANIMATION_ACL /I deps\acl\includes /I deps\rtm\includes ^
 /Fo"%entry_folder%\obj\\" ^
 /Fd"%entry_folder%\eff_compile.pdb" ^
 src\eff_core_controls.cpp ^
 src\eff_native_demand.cpp ^
 src\eff_audio_anim_math.cpp ^
 src\eff_ui_panel.cpp ^
 src\eff_runtime_demand.cpp ^
 src\eff_runtime_surface.cpp ^
 src\eff_runtime_animation.cpp ^
 src\eff_runtime_stage.cpp
if errorlevel 1 goto entry_failed
if "%entry_option%"=="" (
 lib /nologo /LTCG /OUT:bin\eff_core.lib ^
  "%entry_folder%\obj\eff_core_controls.obj" ^
  "%entry_folder%\obj\eff_native_demand.obj" ^
  "%entry_folder%\obj\eff_audio_anim_math.obj" ^
  "%entry_folder%\obj\eff_ui_panel.obj"
 if errorlevel 1 goto entry_failed
)
link /nologo /DLL /DEBUG /LTCG /OPT:REF /OPT:ICF /INCREMENTAL:NO /NODEFAULTLIB:MSVCRT ^
 /OUT:"%entry_folder%\eff.dll" ^
 /PDB:"%entry_folder%\eff.pdb" ^
 "%entry_folder%\obj\eff_core_controls.obj" ^
 "%entry_folder%\obj\eff_native_demand.obj" ^
 "%entry_folder%\obj\eff_audio_anim_math.obj" ^
 "%entry_folder%\obj\eff_ui_panel.obj" ^
 "%entry_folder%\obj\eff_runtime_demand.obj" ^
 "%entry_folder%\obj\eff_runtime_surface.obj" ^
 "%entry_folder%\obj\eff_runtime_animation.obj" ^
 "%entry_folder%\obj\eff_runtime_stage.obj" ^
 "%entry_folder%\version.res" ^
 deps\minhook_lib\lib\libMinHook.x64.lib ^
 bcrypt.lib user32.lib
if errorlevel 1 goto entry_failed

:entry_after_dll
python tools\diagnostics\verify_demand_loading_probe.py "%entry_folder%\eff.dll" --format3-runtime
if errorlevel 1 goto entry_failed
echo [2/5] Building DirectX proxy loader ...
cl /nologo /O2 /MT /LD /EHsc /std:c++17 ^
 /Fo"%entry_folder%\proxy_d3dcompiler.obj" src\proxy_d3dcompiler.cpp ^
 /Fe"%entry_folder%\d3dcompiler_47.dll" /link /DLL
if errorlevel 1 goto entry_failed
echo [3/5] Building Vulkan proxy loader ...
cl /nologo /O2 /MT /LD /EHsc /std:c++17 ^
 /Fo"%entry_folder%\proxy_vulkan_full.obj" src\proxy_vulkan_full.cpp ^
 /Fe"%entry_folder%\vulkan-1.dll" /link /DLL
if errorlevel 1 goto entry_failed
echo [4/5] Writing DLL data structure declaration ...
powershell -NoProfile -ExecutionPolicy Bypass -File tools\write_package_protocol.ps1 -Output "%entry_folder%\package-protocol.json"
if errorlevel 1 goto entry_failed
echo [5/5] Copying distribution configuration ...
copy /y config\eff.ini "%entry_folder%\eff.ini" >nul
if errorlevel 1 goto entry_failed
echo [OK] %entry_folder% contains the development DLL, proxies and settings. No author tools are distributed.
echo [INFO] Build output only; installed DLL and configuration were not changed.
popd
exit /b 0

:entry_find_msvc
if not exist "%entry_vswhere%" exit /b 1
for /f "usebackq tokens=*" %%i in (`"%entry_vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
exit /b 0

:entry_failed
popd
exit /b 1

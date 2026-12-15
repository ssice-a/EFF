@echo off
setlocal
pushd "%~dp0..\.."
set "reload_vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%reload_vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
call tools\build_imgui.cmd
if errorlevel 1 exit /b 1
set "reload_folder=bin\resource-directory-entry-v35"
if not exist "%reload_folder%" mkdir "%reload_folder%"
cl /nologo /Isrc /Isrc\legacy /Isrc\probes /utf-8 /Od /MD /EHsc /std:c++17 /bigobj /DEIEM_FORMAT3_RUNTIME=1 /Ideps\minhook_lib\include /Fo"%reload_folder%\full_resource_reload_smoke.obj" tools\diagnostics\full_resource_reload_smoke.cpp deps\minhook_lib\lib\libMinHook.x64.lib /Fe"%reload_folder%\full_resource_reload_smoke.exe" /link bcrypt.lib user32.lib
set "reload_result=%errorlevel%"
popd
exit /b %reload_result%

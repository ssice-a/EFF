@echo off
setlocal
pushd "%~dp0..\.."
set "rc_vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%rc_vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist bin\renderer-compositor mkdir bin\renderer-compositor
cl /nologo /utf-8 /W4 /O2 /MD /EHsc /std:c++17 /Fo"bin\renderer-compositor\smoke.obj" tools\diagnostics\renderer_compositor_smoke.cpp /Fe"bin\renderer-compositor\smoke.exe"
set "rc_result=%errorlevel%"
popd
exit /b %rc_result%

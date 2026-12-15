@echo off
setlocal
pushd "%~dp0..\.."
set "tl_vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
where cl >nul 2>nul
if errorlevel 1 for /f "usebackq tokens=*" %%i in (`"%tl_vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (popd & exit /b 1)
if not exist bin\anim-timeline-engine mkdir bin\anim-timeline-engine
cl /nologo /std:c++17 /O2 /EHsc /W4 /utf-8 /Isrc ^
  tools\diagnostics\anim_timeline_engine_smoke.cpp ^
  /Fe:bin\anim-timeline-engine\smoke.exe ^
  /Fo:bin\anim-timeline-engine\ ^
  advapi32.lib bcrypt.lib
if errorlevel 1 (popd & exit /b 1)
bin\anim-timeline-engine\smoke.exe
set "tl_result=%errorlevel%"
popd
exit /b %tl_result%

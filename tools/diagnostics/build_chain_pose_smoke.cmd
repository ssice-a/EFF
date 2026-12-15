@echo off
setlocal
pushd "%~dp0..\.."
set "chain_vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%chain_vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist bin\chain-pose mkdir bin\chain-pose
cl /nologo /utf-8 /O2 /MT /EHsc /std:c++17 /Fobin\chain-pose\smoke.obj tools\diagnostics\chain_pose_smoke.cpp /Febin\chain-pose\smoke.exe
set "chain_result=%errorlevel%"
popd
exit /b %chain_result%

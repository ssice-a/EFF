@echo off
setlocal
pushd "%~dp0..\.."
set "v3_vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%v3_vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist bin\camera-audio-v3 mkdir bin\camera-audio-v3
cl /nologo /utf-8 /O2 /MT /EHsc /std:c++17 /W4 /bigobj /Fobin\camera-audio-v3\smoke.obj tools\diagnostics\camera_audio_v3_smoke.cpp /Febin\camera-audio-v3\smoke.exe /link bcrypt.lib
set "v3_result=%errorlevel%"
if not %v3_result%==0 (
  popd
  exit /b %v3_result%
)
bin\camera-audio-v3\smoke.exe
set "v3_result=%errorlevel%"
popd
exit /b %v3_result%

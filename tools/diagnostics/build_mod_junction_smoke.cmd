@echo off
setlocal
pushd "%~dp0..\.."
set "junc_vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%junc_vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist bin\mod-junction mkdir bin\mod-junction
cl /nologo /utf-8 /O2 /MD /EHsc /std:c++17 /Fo"bin\mod-junction\mod_junction_smoke.obj" tools\diagnostics\mod_junction_smoke.cpp /Fe"bin\mod-junction\mod_junction_smoke.exe"
if errorlevel 1 (
  popd
  exit /b 1
)
bin\mod-junction\mod_junction_smoke.exe
set "junc_result=%errorlevel%"
popd
exit /b %junc_result%

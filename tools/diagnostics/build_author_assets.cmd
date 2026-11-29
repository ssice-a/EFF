@echo off
setlocal
pushd "%~dp0..\.."
set "author_vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
where cl >nul 2>nul
if errorlevel 1 for /f "usebackq tokens=*" %%i in (`"%author_vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist bin\author-assets mkdir bin\author-assets
set "author_name=eff_author_assets"
if not "%~1"=="" set "author_name=eff_author_assets_%~1"
cl /nologo /utf-8 /O2 /MT /EHsc /std:c++17 /W4 /DEIEM_ANIMATION_ACL /I deps\acl\includes /I deps\rtm\includes /Fo"bin\author-assets\%author_name%.obj" /LD tools\eff_author_assets.cpp /Fe"bin\author-assets\%author_name%.dll" /link bcrypt.lib
set "author_result=%errorlevel%"
popd
exit /b %author_result%

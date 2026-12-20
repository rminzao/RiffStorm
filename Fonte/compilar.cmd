@echo off
setlocal
cd /d "%~dp0"
if defined VSCMD_VER goto pronto
set "finder=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%finder%" exit /b 1
for /f "usebackq tokens=*" %%a in (`"%finder%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%a"
if not defined VS exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
:pronto
if not exist build mkdir build
set "C=/nologo /MT /O2 /std:c++20 /EHsc /utf-8 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DSDL_MAIN_HANDLED /D_CRT_SECURE_NO_WARNINGS /wd4244 /wd4267 /wd4305 /Ivendor /Ivendor\SDL2"
set "L=build\audio.obj vendor\SDL2.lib gdiplus.lib user32.lib gdi32.lib shell32.lib comdlg32.lib"
cl %C% /c src\audio.cpp /Fo:build\audio.obj || exit /b 1
cl %C% src\jogo.cpp %L% /Fo:build\jogo.obj /Fe:..\RiffStorm\RiffStorm.exe /link /SUBSYSTEM:WINDOWS || exit /b 1
cl %C% src\editor.cpp %L% /Fo:build\editor.obj /Fe:..\RiffStorm\RiffStormEditor.exe /link /SUBSYSTEM:WINDOWS || exit /b 1

@echo off
setlocal
cd /d "%~dp0"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build build --config Release -- /m:1 /nr:false || exit /b 1
echo Executaveis em build\bin\Release


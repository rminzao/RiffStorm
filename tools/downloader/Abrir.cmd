@echo off
setlocal
set "PATH=%PATH%;%LOCALAPPDATA%\Microsoft\WinGet\Links"
set "PY=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if exist "%PY%" (
  "%PY%" -I -B "%~dp0Baixar.py" %*
) else (
  python -I -B "%~dp0Baixar.py" %*
)
set "RC=%ERRORLEVEL%"
if "%~1"=="" pause
exit /b %RC%

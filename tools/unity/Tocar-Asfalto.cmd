@echo off
cd /d "%~dp0"
if not exist "RiffStormStage.exe" exit /b 1
if not exist "Logs" mkdir "Logs"
start "" "RiffStormStage.exe" --demo -logFile "%~dp0Logs\Palco.log"

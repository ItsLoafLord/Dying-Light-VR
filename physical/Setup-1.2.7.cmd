@echo off
setlocal
powershell.exe -NoProfile -File "%~dp0Setup-1.2.7.ps1"
if errorlevel 1 (
  pause
  exit /b 1
)
start "" "%~dp0Launcher\DyingLightVR_Launcher.exe"

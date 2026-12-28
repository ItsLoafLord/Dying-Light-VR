@echo off
setlocal
powershell.exe -NoProfile -File "%~dp0PhysicalTurning.ps1" %*
set "status=%errorlevel%"
pause
exit /b %status%

@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
echo Dying Light VR - Build the Windows x64 Vectors package from source
echo Close Dying Light and its launcher before building.
echo The tests use temporary folders. The build does not install the mod.
echo.
set "launcher=py -3"
py -3 -I -c "import sys; sys.exit(sys.version_info < (3,9))" >nul 2>&1
if errorlevel 1 (
    python -I -c "import sys; sys.exit(sys.version_info < (3,9))" >nul 2>&1
    if errorlevel 1 (
        echo Install Python 3.9 or newer for Windows with the Python launcher or add it to PATH.
        popd
        pause
        exit /b 1
    )
    set "launcher=python"
)
%launcher% -I -u physical\build_windows.py
set "result=%errorlevel%"
popd
if not "%result%"=="0" echo Build stopped. See the error above.
pause
exit /b %result%

@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Collect Windows Crash.ps1" -GraphicsApi Vulkan
echo.
echo Attach the report ZIP shown above after reproducing the failure.
pause

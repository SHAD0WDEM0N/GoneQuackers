@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Collect Windows Crash.ps1" -GraphicsApi D3D12
echo.
echo Attach the report ZIP shown above after reproducing the failure.
pause

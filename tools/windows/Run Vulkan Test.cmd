@echo off
cd /d "%~dp0"
echo Starting this session with Vulkan. Saved graphics settings are unchanged.
start "" /wait "%~dp0GoinQuackersRecompiled.exe" --graphics-api Vulkan
echo.
echo Logs are in %%LOCALAPPDATA%%\GoinQuackersRecompiled\logs.
echo Portable builds keep them in the logs folder beside the EXE.
pause

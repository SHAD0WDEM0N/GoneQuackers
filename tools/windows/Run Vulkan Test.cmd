@echo off
cd /d "%~dp0"
echo Starting this session with Vulkan. Saved graphics settings are unchanged.
start "" /wait "%~dp0GoinQuackersRecompiled.exe" --graphics-api Vulkan
echo.
echo The session log is GoinQuackers-session.log beside the EXE.
echo If this folder is read-only, check %%LOCALAPPDATA%%\GoinQuackersRecompiled instead.
pause

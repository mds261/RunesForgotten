@echo off
setlocal
rem Runes Forgotten Blender launcher. Working dir and temp files stay on D:.
cd /d "D:\RunesForgetten\Game\MyProject2" || exit /b 1
set "TEMP=D:\RunesForgetten\Cache\Temp"
set "TMP=D:\RunesForgetten\Cache\Temp"
if not exist "%TEMP%" mkdir "%TEMP%"
set "PATH=C:\Users\mds88\Documents\Codex\tools\GoblinDen\runtime\node-v24.24.0-win-x64;C:\Users\mds88\Documents\Codex\tools\GoblinDen\runtime\node_modules\.bin;%PATH%"
set "BLENDER_MCP_DISABLE_TELEMETRY=1"
set "BLENDER_MCP_SAFE_MODE=1"
"C:\Users\mds88\Documents\Codex\2026-11-28\i-x20\work\blender-den\blender-4.5.10-windows-x64\blender.exe" --python "C:\Users\mds88\Documents\Codex\tools\GoblinDen\blender-start.py"
if errorlevel 1 pause

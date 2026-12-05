@echo off
rem Build Bryce: shaders with glslc and the game with MinGW g++ (see build.ps1: parallel on every CPU thread,
rem and only files that changed since the last build).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %* || exit /b 1

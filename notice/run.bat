@echo off
rem Starts the watcher in the background (does nothing if it is already running).
cd /d "%~dp0"
if not exist notice_watcher.exe call "%~dp0build.bat" || exit /b 1
start "" "%~dp0notice_watcher.exe" "%~dp0NOTICE.txt"

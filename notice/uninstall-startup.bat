@echo off
rem Removes the Startup shortcut and stops the watcher.
del "%APPDATA%\Microsoft\Windows\Start Menu\Programs\Startup\Bryce Notice Watcher.lnk" 2>nul
taskkill /im notice_watcher.exe /f >nul 2>nul
echo Removed.

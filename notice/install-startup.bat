@echo off
rem Adds a shortcut to the Windows Startup folder so the watcher runs at login, then starts it.
cd /d "%~dp0"
if not exist notice_watcher.exe call "%~dp0build.bat" || exit /b 1
powershell -NoProfile -Command "$s=(New-Object -ComObject WScript.Shell).CreateShortcut([Environment]::GetFolderPath('Startup')+'\Bryce Notice Watcher.lnk'); $s.TargetPath='%~dp0notice_watcher.exe'; $s.Arguments='\"%~dp0NOTICE.txt\"'; $s.WorkingDirectory='%~dp0'; $s.Save()"
echo Startup shortcut installed.
call "%~dp0run.bat"

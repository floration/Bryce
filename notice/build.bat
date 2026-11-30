@echo off
rem Builds notice_watcher.exe with MinGW g++ (on PATH, or the qac-tools copy).
cd /d "%~dp0"
set GXX=g++
where g++ >nul 2>nul || set GXX="%LOCALAPPDATA%\Programs\qac-tools\gcc\mingw64\bin\g++.exe"
%GXX% -O2 -municode -mwindows -static -s -o notice_watcher.exe notice_watcher.cpp -lshell32 || exit /b 1
echo Built notice_watcher.exe

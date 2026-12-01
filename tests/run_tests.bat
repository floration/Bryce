@echo off
rem Headless pottery tests (no window, no GPU): state, inventory transfers, save/reload.
setlocal
cd /d "%~dp0.."
if not exist build mkdir build
g++ -std=c++17 -O1 -Wall -Wno-missing-field-initializers -Isrc tests\pottery_test.cpp src\pottery_core.cpp -o build\pottery_test.exe || exit /b 1
build\pottery_test.exe

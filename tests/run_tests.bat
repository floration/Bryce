@echo off
rem Headless tests (no window, no GPU): world generation, pack, crafting, pottery state, save/reload.
setlocal
cd /d "%~dp0.."
if not exist build mkdir build
rem the tech tree's content files (content.h): every src\content*.cpp
set CONTENT=
for %%f in (src\content*.cpp) do call set CONTENT=%%CONTENT%% %%f
g++ -std=c++17 -O1 -Wall -Wno-missing-field-initializers -Isrc tests\pottery_test.cpp src\pottery_core.cpp src\blocks.cpp src\build_core.cpp src\farm_core.cpp src\pack.cpp src\lang.cpp src\balance.cpp %CONTENT% -o build\pottery_test.exe || exit /b 1
g++ -std=c++17 -O2 -Wall -Wno-missing-field-initializers -Isrc tests\core_test.cpp src\voxel.cpp src\gen.cpp src\pack.cpp src\recipes.cpp src\blocks.cpp src\pottery_core.cpp src\survival.cpp src\build_core.cpp src\farm_core.cpp src\lang.cpp src\balance.cpp %CONTENT% -o build\core_test.exe || exit /b 1
g++ -std=c++17 -O1 -Wall -Wno-missing-field-initializers -Isrc tests\b2_test.cpp src\pottery_core.cpp src\blocks.cpp src\build_core.cpp src\farm_core.cpp src\pack.cpp src\survival.cpp src\recipes.cpp src\lang.cpp src\balance.cpp %CONTENT% -o build\b2_test.exe || exit /b 1
build\pottery_test.exe || exit /b 1
build\b2_test.exe || exit /b 1
build\core_test.exe

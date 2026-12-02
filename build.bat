@echo off
rem Build Bryce: compiles GLSL shaders with glslc and the game with MinGW g++.
setlocal
cd /d "%~dp0"
if "%VULKAN_SDK%"=="" set VULKAN_SDK=C:\VulkanSDK\1.4.363.1
if not exist build mkdir build
if not exist build\shaders mkdir build\shaders
for %%s in (sky.vert sky.frag terrain.vert object.vert lit.frag hud.vert hud.frag shadow_terrain.vert shadow_object.vert sky_composite.frag lod.vert) do (
  "%VULKAN_SDK%\Bin\glslc.exe" -O shaders\%%s -o build\shaders\%%s.spv || exit /b 1
)
g++ -std=c++17 -O2 -march=x86-64-v2 -Wall -Wno-missing-field-initializers -I"%VULKAN_SDK%\Include" ^
  src\app.cpp src\play.cpp src\station.cpp src\ui.cpp src\mesh.cpp src\save.cpp src\sky.cpp src\vkr.cpp src\atlas.cpp src\lightmap.cpp ^
  src\lod.cpp src\voxel.cpp src\gen.cpp src\blocks.cpp src\pack.cpp src\recipes.cpp src\pottery_core.cpp ^
  -o build\Bryce.exe -mwindows -static -L"%VULKAN_SDK%\Lib" -lvulkan-1 -lgdi32 -luser32 -lwinmm || exit /b 1
echo Build OK: build\Bryce.exe

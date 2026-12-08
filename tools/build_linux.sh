#!/bin/sh
# Cross-build Bryce.exe on Linux (the same as build.ps1): needs g++-mingw-w64-x86-64, glslang-tools and the Vulkan
# headers (libvulkan-dev). Usage: tools/build_linux.sh [release]   -> build/Bryce.exe
set -e
cd "$(dirname "$0")/.."
CXX=x86_64-w64-mingw32-g++-posix; command -v $CXX >/dev/null || CXX=x86_64-w64-mingw32-g++
mkdir -p build/shaders build/objx build/vkinc
[ -d build/vkinc/vulkan ] || cp -r /usr/include/vulkan /usr/include/vk_video build/vkinc/ 2>/dev/null || true
for s in sky.vert sky.frag terrain.vert object.vert lit.frag hud.vert hud.frag shadow_terrain.vert shadow_object.vert sky_composite.frag lod.vert; do
    # (glslangValidator doesn't take #include without the extension: inline common.glsl as glslc would)
    awk '/^#include "common.glsl"/ { while ((getline l < "shaders/common.glsl") > 0) print l; close("shaders/common.glsl"); next } { print }' shaders/$s > build/shaders/$s
    glslangValidator -V -o build/shaders/$s.spv build/shaders/$s >/dev/null || { glslangValidator -V -o build/shaders/$s.spv build/shaders/$s; exit 1; }
done
FLAGS="-std=c++17 -O2 -march=x86-64-v2 -w -Isrc"
if [ "$1" = release ]; then FLAGS="$FLAGS -DBRYCE_RELEASE"; else FLAGS="$FLAGS -DBRYCE_SELFTEST"; fi
SRCS="app play codex mobs mob_models worldgen_live station ui mesh save sky vkr atlas lightmap lod stream voxel gen blocks pack recipes pottery_core audio weather survival needs campfire metal combat nav build build_core farm farm_core tools mapping habitat mining ruins menu fluids trees world_content world_b3 tutorial research world_b5 voyage soundscape world_items selftest"
for f in src/content*.cpp; do SRCS="$SRCS $(basename $f .cpp)"; done
SRCS=$(echo $SRCS | tr ' ' '\n' | awk '!seen[$0]++' | tr '\n' ' ')
echo $SRCS | tr ' ' '\n' | xargs -P "$(nproc)" -I{} sh -c "$CXX $FLAGS -Ibuild/vkinc -c src/{}.cpp -o build/objx/{}.o"
x86_64-w64-mingw32-windres src/bryce.rc -O coff -o build/objx/bryce_res.o
OBJS=""; for s in $SRCS; do OBJS="$OBJS build/objx/$s.o"; done
# vulkan-1.dll as a delay-loaded import (as build.ps1 -Release)
{ echo "LIBRARY vulkan-1.dll"; echo "EXPORTS"; x86_64-w64-mingw32-nm -u $OBJS | sed 's/^ *U *//' | grep '^vk[A-Z]' | sort -u; } > build/objx/vulkan-1.def
x86_64-w64-mingw32-dlltool -d build/objx/vulkan-1.def -D vulkan-1.dll -y build/objx/libvulkan-1-delay.a
$CXX $OBJS build/objx/bryce_res.o -o build/Bryce.exe -mwindows -static build/objx/libvulkan-1-delay.a -s -lgdi32 -luser32 -lwinmm
echo "Build OK: build/Bryce.exe"

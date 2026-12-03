#!/bin/sh
# Step 6: every census on the current generator (seed 1); results in docs/verify/
cd /c/Users/user/Desktop/Bryce
mkdir -p docs/verify
B="g++ -std=c++17 -O2 -Isrc"
$B tools/biome_census.cpp src/gen.cpp src/blocks.cpp -o build/biome_census.exe -pthread
$B tools/site_census.cpp src/gen.cpp src/blocks.cpp -o build/site_census.exe
$B tools/mob_census.cpp src/gen.cpp src/blocks.cpp -o build/mob_census.exe -pthread
$B tools/cave_census.cpp src/gen.cpp src/blocks.cpp -o build/cave_census.exe -pthread
$B tools/block_census.cpp src/voxel.cpp src/gen.cpp src/blocks.cpp -o build/block_census.exe
$B tools/deposit_blocks.cpp src/voxel.cpp src/blocks.cpp -o build/deposit_blocks.exe
$B tools/ore_census.cpp src/voxel.cpp src/gen.cpp src/blocks.cpp -o build/ore_census.exe
./build/site_census.exe 1 64000 | cat > docs/verify/sites.txt
./build/mob_census.exe 1 65536 384 | cat > docs/verify/mobs.txt
./build/cave_census.exe 1 65536 512 64 | cat > docs/verify/caves.txt
./build/biome_census.exe 1 65536 16 | cat > docs/verify/biomes.txt
./build/ore_census.exe 1 2>/dev/null | cat > docs/verify/catalog.txt
./build/deposit_blocks.exe 1 2>/dev/null | cat > docs/verify/deposits.txt
./build/block_census.exe 1 300 32768 2>/dev/null | cat > docs/verify/blocks.txt
for f in sites mobs caves biomes catalog deposits blocks; do echo "== $f"; tail -1 docs/verify/$f.txt; done

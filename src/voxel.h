#pragma once
// The block world of the rebuilt game: 16x16 columns per chunk, 128 blocks tall, one unit per block.
// Generation is deterministic from the seed; only chunks the player changed are saved. No GPU here:
// meshes are built from it in mesh.cpp, and tests use it headless.
#include "blocks.h"
#include "bmath.h"
#include <cstdio>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

constexpr int CS = 16, CH = 128;  // chunk size and world height in blocks
constexpr int SEA = 48;           // still-water level (rivers and lakes are filled to it)

inline int64_t colKey(int x, int z) { return ((int64_t)x << 32) ^ (int64_t)(uint32_t)z; }
inline int64_t blockKey(int x, int y, int z) { return ((int64_t)(x & 0xFFFFFF) << 40) | ((int64_t)(y & 0xFFFF) << 24) | (int64_t)(z & 0xFFFFFF); }
inline void unpackKey(int64_t k, int& x, int& y, int& z) {
    x = (int)((k >> 40) & 0xFFFFFF); if (x & 0x800000) x -= 0x1000000;
    y = (int)((k >> 24) & 0xFFFF);
    z = (int)(k & 0xFFFFFF); if (z & 0x800000) z -= 0x1000000;
}
inline int fdiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

struct Chunk {
    int cx = 0, cz = 0;
    uint8_t b[CS * CS * CH];
    bool edited = false;    // differs from generation: saved
    bool meshDirty = true;  // needs a new mesh
    int mesh = -1;          // renderer mesh id (owned by mesh.cpp)
    uint8_t& at(int x, int y, int z) { return b[(y * CS + z) * CS + x]; }
    uint8_t get(int x, int y, int z) const { return b[(y * CS + z) * CS + x]; }
};

// Terrain generation (gen.cpp).
struct Gen {
    uint32_t seed = 1;
    float riverX(float z) const;                    // river centre line
    float height(float x, float z) const;           // ground height, before the river fills
    int surface(int x, int z) const { return (int)std::floor(height((float)x, (float)z)); }
    void fill(Chunk& c) const;                      // every block of a chunk
    v3 spawnPoint() const;                          // on the riverbank, standing height
    void clayBank(int& x, int& y, int& z) const;    // the guaranteed starter clay patch near spawn
};

struct VoxelWorld {
    Gen gen;
    std::unordered_map<int64_t, std::unique_ptr<Chunk>> chunks;

    void reset(uint32_t seed) { chunks.clear(); gen.seed = seed; }
    Chunk* chunk(int cx, int cz, bool create = true);
    uint8_t get(int x, int y, int z);  // generates the chunk on demand
    // Change a block; marks the chunk (and a neighbour at a border) for remeshing.
    void set(int x, int y, int z, uint8_t b);
    bool solid(int x, int y, int z) { return solidBlock(get(x, y, z)); }
    int topSolid(int x, int z);  // highest solid block, -1 if none
    // Drop chunks farther than r chunks from (cx, cz) that were never edited. Returns their mesh ids to free.
    void unloadFar(int cx, int cz, int r, std::vector<int>& freedMeshes);

    // Ray cast through blocks: first block hit that matches (solid or ground cover), its face normal.
    bool raycast(v3 o, v3 d, float maxDist, int& hx, int& hy, int& hz, int& nx, int& ny, int& nz, bool cover = true);
    // Axis-aligned box against solid blocks.
    bool boxHits(v3 mn, v3 mx);

    void save(FILE* f);  // edited chunks only
    bool load(FILE* f);
};

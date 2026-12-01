#pragma once
#include "bmath.h"
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>
#include <cmath>

struct Renderer;

// ---------- terrain ----------
float terrainBase(float x, float z);    // raw procedural height
float terrainSmooth(float x, float z);  // procedural height with set-piece flattening (generation only)
float terrainHeight(float x, float z);  // top of the solid blocks in this column (gameplay ground)
float groundBelow(float x, float y, float z);
void liquidPoke(int x, int y, int z);  // a block changed: let nearby water re-flow (liquids.cpp)  // top of the first solid block at or below y (caves, overhangs)
v3 terrainNormal(float x, float z);     // smooth normal (for slopes / placement tests)
enum Biome { BIOME_PLAINS, BIOME_FOREST, BIOME_DESERT, BIOME_MOUNTAIN, BIOME_SNOW, BIOME_JUNGLE, BIOME_SAVANNA, BIOME_SWAMP, BIOME_COUNT };
extern const char* BIOME_NAMES[BIOME_COUNT];
Biome biomeAt(float x, float z, float h);
constexpr float SEA_LEVEL = 0.0f;
constexpr float VOX = 2.0f;  // block size (same as the building grid)
inline int64_t gridKey(int x, int z) { return ((int64_t)x << 32) ^ (int64_t)(uint32_t)z; }

// ---------- voxels ----------
enum BlockType : uint8_t { B_AIR, B_GRASS, B_DIRT, B_SAND, B_REDSAND, B_STONE, B_SNOW, B_PLANKS, B_BRICKS, B_LOG,
                           B_LEAVES, B_BIRCH_LEAVES, B_NEEDLES, B_BIRCH_LOG, B_REDWOOD_LOG, B_PALM_LOG, B_CACTUS,
                           B_COPPER_ORE, B_IRON_ORE, B_GOLD_ORE, B_CRYSTAL_ORE, B_RUBY_ORE,
                           B_COBBLE, B_SMOOTH_STONE, B_CLAY, B_GLASS, B_GRAVEL, B_RED_BRICKS, B_BONE,
                           B_COPPER_BLOCK, B_IRON_BLOCK, B_GOLD_BLOCK, B_CRYSTAL_BLOCK, B_RUBY_BLOCK,
                           B_SMOKED_WOOD, B_TNT, B_COUNT };
inline bool isOre(uint8_t b) { return b >= B_COPPER_ORE && b <= B_RUBY_ORE; }
inline bool isLeafBlock(uint8_t b) { return b >= B_LEAVES && b <= B_NEEDLES; }
// Burnable blocks: wood, planks, leaves, smoked wood and TNT (TNT goes off instead of burning).
inline bool isFlammableBlock(uint8_t b) { return b == B_LOG || (b >= B_BIRCH_LOG && b <= B_PALM_LOG) || b == B_PLANKS || (b >= B_LEAVES && b <= B_NEEDLES) || b == B_SMOKED_WOOD || b == B_TNT; }
inline bool isLogBlock(uint8_t b) { return b == B_LOG || (b >= B_BIRCH_LOG && b <= B_PALM_LOG); }
int oreTier(uint8_t b);  // tool tier needed to mine it
// Atlas tile (8x8 texture) for a block face: f 0..5 = +x -x +y -y +z -z.
int blockTile(uint8_t t, int f);
v3 blockBaseColor(uint8_t t);
v3 tileTint(int tile);
bool lavaNatural(int x, int y, int z);
int lightAt(int x, int y, int z);  // (sky << 4 | block) at a cell, from the meshed chunk (15 << 4 = open sky if unknown)
void lightSourcesIn(int x0, int z0, int x1, int z1, std::vector<int>& out);  // building.cpp: x, y, z, level  // the world began with lava here (lakes deep down, rare surface pits)  // usual vertex colour of an atlas tile (textures.cpp)
extern const char* BLOCK_NAMES[B_COUNT];
inline int vfloor(float v) { return (int)std::floor(v / VOX); }
// Player edits: column -> list of (block y, type). Anything not listed is procedural.
extern std::unordered_map<int64_t, std::vector<std::pair<int, uint8_t>>> g_vox;
uint8_t blockAt(int bx, int by, int bz);
inline bool solidAt(int bx, int by, int bz) { return blockAt(bx, by, bz) != B_AIR; }
inline bool solidWorld(float x, float y, float z) { return solidAt(vfloor(x), vfloor(y), vfloor(z)); }
int surfaceTop(int bx, int bz);  // block index above the highest solid block
// Voxel ray cast: distance to the first solid block (or -1); optional hit block and face normal.
float raycastBlocks(v3 o, v3 d, float maxDist, int* hit = nullptr, int* normal = nullptr);

// ---------- items & resources ----------
enum Item { IT_WOOD, IT_STONE, IT_COPPER, IT_IRON, IT_GOLD, IT_CRYSTAL, IT_RUBY, IT_GEL, IT_BERRY, IT_DIRT, IT_SAND, IT_PLANKS, IT_BRICKS,
           IT_RAW_COPPER, IT_RAW_IRON, IT_RAW_GOLD,
           IT_COBBLE, IT_SMOOTH_STONE, IT_CLAY, IT_GLASS, IT_GRAVEL, IT_RED_BRICKS, IT_STICK, IT_BUCKET, IT_WATER_BUCKET,
           IT_BONE, IT_BONEMEAL, IT_BONE_BLOCK, IT_RAW_MEAT, IT_COOKED_MEAT, IT_LEATHER,
           IT_COPPER_BLOCK, IT_IRON_BLOCK, IT_GOLD_BLOCK, IT_CRYSTAL_BLOCK, IT_RUBY_BLOCK,
           IT_BIRCH_LOG, IT_REDWOOD_LOG, IT_PALM_LOG, IT_RED_SAND,
           IT_WHEAT_SEEDS, IT_WHEAT, IT_BREAD, IT_RAW_FISH, IT_COOKED_FISH,
           IT_LAVA_BUCKET, IT_ASH, IT_SULFUR, IT_FLINT, IT_SMOKED_WOOD, IT_TNT,
           // pottery (save v26): greenware by dryness, fired ware, shards, paper and the batch former
           IT_POT_WET, IT_POT_LEATHER, IT_POT_DRY, IT_POT, IT_POT_WATER, IT_SHARDS, IT_PAPER, IT_FORMER, IT_COUNT };
constexpr int IT_COUNT_V25 = IT_TNT + 1;  // items in save v25
inline bool isLogItem(int i) { return i == IT_WOOD || i == IT_BIRCH_LOG || i == IT_REDWOOD_LOG || i == IT_PALM_LOG; }
int foodValue(int item);  // HP restored when eaten (0 = not food)  // raw ores are smelted into ingots in a furnace
// Resource items that can be placed as full blocks (B_AIR if not placeable).
uint8_t itemBlock(int item);
int blockItem(uint8_t b);  // item dropped when the block is broken (-1 none)
extern const char* ITEM_NAMES[IT_COUNT];
extern const v3 ITEM_COLORS[IT_COUNT];

enum ResType {
    RES_PINE, RES_OAK, RES_BIRCH, RES_REDWOOD, RES_PALM, RES_CACTUS, RES_SNOWPINE, RES_BERRY,
    RES_ROCK, RES_COPPER, RES_IRON, RES_GOLD, RES_CRYSTAL, RES_RUBY, RES_ACACIA, RES_JUNGLE, RES_WILLOW, RES_COUNT
};
struct ResDef {
    const char* name;
    float hp, radius, hitHeight, hardness;
    Item item;
    int minYield, maxYield;
    int tier;       // tool tier needed
    bool tree;      // collision as trunk
};
extern const ResDef RES_DEFS[RES_COUNT];

struct Resource {
    v3 pos;
    float scale, yaw;
    float hp;
    uint32_t id;
    uint8_t type;
    bool alive;
    float shake;
    v3 hitCenter() const { return pos + v3{0, RES_DEFS[type].hitHeight * scale, 0}; }
    float hitRadius() const { return RES_DEFS[type].radius * scale; }
};

// Small decorations: grass tufts, flowers, shrubs, pebbles.
enum DecorType { DEC_GRASS, DEC_FLOWER, DEC_SHRUB, DEC_PEBBLE, DEC_REED };
struct Decor { v3 pos; v3 col; float scale, yaw; uint8_t type; };

// Ruins: small walled set pieces with a guarded chest.
struct Ruin { v3 c; uint32_t id; int tier; bool guardsSpawned; };

// Boss arenas.
enum ArenaKind { ARENA_WARDEN, ARENA_COLOSSUS, ARENA_TYRANT, ARENA_COUNT };
struct Arena { v3 pos; float radius; bool found; };
extern Arena g_arenas[ARENA_COUNT];
extern const char* ARENA_NAMES[ARENA_COUNT];
void findArenas();

struct Box { v3 mn, mx; };

constexpr float CHUNK_SIZE = 64.0f;
inline int VIEW_CHUNKS = 16;  // set from the settings menu

struct Chunk {
    int cx = 0, cz = 0;
    int mesh = -1;   // renderer terrain mesh id
    int lod = -1;    // 0 full blocks (with caves), 1 = 2x2 columns, 2 = 4x4 columns
    float minH = 0, maxH = 0;
    std::vector<Resource> res;
    std::vector<Resource> trees;  // procedural block trees (meshed as voxels; kept here for far-LOD drawing)
    std::vector<Decor> decor;
    std::vector<Ruin> ruins;
    // Full-detail meshing cache: the procedural blocks and trees of this chunk plus a 1-block border,
    // without player edits, for block rows baseY0..baseY1. Edits are laid over it, so a remesh skips the noise.
    std::vector<uint8_t> base;
    int baseY0 = 0, baseY1 = -1;
    std::vector<int> colTop;    // unedited surface top per column (with border)
    std::vector<v3> colGrass;   // and its grass colour
    std::vector<int> lavaRuns;  // natural lava surfaces: (x0, x1, y, z) runs, found when the chunk is meshed
    std::vector<uint8_t> light;  // block lighting: (sky << 4 | block) per cell, same layout as base, rows lightY0..
    int lightY0 = 0, lightH = 0;
    uint32_t lightSig = 0;      // hash of the light sources it was lit with (a change relights it)
};

struct World {
    std::unordered_map<int64_t, Chunk> chunks;
    std::unordered_map<uint32_t, double> depleted;  // resource id -> respawn time
    std::unordered_set<uint32_t> openedChests;
    std::unordered_set<int64_t> removedDecor;  // plants broken by the player (block column key)
    std::unordered_map<int64_t, Decor> placedDecor;  // plants placed by the player

    void init();
    void update(Renderer& r, v3 center, double time, int budget);
    Chunk* chunkAt(float x, float z);
    static int64_t key(int cx, int cz) { return ((int64_t)cx << 32) ^ (int64_t)(uint32_t)cz; }
    // Change one block and rebuild the affected chunk meshes.
    void setBlock(Renderer& r, int bx, int by, int bz, uint8_t type);
    void remesh(Renderer& r, Chunk& c, int lod);
    void releaseAll(Renderer& r);
    // Cutting the bottom log of an untouched natural tree fells all of it; returns false otherwise.
    struct FelledBlock { int x, y, z; uint8_t t; };
    bool fellTree(Renderer& r, int bx, int by, int bz, std::vector<FelledBlock>& out);
    // Grow a tree (RES_* type) whose trunk starts at this block; only fills air. Returns blocks placed.
    int growTree(Renderer& r, int bx, int by, int bz, int resType, uint32_t seed);
    // Trees grown from saplings (player blocks, but they still fell when cut at the base).
    struct GrownTree { int x, y, z; uint8_t type; uint32_t seed; };
    std::vector<GrownTree> grownTrees;

    template <class F> void forNearbyRes(v3 p, float rad, F f) {
        int x0 = (int)std::floor((p.x - rad) / CHUNK_SIZE), x1 = (int)std::floor((p.x + rad) / CHUNK_SIZE);
        int z0 = (int)std::floor((p.z - rad) / CHUNK_SIZE), z1 = (int)std::floor((p.z + rad) / CHUNK_SIZE);
        for (int cz = z0; cz <= z1; cz++)
            for (int cx = x0; cx <= x1; cx++) {
                auto it = chunks.find(key(cx, cz));
                if (it == chunks.end()) continue;
                for (auto& r : it->second.res)
                    if (r.alive) {
                        float dx = r.pos.x - p.x, dz = r.pos.z - p.z;
                        if (dx * dx + dz * dz < rad * rad) f(r);
                    }
            }
    }
    template <class F> void forNearbyRuins(v3 p, float rad, F f) {
        int x0 = (int)std::floor((p.x - rad) / CHUNK_SIZE), x1 = (int)std::floor((p.x + rad) / CHUNK_SIZE);
        int z0 = (int)std::floor((p.z - rad) / CHUNK_SIZE), z1 = (int)std::floor((p.z + rad) / CHUNK_SIZE);
        for (int cz = z0; cz <= z1; cz++)
            for (int cx = x0; cx <= x1; cx++) {
                auto it = chunks.find(key(cx, cz));
                if (it == chunks.end()) continue;
                for (auto& r : it->second.ruins) f(r);
            }
    }

private:
    void genMesh(Chunk& c, Renderer& r, int lod);
    void genContent(Chunk& c, double time);
};

// Ruin geometry (walls as boxes, chest position).
void ruinBoxes(const Ruin& r, std::vector<Box>& out);
v3 ruinChest(const Ruin& r);
// Arena pillars as boxes.
void arenaBoxes(int kind, std::vector<Box>& out);

float raycastTerrain(v3 o, v3 d, float maxDist);

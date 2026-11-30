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
float terrainHeight(float x, float z);  // with set-piece flattening and player digging
v3 terrainNormal(float x, float z);
enum Biome { BIOME_PLAINS, BIOME_FOREST, BIOME_DESERT, BIOME_MOUNTAIN, BIOME_SNOW, BIOME_COUNT };
extern const char* BIOME_NAMES[BIOME_COUNT];
Biome biomeAt(float x, float z, float h);
constexpr float SEA_LEVEL = 0.0f;
constexpr float GRID = 2.0f;  // terrain vertex spacing

// Player digging: per-vertex height deltas.
extern std::unordered_map<int64_t, float> g_edits;
inline int64_t gridKey(int x, int z) { return ((int64_t)x << 32) ^ (int64_t)(uint32_t)z; }

// ---------- items & resources ----------
enum Item { IT_WOOD, IT_STONE, IT_COPPER, IT_IRON, IT_GOLD, IT_CRYSTAL, IT_RUBY, IT_GEL, IT_BERRY, IT_COUNT };
extern const char* ITEM_NAMES[IT_COUNT];
extern const v3 ITEM_COLORS[IT_COUNT];

enum ResType {
    RES_PINE, RES_OAK, RES_BIRCH, RES_REDWOOD, RES_PALM, RES_CACTUS, RES_SNOWPINE, RES_BERRY,
    RES_ROCK, RES_COPPER, RES_IRON, RES_GOLD, RES_CRYSTAL, RES_RUBY, RES_COUNT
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
constexpr int VIEW_CHUNKS = 11;

struct Chunk {
    int cx = 0, cz = 0;
    int slot = -1;
    float minH = 0, maxH = 0;
    std::vector<Resource> res;
    std::vector<Decor> decor;
    std::vector<Ruin> ruins;
};

struct World {
    std::unordered_map<int64_t, Chunk> chunks;
    std::unordered_map<uint32_t, double> depleted;  // resource id -> respawn time
    std::unordered_set<uint32_t> openedChests;
    std::vector<int> freeSlots;
    std::vector<std::pair<int, uint64_t>> pendingFree;  // slot, frame freed

    void init();
    void update(Renderer& r, v3 center, double time, int budget);
    Chunk* chunkAt(float x, float z);
    static int64_t key(int cx, int cz) { return ((int64_t)cx << 32) ^ (int64_t)(uint32_t)cz; }
    // Lower (amount>0) the terrain around p and rebuild affected chunk meshes.
    void dig(Renderer& r, v3 p, float radius, float amount);
    void remesh(Renderer& r, Chunk& c);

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
    void genMesh(Chunk& c, Renderer& r);
    void genContent(Chunk& c, double time);
};

// Ruin geometry (walls as boxes, chest position).
void ruinBoxes(const Ruin& r, std::vector<Box>& out);
v3 ruinChest(const Ruin& r);
// Arena pillars as boxes.
void arenaBoxes(int kind, std::vector<Box>& out);

float raycastTerrain(v3 o, v3 d, float maxDist);

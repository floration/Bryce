#pragma once
#include "bmath.h"
#include <vector>
#include <unordered_map>
#include <cstdint>

struct Renderer;

// ---------- terrain ----------
float terrainHeight(float x, float z);
v3 terrainNormal(float x, float z);
enum Biome { BIOME_PLAINS, BIOME_FOREST, BIOME_DESERT, BIOME_MOUNTAIN, BIOME_SNOW, BIOME_COUNT };
extern const char* BIOME_NAMES[BIOME_COUNT];
Biome biomeAt(float x, float z, float h);
constexpr float SEA_LEVEL = 0.0f;

// ---------- items & resources ----------
enum Item { IT_WOOD, IT_STONE, IT_COPPER, IT_IRON, IT_GOLD, IT_CRYSTAL, IT_RUBY, IT_GEL, IT_COUNT };
extern const char* ITEM_NAMES[IT_COUNT];
extern const v3 ITEM_COLORS[IT_COUNT];

enum ResType { RES_PINE, RES_OAK, RES_ROCK, RES_COPPER, RES_IRON, RES_GOLD, RES_CRYSTAL, RES_RUBY, RES_COUNT };
struct ResDef {
    const char* name;
    float hp, radius, hitHeight, hardness;
    Item item;
    int minYield, maxYield;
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

constexpr float CHUNK_SIZE = 64.0f;
constexpr int VIEW_CHUNKS = 11;

struct Chunk {
    int cx = 0, cz = 0;
    int slot = -1;
    float minH = 0, maxH = 0;
    std::vector<Resource> res;
};

struct World {
    std::unordered_map<int64_t, Chunk> chunks;
    std::unordered_map<uint32_t, double> depleted;  // resource id -> respawn time
    std::vector<int> freeSlots;
    std::vector<std::pair<int, uint64_t>> pendingFree;  // slot, frame freed

    void init();
    // Generates nearby chunks (budgeted per call) and evicts far ones.
    void update(Renderer& r, v3 center, double time, int budget);
    Chunk* chunkAt(float x, float z);
    static int64_t key(int cx, int cz) { return ((int64_t)cx << 32) ^ (int64_t)(uint32_t)cz; }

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

private:
    void generate(Chunk& c, Renderer& r, double time);
};

// Ray vs terrain; returns distance or -1.
float raycastTerrain(v3 o, v3 d, float maxDist);

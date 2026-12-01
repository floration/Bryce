// Procedural terrain, rivers, biomes, resources, decorations, set pieces and chunk streaming.
#include "world.h"
#include "vkr.h"
#include "lightmap.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

const char* BIOME_NAMES[BIOME_COUNT] = {"Meadows", "Forest", "Red Desert", "Highlands", "Snowcaps", "Jungle", "Savanna", "Swamp"};
const char* ITEM_NAMES[IT_COUNT] = {"Oak log", "Stone", "Copper ingot", "Iron ingot", "Gold ingot", "Crystal", "Ruby", "Gel", "Berry", "Dirt", "Sand", "Planks", "Stone bricks",
                                       "Raw copper", "Raw iron", "Raw gold",
                                       "Cobblestone", "Smooth stone", "Clay", "Glass", "Gravel", "Bricks", "Stick", "Bucket", "Water bucket",
                                       "Bone", "Bonemeal", "Bone block", "Raw meat", "Cooked meat", "Leather",
                                       "Copper block", "Iron block", "Gold block", "Crystal block", "Ruby block",
                                       "Birch log", "Redwood log", "Palm log", "Red sand",
                                       "Wheat seeds", "Wheat", "Bread", "Raw fish", "Cooked fish",
                                       "Lava bucket", "Ash", "Sulfur", "Flint", "Smoked wood", "TNT",
                                       "Wet pot", "Leather-hard pot", "Dry pot", "Clay pot", "Pot of water", "Pottery shards", "Blank paper", "Pot former"};
const char* BLOCK_NAMES[B_COUNT] = {"Air", "Grass", "Dirt", "Sand", "Red sand", "Stone", "Snow", "Planks", "Stone bricks", "Log",
                                    "Leaves", "Birch leaves", "Pine needles", "Birch log", "Redwood log", "Palm log", "Cactus",
                                    "Copper ore", "Iron ore", "Gold ore", "Crystal ore", "Ruby ore",
                                    "Cobblestone", "Smooth stone", "Clay", "Glass", "Gravel", "Bricks", "Bone block",
                                    "Copper block", "Iron block", "Gold block", "Crystal block", "Ruby block",
                                    "Smoked wood", "TNT"};
const v3 ITEM_COLORS[IT_COUNT] = {{0.55f, 0.36f, 0.2f}, {0.6f, 0.6f, 0.62f}, {0.9f, 0.48f, 0.25f}, {0.75f, 0.78f, 0.85f},
                                  {1.0f, 0.8f, 0.2f},   {0.35f, 0.9f, 1.0f},  {1.0f, 0.15f, 0.3f},  {0.5f, 1.0f, 0.4f}, {0.85f, 0.2f, 0.55f}, {0.45f, 0.33f, 0.22f},
                                  {0.86f, 0.78f, 0.55f}, {0.72f, 0.53f, 0.32f}, {0.55f, 0.55f, 0.58f},
                                  {0.75f, 0.42f, 0.25f}, {0.72f, 0.62f, 0.55f}, {0.85f, 0.7f, 0.25f},
                                  {0.5f, 0.49f, 0.47f}, {0.62f, 0.62f, 0.62f}, {0.62f, 0.64f, 0.7f}, {0.8f, 0.92f, 1.0f}, {0.52f, 0.5f, 0.48f},
                                  {0.62f, 0.3f, 0.24f}, {0.55f, 0.38f, 0.2f}, {0.72f, 0.74f, 0.78f}, {0.3f, 0.5f, 0.95f},
                                  {0.92f, 0.9f, 0.82f}, {0.95f, 0.95f, 0.98f}, {0.9f, 0.88f, 0.8f}, {0.88f, 0.38f, 0.38f}, {0.62f, 0.36f, 0.2f}, {0.6f, 0.38f, 0.22f},
                                  {0.9f, 0.5f, 0.3f}, {0.8f, 0.82f, 0.88f}, {1.0f, 0.82f, 0.25f}, {0.35f, 0.9f, 1.0f}, {1.0f, 0.2f, 0.32f},
                                  {0.85f, 0.85f, 0.8f}, {0.5f, 0.24f, 0.14f}, {0.55f, 0.42f, 0.28f}, {0.74f, 0.4f, 0.22f}, {0.55f, 0.6f, 0.3f}, {0.85f, 0.7f, 0.35f}, {0.75f, 0.5f, 0.25f}, {0.55f, 0.65f, 0.7f}, {0.75f, 0.5f, 0.3f}, {0.72f, 0.74f, 0.78f}, {0.55f, 0.53f, 0.5f}, {0.85f, 0.78f, 0.25f}, {0.3f, 0.3f, 0.32f}, {0.16f, 0.13f, 0.11f}, {0.75f, 0.25f, 0.18f},
                                  {0.42f, 0.38f, 0.36f}, {0.55f, 0.5f, 0.46f}, {0.74f, 0.69f, 0.62f}, {0.72f, 0.42f, 0.28f}, {0.45f, 0.55f, 0.75f}, {0.62f, 0.36f, 0.26f}, {0.92f, 0.89f, 0.8f}, {0.6f, 0.44f, 0.27f}};
//                                   name              hp  rad   hitH  hard item       yield tier tree
const ResDef RES_DEFS[RES_COUNT] = {{"Pine tree", 30, 1.3f, 2.5f, 1.0f, IT_WOOD, 3, 5, 0, true},
                                    {"Oak tree", 30, 1.6f, 2.8f, 1.0f, IT_WOOD, 4, 6, 0, true},
                                    {"Birch tree", 24, 1.2f, 2.5f, 1.0f, IT_WOOD, 3, 4, 0, true},
                                    {"Redwood", 70, 2.0f, 3.5f, 1.2f, IT_WOOD, 8, 12, 0, true},
                                    {"Palm tree", 26, 1.2f, 2.5f, 1.0f, IT_WOOD, 3, 4, 0, true},
                                    {"Cactus", 18, 1.0f, 1.5f, 0.8f, IT_WOOD, 1, 3, 0, true},
                                    {"Snowy pine", 34, 1.3f, 2.5f, 1.0f, IT_WOOD, 3, 5, 0, true},
                                    {"Berry bush", 10, 1.0f, 0.6f, 0.5f, IT_BERRY, 2, 4, 0, false},
                                    {"Boulder", 40, 1.1f, 0.6f, 1.5f, IT_COBBLE, 3, 5, 0, false},
                                    {"Copper vein", 36, 1.1f, 0.6f, 2.0f, IT_COPPER, 2, 4, 1, false},
                                    {"Iron vein", 40, 1.1f, 0.6f, 3.0f, IT_IRON, 2, 4, 2, false},
                                    {"Gold vein", 40, 1.1f, 0.6f, 3.0f, IT_GOLD, 2, 3, 3, false},
                                    {"Crystal cluster", 45, 1.0f, 0.9f, 4.0f, IT_CRYSTAL, 2, 3, 3, false},
                                    {"Ruby cluster", 45, 1.0f, 0.9f, 4.0f, IT_RUBY, 1, 3, 4, false},
                                    {"Acacia tree", 30, 1.4f, 2.8f, 1.0f, IT_WOOD, 3, 5, 0, true},
                                    {"Jungle tree", 70, 2.0f, 4.0f, 1.2f, IT_WOOD, 8, 12, 0, true},
                                    {"Willow tree", 30, 1.6f, 2.8f, 1.0f, IT_WOOD, 4, 6, 0, true}};
const char* ARENA_NAMES[ARENA_COUNT] = {"Grove Warden", "Dune Colossus", "Prism Tyrant"};
Arena g_arenas[ARENA_COUNT];
std::unordered_map<int64_t, std::vector<std::pair<int, uint8_t>>> g_vox;

// ---------- noise ----------
static inline float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }
static inline float grad(int x, int y, uint32_t s, float dx, float dy) {
    uint32_t h = hash3(x, y, s);
    float a = (h & 0xffff) * (2 * PI / 65536.0f);
    return std::cos(a) * dx + std::sin(a) * dy;
}
static float perlin(float x, float y, uint32_t s) {
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float xf = x - xi, yf = y - yi;
    float u = fade(xf), v = fade(yf);
    float a = grad(xi, yi, s, xf, yf), b = grad(xi + 1, yi, s, xf - 1, yf);
    float c = grad(xi, yi + 1, s, xf, yf - 1), d = grad(xi + 1, yi + 1, s, xf - 1, yf - 1);
    return lerpf(lerpf(a, b, u), lerpf(c, d, u), v) * 1.41f;
}
static float fbm(float x, float y, int oct, uint32_t s) {
    float sum = 0, amp = 0.5f, f = 1;
    for (int i = 0; i < oct; i++) {
        sum += amp * perlin(x * f, y * f, s + i * 31);
        f *= 2.02f;
        amp *= 0.5f;
    }
    return sum;
}
static float ridged(float x, float y, int oct, uint32_t s) {
    float sum = 0, amp = 0.55f, f = 1, prev = 1;
    for (int i = 0; i < oct; i++) {
        float n = 1.0f - std::fabs(perlin(x * f, y * f, s + i * 17));
        n *= n;
        sum += n * amp * prev;
        prev = clampf(n * 1.4f, 0, 1);
        f *= 2.1f;
        amp *= 0.5f;
    }
    return sum;
}

float terrainBase(float x, float z) {
    float c = fbm(x * 0.0009f, z * 0.0009f, 4, 11);           // continents
    float hills = fbm(x * 0.0045f, z * 0.0045f, 4, 23) * 16;  // rolling hills
    float dunes = 0;
    float mmask = smoothstepf(0.02f, 0.42f, c);
    float r = ridged(x * 0.0026f, z * 0.0026f, 5, 37);
    float mount = r * r * 210 * mmask;
    float h = c * 50 + 10 + hills + mount;
    // Mesa terraces in some regions (classic Bryce look).
    float mesa = smoothstepf(0.18f, 0.42f, fbm(x * 0.0011f + 50, z * 0.0011f, 3, 41));
    if (mesa > 0 && h > 4) {
        float step = 13.0f, q = h / step, fl = std::floor(q), fr = q - fl;
        float terr = (fl + smoothstepf(0.3f, 0.7f, fr)) * step;
        h = lerpf(h, terr, mesa * 0.85f);
    }
    (void)dunes;
    // Swamps: wet lowlands flatten into marshes hovering around sea level, pocked with pools.
    float wet = fbm(x * 0.0013f + 700, z * 0.0013f - 300, 2, 59);
    float marsh = smoothstepf(0.16f, 0.28f, wet) * smoothstepf(26, 10, h);
    if (marsh > 0) h = lerpf(h, 1.2f + hills * 0.12f + perlin(x * 0.05f, z * 0.05f, 83) * 2.2f, marsh);
    // Rivers: thin winding valleys carved below sea level.
    float wx = x + perlin(x * 0.004f, z * 0.004f, 71) * 60, wz = z + perlin(x * 0.004f + 9, z * 0.004f, 73) * 60;
    float rv = 1.0f - std::fabs(perlin(wx * 0.0013f, wz * 0.0013f, 67));
    float bank = smoothstepf(0.94f, 0.975f, rv) * (1.0f - smoothstepf(110, 170, h));
    if (bank > 0) {
        float bed = lerpf(-3.0f, h * 0.5f, smoothstepf(0.995f, 0.96f, rv));
        h = lerpf(h, std::min(h, bed), bank);
    }
    // Lookout plateau around spawn for the player's first base.
    float d = std::sqrt(x * x + z * z);
    float sp = smoothstepf(140, 50, d);
    h = lerpf(h, 32 + hills * 0.25f, sp);
    return h;
}

float terrainSmooth(float x, float z) {
    float h = terrainBase(x, z);
    for (auto& a : g_arenas) {
        if (!a.found) continue;
        float dx = x - a.pos.x, dz = z - a.pos.z, d2 = dx * dx + dz * dz, R = a.radius + 30;
        if (d2 < R * R) h = lerpf(h, a.pos.y, smoothstepf(R, a.radius + 4, std::sqrt(d2)));
    }
    return h;
}

v3 terrainNormal(float x, float z) {
    float e = 1.0f;
    float hx = terrainSmooth(x + e, z) - terrainSmooth(x - e, z);
    float hz = terrainSmooth(x, z + e) - terrainSmooth(x, z - e);
    return norm({-hx, 2 * e, -hz});
}

static float biomeNoise(float x, float z) { return fbm(x * 0.0016f + 300, z * 0.0016f, 2, 53); }

static float wetNoise(float x, float z) { return fbm(x * 0.0013f + 700, z * 0.0013f - 300, 2, 59); }
// Biomes come from height, a temperature-ish noise and a wetness noise.
Biome biomeAt(float x, float z, float h) {
    if (h > 150) return BIOME_SNOW;
    if (h > 80) return BIOME_MOUNTAIN;
    float b = biomeNoise(x, z), w = wetNoise(x, z);
    if (w > 0.2f && h < 16) return BIOME_SWAMP;  // wet lowlands
    if (b > 0.22f) return w > 0.1f ? BIOME_JUNGLE : w > -0.06f ? BIOME_SAVANNA : BIOME_DESERT;
    if (b > 0.12f && w > -0.06f && w < 0.1f) return BIOME_SAVANNA;
    if (b < -0.12f) return BIOME_FOREST;
    return BIOME_PLAINS;
}

static v3 terrainColor(float x, float z, float h, v3 n) {
    float t = biomeNoise(x, z);
    Biome b = biomeAt(x, z, h);
    float steep = 1.0f - n.y;
    float var = fbm(x * 0.02f, z * 0.02f, 2, 91);
    v3 grass = lerp3(v3{0.32f, 0.45f, 0.17f}, v3{0.44f, 0.49f, 0.20f}, clampf(var + 0.5f, 0, 1));
    v3 forest{0.17f, 0.32f, 0.11f}, sand{0.82f, 0.72f, 0.5f}, red{0.72f, 0.36f, 0.2f};
    v3 rock{0.48f, 0.44f, 0.40f}, snow{0.93f, 0.92f, 0.89f}, beach{0.86f, 0.8f, 0.6f}, mud{0.36f, 0.3f, 0.22f};
    v3 ground = lerp3(grass, forest, smoothstepf(-0.02f, -0.18f, t));
    ground = lerp3(ground, lerp3(sand, red, smoothstepf(0.0f, 1.0f, std::fabs(std::sin(h * 0.12f)))), smoothstepf(0.14f, 0.28f, t));
    if (h < 2.5f) ground = lerp3(beach, ground, smoothstepf(1.0f, 2.5f, h));
    if (h < 0) ground = lerp3(mud, v3{0.45f, 0.42f, 0.33f}, clampf(var + 0.5f, 0, 1));
    if (b == BIOME_JUNGLE) ground = lerp3(v3{0.20f, 0.45f, 0.13f}, v3{0.28f, 0.52f, 0.15f}, clampf(var + 0.5f, 0, 1));
    if (b == BIOME_SAVANNA) ground = lerp3(v3{0.5f, 0.52f, 0.2f}, v3{0.6f, 0.56f, 0.24f}, clampf(var + 0.5f, 0, 1));
    if (b == BIOME_SWAMP && h >= 0) ground = lerp3(v3{0.26f, 0.34f, 0.16f}, v3{0.33f, 0.38f, 0.2f}, clampf(var + 0.5f, 0, 1));
    v3 c = lerp3(ground, b == BIOME_DESERT ? red * 0.85f : rock, smoothstepf(0.22f, 0.42f, steep));
    c = lerp3(c, rock, smoothstepf(70, 110, h) * 0.7f);
    float snowLine = 135 + fbm(x * 0.01f, z * 0.01f, 2, 61) * 20;
    c = lerp3(c, snow, smoothstepf(snowLine, snowLine + 15, h) * smoothstepf(0.55f, 0.25f, steep));
    return c;
}

// ---------- voxels ----------
static float vhash3(int x, int y, int z, uint32_t s) { return (hash3(x * 73856093 ^ z, y, s) & 0xffffff) / 16777215.0f; }
static float vnoise3(float x, float y, float z, uint32_t s) {
    int xi = (int)std::floor(x), yi = (int)std::floor(y), zi = (int)std::floor(z);
    float fx = x - xi, fy = y - yi, fz = z - zi;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy); fz = fz * fz * (3 - 2 * fz);
    float c[8];
    for (int i = 0; i < 8; i++) c[i] = vhash3(xi + (i & 1), yi + ((i >> 1) & 1), zi + ((i >> 2) & 1), s);
    float x0 = lerpf(c[0], c[1], fx), x1 = lerpf(c[2], c[3], fx), x2 = lerpf(c[4], c[5], fx), x3 = lerpf(c[6], c[7], fx);
    return lerpf(lerpf(x0, x1, fy), lerpf(x2, x3, fy), fz);
}

// Procedural column top (block index above the last solid block), cached.
static std::unordered_map<int64_t, int> g_topCache;
static std::unordered_map<int64_t, int> g_surfCache;  // surfaceTop of unedited columns
static int procTop(int bx, int bz) {
    int64_t k = gridKey(bx, bz);
    auto it = g_topCache.find(k);
    if (it != g_topCache.end()) return it->second;
    if (g_topCache.size() > 1500000) g_topCache.clear();
    int t = (int)std::floor(terrainSmooth((bx + 0.5f) * VOX, (bz + 0.5f) * VOX) / VOX + 0.5f);
    g_topCache[k] = t;
    return t;
}

// Winding tunnels a few blocks under the surface, with occasional openings.
// Caves: winding tunnels (two noise fields crossing zero) from just below the surface down to ~60 blocks,
// plus big caverns (3D noise blobs) from 10 blocks down that get more common with depth. Under seas and lakes
// a 5-block rock lid keeps them dry.
static const int CAVE_DEPTH = 64;
static bool caveMouth(int bx, int bz) { return perlin(bx * VOX * 0.006f, bz * VOX * 0.006f, 4242) > 0.38f; }  // cave mouths break the surface here
static bool caveAt(int bx, int by, int bz, int top, bool mouth) {
    int depth = top - by;
    if (top * VOX < 2.0f && depth < 6) return false;  // keep a lid under water
    float x = bx * VOX, y = by * VOX, z = bz * VOX;
    if (depth < (mouth ? 0 : 3) || depth > CAVE_DEPTH) return false;
    if (depth >= 10) {  // caverns
        float c = vnoise3(x * 0.011f, y * 0.022f, z * 0.011f, 77);
        float need = 0.73f - 0.06f * clampf((depth - 10) / 40.0f, 0, 1);
        if (c > need) return true;
    }
    if (depth > 60) return false;
    float a = vnoise3(x * 0.028f, y * 0.05f, z * 0.028f, 11) - 0.5f;
    float b = vnoise3(x * 0.028f + 37.0f, y * 0.05f, z * 0.028f, 29) - 0.5f;
    float wide = 0.0045f + 0.0035f * clampf((depth - 15) / 30.0f, 0, 1);  // tunnels widen deeper down
    return a * a + b * b < wide;
}

static uint8_t surfaceType(int bx, int bz, int top) {
    float x = (bx + 0.5f) * VOX, z = (bz + 0.5f) * VOX, h = top * VOX;
    v3 n = terrainNormal(x, z);
    Biome b = biomeAt(x, z, h);
    if (b == BIOME_SNOW && n.y > 0.55f) return B_SNOW;
    if (n.y < 0.62f || (b == BIOME_MOUNTAIN && n.y < 0.8f)) return B_STONE;
    if (h < 2.5f) return B_SAND;
    if (b == BIOME_DESERT) return perlin(x * 0.01f, z * 0.01f, 333) > 0.0f ? B_REDSAND : B_SAND;
    return B_GRASS;
}

int oreTier(uint8_t b) {
    switch (b) {
    case B_COPPER_ORE: return 1;
    case B_IRON_ORE: return 2;
    case B_GOLD_ORE: case B_CRYSTAL_ORE: return 3;
    case B_RUBY_ORE: return 4;
    default: return 0;
    }
}
// Ore veins inside stone: blobs from 3D noise, the ore type picked per 4x4x4 cell and by depth below the surface.
static uint8_t stoneOrOre(int bx, int by, int bz, int depth) {
    float n = vnoise3(bx * 0.42f, by * 0.42f, bz * 0.42f, 6061);
    if (n < 0.62f) return B_STONE;
    if (n < 0.74f) return vhash3(bx >> 3, by >> 3, bz >> 3, 6063) < 0.08f ? (uint8_t)B_GRAVEL : (uint8_t)B_STONE;  // gravel pockets
    float r = vhash3(bx >> 2, by >> 2, bz >> 2, 6062);
    if (depth >= 14 && r < 0.12f) return B_RUBY_ORE;
    if (depth >= 10 && r < 0.26f) return B_CRYSTAL_ORE;
    if (depth >= 7 && r < 0.42f) return B_GOLD_ORE;
    if (depth >= 3 && r < 0.72f) return B_IRON_ORE;
    return B_COPPER_ORE;
}
// The per-column parts of procBlock (worked out once per column when a whole chunk is built).
// ---------- lava ----------
// Deep lava lakes: cave air at or below LAVA_Y (absolute) under the lake mask fills with lava. Rare surface lava
// pits: a two-deep hollow in flat-ish dry land (carved by procBlockC), full of lava.
static const int LAVA_Y = -26;
static bool lakeMask(int bx, int bz) { return perlin(bx * VOX * 0.0025f, bz * VOX * 0.0025f, 8191) > 0.0f; }
static bool lavaPitColumn(int bx, int bz, int top) {
    if (top * VOX < 6.0f) return false;
    float x = bx * VOX, z = bz * VOX;
    if (x * x + z * z < 160.0f * 160.0f) return false;  // not by the spawn
    return perlin(x * 0.0035f, z * 0.0035f, 31337) > 0.5f && perlin(x * 0.02f, z * 0.02f, 31338) > -0.2f;
}
struct ColInfo {
    int top;
    bool mouth;
    uint8_t surf;
    float bed;  // lake and sea bed noise (clay and gravel patches)
    bool pit;   // a surface lava pit
};
static ColInfo colInfo(int bx, int bz, int top) {
    ColInfo c{top, caveMouth(bx, bz), surfaceType(bx, bz, top), 0.0f, lavaPitColumn(bx, bz, top)};
    if (c.surf == B_SAND && top * VOX < 1.0f) c.bed = perlin(bx * 0.09f, bz * 0.09f, 4711);
    return c;
}
static uint8_t procBlockC(int bx, int by, int bz, const ColInfo& ci) {
    int top = ci.top;
    if (by >= top) return B_AIR;
    if (ci.pit && by >= top - 2) return B_AIR;  // the lava pit's hollow
    if (caveAt(bx, by, bz, top, ci.mouth)) return B_AIR;
    if (by == top - 1) {
        uint8_t s = ci.surf;
        if (s == B_SAND && top * VOX < 1.0f) {  // sea and lake beds
            if (ci.bed > 0.28f) return B_CLAY;
            if (ci.bed < -0.32f) return B_GRAVEL;
        }
        return s == B_STONE ? stoneOrOre(bx, by, bz, 1) : s;  // bare rock (mountain sides) can show ore
    }
    if (by >= top - 4) {
        uint8_t s = ci.surf;
        if (s == B_SAND && top * VOX < 1.0f && by >= top - 2) {  // lake and sea beds: patches of clay and gravel under the sand
            if (ci.bed > 0.28f) return B_CLAY;
            if (ci.bed < -0.32f) return B_GRAVEL;
        }
        if (s == B_SAND || s == B_REDSAND) return s;
        if (s == B_STONE || s == B_SNOW) return stoneOrOre(bx, by, bz, top - by);
        return B_DIRT;
    }
    return stoneOrOre(bx, by, bz, top - by);
}
static uint8_t procBlock(int bx, int by, int bz, int top);
// Where the world started out with lava (main thread only: uses the height cache).
static int procTop(int bx, int bz);
bool lavaNatural(int x, int y, int z) {
    int top = procTop(x, z);
    if (y >= top) return false;
    if (y >= top - 2 && lavaPitColumn(x, z, top)) return true;
    if (y > LAVA_Y || y >= top - 6 || !lakeMask(x, z)) return false;
    return procBlock(x, y, z, top) == B_AIR;
}
static uint8_t procBlock(int bx, int by, int bz, int top) {
    if (by >= top) return B_AIR;
    if (by < top - 4) return caveAt(bx, by, bz, top, false) ? (uint8_t)B_AIR : stoneOrOre(bx, by, bz, top - by);  // mouths only matter near the top
    return procBlockC(bx, by, bz, colInfo(bx, bz, top));
}

// ---------- trees as blocks ----------
// Trees are procedural voxels: each chunk's tree list is deterministic, and the blocks of every tree
// that reaches into a chunk are cached per chunk column. Player edits (g_vox) override them.
static void genObjects(Chunk& c);
template <class F> static void forTreeBlocks(const Resource& r, F emit) {
    int bx = vfloor(r.pos.x), bz = vfloor(r.pos.z), by = (int)std::lround(r.pos.y / VOX);
    auto put = [&](int i, int j, int k, uint8_t t) { emit(bx + i, by + j, bz + k, t); };
    auto keep = [&](int i, int j, int k, int salt, float p) { return ((hash3(i * 31 + j, k * 17 + (int)r.id, salt) & 1023) / 1023.0f) < p; };
    int h = 3 + (int)((r.scale - 0.8f) * 4.0f);
    switch (r.type) {
    case RES_OAK:
        for (int y = 0; y < h; y++) put(0, y, 0, B_LOG);
        for (int y = h - 1; y <= h + 1; y++) {
            int rad = y == h + 1 ? 1 : 2;
            for (int z = -rad; z <= rad; z++)
                for (int x = -rad; x <= rad; x++) {
                    if (x == 0 && z == 0 && y < h) continue;
                    if (std::abs(x) == rad && std::abs(z) == rad && !keep(x, y, z, 1, 0.35f)) continue;
                    put(x, y, z, B_LEAVES);
                }
        }
        put(0, h + 2, 0, B_LEAVES);
        break;
    case RES_BIRCH:
        for (int y = 0; y < h + 1; y++) put(0, y, 0, B_BIRCH_LOG);
        for (int y = h; y <= h + 2; y++)
            for (int z = -1; z <= 1; z++)
                for (int x = -1; x <= 1; x++) {
                    if (x == 0 && z == 0 && y <= h) continue;
                    if (std::abs(x) + std::abs(z) == 2 && !keep(x, y, z, 2, 0.5f)) continue;
                    put(x, y, z, B_BIRCH_LEAVES);
                }
        put(0, h + 3, 0, B_BIRCH_LEAVES);
        break;
    case RES_PINE:
    case RES_SNOWPINE: {
        bool snow = r.type == RES_SNOWPINE;
        int th = h + 1;
        for (int y = 0; y < th; y++) put(0, y, 0, B_LOG);
        static const int tiers[6] = {2, 1, 2, 1, 1, 0};
        for (int t = 0; t < 6; t++) {
            int y = 1 + t, rad = tiers[t];
            for (int z = -rad; z <= rad; z++)
                for (int x = -rad; x <= rad; x++) {
                    if (x == 0 && z == 0 && y < th) continue;
                    if (rad == 2 && std::abs(x) == 2 && std::abs(z) == 2) continue;
                    bool top = snow && (t == 5 || rad == 0 || (t + 1 < 6 && (std::abs(x) > tiers[t + 1] || std::abs(z) > tiers[t + 1])));
                    put(x, y, z, top ? B_SNOW : B_NEEDLES);
                }
        }
        put(0, 7, 0, snow ? B_SNOW : B_NEEDLES);
        break;
    }
    case RES_REDWOOD: {
        int th = h + 5;
        for (int y = 0; y < th; y++)
            for (int z = 0; z <= 1; z++)
                for (int x = 0; x <= 1; x++) put(x, y, z, B_REDWOOD_LOG);
        static const int tiers[5] = {3, 2, 3, 2, 1};
        for (int t = 0; t < 5; t++) {
            int y = th - 4 + t, rad = tiers[t];
            for (int z = -rad; z <= rad + 1; z++)
                for (int x = -rad; x <= rad + 1; x++) {
                    if (x >= 0 && x <= 1 && z >= 0 && z <= 1 && y < th) continue;
                    float cx = x - 0.5f, cz = z - 0.5f;
                    if (cx * cx + cz * cz > (rad + 0.6f) * (rad + 0.6f)) continue;
                    put(x, y, z, B_NEEDLES);
                }
        }
        break;
    }
    case RES_PALM: {
        int th = h + 1, dx = (hash3((int)r.id, 1, 3) & 1) ? 1 : -1, lx = 0;
        for (int y = 0; y < th; y++) {
            if (y == th / 2 + 1) lx = dx;  // a gentle lean
            put(lx, y, 0, B_PALM_LOG);
        }
        put(lx, th, 0, B_LEAVES);
        static const int arms[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& a : arms) {
            put(lx + a[0], th, a[1], B_LEAVES);
            put(lx + a[0] * 2, th - 1, a[1] * 2, B_LEAVES);
        }
        break;
    }
    case RES_ACACIA: {  // a trunk that kinks sideways, then a flat umbrella canopy
        int th = h, dx = (hash3((int)r.id, 4, 3) & 1) ? 1 : -1, dz = (hash3((int)r.id, 5, 3) & 1) ? 1 : -1, lx = 0, lz = 0;
        for (int y = 0; y < th + 2; y++) {
            if (y >= th - 1) { lx += dx; lz += dz; }
            put(lx, y, lz, B_LOG);
        }
        int cy = th + 2;
        for (int z = -3; z <= 3; z++)
            for (int x = -3; x <= 3; x++) {
                if (std::abs(x) + std::abs(z) > 4) continue;
                put(lx + x, cy, lz + z, B_LEAVES);
                if (std::abs(x) + std::abs(z) <= 2) put(lx + x, cy + 1, lz + z, B_LEAVES);
            }
        break;
    }
    case RES_JUNGLE: {  // 2x2 trunk towering over the forest, big canopy, leaves hanging off it like vines
        int th = h + 9;
        for (int y = 0; y < th; y++)
            for (int z = 0; z <= 1; z++)
                for (int x = 0; x <= 1; x++) put(x, y, z, B_LOG);
        for (int t = 0; t < 3; t++) {
            int y = th - 1 + t, rad = t == 2 ? 2 : 4;
            for (int z = -rad; z <= rad + 1; z++)
                for (int x = -rad; x <= rad + 1; x++) {
                    float cx = x - 0.5f, cz = z - 0.5f;
                    if (cx * cx + cz * cz > (rad + 0.5f) * (rad + 0.5f)) continue;
                    if (x >= 0 && x <= 1 && z >= 0 && z <= 1 && y < th) continue;
                    put(x, y, z, B_LEAVES);
                    if (t == 0 && cx * cx + cz * cz > (rad - 0.8f) * (rad - 0.8f) && keep(x, y, z, 7, 0.35f)) {
                        int len = 1 + (int)(hash3(x * 13 + (int)r.id, z, 9) % 4);
                        for (int k = 1; k <= len; k++) put(x, y - k, z, B_LEAVES);  // vines
                    }
                }
        }
        for (int y = th / 2; y < th - 3; y += 4) put(y % 8 == 0 ? -1 : 2, y, (y / 4) % 2, B_LEAVES);  // a few side tufts
        break;
    }
    case RES_WILLOW: {  // a short trunk, a wide dome, leaves drooping down to the water
        for (int y = 0; y < h; y++) put(0, y, 0, B_LOG);
        for (int y = h - 1; y <= h + 1; y++) {
            int rad = y == h + 1 ? 2 : 3;
            for (int z = -rad; z <= rad; z++)
                for (int x = -rad; x <= rad; x++) {
                    if (x * x + z * z > rad * rad + 1) continue;
                    if (x == 0 && z == 0 && y < h) continue;
                    put(x, y, z, B_LEAVES);
                    if (y == h - 1 && x * x + z * z >= (rad - 1) * (rad - 1) && keep(x, y, z, 8, 0.6f)) {
                        int len = 2 + (int)(hash3(x * 7 + (int)r.id, z, 11) % 3);
                        for (int k = 1; k <= len; k++) put(x, y - k, z, B_LEAVES);
                    }
                }
        }
        break;
    }
    case RES_CACTUS: {
        int ch = 2 + (int)(r.scale > 1.05f);
        for (int y = 0; y < ch + 1; y++) put(0, y, 0, B_CACTUS);
        int side = (hash3((int)r.id, 2, 3) & 1) ? 1 : -1;
        put(side, 1, 0, B_CACTUS);
        put(side, 2, 0, B_CACTUS);
        if (ch > 2) { put(0, 2, -side, B_CACTUS); put(0, 3, -side, B_CACTUS); }
        break;
    }
    default: break;
    }
}

struct TreeVox {
    std::unordered_map<int64_t, std::vector<std::pair<int, uint8_t>>> cols;
    int maxY = -(1 << 30);
};
static std::unordered_map<int64_t, std::vector<Resource>> g_treeList;
static std::unordered_map<int64_t, TreeVox> g_treeVox;
static const int CHUNK_BLOCKS = 32;
static inline int chunkOfBlock(int b) { return b >= 0 ? b / CHUNK_BLOCKS : -((-b + CHUNK_BLOCKS - 1) / CHUNK_BLOCKS); }

static const std::vector<Resource>& chunkTrees(int cx, int cz) {
    int64_t k = World::key(cx, cz);
    auto it = g_treeList.find(k);
    if (it != g_treeList.end()) return it->second;
    if (g_treeList.size() > 40000) { g_treeList.clear(); g_treeVox.clear(); }
    Chunk tmp;
    tmp.cx = cx;
    tmp.cz = cz;
    genObjects(tmp);
    return g_treeList[k] = std::move(tmp.trees);
}
static const TreeVox& chunkTreeVox(int cx, int cz) {
    int64_t k = World::key(cx, cz);
    auto it = g_treeVox.find(k);
    if (it != g_treeVox.end()) return it->second;
    TreeVox tv;
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            std::vector<Resource> list = chunkTrees(cx + dx, cz + dz);  // copy: the cache may rehash
            for (auto& r : list)
                forTreeBlocks(r, [&](int x, int y, int z, uint8_t t) {
                    if (chunkOfBlock(x) != cx || chunkOfBlock(z) != cz) return;
                    tv.cols[gridKey(x, z)].push_back({y, t});
                    tv.maxY = std::max(tv.maxY, y);
                });
        }
    return g_treeVox[k] = std::move(tv);
}
static const std::vector<std::pair<int, uint8_t>>* treeColumn(int bx, int bz) {
    const TreeVox& tv = chunkTreeVox(chunkOfBlock(bx), chunkOfBlock(bz));
    auto it = tv.cols.find(gridKey(bx, bz));
    return it == tv.cols.end() ? nullptr : &it->second;
}
static uint8_t treeBlock(int bx, int by, int bz) {
    auto col = treeColumn(bx, bz);
    if (col)
        for (auto& e : *col)
            if (e.first == by) return e.second;
    return B_AIR;
}

uint8_t blockAt(int bx, int by, int bz) {
    if (!g_vox.empty()) {
        auto it = g_vox.find(gridKey(bx, bz));
        if (it != g_vox.end())
            for (auto& e : it->second)
                if (e.first == by) return e.second;
    }
    int top = procTop(bx, bz);
    if (by < top) return procBlock(bx, by, bz, top);
    return treeBlock(bx, by, bz);
}

int surfaceTop(int bx, int bz) {
    int top = procTop(bx, bz);
    auto it = g_vox.empty() ? g_vox.end() : g_vox.find(gridKey(bx, bz));
    if (it == g_vox.end()) {
        // caves never open into the top block unless at a cave mouth (cached: this is called a lot, and the
        // surface block needs the slope and biome, which cost several noise lookups)
        auto& cache = g_surfCache;
        int64_t k = gridKey(bx, bz);
        auto ci = cache.find(k);
        if (ci != cache.end()) return ci->second;
        if (cache.size() > 1000000) cache.clear();
        int pt = top;
        while (top > -40 && procBlock(bx, top - 1, bz, pt) == B_AIR) top--;
        cache[k] = top;
        return top;
    }
    for (auto& e : it->second)
        if (e.second != B_AIR && e.first >= top) top = e.first + 1;
    while (top > -40 && blockAt(bx, top - 1, bz) == B_AIR) top--;
    return top;
}

float terrainHeight(float x, float z) { return surfaceTop(vfloor(x), vfloor(z)) * VOX; }

float raycastBlocks(v3 o, v3 d, float maxDist, int* hit, int* normal) {
    int x = vfloor(o.x), y = vfloor(o.y), z = vfloor(o.z);
    int sx = d.x > 0 ? 1 : -1, sy = d.y > 0 ? 1 : -1, sz = d.z > 0 ? 1 : -1;
    auto inv = [](float v) { return std::fabs(v) > 1e-8f ? 1.0f / std::fabs(v) : 1e30f; };
    float tdx = VOX * inv(d.x), tdy = VOX * inv(d.y), tdz = VOX * inv(d.z);
    auto first = [&](float p, float dv, int cell) {
        float edge = (dv > 0 ? (cell + 1) : cell) * VOX;
        return std::fabs(dv) > 1e-8f ? (edge - p) / dv : 1e30f;
    };
    float tx = first(o.x, d.x, x), ty = first(o.y, d.y, y), tz = first(o.z, d.z, z);
    float t = 0;
    int nx = 0, ny = 0, nz = 0;
    for (int i = 0; i < 4096 && t <= maxDist; i++) {
        if (solidAt(x, y, z)) {
            if (hit) { hit[0] = x; hit[1] = y; hit[2] = z; }
            if (normal) { normal[0] = nx; normal[1] = ny; normal[2] = nz; }
            return t;
        }
        if (tx < ty && tx < tz) { x += sx; t = tx; tx += tdx; nx = -sx; ny = nz = 0; }
        else if (ty < tz) { y += sy; t = ty; ty += tdy; ny = -sy; nx = nz = 0; }
        else { z += sz; t = tz; tz += tdz; nz = -sz; nx = ny = 0; }
    }
    return -1;
}

float raycastTerrain(v3 o, v3 d, float maxDist) { return raycastBlocks(o, d, maxDist); }

// ---------- set pieces ----------
void findArenas() {
    struct Want { Biome b; float rmin, rmax; float radius; } want[ARENA_COUNT] = {
        {BIOME_FOREST, 280, 1200, 26}, {BIOME_DESERT, 600, 2200, 32}, {BIOME_SNOW, 800, 3500, 34}};
    for (int k = 0; k < ARENA_COUNT; k++) {
        g_arenas[k].found = false;
        for (float r = want[k].rmin; r < want[k].rmax && !g_arenas[k].found; r += 40) {
            int steps = (int)(r * 2 * PI / 60);
            for (int i = 0; i < steps; i++) {
                float a = i * 2 * PI / steps + k * 1.3f;
                float x = std::cos(a) * r, z = std::sin(a) * r;
                float h = terrainBase(x, z);
                if (h < 4) continue;
                Biome b = biomeAt(x, z, h);
                bool ok = b == want[k].b || (k == 2 && b == BIOME_MOUNTAIN && h > 120);
                if (!ok) continue;
                float sl = std::fabs(terrainBase(x + 12, z) - terrainBase(x - 12, z)) + std::fabs(terrainBase(x, z + 12) - terrainBase(x, z - 12));
                if (sl > (k == 2 ? 30.0f : 12.0f)) continue;
                g_arenas[k] = {{std::round(x / VOX) * VOX, std::round(h / VOX) * VOX, std::round(z / VOX) * VOX}, want[k].radius, true};
                break;
            }
        }
        if (!g_arenas[k].found) {  // fallback: place it anyway
            float a = 1.0f + k * 2.1f, r = want[k].rmin;
            float x = std::cos(a) * r, z = std::sin(a) * r;
            g_arenas[k] = {{x, std::max(terrainBase(x, z), 6.0f), z}, want[k].radius, true};
        }
        logf("arena %s at %.0f %.0f %.0f\n", ARENA_NAMES[k], g_arenas[k].pos.x, g_arenas[k].pos.y, g_arenas[k].pos.z);
    }
}

void arenaBoxes(int kind, std::vector<Box>& out) {
    const Arena& a = g_arenas[kind];
    int n = 12;
    for (int i = 0; i < n; i++) {
        if (i == 0) continue;  // entrance gap
        float ang = i * 2 * PI / n;
        v3 p = a.pos + v3{std::cos(ang) * a.radius, 0, std::sin(ang) * a.radius};
        p.x = (vfloor(p.x) + 0.5f) * VOX;
        p.z = (vfloor(p.z) + 0.5f) * VOX;
        out.push_back({p + v3{-VOX * 0.5f, -4, -VOX * 0.5f}, p + v3{VOX * 0.5f, 12, VOX * 0.5f}});
    }
}

void ruinBoxes(const Ruin& r, std::vector<Box>& out) {
    // 16x16 enclosure built from whole blocks: 1-block-thick walls, 2 blocks high, a 2-block gap in the south wall.
    float lo = -2 * VOX, hi = 2 * VOX;
    v3 c = r.c;
    out.push_back({c + v3{-8, lo, -8}, c + v3{8, hi, -6}});    // north
    out.push_back({c + v3{-8, lo, -6}, c + v3{-6, hi, 6}});    // west
    out.push_back({c + v3{6, lo, -6}, c + v3{8, hi, 6}});      // east
    out.push_back({c + v3{-8, lo, 6}, c + v3{-2, hi, 8}});     // south left
    out.push_back({c + v3{2, lo, 6}, c + v3{8, hi, 8}});       // south right
    out.push_back({c + v3{0, lo, 0}, c + v3{VOX, VOX * 0.5f, VOX}});  // altar block under the chest
}
v3 ruinChest(const Ruin& r) { return r.c + v3{VOX * 0.5f, VOX * 0.5f, VOX * 0.5f}; }


// ---------- background chunk prep ----------
// The slow part of a full-detail chunk (cave and ore noise for every block, surface heights and colours) only
// depends on the world seed, so a worker thread works it out ahead of time. The main thread then lays trees and
// player edits over it and builds the mesh in a couple of ms, so walking around doesn't stutter.
struct ChunkPrep {
    int y0 = 0, y1 = -1;
    std::vector<uint8_t> vol;  // rows y0..y1, (34 x 34) per row
    std::vector<int> top;
    std::vector<v3> grass;
};
static std::mutex g_prepMx;
static std::condition_variable g_prepCv;
static std::deque<int64_t> g_prepQueue;
static std::unordered_set<int64_t> g_prepAsked;
static std::unordered_map<int64_t, ChunkPrep> g_prepDone;
static int g_prepBusy = 0;
static bool g_prepStarted = false;

static ChunkPrep prepChunk(int cx, int cz) {
    const int N = CHUNK_BLOCKS, W = N + 2, ox = cx * N, oz = cz * N;
    ChunkPrep p;
    std::vector<int> ptop(W * W);
    std::vector<ColInfo> ci;
    ci.reserve(W * W);
    p.top.resize(W * W);
    p.grass.resize(W * W);
    int minY = 1 << 30, maxP = -(1 << 30);
    for (int j = 0; j < W; j++)
        for (int i = 0; i < W; i++) {
            int bx = ox + i - 1, bz = oz + j - 1, k = j * W + i;
            ptop[k] = (int)std::floor(terrainSmooth((bx + 0.5f) * VOX, (bz + 0.5f) * VOX) / VOX + 0.5f);  // same as procTop, without its cache
            ci.push_back(colInfo(bx, bz, ptop[k]));
            int t = ptop[k];
            while (t > -40 && procBlockC(bx, t - 1, bz, ci[k]) == B_AIR) t--;  // same as surfaceTop for an unedited column
            p.top[k] = t;
            float x = (bx + 0.5f) * VOX, z = (bz + 0.5f) * VOX;
            p.grass[k] = terrainColor(x, z, t * VOX, terrainNormal(x, z));
            minY = std::min(minY, std::min(t, ptop[k]));
            maxP = std::max(maxP, ptop[k]);
        }
    p.y0 = minY - CAVE_DEPTH - 2;
    p.y1 = maxP;
    p.vol.assign((size_t)W * W * (p.y1 - p.y0 + 1), B_AIR);
    for (int j = 0; j < W; j++)
        for (int i = 0; i < W; i++) {
            int bx = ox + i - 1, bz = oz + j - 1, k = j * W + i;
            for (int y = p.y0; y < ptop[k]; y++) p.vol[((size_t)(y - p.y0) * W + j) * W + i] = procBlockC(bx, y, bz, ci[k]);
        }
    return p;
}
static void prepWorker() {
    for (;;) {
        int64_t k;
        {
            std::unique_lock<std::mutex> lk(g_prepMx);
            g_prepCv.wait(lk, [] { return !g_prepQueue.empty(); });
            k = g_prepQueue.front();
            g_prepQueue.pop_front();
            g_prepBusy++;
        }
        int cx = (int)(k >> 32), cz = (int)(int32_t)(uint32_t)(k & 0xffffffff);
        ChunkPrep p = prepChunk(cx, cz);
        std::lock_guard<std::mutex> lk(g_prepMx);
        g_prepDone[k] = std::move(p);
        g_prepBusy--;
    }
}
static void askPrep(int cx, int cz) {
    int64_t k = World::key(cx, cz);
    std::lock_guard<std::mutex> lk(g_prepMx);
    if (!g_prepStarted) {
        g_prepStarted = true;
        int n = std::max(1, std::min(3, (int)std::thread::hardware_concurrency() - 2));
        for (int i = 0; i < n; i++) std::thread(prepWorker).detach();
    }
    if (g_prepAsked.count(k)) return;
    if (g_prepDone.size() > 400) { g_prepDone.clear(); g_prepAsked.clear(); }  // stale ones from places you left
    g_prepAsked.insert(k);
    g_prepQueue.push_back(k);
    g_prepCv.notify_one();
}
// Install a finished prep into the chunk (adding the trees). False while it's still being worked on.
static bool takePrep(Chunk& c) {
    int64_t k = World::key(c.cx, c.cz);
    ChunkPrep p;
    {
        std::lock_guard<std::mutex> lk(g_prepMx);
        auto it = g_prepDone.find(k);
        if (it == g_prepDone.end()) return false;
        p = std::move(it->second);
        g_prepDone.erase(it);
        g_prepAsked.erase(k);
    }
    const int N = CHUNK_BLOCKS, W = N + 2, ox = c.cx * N, oz = c.cz * N;
    int y1 = p.y1;
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) y1 = std::max(y1, chunkTreeVox(c.cx + dx, c.cz + dz).maxY + 1);
    p.vol.resize((size_t)W * W * (y1 - p.y0 + 1), B_AIR);
    for (int j = 0; j < W; j++)
        for (int i = 0; i < W; i++) {
            int bx = ox + i - 1, bz = oz + j - 1, pt = procTop(bx, bz);
            if (auto tcol = treeColumn(bx, bz))
                for (auto& e : *tcol)
                    if (e.first >= pt && e.first >= p.y0 && e.first <= y1) p.vol[((size_t)(e.first - p.y0) * W + j) * W + i] = e.second;
        }
    c.base = std::move(p.vol);
    c.baseY0 = p.y0;
    c.baseY1 = y1;
    c.colTop = std::move(p.top);
    c.colGrass = std::move(p.grass);
    return true;
}
static void resetPrep() {
    for (;;) {
        {
            std::lock_guard<std::mutex> lk(g_prepMx);
            g_prepQueue.clear();
            g_prepDone.clear();
            g_prepAsked.clear();
            if (g_prepBusy == 0) return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
// ---------- chunks ----------
void World::init() {}

void World::releaseAll(Renderer& r) {
    for (auto& kv : chunks) r.releaseTerrain(kv.second.mesh);
    chunks.clear();
    g_topCache.clear();
    g_surfCache.clear();
    resetPrep();
}

Chunk* World::chunkAt(float x, float z) {
    auto it = chunks.find(key((int)std::floor(x / CHUNK_SIZE), (int)std::floor(z / CHUNK_SIZE)));
    return it == chunks.end() ? nullptr : &it->second;
}

// ---------- block mesher ----------
v3 blockBaseColor(uint8_t t) {
    switch (t) {
    case B_GRASS: return v3{0.40f, 0.54f, 0.25f};
    case B_DIRT: return v3{0.42f, 0.31f, 0.2f};
    case B_SAND: return v3{0.86f, 0.78f, 0.55f};
    case B_REDSAND: return v3{0.74f, 0.4f, 0.22f};
    case B_SNOW: return v3{0.94f, 0.93f, 0.90f};
    case B_PLANKS: return v3{0.66f, 0.48f, 0.29f};
    case B_BRICKS: return v3{0.54f, 0.50f, 0.46f};
    case B_LOG: return v3{0.42f, 0.29f, 0.17f};
    case B_LEAVES: return v3{0.30f, 0.47f, 0.16f};
    case B_BIRCH_LEAVES: return v3{0.55f, 0.63f, 0.24f};
    case B_NEEDLES: return v3{0.17f, 0.33f, 0.17f};
    case B_BIRCH_LOG: return v3{0.86f, 0.83f, 0.76f};
    case B_REDWOOD_LOG: return v3{0.5f, 0.24f, 0.14f};
    case B_PALM_LOG: return v3{0.55f, 0.42f, 0.28f};
    case B_CACTUS: return v3{0.32f, 0.48f, 0.24f};
    case B_COPPER_ORE: case B_IRON_ORE: case B_GOLD_ORE: case B_CRYSTAL_ORE: case B_RUBY_ORE: return v3{0.52f, 0.49f, 0.45f};
    case B_COBBLE: return v3{0.52f, 0.49f, 0.45f};
    case B_SMOOTH_STONE: return v3{0.62f, 0.60f, 0.56f};
    case B_CLAY: return v3{0.64f, 0.60f, 0.58f};
    case B_GLASS: return v3{0.88f, 0.94f, 0.92f};
    case B_GRAVEL: return v3{0.54f, 0.50f, 0.46f};
    case B_RED_BRICKS: return v3{0.62f, 0.3f, 0.24f};
    case B_BONE: return v3{0.90f, 0.86f, 0.76f};
    case B_COPPER_BLOCK: case B_IRON_BLOCK: case B_GOLD_BLOCK: return v3{0.78f, 0.78f, 0.78f};  // the tile carries the metal tint
    case B_CRYSTAL_BLOCK: return v3{0.35f, 0.85f, 1.0f};
    case B_RUBY_BLOCK: return v3{0.95f, 0.18f, 0.3f};
    case B_SMOKED_WOOD: return v3{0.16f, 0.13f, 0.11f};
    case B_TNT: return v3{0.75f, 0.25f, 0.18f};
    default: return v3{0.52f, 0.49f, 0.45f};
    }
}
int blockTile(uint8_t t, int f) {
    bool top = f == 2, bot = f == 3;
    switch (t) {
    case B_GRASS: return top ? TL_GRASS_TOP : bot ? TL_DIRT : TL_GRASS_SIDE;
    case B_DIRT: return TL_DIRT;
    case B_SAND: return TL_SAND;
    case B_REDSAND: return TL_RED_SAND;
    case B_SNOW: return top ? TL_SNOW : bot ? TL_STONE : TL_SNOW_SIDE;
    case B_PLANKS: return TL_PLANKS;
    case B_BRICKS: return TL_BRICKS;
    case B_LOG: return (top || bot) ? TL_LOG_TOP : TL_LOG_SIDE;
    case B_REDWOOD_LOG: return (top || bot) ? TL_LOG_TOP : TL_REDWOOD_SIDE;
    case B_PALM_LOG: return (top || bot) ? TL_LOG_TOP : TL_PALM_SIDE;
    case B_BIRCH_LOG: return (top || bot) ? TL_LOG_TOP : TL_BIRCH_SIDE;
    case B_LEAVES: case B_BIRCH_LEAVES: return TL_LEAVES;
    case B_NEEDLES: return TL_NEEDLES;
    case B_CACTUS: return TL_CACTUS;
    case B_COPPER_ORE: return TL_ORE_COPPER;
    case B_IRON_ORE: return TL_ORE_IRON;
    case B_GOLD_ORE: return TL_ORE_GOLD;
    case B_CRYSTAL_ORE: return TL_ORE_CRYSTAL;
    case B_RUBY_ORE: return TL_ORE_RUBY;
    case B_COBBLE: return TL_COBBLE;
    case B_SMOOTH_STONE: return TL_SMOOTH_STONE;
    case B_CLAY: return TL_CLAY;
    case B_GLASS: return TL_GLASS;
    case B_GRAVEL: return TL_GRAVEL;
    case B_RED_BRICKS: return TL_RED_BRICKS;
    case B_BONE: return top || bot ? TL_BONE_TOP : TL_BONE_SIDE;
    case B_COPPER_BLOCK: return TL_COPPER_BLOCK;
    case B_IRON_BLOCK: return TL_IRON_BLOCK;
    case B_GOLD_BLOCK: return TL_GOLD_BLOCK;
    case B_CRYSTAL_BLOCK: return TL_CRYSTAL_BLOCK;
    case B_RUBY_BLOCK: return TL_RUBY_BLOCK;
    case B_SMOKED_WOOD: return TL_SMOKED_WOOD;
    case B_TNT: return (top || bot) ? TL_TNT_TOP : TL_TNT_SIDE;
    default: return TL_STONE;
    }
}
int foodValue(int item) {
    switch (item) {
    case IT_BERRY: return 15;
    case IT_RAW_MEAT: return 5;
    case IT_COOKED_MEAT: return 25;
    case IT_BREAD: return 30;
    case IT_RAW_FISH: return 5;
    case IT_COOKED_FISH: return 22;
    default: return 0;
    }
}
uint8_t itemBlock(int item) {
    switch (item) {
    case IT_DIRT: return B_DIRT;
    case IT_STONE: return B_STONE;
    case IT_COBBLE: return B_COBBLE;
    case IT_SMOOTH_STONE: return B_SMOOTH_STONE;
    case IT_CLAY: return B_CLAY;
    case IT_GLASS: return B_GLASS;
    case IT_GRAVEL: return B_GRAVEL;
    case IT_RED_BRICKS: return B_RED_BRICKS;
    case IT_BONE_BLOCK: return B_BONE;
    case IT_COPPER_BLOCK: return B_COPPER_BLOCK;
    case IT_IRON_BLOCK: return B_IRON_BLOCK;
    case IT_GOLD_BLOCK: return B_GOLD_BLOCK;
    case IT_CRYSTAL_BLOCK: return B_CRYSTAL_BLOCK;
    case IT_RUBY_BLOCK: return B_RUBY_BLOCK;
    case IT_SAND: return B_SAND;
    case IT_RED_SAND: return B_REDSAND;
    case IT_BIRCH_LOG: return B_BIRCH_LOG;
    case IT_REDWOOD_LOG: return B_REDWOOD_LOG;
    case IT_PALM_LOG: return B_PALM_LOG;
    case IT_PLANKS: return B_PLANKS;
    case IT_BRICKS: return B_BRICKS;
    case IT_WOOD: return B_LOG;
    case IT_SMOKED_WOOD: return B_SMOKED_WOOD;
    case IT_TNT: return B_TNT;
    default: return B_AIR;
    }
}
int blockItem(uint8_t b) {
    switch (b) {
    case B_GRASS: case B_DIRT: return IT_DIRT;
    case B_SAND: return IT_SAND;
    case B_REDSAND: return IT_RED_SAND;
    case B_STONE: return IT_COBBLE;  // stone breaks into cobblestone
    case B_COBBLE: return IT_COBBLE;
    case B_SMOOTH_STONE: return IT_SMOOTH_STONE;
    case B_CLAY: return IT_CLAY;
    case B_GLASS: return IT_GLASS;
    case B_GRAVEL: return IT_GRAVEL;
    case B_RED_BRICKS: return IT_RED_BRICKS;
    case B_BONE: return IT_BONE_BLOCK;
    case B_COPPER_BLOCK: return IT_COPPER_BLOCK;
    case B_IRON_BLOCK: return IT_IRON_BLOCK;
    case B_GOLD_BLOCK: return IT_GOLD_BLOCK;
    case B_CRYSTAL_BLOCK: return IT_CRYSTAL_BLOCK;
    case B_RUBY_BLOCK: return IT_RUBY_BLOCK;
    case B_SMOKED_WOOD: return IT_SMOKED_WOOD;
    case B_TNT: return IT_TNT;
    case B_PLANKS: return IT_PLANKS;
    case B_BRICKS: return IT_BRICKS;
    case B_LOG: return IT_WOOD;
    case B_BIRCH_LOG: return IT_BIRCH_LOG;
    case B_REDWOOD_LOG: return IT_REDWOOD_LOG;
    case B_PALM_LOG: return IT_PALM_LOG;
    case B_COPPER_ORE: return IT_RAW_COPPER;
    case B_IRON_ORE: return IT_RAW_IRON;
    case B_GOLD_ORE: return IT_RAW_GOLD;
    case B_CRYSTAL_ORE: return IT_CRYSTAL;
    case B_RUBY_ORE: return IT_RUBY;
    default: return -1;
    }
}

static v3 blockColor(uint8_t t, int bx, int by, int bz, v3 grassTop) {
    float v = 0.94f + 0.12f * ((hash3(bx, by * 31 + bz, 7) & 255) / 255.0f);
    if (t == B_GRASS) return grassTop * v;
    if (t == B_SNOW) return blockBaseColor(t) * (0.98f + 0.02f * v);
    return blockBaseColor(t) * v;
}

// Quad with per-corner colours and 8x8 tile UVs (us/vs give the texture repeat across the face).
// rot turns the texture by 90 degree steps, flip mirrors it left-right (used to break up repeating tiles).
static void quad(std::vector<Vertex>& out, v3 a, v3 b, v3 c, v3 d, v3 n, v3 ca, v3 cb, v3 cc, v3 cd, int tile = -1, float us = 1, float vs = 1,
                 int rot = 0, bool flip = false, float sky = 1.0f) {
    const float e = 0.001f;
    float tl = (float)(tile + 1) + 0.05f + 0.4f * clampf(sky, 0, 1), u0 = e, v0 = e, u1 = us - e, v1 = vs - e;
    if (flip) std::swap(u0, u1);
    // a = bottom-left, b = top-left, c = top-right, d = bottom-right (v = 0 at the top row of the tile)
    float U[4] = {u0, u0, u1, u1}, V[4] = {v1, v0, v0, v1};
    auto uv = [&](int k, float& u, float& w) { u = U[(k + rot) & 3]; w = V[(k + rot) & 3]; };
    float u, w;
    uv(0, u, w); out.push_back({a.x, a.y, a.z, n.x, n.y, n.z, ca.x, ca.y, ca.z, u, w, tl});
    uv(1, u, w); out.push_back({b.x, b.y, b.z, n.x, n.y, n.z, cb.x, cb.y, cb.z, u, w, tl});
    uv(2, u, w); out.push_back({c.x, c.y, c.z, n.x, n.y, n.z, cc.x, cc.y, cc.z, u, w, tl});
    uv(3, u, w); out.push_back({d.x, d.y, d.z, n.x, n.y, n.z, cd.x, cd.y, cd.z, u, w, tl});
}
// How a block's texture may be varied per block: 2 = any rotation and mirror, 1 = mirror only (tiles with an up), 0 = fixed.
static int textureFreedom(uint8_t t, int f) {
    switch (t) {
    case B_DIRT: case B_SAND: case B_REDSAND: case B_STONE: case B_GRAVEL: case B_CLAY: case B_LEAVES: case B_BIRCH_LEAVES:
    case B_NEEDLES: case B_COPPER_ORE: case B_IRON_ORE: case B_GOLD_ORE: case B_CRYSTAL_ORE: case B_RUBY_ORE:
        return 2;
    case B_GRASS: case B_SNOW: return f == 2 || f == 3 ? 2 : 1;
    case B_LOG: case B_BIRCH_LOG: case B_REDWOOD_LOG: case B_PALM_LOG: case B_BONE: return f == 2 || f == 3 ? 2 : 1;
    case B_PLANKS: case B_COBBLE: case B_BRICKS: case B_RED_BRICKS: case B_CACTUS: return 1;
    default: return 0;
    }
}

// The light sources that can reach chunk (cx, cz), and a hash of them (to notice when one appears, goes or changes).
static uint32_t chunkLightSources(int cx, int cz, std::vector<int>& out) {
    const int N = CHUNK_BLOCKS, M = 42;  // the farthest any source reaches
    out.clear();
    lightSourcesIn(cx * N - M, cz * N - M, cx * N + N - 1 + M, cz * N + N - 1 + M, out);
    uint32_t h = 2166136261u;
    for (int v : out) h = (h ^ (uint32_t)v) * 16777619u;
    return h;
}

void World::genMesh(Chunk& c, Renderer& r, int lod) {
    const int N = (int)(CHUNK_SIZE / VOX);  // 32 blocks per chunk side
    int ox = c.cx * N, oz = c.cz * N;
    static std::vector<Vertex> v;
    v.clear();
    c.minH = 1e9f;
    c.maxH = -1e9f;
    auto pt0 = std::chrono::steady_clock::now();
    auto pms = [&]() { double r = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - pt0).count(); pt0 = std::chrono::steady_clock::now(); return r; };
    double P1 = 0, P2 = 0, P3 = 0, P4 = 0;
    if (lod == 0 || lod == 3) {  // full blocks; lod 3 fills deep caves in (they're only meshed near the player)
        // Column tops with a 1-block border.
        const int W = N + 2;
        static int top[(32 + 2) * (32 + 2)], ptop[(32 + 2) * (32 + 2)];
        static v3 grass[(32 + 2) * (32 + 2)];
        int minY = 1 << 30, maxY = -(1 << 30);
        bool fresh = c.colTop.size() != (size_t)(W * W);
        if (fresh) { c.colTop.resize(W * W); c.colGrass.resize(W * W); }
        for (int j = 0; j < W; j++)
            for (int i = 0; i < W; i++) {
                int bx = ox + i - 1, bz = oz + j - 1;
                int k = j * W + i;
                ptop[k] = procTop(bx, bz);
                bool edited = g_vox.count(gridKey(bx, bz)) > 0;
                if (fresh || edited) {  // the surface and its colour only change where the player edited
                    top[k] = surfaceTop(bx, bz);
                    float x = (bx + 0.5f) * VOX, z = (bz + 0.5f) * VOX;
                    grass[k] = terrainColor(x, z, top[k] * VOX, terrainNormal(x, z));
                    if (fresh && !edited) { c.colTop[k] = top[k]; c.colGrass[k] = grass[k]; }
                    if (fresh && edited) { c.colTop[k] = INT32_MIN; }
                } else {
                    if (c.colTop[k] == INT32_MIN) {  // first seen edited; work out its unedited values now
                        int sv = surfaceTop(bx, bz);
                        float x = (bx + 0.5f) * VOX, z = (bz + 0.5f) * VOX;
                        c.colTop[k] = sv; c.colGrass[k] = terrainColor(x, z, sv * VOX, terrainNormal(x, z));
                    }
                    top[k] = c.colTop[k];
                    grass[k] = c.colGrass[k];
                }
                minY = std::min(minY, std::min(top[k], ptop[k]));
                maxY = std::max(maxY, std::max(top[k], ptop[k]));
            }
        P1 = pms();
        // edits can place blocks above the procedural top
        for (int j = 0; j < W; j++)
            for (int i = 0; i < W; i++) {
                auto it = g_vox.find(gridKey(ox + i - 1, oz + j - 1));
                if (it != g_vox.end())
                    for (auto& e : it->second) { maxY = std::max(maxY, e.first + 1); minY = std::min(minY, e.first); }
            }
        for (int dz = -1; dz <= 1; dz++)  // trees reaching into the chunk or its border
            for (int dx = -1; dx <= 1; dx++) maxY = std::max(maxY, chunkTreeVox(c.cx + dx, c.cz + dz).maxY + 1);
        int y0 = minY - CAVE_DEPTH - 2, y1 = maxY;  // include cave depth
        int H = y1 - y0 + 1;
        static std::vector<uint8_t> T;
        auto idx = [&](int i, int j, int y) { return ((size_t)(y - y0) * W + j) * W + i; };
        if (c.base.empty() || y0 < c.baseY0) {  // build the procedural volume (the slow part: cave and ore noise)
            c.baseY0 = y0;
            c.baseY1 = y1;
            c.base.assign((size_t)W * W * H, B_AIR);
            for (int j = 0; j < W; j++)
                for (int i = 0; i < W; i++) {
                    int bx = ox + i - 1, bz = oz + j - 1, k = j * W + i;
                    ColInfo ci = colInfo(bx, bz, ptop[k]);
                    for (int y = y0; y < std::min(y1 + 1, ptop[k]); y++) c.base[idx(i, j, y)] = procBlockC(bx, y, bz, ci);
                    if (auto tcol = treeColumn(bx, bz))
                        for (auto& e : *tcol)
                            if (e.first >= ptop[k] && e.first >= y0 && e.first <= y1) c.base[idx(i, j, e.first)] = e.second;
                }
        } else if (y1 > c.baseY1) {  // built higher than before: the new rows are open air
            c.base.resize((size_t)W * W * (y1 - c.baseY0 + 1), B_AIR);
            c.baseY1 = y1;
        }
        // Copy the cached rows we need, then fill far caves in (LOD 3) and lay the player's edits over the top.
        {
            size_t off = (size_t)(y0 - c.baseY0) * W * W;
            T.assign(c.base.begin() + off, c.base.begin() + off + (size_t)W * W * H);
        }
        for (int j = 0; j < W; j++)
            for (int i = 0; i < W; i++) {
                int bx = ox + i - 1, bz = oz + j - 1, k = j * W + i;
                if (lod == 3)
                    for (int y = y0; y < std::min(y1 + 1, ptop[k] - 3); y++)
                        if (T[idx(i, j, y)] == B_AIR) T[idx(i, j, y)] = B_STONE;  // caves too far away to see into
                auto it = g_vox.find(gridKey(bx, bz));
                if (it != g_vox.end())
                    for (auto& e : it->second)
                        if (e.first >= y0 && e.first <= y1) T[idx(i, j, e.first)] = e.second;
            }
        P2 = pms();
        // Natural lava surfaces in this chunk (lakes deep down, surface pits), as runs along x for drawing.
        c.lavaRuns.clear();
        {
            auto baseAir = [&](int i, int j, int y) { return y >= y0 && y <= y1 && c.base[((size_t)(y - c.baseY0) * W + j) * W + i] == B_AIR; };
            static bool pitC[34 * 34], maskC[34 * 34];
            bool anyPit = false;
            for (int j = 1; j <= N; j++)
                for (int i = 1; i <= N; i++) {
                    int k = j * W + i;
                    pitC[k] = lavaPitColumn(ox + i - 1, oz + j - 1, ptop[k]);
                    maskC[k] = lakeMask(ox + i - 1, oz + j - 1);
                    anyPit |= pitC[k];
                }
            int yScan0 = y0, yScan1 = anyPit ? y1 : std::min(y1, LAVA_Y);
            for (int j = 1; j <= N; j++) {
                int bz = oz + j - 1;
                for (int y = yScan0; y <= yScan1; y++) {
                    int run0 = -1;
                    for (int i = 1; i <= N + 1; i++) {
                        bool top = false;
                        if (i <= N) {
                            int pt = ptop[j * W + i];
                            bool pitHere = pitC[j * W + i], maskHere = maskC[j * W + i];
                            auto lavaHere = [&](int yy) {
                                if (yy >= pt || !baseAir(i, j, yy)) return false;
                                if (pitHere && yy >= pt - 2) return true;
                                return maskHere && yy <= LAVA_Y && yy < pt - 6;
                            };
                            top = lavaHere(y) && T[idx(i, j, y)] == B_AIR && !lavaHere(y + 1) && (y + 1 > y1 || T[idx(i, j, y + 1)] == B_AIR);
                        }
                        if (top && run0 < 0) run0 = ox + i - 1;
                        if (!top && run0 >= 0) { c.lavaRuns.insert(c.lavaRuns.end(), {run0, ox + i - 2, y, bz}); run0 = -1; }
                    }
                }
            }
        }
        // Classic block lighting for this chunk (plus its one-block border): opaque cells and light sources in,
        // a sky level and a block level per cell out (lightmap.cpp). Kept on the chunk for lighting objects.
        static std::vector<uint8_t> opq, emit, skyL, blkL;
        static std::vector<int> srcs;
        {
            size_t nCells = (size_t)W * W * H;
            opq.assign(nCells, 0);
            emit.assign(nCells, 0);
            skyL.resize(nCells);
            blkL.resize(nCells);
            for (size_t q = 0; q < nCells; q++) { uint8_t b = T[q]; opq[q] = b != B_AIR && b != B_GLASS; }
            // Light sources in or near this chunk: x, y, z, level. One outside the grid enters at the nearest
            // border cell, weakened by the distance (what's in between outside the chunk isn't checked).
            c.lightSig = chunkLightSources(c.cx, c.cz, srcs);
            for (size_t q = 0; q + 4 <= srcs.size(); q += 4) {
                int sx = srcs[q] - ox + 1, ly = srcs[q + 1], sz = srcs[q + 2] - oz + 1, lv = srcs[q + 3];
                int li = std::clamp(sx, 0, W - 1), lj = std::clamp(sz, 0, W - 1);
                lv -= std::abs(sx - li) + std::abs(sz - lj);
                if (lv <= 1 || ly < y0 || ly > y1) continue;
                size_t e = idx(li, lj, ly);
                if (opq[e] && (li != sx || lj != sz)) continue;
                emit[e] = (uint8_t)std::max<int>(emit[e], lv);
            }
            for (size_t r = 0; r + 4 <= c.lavaRuns.size(); r += 4)  // lava lakes glow
                for (int x = c.lavaRuns[r]; x <= c.lavaRuns[r + 1]; x++) {
                    int li = x - ox + 1, lj = c.lavaRuns[r + 3] - oz + 1, ly = c.lavaRuns[r + 2];
                    if (li >= 0 && lj >= 0 && li < W && lj < W && ly >= y0 && ly <= y1) emit[idx(li, lj, ly)] = 15;
                }
            computeLight(W, H, W, opq.data(), emit.data(), skyL.data(), blkL.data());
            for (auto& b : blkL) b = std::min<uint8_t>(b, 15);  // brighter-than-15 sources just reach farther
            c.light.resize(nCells);
            for (size_t q = 0; q < nCells; q++) c.light[q] = (uint8_t)((skyL[q] << 4) | blkL[q]);
            c.lightY0 = y0;
            c.lightH = H;
        }
        auto solid = [&](int i, int j, int y) {
            if (y < y0) return true;
            if (y > y1) return false;
            return T[idx(i, j, y)] != B_AIR;
        };
        static const int FN[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (int j = 1; j <= N; j++)
            for (int i = 1; i <= N; i++) {
                int bx = ox + i - 1, bz = oz + j - 1;
                v3 g = grass[j * W + i];
                for (int y = y0; y <= y1; y++) {
                    uint8_t t = T[idx(i, j, y)];
                    if (t == B_AIR) continue;
                    float X0 = bx * VOX, X1 = X0 + VOX, Y0 = y * VOX, Y1 = Y0 + VOX, Z0 = bz * VOX, Z1 = Z0 + VOX;
                    for (int f = 0; f < 6; f++) {
                        int ni = i + FN[f][0], nj = j + FN[f][2], ny = y + FN[f][1];
                        {  // glass doesn't hide what's behind it (but glass-to-glass faces are skipped)
                            uint8_t nt = ny < y0 ? (uint8_t)B_STONE : ny > y1 ? (uint8_t)B_AIR : T[idx(ni, nj, ny)];
                            if (nt != B_AIR && (nt != B_GLASS || t == B_GLASS)) continue;
                        }
                        v3 n{(float)FN[f][0], (float)FN[f][1], (float)FN[f][2]};
                        v3 col = blockColor(t, bx, y, bz, g);
                        // grass blocks: green top, dirt sides (the texture adds the green fringe); snow sides are stone
                        if (t == B_GRASS && f != 2) col = blockColor(B_DIRT, bx, y, bz, g);
                        if (t == B_SNOW && f != 2) col = blockColor(B_STONE, bx, y, bz, g);
                        int tile = blockTile(t, f);
                        // Ambient occlusion: count solid neighbours around each corner in the face's outer layer.
                        auto aoAt = [&](int ax, int ay, int az, int bx2, int by2, int bz2) {
                            int ox2 = i + FN[f][0], oy2 = y + FN[f][1], oz2 = j + FN[f][2];
                            bool s1 = solid(ox2 + ax, oz2 + az, oy2 + ay), s2 = solid(ox2 + bx2, oz2 + bz2, oy2 + by2);
                            bool cc = solid(ox2 + ax + bx2, oz2 + az + bz2, oy2 + ay + by2);
                            int occ = (s1 && s2) ? 3 : (int)s1 + (int)s2 + (int)cc;
                            return 1.0f - occ * 0.17f;
                        };
                        v3 A, B, C, D;
                        float a0, a1, a2, a3;
                        switch (f) {
                        case 0: A = {X1, Y0, Z0}; B = {X1, Y1, Z0}; C = {X1, Y1, Z1}; D = {X1, Y0, Z1};
                            a0 = aoAt(0, -1, 0, 0, 0, -1); a1 = aoAt(0, 1, 0, 0, 0, -1); a2 = aoAt(0, 1, 0, 0, 0, 1); a3 = aoAt(0, -1, 0, 0, 0, 1); break;
                        case 1: A = {X0, Y0, Z1}; B = {X0, Y1, Z1}; C = {X0, Y1, Z0}; D = {X0, Y0, Z0};
                            a0 = aoAt(0, -1, 0, 0, 0, 1); a1 = aoAt(0, 1, 0, 0, 0, 1); a2 = aoAt(0, 1, 0, 0, 0, -1); a3 = aoAt(0, -1, 0, 0, 0, -1); break;
                        case 2: A = {X0, Y1, Z0}; B = {X0, Y1, Z1}; C = {X1, Y1, Z1}; D = {X1, Y1, Z0};
                            a0 = aoAt(-1, 0, 0, 0, 0, -1); a1 = aoAt(-1, 0, 0, 0, 0, 1); a2 = aoAt(1, 0, 0, 0, 0, 1); a3 = aoAt(1, 0, 0, 0, 0, -1); break;
                        case 3: A = {X0, Y0, Z1}; B = {X0, Y0, Z0}; C = {X1, Y0, Z0}; D = {X1, Y0, Z1};
                            a0 = aoAt(-1, 0, 0, 0, 0, 1); a1 = aoAt(-1, 0, 0, 0, 0, -1); a2 = aoAt(1, 0, 0, 0, 0, -1); a3 = aoAt(1, 0, 0, 0, 0, 1); break;
                        case 4: A = {X1, Y0, Z1}; B = {X1, Y1, Z1}; C = {X0, Y1, Z1}; D = {X0, Y0, Z1};
                            a0 = aoAt(0, -1, 0, 1, 0, 0); a1 = aoAt(0, 1, 0, 1, 0, 0); a2 = aoAt(0, 1, 0, -1, 0, 0); a3 = aoAt(0, -1, 0, -1, 0, 0); break;
                        default: A = {X0, Y0, Z0}; B = {X0, Y1, Z0}; C = {X1, Y1, Z0}; D = {X1, Y0, Z0};
                            a0 = aoAt(0, -1, 0, -1, 0, 0); a1 = aoAt(0, 1, 0, -1, 0, 0); a2 = aoAt(0, 1, 0, 1, 0, 0); a3 = aoAt(0, -1, 0, 1, 0, 0); break;
                        }
                        int rot = 0;
                        bool flip = false;
                        int freedom = textureFreedom(t, f);
                        if (freedom) {
                            uint32_t hv = hash3(bx * 3 + f, y * 31 + bz, 911);
                            flip = hv & 1;
                            if (freedom == 2) rot = (hv >> 1) & 3;
                        }
                        if (t == B_GLASS) {  // connected glass: no frame on an edge that touches another glass block
                            v3 rr = (D - A) * (1.0f / VOX), uu = (B - A) * (1.0f / VOX);
                            auto glassAt = [&](v3 dlt) {
                                int ii = i + (int)std::lround(dlt.x), jj = j + (int)std::lround(dlt.z), yy = y + (int)std::lround(dlt.y);
                                if (yy < y0 || yy > y1 || ii < 0 || jj < 0 || ii >= W || jj >= W) return false;
                                return T[idx(ii, jj, yy)] == B_GLASS;
                            };
                            int mask = (glassAt(uu) ? 0 : 1) | (glassAt(uu * -1.0f) ? 0 : 2) | (glassAt(rr * -1.0f) ? 0 : 4) | (glassAt(rr) ? 0 : 8);
                            tile = TL_GLASS_CT + mask;
                        }
                        // Sky light: faces looking into a cell well below its column's surface (caves, under roofs)
                        // get dark. Stored in the fraction of the tile id: tile + 0.05 + 0.4 * sky (kept off whole numbers so interpolation can't wrap it).
                        int ni2 = i + FN[f][0], nj2 = j + FN[f][2], ny2 = y + FN[f][1];
                        int deep = top[nj2 * W + ni2] - ny2;
                        float sky = deep <= 0 ? 1.0f : std::max(0.0f, 1.0f - deep / 5.0f);
                        sky *= sky;
                        // the light of the open cell this face looks into, and a fixed shade per facing (top brightest)
                        float ls = 1.0f, lb = 0.0f;
                        if (ny2 >= y0 && ny2 <= y1) { size_t li = idx(ni2, nj2, ny2); ls = skyL[li] / 15.0f; lb = blkL[li] / 15.0f; }
                        static const float FSH[6] = {0.6f, 0.6f, 1.0f, 0.5f, 0.8f, 0.8f};
                        v3 lc{ls, lb, 0};
                        (void)n;
                        float fs = FSH[f];
                        quad(v, A, B, C, D, lc, col * (a0 * fs), col * (a1 * fs), col * (a2 * fs), col * (a3 * fs), tile, 1, 1, rot, flip, sky);
                        c.minH = std::min(c.minH, Y0);
                        c.maxH = std::max(c.maxH, Y1);
                    }
                }
            }
    } else {
        std::vector<uint8_t>().swap(c.base);  // not needed out here
        std::vector<uint8_t>().swap(c.light);
        c.lavaRuns.clear();
        c.baseY1 = -1;
        std::vector<int>().swap(c.colTop);
        std::vector<v3>().swap(c.colGrass);
        // Far away: coarse columns (2x2 or 4x4 blocks), tops and the visible sides only.
        int s = lod == 1 ? 2 : 4, M = N / s;
        auto colTop = [&](int ci, int cj) {  // ci/cj in coarse units relative to chunk, may be -1..M
            int bx = ox + ci * s + s / 2, bz = oz + cj * s + s / 2;
            return procTop(bx, bz);
        };
        static std::vector<int> CT;
        CT.assign((M + 2) * (M + 2), 0);
        for (int j = 0; j < M + 2; j++)
            for (int i = 0; i < M + 2; i++) CT[j * (M + 2) + i] = colTop(i - 1, j - 1);
        for (int j = 1; j <= M; j++)
            for (int i = 1; i <= M; i++) {
                int t = CT[j * (M + 2) + i];
                int bx = ox + (i - 1) * s, bz = oz + (j - 1) * s;
                float X0 = bx * VOX, X1 = X0 + s * VOX, Z0 = bz * VOX, Z1 = Z0 + s * VOX, Y1 = t * VOX;
                float cx2 = (X0 + X1) * 0.5f, cz2 = (Z0 + Z1) * 0.5f;
                uint8_t st = surfaceType(bx + s / 2, bz + s / 2, t);
                v3 g = terrainColor(cx2, cz2, Y1, terrainNormal(cx2, cz2));
                v3 top = blockColor(st, bx, t, bz, g);
                const v3 LIT{1, 0, 0};  // far land: full sky light, no block light (the normal slot carries light levels)
                quad(v, {X0, Y1, Z0}, {X0, Y1, Z1}, {X1, Y1, Z1}, {X1, Y1, Z0}, LIT, top, top, top, top, blockTile(st, 2), (float)s, (float)s);
                v3 side = st == B_GRASS ? blockColor(B_DIRT, bx, t, bz, g) : st == B_SNOW ? blockColor(B_STONE, bx, t, bz, g) : top * 0.9f;
                int sideTile = st == B_GRASS ? TL_DIRT : st == B_SNOW ? TL_STONE : blockTile(st, 0);
                int nb[4] = {CT[j * (M + 2) + i + 1], CT[j * (M + 2) + i - 1], CT[(j + 1) * (M + 2) + i], CT[(j - 1) * (M + 2) + i]};
                for (int f = 0; f < 4; f++) {
                    if (nb[f] >= t) continue;
                    float Y0 = nb[f] * VOX;
                    v3 hi = side, lo = side * 0.8f;
                    if (f == 0) quad(v, {X1, Y0, Z0}, {X1, Y1, Z0}, {X1, Y1, Z1}, {X1, Y0, Z1}, LIT, lo * 0.6f, hi * 0.6f, hi * 0.6f, lo * 0.6f, sideTile, (float)s, (float)(t - nb[f]));
                    if (f == 1) quad(v, {X0, Y0, Z1}, {X0, Y1, Z1}, {X0, Y1, Z0}, {X0, Y0, Z0}, LIT, lo * 0.6f, hi * 0.6f, hi * 0.6f, lo * 0.6f, sideTile, (float)s, (float)(t - nb[f]));
                    if (f == 2) quad(v, {X1, Y0, Z1}, {X1, Y1, Z1}, {X0, Y1, Z1}, {X0, Y0, Z1}, LIT, lo * 0.8f, hi * 0.8f, hi * 0.8f, lo * 0.8f, sideTile, (float)s, (float)(t - nb[f]));
                    if (f == 3) quad(v, {X0, Y0, Z0}, {X0, Y1, Z0}, {X1, Y1, Z0}, {X1, Y0, Z0}, LIT, lo * 0.8f, hi * 0.8f, hi * 0.8f, lo * 0.8f, sideTile, (float)s, (float)(t - nb[f]));
                    c.minH = std::min(c.minH, Y0);
                }
                c.minH = std::min(c.minH, Y1);
                c.maxH = std::max(c.maxH, Y1);
            }
    }
    P3 = pms();
    if (c.minH > c.maxH) c.minH = c.maxH = 0;
    if (c.mesh >= 0) r.releaseTerrain(c.mesh);
    c.mesh = r.uploadTerrain(v.data(), (uint32_t)v.size());
    P4 = pms();
    if (getenv("BRYCE_PROF")) logf("genMesh lod%d: columns %.2f volume %.2f faces %.2f upload %.2f quads %zu%c", lod, P1, P2, P3, P4, v.size() / 4, 10);
    c.lod = lod;
}

static bool nearArena(float x, float z, float extra) {
    for (auto& a : g_arenas) {
        if (!a.found) continue;
        float dx = x - a.pos.x, dz = z - a.pos.z, R = a.radius + extra;
        if (dx * dx + dz * dz < R * R) return true;
    }
    return false;
}

// Ruins, resources and trees for a chunk: deterministic, from procedural heights only (no player edits).
static void genObjects(Chunk& c) {
    float ox = c.cx * CHUNK_SIZE, oz = c.cz * CHUNK_SIZE;
    c.res.clear();
    c.trees.clear();
    c.ruins.clear();
    auto terrainHeight = [](float x, float z) { return procTop(vfloor(x), vfloor(z)) * VOX; };
    std::unordered_set<int64_t> usedBlocks;
    // Ruin?
    {
        float x = ox + CHUNK_SIZE * 0.5f, z = oz + CHUNK_SIZE * 0.5f;
        float h = terrainHeight(x, z);
        float dist = std::sqrt(x * x + z * z);
        if (hash3(c.cx, c.cz, 555) % 100 < 4 && h > 3 && dist > 180 && !nearArena(x, z, 40)) {
            float sl = std::fabs(terrainHeight(x + 8, z) - terrainHeight(x - 8, z)) + std::fabs(terrainHeight(x, z + 8) - terrainHeight(x, z - 8));
            if (sl < 6) {
                Ruin r{};
                r.c = {std::round(x / VOX) * VOX, h, std::round(z / VOX) * VOX};  // on a block corner
                r.c.y = terrainHeight(r.c.x + 1, r.c.z + 1);
                r.id = hash3(c.cx, c.cz, 556);
                r.tier = dist < 700 ? 0 : (dist < 1400 ? 1 : 2);
                c.ruins.push_back(r);
            }
        }
    }
    auto blocked = [&](float x, float z) {
        if (nearArena(x, z, 6)) return true;
        for (auto& r : c.ruins)
            if (std::fabs(x - r.c.x) < 11 && std::fabs(z - r.c.z) < 11) return true;
        return std::sqrt(x * x + z * z) < 30;  // keep spawn clearing open
    };
    Rng rng(hash3(c.cx, c.cz, 777));
    for (int k = 0; k < 40; k++) {
        float x = ox + rng.range(1, CHUNK_SIZE - 1), z = oz + rng.range(1, CHUNK_SIZE - 1);
        float roll = rng.f(), roll2 = rng.f();
        x = (vfloor(x) + 0.5f) * VOX; z = (vfloor(z) + 0.5f) * VOX;  // block centres
        if (!usedBlocks.insert(gridKey(vfloor(x), vfloor(z))).second) continue;  // one thing per block
        float h = terrainHeight(x, z);
        if (h < 1.2f || blocked(x, z)) continue;
        v3 n = terrainNormal(x, z);
        Biome b = biomeAt(x, z, h);
        int type = -1;
        bool steep = n.y < 0.8f;
        switch (b) {
        case BIOME_FOREST:
            if (!steep && roll < 0.62f) type = roll2 < 0.4f ? RES_PINE : (roll2 < 0.62f ? RES_OAK : (roll2 < 0.8f ? RES_REDWOOD : RES_BIRCH));
            else if (roll < 0.7f) type = RES_BERRY;
            else if (roll < 0.8f) type = RES_ROCK;
            else if (roll < 0.85f) type = RES_COPPER;
            break;
        case BIOME_PLAINS:
            if (!steep && roll < 0.2f) type = roll2 < 0.5f ? RES_OAK : RES_BIRCH;
            else if (roll < 0.27f) type = RES_BERRY;
            else if (roll < 0.38f) type = RES_ROCK;
            else if (roll < 0.46f) type = RES_COPPER;
            else if (roll < 0.48f) type = RES_IRON;
            break;
        case BIOME_DESERT:
            if (roll < 0.13f) type = RES_ROCK;
            else if (roll < 0.22f) type = RES_COPPER;
            else if (roll < 0.29f) type = RES_GOLD;
            else if (roll < 0.32f) type = RES_RUBY;
            else if (!steep && roll < 0.42f) type = h < 8 ? RES_PALM : RES_CACTUS;
            break;
        case BIOME_MOUNTAIN:
            if (roll < 0.2f) type = RES_ROCK;
            else if (roll < 0.32f) type = RES_IRON;
            else if (roll < 0.37f) type = RES_GOLD;
            else if (roll < 0.41f) type = RES_CRYSTAL;
            else if (!steep && roll < 0.52f) type = roll2 < 0.7f ? RES_PINE : RES_BIRCH;
            break;
        case BIOME_JUNGLE:
            if (!steep && roll < 0.55f) type = roll2 < 0.6f ? RES_JUNGLE : RES_OAK;
            else if (roll < 0.68f) type = RES_BERRY;
            else if (roll < 0.74f) type = RES_ROCK;
            break;
        case BIOME_SAVANNA:
            if (!steep && roll < 0.1f) type = RES_ACACIA;
            else if (roll < 0.2f) type = RES_ROCK;
            else if (roll < 0.24f) type = RES_BERRY;
            break;
        case BIOME_SWAMP:
            if (!steep && roll < 0.22f) type = RES_WILLOW;
            else if (roll < 0.3f) type = RES_BERRY;
            break;
        case BIOME_SNOW:
            if (roll < 0.12f) type = RES_ROCK;
            else if (roll < 0.2f) type = RES_CRYSTAL;
            else if (roll < 0.23f) type = RES_RUBY;
            else if (roll < 0.28f) type = RES_IRON;
            else if (!steep && roll < 0.4f) type = RES_SNOWPINE;
            break;
        default: break;
        }
        if (type < 0 || type == RES_ROCK || (type >= RES_COPPER && type <= RES_RUBY)) continue;  // no boulders; ores live underground as blocks now
        Resource res{};
        res.type = (uint8_t)type;
        res.scale = RES_DEFS[type].tree ? rng.range(0.8f, 1.35f) : rng.range(0.7f, 1.3f);
        if (type == RES_REDWOOD) res.scale = rng.range(1.0f, 1.4f);
        res.pos = {x, h - 0.05f, z};
        res.yaw = (float)rng.irange(0, 3) * (PI / 2);
        res.hp = RES_DEFS[type].hp;
        res.id = hash3(c.cx * 131 + k, c.cz, 999);
        res.alive = true;
        (RES_DEFS[type].tree ? c.trees : c.res).push_back(res);
    }
    // Extra tree pass: dense groves and scattered trees (ores stay as rare as before).
    Rng tr(hash3(c.cx, c.cz, 2468));
    for (int k = 0; k < 70; k++) {
        float x = ox + tr.range(1, CHUNK_SIZE - 1), z = oz + tr.range(1, CHUNK_SIZE - 1);
        float roll = tr.f(), roll2 = tr.f(), sc = tr.f(), yaw = tr.range(0, 2 * PI);
        x = (vfloor(x) + 0.5f) * VOX; z = (vfloor(z) + 0.5f) * VOX;  // block centres
        if (!usedBlocks.insert(gridKey(vfloor(x), vfloor(z))).second) continue;  // one thing per block
        float h = terrainHeight(x, z);
        if (h < 1.2f || blocked(x, z)) continue;
        if (terrainNormal(x, z).y < 0.8f) continue;
        Biome b = biomeAt(x, z, h);
        float grove = clampf(perlin(x * 0.012f, z * 0.012f, 919) * 1.5f + 0.5f, 0, 1);  // clumps
        float density = b == BIOME_FOREST ? 0.55f + 0.45f * grove : b == BIOME_PLAINS ? 0.08f + 0.4f * grove * grove
                      : b == BIOME_MOUNTAIN ? 0.25f * grove : b == BIOME_SNOW ? 0.2f * grove
                      : b == BIOME_JUNGLE ? 0.7f + 0.3f * grove : b == BIOME_SAVANNA ? 0.04f + 0.08f * grove : b == BIOME_SWAMP ? 0.3f * grove + 0.05f : 0.05f;
        if (roll > density) continue;
        int type;
        switch (b) {
        case BIOME_FOREST: type = roll2 < 0.4f ? RES_PINE : roll2 < 0.62f ? RES_OAK : roll2 < 0.78f ? RES_REDWOOD : RES_BIRCH; break;
        case BIOME_PLAINS: type = roll2 < 0.5f ? RES_OAK : roll2 < 0.85f ? RES_BIRCH : RES_PINE; break;
        case BIOME_MOUNTAIN: type = roll2 < 0.75f ? RES_PINE : RES_BIRCH; break;
        case BIOME_SNOW: type = RES_SNOWPINE; break;
        case BIOME_JUNGLE: type = roll2 < 0.55f ? RES_JUNGLE : roll2 < 0.8f ? RES_OAK : RES_PALM; break;
        case BIOME_SAVANNA: type = RES_ACACIA; break;
        case BIOME_SWAMP: type = RES_WILLOW; break;
        default: type = h < 8 ? RES_PALM : RES_CACTUS; break;
        }
        Resource res{};
        res.type = (uint8_t)type;
        res.scale = 0.8f + 0.55f * sc;
        if (type == RES_REDWOOD) res.scale = 1.0f + 0.4f * sc;
        res.pos = {x, h - 0.05f, z};
        res.yaw = std::floor(yaw / (PI / 2)) * (PI / 2);
        res.hp = RES_DEFS[type].hp;
        res.id = hash3(c.cx * 977 + k, c.cz, 1999);
        res.alive = true;
        c.trees.push_back(res);
    }
}

void World::genContent(Chunk& c, double time) {
    float ox = c.cx * CHUNK_SIZE, oz = c.cz * CHUNK_SIZE;
    genObjects(c);
    c.decor.clear();
    std::unordered_set<int64_t> usedBlocks;
    for (auto& r : c.res) usedBlocks.insert(gridKey(vfloor(r.pos.x), vfloor(r.pos.z)));
    for (auto& r : c.trees) usedBlocks.insert(gridKey(vfloor(r.pos.x), vfloor(r.pos.z)));
    struct DecorGone {
        World* w;
        Chunk* c;
        ~DecorGone() {  // drop plants the player already broke
            auto& v = c->decor;
            v.erase(std::remove_if(v.begin(), v.end(), [&](const Decor& d) { return w->removedDecor.count(gridKey(vfloor(d.pos.x), vfloor(d.pos.z))) != 0; }), v.end());
            for (auto& kv : w->placedDecor)  // and add the ones they planted here
                if ((int)std::floor(kv.second.pos.x / CHUNK_SIZE) == c->cx && (int)std::floor(kv.second.pos.z / CHUNK_SIZE) == c->cz) v.push_back(kv.second);
        }
    } decorGone{this, &c};
    for (auto& res : c.res) {
        auto it = depleted.find(res.id);
        if (it == depleted.end()) continue;
        if (it->second > time) res.alive = false;
        else depleted.erase(it);
    }
    // Decorations: grass, flowers, shrubs, pebbles, reeds.
    Rng dr(hash3(c.cx, c.cz, 4321));
    static const v3 FLOWERS[6] = {{1.0f, 0.95f, 0.3f}, {0.95f, 0.3f, 0.35f}, {0.7f, 0.45f, 1.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 0.55f, 0.15f}, {0.4f, 0.6f, 1.0f}};
    for (int k = 0; k < 520; k++) {
        float x = ox + dr.range(0, CHUNK_SIZE), z = oz + dr.range(0, CHUNK_SIZE);
        float roll = dr.f();
        x = (vfloor(x) + 0.5f) * VOX; z = (vfloor(z) + 0.5f) * VOX;  // block centres
        if (!usedBlocks.insert(gridKey(vfloor(x), vfloor(z))).second) continue;  // one thing per block
        float h = terrainHeight(x, z);
        if (nearArena(x, z, 0)) { dr.f(); continue; }
        Biome b = biomeAt(x, z, h);
        Decor d{};
        d.pos = {x, h, z};
        d.yaw = (float)dr.irange(0, 3) * (PI / 2);
        d.scale = dr.range(0.7f, 1.3f);
        float patch = perlin(x * 0.05f, z * 0.05f, 811);
        if (h < 0.3f) {
            if (h > -1.2f && roll < 0.25f) { d.type = DEC_REED; d.col = {0.35f, 0.45f, 0.18f}; c.decor.push_back(d); }
            continue;
        }
        v3 n = terrainNormal(x, z);
        if (n.y < 0.75f) { if (roll < 0.04f) { d.type = DEC_PEBBLE; d.col = {0.5f, 0.48f, 0.45f}; c.decor.push_back(d); } continue; }
        switch (b) {
        case BIOME_PLAINS:
        case BIOME_FOREST:
            if (roll < 0.78f) { d.type = DEC_GRASS; d.col = lerp3(v3{0.25f, 0.45f, 0.12f}, v3{0.45f, 0.55f, 0.18f}, dr.f()); }
            else if (roll < 0.78f + 0.2f * clampf(patch + 0.4f, 0, 1)) { d.type = DEC_FLOWER; d.col = FLOWERS[(hash3((int)(x / 9), (int)(z / 9), 3) + dr.irange(0, 1)) % 6]; }
            else if (roll < 0.985f) { d.type = DEC_SHRUB; d.col = {0.2f, 0.38f, 0.14f}; }
            else { d.type = DEC_PEBBLE; d.col = {0.55f, 0.53f, 0.5f}; }
            break;
        case BIOME_DESERT:
            if (roll < 0.06f) { d.type = DEC_SHRUB; d.col = {0.5f, 0.45f, 0.25f}; }
            else if (roll < 0.1f) { d.type = DEC_PEBBLE; d.col = {0.6f, 0.38f, 0.25f}; }
            else continue;
            break;
        case BIOME_MOUNTAIN:
            if (roll < 0.35f) { d.type = DEC_GRASS; d.col = {0.4f, 0.45f, 0.25f}; }
            else if (roll < 0.4f) { d.type = DEC_FLOWER; d.col = FLOWERS[2 + (k & 1)]; }
            else if (roll < 0.48f) { d.type = DEC_PEBBLE; d.col = {0.5f, 0.48f, 0.45f}; }
            else continue;
            break;
        case BIOME_SNOW:
            if (roll < 0.04f) { d.type = DEC_PEBBLE; d.col = {0.6f, 0.62f, 0.66f}; }
            else continue;
            break;
        case BIOME_JUNGLE:  // thick undergrowth
            if (roll < 0.6f) { d.type = DEC_GRASS; d.col = lerp3(v3{0.15f, 0.45f, 0.1f}, v3{0.3f, 0.55f, 0.12f}, dr.f()); }
            else if (roll < 0.85f) { d.type = DEC_SHRUB; d.col = {0.12f, 0.4f, 0.1f}; }
            else if (roll < 0.95f) { d.type = DEC_FLOWER; d.col = FLOWERS[1 + (k % 2) * 3]; }
            else continue;
            break;
        case BIOME_SAVANNA:  // dry tall grass
            if (roll < 0.55f) { d.type = DEC_GRASS; d.col = lerp3(v3{0.55f, 0.52f, 0.22f}, v3{0.66f, 0.6f, 0.28f}, dr.f()); }
            else if (roll < 0.6f) { d.type = DEC_SHRUB; d.col = {0.45f, 0.42f, 0.2f}; }
            else if (roll < 0.64f) { d.type = DEC_PEBBLE; d.col = {0.6f, 0.55f, 0.45f}; }
            else continue;
            break;
        case BIOME_SWAMP:  // reeds, murky grass, the odd blue flower
            if (roll < 0.35f) { d.type = DEC_REED; d.col = {0.35f, 0.45f, 0.18f}; }
            else if (roll < 0.75f) { d.type = DEC_GRASS; d.col = lerp3(v3{0.25f, 0.33f, 0.14f}, v3{0.34f, 0.4f, 0.18f}, dr.f()); }
            else if (roll < 0.8f) { d.type = DEC_FLOWER; d.col = FLOWERS[5]; }
            else if (roll < 0.86f) { d.type = DEC_SHRUB; d.col = {0.2f, 0.3f, 0.12f}; }
            else continue;
            break;
        default: continue;
        }
        c.decor.push_back(d);
    }
}

void World::remesh(Renderer& r, Chunk& c, int lod) {
    genMesh(c, r, lod);
    for (auto& res : c.res) res.pos.y = terrainHeight(res.pos.x, res.pos.z) - 0.15f * res.scale;
}

void decorSupportChanged(int bx, int by, int bz);  // building.cpp
extern World W;
int lightAt(int x, int y, int z) {
    const int GW = CHUNK_BLOCKS + 2;
    int cx = chunkOfBlock(x), cz = chunkOfBlock(z);
    auto f = W.chunks.find(World::key(cx, cz));
    if (f == W.chunks.end() || f->second.light.empty()) return 15 << 4;
    const Chunk& c = f->second;
    int i = x - cx * CHUNK_BLOCKS + 1, j = z - cz * CHUNK_BLOCKS + 1;
    if (y < c.lightY0) return 0;
    if (y >= c.lightY0 + c.lightH) return 15 << 4;
    return c.light[((size_t)(y - c.lightY0) * GW + j) * GW + i];
}
void World::setBlock(Renderer& r, int bx, int by, int bz, uint8_t type) {
    auto& col = g_vox[gridKey(bx, bz)];
    bool found = false;
    for (auto& e : col)
        if (e.first == by) { e.second = type; found = true; }
    if (!found) col.push_back({by, type});
    const int N = (int)(CHUNK_SIZE / VOX);
    auto cdiv = [&](int v) { return v >= 0 ? v / N : -((-v + N - 1) / N); };
    // Rebuild this chunk, plus neighbours when the block sits on a chunk edge (their side faces change).
    int64_t done[9];
    int nd = 0;
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            int64_t k = key(cdiv(bx + dx), cdiv(bz + dz));
            bool seen = false;
            for (int i = 0; i < nd; i++) seen |= done[i] == k;
            if (seen) continue;
            done[nd++] = k;
            auto it = chunks.find(k);
            if (it != chunks.end()) remesh(r, it->second, it->second.lod == 3 ? 3 : 0);
        }
    liquidPoke(bx, by, bz);
    decorSupportChanged(bx, by, bz);
}

// In chunks^2: <=2 full blocks with caves, <=5 full blocks with caves filled, <=9 coarse, beyond coarser.
static int lodFor(int dc2) { return dc2 <= 4 ? 0 : dc2 <= 25 ? 3 : (dc2 <= 81 ? 1 : 2); }

void World::update(Renderer& r, v3 center, double time, int budget) {
    int ccx = (int)std::floor(center.x / CHUNK_SIZE), ccz = (int)std::floor(center.z / CHUNK_SIZE);
    for (auto it = chunks.begin(); it != chunks.end();) {
        int dx = it->second.cx - ccx, dz = it->second.cz - ccz;
        if (dx * dx + dz * dz > (VIEW_CHUNKS + 2) * (VIEW_CHUNKS + 2)) {
            r.releaseTerrain(it->second.mesh);
            it = chunks.erase(it);
        } else ++it;
    }
    struct Want { int cx, cz, d; };
    std::vector<Want> want;
    for (int dz = -VIEW_CHUNKS; dz <= VIEW_CHUNKS; dz++)
        for (int dx = -VIEW_CHUNKS; dx <= VIEW_CHUNKS; dx++) {
            int d = dx * dx + dz * dz;
            if (d > VIEW_CHUNKS * VIEW_CHUNKS) continue;
            if (chunks.count(key(ccx + dx, ccz + dz))) continue;
            want.push_back({ccx + dx, ccz + dz, d});
        }
    std::sort(want.begin(), want.end(), [](const Want& a, const Want& b) { return a.d < b.d; });
    // Also stop on time, so walking into new land never costs more than a few ms in one frame.
    auto t0 = std::chrono::steady_clock::now();
    auto spentMs = [&]() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
    const double maxMs = budget > 100 ? 1e9 : 4.0;  // the big first load isn't limited
    for (auto& w : want) {
        if (budget <= 0 || spentMs() > maxMs) break;
        Chunk c;
        c.cx = w.cx;
        c.cz = w.cz;
        int lod = lodFor(w.d);
        genMesh(c, r, lod);
        genContent(c, time);
        budget -= (lod == 0 || lod == 3) ? 3 : 1;
        chunks.emplace(key(w.cx, w.cz), std::move(c));
    }
    // Work out full detail ahead of time for chunks just outside that range, so it's ready when you walk up.
    for (auto& kv : chunks) {
        Chunk& c = kv.second;
        int dx = c.cx - ccx, dz = c.cz - ccz;
        if (c.base.empty() && dx * dx + dz * dz <= 41) askPrep(c.cx, c.cz);
    }
    // Relight nearby chunks whose light sources changed (a torch placed or broken, a lamp powered, a furnace lit).
    static double nextLightCheck = 0;
    if (time >= nextLightCheck) {
        nextLightCheck = time + 0.25;
        static std::vector<int> tmp;
        int relit = 0;
        for (auto& kv : chunks) {
            Chunk& c = kv.second;
            if (c.lod != 0 || c.light.empty() || relit >= 3) continue;
            int dx = c.cx - ccx, dz = c.cz - ccz;
            if (dx * dx + dz * dz > 9) continue;
            if (chunkLightSources(c.cx, c.cz, tmp) != c.lightSig) { remesh(r, c, c.lod); relit++; }
        }
    }
    // Swap detail levels as the player moves (closest first, a couple per frame).
    int swaps = 2;
    for (auto& kv : chunks) {
        if (swaps <= 0 || spentMs() > maxMs) break;
        Chunk& c = kv.second;
        int dx = c.cx - ccx, dz = c.cz - ccz;
        int lod = lodFor(dx * dx + dz * dz);
        if (lod == c.lod) continue;
        if ((lod == 0 || lod == 3) && c.base.empty()) {  // needs the full-detail data: let the worker make it first
            if (!takePrep(c)) { askPrep(c.cx, c.cz); continue; }
        }
        remesh(r, c, lod);
        swaps--;
    }
}

static Resource grownShape(int bx, int by, int bz, int resType, uint32_t seed);
bool World::fellTree(Renderer& rr, int bx, int by, int bz, std::vector<FelledBlock>& out) {
    out.clear();
    auto edited = [](int x, int y, int z) {
        auto it = g_vox.find(gridKey(x, z));
        if (it == g_vox.end()) return false;
        for (auto& e : it->second) if (e.first == y) return true;
        return false;
    };
    // A tree grown from a sapling: cut at its base, everything of it that is still there comes down.
    for (size_t gi = 0; gi < grownTrees.size(); gi++) {
        GrownTree gt = grownTrees[gi];
        if (gt.x != bx || gt.y != by || gt.z != bz) continue;
        Resource t = grownShape(gt.x, gt.y, gt.z, gt.type, gt.seed);
        std::unordered_set<int64_t> touched;
        forTreeBlocks(t, [&](int x, int y, int z, uint8_t b) {
            auto it = g_vox.find(gridKey(x, z));
            if (it == g_vox.end()) return;
            for (auto& e : it->second)
                if (e.first == y && e.second == b) {
                    e.second = B_AIR;
                    out.push_back({x, y, z, b});
                    for (int k = -1; k <= 1; k++)
                        for (int j = -1; j <= 1; j++) touched.insert(key(chunkOfBlock(x + j), chunkOfBlock(z + k)));
                }
        });
        grownTrees.erase(grownTrees.begin() + gi);
        for (auto k : touched) {
            auto it = chunks.find(k);
            if (it != chunks.end() && (it->second.lod == 0 || it->second.lod == 3)) remesh(rr, it->second, it->second.lod);
        }
        return !out.empty();
    }
    if (edited(bx, by, bz) || !isLogBlock(treeBlock(bx, by, bz))) return false;  // player-built logs never fell
    int cx = chunkOfBlock(bx), cz = chunkOfBlock(bz);
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            std::vector<Resource> list = chunkTrees(cx + dx, cz + dz);
            for (auto& r : list) {
                int tx = vfloor(r.pos.x), tz = vfloor(r.pos.z), ty = (int)std::lround(r.pos.y / VOX);
                if (ty != by) continue;
                bool base = (bx == tx && bz == tz) || (r.type == RES_REDWOOD && bx - tx >= 0 && bx - tx <= 1 && bz - tz >= 0 && bz - tz <= 1);
                if (!base) continue;
                std::unordered_set<int64_t> touched;
                forTreeBlocks(r, [&](int x, int y, int z, uint8_t t) {
                    if (edited(x, y, z) || treeBlock(x, y, z) != t) return;
                    g_vox[gridKey(x, z)].push_back({y, (uint8_t)B_AIR});
                    out.push_back({x, y, z, t});
                    for (int k = -1; k <= 1; k++)
                        for (int j = -1; j <= 1; j++) touched.insert(key(chunkOfBlock(x + j), chunkOfBlock(z + k)));
                });
                for (auto k : touched) {
                    auto it = chunks.find(k);
                    if (it != chunks.end() && (it->second.lod == 0 || it->second.lod == 3)) remesh(rr, it->second, it->second.lod);
                }
                return true;
            }
        }
    return false;
}

static Resource grownShape(int bx, int by, int bz, int resType, uint32_t seed) {
    Resource t{};
    t.type = (uint8_t)resType;
    t.pos = {(bx + 0.5f) * VOX, by * VOX, (bz + 0.5f) * VOX};
    t.scale = 0.85f + 0.4f * ((seed % 1000) / 1000.0f);
    t.id = seed;
    return t;
}
int World::growTree(Renderer& rr, int bx, int by, int bz, int resType, uint32_t seed) {
    Resource t = grownShape(bx, by, bz, resType, seed);
    grownTrees.push_back({bx, by, bz, (uint8_t)resType, seed});
    std::unordered_set<int64_t> touched;
    int placed = 0;
    forTreeBlocks(t, [&](int x, int y, int z, uint8_t b) {
        if (blockAt(x, y, z) != B_AIR) return;
        auto& col = g_vox[gridKey(x, z)];
        bool found = false;
        for (auto& e : col) if (e.first == y) { e.second = b; found = true; }
        if (!found) col.push_back({y, b});
        placed++;
        for (int k = -1; k <= 1; k++)
            for (int j = -1; j <= 1; j++) touched.insert(key(chunkOfBlock(x + j), chunkOfBlock(z + k)));
    });
    for (auto k : touched) {
        auto it = chunks.find(k);
        if (it != chunks.end() && (it->second.lod == 0 || it->second.lod == 3)) remesh(rr, it->second, it->second.lod);
    }
    return placed;
}

float groundBelow(float x, float y, float z) {
    int bx = vfloor(x), bz = vfloor(z), by = vfloor(y);
    for (int k = 0; k < 80; k++, by--)
        if (solidAt(bx, by, bz)) return (by + 1) * VOX;
    return terrainHeight(x, z);
}

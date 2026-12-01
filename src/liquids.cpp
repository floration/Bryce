// Liquids: their own layer on top of the block grid. A cell can hold water at level 1..8 (8 = a source).
// The sea is procedural water (any open cell at or below sea level with sky above it) and is always a source,
// so it never runs out. Water you place flows: it falls, spreads up to 4 cells sideways on the ground, and two
// sources next to each other over solid ground make a new source (the classic infinite water pool).
#include "game.h"
#include <algorithm>
#include <unordered_set>

std::unordered_map<int64_t, uint8_t> g_liquid;
static std::unordered_set<int64_t> g_pending, g_pendingLava;

static int64_t lkey(int x, int y, int z) { return ((int64_t)(x & 0xfffff) << 40) ^ ((int64_t)(y & 0xfffff) << 20) ^ (int64_t)(z & 0xfffff); }
static void lunkey(int64_t k, int& x, int& y, int& z) {
    auto sx = [](int64_t v) { v &= 0xfffff; return (int)(v >= 0x80000 ? v - 0x100000 : v); };
    x = sx(k >> 40); y = sx(k >> 20); z = sx(k);
}

// Full blocks and full-cube pieces keep water out; anything partial can share its cell with water.
static bool blocksWater(int x, int y, int z) { return solidAt(x, y, z) || pieceBlocksWater(x, y, z); }
bool isSeaWater(int x, int y, int z) {
    if ((y + 1) * VOX > SEA_LEVEL + 0.01f) return false;  // only at or below sea level
    if (blocksWater(x, y, z)) return false;
    return surfaceTop(x, z) <= y;  // open to the sky (not a cave under land)
}
// The sea is ordinary water: every open cell at or below sea level starts out as a source. Only changes are
// stored: a stored 0 marks sea water that was taken away (it refills by the normal rules unless walled off).
int liquidAt(int x, int y, int z) {
    auto it = g_liquid.find(lkey(x, y, z));
    if (it != g_liquid.end()) return (it->second & 0x80) ? 0 : it->second;
    return isSeaWater(x, y, z) ? 8 : 0;
}
// Lava is stored in the same layer with the top bit set (0x80 | level). Lakes and pits start out full; lava
// never makes new sources (it can't be duplicated), flows slowly and only about 3 cells.
int lavaAt(int x, int y, int z) {
    auto it = g_liquid.find(lkey(x, y, z));
    if (it != g_liquid.end()) return (it->second & 0x80) ? (it->second & 0x7f) : 0;
    if (blocksWater(x, y, z)) return 0;
    return lavaNatural(x, y, z) ? 8 : 0;
}
static void storeLava(int64_t k, int x, int y, int z, int level) {
    bool natural = !blocksWater(x, y, z) && lavaNatural(x, y, z);
    if ((natural && level == 8) || (!natural && level <= 0 && !isSeaWater(x, y, z))) g_liquid.erase(k);
    else g_liquid[k] = level > 0 ? (uint8_t)(0x80 | std::min(level, 8)) : (uint8_t)0;
}
void setLava(int x, int y, int z, int level) {
    storeLava(lkey(x, y, z), x, y, z, level);
    liquidPoke(x, y, z);
}
static void storeLiquid(int64_t k, int x, int y, int z, int level) {
    bool sea = isSeaWater(x, y, z);
    if ((sea && level == 8) || (!sea && level <= 0)) g_liquid.erase(k);  // back to what the world started with
    else g_liquid[k] = (uint8_t)std::max(0, level);
}
void setLiquid(int x, int y, int z, int level) {
    int before = liquidAt(x, y, z);
    storeLiquid(lkey(x, y, z), x, y, z, level);
    if (level > 0 && before <= 0) waterWashes(x, y, z);
    liquidPoke(x, y, z);
}
// Is the camera below the water surface of the cell it's in (any water, the sea included)?
bool eyeUnderwater() {
    int x = vfloor(eye.x), y = vfloor(eye.y), z = vfloor(eye.z);
    int L = liquidAt(x, y, z);
    if (L <= 0) return false;
    bool falling = liquidAt(x, y + 1, z) > 0;
    float top = y * VOX + (falling ? VOX : VOX * 0.875f * (L == 8 ? 1.0f : L / 8.0f));
    return eye.y < top;
}
void liquidPoke(int x, int y, int z) {
    static const int D[7][3] = {{0, 0, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (auto& d : D) { g_pending.insert(lkey(x + d[0], y + d[1], z + d[2])); g_pendingLava.insert(lkey(x + d[0], y + d[1], z + d[2])); }
}
// A placed source that would refill because two sources sit beside it over something to stand on.
bool liquidRefills(int x, int y, int z) {
    static const int H[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int sources = 0;
    for (auto& h : H) if (liquidAt(x + h[0], y, z + h[1]) == 8) sources++;
    bool floor = blocksWater(x, y - 1, z) || liquidAt(x, y - 1, z) == 8;
    return sources >= 2 && floor;
}

// Work out what a cell should hold now. Returns the new level (0 = dry).
static int flowLevel(int x, int y, int z) {
    if (blocksWater(x, y, z)) return 0;
    int cur = liquidAt(x, y, z);
    if (cur == 8) return 8;                  // sources (the sea's included) stay until taken
    if (liquidRefills(x, y, z)) return 8;    // infinite water
    if (liquidAt(x, y + 1, z) > 0) return 7; // falling water
    static const int H[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int best = 0;
    for (auto& h : H) {
        int nx = x + h[0], nz = z + h[1];
        int L = liquidAt(nx, y, nz);
        if (L <= 0) continue;
        // water only spreads sideways from cells that rest on something (otherwise it falls instead)
        bool resting = L == 8 || blocksWater(nx, y - 1, nz) || liquidAt(nx, y - 1, nz) > 0;
        if (!resting) continue;
        best = std::max(best, L == 8 ? 7 : L - 1);
    }
    return best >= 4 ? best : 0;  // spreads 4 cells from a source
}

// Lava: falls, and spreads about 3 cells along the ground (8 -> 6 -> 4 -> 2). No new sources ever.
static int flowLava(int x, int y, int z) {
    if (blocksWater(x, y, z)) return 0;
    int cur = lavaAt(x, y, z);
    if (cur == 8) return 8;
    if (lavaAt(x, y + 1, z) > 0) return 7;
    static const int H[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int best = 0;
    for (auto& h : H) {
        int nx = x + h[0], nz = z + h[1];
        int L = lavaAt(nx, y, nz);
        if (L <= 0) continue;
        bool resting = L == 8 || blocksWater(nx, y - 1, nz) || lavaAt(nx, y - 1, nz) > 0;
        if (!resting) continue;
        best = std::max(best, L == 8 ? 6 : L - 2);
    }
    return best >= 2 ? best : 0;
}
// Water meeting lava: a lava source sets into stone, flowing lava into cobblestone.
static bool quench(int x, int y, int z) {
    int L = lavaAt(x, y, z);
    if (L <= 0) return false;
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    bool wet = liquidAt(x, y, z) > 0;
    for (auto& d : D) wet = wet || liquidAt(x + d[0], y + d[1], z + d[2]) > 0;
    if (!wet) return false;
    storeLava(lkey(x, y, z), x, y, z, 0);
    W.setBlock(R, x, y, z, L == 8 ? B_STONE : B_COBBLE);
    playAt(SFX_SPLASH, v3{(x + 0.5f) * VOX, (y + 0.5f) * VOX, (z + 0.5f) * VOX}, 0.5f, 0.6f);
    burst(v3{(x + 0.5f) * VOX, (y + 1.0f) * VOX, (z + 0.5f) * VOX}, {0.8f, 0.8f, 0.8f}, 8, 2, 0.1f, 1.0f, false, 0.0f);
    return true;
}
void updateLiquids(float dt) {
    static float lacc = 0;
    lacc += dt;
    if (lacc >= 0.8f && !g_pendingLava.empty()) {  // lava moves about four times slower than water
        lacc = 0;
        std::vector<int64_t> work(g_pendingLava.begin(), g_pendingLava.end());
        g_pendingLava.clear();
        int budget = 300;
        for (int64_t k : work) {
            if (budget-- <= 0) { g_pendingLava.insert(k); continue; }
            int x, y, z;
            lunkey(k, x, y, z);
            if (quench(x, y, z)) continue;
            int want = flowLava(x, y, z), cur = lavaAt(x, y, z);
            if (want == cur) continue;
            if (want > 0 && liquidAt(x, y, z) > 0) { W.setBlock(R, x, y, z, B_COBBLE); continue; }  // lava running into water
            storeLava(k, x, y, z, want);
            if (want > 0 && cur <= 0) lavaTouches(x, y, z);
            liquidPoke(x, y, z);
        }
    }
    static float acc = 0;
    acc += dt;
    if (acc < 0.2f || g_pending.empty()) return;
    acc = 0;
    std::vector<int64_t> work(g_pending.begin(), g_pending.end());
    g_pending.clear();
    int budget = 400;
    for (int64_t k : work) {
        if (budget-- <= 0) { g_pending.insert(k); continue; }
        int x, y, z;
        lunkey(k, x, y, z);
        if (quench(x, y, z)) continue;
        int want = flowLevel(x, y, z);
        int cur = liquidAt(x, y, z);
        if (want == cur) continue;
        if (want > 0 && lavaAt(x, y, z) > 0) continue;  // the lava cell is quenched instead
        storeLiquid(k, x, y, z, want);
        if (want > 0 && cur <= 0) waterWashes(x, y, z);
        liquidPoke(x, y, z);  // neighbours re-check next tick (water advances one cell per tick)
    }
}

// Visible water: boxes slightly lower than a block (source 7/8, flowing water lower), falling columns full height.
// The sea near the camera, cell by cell (so drained or walled-off sea shows as such): runs of plain sea surface
// become one strip; sea cells beside a dry space get their side walls, down the whole column.
void drawSeaNear(int cx, int cz, int half) {
    const int ys = (int)std::floor(SEA_LEVEL / VOX + 0.001f) - 1;  // the top sea layer
    const float top = ys * VOX + VOX * 0.875f;
    for (int z = cz - half; z < cz + half; z++) {
        int run0 = 0;
        bool inRun = false;
        for (int x = cx - half; x <= cx + half; x++) {
            bool sea = x < cx + half && isSeaWater(x, ys, z) && g_liquid.find(lkey(x, ys, z)) == g_liquid.end();
            bool edge = false;
            if (sea) {
                static const int H[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& h : H) if (!blocksWater(x + h[0], ys, z + h[1]) && liquidAt(x + h[0], ys, z + h[1]) == 0) edge = true;
            }
            if (sea && !edge) { if (!inRun) { run0 = x; inRun = true; } continue; }
            if (inRun) { drawSeaStrip(run0 * VOX, x * VOX, z * VOX, (z + 1) * VOX, top); inRun = false; }
            if (sea && edge)  // beside a dry space: draw this column cell by cell with walls toward the gap
                for (int y = ys; y > ys - 64; y--) {
                    if (!isSeaWater(x, y, z) || g_liquid.count(lkey(x, y, z))) break;
                    auto open = [&](int nx, int nz) { return !blocksWater(nx, y, nz) && liquidAt(nx, y, nz) == 0; };
                    bool sides[4] = {open(x + 1, z), open(x - 1, z), open(x, z + 1), open(x, z - 1)};
                    if (y == ys) drawWaterCell(x, y, z, VOX * 0.875f, sides);
                    else if (sides[0] || sides[1] || sides[2] || sides[3]) drawWaterCell(x, y, z, VOX, sides);
                }
        }
    }
}
void drawLiquids() {
    for (auto& kv : g_liquid) {
        if (kv.second == 0) continue;  // a dried-out sea cell
        int x, y, z;
        lunkey(kv.first, x, y, z);
        if (kv.second & 0x80) {  // lava: an opaque glowing cell with walls toward open space
            int L = kv.second & 0x7f;
            v3 cc{(x + 0.5f) * VOX, y * VOX, (z + 0.5f) * VOX};
            if (std::fabs(cc.x - eye.x) > 140 || std::fabs(cc.z - eye.z) > 140) continue;
            bool falling = lavaAt(x, y + 1, z) > 0;
            float hgt = falling ? VOX : VOX * 0.875f * (L == 8 ? 1.0f : L / 8.0f);
            auto open = [&](int nx, int nz) { return !blocksWater(nx, y, nz) && lavaAt(nx, y, nz) < L; };
            bool sides[4] = {open(x + 1, z), open(x - 1, z), open(x, z + 1), open(x, z - 1)};
            drawLavaCell(x, y, z, hgt, sides);
            continue;
        }
        v3 c{(x + 0.5f) * VOX, y * VOX, (z + 0.5f) * VOX};
        if (std::fabs(c.x - eye.x) > 140 || std::fabs(c.z - eye.z) > 140) continue;
        bool falling = liquidAt(x, y + 1, z) > 0;
        float hgt = falling ? VOX : VOX * 0.875f * (kv.second == 8 ? 1.0f : kv.second / 8.0f);
        // a side wall wherever the neighbour is open air or shallower water (so steps between levels don't show gaps)
        auto side = [&](int nx, int nz) {
            if (blocksWater(nx, y, nz)) return false;
            int L = liquidAt(nx, y, nz);
            return L == 0 || (L < kv.second && L < 8 && liquidAt(nx, y + 1, nz) == 0);
        };
        bool sides[4] = {side(x + 1, z), side(x - 1, z), side(x, z + 1), side(x, z - 1)};
        drawWaterCell(x, y, z, hgt, sides);
    }
}

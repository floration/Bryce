// The old ruins (v112): what is left of the crystal civilisation.
// The world is cut into 640-block cells. Most cells hold a small surface ruin (broken walls, an old kiln, a carved
// stone) and every cell holds a great hall deep below (300 to 2,600 blocks down): marble walls and floor, calcite
// pillars, glow jars, a dead crystal machine on a dais, and four carved murals. A crystal guardian wakes when you
// come near a hall and keeps to it; when it falls it leaves crystal cores and the hall is quiet for good.
// Murals and carved stones point the way: the surface carving to the hall below, the hall's murals to deposits
// around it and to the next hall. Ruins are built into the world when the chunks around them load (once), and a
// pin goes on your map when you first find one. They never give recipes or working machines.
#include "bryce.h"
#include "build.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

static constexpr int CELL = 640;
struct RuinState { bool surf = false, deep = false, cleared = false, seenS = false, seenD = false, woke = false; };
static std::map<int64_t, RuinState> g_ruins;
static float g_ruinT = 0;

static uint32_t hash3(int a, int b, int c) {
    uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u ^ W.gen.seed * 2654435761u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}
static int64_t cellKey(int cx, int cz) { return ((int64_t)cx << 32) ^ (uint32_t)cz; }
// Where a cell's ruins are (the surface one only if `hasSurf`)
struct Sites { int sx, sz; bool hasSurf; int dx, dy, dz; };
static Sites sitesOf(int cx, int cz) {
    Sites s;
    uint32_t h = hash3(cx, cz, 1), g = hash3(cx, cz, 2);
    s.hasSurf = (h % 100) < 70;
    s.sx = cx * CELL + 80 + (int)(h % (CELL - 160));
    s.sz = cz * CELL + 80 + (int)((h >> 12) % (CELL - 160));
    s.dx = cx * CELL + 80 + (int)(g % (CELL - 160));
    s.dz = cz * CELL + 80 + (int)((g >> 12) % (CELL - 160));
    s.dy = -300 - (int)((g >> 4) % 2300);
    if (s.dy < YFLOOR + 30) s.dy = YFLOOR + 30;
    return s;
}
static bool loadedAround(int x, int z, int r) {
    for (int cz = fdiv(z - r, CS); cz <= fdiv(z + r, CS); cz++)
        for (int cx = fdiv(x - r, CS); cx <= fdiv(x + r, CS); cx++)
            if (!W.chunk(cx, cz, false)) return false;
    return true;
}
static BlockId stoneVar(BlockId stone, int v) {  // bricks 0, smooth 1, chiseled 2 of a buildable stone
    for (int k = 0; k < BUILD_STONES; k++) if (BUILD_STONE_BLOCK[k] == stone) return (BlockId)(CUBE0 + 3 * k + v);
    return B_COBBLE;
}

static void stampSurface(int x0, int z0, uint32_t h) {
    for (int dz = -4; dz <= 4; dz++)
        for (int dx = -4; dx <= 4; dx++) {
            bool wall = std::abs(dx) == 4 || std::abs(dz) == 4;
            int x = x0 + dx, z = z0 + dz, g = W.topSolid(x, z);
            if (isLiquid(W.get(x, g + 1, z))) continue;
            W.set(x, g, z, (hash3(x, z, 7) % 3) ? B_COBBLE : B_GRAVEL);  // (an old floor)
            if (!wall) { for (int y = g + 1; y <= g + 3; y++) if (W.get(x, y, z) != B_AIR && !isLeaves(W.get(x, y, z))) W.set(x, y, z, B_AIR); continue; }
            int hgt = (int)(hash3(x, z, 9) % 4);  // (broken: 0 to 3 courses left)
            if (dx == 0 || dz == 0) hgt = std::min(hgt, 1);  // (the doorways)
            for (int y = 1; y <= hgt; y++) W.set(x, g + y, z, hash3(x, y, z) % 4 ? B_COBBLE : B_MOSS);
        }
    // an old kiln in a corner, and the carved stone by the door
    int g = W.topSolid(x0 + 2, z0 + 2);
    W.set(x0 + 2, g + 1, z0 + 2, B_KILN);
    g = W.topSolid(x0, z0 - 3);
    W.set(x0, g + 1, z0 - 3, stoneVar(B_STONE, 2));
    (void)h;
}
static void stampDeep(int x0, int y0, int z0) {
    const BlockId WALL = stoneVar(B_MARBLE, 0), FLOOR = stoneVar(B_MARBLE, 1), CARVED = stoneVar(B_MARBLE, 2);
    for (int dy = -1; dy <= 9; dy++)
        for (int dz = -11; dz <= 11; dz++)
            for (int dx = -11; dx <= 11; dx++) {
                int x = x0 + dx, y = y0 + dy, z = z0 + dz;
                bool shell = std::abs(dx) == 11 || std::abs(dz) == 11 || dy == -1 || dy == 9;
                if (shell) {
                    if (dy != -1 && hash3(x, y, z) % 100 < 12) continue;  // (broken places: the rock shows through)
                    W.set(x, y, z, dy == -1 ? FLOOR : WALL);
                } else W.set(x, y, z, B_AIR);
            }
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            for (int y = 0; y < 9; y++) W.set(x0 + 6 * sx, y0 + y, z0 + 6 * sz, B_CALCITE);  // the pillars
            W.set(x0 + 5 * sx, y0, z0 + 5 * sz, B_GLOW_JAR);
            W.set(x0 + 9 * sx, y0, z0 + 9 * sz, B_GLOW_JAR);
        }
    // the dais and the dead crystal machine on it
    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) W.set(x0 + dx, y0, z0 + dz, FLOOR);
    W.set(x0, y0 + 1, z0, B_CLEAR_QUARTZ);
    W.set(x0, y0 + 2, z0, B_CLEAR_QUARTZ);
    W.set(x0, y0 + 3, z0, B_CRYSTAL_SHARD);
    W.set(x0 + 1, y0 + 1, z0, B_AMETHYST); W.set(x0 - 1, y0 + 1, z0, B_AMETHYST);
    W.set(x0, y0 + 1, z0 + 1, B_AMETHYST); W.set(x0, y0 + 1, z0 - 1, B_AMETHYST);
    // the murals, one in the middle of each wall
    W.set(x0 + 11, y0 + 3, z0, CARVED); W.set(x0 - 11, y0 + 3, z0, CARVED);
    W.set(x0, y0 + 3, z0 + 11, CARVED); W.set(x0, y0 + 3, z0 - 11, CARVED);
}

static const char* compassWord(double dx, double dz) {
    static const char* N[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
    double a = std::atan2(dx, -dz);
    int i = (int)std::floor((a / (2 * PI)) * 8 + 0.5);
    return N[((i % 8) + 8) % 8];
}
static void pinRuin(int x, int z, const char* name) {
    if (!mapAddPin(x, z)) return;
    if (!g_pins.empty()) snprintf(g_pins.back().name, sizeof g_pins.back().name, "%s", name);
}

void updateRuins(float dt) {
    g_ruinT -= dt;
    if (g_ruinT > 0 || g_spectator) return;
    g_ruinT = 1.5f;
    int pcx = fdiv((int)std::floor(PL.pos.x), CELL), pcz = fdiv((int)std::floor(PL.pos.z), CELL);
    for (int cz = pcz - 1; cz <= pcz + 1; cz++)
        for (int cx = pcx - 1; cx <= pcx + 1; cx++) {
            Sites s = sitesOf(cx, cz);
            RuinState& R = g_ruins[cellKey(cx, cz)];
            if (s.hasSurf && !R.surf && loadedAround(s.sx, s.sz, 6)) { stampSurface(s.sx, s.sz, hash3(cx, cz, 3)); R.surf = true; }
            // the deep hall is built when you come within 64 blocks of it (its chunks are loaded then)
            dv3 hall{s.dx + 0.5, (double)s.dy, s.dz + 0.5};
            double dh = len(PL.pos - hall);
            if (!R.deep && dh < 64 && loadedAround(s.dx, s.dz, 13)) { stampDeep(s.dx, s.dy, s.dz); R.deep = true; }
            if (s.hasSurf && !R.seenS && len(PL.pos - dv3{s.sx + 0.5, PL.pos.y, s.sz + 0.5}) < 12) {
                R.seenS = true;
                say("Old walls: a ruin of the crystal people. A carved stone stands by the doorway (right click it).");
                pinRuin(s.sx, s.sz, "old ruin");
            }
            if (R.deep && !R.seenD && dh < 18) {
                R.seenD = true;
                say("A great hall of the crystal people, deep under the world.");
                pinRuin(s.dx, s.dz, "deep hall");
            }
            // the guardian wakes when you come into the hall, unless it has fallen
            if (R.deep && !R.cleared && dh < 14 && mobsGuardiansNear(hall, 40) == 0) {
                mobSpawnGuardian(hall + dv3{0, 1, 5}, hall);
                if (!R.woke) { notice("THE GUARDIAN WAKES"); say("Crystal grinds on crystal: the hall's guardian wakes!"); }
                R.woke = true;
            }
        }
}
void ruinGuardianFell(dv3 at) {
    int cx = fdiv((int)std::floor(at.x), CELL), cz = fdiv((int)std::floor(at.z), CELL);
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            Sites s = sitesOf(cx + dx, cz + dz);
            if (len(at - dv3{s.dx + 0.5, (double)s.dy, s.dz + 0.5}) < 40) {
                g_ruins[cellKey(cx + dx, cz + dz)].cleared = true;
                say("The guardian shatters. The hall falls quiet for good.");
                return;
            }
        }
}

// Right click a carved stone or a mural.
bool ruinUse(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    if (b != stoneVar(B_MARBLE, 2) && b != stoneVar(B_STONE, 2)) return false;
    int cx = fdiv(x, CELL), cz = fdiv(z, CELL);
    Sites s = sitesOf(cx, cz);
    char t[220];
    if (b == stoneVar(B_STONE, 2) && s.hasSurf && std::abs(x - s.sx) <= 5 && std::abs(z - s.sz) <= 5) {
        int down = y - s.dy, dist = (int)std::round(std::hypot((double)(s.dx - x), (double)(s.dz - z)));
        snprintf(t, sizeof t, "The carving shows a great hall under the earth: about %d blocks down, %d blocks to the %s.", down, dist, compassWord(s.dx - x, s.dz - z));
        say(t);
        return true;
    }
    if (b == stoneVar(B_MARBLE, 2) && std::abs(x - s.dx) <= 12 && std::abs(z - s.dz) <= 12 && std::abs(y - s.dy) <= 10) {
        int side = x > s.dx ? 0 : x < s.dx ? 1 : z > s.dz ? 2 : 3;
        if (side < 2) {  // the next hall, east or west
            int nx = cx + (side == 0 ? 1 : -1);
            Sites n = sitesOf(nx, cz);
            int dist = (int)std::round(std::hypot((double)(n.dx - x), (double)(n.dz - z)));
            snprintf(t, sizeof t, "The mural shows another hall, %d blocks to the %s, %s.", dist, compassWord(n.dx - x, n.dz - z),
                     n.dy < s.dy - 8 ? (std::to_string(s.dy - n.dy) + " blocks deeper").c_str() : n.dy > s.dy + 8 ? (std::to_string(n.dy - s.dy) + " blocks higher").c_str() : "at about this depth");
            say(t);
            return true;
        }
        // a deposit near the hall: the rarest ore within 40 blocks (a sparse look through the rock)
        BlockId best = 0; int bx = 0, by = 0, bz = 0, rank = -1;
        for (int dy = -24; dy <= 24; dy += 2)
            for (int dz = -40; dz <= 40; dz += 3)
                for (int dx = -40; dx <= 40; dx += 3) {
                    BlockId o = W.get(s.dx + dx, s.dy + dy, s.dz + dz);
                    if (!isDeposit(o)) continue;
                    int r = (int)o;  // (later in the catalogue is rarer, roughly)
                    if (r > rank) { rank = r; best = o; bx = s.dx + dx; by = s.dy + dy; bz = s.dz + dz; }
                }
        if (!best) { say("The mural shows the rock around the hall, bare of ore.", false); return true; }
        int dist = (int)std::round(std::hypot((double)(bx - x), (double)(bz - z)));
        snprintf(t, sizeof t, "The mural shows %s in the rock: about %d blocks to the %s, %s.", BLOCKS[best].name, dist, compassWord(bx - x, bz - z),
                 by < y - 3 ? "below the hall" : by > y + 3 ? "above the hall" : "at the hall's level");
        say(t);
        return true;
    }
    return false;
}

void ruinsClear() { g_ruins.clear(); }
void ruinsSave(FILE* f) {
    uint32_t n = (uint32_t)g_ruins.size();
    fwrite(&n, 4, 1, f);
    for (auto& kv : g_ruins) {
        uint8_t b = (kv.second.surf ? 1 : 0) | (kv.second.deep ? 2 : 0) | (kv.second.cleared ? 4 : 0) | (kv.second.seenS ? 8 : 0) | (kv.second.seenD ? 16 : 0) | (kv.second.woke ? 32 : 0);
        fwrite(&kv.first, 8, 1, f); fwrite(&b, 1, 1, f);
    }
}
bool ruinsLoad(FILE* f) {
    g_ruins.clear();
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 1000000) return false;
    for (uint32_t i = 0; i < n; i++) {
        int64_t k; uint8_t b;
        if (fread(&k, 8, 1, f) != 1 || fread(&b, 1, 1, f) != 1) return false;
        RuinState R;
        R.surf = b & 1; R.deep = b & 2; R.cleared = b & 4; R.seenS = b & 8; R.seenD = b & 16; R.woke = b & 32;
        g_ruins[k] = R;
    }
    return true;
}

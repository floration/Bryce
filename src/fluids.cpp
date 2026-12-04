// Flowing liquids. Every liquid block the world generates (seas, lakes, rivers, lava) is a source. When a block
// changes next to a runny liquid it spreads: down as far as it can fall, then sideways in a thinning sheet, water 7
// blocks from its source and lava 3 (more slowly). A flowing block's level (1 thinnest edge .. 7, 8 falling) lives in
// a sparse map beside the blocks; no entry means a source. Take the source away and the flow drains back. Water with
// two sources beside it and something firm under it becomes a source itself, so a hole dug in a lake fills for
// good. Lava meeting water turns to obsidian (a source) or cobble (flowing lava).
// Only blocks near an edit are ever looked at, a few hundred a step, so a still world costs nothing.
#include "bryce.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {
std::unordered_map<int64_t, uint8_t> g_lvl;   // flowing blocks: 1..7 sideways, 8 falling
std::vector<int64_t> g_next;                  // to look at on the next step
std::unordered_set<int64_t> g_queued;
bool g_self = false;                          // our own set(): keep the level we are about to write
uint32_t g_step = 0;
const int WATER_REACH = 7, LAVA_REACH = 3;
const int BUDGET = 600;                       // blocks looked at per step (a burst carries over to the next)

bool runny(BlockId b) { return isLava(b) || (isLiquid(b) && liquidDef(b).flow); }
int reach(BlockId b) { return isLava(b) ? LAVA_REACH : WATER_REACH; }
// steps (of 0.25 s) between moves: water every step, lava as slow as its depth (lavaFlowTicks 10..40 game ticks)
int every(BlockId b) { return isLava(b) ? std::max(2, lavaFlowTicks(b) / 5) : 1; }

bool loaded(int x, int y, int z) {
    if (y <= YFLOOR || y >= YMAX || !inWorld(x, z)) return false;
    Chunk* c = W.chunk(fdiv(x, CS), fdiv(z, CS), false);
    return c && !c->outside;
}
BlockId at(int x, int y, int z) { return loaded(x, y, z) ? W.get(x, y, z) : B_BEDROCK; }  // (unloaded: a wall)
int level(int x, int y, int z) { auto it = g_lvl.find(blockKey(x, y, z)); return it == g_lvl.end() ? 0 : it->second; }
// what a flow can run into: air, and plants and small things on the ground (washed away)
bool open(BlockId b) { return b == B_AIR || (isCover(b) && b != B_PILE && !isWaterPlant(b)); }

void queue(int x, int y, int z) {
    if (g_next.size() > 400000) return;  // (a flood of edits far beyond what can flow: let it be)
    int64_t k = blockKey(x, y, z);
    if (g_queued.insert(k).second) g_next.push_back(k);
}
void queueAround(int x, int y, int z) {
    queue(x, y, z);
    queue(x + 1, y, z); queue(x - 1, y, z); queue(x, y + 1, z); queue(x, y - 1, z); queue(x, y, z + 1); queue(x, y, z - 1);
}
void put(int x, int y, int z, BlockId b, int lvl) {
    g_self = true;
    if (W.get(x, y, z) == b) {  // (only the level changes: the surface moves, remesh around it)
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++)
                if (Chunk* c = W.chunk(fdiv(x + dx, CS), fdiv(z + dz, CS), false)) c->meshDirty = true;
        W.edits++;
    } else W.set(x, y, z, b);
    g_self = false;
    int64_t k = blockKey(x, y, z);
    if (lvl > 0 && b != B_AIR) g_lvl[k] = (uint8_t)lvl; else g_lvl.erase(k);
    queueAround(x, y, z);
}
// a level as a spreading strength: sources and falling water count as full
int eff(int lvl) { return lvl == 8 ? 0 : lvl; }

const int D4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

// lava touching water hardens (true: this block is gone)
bool quench(int x, int y, int z, BlockId b, int lvl) {
    static const int D6[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    if (isLava(b)) {
        for (auto& o : D6)
            if (isWaterLike(at(x + o[0], y + o[1], z + o[2]))) {
                put(x, y, z, lvl == 0 ? B_OBSIDIAN : B_COBBLE, 0);
                sndAt(SND_SPLASH, blockCentre(x, y, z), 0.6f, 0.5f);
                return true;
            }
    } else if (isWaterLike(b)) {
        for (auto& o : D6) {
            int nx = x + o[0], ny = y + o[1], nz = z + o[2];
            BlockId n = at(nx, ny, nz);
            if (isLava(n)) { put(nx, ny, nz, level(nx, ny, nz) == 0 ? B_OBSIDIAN : B_COBBLE, 0); sndAt(SND_SPLASH, blockCentre(nx, ny, nz), 0.6f, 0.5f); }
        }
    }
    return false;
}

void update(int x, int y, int z) {
    if (!loaded(x, y, z)) return;
    BlockId b = W.get(x, y, z);
    if (!runny(b)) return;
    if (every(b) > 1 && g_step % every(b)) { queue(x, y, z); return; }  // (lava: not this step)
    int lvl = level(x, y, z);
    if (quench(x, y, z, b, lvl)) return;
    int R = reach(b);
    // A flowing block lives on what feeds it: the same liquid above (falling), or a stronger one beside it.
    if (lvl > 0) {
        int want;
        if (at(x, y + 1, z) == b) want = 8;
        else {
            int best = 99, sources = 0;
            for (auto& o : D4) {
                int nx = x + o[0], nz = z + o[1];
                if (at(nx, y, nz) != b) continue;
                int nl = level(nx, y, nz);
                if (nl == 0) sources++;
                best = std::min(best, eff(nl));
            }
            want = best + 1 <= R ? best + 1 : -1;
            BlockId under = at(x, y - 1, z);
            if (!isLava(b) && sources >= 2 && (solidBlock(under) || (under == b && level(x, y - 1, z) == 0))) want = 0;
        }
        if (want < 0) { put(x, y, z, B_AIR, 0); return; }  // (dried up)
        if (want != lvl) { put(x, y, z, b, want); lvl = want; }
    }
    // Down first: a flow that can fall doesn't spread.
    BlockId under = at(x, y - 1, z);
    if (open(under)) { put(x, y - 1, z, b, 8); return; }
    if (isLiquid(under) && lvl != 0) return;  // (a flow landing in a pool, or a sheet over water: it joins it)
    int e = eff(lvl);
    if (e + 1 > R) return;
    for (auto& o : D4) {
        int nx = x + o[0], nz = z + o[1];
        BlockId n = at(nx, y, nz);
        if (open(n)) put(nx, y, nz, b, e + 1);
        else if (n == b) { int nl = level(nx, y, nz); if (nl > e + 1 && nl != 8) queue(nx, y, nz); }
    }
}

void changed(int x, int y, int z) {
    if (g_self) return;
    g_lvl.erase(blockKey(x, y, z));  // (whatever was set here replaces a flow; a liquid set by the game is a source)
    queueAround(x, y, z);
}
}  // namespace

void fluidsInit() { g_blockChanged = changed; }

void fluidsClear() { g_lvl.clear(); g_next.clear(); g_queued.clear(); }

int fluidLevel(int x, int y, int z) { return level(x, y, z); }

bool fluidSource(int x, int y, int z) { return runny(W.get(x, y, z)) && level(x, y, z) == 0; }

void updateFluids(float dt) {
    static float acc = 0;
    acc += dt;
    if (acc < 0.25f) return;
    acc = 0;
    g_step++;
    if (g_next.empty()) return;
    std::vector<int64_t> now;
    now.swap(g_next);
    g_queued.clear();
    size_t n = std::min(now.size(), (size_t)BUDGET);
    // the rest wait for the next step (still queued)
    for (size_t i = n; i < now.size(); i++) if (g_queued.insert(now[i]).second) g_next.push_back(now[i]);
    int pcx = fdiv((int)std::floor(PL.pos.x), CS), pcz = fdiv((int)std::floor(PL.pos.z), CS);
    for (size_t i = 0; i < n; i++) {
        int x, y, z;
        unpackKey(now[i], x, y, z);
        if (std::abs(fdiv(x, CS) - pcx) > 10 || std::abs(fdiv(z, CS) - pcz) > 10) continue;  // (far away: stays as it is)
        update(x, y, z);
    }
}

void fluidsSave(FILE* f) {
    uint32_t n = (uint32_t)g_lvl.size();
    fwrite(&n, 4, 1, f);
    for (auto& kv : g_lvl) { fwrite(&kv.first, 8, 1, f); fwrite(&kv.second, 1, 1, f); }
}

bool fluidsLoad(FILE* f) {
    fluidsClear();
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 20000000) return false;
    for (uint32_t i = 0; i < n; i++) {
        int64_t k; uint8_t v;
        if (fread(&k, 8, 1, f) != 1 || fread(&v, 1, 1, f) != 1) return false;
        if (v >= 1 && v <= 8) g_lvl[k] = v;
    }
    return true;
}

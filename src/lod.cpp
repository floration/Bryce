// Distant terrain: beyond the full-detail chunks, the land out to 8192 chunks (131,072 blocks) is drawn in
// levels of coarser blocks, sampled straight from the world generator (no real blocks are generated for it):
//
//   level 0: 2 x 2 x 2 blocks out to 64 chunks      level 4:  32 x 32 x 32 out to 1,024 chunks
//   level 1: 4 x 4 x 4 out to 128 chunks            level 5:  64 x 64 x 64 out to 2,048 chunks
//   level 2: 8 x 8 x 8 out to 256 chunks            level 6: 128 x 128 x 128 out to 4,096 chunks
//   level 3: 16 x 16 x 16 out to 512 chunks         level 7: 256 x 256 x 256 out to 8,192 chunks
//
// Each level is a 1024 x 1024 grid of columns centred near the player, so on screen every level's blocks are
// about the same few pixels across. A column is a flat top at a whole number of its own block size, with
// steps down to lower neighbours, lit like block faces (tops full, sides darker). Each level leaves a hole
// where the next finer level is drawn; level 0's hole is a circle a little inside the full-detail chunks
// (they draw over the overlap). Centres move in steps of 128 of a level's blocks, so a level is rebuilt
// rarely.
//
// Building runs on worker threads (one per level that changed); the main thread only copies finished tiles
// to the GPU, a few a frame, and swaps a whole new set in at once so levels never disagree about holes.
#include "bryce.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <functional>

namespace {

constexpr int NLEV = 8, G = 1024, NS = G + 2;  // columns per side; samples per side (one extra ring)
constexpr int TT = 8, TC = G / TT;            // tiles per side, columns per tile side
inline int cellSize(int k) { return 2 << k; }
inline int snapSize(int k) { return 128 << k; }  // centres are multiples of this (and of the next level's cell)

struct TileOut { std::vector<TVertex> v; int minY = 0, maxY = 0; };
struct Want {
    int cx[NLEV] = {}, cz[NLEV] = {};
    int holeR = 0;  // level 0: hole radius in chunks around its centre
    uint32_t seed = 0;
    bool operator==(const Want& o) const {
        if (holeR != o.holeR || seed != o.seed) return false;
        for (int k = 0; k < NLEV; k++) if (cx[k] != o.cx[k] || cz[k] != o.cz[k]) return false;
        return true;
    }
};
struct Result {
    Want w;
    bool last = true;  // the job's farthest changed level is in (levels come in one at a time, nearest first)
    bool changed[NLEV] = {};
    TileOut tiles[NLEV][TT * TT];
};

// ---- worker side ----
struct LevelCache {  // owned by the worker
    int cx = INT32_MIN, cz = INT32_MIN;
    uint32_t seed = 0;
    std::vector<float> top;      // NS x NS column tops
    std::vector<uint32_t> col;   // sRGB colour per column
    int64_t builtKey[3] = {INT64_MIN, 0, 0};
};
LevelCache g_cache[NLEV];

static float rnd01(int x, int z) {
    uint32_t h = (uint32_t)x * 0x85EBCA77u ^ (uint32_t)z * 0xC2B2AE3Du ^ 0x9E3779B1u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return (h & 0xFFFFFF) / 16777216.0f;
}

// Runs fn(row) for rows 0..n-1 on several threads (each sets the generator's coarse-cell hint, which is per
// thread). The far levels sample a million columns each: every CPU thread takes a share of the rows.
struct RowJob { int c, r0, r1; const std::function<void(int)>* fn; };
DWORD WINAPI rowThread(void* p) {
    RowJob& j = *(RowJob*)p;
    Gen::lodCell(j.c);
    for (int r = j.r0; r < j.r1; r++) (*j.fn)(r);
    Gen::lodCell(0);
    return 0;
}
void parallelRows(int n, int c, const std::function<void(int)>& fn) {
    static int T = [] { SYSTEM_INFO si; GetSystemInfo(&si); return std::max(1, std::min(64, (int)si.dwNumberOfProcessors)); }();
    RowJob jobs[64];
    HANDLE th[64];
    int m = 0;
    for (int t = 0; t < T; t++) {
        jobs[t] = {c, n * t / T, n * (t + 1) / T, &fn};
        th[m] = CreateThread(nullptr, 0, rowThread, &jobs[t], 0, nullptr);
        if (th[m]) m++;
        else rowThread(&jobs[t]);  // (no thread to be had: do the share here)
    }
    if (m) WaitForMultipleObjects(m, th, TRUE, INFINITE);
    for (int i = 0; i < m; i++) CloseHandle(th[i]);
}

void sampleLevel(int k, int cx, int cz, const Gen& gen, LevelCache& L) {
    int c = cellSize(k);
    L.cx = cx; L.cz = cz; L.seed = gen.key();
    Gen::lodCell(c);
    struct Reset { ~Reset() { Gen::lodCell(0); } } reset;
    L.top.assign((size_t)NS * NS, 0);
    L.col.assign((size_t)NS * NS, 0);
    std::vector<float> ground((size_t)NS * NS);
    std::vector<uint8_t> wet((size_t)NS * NS);
    int x0 = cx - (G / 2 + 1) * c, z0 = cz - (G / 2 + 1) * c;  // corner of sample 0's column
    parallelRows(NS, c, [&](int iz) {
        for (int ix = 0; ix < NS; ix++) {
            size_t i = (size_t)iz * NS + ix;
            float x = (float)(x0 + ix * c) + c * 0.5f, z = (float)(z0 + iz * c) + c * 0.5f;
            // the average over the cell, not one point: a single sample can land on a narrow crest and stand a
            // whole coarse column up as a thin spike (a far range reads as a picket fence)
            float h = gen.height(x, z);
            if (c >= 4) {
                float q = c * 0.3f;
                h = (h * 2 + gen.height(x - q, z - q) + gen.height(x + q, z - q) + gen.height(x - q, z + q) + gen.height(x + q, z + q)) / 6.0f;
            }
            int g = (int)std::floor(h);
            int wt = gen.waterTop((int)std::floor(x), (int)std::floor(z), g);
            ground[i] = h;
            int ilo, ihi;
            BlockId ib;
            if (gen.iceRun((int)std::floor(x), (int)std::floor(z), g, wt, ilo, ihi, ib) && ihi >= std::max(g, wt)) {
                // ice on the water or the ground (sea ice, shelves, bergs, spikes): its top, in ice colours
                L.top[i] = std::round((float)(ihi + 1) / c) * c; wet[i] = ib == B_ICE ? 4 : 5;
            } else if (wt >= g) { L.top[i] = (float)wt + 0.88f; wet[i] = 1; }
            else { L.top[i] = std::round((float)(g + 1) / c) * c; wet[i] = 0; }
        }
    });
    parallelRows(NS, c, [&](int iz) {
        for (int ix = 0; ix < NS; ix++) {
            size_t i = (size_t)iz * NS + ix;
            float h = ground[i];
            float dx = (ground[(size_t)iz * NS + std::min(NS - 1, ix + 1)] - ground[(size_t)iz * NS + std::max(0, ix - 1)]) / (2.0f * c);
            float dz = (ground[(size_t)std::min(NS - 1, iz + 1) * NS + ix] - ground[(size_t)std::max(0, iz - 1) * NS + ix]) / (2.0f * c);
            float slope = std::sqrt(dx * dx + dz * dz);
            // per column: top tile | side tile << 8 | variety << 16 (3: water) | the tiles' top bits << 24 and << 26
            auto tiles = [](uint32_t tt, uint32_t ts) { return (tt & 255) | (ts & 255) << 8 | ((tt >> 8) & 3) << 24 | ((ts >> 8) & 3) << 26; };
            uint32_t col;
            if (wet[i] >= 4) col = (wet[i] == 4 ? tiles(TX_ICE, TX_ICE) : tiles(TX_PACKED_ICE, TX_PACKED_ICE));
            else if (wet[i]) col = tiles(TX_WATER, TX_WATER) | 3u << 16;
            else {
                // the generator's own surface block (biome, cliffs, snow), under the forest's canopy
                float x = (float)(x0 + ix * c) + c * 0.5f, z = (float)(z0 + iz * c) + c * 0.5f;
                int xi = (int)std::floor(x), zi = (int)std::floor(z), g = (int)std::floor(h);
                BlockId top, sub, leaf;
                int soil;
                gen.surfaceBlocks(xi, zi, g, slope > 1.1f ? 3 : 0, g - 1, top, sub, soil);
                int tt = BLOCKS[top].top, ts = BLOCKS[top].side;
                // under forest, the canopy's leaves on top, dithered by how thick the forest is
                float trees = gen.treeChance(x, z, h, leaf);
                if (trees > 0 && rnd01(x0 + ix * c, z0 + iz * c) < std::min(0.9f, trees * 1.4f)) tt = ts = BLOCKS[leaf].top;
                col = tiles((uint32_t)tt, (uint32_t)ts);
            }
            // a little variety column to column, like the speckle of block textures (three steps, so
            // neighbouring tops still merge often)
            uint32_t hsh = (uint32_t)(x0 + ix * c) * 73856093u ^ (uint32_t)(z0 + iz * c) * 19349663u;
            hsh ^= hsh >> 13; hsh *= 0x5bd1e995u; hsh ^= hsh >> 15;
            if (!wet[i]) col |= (hsh % 3) << 16;
            L.col[i] = col;
        }
    });
}

void buildLevel(int k, const Want& w, const LevelCache& L, TileOut* tiles) {
    int c = cellSize(k);
    int x0 = w.cx[k] - (G / 2) * c, z0 = w.cz[k] - (G / 2) * c;  // corner of column 0
    auto T = [&](int ix, int iz) { return L.top[(size_t)(iz + 1) * NS + (ix + 1)]; };
    auto C = [&](int ix, int iz) { return L.col[(size_t)(iz + 1) * NS + (ix + 1)] & 0x0F03FFFFu; };
    // the hole: level 0 a circle of chunks; others the extent of the level inside
    int hcx = fdiv(w.cx[0], CS), hcz = fdiv(w.cz[0], CS), hr = w.holeR;
    int hx0 = 0, hz0 = 0, hx1 = 0, hz1 = 0;
    if (k > 0) {
        int e = (G / 2) * cellSize(k - 1);
        hx0 = w.cx[k - 1] - e; hx1 = w.cx[k - 1] + e; hz0 = w.cz[k - 1] - e; hz1 = w.cz[k - 1] + e;
    }
    std::vector<uint8_t> hole((size_t)G * G);
    for (int iz = 0; iz < G; iz++)
        for (int ix = 0; ix < G; ix++) {
            int bx = x0 + ix * c, bz = z0 + iz * c;
            bool in;
            if (k == 0) { int dx = fdiv(bx, CS) - hcx, dz = fdiv(bz, CS) - hcz; in = hr > 0 && dx * dx + dz * dz <= hr * hr; }
            else in = bx >= hx0 && bx + c <= hx1 && bz >= hz0 && bz + c <= hz1;
            // beyond the world's edge there is nothing (a column counts by its centre)
            if (!inWorld(bx + c / 2, bz + c / 2)) in = true;
            hole[(size_t)iz * G + ix] = in;
        }
    auto H = [&](int ix, int iz) { return ix < 0 || iz < 0 || ix >= G || iz >= G || hole[(size_t)iz * G + ix]; };
    float skirt = 2.0f * c;
    const uint32_t SX = 2, SZ = 1, NEG = 1u << 5;  // NEG (bit 23 once shifted): the wall faces -x or -z  // face: 0 top, 1 a z wall, 2 an x wall (the shader shades and textures by it)
    for (int t = 0; t < TT * TT; t++) {
        TileOut& out = tiles[t];
        out.v.clear();
        int tx = t % TT, tz = t / TT;
        int mnY = 1 << 30, mxY = -(1 << 30);
        // vertices are local to the tile's corner (lodSlots places it relative to the render origin)
        int tbx = x0 + tx * TC * c, tbz = z0 + tz * TC * c;
        // packed: tiles and variety (from the column, with the tiles' top bits at 24-27) | face << 18 | level << 20 | side << 23
        auto put = [&](float x, float y, float z, uint32_t tiles, uint32_t face) { out.v.push_back({x - tbx, y, z - tbz, tiles | (face & 3) << 18 | (uint32_t)k << 20 | (face >> 5) << 23}); };
        for (int iz = tz * TC; iz < (tz + 1) * TC; iz++) {
            float Z0 = (float)(z0 + iz * c), Z1 = Z0 + c;
            for (int ix = tx * TC; ix < (tx + 1) * TC;) {
                if (H(ix, iz)) { ix++; continue; }
                float y = T(ix, iz);
                uint32_t col = C(ix, iz);
                // tops merge along x while the height and colour hold
                int run = 1;
                while (ix + run < (tx + 1) * TC && !H(ix + run, iz) && T(ix + run, iz) == y && C(ix + run, iz) == col) run++;
                float X0 = (float)(x0 + ix * c), X1 = (float)(x0 + (ix + run) * c);
                // counter-clockwise seen from above
                put(X0, y, Z0, col, 0); put(X0, y, Z1, col, 0); put(X1, y, Z1, col, 0); put(X1, y, Z0, col, 0);
                mxY = std::max(mxY, (int)std::ceil(y));
                // steps down to lower neighbours; walls down past the edge of the level or the hole
                auto bottom = [&](int nx, int nz) { return H(nx, nz) ? y - skirt : std::min(y, T(nx, nz)); };
                // north and south walls merge along the run where their bottoms match
                for (int side = 0; side < 2; side++) {
                    int nz = side ? iz + 1 : iz - 1;
                    float Zw = side ? Z1 : Z0;
                    for (int q = 0; q < run;) {
                        float bq = bottom(ix + q, nz);
                        int m = 1;
                        while (q + m < run && bottom(ix + q + m, nz) == bq) m++;
                        if (bq < y) {
                            float a0 = (float)(x0 + (ix + q) * c), a1 = (float)(x0 + (ix + q + m) * c);
                            if (!side) { put(a0, bq, Zw, col, SZ | NEG); put(a0, y, Zw, col, SZ | NEG); put(a1, y, Zw, col, SZ | NEG); put(a1, bq, Zw, col, SZ | NEG); }
                            else { put(a1, bq, Zw, col, SZ); put(a1, y, Zw, col, SZ); put(a0, y, Zw, col, SZ); put(a0, bq, Zw, col, SZ); }
                            mnY = std::min(mnY, (int)std::floor(bq));
                        }
                        q += m;
                    }
                }
                // west wall of the run's first column, east wall of its last
                float bw = bottom(ix - 1, iz), be = bottom(ix + run, iz);
                if (bw < y) { put(X0, bw, Z1, col, SX | NEG); put(X0, y, Z1, col, SX | NEG); put(X0, y, Z0, col, SX | NEG); put(X0, bw, Z0, col, SX | NEG); }
                if (be < y) { put(X1, be, Z0, col, SX); put(X1, y, Z0, col, SX); put(X1, y, Z1, col, SX); put(X1, be, Z1, col, SX); }
                mnY = std::min(mnY, (int)std::floor(std::min(bw, be)));
                ix += run;
            }
        }
        out.minY = mnY; out.maxY = mxY;
    }
}

struct LevelJob { int k; const Want* w; const Gen* gen; Result* res; };
DWORD WINAPI levelThread(void* p) {
    LevelJob& j = *(LevelJob*)p;
    LevelCache& L = g_cache[j.k];
    if (L.cx != j.w->cx[j.k] || L.cz != j.w->cz[j.k] || L.seed != j.w->seed || L.top.empty())
        sampleLevel(j.k, j.w->cx[j.k], j.w->cz[j.k], *j.gen, L);
    buildLevel(j.k, *j.w, L, j.res->tiles[j.k]);
    return 0;
}

CRITICAL_SECTION g_cs;
HANDLE g_wake = nullptr, g_thread = nullptr;
volatile bool g_quit = false;
bool g_jobPending = false;     // guarded by g_cs
Want g_jobWant;
Gen g_jobGen;
Result* g_done = nullptr;      // guarded by g_cs

DWORD WINAPI worker(void*) {
    while (!g_quit) {
        WaitForSingleObject(g_wake, 200);
        EnterCriticalSection(&g_cs);
        bool go = g_jobPending;
        Want w = g_jobWant;
        Gen gen = g_jobGen;
        g_jobPending = false;
        LeaveCriticalSection(&g_cs);
        if (!go || g_quit) continue;
        // one level at a time, nearest first, each on every CPU thread (see parallelRows), handed over as soon as
        // it is done: the land close by fills in first and the horizon follows
        int lastK = -1;
        int64_t keys[NLEV][3];
        for (int k = 0; k < NLEV; k++) {
            int64_t* key = keys[k];
            key[0] = (int64_t)w.cx[k] << 32 ^ (uint32_t)w.cz[k];
            key[1] = k == 0 ? (int64_t)w.holeR : ((int64_t)w.cx[k - 1] << 32 ^ (uint32_t)w.cz[k - 1]);
            key[2] = (int64_t)w.seed;
            const LevelCache& L = g_cache[k];
            if (!(L.builtKey[0] == key[0] && L.builtKey[1] == key[1] && L.builtKey[2] == key[2])) lastK = k;
        }
        if (lastK < 0) {  // nothing changed: say so, so the main side stops waiting
            Result* res = new Result;
            res->w = w;
            EnterCriticalSection(&g_cs);
            if (!g_done) g_done = res; else { g_done->last = true; delete res; }
            LeaveCriticalSection(&g_cs);
            continue;
        }
        for (int k = 0; k <= lastK && !g_quit; k++) {
            LevelCache& L = g_cache[k];
            if (L.builtKey[0] == keys[k][0] && L.builtKey[1] == keys[k][1] && L.builtKey[2] == keys[k][2]) continue;
            for (int q = 0; q < 3; q++) L.builtKey[q] = keys[k][q];
            Result* res = new Result;
            res->w = w;
            res->changed[k] = true;
            res->last = k == lastK;
            LevelJob job{k, &res->w, &gen, res};
            levelThread(&job);
            EnterCriticalSection(&g_cs);
            if (!g_done) g_done = res;
            else {  // (the last level not yet taken: add this one to it)
                g_done->changed[k] = true;
                for (int t = 0; t < TT * TT; t++) g_done->tiles[k][t] = std::move(res->tiles[k][t]);
                g_done->w.cx[k] = w.cx[k]; g_done->w.cz[k] = w.cz[k];
                g_done->last = res->last;
                delete res;
            }
            LeaveCriticalSection(&g_cs);
        }
    }
    return 0;
}

// ---- main thread side ----
struct DrawnTile { int mesh = -1; int minY = 0, maxY = 0; };
struct DrawnLevel { int cx = 0, cz = 0; bool valid = false; DrawnTile t[TT * TT]; };
DrawnLevel g_drawn[NLEV];
Result* g_up = nullptr;          // a finished set being copied to the GPU
int g_upNext = 0;                // next (level * tiles + tile) to copy
size_t g_upBytes = 0;
DrawnTile g_upTiles[NLEV][TT * TT];
bool g_inFlight = false;
Want g_posted;
bool g_havePosted = false;
uint32_t g_lodSeed = 0;

void releaseLevel(DrawnLevel& d) {
    for (auto& t : d.t) { if (t.mesh >= 0) R.releaseTerrain(t.mesh); t.mesh = -1; }
    d.valid = false;
}

}  // namespace

void lodShutdown() {
    if (!g_thread) return;
    g_quit = true;
    SetEvent(g_wake);
    WaitForSingleObject(g_thread, 10000);
    CloseHandle(g_thread);
    g_thread = nullptr;
    for (auto& d : g_drawn) releaseLevel(d);
    for (auto& l : g_upTiles) for (auto& t : l) { if (t.mesh >= 0) R.releaseTerrain(t.mesh); t.mesh = -1; }
    delete g_up; g_up = nullptr;
    delete g_done; g_done = nullptr;
}

// Keeps the levels centred on the player, with level 0's hole inside the full-detail area (chunks within r).
void lodUpdate(int pcx, int pcz, int r) {
    (void)pcx; (void)pcz;
    if (!g_thread) {
        InitializeCriticalSection(&g_cs);
        g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        g_thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
    }
    if (W.gen.key() != g_lodSeed) {  // a new world: drop what's drawn (the worker's caches are keyed by seed)
        g_lodSeed = W.gen.key();
        for (auto& d : g_drawn) releaseLevel(d);
    }
    // the set wanted now: each level's centre snaps to its step; level 0's hole stays inside the
    // full-detail area wherever the player is within half a step of the centre
    Want w;
    double px = PL.pos.x, pz = PL.pos.z;
    for (int k = 0; k < NLEV; k++) {
        int s = snapSize(k);
        w.cx[k] = (int)std::floor(px / s + 0.5f) * s;
        w.cz[k] = (int)std::floor(pz / s + 0.5f) * s;
    }
    int halfStepChunks = snapSize(0) / CS / 2;
    w.holeR = std::max(0, r - (int)std::ceil(halfStepChunks * 1.4143f) - 1);
    w.seed = W.gen.key();
    // a finished set: start copying it
    if (!g_up) {
        EnterCriticalSection(&g_cs);
        Result* res = g_done;
        g_done = nullptr;
        LeaveCriticalSection(&g_cs);
        if (res) {
            g_inFlight = !res->last;  // (more levels of this set still to come)
            if (res->w.seed == g_lodSeed) { g_up = res; g_upNext = 0; }
            else delete res;
        }
    }
    // copy a few tiles a frame (about 8 MB), then swap the whole set in at once
    if (g_up) {
        size_t bytes = 0;
        while (g_upNext < NLEV * TT * TT && bytes < (8u << 20)) {
            int k = g_upNext / (TT * TT), t = g_upNext % (TT * TT);
            g_upNext++;
            if (!g_up->changed[k]) continue;
            TileOut& o = g_up->tiles[k][t];
            DrawnTile& d = g_upTiles[k][t];
            d.mesh = o.v.empty() ? -1 : R.uploadTerrain(o.v.data(), (uint32_t)o.v.size());
            d.minY = o.minY; d.maxY = o.maxY;
            bytes += o.v.size() * sizeof(TVertex);
            g_upBytes += o.v.size() * sizeof(TVertex);
            std::vector<TVertex>().swap(o.v);
        }
        if (g_upNext >= NLEV * TT * TT) {
            int nl = 0;
            for (int k = 0; k < NLEV; k++) nl += g_up->changed[k];
            logf("distant terrain: %d levels rebuilt, %.1f MB\n", nl, g_upBytes / 1048576.0);
            g_upBytes = 0;
            for (int k = 0; k < NLEV; k++) {
                if (!g_up->changed[k]) continue;
                releaseLevel(g_drawn[k]);
                for (int t = 0; t < TT * TT; t++) { g_drawn[k].t[t] = g_upTiles[k][t]; g_upTiles[k][t] = DrawnTile{}; }
                g_drawn[k].cx = g_up->w.cx[k]; g_drawn[k].cz = g_up->w.cz[k];
                g_drawn[k].valid = true;
            }
            delete g_up;
            g_up = nullptr;
        }
    }
    // ask for a new set when the wanted one differs from the last asked for (one at a time)
    if (!g_inFlight && !g_up && (!g_havePosted || !(w == g_posted))) {
        EnterCriticalSection(&g_cs);
        g_jobWant = w;
        g_jobGen = W.gen;
        g_jobPending = true;
        LeaveCriticalSection(&g_cs);
        g_posted = w;
        g_havePosted = true;
        g_inFlight = true;
        SetEvent(g_wake);
    }
}

// Tiles of the levels in view.
void lodSlots(std::vector<TDraw>& out, const m4& vpFar) {
    Frustum F;
    F.fromVP(vpFar);
    for (int k = 0; k < NLEV; k++) {
        const DrawnLevel& lv = g_drawn[k];
        if (!lv.valid) continue;
        int c = cellSize(k), x0 = lv.cx - (G / 2) * c, z0 = lv.cz - (G / 2) * c;
        float w = (float)(TC * c);
        for (int t = 0; t < TT * TT; t++) {
            const DrawnTile& d = lv.t[t];
            if (d.mesh < 0) continue;
            float bx = (float)(x0 + (t % TT) * TC * c - g_orgX), bz = (float)(z0 + (t / TT) * TC * c - g_orgZ);
            v3 mn{bx, (float)d.minY, bz}, mx{bx + w, (float)d.maxY + 1, bz + w};
            bool in = true;
            for (auto& q : F.p) {
                float px = q.x >= 0 ? mx.x : mn.x, py = q.y >= 0 ? mx.y : mn.y, pz = q.z >= 0 ? mx.z : mn.z;
                if (q.x * px + q.y * py + q.z * pz + q.w < 0) { in = false; break; }
            }
            if (in) out.push_back({d.mesh, 0, ~0u, bx, 0, bz});
        }
    }
}

bool lodReady() {
    for (auto& d : g_drawn) if (!d.valid) return false;
    return !g_up && !g_inFlight;
}

float lodReach() { return (float)(G / 2 * cellSize(NLEV - 1)); }

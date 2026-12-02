// Distant terrain: beyond the full-detail chunks, the land out to 4096 chunks (65,536 blocks) is drawn as
// nested height-field rings sampled straight from the world generator (no blocks are ever generated for it).
//
// Level k samples the ground every 16 << k blocks on a 128 x 128 cell grid centred near the player, so each
// level reaches twice as far as the one inside it: 1,024 blocks for level 0 up to 65,536 for level 6. Each
// level leaves a hole exactly where the next finer one (or the full-detail chunks, for level 0) is drawn;
// centres snap to twice the level's spacing, so hole edges always fall on grid lines.
//
// Each cell is drawn the way the near world looks: a flat-topped column with steps down to lower neighbours,
// lit like block faces (tops full, sides darker), so distant hills read as big blocks rather than smooth
// slopes. Walls hang down from every edge that borders the hole or the outside, hiding cracks between levels.
// A level's mesh is cut into 4 x 4 tiles so tiles out of view are skipped.
//
// Sampling runs on a worker thread; the main thread only builds meshes from finished samples.
#include "bryce.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace {

constexpr int NLEV = 7, G = 128, NS = G + 3;  // cells per side; samples per side (one extra ring for normals)
constexpr int TT = 4, TC = G / TT;            // tiles per side, cells per tile side

struct Samples {
    int k = -1, cx = 0, cz = 0;  // level, centre (blocks)
    uint32_t seed = 0;
    std::vector<float> h;        // NS x NS cell tops (ground or water), cell centres from (cx - 64 s - s / 2, ...)
    std::vector<uint32_t> col;   // sRGB colour per sample
};

struct Level {
    Samples cur;                  // what is drawn
    int wantX = INT32_MIN, wantZ = INT32_MIN;
    int mesh[TT * TT];
    int tminY[TT * TT] = {}, tmaxY[TT * TT] = {};
    bool meshDirty = false;
    int holeX0 = 0, holeZ0 = 0, holeX1 = 0, holeZ1 = 0;  // the hole the mesh was built with
    Level() { for (int& m : mesh) m = -1; }
    void release() { for (int& m : mesh) { if (m >= 0) R.releaseTerrain(m); m = -1; } }
};

Level L[NLEV];
int g_pcx = 0, g_pcz = 0, g_r = 0;  // the full-detail area (chunks within g_r of g_pcx, g_pcz)
uint32_t g_lodSeed = 0;

// worker
CRITICAL_SECTION g_cs;
HANDLE g_wake = nullptr, g_thread = nullptr;
volatile bool g_quit = false;
struct Job { int k, cx, cz; Gen gen; bool pending = false; } g_job[NLEV];
Samples g_done[NLEV];
bool g_doneReady[NLEV] = {};

// Average colours of the block textures, for colouring distant land.
uint32_t texColour(int tile) {
    if (R.blockPx.empty()) return 0x808080;
    int tx = tile % 16, ty = tile / 16;
    int r = 0, g = 0, b = 0, n = 0;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const uint8_t* p = &R.blockPx[(size_t)((ty * 16 + y) * 256 + tx * 16 + x) * 4];
            if (p[3] < 128) continue;
            r += p[0]; g += p[1]; b += p[2]; n++;
        }
    if (!n) return 0x808080;
    auto c = [&](int v) { return (uint32_t)std::min(255, v * 2 / n); };  // the CPU atlas is halved
    return c(r) | c(g) << 8 | c(b) << 16;
}
uint32_t C_GRASS, C_FOREST, C_SAND, C_STONE, C_SNOW, C_WATER, C_GRAVEL;
uint32_t mixc(uint32_t a, uint32_t b, float t) {
    uint32_t o = 0;
    for (int i = 0; i < 3; i++) {
        float x = ((a >> (i * 8)) & 255) * (1 - t) + ((b >> (i * 8)) & 255) * t;
        o |= (uint32_t)std::min(255.0f, x + 0.5f) << (i * 8);
    }
    return o;
}

void sample(const Job& j, Samples& out) {
    int s = 16 << j.k;
    out.k = j.k; out.cx = j.cx; out.cz = j.cz; out.seed = j.gen.seed;
    out.h.assign(NS * NS, 0);
    out.col.assign(NS * NS, 0);
    int x0 = j.cx - (G / 2 + 1) * s, z0 = j.cz - (G / 2 + 1) * s;
    std::vector<float> ground(NS * NS);
    for (int iz = 0; iz < NS; iz++)
        for (int ix = 0; ix < NS; ix++) {
            if (g_quit) return;
            float x = (float)(x0 + ix * s + s / 2), z = (float)(z0 + iz * s + s / 2);
            float h = j.gen.height(x, z);
            ground[iz * NS + ix] = h;
            int g = (int)std::floor(h);
            int wt = j.gen.waterTop((int)x, (int)z, g);
            out.h[iz * NS + ix] = wt >= g ? (float)wt + 0.88f : (float)(g + 1);  // block tops, like the near world
        }
    for (int iz = 0; iz < NS; iz++)
        for (int ix = 0; ix < NS; ix++) {
            int i = iz * NS + ix;
            float h = ground[i], top = out.h[i];
            float dx = (ground[iz * NS + std::min(NS - 1, ix + 1)] - ground[iz * NS + std::max(0, ix - 1)]) / (2.0f * s);
            float dz = (ground[std::min(NS - 1, iz + 1) * NS + ix] - ground[std::max(0, iz - 1) * NS + ix]) / (2.0f * s);
            float slope = std::sqrt(dx * dx + dz * dz);
            uint32_t c;
            if (top < std::floor(h) + 0.95f) c = C_WATER;
            else if (h > 440) c = C_SNOW;
            else if (slope > 1.1f) c = C_STONE;
            else if (h < 3) c = C_SAND;
            else if (h > 380) c = mixc(C_GRASS, C_STONE, 0.5f);
            else c = mixc(C_GRASS, C_FOREST, std::min(1.0f, std::max(0.0f, slope * 0.8f)));
            // a little variety cell to cell, like the speckle of block textures
            uint32_t hsh = (uint32_t)(x0 + ix * s) * 73856093u ^ (uint32_t)(z0 + iz * s) * 19349663u;
            hsh ^= hsh >> 13; hsh *= 0x5bd1e995u; hsh ^= hsh >> 15;
            float jit = 0.93f + 0.12f * (float)(hsh & 1023) / 1023.0f;
            uint32_t o = 0;
            for (int ch = 0; ch < 3; ch++) o |= (uint32_t)std::min(255.0f, ((c >> (ch * 8)) & 255) * jit) << (ch * 8);
            out.col[i] = o;
        }
}

DWORD WINAPI worker(void*) {
    while (!g_quit) {
        WaitForSingleObject(g_wake, 200);
        for (;;) {
            Job j;
            bool any = false;
            EnterCriticalSection(&g_cs);
            for (int k = 0; k < NLEV; k++)  // finest first: it is the nearest
                if (g_job[k].pending) { j = g_job[k]; g_job[k].pending = false; any = true; break; }
            LeaveCriticalSection(&g_cs);
            if (!any || g_quit) break;
            Samples s;
            sample(j, s);
            if (g_quit) break;
            EnterCriticalSection(&g_cs);
            g_done[j.k] = std::move(s);
            g_doneReady[j.k] = true;
            LeaveCriticalSection(&g_cs);
        }
    }
    return 0;
}

void buildMesh(int k) {
    Level& lv = L[k];
    static std::vector<TVertex> V;
    const Samples& S = lv.cur;
    int s = 16 << k;
    int x0 = S.cx - (G / 2) * s, z0 = S.cz - (G / 2) * s;  // grid corner (sample index 1)
    auto H = [&](int ix, int iz) { return S.h[(iz + 1) * NS + (ix + 1)]; };
    auto inHole = [&](int ix, int iz) {  // cell (ix, iz) lies inside the hole
        int cx0 = x0 + ix * s, cz0 = z0 + iz * s;
        if (k == 0) {  // level 0 cells are single chunks: the hole is the round full-detail area
            int dx = fdiv(cx0, CS) - g_pcx, dz = fdiv(cz0, CS) - g_pcz;
            return dx * dx + dz * dz <= g_r * g_r;
        }
        return cx0 >= lv.holeX0 && cx0 + s <= lv.holeX1 && cz0 >= lv.holeZ0 && cz0 + s <= lv.holeZ1;
    };
    float skirt = 2.0f * s;
    auto put = [&](float x, float y, float z, uint32_t rgb, uint32_t shade) { V.push_back({x, y, z, rgb | shade << 24}); };
    lv.release();
    for (int t = 0; t < TT * TT; t++) {
        int tx = t % TT, tz = t / TT;
        V.clear();
        int mnY = 1 << 30, mxY = -(1 << 30);
        for (int iz = tz * TC; iz < (tz + 1) * TC; iz++)
            for (int ix = tx * TC; ix < (tx + 1) * TC; ix++) {
                if (inHole(ix, iz)) continue;
                float y = H(ix, iz);
                uint32_t c = S.col[(iz + 1) * NS + (ix + 1)] & 0xFFFFFF;
                float X0 = (float)(x0 + ix * s), X1 = X0 + s, Z0 = (float)(z0 + iz * s), Z1 = Z0 + s;
                // top, counter-clockwise seen from above
                put(X0, y, Z0, c, 255); put(X0, y, Z1, c, 255); put(X1, y, Z1, c, 255); put(X1, y, Z0, c, 255);
                // steps down to lower neighbours; walls down past the edge of the level or the hole
                auto bottom = [&](int nx, int nz) {
                    if (nx < 0 || nz < 0 || nx >= G || nz >= G || inHole(nx, nz)) return y - skirt;
                    return std::min(y, H(nx, nz));
                };
                float bw = bottom(ix - 1, iz), be = bottom(ix + 1, iz), bn = bottom(ix, iz - 1), bs = bottom(ix, iz + 1);
                uint32_t sx = 153, sz = 204;  // block side shading: 0.6 for x faces, 0.8 for z faces
                if (bw < y) { put(X0, bw, Z1, c, sx); put(X0, y, Z1, c, sx); put(X0, y, Z0, c, sx); put(X0, bw, Z0, c, sx); }
                if (be < y) { put(X1, be, Z0, c, sx); put(X1, y, Z0, c, sx); put(X1, y, Z1, c, sx); put(X1, be, Z1, c, sx); }
                if (bn < y) { put(X0, bn, Z0, c, sz); put(X0, y, Z0, c, sz); put(X1, y, Z0, c, sz); put(X1, bn, Z0, c, sz); }
                if (bs < y) { put(X1, bs, Z1, c, sz); put(X1, y, Z1, c, sz); put(X0, y, Z1, c, sz); put(X0, bs, Z1, c, sz); }
                mnY = std::min(mnY, (int)std::floor(std::min(std::min(bw, be), std::min(bn, bs))));
                mxY = std::max(mxY, (int)std::ceil(y));
            }
        lv.tminY[t] = mnY; lv.tmaxY[t] = mxY;
        lv.mesh[t] = V.empty() ? -1 : R.uploadTerrain(V.data(), (uint32_t)V.size());
    }
    lv.meshDirty = false;
}

}  // namespace

void lodShutdown() {
    if (!g_thread) return;
    g_quit = true;
    SetEvent(g_wake);
    WaitForSingleObject(g_thread, 5000);
    CloseHandle(g_thread);
    g_thread = nullptr;
    for (auto& lv : L) { lv.release(); lv = Level{}; }
}

// Keeps the rings centred on the player and their holes matching the full-detail area (chunks pcx +- r).
void lodUpdate(int pcx, int pcz, int r) {
    if (!g_thread) {
        InitializeCriticalSection(&g_cs);
        g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        C_GRASS = texColour(TX_GRASS_TOP); C_FOREST = mixc(texColour(TX_LEAVES), texColour(TX_NEEDLES), 0.4f);
        C_SAND = texColour(TX_SAND); C_STONE = texColour(TX_STONE); C_SNOW = texColour(TX_SNOW);
        C_WATER = 0x8a5a2c;  // a deep blue (0xBBGGRR)
        C_GRAVEL = texColour(TX_GRAVEL);
        g_thread = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
    }
    if (W.gen.seed != g_lodSeed) {  // a new world: start over
        g_lodSeed = W.gen.seed;
        for (auto& lv : L) { lv.release(); lv = Level{}; }
        EnterCriticalSection(&g_cs);
        for (int k = 0; k < NLEV; k++) { g_job[k].pending = false; g_doneReady[k] = false; }
        LeaveCriticalSection(&g_cs);
    }
    float px = PL.pos.x, pz = PL.pos.z;
    if (pcx != g_pcx || pcz != g_pcz || r != g_r) { g_pcx = pcx; g_pcz = pcz; g_r = r; L[0].meshDirty = true; }
    bool posted = false;
    EnterCriticalSection(&g_cs);
    for (int k = 0; k < NLEV; k++) {
        Level& lv = L[k];
        if (g_doneReady[k]) {
            g_doneReady[k] = false;
            if (g_done[k].seed == g_lodSeed) { lv.cur = std::move(g_done[k]); lv.meshDirty = true; }
        }
        int s2 = 32 << k;  // centres snap to twice the spacing
        int cx = (int)std::floor(px / s2 + 0.5f) * s2, cz = (int)std::floor(pz / s2 + 0.5f) * s2;
        if (cx != lv.wantX || cz != lv.wantZ) {
            lv.wantX = cx; lv.wantZ = cz;
            g_job[k] = Job{k, cx, cz, W.gen, true};
            posted = true;
        }
    }
    LeaveCriticalSection(&g_cs);
    if (posted) SetEvent(g_wake);
    // holes: level 0 around the full-detail chunks, others around the level inside
    for (int k = 0; k < NLEV; k++) {
        Level& lv = L[k];
        if (lv.cur.k < 0) continue;
        int hx0, hz0, hx1, hz1;
        if (k == 0) { hx0 = (pcx - r) * CS; hz0 = (pcz - r) * CS; hx1 = (pcx + r + 1) * CS; hz1 = (pcz + r + 1) * CS; }
        else if (L[k - 1].cur.k >= 0) {
            int sp = 16 << (k - 1), h = G / 2 * sp;
            hx0 = L[k - 1].cur.cx - h; hz0 = L[k - 1].cur.cz - h; hx1 = L[k - 1].cur.cx + h; hz1 = L[k - 1].cur.cz + h;
        } else { hx0 = hz0 = hx1 = hz1 = 0; }
        if (hx0 != lv.holeX0 || hz0 != lv.holeZ0 || hx1 != lv.holeX1 || hz1 != lv.holeZ1) {
            lv.holeX0 = hx0; lv.holeZ0 = hz0; lv.holeX1 = hx1; lv.holeZ1 = hz1;
            lv.meshDirty = true;
        }
        if (lv.meshDirty) buildMesh(k);
    }
}

// Tiles of the rings in view.
void lodSlots(std::vector<TDraw>& out, const m4& vpFar) {
    Frustum F;
    F.fromVP(vpFar);
    for (int k = 0; k < NLEV; k++) {
        const Level& lv = L[k];
        if (lv.cur.k < 0) continue;
        int s = 16 << k, x0 = lv.cur.cx - (G / 2) * s, z0 = lv.cur.cz - (G / 2) * s;
        for (int t = 0; t < TT * TT; t++) {
            if (lv.mesh[t] < 0) continue;
            float bx = (float)(x0 + (t % TT) * TC * s), bz = (float)(z0 + (t / TT) * TC * s), w = (float)(TC * s);
            v3 mn{bx, (float)lv.tminY[t], bz}, mx{bx + w, (float)lv.tmaxY[t] + 1, bz + w};
            bool in = true;
            for (auto& q : F.p) {
                float px = q.x >= 0 ? mx.x : mn.x, py = q.y >= 0 ? mx.y : mn.y, pz = q.z >= 0 ? mx.z : mn.z;
                if (q.x * px + q.y * py + q.z * pz + q.w < 0) { in = false; break; }
            }
            if (in) out.push_back({lv.mesh[t], 0, ~0u});
        }
    }
}

float lodReach() { return (float)(G / 2 * (16 << (NLEV - 1))); }

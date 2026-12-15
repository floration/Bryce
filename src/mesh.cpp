// Chunk meshes and everything drawn in the world that isn't terrain (stations, items on the ground, water,
// the held item). Meshes are lean: hidden faces are culled and equal neighbouring faces merged (greedy meshing),
// so a flat field is a handful of quads. Light comes from lightmap.cpp (classic sky and block levels).
#include "bryce.h"
#include "lightmap.h"
#include <algorithm>
#include <chrono>
#include <array>
#include <climits>
#include <cstring>
#include <cmath>

// Per-chunk data kept for drawing: water surfaces and the model blocks (stations) in it, and the light of each
// meshed section. A chunk is one mesh, built from only the sections that can show anything (the surface band,
// plus wherever something was dug or built); each section is lit on its own with sunlight seeded from the
// column's sky top, so a 4096-block-tall world costs no more than the few sections near the ground.
struct WaterRect { float x0, z0, x1, z1, y; int light; int side; BlockId liq; float h = 0.88f; };  // h: a side's height (a flowing sheet is lower)  // side: -1 top, else 0..3 (+x -x +z -z)
struct ChunkDraw {
    std::vector<WaterRect> water;
    std::vector<int> models;  // packed local x, z, world y (see drawModels)
    std::unordered_map<int, std::vector<uint8_t>> light;  // section -> (sky << 4 | block) per padded cell
    int minY = 0, maxY = 0;
    Chunk* c = nullptr;  // its chunk (entries are dropped before their chunk is)
    // Where each meshed section's faces sit in the chunk's meshes: solid quads by face direction
    // (at[d]..at[d + 1]), its built pieces seen from any side (at[6]..parts1), then its cut-out sprites
    // (cut0..cut1). Drawing picks per section and direction.
    struct Sec { int s; uint32_t at[7]; uint32_t parts1, cut0, cut1; };
    std::vector<Sec> secs;
    // Which parts of each section's faces connect through open (see-through) space. Each face is cut into
    // 4 zones (sides: 8-block bands of height; top and bottom: quarters), so a cave and the open ground
    // above it in the same section don't count as connected. zc[a] has bit b set when zone a reaches zone b.
    // The cave culling walk only passes through a section between connected zones.
    // zi[s]: index into zones, or ZONES_NONE (solid) / ZONES_ALL (open throughout).
    int16_t zi[NSEC];
    std::vector<std::array<uint32_t, 24>> zones;
    int sKey = -1;  // the season it was meshed in (seasonKey)
};
static const int16_t ZONES_NONE = -1, ZONES_ALL = -2;
static const uint32_t ZALL = (1u << 24) - 1;
// The zone (0..23) of a cell of a section that lies on face f.
static inline int zoneOf(int f, int x, int y, int z) {
    return f * 4 + (f == 2 || f == 3 ? (x >> 3) + 2 * (z >> 3) : y >> 3);
}
static inline uint32_t cellZones(int x, int y, int z) {
    uint32_t m = 0;
    if (x == CS - 1) m |= 1u << zoneOf(0, x, y, z);
    if (x == 0) m |= 1u << zoneOf(1, x, y, z);
    if (y == SH - 1) m |= 1u << zoneOf(2, x, y, z);
    if (y == 0) m |= 1u << zoneOf(3, x, y, z);
    if (z == CS - 1) m |= 1u << zoneOf(4, x, y, z);
    if (z == 0) m |= 1u << zoneOf(5, x, y, z);
    return m;
}
static std::unordered_map<int64_t, ChunkDraw> g_draw;

static const int PW = CS + 2, PH = SH + 2;  // padded grid: one cell all round
static inline int pidx(int x, int y, int z) { return (y * PW + z) * PW + x; }

static std::vector<BlockId> T;
static std::vector<uint8_t> OPQ, EMIT, SKY, BLK;
static std::vector<TVertex> VS, VC, VO, VK;  // solid faces, cut-out sprites, ore faces (ore view), cave faces (caves view)
static std::vector<TVertex>* V = &VS;
static int g_faceDir = -1;  // the face direction of the quads being emitted (greedy meshing), -1 unknown

// One quad, packed 20 bytes a vertex (see TVertex). sky / blk: light 0..1; shade: face brightness.
// uv: a = (u0, v1), b = (u0, v0), c = (u1, v0), d = (u1, v1) in tiles (1/16 steps): b-c is the top edge of the texture.
static void quadUV(v3 a, v3 b, v3 c, v3 d, float sky, float blk, float shade, int tile, float u0, float v0, float u1, float v1) {
    v3 p[4] = {a, b, c, d};
    auto q16 = [](float t) { return (uint32_t)std::max(0, (int)std::lround(t * 16)); };
    uint32_t us[4] = {q16(u0), q16(u0), q16(u1), q16(u1)}, vs[4] = {q16(v1), q16(v0), q16(v0), q16(v1)};
    // face direction code (see terrain.vert): from the greedy mesher when it's set, else guessed from the shade
    uint32_t si = g_faceDir >= 0 ? (uint32_t)g_faceDir : shade > 0.95f ? 2 : shade > 0.82f ? 6 : shade > 0.7f ? 4 : shade > 0.55f ? 0 : 3;
    uint32_t L = (uint32_t)(sky * 15 + 0.5f) << 19 | (uint32_t)(blk * 15 + 0.5f) << 23 | si << 27;
    for (int i = 0; i < 4; i++) V->push_back({p[i].x, p[i].y, p[i].z, (us[i] & 511) | (vs[i] & 1023) << 9 | L, (uint32_t)tile});
}
static void quad(v3 a, v3 b, v3 c, v3 d, float sky, float blk, float shade, int tile, float uw, float vh) {
    quadUV(a, b, c, d, sky, blk, shade, tile, 0, 0, uw, vh);
}

// Smooth lighting and ambient occlusion, per vertex, in the tile word of the last quad emitted (see terrain.vert):
// bits 0..11 tile, 12 smooth flag, 13..14 occlusion 0 (dark corner) .. 3 (open), 15..20 sky and 21..26 block light
// in quarter levels (0..60). ex[i]: occlusion | sky4 << 2 | block4 << 8 for vertex i (cornerLight's packing).
static inline uint32_t vxBits(uint32_t e) { return 4096u | (e & 3u) << 13 | ((e >> 2) & 63u) << 15 | ((e >> 8) & 63u) << 21; }
static void vxPatch(const uint32_t ex[4]) {
    size_t e = V->size();
    TVertex* q = &(*V)[e - 4];
    for (int i = 0; i < 4; i++) q[i].t = (q[i].t & 4095u) | vxBits(ex[i]);
    // The quad is two triangles split on its 0-2 diagonal; split on 1-3 instead when that pair is brighter, so a
    // single dark corner shades smoothly instead of streaking along the split.
    auto br = [&](int i) { return (int)(ex[i] & 3u) * 64 + (int)std::max((ex[i] >> 2) & 63u, (ex[i] >> 8) & 63u); };
    if (br(1) + br(3) > br(0) + br(2)) { TVertex a = q[0]; q[0] = q[1]; q[1] = q[2]; q[2] = q[3]; q[3] = a; }
}
// The four corners of a face whose open side is the grid cell g (padded grid coordinates), in the face's plane
// axes du, dv. Corner (cu, cv) packs into 14 bits at (cu * 2 + cv) * 14: occlusion (2 bits: 3 minus the solid
// blocks among the two sides and the diagonal, 0 when both sides are solid), then the sky and block light
// averaged over the open cells of the four around the corner, in quarter levels (6 bits each).
static uint64_t cornerLight(const int g[3], int du, int dv) {
    int i0 = pidx(g[0], g[1], g[2]);
    int s0 = SKY[i0], b0 = std::min<int>(BLK[i0], 15);
    uint64_t out = 0;
    for (int cu = 0; cu < 2; cu++)
        for (int cv = 0; cv < 2; cv++) {
            int a[3] = {g[0], g[1], g[2]}, b[3] = {g[0], g[1], g[2]};
            a[du] += cu ? 1 : -1;
            b[dv] += cv ? 1 : -1;
            int c[3] = {a[0], a[1], a[2]};
            c[dv] = b[dv];
            int ia = pidx(a[0], a[1], a[2]), ib = pidx(b[0], b[1], b[2]), ic = pidx(c[0], c[1], c[2]);
            bool oa = OPQ[ia], ob = OPQ[ib], oc = (oa && ob) || OPQ[ic];
            int ao = (oa && ob) ? 0 : 3 - (int)oa - (int)ob - (int)oc;
            int s = s0, bl = b0, n = 1;
            if (!oa) { s += SKY[ia]; bl += std::min<int>(BLK[ia], 15); n++; }
            if (!ob) { s += SKY[ib]; bl += std::min<int>(BLK[ib], 15); n++; }
            if (!oc) { s += SKY[ic]; bl += std::min<int>(BLK[ic], 15); n++; }
            uint64_t e = (uint64_t)ao | (uint64_t)((s * 4 + n / 2) / n) << 2 | (uint64_t)((bl * 4 + n / 2) / n) << 8;
            out |= e << ((cu * 2 + cv) * 14);
        }
    return out;
}
static inline uint32_t cornerOf(uint64_t k, int cu, int cv) { return (uint32_t)(k >> ((cu * 2 + cv) * 14)) & 16383u; }

static inline int faceTile(BlockId b, int dir) {
    const BlockDef& d = BLOCKS[b];
    return dir == 2 ? d.top : dir == 3 ? d.bottom : d.side;
}
static inline bool drawFace(BlockId a, BlockId n) {
    if (opaqueBlock(n)) return false;
    if (isLeaves(a) && n == a) return false;
    return true;
}

// Greedy meshing of cube faces. dir: 0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z.
// The grid holds one section (grid y 1..SH) and its padding; oy is the world y of grid y 0.
static void greedy(int ox, int oy, int oz, uint32_t at[7]) {
    V = &VS;
    const int y0 = 1, y1 = SH;
    static const float SHADE[6] = {0.6f, 0.6f, 1.0f, 0.5f, 0.8f, 0.8f};
    static std::vector<uint32_t> mask;
    static std::vector<uint64_t> mask2;  // per face cell: its corners' light and occlusion (cornerLight)
    for (int dir = 0; dir < 6; dir++) {
        at[dir] = (uint32_t)(VS.size() / 4);
        int axis = dir / 2, sgn = (dir & 1) ? -1 : 1;
        // slice axis d, in-plane axes u, v
        int du = axis == 0 ? 2 : 0, dv = axis == 1 ? 2 : 1;
        int dims[3] = {CS, y1 - y0 + 1, CS};
        int lo[3] = {0, y0, 0};
        int nu = dims[du], nv = dims[dv];
        mask.assign((size_t)nu * nv, 0);
        mask2.assign((size_t)nu * nv, 0);
        for (int s = 0; s < dims[axis]; s++) {
            int sl = lo[axis] + s;
            // build the mask: key = tile+1 | sky << 12 | block << 16 (0: no face)
            for (int v = 0; v < nv; v++)
                for (int u = 0; u < nu; u++) {
                    int c[3];
                    c[axis] = sl; c[du] = lo[du] + u; c[dv] = lo[dv] + v;
                    int x = c[0], y = c[1], z = c[2];
                    BlockId b = T[pidx(x + 1, y, z + 1)];
                    uint32_t key = 0;
                    if (BLOCKS[b].shape == SH_CUBE) {
                        int n[3] = {x, y, z};
                        n[axis] += sgn;
                        int ni = pidx(n[0] + 1, n[1], n[2] + 1);
                        if (drawFace(b, T[ni])) {
                            int tile = faceTile(b, dir);
                            // Connected grass: a grass side above more grass one step down (a slope) is
                            // grassed all over, so slopes read as continuous turf.
                            if ((b == B_GRASS || b == B_DRY_GRASS) && axis != 1 && T[pidx(n[0] + 1, n[1] - 1, n[2] + 1)] == b) tile = BLOCKS[b].top;
                            key = (uint32_t)(tile + 1) | ((uint32_t)SKY[ni] << 12) | ((uint32_t)BLK[ni] << 16);
                            int g[3] = {n[0] + 1, n[1], n[2] + 1};
                            mask2[v * nu + u] = cornerLight(g, du, dv);
                        }
                    }
                    mask[v * nu + u] = key;
                }
            // merge rectangles
            for (int v = 0; v < nv; v++)
                for (int u = 0; u < nu;) {
                    uint32_t k = mask[v * nu + u];
                    if (!k) { u++; continue; }
                    uint64_t k2 = mask2[v * nu + u];  // (only faces with the same corners merge, so the shading stays exact)
                    int w = 1;
                    while (u + w < nu && mask[v * nu + u + w] == k && mask2[v * nu + u + w] == k2) w++;
                    int h = 1;
                    bool ok = true;
                    while (v + h < nv && ok) {
                        for (int q = 0; q < w; q++) if (mask[(v + h) * nu + u + q] != k || mask2[(v + h) * nu + u + q] != k2) { ok = false; break; }
                        if (ok) h++;
                    }
                    for (int dv2 = 0; dv2 < h; dv2++)
                        for (int q = 0; q < w; q++) mask[(v + dv2) * nu + u + q] = 0;
                    // corners in world space
                    float base[3];
                    base[axis] = (float)(sl + (sgn > 0 ? 1 : 0));
                    base[du] = (float)(lo[du] + u);
                    base[dv] = (float)(lo[dv] + v);
                    base[0] += ox; base[1] += oy; base[2] += oz;
                    auto P = [&](float uu, float vv) {
                        float p[3] = {base[0], base[1], base[2]};
                        p[du] += uu; p[dv] += vv;
                        return v3{p[0], p[1], p[2]};
                    };
                    int tile = (int)(k & 4095) - 1;
                    float sky = ((k >> 12) & 15) / 15.0f, blk = ((k >> 16) & 15) / 15.0f;
                    g_faceDir = dir;
                    float fw = (float)w, fh = (float)h;
                    uint32_t c00 = cornerOf(k2, 0, 0), c01 = cornerOf(k2, 0, 1), c10 = cornerOf(k2, 1, 0), c11 = cornerOf(k2, 1, 1);
                    if (axis == 1) {  // top / bottom: u = x, v = z
                        // wound counter-clockwise seen from outside, like the sides: the terrain pipeline culls back faces
                        if (sgn > 0) { quad(P(0, 0), P(0, fh), P(fw, fh), P(fw, 0), sky, blk, SHADE[dir], tile, fw, fh); uint32_t ex[4] = {c00, c01, c11, c10}; vxPatch(ex); }
                        else { quad(P(0, fh), P(0, 0), P(fw, 0), P(fw, fh), sky, blk, SHADE[dir], tile, fw, fh); uint32_t ex[4] = {c01, c00, c10, c11}; vxPatch(ex); }
                    } else {  // sides: v runs up (y); the texture's top row at the top
                        // a = bottom-left, b = top-left, c = top-right, d = bottom-right as seen from outside
                        bool flip = (axis == 0) ? (sgn < 0) : (sgn > 0);
                        if (!flip) { quad(P(0, 0), P(0, fh), P(fw, fh), P(fw, 0), sky, blk, SHADE[dir], tile, fw, fh); uint32_t ex[4] = {c00, c01, c11, c10}; vxPatch(ex); }
                        else { quad(P(fw, 0), P(fw, fh), P(0, fh), P(0, 0), sky, blk, SHADE[dir], tile, fw, fh); uint32_t ex[4] = {c10, c11, c01, c00}; vxPatch(ex); }
                    }
                    u += w;
                }
        }
    }
    at[6] = (uint32_t)(VS.size() / 4);
    g_faceDir = -1;
}

// Which face zones of the section in grid T connect through cells that aren't opaque (flood fill).
static void sectionZones(std::array<uint32_t, 24>& zc) {
    static std::vector<uint8_t> seen;
    static std::vector<int> stack;
    seen.assign((size_t)CS * SH * CS, 0);
    zc.fill(0);
    for (int start = 0; start < CS * SH * CS; start++) {
        if (seen[start]) continue;
        int sx = start % CS, sz = (start / CS) % CS, sy = start / (CS * CS);
        seen[start] = 1;
        if (OPQ[pidx(sx + 1, sy + 1, sz + 1)]) continue;
        uint32_t m = 0;
        stack.clear();
        stack.push_back(start);
        while (!stack.empty()) {
            int i = stack.back(); stack.pop_back();
            int x = i % CS, z = (i / CS) % CS, y = i / (CS * CS);
            m |= cellZones(x, y, z);
            const int N[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
            for (auto& n : N) {
                int nx = x + n[0], ny = y + n[1], nz = z + n[2];
                if (nx < 0 || nx >= CS || ny < 0 || ny >= SH || nz < 0 || nz >= CS) continue;
                int j = (ny * CS + nz) * CS + nx;
                if (seen[j]) continue;
                seen[j] = 1;
                if (!OPQ[pidx(nx + 1, ny + 1, nz + 1)]) stack.push_back(j);
            }
        }
        for (int a = 0; a < 24; a++) if (m >> a & 1) zc[a] |= m;
    }
}

// Whether a section can show nothing: one block throughout, and every neighbouring section hides it.
static bool sectionHidden(Chunk& c, int s, Chunk* side[4]) {
    Section* me = W.section(c, s);
    if (!me->isUniform()) return false;
    BlockId u = me->uniform;
    if (u == B_AIR) return true;
    auto hides = [&](Section* n) { return n->isUniform() && (opaqueBlock(n->uniform) || n->uniform == u); };
    if (s > 0 && !hides(W.section(c, s - 1))) return false;
    if (s < NSEC - 1 && !hides(W.section(c, s + 1))) return false;
    for (int k = 0; k < 4; k++) if (!hides(W.section(*side[k], s))) return false;
    return true;
}

// The six faces of the block at grid (x, y, z), each where the neighbour isn't the same kind (for the caves
// view, the same kind is the same block and also below the sea), at full light.
static void cubeFaces(int x, int y, int z, int ox, int oy, int oz, BlockId b, int tile) {
    auto same = [&](int gx, int gy, int gz) {
        if (T[pidx(gx, gy, gz)] != b) return false;
        return isOre(b) || oy + gy < SEA;
    };
    float X = (float)(ox + x), Y = (float)(oy + y), Z = (float)(oz + z);
    if (!same(x + 2, y, z + 1)) quad({X + 1, Y, Z}, {X + 1, Y + 1, Z}, {X + 1, Y + 1, Z + 1}, {X + 1, Y, Z + 1}, 1, 0, 0.6f, tile, 1, 1);
    if (!same(x, y, z + 1)) quad({X, Y, Z + 1}, {X, Y + 1, Z + 1}, {X, Y + 1, Z}, {X, Y, Z}, 1, 0, 0.6f, tile, 1, 1);
    if (!same(x + 1, y + 1, z + 1)) quad({X, Y + 1, Z}, {X, Y + 1, Z + 1}, {X + 1, Y + 1, Z + 1}, {X + 1, Y + 1, Z}, 1, 0, 1.0f, tile, 1, 1);
    if (!same(x + 1, y - 1, z + 1)) quad({X, Y, Z + 1}, {X, Y, Z}, {X + 1, Y, Z}, {X + 1, Y, Z + 1}, 1, 0, 0.5f, tile, 1, 1);
    if (!same(x + 1, y, z + 2)) quad({X + 1, Y, Z + 1}, {X + 1, Y + 1, Z + 1}, {X, Y + 1, Z + 1}, {X, Y, Z + 1}, 1, 0, 0.8f, tile, 1, 1);
    if (!same(x + 1, y, z)) quad({X, Y, Z}, {X, Y + 1, Z}, {X + 1, Y + 1, Z}, {X + 1, Y, Z}, 1, 0, 0.8f, tile, 1, 1);
}

static bool g_keepLight = true;
static bool g_deep = false;  // mesh the caves under this chunk too
constexpr int DEEP_RING = 12, DEEP_SECS = 3, DEEP_NONE = -1000;
// ---------------- seasons, drawn only (the stored blocks never change) ----------------
// Each chunk is meshed in the season at its middle: deciduous leaves turn, fall and bud again (Gen::seasonalLeaf);
// in a snowy winter the grass is drawn as snow and the small plants on it are buried; still water is drawn frozen.
float g_yearT = 0.3f;  // the year (app.cpp sets it from the world time)
static int g_meshLeaf = Gen::LEAF_GREEN;
static bool g_meshSnow = false, g_meshFrozen = false;
static int seasonKey(const Chunk& c, int* leaf = nullptr, bool* snow = nullptr, bool* frozen = nullptr) {
    float h = 0.5f * (c.minGround + c.maxTop);
    Gen::Season se = W.gen.seasonAt(c.cx * CS + 8.0f, c.cz * CS + 8.0f, h, g_yearT);
    if (leaf) *leaf = se.leaf;
    if (snow) *snow = se.snow;
    if (frozen) *frozen = se.frozen;
    return se.leaf | (se.snow ? 4 : 0) | (se.frozen ? 8 : 0);
}
// The season the chunk at a world column is drawn in (snow lying, still water frozen), for the game's rules: the
// ice you see is ice you can walk on, the snow you see slows you (play.cpp, winter.cpp). Cached per chunk.
bool chunkSeason(int wx, int wz, bool* snow, bool* frozen) {
    int cx = (int)std::floor(wx / (double)CS), cz = (int)std::floor(wz / (double)CS);
    Chunk* c = W.chunk(cx, cz, false);
    if (!c) { if (snow) *snow = false; if (frozen) *frozen = false; return false; }
    struct E { float yt; uint8_t f; };
    static std::unordered_map<int64_t, E> cache;
    int64_t key = (int64_t)cx * 4000003 + cz;
    auto it = cache.find(key);
    if (it == cache.end() || std::fabs(std::remainder(g_yearT - it->second.yt, 1.0f)) > 1.0f / 256) {
        if (cache.size() > 20000) cache.clear();
        int k = seasonKey(*c);
        it = cache.insert_or_assign(key, E{g_yearT, (uint8_t)k}).first;
    }
    if (snow) *snow = it->second.f & 4;
    if (frozen) *frozen = it->second.f & 8;
    return true;
}
bool snowyGroundBlock(BlockId b);
static inline bool snowyGround(BlockId b) {
    return b == B_GRASS || b == B_LUSH_GRASS || b == B_SANDY_GRASS || b == B_DRY_GRASS || b == B_DIRT || b == B_PEAT || b == B_MUD;
}
bool snowyGroundBlock(BlockId b) { return snowyGround(b); }
static void applySeason(int ox, int oy, int oz) {  // T: the padded grid; ox, oy, oz: its first cell in the world
    if (g_meshLeaf == Gen::LEAF_GREEN && !g_meshSnow && !g_meshFrozen) return;
    for (int gy = PH - 1; gy >= 0; gy--)
        for (int z = 0; z < PW; z++)
            for (int x = 0; x < PW; x++) {
                BlockId& b = T[pidx(x, gy, z)];
                if (isLeavesId(b) || b >= BLOCK_MAX) {
                    if (b < BLOCK_MAX) {
                        uint32_t h = (uint32_t)(ox + x) * 73856093u ^ (uint32_t)(oy + gy) * 19349663u ^ (uint32_t)(oz + z) * 83492791u;
                        b = Gen::seasonalLeaf(b, g_meshLeaf, h);
                        if (!b) b = B_AIR;
                    }
                    continue;
                }
                if (gy + 1 >= PH) continue;
                BlockId up = T[pidx(x, gy + 1, z)];
                bool open = !solidBlock(up) && !isLiquid(up);
                if (g_meshSnow && snowyGround(b) && open) {
                    b = B_SNOW;
                    if (up != B_AIR) T[pidx(x, gy + 1, z)] = B_AIR;  // (small plants under the snow)
                } else if (g_meshFrozen && isWaterLike(b) && b != B_HOT_WATER && up == B_AIR) b = B_ICE;
            }
}

// A built piece (slab, stairs, wall, door ...: build.h) at grid (gx, gy, gz), drawn box by box. A face on the
// cell's edge is left out against an opaque neighbour and lit by that neighbour's light, like a block face.
static void partFaces(int gx, int gy, int gz, float X, float Y, float Z, BlockId b) {
    PBox bx[8];
    int n = partBoxes(b, [&](int dx, int dz) { return T[pidx(gx + dx, gy, gz + dz)]; }, false, bx);
    static const int N[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    static const float SHADE[6] = {0.6f, 0.6f, 1.0f, 0.5f, 0.8f, 0.8f};
    int self = pidx(gx, gy, gz);
    // Glass is drawn with the cut-out faces (see-through where its tile is clear), from both sides.
    bool glassy = isGlassy(b);
    std::vector<TVertex>* keepV = V;
    if (glassy) V = &VC;
    for (int i = 0; i < n; i++) {
        const PBox& q = bx[i];
        float x0 = X + q.x0, x1 = X + q.x1, y0 = Y + q.y0, y1 = Y + q.y1, z0 = Z + q.z0, z1 = Z + q.z1;
        for (int f = 0; f < 6; f++) {
            bool edge = (f == 0 && q.x1 >= 1) || (f == 1 && q.x0 <= 0) || (f == 2 && q.y1 >= 1) || (f == 3 && q.y0 <= 0) || (f == 4 && q.z1 >= 1) || (f == 5 && q.z0 <= 0);
            int li = self;
            if (edge) {
                int ni = pidx(gx + N[f][0], gy + N[f][1], gz + N[f][2]);
                if (OPQ[ni]) continue;
                if (glassy && T[ni] == b) continue;  // (glass against glass: one clear sheet)
                li = ni;
            }
            float sky = SKY[li] / 15.0f, blk = std::max(BLK[li], BLK[self]) / 15.0f;
            int tile = f == 2 ? q.tileTop : q.tileSide;
            float sv0 = 1 - q.y1, sv1 = 1 - q.y0;  // (sides: the texture's top row at the top)
            g_faceDir = f;
            switch (f) {
            case 0: quadUV({x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x1, y0, z1}, sky, blk, SHADE[f], tile, q.z0, sv0, q.z1, sv1); break;
            case 1: quadUV({x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {x0, y0, z0}, sky, blk, SHADE[f], tile, 1 - q.z1, sv0, 1 - q.z0, sv1); break;
            case 2: quadUV({x0, y1, z0}, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, sky, blk, SHADE[f], tile, q.x0, 1 - q.z1, q.x1, 1 - q.z0); break;
            case 3: quadUV({x0, y0, z1}, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, sky, blk, SHADE[f], tile, q.x0, q.z0, q.x1, q.z1); break;
            case 4: quadUV({x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {x0, y0, z1}, sky, blk, SHADE[f], tile, 1 - q.x1, sv0, 1 - q.x0, sv1); break;
            case 5: quadUV({x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {x1, y0, z0}, sky, blk, SHADE[f], tile, q.x0, sv0, q.x1, sv1); break;
            }
            if (glassy) {  // the same quad turned round, so the far side shows through the near one
                size_t e = V->size();
                TVertex a = (*V)[e - 4], bq = (*V)[e - 3], c = (*V)[e - 2], d = (*V)[e - 1];
                V->push_back(d); V->push_back(c); V->push_back(bq); V->push_back(a);
            }
        }
    }
    V = keepV;
    g_faceDir = -1;
}

static void buildSection(Chunk& c, int s, Chunk* nb[3][3], ChunkDraw& d) {
    int ox = c.cx * CS, oz = c.cz * CS, oy = secY0(s) - 1;
    // blocks: this section and a one-block border from the neighbours (above, below and around)
    Section* src[3][3][3];
    for (int dy = -1; dy <= 1; dy++)
        for (int dz = 0; dz < 3; dz++)
            for (int dx = 0; dx < 3; dx++) {
                int q = s + dy;
                src[dy + 1][dz][dx] = (q >= 0 && q < NSEC) ? W.section(*nb[dz][dx], q) : nullptr;
            }
    T.resize((size_t)PW * PH * PW);
    for (int gy = 0; gy < PH; gy++) {
        int ly = gy - 1, syi = ly < 0 ? 0 : ly >= SH ? 2 : 1;
        int lyy = ly - (syi - 1) * SH;
        for (int z = -1; z <= CS; z++)
            for (int x = -1; x <= CS; x++) {
                int cxi = x < 0 ? 0 : x >= CS ? 2 : 1, czi = z < 0 ? 0 : z >= CS ? 2 : 1;
                Section* sc = src[syi][czi][cxi];
                T[pidx(x + 1, gy, z + 1)] = sc ? sc->get(x - (cxi - 1) * CS, lyy, z - (czi - 1) * CS) : (syi == 0 ? B_BEDROCK : B_AIR);
            }
    }
    applySeason(ox - 1, oy, oz - 1);
    size_t n = T.size();
    OPQ.resize(n); EMIT.assign(n, 0); SKY.resize(n); BLK.resize(n);
    for (size_t i = 0; i < n; i++) { OPQ[i] = opaqueBlock(T[i]) ? 1 : 0; EMIT[i] = (uint8_t)blockEmit(T[i]); }
    int top[PW * PW];
    for (int z = -1; z <= CS; z++)
        for (int x = -1; x <= CS; x++) {
            int cxi = x < 0 ? 0 : x >= CS ? 2 : 1, czi = z < 0 ? 0 : z >= CS ? 2 : 1;
            Chunk* ch = nb[czi][cxi];
            int st = ch->skyTop[(z - (czi - 1) * CS) * CS + (x - (cxi - 1) * CS)];
            top[(z + 1) * PW + (x + 1)] = std::max(-1, std::min(PH, st - oy));
        }
    computeLightSeeded(PW, PH, PW, OPQ.data(), EMIT.data(), top, SKY.data(), BLK.data());
    if (g_keepLight) {  // kept near the player only (objects read it); farther away lightAt falls back to the sky top
        std::vector<uint8_t>& L = d.light[s];
        L.resize(n);
        for (size_t i = 0; i < n; i++) L[i] = (uint8_t)((SKY[i] << 4) | std::min<uint8_t>(BLK[i], 15));
    }
    d.minY = std::min(d.minY, oy + 1);
    d.maxY = std::max(d.maxY, oy + SH);
    std::array<uint32_t, 24> zc;
    sectionZones(zc);
    bool all = true, none = true;
    for (uint32_t z : zc) { all = all && z == ZALL; none = none && !z; }
    if (all) d.zi[s] = ZONES_ALL;
    else if (none) d.zi[s] = ZONES_NONE;
    else { d.zi[s] = (int16_t)d.zones.size(); d.zones.push_back(zc); }
    ChunkDraw::Sec rec;
    rec.s = s;
    greedy(0, oy, 0, rec.at);  // (vertices local to the chunk in x and z: see TDraw)
    // The ore view: every ore face that isn't against the same ore. The caves view: underground space as
    // blocks, every face of open air (or water) below the sea that isn't against more of the same.
    bool below = oy + 1 < SEA;
    for (int y = 1; y <= SH; y++)
        for (int z = 0; z < CS; z++)
            for (int x = 0; x < CS; x++) {
                BlockId b = T[pidx(x + 1, y, z + 1)];
                if (isOre(b)) { V = &VO; cubeFaces(x, y, z, 0, oy, 0, b, TX_XRAY_COAL + (b - B_COAL_ORE)); }
                if (below && oy + y < SEA && (b == B_AIR || isWaterLike(b))) {
                    V = &VK;
                    cubeFaces(x, y, z, 0, oy, 0, b, isWaterLike(b) ? TX_XRAY_WATER : TX_XRAY_CAVE);
                }
            }
    V = &VS;
    rec.cut0 = (uint32_t)(VC.size() / 4);
    // ground cover, models and water
    for (int y = 1; y <= SH; y++)
        for (int z = 0; z < CS; z++)
            for (int x = 0; x < CS; x++) {
                int li = pidx(x + 1, y, z + 1);
                BlockId b = T[li];
                if (b == B_AIR || BLOCKS[b].shape == SH_NONE) continue;  // (air, and gas: nothing to draw)
                V = &VS;
                Shape sh = BLOCKS[b].shape;
                float sky = SKY[li] / 15.0f, blk = BLK[li] / 15.0f;
                float X = (float)x, Y = (float)(oy + y), Z = (float)z;  // mesh vertices: local to the chunk
                if (sh == SH_CROSS || sh == SH_FLAT) V = &VC;
                if (sh == SH_CROSS) {
                    int tile = BLOCKS[b].side;
                    float h = b == B_REEDS ? 1.4f : 0.9f, e = 0.15f;
                    // a little darker at the roots than the tips (as if shaded by the plants around), so a meadow has depth
                    uint32_t lit = (uint32_t)SKY[li] * 4 << 2 | (uint32_t)std::min<int>(BLK[li], 15) * 4 << 8;
                    uint32_t ex[4] = {lit | 1u, lit | 3u, lit | 3u, lit | 1u};
                    quad({X + e, Y, Z + e}, {X + e, Y + h, Z + e}, {X + 1 - e, Y + h, Z + 1 - e}, {X + 1 - e, Y, Z + 1 - e}, sky, blk, 0.85f, tile, 1, 1); vxPatch(ex);
                    quad({X + 1 - e, Y, Z + e}, {X + 1 - e, Y + h, Z + e}, {X + e, Y + h, Z + 1 - e}, {X + e, Y, Z + 1 - e}, sky, blk, 0.85f, tile, 1, 1); vxPatch(ex);
                    // and their backs (the pipeline culls back faces)
                    quad({X + 1 - e, Y, Z + 1 - e}, {X + 1 - e, Y + h, Z + 1 - e}, {X + e, Y + h, Z + e}, {X + e, Y, Z + e}, sky, blk, 0.85f, tile, 1, 1); vxPatch(ex);
                    quad({X + e, Y, Z + 1 - e}, {X + e, Y + h, Z + 1 - e}, {X + 1 - e, Y + h, Z + e}, {X + 1 - e, Y, Z + e}, sky, blk, 0.85f, tile, 1, 1); vxPatch(ex);
                } else if (sh == SH_FLAT) {
                    float yy = Y + 0.03f;
                    quad({X, yy, Z}, {X, yy, Z + 1}, {X + 1, yy, Z + 1}, {X + 1, yy, Z}, sky, blk, 1.0f, BLOCKS[b].top, 1, 1);  // faces up
                } else if (sh == SH_PART || sh == SH_PART_OPEN) {
                    partFaces(x + 1, y, z + 1, X, Y, Z, b);
                } else if (sh == SH_MODEL) {
                    d.models.push_back(x | (z << 4) | ((oy + y + YBIAS) << 8));
                } else if (sh == SH_LIQUID) {
                    float WX = (float)(ox + x), WZ = (float)(oz + z);  // water rects: world (whole blocks, exact)
                    BlockId up = T[pidx(x + 1, y + 1, z + 1)];
                    int fl = fluidLevel(ox + x, oy + y, oz + z);  // (flowing: 1..7 thinner as it spreads, 8 falling)
                    float top = fl >= 1 && fl <= 7 ? 0.88f * (8 - fl) / 8.0f : 0.88f;
                    if (fl == 8 && up == b) top = 1.0f;  // (a falling column's sides run on up unbroken)
                    if (up != b && !opaqueBlock(up)) {
                        int la = pidx(x + 1, y + 1, z + 1);
                        int light = (SKY[la] << 4) | BLK[la];
                        // merge along x with the previous rect when it continues it
                        if (!d.water.empty()) {
                            WaterRect& w = d.water.back();
                            if (w.side < 0 && w.liq == b && w.y == Y + top && w.z0 == WZ && w.x1 == WX && w.light == light) { w.x1 = WX + 1; continue; }
                        }
                        d.water.push_back({WX, WZ, WX + 1, WZ + 1, Y + top, light, -1, b});
                    }
                    // where the river steps down, the higher water shows its edge
                    static const int SD[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                    for (int k = 0; k < 4; k++) {
                        int ni = pidx(x + 1 + SD[k][0], y, z + 1 + SD[k][1]);
                        BlockId nbk = T[ni];
                        if (isLiquid(nbk) || opaqueBlock(nbk) || (!fl && !isLiquid(T[pidx(x + 1 + SD[k][0], y - 1, z + 1 + SD[k][1])]))) continue;
                        d.water.push_back({WX, WZ, WX + 1, WZ + 1, Y, (SKY[ni] << 4) | BLK[ni], k, b, top});
                    }
                }
            }
    V = &VS;  // (a section ending on a plant must not send the next section's faces to the cut-out mesh)
    rec.cut1 = (uint32_t)(VC.size() / 4);
    rec.parts1 = (uint32_t)(VS.size() / 4);
    if (rec.parts1 > rec.at[0] || rec.cut1 > rec.cut0) d.secs.push_back(rec);
}

// Candidate sections of a chunk (with its neighbours in nb): the generated surface band, anything changed from
// the generated world, and next to it; near the player (g_deep) the caves under it too.
static void chunkCands(Chunk& c, Chunk* side[4], bool cand[NSEC]) {
    // (down to the lowest neighbouring ground: a hillside shows faces down to the valley next to it)
    int lowG = c.minGround;
    for (int k = 0; k < 4; k++) lowG = std::min(lowG, side[k]->outside ? c.minGround - 64 : side[k]->minGround);  // (at the world's edge: a crust 64 deep shows)
    int lo = std::max(0, secOf(std::max(YMIN, lowG - 9))), hi = std::min(NSEC - 1, secOf(std::min(YMAX, c.maxTop + 1)));
    for (int s = lo; s <= hi; s++) cand[s] = true;
    // Away from the surface (mines, caves, anything dug or built) only sections within the view sphere count.
    extern int g_viewChunks;
    int py = (int)std::floor(PL.pos.y), reachY = g_viewChunks * CS;
    for (int s = 0; s < NSEC; s++) {
        if (std::abs(secY0(s) + SH / 2 - py) > reachY + SH / 2) continue;
        bool changed = (c.sec[s] && c.sec[s]->edited);
        for (int k = 0; k < 4 && !changed; k++) changed = side[k]->sec[s] && side[k]->sec[s]->edited;
        if (changed) for (int q = std::max(0, s - 1); q <= std::min(NSEC - 1, s + 1); q++) cand[q] = true;
    }
    // Near the player, the caves under the ground too (down to CAVE_DEPTH), within the view sphere.
    c.meshDeep = g_deep;
    c.deepSec = DEEP_NONE;
    if (g_deep) {
        int sd = std::max(0, secOf(std::max(YMIN, lowG - CAVE_DEPTH - 1)));
        for (int s = sd; s < lo; s++)
            if (std::abs(secY0(s) + SH / 2 - py) <= reachY + SH / 2) cand[s] = true;
        // deeper still (the deep caverns): the sections around the player when they are down there
        int ps = secOf(std::max(YMIN, std::min(YMAX, py)));
        c.deepSec = ps;  // (always recorded, so the staleness test below can't loop)
        if (ps - DEEP_SECS < sd) {
            for (int s = std::max(0, ps - DEEP_SECS); s <= std::min(sd - 1, ps + DEEP_SECS); s++) cand[s] = true;
        }
    }
}

// Whether everything meshing the chunk reads has been generated (its neighbours' columns, and the sections
// around every candidate section in all nine columns); what's missing is asked of the background generator.
static bool chunkReady(Chunk& c) {
    Chunk* nb[3][3];
    bool ok = true;
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dz) { nb[1][1] = &c; continue; }
            if (!streamColumn(c.cx + dx, c.cz + dz)) ok = false;
            nb[dz + 1][dx + 1] = W.chunk(c.cx + dx, c.cz + dz, false);
        }
    if (!ok) return false;
    Chunk* side[4] = {nb[1][2], nb[1][0], nb[2][1], nb[0][1]};
    bool cand[NSEC] = {}, need[NSEC] = {};
    chunkCands(c, side, cand);
    for (int s = 0; s < NSEC; s++)
        if (cand[s]) for (int q = std::max(0, s - 1); q <= std::min(NSEC - 1, s + 1); q++) need[q] = true;
    for (int dz = 0; dz < 3; dz++)
        for (int dx = 0; dx < 3; dx++) if (!streamSections(*nb[dz][dx], need)) ok = false;
    return ok;
}

static void buildChunk(Chunk& c) {
    Chunk* nb[3][3];
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) nb[dz + 1][dx + 1] = (dx || dz) ? W.chunk(c.cx + dx, c.cz + dz) : &c;
    Chunk* side[4] = {nb[1][2], nb[1][0], nb[2][1], nb[0][1]};
    bool cand[NSEC] = {};
    chunkCands(c, side, cand);
    ChunkDraw& d = g_draw[colKey(c.cx, c.cz)];
    d.c = &c;
    d.sKey = seasonKey(c, &g_meshLeaf, &g_meshSnow, &g_meshFrozen);
    d.secs.clear();
    d.zones.clear();
    d.light.clear();
    d.water.clear();
    d.models.clear();
    d.minY = YMAX + 1; d.maxY = YMIN;
    VS.clear(); VC.clear(); VO.clear(); VK.clear(); V = &VS;
    for (int s = 0; s < NSEC; s++) {
        // sections that aren't meshed: open air above the ground, solid below it, or one block throughout
        if (cand[s] && !sectionHidden(c, s, side)) { buildSection(c, s, nb, d); continue; }
        Section* sc = c.sec[s].get();
        if (sc && sc->isUniform()) d.zi[s] = opaqueBlock(sc->uniform) ? ZONES_NONE : ZONES_ALL;
        else d.zi[s] = secY0(s) > c.maxTop ? ZONES_ALL : ZONES_NONE;
    }
    if (d.minY > d.maxY) d.minY = d.maxY = 0;
    V = &VS;
    if (c.mesh >= 0) R.releaseTerrain(c.mesh);
    if (c.meshCut >= 0) R.releaseTerrain(c.meshCut);
    c.mesh = VS.empty() ? -1 : R.uploadTerrain(VS.data(), (uint32_t)VS.size());
    c.meshCut = VC.empty() ? -1 : R.uploadTerrain(VC.data(), (uint32_t)VC.size());
    if (c.meshOre >= 0) R.releaseTerrain(c.meshOre);
    c.meshOre = VO.empty() ? -1 : R.uploadTerrain(VO.data(), (uint32_t)VO.size());
    c.oreQuads = (uint32_t)(VO.size() / 4);
    if (c.meshCave >= 0) R.releaseTerrain(c.meshCave);
    c.meshCave = VK.empty() ? -1 : R.uploadTerrain(VK.data(), (uint32_t)VK.size());
    c.caveQuads = (uint32_t)(VK.size() / 4);
    c.meshDirty = false;
}

static int lastX = INT32_MIN, lastZ = INT32_MIN, lastR = -1;
static uint64_t lastEdits = ~0ull;
// Builds meshes nearest first (square rings, to match the distant terrain's hole) for up to budgetMs of
// work a frame. When nothing moved or changed since a pass that found everything built, it does nothing.
bool meshChunks(float budgetMs) {
    int pcx = fdiv((int)std::floor(PL.pos.x), CS), pcz = fdiv((int)std::floor(PL.pos.z), CS);
    {  // the season moved on (a 256th of the year, a few minutes of play): re-mesh the chunks it changed
        static float seasonYT = -1;
        if (seasonYT < 0 || std::fabs(std::remainder(g_yearT - seasonYT, 1.0f)) > 1.0f / 256) {
            seasonYT = g_yearT;
            for (auto& kv : g_draw)
                if (kv.second.c && kv.second.sKey >= 0 && seasonKey(*kv.second.c) != kv.second.sKey) { kv.second.c->meshDirty = true; lastX = INT32_MIN; }
        }
    }
    extern int g_viewChunks;
    int r = g_viewChunks;
    // moving a whole section up or down changes which dug sections are in the view sphere
    static int lastSecY = INT32_MIN;
    int psy = secOf(std::max(YMIN, std::min(YMAX, (int)std::floor(PL.pos.y))));
    if (psy != lastSecY) {
        if (lastSecY != INT32_MIN)
            for (auto& kv : W.chunks) if (kv.second->edited) kv.second->meshDirty = true;
        lastSecY = psy;
        lastX = INT32_MIN;
    }
    streamPump(pcx, pcz, r + 3);
    bool settled = pcx == lastX && pcz == lastZ && r == lastR && W.edits == lastEdits;
    if (!settled) {
        auto t0 = std::chrono::steady_clock::now();
        bool done = true;      // (within the time budget)
        bool complete = true;  // (nothing waiting on the generator)
        // two passes: what's changed first (the surface loads quickly), then the caves under the near chunks
        for (int pass = 0; pass < 2; pass++)
        for (int ring = 0; ring <= (pass ? std::min(r, DEEP_RING) : r) && done; ring++)
            for (int dz = -ring; dz <= ring && done; dz++)
                for (int dx = -ring; dx <= ring && done; dx++) {
                    if (std::max(std::abs(dx), std::abs(dz)) != ring) continue;
                    if (dx * dx + dz * dz > r * r) continue;  // round: the full-detail area is a sphere
                    if (!streamColumn(pcx + dx, pcz + dz)) { complete = false; continue; }
                    Chunk* c = W.chunk(pcx + dx, pcz + dz, false);
                    if (c->outside) continue;  // beyond the world's edge: nothing to mesh
                    bool deepStale = false;  // (down among the deep caverns, the sections meshed follow the player)
                    if (pass == 1 && ring <= DEEP_RING && c->meshDeep) {
                        bool down = psy - DEEP_SECS < secOf(std::max(YMIN, c->minGround - CAVE_DEPTH - 1));
                        deepStale = down && std::abs(psy - c->deepSec) > 1;
                    }
                    if (!c->meshDirty && !deepStale && (pass == 0 || ring > DEEP_RING || c->meshDeep)) continue;
                    g_keepLight = ring <= 6;
                    g_deep = ring <= DEEP_RING && (pass == 1 || c->meshDeep);  // (an edit keeps the caves)
                    if (!chunkReady(*c)) { complete = false; continue; }
                    buildChunk(*c);
                    if (std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count() > budgetMs) done = false;
                }
        if (done && complete) { lastX = pcx; lastZ = pcz; lastR = r; lastEdits = W.edits; }
        settled = done && complete;
    }
    // forget chunks well outside the view (edited ones stay in memory for saving)
    static int tick = 0;
    if (++tick % 60 == 0) {
        for (auto it = g_draw.begin(); it != g_draw.end();) {
            int cx = (int)(it->first >> 32), cz = (int)(int32_t)(it->first & 0xFFFFFFFF);
            if (std::abs(cx - pcx) > r + 3 || std::abs(cz - pcz) > r + 3) it = g_draw.erase(it);
            else ++it;
        }
        std::vector<int> freed;
        W.unloadFar(pcx, pcz, r + 3, freed);
        for (int id : freed) R.releaseTerrain(id);
    }
    return settled;
}

void freeAllMeshes() {
    lastX = INT32_MIN;
    for (auto& kv : W.chunks) {
        if (kv.second->mesh >= 0) { R.releaseTerrain(kv.second->mesh); kv.second->mesh = -1; kv.second->meshDirty = true; }
        if (kv.second->meshCut >= 0) { R.releaseTerrain(kv.second->meshCut); kv.second->meshCut = -1; kv.second->meshDirty = true; }
        if (kv.second->meshOre >= 0) { R.releaseTerrain(kv.second->meshOre); kv.second->meshOre = -1; kv.second->meshDirty = true; }
        if (kv.second->meshCave >= 0) { R.releaseTerrain(kv.second->meshCave); kv.second->meshCave = -1; kv.second->meshDirty = true; }
    }
    g_draw.clear();
}

// ---------------- what to draw ----------------
static bool boxInFrustum(const Frustum& F, v3 mn, v3 mx) {
    for (auto& q : F.p) {  // the box corner furthest along the plane normal must be inside
        float px = q.x >= 0 ? mx.x : mn.x, py = q.y >= 0 ? mx.y : mn.y, pz = q.z >= 0 ? mx.z : mn.z;
        if (q.x * px + q.y * py + q.z * pz + q.w < 0) return false;
    }
    return true;
}

// Cave culling. When the camera is shut in (underground, or under a roof), a walk outwards from the camera's
// section through open space finds the sections that could be seen; the rest are skipped. A walk only passes
// through a section between face zones its open space connects, never steps back towards the camera, and
// never leaves the view. Under the open sky everything in the view can be seen, so no walk is made.
static int g_bfsR = 0, g_bfsN = 0, g_bfsCx = 0, g_bfsCz = 0;
static std::vector<uint32_t> g_secVis;  // per (chunk, section) in the walk's area: zones entered (bits 0-23), seen (bit 31)
static bool g_cull = false;
static const uint32_t SEEN = 1u << 31;
static bool sectionSeen(int cx, int cz, int s) {
    if (!g_cull) return true;
    int dx = cx - g_bfsCx + g_bfsR, dz = cz - g_bfsCz + g_bfsR;
    if (dx < 0 || dz < 0 || dx >= g_bfsN || dz >= g_bfsN) return false;
    return (g_secVis[((size_t)dz * g_bfsN + dx) * NSEC + s] & SEEN) != 0;
}
// Face zones of the camera's own section reachable from the camera's cell through open space.
static uint32_t cameraZones(int ex, int ey, int ez) {
    Chunk* c = W.chunk(fdiv(ex, CS), fdiv(ez, CS));
    int s = secOf(ey);
    Section* sc = W.section(*c, s);
    int lx0 = ex - c->cx * CS, ly0 = ey - secY0(s), lz0 = ez - c->cz * CS;
    if (sc->isUniform() || opaqueBlock(sc->get(lx0, ly0, lz0))) return ZALL;
    static std::vector<uint8_t> seen;
    static std::vector<int> stack;
    seen.assign((size_t)CS * SH * CS, 0);
    stack.clear();
    int st = (ly0 * CS + lz0) * CS + lx0;
    stack.push_back(st); seen[st] = 1;
    uint32_t m = 0;
    while (!stack.empty()) {
        int i = stack.back(); stack.pop_back();
        int x = i % CS, z = (i / CS) % CS, y = i / (CS * CS);
        m |= cellZones(x, y, z);
        const int N[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (auto& n : N) {
            int nx = x + n[0], ny = y + n[1], nz = z + n[2];
            if (nx < 0 || nx >= CS || ny < 0 || ny >= SH || nz < 0 || nz >= CS) continue;
            int j = (ny * CS + nz) * CS + nx;
            if (seen[j]) continue;
            seen[j] = 1;
            if (!opaqueBlock(sc->get(nx, ny, nz))) stack.push_back(j);
        }
    }
    return m;
}
static int g_walkVisits = 0;
static bool g_walkOut = true;  // the walk reached the edge of the near world (or open sky above it)
bool distantVisible() { return !g_cull || g_walkOut; }
static void caveWalk(const Frustum& F) {
    extern int g_viewChunks;
    int ex = (int)std::floor(g_eye.x), ey = (int)std::floor(g_eye.y), ez = (int)std::floor(g_eye.z);
    g_cull = false;
    g_walkVisits = 0;
    g_walkOut = true;
    if (ey < YMIN || ey > YMAX || ey > W.skyTop(ex, ez)) return;  // under the open sky
    g_cull = true;
    g_walkOut = false;
    g_bfsR = g_viewChunks + 1; g_bfsN = 2 * g_bfsR + 1;
    g_bfsCx = fdiv(ex, CS); g_bfsCz = fdiv(ez, CS);
    g_secVis.assign((size_t)g_bfsN * g_bfsN * NSEC, 0);
    static std::vector<ChunkDraw*> cd;
    int topY = YMIN;  // nothing is drawn above this: a walk that climbs past it can never come back down
    cd.assign((size_t)g_bfsN * g_bfsN, nullptr);
    for (int dz = 0; dz < g_bfsN; dz++)
        for (int dx = 0; dx < g_bfsN; dx++) {
            auto it = g_draw.find(colKey(g_bfsCx + dx - g_bfsR, g_bfsCz + dz - g_bfsR));
            if (it != g_draw.end()) { cd[dz * g_bfsN + dx] = &it->second; topY = std::max(topY, it->second.maxY); }
        }
    int cs = secOf(ey);
    static std::vector<int> queue;  // (index << 5 | entry zone), entry 24: the camera's section
    queue.clear();
    int i0 = (g_bfsR * g_bfsN + g_bfsR) * NSEC + cs;
    g_secVis[i0] = SEEN;
    queue.push_back(i0 << 5 | 24);
    uint32_t camZones = cameraZones(ex, ey, ez);
    const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (size_t qi = 0; qi < queue.size(); qi++) {
        int idx = queue[qi] >> 5, entry = queue[qi] & 31;
        int s = idx % NSEC, col = idx / NSEC, dx = col % g_bfsN, dz = col / g_bfsN;
        uint32_t out;
        if (entry == 24) out = camZones;
        else {
            out = ZALL;
            if (ChunkDraw* d = cd[col]) {
                int z = d->zi[s];
                out = z == ZONES_ALL ? ZALL : z == ZONES_NONE ? 0 : d->zones[z][entry];
            }
        }
        for (int o = 0; o < 6; o++) {
            uint32_t zs = (out >> (o * 4)) & 15;  // the zones of face o it can leave by
            if (!zs) continue;
            int nx = dx + D[o][0], ns = s + D[o][1], nz = dz + D[o][2];
            // never back towards the camera
            if ((o == 0 && dx < g_bfsR) || (o == 1 && dx > g_bfsR) || (o == 2 && s < cs) || (o == 3 && s > cs) ||
                (o == 4 && dz < g_bfsR) || (o == 5 && dz > g_bfsR)) continue;
            if (nx < 0 || nz < 0 || nx >= g_bfsN || nz >= g_bfsN || ns < 0 || ns >= NSEC) continue;
            if (o == 2 && secY0(ns) > topY) { g_walkOut = true; continue; }
            {
                int rx = nx - g_bfsR, rz = nz - g_bfsR;
                if (rx * rx + rz * rz >= (g_viewChunks - 1) * (g_viewChunks - 1)) g_walkOut = true;
            }
            int ni = (nz * g_bfsN + nx) * NSEC + ns;
            uint32_t& v = g_secVis[ni];
            float x0 = (float)((g_bfsCx + nx - g_bfsR) * CS - g_orgX), z0 = (float)((g_bfsCz + nz - g_bfsR) * CS - g_orgZ), y0 = (float)secY0(ns);
            if (!(v & SEEN) && !boxInFrustum(F, {x0, y0, z0}, {x0 + CS, y0 + SH, z0 + CS})) continue;
            v |= SEEN;
            // entered by the matching zones of the opposite face
            for (int q = 0; q < 4; q++) {
                if (!(zs >> q & 1)) continue;
                int in = (o ^ 1) * 4 + q;
                if (v & (1u << in)) continue;
                v |= 1u << in;
                queue.push_back(ni << 5 | in);
            }
        }
    }
    g_walkVisits = (int)queue.size();
}

// Terrain in view, nearest chunk first (so the depth test rejects most hidden pixels before they are shaded):
// per chunk, only the sections in view (and, shut in, reachable by sight), and of those only the face
// directions turned towards the camera.
void collectChunkSlots(std::vector<TDraw>& out, std::vector<TDraw>& cut) {
    Frustum F;
    F.fromVP(g_VP);  // (relative to the render origin, like everything below)
    caveWalk(F);
    v3 eye = rel(g_eye);
    static std::vector<std::pair<float, ChunkDraw*>> vis;
    vis.clear();
    for (auto& kv : g_draw) {
        int cx = (int)(kv.first >> 32), cz = (int)(int32_t)(kv.first & 0xFFFFFFFF);
        Chunk* c = kv.second.c;
        if (!c || (c->mesh < 0 && c->meshCut < 0)) continue;
        v3 mn{(float)(cx * CS - g_orgX), (float)kv.second.minY, (float)(cz * CS - g_orgZ)}, mx{mn.x + CS, (float)kv.second.maxY + 2, mn.z + CS};
        if (!boxInFrustum(F, mn, mx)) continue;
        float dx = std::max(mn.x - eye.x, std::max(0.0f, eye.x - mx.x));
        float dy = std::max(mn.y - eye.y, std::max(0.0f, eye.y - mx.y));
        float dz = std::max(mn.z - eye.z, std::max(0.0f, eye.z - mx.z));
        vis.push_back({dx * dx + dy * dy + dz * dz, &kv.second});
    }
    std::sort(vis.begin(), vis.end(), [](const std::pair<float, ChunkDraw*>& a, const std::pair<float, ChunkDraw*>& b) { return a.first < b.first; });
    auto add = [](std::vector<TDraw>& o, int mesh, uint32_t a, uint32_t b, float x0, float z0) {
        if (b <= a || mesh < 0) return;
        if (!o.empty() && o.back().mesh == mesh && o.back().first + o.back().quads == a) { o.back().quads += b - a; return; }
        o.push_back({mesh, a, b - a, x0, 0, z0});
    };
    for (auto& v : vis) {
        ChunkDraw& d = *v.second;
        Chunk* c = d.c;
        float x0 = (float)(c->cx * CS - g_orgX), z0 = (float)(c->cz * CS - g_orgZ);
        bool plants = v.first < 96.0f * 96.0f;  // plants are left out beyond 96 blocks
        bool face[6] = {eye.x > x0, eye.x < x0 + CS, false, false, eye.z > z0, eye.z < z0 + CS};
        for (auto& sr : d.secs) {
            float y0 = (float)secY0(sr.s);
            if (!sectionSeen(c->cx, c->cz, sr.s)) continue;
            if (!boxInFrustum(F, {x0, y0, z0}, {x0 + CS, y0 + SH + 2, z0 + CS})) continue;
            face[2] = eye.y > y0; face[3] = eye.y < y0 + SH;
            for (int dir = 0; dir < 6; dir++)
                if (face[dir]) add(out, c->mesh, sr.at[dir], sr.at[dir + 1], x0, z0);
            add(out, c->mesh, sr.at[6], sr.parts1, x0, z0);
            if (plants) add(cut, c->meshCut, sr.cut0, sr.cut1, x0, z0);
        }
    }
}

// The ore view (only ore faces) or the caves view (only underground space), of every chunk in view.
void collectOreSlots(std::vector<TDraw>& out, bool caves) {
    Frustum F;
    F.fromVP(g_VP);
    for (auto& kv : g_draw) {
        Chunk* c = kv.second.c;
        int mesh = c ? (caves ? c->meshCave : c->meshOre) : -1;
        if (mesh < 0) continue;
        v3 mn{(float)(c->cx * CS - g_orgX), (float)kv.second.minY, (float)(c->cz * CS - g_orgZ)}, mx{mn.x + CS, (float)kv.second.maxY + 2, mn.z + CS};
        if (boxInFrustum(F, mn, mx)) out.push_back({mesh, 0, caves ? c->caveQuads : c->oreQuads, mn.x, 0, mn.z});
    }
}

// ---------------- objects ----------------
int lightAt(int x, int y, int z) {
    if (y > YMAX) return 15 << 4;
    if (y < YMIN) return 0;
    int cx = fdiv(x, CS), cz = fdiv(z, CS);
    auto it = g_draw.find(colKey(cx, cz));
    if (it != g_draw.end()) {
        int s = secOf(y);
        auto L = it->second.light.find(s);
        if (L != it->second.light.end()) return L->second[pidx(x - cx * CS + 1, y - secY0(s) + 1, z - cz * CS + 1)];
    }
    Chunk* c = W.chunk(cx, cz, false);
    if (!c) return 15 << 4;
    return y > c->skyTop[(z - cz * CS) * CS + (x - cx * CS)] ? 15 << 4 : 0;
}
static Instance inst(const m4& M, v3 col, float a, int light, float type, float topTile = 0, float glow = 0) {
    Instance i;
    memcpy(i.m, M.m, sizeof i.m);
    i.col[0] = col.x; i.col[1] = col.y; i.col[2] = col.z; i.col[3] = a;
    i.mat[0] = topTile; i.mat[1] = (float)light; i.mat[2] = glow; i.mat[3] = type;
    return i;
}
// A box from mn to mx (relative to the render origin), plain colour or a texture tile.
static void box(v3 mn, v3 mx, v3 col, int light, int tile = -1, float glow = 0) {
    v3 c = (mn + mx) * 0.5f, h = (mx - mn) * 0.5f;
    DL.opaque[MESH_CUBE].push_back(inst(translate(c) * scale(h), col, 1, light, tile >= 0 ? 100.0f + tile : 0, 0, glow));
}

// Model blocks, in a local frame facing 'f' (0: front towards -z ... ) within the unit cell.
static void stationModel(int x, int y, int z, BlockId b) {
    int light = lightAt(x, y, z);
    int64_t k = blockKey(x, y, z);
    auto fi = g_facing.find(k);
    int f = fi != g_facing.end() ? fi->second : 0;
    // rotate a local box (in 0..1 cell coordinates) around the cell centre
    auto B = [&](float x0, float y0, float z0, float x1, float y1, float z1, v3 col, int tile, float glow = 0) {
        for (int r = 0; r < f; r++) {  // 90 degrees: (x, z) -> (1 - z, x)
            float a0 = 1 - z1, a1 = 1 - z0, b0 = x0, b1 = x1;
            x0 = a0; x1 = a1; z0 = b0; z1 = b1;
        }
        v3 o = relBlock(x, y, z);
        box({o.x + x0, o.y + y0, o.z + z0}, {o.x + x1, o.y + y1, o.z + z1}, col, light, tile, glow);
    };
    v3 W1{1, 1, 1};
    switch (b) {
    case B_STUDY:
        B(0.05f, 0.75f, 0.1f, 0.95f, 0.85f, 0.9f, W1, TX_PLANKS);
        for (float lx : {0.1f, 0.8f}) for (float lz : {0.15f, 0.75f}) B(lx, 0, lz, lx + 0.1f, 0.75f, lz + 0.1f, W1, TX_LOG_SIDE);
        B(0.2f, 0.85f, 0.3f, 0.55f, 0.88f, 0.7f, {0.93f, 0.89f, 0.78f}, -1);  // an open page
        break;
    case B_POTBENCH:
        B(0.05f, 0.6f, 0.1f, 0.95f, 0.7f, 0.9f, W1, TX_PLANKS);
        for (float lx : {0.1f, 0.8f}) for (float lz : {0.15f, 0.75f}) B(lx, 0, lz, lx + 0.1f, 0.6f, lz + 0.1f, W1, TX_LOG_SIDE);
        B(0.35f, 0.7f, 0.35f, 0.65f, 0.75f, 0.65f, W1, TX_COBBLE);  // the wheel stone
        break;
    case B_RACK: {
        for (float lx : {0.05f, 0.85f}) B(lx, 0, 0.4f, lx + 0.1f, 1.0f, 0.6f, W1, TX_LOG_SIDE);
        B(0.05f, 0.45f, 0.35f, 0.95f, 0.5f, 0.65f, W1, TX_PLANKS);
        B(0.05f, 0.9f, 0.35f, 0.95f, 0.95f, 0.65f, W1, TX_PLANKS);
        auto it = g_pot.racks.find(k);
        if (it != g_pot.racks.end())
            for (int i = 0; i < pot::RACK_SLOTS; i++) {
                int item = it->second.s[i].item;
                if (item < 0) continue;
                float t = pot::rackFrac(it->second, i);
                v3 col = lerp3({0.42f, 0.38f, 0.35f}, {0.85f, 0.83f, 0.79f}, t);
                float px = 0.18f + i * 0.25f;
                B(px, 0.5f, 0.4f, px + 0.15f, 0.72f, 0.6f, col, -1);
            }
        break;
    }
    case B_KILN: {
        auto it = g_pot.kilns.find(k);
        bool firing = it != g_pot.kilns.end() && it->second.phase == pot::FIRING;
        B(0.05f, 0, 0.05f, 0.95f, 0.75f, 0.95f, W1, TX_COBBLE);
        B(0.2f, 0.75f, 0.2f, 0.8f, 0.95f, 0.8f, W1, TX_CLAY);
        B(0.35f, 0.05f, 0.0f, 0.65f, 0.35f, 0.06f, firing ? v3{1.0f, 0.55f, 0.2f} : v3{0.08f, 0.06f, 0.05f}, -1, firing ? 1.2f : 0);
        break;
    }
    case B_PINBOARD: {
        B(0.05f, 0.3f, 0.42f, 0.95f, 1.0f, 0.58f, W1, TX_PLANKS);
        for (float lx : {0.15f, 0.75f}) B(lx, 0, 0.45f, lx + 0.1f, 0.3f, 0.55f, W1, TX_LOG_SIDE);
        auto st = g_store.find(k);
        if (st != g_store.end() && !st->second.empty() && st->second[0].item >= 0) {
            pot::Doc* d = docOfItem(st->second[0].item);
            v3 col = d && d->kind == pot::BOOK ? v3{0.45f, 0.17f, 0.14f} : v3{0.93f, 0.89f, 0.78f};
            B(0.25f, 0.45f, 0.38f, 0.75f, 0.9f, 0.42f, col, -1);
        }
        break;
    }
    case B_SMELTER: case B_SMELTER_LIT: {  // a squat stone furnace with a chimney and a mouth at the front (-z)
        B(0.1f, 0, 0.1f, 0.9f, 0.55f, 0.9f, W1, TX_COBBLE);
        B(0.2f, 0.55f, 0.2f, 0.8f, 0.75f, 0.8f, W1, TX_COBBLE);
        B(0.35f, 0.75f, 0.35f, 0.65f, 1.0f, 0.65f, W1, TX_COBBLE);  // chimney
        bool lit = b == B_SMELTER_LIT;
        B(0.32f, 0.08f, 0.08f, 0.68f, 0.34f, 0.1f, lit ? v3{1.0f, 0.55f, 0.15f} : v3{0.1f, 0.08f, 0.07f}, -1, lit ? 1.8f : 0.0f);  // the mouth
        if (lit) B(0.4f, 0.98f, 0.4f, 0.6f, 1.0f, 0.6f, {1.0f, 0.5f, 0.12f}, -1, 1.4f);
        break;
    }
    case B_BEACON:  // a mast on a small base, a lamp at the top
        B(0.3f, 0, 0.3f, 0.7f, 0.12f, 0.7f, W1, TX_PLANKS);
        B(0.45f, 0.12f, 0.45f, 0.55f, 0.85f, 0.55f, {0.75f, 0.45f, 0.25f}, -1);
        B(0.25f, 0.5f, 0.48f, 0.75f, 0.54f, 0.52f, {0.75f, 0.45f, 0.25f}, -1);
        B(0.4f, 0.85f, 0.4f, 0.6f, 1.0f, 0.6f, {1.0f, 0.35f, 0.25f}, -1, 1.6f);
        break;
    case B_ANVIL:  // a squared stone on a stump
        B(0.25f, 0, 0.25f, 0.75f, 0.45f, 0.75f, W1, TX_LOG_SIDE);
        B(0.1f, 0.45f, 0.3f, 0.9f, 0.8f, 0.7f, W1, TX_COBBLE);
        B(0.0f, 0.62f, 0.38f, 0.1f, 0.8f, 0.62f, W1, TX_COBBLE);  // the horn
        break;
    case B_BEDROLL:  // a hide mat rolled out, a pillow roll at the head (towards -z)
        B(0.1f, 0, 0.05f, 0.9f, 0.08f, 0.95f, {0.55f, 0.4f, 0.27f}, -1);
        B(0.12f, 0.08f, 0.3f, 0.88f, 0.14f, 0.93f, {0.45f, 0.32f, 0.2f}, -1);  // the top flap
        B(0.15f, 0.08f, 0.07f, 0.85f, 0.2f, 0.25f, {0.72f, 0.62f, 0.45f}, -1);  // the rolled pillow
        break;
    case B_BED:  // a wooden frame on four legs, a stuffed mattress and a blanket
        for (float lx : {0.05f, 0.85f}) for (float lz : {0.02f, 0.88f}) B(lx, 0, lz, lx + 0.1f, 0.3f, lz + 0.1f, W1, TX_LOG_SIDE);
        B(0.04f, 0.22f, 0.0f, 0.96f, 0.32f, 1.0f, W1, TX_PLANKS);
        B(0.04f, 0.32f, 0.0f, 0.96f, 0.6f, 0.08f, W1, TX_PLANKS);  // headboard
        B(0.07f, 0.32f, 0.08f, 0.93f, 0.44f, 0.98f, {0.82f, 0.76f, 0.6f}, -1);  // mattress
        B(0.06f, 0.44f, 0.36f, 0.94f, 0.47f, 0.99f, {0.55f, 0.22f, 0.18f}, -1);  // blanket
        B(0.2f, 0.44f, 0.1f, 0.8f, 0.52f, 0.3f, {0.92f, 0.9f, 0.84f}, -1);  // pillow
        break;
    case B_CAMPFIRE: case B_CAMPFIRE_LIT: {
        bool lit = b == B_CAMPFIRE_LIT;
        for (int i = 0; i < 8; i++) {  // a ring of stones
            float a = i * 0.785f, sx = 0.5f + 0.36f * std::cos(a), sz = 0.5f + 0.36f * std::sin(a);
            B(sx - 0.08f, 0, sz - 0.08f, sx + 0.08f, 0.12f, sz + 0.08f, W1, TX_COBBLE);
        }
        B(0.25f, 0.04f, 0.44f, 0.75f, 0.14f, 0.56f, W1, TX_LOG_SIDE);  // crossed logs
        B(0.44f, 0.1f, 0.25f, 0.56f, 0.2f, 0.75f, W1, TX_LOG_SIDE);
        if (lit) {
            float t = (float)std::fmod(g_time, 1000.0);
            float h1 = 0.42f + 0.08f * std::sin(t * 9.0f + x), h2 = 0.32f + 0.07f * std::sin(t * 11.0f + z);
            B(0.38f, 0.18f, 0.38f, 0.62f, 0.18f + h1, 0.62f, {1.0f, 0.55f, 0.15f}, -1, 1.6f);
            B(0.44f, 0.18f, 0.44f, 0.56f, 0.24f + h1 + 0.1f, 0.56f, {1.0f, 0.85f, 0.4f}, -1, 2.0f);
            B(0.3f, 0.18f, 0.48f, 0.42f, 0.18f + h2, 0.6f, {1.0f, 0.45f, 0.1f}, -1, 1.4f);
            B(0.58f, 0.18f, 0.4f, 0.7f, 0.18f + h2 * 0.8f, 0.52f, {1.0f, 0.5f, 0.12f}, -1, 1.4f);
        } else B(0.36f, 0.14f, 0.36f, 0.64f, 0.17f, 0.64f, {0.12f, 0.1f, 0.09f}, -1);  // ash
        auto it = g_fires.find(k);
        if (it != g_fires.end())
            for (int i = 0; i < FIRE_LANES; i++)
                if (it->second.lane[i].item >= 0 || it->second.out[i].item >= 0) {  // food on the stones
                    float px = 0.2f + i * 0.25f;
                    bool done = it->second.lane[i].item < 0;
                    B(px, 0.2f, 0.7f, px + 0.14f, 0.27f, 0.82f, done ? v3{0.45f, 0.28f, 0.15f} : v3{0.75f, 0.35f, 0.32f}, -1);
                }
        break;
    }
    case B_PILE:
        B(0.15f, 0, 0.2f, 0.75f, 0.3f, 0.8f, {0.45f, 0.33f, 0.2f}, -1);
        B(0.3f, 0.3f, 0.3f, 0.7f, 0.5f, 0.65f, {0.55f, 0.42f, 0.26f}, -1);
        break;
    default: break;
    }
}

// Moving lights for the frame (lit.frag movingLight): a light-giving block held in the hand (a torch, a lantern,
// a candle...) and the nearest few lying on the ground. They light whatever is near, smoothly and per pixel,
// without touching the meshes; placed light sources stay baked in as block light.
static v3 emitTint(BlockId b) {
    if (b == B_TORCH || b == B_CANDLE || b == B_CAMPFIRE_LIT || isLava(b)) return {1.0f, 0.8f, 0.56f};
    if (b == B_LANTERN || b == B_SMELTER_LIT || b == B_GLOW_JAR) return {1.0f, 0.88f, 0.66f};
    return {0.62f, 0.86f, 1.0f};  // glowing plants, fungi and crystals: a cool light
}
void movingLights(FrameUBO& U) {
    int n = 0;
    auto add = [&](v3 p, float lvl, v3 col) { U.lightPos[n] = V4(p, lvl); U.lightCol[n] = V4(col, 0); n++; };
    float t = (float)g_time;
    BlockId hb = heldItem() >= 0 ? itemBlock(heldItem()) : (BlockId)B_AIR;
    if (int e = blockEmit(hb); e > 0 && !g_spectator) {
        v3 right = norm(cross(g_fwd, {0, 1, 0}));
        v3 p = rel(g_eye) + g_fwd * 0.5f + right * 0.35f - v3{0, 0.3f, 0};
        // a flame flickers a little; a lamp holds steady
        float fl = (hb == B_TORCH || hb == B_CANDLE) ? 0.35f * std::sin(t * 9.1f) * std::sin(t * 5.3f + 1.7f) + 0.2f * std::sin(t * 17.0f) : 0.0f;
        add(p, (float)e + fl, emitTint(hb));
    }
    // glowing things on the ground: the nearest three within 32 blocks
    struct Near { float d2; v3 p; float lvl; v3 col; };
    Near best[3];
    int nb = 0;
    for (auto& d : g_drops) {
        BlockId b = itemBlock(d.item);
        int e = blockEmit(b);
        if (e <= 0) continue;
        v3 p = rel(d.p) + v3{0, 0.3f, 0};
        v3 dv = p - rel(g_eye);
        float d2 = dot(dv, dv);
        if (d2 > 32.0f * 32.0f) continue;
        Near q{d2, p, (float)e - 2.0f, emitTint(b)};  // (a dropped torch lies on its side: a bit dimmer)
        if (nb < 3) best[nb++] = q;
        else {
            int w = 0;
            for (int i = 1; i < 3; i++) if (best[i].d2 > best[w].d2) w = i;
            if (q.d2 < best[w].d2) best[w] = q;
        }
    }
    for (int i = 0; i < nb; i++) add(best[i].p, best[i].lvl, best[i].col);
    U.lightInfo.x = (float)n;
}

void drawModels() {
    dv3 cam = g_eye;
    const float OX = (float)g_orgX, OZ = (float)g_orgZ;  // (water rects are in whole world blocks: exact)
    for (auto& kv : g_draw) {
        int cx = (int)(kv.first >> 32), cz = (int)(int32_t)(kv.first & 0xFFFFFFFF);
        float dx = (float)((cx + 0.5) * CS - cam.x), dz = (float)((cz + 0.5) * CS - cam.z);
        float d2 = dx * dx + dz * dz;
        for (int m : kv.second.models) {
            if (d2 > 96 * 96) break;
            int x = (m & 15) + cx * CS, z = ((m >> 4) & 15) + cz * CS, y = (m >> 8) - YBIAS;
            stationModel(x, y, z, W.get(x, y, z));
        }
        for (auto& w : kv.second.water) {
            LiquidDef L = liquidDef(w.liq);
            v3 col{L.r, L.g, L.b};
            if (w.side < 0) {
                v3 c{(w.x0 - OX + w.x1 - OX) * 0.5f, w.y, (w.z0 - OZ + w.z1 - OZ) * 0.5f};
                DL.blend[MESH_QUAD].push_back(inst(translate(c) * scale({(w.x1 - w.x0) * 0.5f, 1, (w.z1 - w.z0) * 0.5f}), col, L.alpha, w.light, 1));
                continue;
            }
            // an upright face on the cell's edge, from its floor to the water surface
            static const float ANG[4] = {-1.5707963f, 1.5707963f, 0, 0};
            float hh = w.h * 0.5f;
            v3 c{w.x0 - OX + 0.5f, w.y + hh, w.z0 - OZ + 0.5f};
            m4 M;
            if (w.side < 2) M = translate(c + v3{w.side == 0 ? 0.5f : -0.5f, 0, 0}) * rotZ(ANG[w.side]) * scale({hh, 1, 0.5f});
            else M = translate(c + v3{0, 0, w.side == 2 ? 0.5f : -0.5f}) * rotX(w.side == 2 ? 1.5707963f : -1.5707963f) * scale({0.5f, 1, hh});
            DL.blend[MESH_QUAD].push_back(inst(M, col, L.alpha, w.light, 1));
        }
    }
    // items on the ground: a small spinning block or a flat icon card
    for (auto& d : g_drops) {
        int light = lightAt((int)std::floor(d.p.x), (int)std::floor(d.p.y), (int)std::floor(d.p.z));
        float bob = std::sin(d.age * 2.5f) * 0.06f;
        m4 M = translate(rel(d.p) + v3{0, 0.25f + bob, 0}) * rotY(d.age * 1.4f) * scale({0.15f, 0.15f, 0.15f});
        BlockId b = itemBlock(d.item);
        int tile = b != B_AIR ? BLOCKS[b].side : -1;
        DL.opaque[MESH_CUBE].push_back(inst(M, tile >= 0 ? v3{1, 1, 1} : v3{0.75f, 0.6f, 0.4f}, 1, light, tile >= 0 ? 100.0f + tile : 0));
    }
    for (auto& a : g_arrows) {  // arrows in flight: a thin shaft along the way it flies
        int light = lightAt((int)std::floor(a.p.x), (int)std::floor(a.p.y), (int)std::floor(a.p.z));
        float yaw = std::atan2(a.v.x, a.v.z), pitch = std::atan2(a.v.y, std::sqrt(a.v.x * a.v.x + a.v.z * a.v.z));
        m4 M = translate(rel(a.p)) * rotY(yaw) * rotX(-pitch) * scale({0.04f, 0.04f, 0.7f});
        DL.opaque[MESH_CUBE].push_back(inst(M, v3{0.55f, 0.42f, 0.28f}, 1, light, 0));
    }
    // mobs: boxes in each mob's frame (+Z ahead), lit by the light where it stands
    {
        static std::vector<MobBox> boxes;
        mobBoxes(boxes);
        for (auto& b : boxes) {
            int light = lightAt((int)std::floor(b.p.x), (int)std::floor(b.p.y + 0.5), (int)std::floor(b.p.z));
            m4 M = translate(rel(b.p)) * rotY(b.yaw + 3.14159265f) * translate(b.off) * rotX(b.pitch) * scale(b.half);
            DL.opaque[MESH_CUBE].push_back(inst(M, b.col, 1, light, b.tex >= 0 ? 100.0f + b.tex : 0));
        }
    }
    // pictures on canvas walls (canvas.cpp): a run of same-coloured pixels in a row is one thin box over the panel's faces
    canvasForNear(cam.x, cam.z, 64, [](int x, int y, int z, const uint16_t* px) {
        int light = lightAt(x, y, z);
        v3 o = relBlock(x, y, z);
        const float x0 = 1.0f / 16, pw = 14.0f / 16 / CANVAS_RES, ph = 1.0f / CANVAS_RES;
        for (int j = 0; j < CANVAS_RES; j++)
            for (int i = 0; i < CANVAS_RES;) {
                uint16_t c = px[j * CANVAS_RES + i];
                int e = i + 1;
                while (e < CANVAS_RES && px[j * CANVAS_RES + e] == c) e++;
                if (c) {
                    v3 col{((c >> 10) & 31) / 31.0f, ((c >> 5) & 31) / 31.0f, (c & 31) / 31.0f};
                    float yt = o.y + 1 - j * ph;
                    box({o.x + x0 + i * pw, yt - ph, o.z + 6.9f / 16}, {o.x + x0 + e * pw, yt, o.z + 9.1f / 16}, col, light);
                }
                i = e;
            }
    });
    // the block being broken: a dark shell that thickens
    if (g_breakProg > 0 && g_breakY > -999) {
        v3 c = rel(blockCentre(g_breakX, g_breakY, g_breakZ));
        DL.blend[MESH_CUBE].push_back(inst(translate(c) * scale({0.505f, 0.505f, 0.505f}), {0, 0, 0}, 0.1f + 0.45f * g_breakProg, 15 << 4, 0));
    }
    // aimed block outline: thin dark edges
    int x, y, z, nx, ny, nz;
    if (g_screen == SCR_NONE && aimBlock(x, y, z, nx, ny, nz)) {
        BlockId b = W.get(x, y, z);
        float h = BLOCKS[b].shape == SH_FLAT ? 0.06f : 1.0f;
        v3 mn = relBlock(x, y, z), mx{mn.x + 1.0f, mn.y + h, mn.z + 1.0f};
        const float t = 0.012f;
        for (int e = 0; e < 12; e++) {
            v3 a = mn, bb = mx;
            int ax = e / 4, k2 = e % 4;
            float c0 = (k2 & 1) ? (ax == 0 ? mx.y : mx.x) : (ax == 0 ? mn.y : mn.x);
            float c1 = (k2 & 2) ? (ax == 2 ? mx.y : mx.z) : (ax == 2 ? mn.y : mn.z);
            if (ax == 0) { a.y = bb.y = c0; a.z = bb.z = c1; a.y -= t; bb.y += t; a.z -= t; bb.z += t; }
            if (ax == 1) { a.x = bb.x = c0; a.z = bb.z = c1; a.x -= t; bb.x += t; a.z -= t; bb.z += t; }
            if (ax == 2) { a.x = bb.x = c0; a.y = bb.y = c1; a.x -= t; bb.x += t; a.y -= t; bb.y += t; }
            v3 c = (a + bb) * 0.5f, hh = (bb - a) * 0.5f;
            DL.blend[MESH_CUBE].push_back(inst(translate(c) * scale(hh), {0.05f, 0.05f, 0.05f}, 0.7f, 15 << 4, 0));
        }
    }
}

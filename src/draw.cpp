// Scene and HUD drawing.
#include "game.h"
#include "icons_data.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

extern float recoil, toolSwap, swingT;
extern int g_menuWheel;
extern bool mouseL, g_captured, g_smoke;
extern float g_fps, helpT;
extern bool showHelp;
extern std::vector<Msg> msgs;

float HW, HH, mouseX, mouseY;
bool menuOpen = false, menuClick = false, menuClose = false;
int menuMode = 0;
const Resource* hudRes = nullptr;
float hudResFrac = 0;
std::string hudHint;

// ============================================================ helpers
// Classic lighting: an object takes the light level (sky << 4 | block) of the cell it stands in, packed into mat.y
// (the shader no longer does reflections, so that slot is free). Cached per cell for the frame's many parts.
static int cellLight(v3 p) {
    int bx = (int)std::floor(p.x / VOX), by = (int)std::floor(p.y / VOX), bz = (int)std::floor(p.z / VOX);
    static int lx = INT32_MIN, ly, lz, lv;
    if (bx == lx && by == ly && bz == lz) return lv;
    lx = bx; ly = by; lz = bz;
    return lv = lightAt(bx, by, bz);
}
static Instance mkInst(const m4& M, v3 c, float a, float gloss, float refl, float emis, float type, int light = -1) {
    (void)refl;
    Instance i;
    memcpy(i.m, M.m, sizeof i.m);
    i.col[0] = c.x; i.col[1] = c.y; i.col[2] = c.z; i.col[3] = a;
    if (light < 0) light = cellLight({M.m[12], M.m[13], M.m[14]});
    i.mat[0] = gloss; i.mat[1] = (float)light; i.mat[2] = emis; i.mat[3] = type;
    return i;
}
std::vector<v3> g_hotLights;  // lava and flames near the camera, for point lights
static bool g_usePre = false;
static m4 g_pre;
static void addO(MeshId m, const m4& M, v3 c, float gloss = 0.3f, float refl = 0, float emis = 0) {
    DL.opaque[m].push_back(mkInst(g_usePre ? g_pre * M : M, c, 1, gloss, refl, emis, 0));
}
static void addB(MeshId m, const m4& M, v3 c, float a, float gloss = 0.3f, float refl = 0, float emis = 0, float type = 0) { DL.blend[m].push_back(mkInst(M, c, a, gloss, refl, emis, type)); }
static void addV(MeshId m, const m4& M, v3 c, float gloss = 0.8f, float refl = 0.5f, float emis = 0) { DL.view[m].push_back(mkInst(M, c, 1, gloss, refl, emis, 0, cellLight(eye))); }
static void boxO(const Box& b, v3 c, float gloss = 0.2f, float refl = 0, float emis = 0) {
    v3 ctr = (b.mn + b.mx) * 0.5f, he = (b.mx - b.mn) * 0.5f;
    addO(MESH_CUBE, translate(ctr) * scale(he), c, gloss, refl, emis);
}
// One water cell: its surface, plus side walls only where the neighbour holds no water (sides: +x -x +z -z).
void fireQuad(const m4& M, v3 col) { addB(MESH_CUBE, M, col, 0.85f, 0, 0, 3.0f); }
void tntCube(v3 c, bool flash) {
    DL.opaque[MESH_CUBE].push_back(mkInst(translate(c) * scale({VOX * 0.5f, VOX * 0.5f, VOX * 0.5f}), flash ? v3{1.6f, 1.6f, 1.6f} : blockBaseColor(B_TNT), 1, 0.3f, 0, flash ? 1.5f : 0.0f, 100.0f + TL_TNT_SIDE));
}
// Lava: an opaque, glowing surface (it moves slowly: a gentle swirl of brighter and darker orange).
static v3 lavaColor(float x, float z) {
    float t = (float)gtime;
    float w = 0.5f + 0.25f * std::sin(x * 0.7f + t * 0.6f) + 0.25f * std::sin(z * 0.9f - t * 0.45f);
    return v3{1.0f, 0.5f, 0.15f} * (0.75f + 0.25f * w);  // the tile's tint (the texture is stored relative to it), gently breathing
}
static void lavaQuad(const m4& M, v3 col) { DL.opaque[MESH_QUAD].push_back(mkInst(M, col, 1, 0.3f, 0, 0.4f, 10.0f + TL_LAVA)); }
void drawLavaCell(int x, int y, int z, float hgt, const bool sides[4]) {
    v3 c{(x + 0.5f) * VOX, y * VOX + hgt, (z + 0.5f) * VOX};
    lavaQuad(translate(c) * scale({VOX * 0.5f, 1, VOX * 0.5f}), lavaColor(c.x, c.z));
    static const float ang[4] = {PI * 0.5f, -PI * 0.5f, 0.0f, PI};
    static const v3 off[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int k = 0; k < 4; k++) {
        if (!sides[k]) continue;
        v3 sc = v3{(x + 0.5f) * VOX, y * VOX + hgt * 0.5f, (z + 0.5f) * VOX} + off[k] * (VOX * 0.5f);
        lavaQuad(translate(sc) * rotY(ang[k]) * rotX(PI * 0.5f) * scale({VOX * 0.5f, 1, hgt * 0.5f}), lavaColor(sc.x, sc.z) * 0.8f);
    }
}
// The lakes and pits the world started with (found when each chunk was meshed), near the camera.
static void drawLavaLakes(std::vector<v3>& lights) {
    int ccx = (int)std::floor(eye.x / CHUNK_SIZE), ccz = (int)std::floor(eye.z / CHUNK_SIZE);
    for (int dz = -2; dz <= 2; dz++)
        for (int dx = -2; dx <= 2; dx++) {
            auto it = W.chunks.find(World::key(ccx + dx, ccz + dz));
            if (it == W.chunks.end()) continue;
            const auto& r = it->second.lavaRuns;
            for (size_t i = 0; i + 4 <= r.size(); i += 4) {
                int x0 = r[i], x1 = r[i + 1], y = r[i + 2], z = r[i + 3];
                float yy = y * VOX + VOX * 0.875f;
                if (std::fabs(yy - eye.y) > 60) continue;
                // skip cells that were drained or changed since (draw them one by one)
                int a = x0;
                for (int x = x0; x <= x1 + 1; x++) {
                    bool ok = x <= x1 && lavaAt(x, y, z) == 8 && lavaAt(x, y + 1, z) == 0;
                    if (ok) continue;
                    if (x > a) {
                        float cx = (a + x) * 0.5f * VOX, cz = (z + 0.5f) * VOX;
                        lavaQuad(translate({cx, yy, cz}) * scale({(x - a) * VOX * 0.5f, 1, VOX * 0.5f}), lavaColor(cx, cz));
                        if (lights.size() < 24 && ((a + z * 3) % 7) == 0) lights.push_back({cx, yy + 1.5f, cz});
                    }
                    a = x + 1;
                }
            }
        }
}
void drawSeaStrip(float x0, float x1, float z0, float z1, float y) {
    addB(MESH_QUAD, translate({(x0 + x1) * 0.5f, y, (z0 + z1) * 0.5f}) * scale({(x1 - x0) * 0.5f, 1, (z1 - z0) * 0.5f}), {0.06f, 0.2f, 0.3f}, 0.8f, 0.95f, 0, 0, 1);
}
void drawWaterCell(int x, int y, int z, float hgt, const bool sides[4]) {
    v3 c{(x + 0.5f) * VOX, y * VOX + hgt, (z + 0.5f) * VOX};
    const v3 col{0.06f, 0.2f, 0.3f};
    addB(MESH_QUAD, translate(c) * scale({VOX * 0.5f, 1, VOX * 0.5f}), col, 0.8f, 0.95f, 0, 0, 1);
    static const float ang[4] = {PI * 0.5f, -PI * 0.5f, 0.0f, PI};
    static const v3 off[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int k = 0; k < 4; k++) {
        if (!sides[k]) continue;
        v3 sc = v3{(x + 0.5f) * VOX, y * VOX + hgt * 0.5f, (z + 0.5f) * VOX} + off[k] * (VOX * 0.5f);
        m4 M = translate(sc) * rotY(ang[k]) * rotX(PI * 0.5f) * scale({VOX * 0.5f, 1, hgt * 0.5f});
        addB(MESH_QUAD, M, col, 0.75f, 0.6f, 0, 0, 1);
    }
}
// Block-textured box (UVs follow the world grid, like the terrain).
static void boxT(const Box& b, v3 c, int tile, float gloss = 0.2f) {
    v3 ctr = (b.mn + b.mx) * 0.5f, he = (b.mx - b.mn) * 0.5f;
    DL.opaque[MESH_CUBE].push_back(mkInst(translate(ctr) * scale(he), c, 1, gloss, 0, 0, tile >= 0 ? 10.0f + tile : 0.0f));
}
static void boxB(const Box& b, v3 c, float a, float emis = 0) {
    v3 ctr = (b.mn + b.mx) * 0.5f, he = (b.mx - b.mn) * 0.5f + v3{0.02f, 0.02f, 0.02f};
    addB(MESH_CUBE, translate(ctr) * scale(he), c, a, 0.3f, 0, emis);
}

// ============================================================ world objects
// ---------------- block-built trees and bushes ----------------
// A tree is a set of grid-aligned cubes around the block it grows from.
struct TreeBlocks {
    const Resource* r;
    v3 base;  // corner of the block the trunk stands in (y = ground top)
    float shimmer;
    bool lod;
    int tile = -1;  // atlas tile for the next cubes (-1 untextured)
    void cube(int i, int j, int k, v3 col, float size = 1.0f, float gloss = 0.2f, float emis = 0.0f) {
        v3 c = base + v3{(i + 0.5f) * VOX, (j + 0.5f) * VOX, (k + 0.5f) * VOX};
        float h = VOX * 0.5f * size;
        if (r->shake > 0) c.x += std::sin((float)gtime * 70) * 0.06f * r->shake / 0.2f;
        DL.opaque[MESH_CUBE].push_back(mkInst(translate(c) * scale({h, h, h}), col, 1, gloss, 0, emis, (tile >= 0 && size > 0.7f && size < 1.01f) ? 10.0f + tile : 0.0f));
    }
    // Per-block colour variation for leaves so canopies read as many blocks.
    v3 leaf(v3 c, int i, int j, int k) {
        float v = 0.85f + 0.3f * ((hash3(i * 7 + (int)r->id, j * 13 + k, 5) & 255) / 255.0f);
        return c * (v + shimmer * 0.05f * std::sin((float)gtime * 2.0f + i + j * 1.7f + k * 2.3f));
    }
    bool keep(int i, int j, int k, int salt, float p) { return ((hash3(i * 31 + j, k * 17 + (int)r->id, salt) & 1023) / 1023.0f) < p; }
};

static void drawBlockTree(const Resource& r, bool lod) {
    TreeBlocks T;
    T.r = &r;
    T.base = {(vfloor(r.pos.x)) * VOX, std::round(r.pos.y / VOX) * VOX, (vfloor(r.pos.z)) * VOX};
    T.shimmer = g_wind;
    T.lod = lod;
    int h = 3 + (int)((r.scale - 0.8f) * 4.0f);  // trunk height in blocks
    v3 bark{0.42f, 0.28f, 0.16f};
    switch (r.type) {
    case RES_OAK: {
        T.tile = TL_LOG_SIDE;
        for (int y = 0; y < h; y++) T.cube(0, y, 0, bark, 1, 0.1f);
        T.tile = TL_LEAVES;
        v3 g{0.26f, 0.5f, 0.14f};
        if (lod) { T.cube(0, h, 0, g, 4.0f, 0.3f); break; }
        for (int y = h - 1; y <= h + 1; y++) {
            int rad = y == h + 1 ? 1 : 2;
            for (int z = -rad; z <= rad; z++)
                for (int x = -rad; x <= rad; x++) {
                    if (x == 0 && z == 0 && y < h) continue;
                    bool corner = std::abs(x) == rad && std::abs(z) == rad;
                    if (corner && !T.keep(x, y, z, 1, 0.35f)) continue;
                    T.cube(x, y, z, T.leaf(g, x, y, z), 1, 0.35f);
                }
        }
        T.cube(0, h + 2, 0, T.leaf(g, 0, h + 2, 0), 1, 0.35f);
        break;
    }
    case RES_BIRCH: {
        T.tile = TL_BIRCH_SIDE;
        for (int y = 0; y < h + 1; y++) T.cube(0, y, 0, v3{0.85f, 0.85f, 0.8f}, 1, 0.3f);
        T.tile = TL_LEAVES;
        v3 g{0.6f, 0.72f, 0.22f};
        if (lod) { T.cube(0, h + 1, 0, g, 3.0f, 0.3f); break; }
        for (int y = h; y <= h + 2; y++)
            for (int z = -1; z <= 1; z++)
                for (int x = -1; x <= 1; x++) {
                    if (x == 0 && z == 0 && y <= h) continue;
                    if (std::abs(x) + std::abs(z) == 2 && !T.keep(x, y, z, 2, 0.5f)) continue;
                    T.cube(x, y, z, T.leaf(g, x, y, z), 1, 0.35f);
                }
        T.cube(0, h + 3, 0, T.leaf(g, 0, h + 3, 0), 1, 0.35f);
        break;
    }
    case RES_PINE:
    case RES_SNOWPINE: {
        bool snow = r.type == RES_SNOWPINE;
        int th = h + 1;
        T.tile = TL_LOG_SIDE;
        for (int y = 0; y < th; y++) T.cube(0, y, 0, bark, 1, 0.1f);
        T.tile = TL_NEEDLES;
        v3 g = snow ? v3{0.1f, 0.26f, 0.2f} : v3{0.12f, 0.34f, 0.16f};
        if (lod) { T.cube(0, th - 1, 0, g, 3.0f, 0.25f); T.cube(0, th + 1, 0, snow ? v3{0.93f, 0.95f, 1} : g, 1.6f, 0.25f); break; }
        // tiers: wide at the bottom, narrowing to a point
        int tiers[6] = {2, 1, 2, 1, 1, 0};
        for (int t = 0; t < 6; t++) {
            int y = 1 + t, rad = tiers[t];
            for (int z = -rad; z <= rad; z++)
                for (int x = -rad; x <= rad; x++) {
                    if (x == 0 && z == 0 && y < th) continue;
                    if (rad == 2 && std::abs(x) == 2 && std::abs(z) == 2) continue;
                    bool topLayer = snow && (t == 5 || rad == 0 || (t + 1 < 6 && std::abs(x) > tiers[t + 1]) || (t + 1 < 6 && std::abs(z) > tiers[t + 1]));
                    T.cube(x, y, z, topLayer ? v3{0.93f, 0.95f, 1.0f} : T.leaf(g, x, y, z), 1, topLayer ? 0.5f : 0.25f);
                }
        }
        T.cube(0, 7, 0, snow ? v3{0.93f, 0.95f, 1.0f} : T.leaf(g, 0, 7, 0), 1, 0.3f);
        break;
    }
    case RES_REDWOOD: {
        int th = h + 5;
        v3 red{0.5f, 0.24f, 0.14f};
        T.tile = TL_LOG_SIDE;
        for (int y = 0; y < th; y++)
            for (int z = 0; z <= 1; z++)
                for (int x = 0; x <= 1; x++) T.cube(x, y, z, red * (0.9f + 0.1f * ((x + y + z) & 1)), 1, 0.1f);
        v3 g{0.1f, 0.28f, 0.12f};
        T.tile = TL_NEEDLES;
        if (lod) { T.cube(0, th, 0, g, 6.0f, 0.2f); break; }
        int tiers[5] = {3, 2, 3, 2, 1};
        for (int t = 0; t < 5; t++) {
            int y = th - 4 + t * 1, rad = tiers[t];
            for (int z = -rad; z <= rad + 1; z++)
                for (int x = -rad; x <= rad + 1; x++) {
                    if (x >= 0 && x <= 1 && z >= 0 && z <= 1 && y < th) continue;
                    float cx = x - 0.5f, cz = z - 0.5f;
                    if (cx * cx + cz * cz > (rad + 0.6f) * (rad + 0.6f)) continue;
                    T.cube(x, y, z, T.leaf(g, x, y, z), 1, 0.2f);
                }
        }
        break;
    }
    case RES_PALM: {
        int th = h + 1;
        int dx = (hash3((int)r.id, 1, 3) & 1) ? 1 : -1;
        int lx = 0;
        for (int y = 0; y < th; y++) {
            if (y == th / 2 + 1) lx = dx;  // a gentle lean
            T.cube(lx, y, 0, v3{0.55f, 0.42f, 0.28f} * (0.9f + 0.1f * (y & 1)), 0.8f, 0.15f);
        }
        v3 g{0.25f, 0.55f, 0.18f};
        T.tile = TL_LEAVES;
        if (lod) { T.cube(lx, th, 0, g, 3.0f, 0.3f); break; }
        T.cube(lx, th, 0, T.leaf(g, 0, th, 0), 1, 0.35f);
        int arms[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& a : arms) {
            T.cube(lx + a[0], th, a[1], T.leaf(g, a[0], th, a[1]), 1, 0.35f);
            T.cube(lx + a[0] * 2, th - 1, a[1] * 2, T.leaf(g, a[0] * 2, th - 1, a[1] * 2), 1, 0.35f);
        }
        T.cube(lx, th - 1, 0, v3{0.4f, 0.3f, 0.15f}, 0.5f, 0.4f);  // coconuts
        break;
    }
    case RES_ACACIA: case RES_JUNGLE: case RES_WILLOW: {  // far away only (near trees are terrain blocks)
        bool jungle = r.type == RES_JUNGLE, acacia = r.type == RES_ACACIA;
        int th = jungle ? h + 9 : acacia ? h + 2 : h;
        T.tile = TL_LOG_SIDE;
        for (int y = 0; y < th; y++) T.cube(0, y, 0, bark, jungle ? 2.0f : 1.0f, 0.1f);
        T.tile = TL_LEAVES;
        v3 g = acacia ? v3{0.3f, 0.48f, 0.16f} : jungle ? v3{0.16f, 0.45f, 0.12f} : v3{0.28f, 0.42f, 0.18f};
        T.cube(0, th, 0, g, acacia ? 5.0f : jungle ? 7.0f : 5.0f, 0.3f);
        break;
    }
    case RES_CACTUS: {
        v3 g{0.25f, 0.5f, 0.25f};
        T.tile = TL_CACTUS;
        int ch = 2 + (int)(r.scale > 1.05f);
        for (int y = 0; y < ch + 1; y++) T.cube(0, y, 0, g * (0.92f + 0.08f * (y & 1)), 0.8f, 0.35f);
        if (lod) break;
        int side = (hash3((int)r.id, 2, 3) & 1) ? 1 : -1;
        T.cube(side, 1, 0, g * 0.95f, 0.6f, 0.35f);
        T.cube(side, 2, 0, g * 0.95f, 0.6f, 0.35f);
        if (ch > 2) { T.cube(0, 2, -side, g * 0.9f, 0.6f, 0.35f); T.cube(0, 3, -side, g * 0.9f, 0.6f, 0.35f); }
        break;
    }
    case RES_BERRY: {
        v3 g{0.18f, 0.4f, 0.15f};
        T.tile = TL_LEAVES;
        T.cube(0, 0, 0, T.leaf(g, 0, 0, 0), 1.0f, 0.35f);
        if (lod) break;
        // berries: small cubes poking out of the bush faces
        for (int i = 0; i < 6; i++) {
            int fx = (int)(hash3((int)r.id, i, 41) % 3) - 1, fz = (int)(hash3((int)r.id, i, 43) % 3) - 1;
            float yy = 0.3f + 0.5f * ((hash3((int)r.id, i, 47) & 255) / 255.0f);
            v3 c = T.base + v3{VOX * 0.5f + fx * VOX * 0.46f, yy * VOX, VOX * 0.5f + fz * VOX * 0.46f};
            DL.opaque[MESH_CUBE].push_back(mkInst(translate(c) * scale({0.13f, 0.13f, 0.13f}), ITEM_COLORS[IT_BERRY], 1, 0.9f, 0.2f, 0.15f, 0));
        }
        break;
    }
    default: break;
    }
}

static void drawResource(const Resource& r) {
    float s = r.scale;
    v3 p = r.pos;
    if (r.shake > 0) p.x += std::sin((float)gtime * 70) * 0.06f * r.shake / 0.2f;
    if (RES_DEFS[r.type].tree || r.type == RES_BERRY) { drawBlockTree(r, false); return; }
    if (false) {
        float t = (float)gtime, ph = r.pos.x * 0.13f + r.pos.z * 0.11f;
        float amp = (0.012f + 0.035f * g_wind) / std::max(0.8f, s);
        float ax = amp * std::sin(t * 1.7f + ph) + g_wind * 0.015f;
        float az = amp * 0.7f * std::sin(t * 1.3f + ph * 1.7f);
        g_pre = translate(p) * rotZ(ax) * rotX(az) * translate(-p);
        g_usePre = true;
    }
    switch (r.type) {
    case RES_PINE:
    case RES_SNOWPINE: {
        addO(MESH_CYL, segment(p, p + v3{0, 2.2f * s, 0}, 0.26f * s), {0.42f, 0.27f, 0.15f}, 0.1f);
        v3 g = r.type == RES_PINE ? v3{0.12f, 0.34f, 0.16f} : v3{0.1f, 0.26f, 0.2f};
        float ys[3] = {1.4f, 2.6f, 3.7f}, rs[3] = {1.6f, 1.2f, 0.8f}, hs[3] = {2.3f, 2.0f, 1.7f};
        for (int i = 0; i < 3; i++) {
            addO(MESH_CONE, translate(p + v3{0, ys[i] * s, 0}) * rotY(r.yaw + i) * scale(v3{rs[i], hs[i], rs[i]} * s), g * (1.0f + i * 0.1f), 0.25f);
            if (r.type == RES_SNOWPINE)
                addO(MESH_CONE, translate(p + v3{0, (ys[i] + hs[i] * 0.45f) * s, 0}) * rotY(r.yaw + i) * scale(v3{rs[i] * 0.56f, hs[i] * 0.56f, rs[i] * 0.56f} * s), {0.93f, 0.95f, 1.0f}, 0.5f, 0.1f);
        }
        break;
    }
    case RES_OAK: {
        addO(MESH_CYL, segment(p, p + v3{0, 2.8f * s, 0}, 0.33f * s), {0.45f, 0.3f, 0.17f}, 0.1f);
        v3 g{0.26f, 0.5f, 0.14f};
        addO(MESH_SPHERE, translate(p + v3{0, 3.6f * s, 0}) * scale(v3{1.9f, 1.55f, 1.9f} * s), g, 0.45f, 0.05f);
        v3 o1{std::cos(r.yaw) * 1.2f * s, 2.9f * s, std::sin(r.yaw) * 1.2f * s};
        addO(MESH_SPHERE, translate(p + o1) * scale(v3{1.1f, 1.0f, 1.1f} * s), g * 0.9f, 0.45f, 0.05f);
        break;
    }
    case RES_BIRCH: {
        addO(MESH_CYL, segment(p, p + v3{0, 3.4f * s, 0}, 0.2f * s), {0.9f, 0.9f, 0.85f}, 0.3f);
        for (int i = 0; i < 3; i++) {
            float a = r.yaw + i * 2.1f;
            v3 o{std::cos(a) * 0.5f * s, (3.0f + i * 0.55f) * s, std::sin(a) * 0.5f * s};
            addO(MESH_SPHERE, translate(p + o) * scale(v3{0.95f, 0.8f, 0.95f} * s), {0.6f, 0.72f, 0.22f}, 0.4f);
        }
        break;
    }
    case RES_REDWOOD: {
        addO(MESH_CYL, segment(p + v3{0, -0.5f, 0}, p + v3{0, 7.5f * s, 0}, 0.75f * s), {0.5f, 0.24f, 0.14f}, 0.1f);
        v3 g{0.1f, 0.28f, 0.12f};
        for (int i = 0; i < 4; i++)
            addO(MESH_CONE, translate(p + v3{0, (4.5f + i * 1.9f) * s, 0}) * rotY(r.yaw + i) * scale(v3{2.8f - i * 0.5f, 3.0f, 2.8f - i * 0.5f} * s), g * (1.0f + i * 0.08f), 0.2f);
        break;
    }
    case RES_PALM: {
        v3 a = p, dir = norm(v3{std::cos(r.yaw) * 0.35f, 1, std::sin(r.yaw) * 0.35f});
        for (int i = 0; i < 4; i++) {
            v3 b = a + dir * (1.2f * s);
            addO(MESH_CYL, segment(a, b, (0.22f - i * 0.02f) * s), {0.55f, 0.42f, 0.28f}, 0.15f);
            a = b;
            dir = norm(dir + v3{std::cos(r.yaw) * 0.12f, 0, std::sin(r.yaw) * 0.12f});
        }
        for (int i = 0; i < 7; i++) {
            float ang = r.yaw + i * 0.9f;
            v3 tip = a + v3{std::cos(ang) * 2.4f * s, -0.9f * s, std::sin(ang) * 2.4f * s};
            addO(MESH_CONE, segment(a, tip, 0.28f * s), {0.25f, 0.55f, 0.18f}, 0.35f);
        }
        addO(MESH_SPHERE, translate(a + v3{0, -0.2f, 0}) * scale(v3{0.25f, 0.25f, 0.25f} * s), {0.4f, 0.3f, 0.15f}, 0.4f);
        break;
    }
    case RES_CACTUS: {
        v3 g{0.25f, 0.5f, 0.25f};
        addO(MESH_CYL, segment(p, p + v3{0, 2.6f * s, 0}, 0.32f * s), g, 0.35f);
        addO(MESH_SPHERE, translate(p + v3{0, 2.6f * s, 0}) * scale(v3{0.32f, 0.32f, 0.32f} * s), g, 0.35f);
        for (int side = -1; side <= 1; side += 2) {
            v3 dir{std::cos(r.yaw) * side, 0, std::sin(r.yaw) * side};
            v3 a = p + v3{0, (1.1f + 0.3f * side) * s, 0}, b = a + dir * (0.8f * s);
            addO(MESH_CYL, segment(a, b, 0.18f * s), g, 0.35f);
            addO(MESH_CYL, segment(b, b + v3{0, 0.9f * s, 0}, 0.18f * s), g, 0.35f);
            addO(MESH_SPHERE, translate(b + v3{0, 0.9f * s, 0}) * scale(v3{0.18f, 0.18f, 0.18f} * s), g, 0.35f);
        }
        break;
    }
    case RES_BERRY: {
        addO(MESH_SPHERE, translate(p + v3{0, 0.55f * s, 0}) * scale(v3{0.9f, 0.7f, 0.9f} * s), {0.18f, 0.4f, 0.15f}, 0.35f);
        for (int i = 0; i < 7; i++) {
            float a = r.yaw + i * 0.9f, e = 0.2f + (i % 3) * 0.25f;
            v3 q = p + v3{std::cos(a) * std::cos(e) * 0.85f * s, (0.55f + std::sin(e) * 0.65f) * s, std::sin(a) * std::cos(e) * 0.85f * s};
            addO(MESH_SPHERE, translate(q) * scale(v3{0.11f, 0.11f, 0.11f} * s), ITEM_COLORS[IT_BERRY], 0.9f, 0.2f, 0.15f);
        }
        break;
    }
    case RES_ROCK:
        addO(MESH_ROCK, translate(p + v3{0, 0.5f * s, 0}) * rotY(r.yaw) * scale(v3{1.15f, 0.8f, 1.0f} * s), {0.55f, 0.53f, 0.5f}, 0.15f);
        break;
    case RES_COPPER:
    case RES_IRON:
    case RES_GOLD: {
        addO(MESH_ROCK, translate(p + v3{0, 0.45f * s, 0}) * rotY(r.yaw) * scale(v3{1.1f, 0.75f, 1.0f} * s), {0.36f, 0.34f, 0.33f}, 0.15f);
        v3 c = ITEM_COLORS[RES_DEFS[r.type].item];
        for (int k = 0; k < 4; k++) {
            float a = r.yaw + k * 1.7f;
            v3 q = p + v3{std::cos(a) * 0.55f * s, (0.5f + 0.25f * (k & 1)) * s, std::sin(a) * 0.55f * s};
            addO(MESH_OCTA, translate(q) * rotY(a) * rotZ(0.5f) * scale(v3{0.22f, 0.36f, 0.22f} * s), c, 0.95f, 0.65f, 0.05f);
        }
        break;
    }
    case RES_CRYSTAL:
    case RES_RUBY: {
        v3 c = ITEM_COLORS[RES_DEFS[r.type].item];
        for (int k = 0; k < 5; k++) {
            float a = r.yaw + k * 1.26f, tilt = k == 0 ? 0.0f : 0.45f;
            float h = (k == 0 ? 1.5f : 0.9f) * s;
            m4 M = translate(p + v3{std::cos(a) * 0.15f * s, 0.2f * s, std::sin(a) * 0.15f * s}) * rotY(-a) * rotZ(tilt) * translate({0, h * 0.5f, 0}) * scale(v3{0.28f * s, h * 0.6f, 0.28f * s});
            addO(MESH_OCTA, M, c, 1.0f, 0.45f, 0.35f);
        }
        break;
    }
    }
}

static void drawResourceSway(const Resource& r) {
    drawResource(r);
    g_usePre = false;
}

// Distant trees: a single cheap canopy shape.
static void drawTreeLOD(const Resource& r) {
    if (RES_DEFS[r.type].tree || r.type == RES_BERRY) { drawBlockTree(r, true); return; }
    float s = r.scale;
    v3 p = r.pos;
    switch (r.type) {
    case RES_PINE: case RES_SNOWPINE: case RES_REDWOOD: {
        float k = r.type == RES_REDWOOD ? 2.4f : 1.0f;
        addO(MESH_CONE, translate(p + v3{0, 0.5f * s * k, 0}) * scale(v3{1.5f, 5.0f, 1.5f} * (s * k)), r.type == RES_SNOWPINE ? v3{0.5f, 0.6f, 0.62f} : v3{0.12f, 0.32f, 0.15f}, 0.2f);
        break;
    }
    case RES_OAK: case RES_BIRCH:
        addO(MESH_SPHERE, translate(p + v3{0, 3.4f * s, 0}) * scale(v3{1.9f, 1.8f, 1.9f} * s), r.type == RES_OAK ? v3{0.26f, 0.5f, 0.14f} : v3{0.6f, 0.72f, 0.22f}, 0.3f);
        break;
    default: drawResourceSway(r); break;
    }
}

// Plants are Minecraft-style crossed sprites: two vertical cut-out quads through the block cell (no shadows).
int decorTile(const Decor& d) {
    switch (d.type) {
    case DEC_GRASS: return TL_TALLGRASS;
    case DEC_SHRUB: return TL_BUSH;
    case DEC_REED: return TL_REED;
    case DEC_FLOWER: {
        static const v3 FC[6] = {{1.0f, 0.95f, 0.3f}, {0.95f, 0.3f, 0.35f}, {0.7f, 0.45f, 1.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 0.55f, 0.15f}, {0.4f, 0.6f, 1.0f}};
        int best = 0;
        float bd = 1e9f;
        for (int i = 0; i < 6; i++) { v3 e = FC[i] - d.col; float dd = dot(e, e); if (dd < bd) { bd = dd; best = i; } }
        return TL_FLOWER_YELLOW + best;
    }
    default: return -1;
    }
}
static void drawDecor(const Decor& d) {
    float s = d.scale;
    v3 p = d.pos;
    if (d.type == DEC_PEBBLE) {
        addO(MESH_ROCK, translate(p + v3{0, 0.05f, 0}) * rotY(d.yaw) * scale(v3{0.3f, 0.2f, 0.25f} * s), d.col, 0.2f);
        return;
    }
    int tl = decorTile(d);
    float hw = VOX * 0.45f * (d.type == DEC_GRASS ? 0.75f + 0.25f * s : d.type == DEC_REED ? 1.1f : 0.8f + 0.15f * s);
    v3 tint = d.type == DEC_FLOWER || d.type == DEC_REED ? v3{1, 1, 1} : d.col * 1.25f;
    float sway = std::sin((float)gtime * (1.5f + 1.5f * g_wind) + p.x * 0.3f + p.z * 0.2f) * (0.02f + 0.08f * g_wind);
    for (int k = 0; k < 2; k++) {
        m4 M = translate(p + v3{0, hw, 0}) * rotY(PI * 0.25f + k * PI * 0.5f) * rotZ(sway) * rotX(-PI * 0.5f) * scale({hw, 1, hw});
        DL.opaque[MESH_QUAD].push_back(mkInst(M, tint, 1, 0.15f, 0, 0, 100.0f + tl));
    }
}

static void drawPiece(const Piece& pc, bool ghostMode, bool valid) {
    const PieceDef& def = PIECES[pc.def];
    v3 o = pieceOrigin(pc);
    std::vector<Box> bx;
    pieceBoxes(pc, bx);
    if (ghostMode) {
        v3 c = valid ? v3{0.3f, 1.0f, 0.4f} : v3{1.0f, 0.25f, 0.2f};
        for (auto& b : bx) boxB(b, c, 0.35f, 0.6f);
        return;
    }
    switch (def.shape) {
    case SH_FLOOR:
    case SH_WALL:
    case SH_BLOCK:
    case SH_VOXEL:
    case SH_STAIRS:
    case SH_SLAB:
        for (auto& b : bx) boxT(b, def.color, def.tile, 0.15f);
        break;
    case SH_WORKBENCH:
        boxO({o + v3{0.2f, 0.85f, 0.5f}, o + v3{1.8f, 1.0f, 1.5f}}, def.color, 0.2f);
        for (int i = 0; i < 4; i++) {
            float x = (i & 1) ? 1.6f : 0.3f, z = (i & 2) ? 1.35f : 0.6f;
            boxO({o + v3{x - 0.08f, 0, z - 0.08f}, o + v3{x + 0.08f, 0.85f, z + 0.08f}}, def.color * 0.8f);
        }
        boxO({o + v3{0.5f, 1.0f, 0.8f}, o + v3{0.9f, 1.1f, 1.0f}}, {0.6f, 0.6f, 0.65f}, 0.8f, 0.4f);
        break;
    case SH_FORGE:
        boxO({o + v3{0.2f, 0, 0.2f}, o + v3{1.8f, 1.2f, 1.8f}}, def.color, 0.2f);
        boxO({o + v3{0.45f, 1.2f, 0.45f}, o + v3{1.55f, 1.4f, 1.55f}}, {1.0f, 0.45f, 0.1f}, 0.5f, 0, 2.5f);
        addO(MESH_CYL, segment(o + v3{1.5f, 1.2f, 1.5f}, o + v3{1.5f, 2.8f, 1.5f}, 0.18f), def.color * 0.8f, 0.2f);
        break;
    case SH_ANVIL: {
        boxO({o + v3{0.4f, 0, 0.4f}, o + v3{1.6f, 0.9f, 1.6f}}, def.color, 0.6f, 0.3f);
        boxO({o + v3{0.3f, 0.9f, 0.6f}, o + v3{1.7f, 1.1f, 1.4f}}, {0.35f, 0.33f, 0.4f}, 0.8f, 0.5f);
        float t = (float)gtime;
        addO(MESH_OCTA, translate(o + v3{1, 1.7f + std::sin(t * 2) * 0.1f, 1}) * rotY(t) * scale({0.25f, 0.4f, 0.25f}), {0.8f, 0.4f, 1.0f}, 1.0f, 0.4f, 1.5f);
        break;
    }
    case SH_DOOR: {
        Piece q = pc;
        q.open = 0;
        bx.clear();
        if (pc.open) q.rot = (uint8_t)((pc.rot + 3) & 3);  // swung open against the hinge side
        pieceBoxes(q, bx);
        if (bx.empty()) break;
        Box b = bx[0];
        v3 frame = def.color * 0.75f;
        bool alongX = (b.mx.x - b.mn.x) > (b.mx.z - b.mn.z);
        // panel
        Box panel = b;
        if (alongX) { panel.mn.x += 0.12f; panel.mx.x -= 0.12f; } else { panel.mn.z += 0.12f; panel.mx.z -= 0.12f; }
        panel.mx.y -= 0.1f;
        boxO(panel, def.color, 0.25f);
        // planks / bands
        for (int k = 0; k < 2; k++) {
            Box band = panel;
            band.mn.y = panel.mn.y + 0.45f + k * 0.9f;
            band.mx.y = band.mn.y + 0.1f;
            band.mn = band.mn - v3{alongX ? 0 : 0.02f, 0, alongX ? 0.02f : 0};
            band.mx = band.mx + v3{alongX ? 0 : 0.02f, 0, alongX ? 0.02f : 0};
            boxO(band, frame, 0.3f);
        }
        v3 hc = (panel.mn + panel.mx) * 0.5f;
        v3 handle = alongX ? v3{panel.mx.x - 0.25f, hc.y, hc.z} : v3{hc.x, hc.y, panel.mx.z - 0.25f};
        float out = 0.16f;
        addO(MESH_SPHERE, translate(handle + v3{alongX ? 0 : out, 0, alongX ? out : 0}) * scale({0.06f, 0.06f, 0.06f}), {1.0f, 0.8f, 0.3f}, 0.95f, 0.6f);
        addO(MESH_SPHERE, translate(handle - v3{alongX ? 0 : out, 0, alongX ? out : 0}) * scale({0.06f, 0.06f, 0.06f}), {1.0f, 0.8f, 0.3f}, 0.95f, 0.6f);
        break;
    }
    case SH_CAMPFIRE: {
        v3 c = o + v3{1, 0, 1};
        float t = (float)gtime;
        for (int i = 0; i < 8; i++) {
            float a = i * PI / 4;
            addO(MESH_ROCK, translate(c + v3{std::cos(a) * 0.75f, 0.1f, std::sin(a) * 0.75f}) * rotY(a) * scale({0.2f, 0.15f, 0.18f}), {0.45f, 0.43f, 0.4f}, 0.2f);
        }
        for (int i = 0; i < 3; i++) {
            float a = i * 2.1f;
            addO(MESH_CYL, segment(c + v3{std::cos(a) * 0.5f, 0.05f, std::sin(a) * 0.5f}, c + v3{0, 0.45f, 0}, 0.07f), {0.35f, 0.22f, 0.12f}, 0.1f);
        }
        for (int i = 0; i < 4; i++) {
            float fl = 0.7f + 0.3f * std::sin(t * (9 + i * 2.3f) + i);
            float a = i * 1.7f + t * 0.5f;
            v3 b = c + v3{std::cos(a) * 0.12f, 0.15f, std::sin(a) * 0.12f};
            addB(MESH_CONE, translate(b) * scale(v3{0.22f, 0.9f * fl, 0.22f} * (1.0f - i * 0.15f)), i == 0 ? v3{1.0f, 0.85f, 0.4f} : v3{1.0f, 0.45f, 0.1f}, 0.8f, 0, 0, 4.0f);
        }
        addB(MESH_SPHERE, translate(c + v3{0, 0.7f, 0}) * scale({0.9f, 0.8f, 0.9f}), {1.0f, 0.45f, 0.12f}, 0.05f + 0.02f * std::sin(t * 7), 0, 0, 2.0f);
        break;
    }
    case SH_FURNACE: {
        static const v3 FR4[4] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}};
        v3 f = FR4[pc.rot & 3], r = cross(v3{0, 1, 0}, f);
        auto it = furnaces.find(chestKey(pc));
        bool lit = it != furnaces.end() && it->second.burn > 0;
        float glow = lit ? 0.35f + 0.1f * std::sin((float)gtime * 9.0f) : 0.0f;
        DL.opaque[MESH_CUBE].push_back(mkInst(basis(r, {0, 1, 0}, f, o + v3{1, 1, 1}), def.color, 1, 0.2f, 0, glow, 10.0f + TL_FURNACE_SIDE));
        if (lit && rng.f() < 0.08f) parts.push_back({o + v3{1, 2.1f, 1}, v3{0, 1.2f, 0}, {0.35f, 0.33f, 0.32f}, 1.5f, 1.5f, 0.12f, false, 0.0f});  // smoke
        break;
    }
    case SH_TORCH: {
        v3 base, top;
        if (pc.rot >= 4) { base = o + v3{1, 0, 1}; top = base + v3{0, 1.05f, 0}; }
        else {
            v3 n = wallNormal(pc.rot);
            base = o + v3{1, 0.55f, 1} - n * 0.95f;
            top = base + v3{0, 0.85f, 0} + n * 0.38f;  // leaning out from the wall
        }
        addO(MESH_CYL, segment(base, top, 0.07f), {0.45f, 0.3f, 0.16f}, 0.15f);
        float fl = 0.85f + 0.15f * std::sin((float)gtime * 13.0f + o.x + o.z);
        addO(MESH_CUBE, translate(top + v3{0, 0.09f, 0}) * scale(v3{0.1f, 0.13f, 0.1f} * fl), {1.0f, 0.75f, 0.3f}, 0.2f, 0, 4.0f);
        addB(MESH_SPHERE, translate(top + v3{0, 0.12f, 0}) * scale({0.35f, 0.35f, 0.35f}), {1.0f, 0.65f, 0.25f}, 0.1f, 0, 0, 2.5f);
        break;
    }
    case SH_LADDER:
        for (auto& b : bx) boxT(b, def.color, TL_LADDER, 0.15f);
        break;
    case SH_PIPE: {  // a glass-and-iron node with arms toward joined pipes and containers
        v3 c = o + v3{1, 1, 1};
        boxO({c - v3{0.32f, 0.32f, 0.32f}, c + v3{0.32f, 0.32f, 0.32f}}, def.color, 0.9f, 0.4f);
        static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (auto& d : D) {
            int j = pieceAtCell(pc.x + d[0], pc.y + d[1], pc.z + d[2]);
            if (j < 0) continue;
            int sh = PIECES[pieces[j].def].shape;
            bool joins = sh == SH_PIPE || sh == SH_SORTER || sh == SH_CHEST || sh == SH_FURNACE || sh == SH_CRAFTER || machineSlots(sh) > 0;
            if (!joins) continue;
            v3 dv{(float)d[0], (float)d[1], (float)d[2]}, a = c, b2 = c + dv * 1.0f;
            v3 w{d[0] ? 0.0f : 0.2f, d[1] ? 0.0f : 0.2f, d[2] ? 0.0f : 0.2f};
            boxO({v3{std::min(a.x, b2.x), std::min(a.y, b2.y), std::min(a.z, b2.z)} - w, v3{std::max(a.x, b2.x), std::max(a.y, b2.y), std::max(a.z, b2.z)} + w}, def.color * 0.85f, 0.9f, 0.4f);
        }
        break;
    }
    case SH_SORTER: {
        boxT({o + v3{0.15f, 0.15f, 0.15f}, o + v3{1.85f, 1.85f, 1.85f}}, def.color, TL_IRON_BLOCK, 0.6f);
        // show the first filter item on top
        auto it = chests.find(chestKey(pc));
        if (it != chests.end())
            for (auto& sl : it->second)
                if (sl.item >= 0) {
                    int tl = itemTile(sl.item);
                    DL.opaque[MESH_CUBE].push_back(mkInst(translate(o + v3{1, 2.1f, 1}) * rotY((float)gtime) * scale({0.25f, 0.25f, 0.25f}), itemColor(sl.item), 1, 0.4f, 0.1f, 0.2f, tl >= 0 ? 100.0f + tl : 0.0f));
                    break;
                }
        break;
    }
    case SH_CRAFTER: {
        v3 f = wallNormal(pc.rot), r = cross(v3{0, 1, 0}, f);
        auto pl = powerLevel.find(chestKey(pc));
        float glow = pl != powerLevel.end() && pl->second > 0 ? 0.12f : 0.0f;
        DL.opaque[MESH_CUBE].push_back(mkInst(basis(r, {0, 1, 0}, f, o + v3{1, 1, 1}), def.color, 1, 0.5f, 0.15f, glow, 10.0f + TL_IRON_BLOCK));
        for (int i = 0; i < 3; i++)  // a crafting grid on top
            for (int k = 0; k < 3; k++)
                boxO({o + v3{0.2f + i * 0.55f, 2.0f, 0.2f + k * 0.55f}, o + v3{0.65f + i * 0.55f, 2.05f, 0.65f + k * 0.55f}}, {0.35f, 0.28f, 0.2f}, 0.1f);
        v3 c = o + v3{1, 1, 1} + f * 1.0f;  // output chute
        boxO({c - v3{0.3f, 0.3f, 0.3f}, c + v3{0.3f, 0.3f, 0.3f}} , def.color * 0.7f, 0.5f, 0.2f);
        break;
    }
    case SH_FENCE: case SH_STONEWALL: {
        bool wall = def.shape == SH_STONEWALL;
        float pw = wall ? 0.5f : 0.25f, ph = wall ? 2.1f : 2.0f;
        boxT({o + v3{1 - pw, 0, 1 - pw}, o + v3{1 + pw, ph, 1 + pw}}, def.color, def.tile, 0.15f);
        static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& d : D) {
            if (!fenceConnects(pc, d[0], d[1])) continue;
            v3 a = o + v3{1, 0, 1}, b2 = a + v3{(float)d[0], 0, (float)d[1]};
            auto arm = [&](float y0, float y1, float w) {
                float sx = d[0] ? 0 : w, sz = d[1] ? 0 : w;
                boxT({v3{std::min(a.x, b2.x) - sx, a.y + y0, std::min(a.z, b2.z) - sz}, v3{std::max(a.x, b2.x) + sx, a.y + y1, std::max(a.z, b2.z) + sz}}, def.color, def.tile, 0.15f);
            };
            if (wall) arm(0, 1.75f, 0.38f);
            else { arm(0.55f, 0.8f, 0.1f); arm(1.3f, 1.55f, 0.1f); }  // two rails
        }
        break;
    }
    case SH_FRAME: {  // wooden border, backing and the item it shows
        v3 n = wallNormal(pc.rot);
        if (bx.empty()) break;
        Box b = bx[0];
        boxO(b, def.color * 0.7f, 0.2f);
        v3 c = (b.mn + b.mx) * 0.5f + n * 0.1f;
        auto it = chests.find(chestKey(pc));
        if (it != chests.end() && !it->second.empty() && isDocItem(it->second[0].item)) {  // a pinned page, or a book on its peg
            bool book = docKindOf(it->second[0].item) == pot::BOOK;
            v3 u = std::fabs(n.x) > 0.5f ? v3{0, 0, 1} : v3{1, 0, 0};
            v3 pc0 = (b.mn + b.mx) * 0.5f + n * (book ? 0.2f : 0.08f);
            v3 he = u * (book ? 0.42f : 0.5f) + v3{0, book ? 0.55f : 0.62f, 0} + n * (book ? 0.15f : 0.015f);
            v3 a = pc0 - he, bb = pc0 + he;
            Box pg{v3{std::min(a.x, bb.x), std::min(a.y, bb.y), std::min(a.z, bb.z)}, v3{std::max(a.x, bb.x), std::max(a.y, bb.y), std::max(a.z, bb.z)}};
            boxO(pg, book ? v3{0.42f, 0.24f, 0.18f} : v3{0.92f, 0.89f, 0.8f}, 0.1f);
            if (!book)
                for (int l = 0; l < 5; l++) {  // lines of writing
                    v3 lc = pc0 + n * 0.02f + v3{0, 0.4f - l * 0.2f, 0};
                    v3 lh = u * (l == 0 ? 0.25f : 0.38f) + v3{0, 0.025f, 0} + n * 0.01f;
                    v3 la = lc - lh, lb = lc + lh;
                    boxO({v3{std::min(la.x, lb.x), std::min(la.y, lb.y), std::min(la.z, lb.z)}, v3{std::max(la.x, lb.x), std::max(la.y, lb.y), std::max(la.z, lb.z)}}, {0.3f, 0.26f, 0.22f}, 0.05f);
                }
        } else if (it != chests.end() && !it->second.empty() && it->second[0].item >= 0) {
            int id = it->second[0].item, tl = itemTile(id);
            m4 M = translate(c + n * 0.15f) * rotY((float)gtime * 0.0f + (n.x != 0 ? PI * 0.5f : 0)) * scale({0.35f, 0.35f, 0.35f});
            DL.opaque[MESH_CUBE].push_back(mkInst(M, itemColor(id), 1, 0.4f, 0.1f, tl >= 0 ? 0.0f : 0.2f, tl >= 0 ? 100.0f + tl : 0.0f));
        }
        break;
    }
    case SH_CANVAS: {  // a little procedural landscape painting, different on every wall
        v3 n = wallNormal(pc.rot);
        if (bx.empty()) break;
        Box b = bx[0];
        boxO(b, {0.45f, 0.3f, 0.16f}, 0.2f);  // frame
        uint32_t seed = hash3(pc.x, pc.y * 7 + 3, pc.z);
        auto rnd = [&](int k) { return ((hash3((int)seed, k, 91) & 1023) / 1023.0f); };
        v3 sky = lerp3(v3{0.35f, 0.55f, 0.95f}, v3{0.95f, 0.55f, 0.35f}, rnd(1)), ground = lerp3(v3{0.25f, 0.55f, 0.2f}, v3{0.75f, 0.65f, 0.35f}, rnd(2));
        float hill = 0.35f + 0.25f * rnd(3), sunX = 0.2f + 0.6f * rnd(4);
        v3 u = std::fabs(n.x) > 0.5f ? v3{0, 0, 1} : v3{1, 0, 0};  // across the wall
        v3 c0 = (b.mn + b.mx) * 0.5f + n * 0.13f;
        const int G = 8;
        float w = 1.5f, cell = w / G;
        for (int j = 0; j < G; j++)
            for (int i = 0; i < G; i++) {
                float fx = (i + 0.5f) / G, fy = 1.0f - (j + 0.5f) / G;
                float h = hill + 0.12f * std::sin(fx * 6.0f + rnd(5) * 6.0f);
                float sd = (fx - sunX) * (fx - sunX) + (fy - 0.78f) * (fy - 0.78f);
                v3 col = fy < h ? ground * (0.75f + 0.5f * fy) : sd < 0.012f ? v3{1.0f, 0.92f, 0.6f} : lerp3(sky, v3{1, 1, 1}, fy * 0.3f);
                v3 p = c0 + u * ((fx - 0.5f) * w) + v3{0, (fy - 0.5f) * w, 0};
                v3 he = u * (cell * 0.5f) + v3{0, cell * 0.5f, 0} + n * 0.01f;
                v3 a = p - he, bb = p + he;
                boxO({v3{std::min(a.x, bb.x), std::min(a.y, bb.y), std::min(a.z, bb.z)}, v3{std::max(a.x, bb.x), std::max(a.y, bb.y), std::max(a.z, bb.z)}}, col, 0.1f);
            }
        break;
    }
    case SH_SAPLING: {
        static const v3 C[4] = {{0.3f, 0.55f, 0.18f}, {0.55f, 0.7f, 0.25f}, {0.16f, 0.4f, 0.2f}, {0.3f, 0.62f, 0.22f}};
        auto it = saplingAge.find(chestKey(pc));
        float grow = 0.75f + 0.25f * std::min(1.0f, (it != saplingAge.end() ? it->second : 0) / 90.0f);
        float hw = VOX * 0.4f * grow;
        for (int k = 0; k < 2; k++) {
            m4 M = translate(o + v3{1, hw, 1}) * rotY(PI * 0.25f + k * PI * 0.5f) * rotX(-PI * 0.5f) * scale({hw, 1, hw});
            DL.opaque[MESH_QUAD].push_back(mkInst(M, C[pc.rot & 3] * 1.2f, 1, 0.15f, 0, 0, 100.0f + TL_SAPLING));
        }
        break;
    }
    case SH_WIRE: {  // a copper strip, with arms toward touching conductors; glows when the network has power
        auto it = powerLevel.find(chestKey(pc));
        float pw = it != powerLevel.end() ? it->second : 0.0f;
        v3 col = pw > 0 ? v3{1.0f, 0.55f, 0.25f} : v3{0.6f, 0.36f, 0.2f};
        float em = pw > 0 ? 0.6f + 0.3f * std::sin((float)gtime * 6.0f + o.x + o.z) : 0.0f;
        boxO({o + v3{0.75f, 0, 0.75f}, o + v3{1.25f, 0.14f, 1.25f}}, col, 0.7f, 0.3f, em);
        static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& d : D) {
            int j = pieceAtCell(pc.x + d[0], pc.y, pc.z + d[1]);
            if (j < 0 || !isConductor(PIECES[pieces[j].def].shape)) continue;
            v3 a = o + v3{1, 0, 1}, b = a + v3{(float)d[0], 0, (float)d[1]};
            boxO({v3{std::min(a.x, b.x) - 0.12f, a.y, std::min(a.z, b.z) - 0.12f}, v3{std::max(a.x, b.x) + 0.12f, a.y + 0.1f, std::max(a.z, b.z) + 0.12f}}, col, 0.7f, 0.3f, em);
        }
        break;
    }
    case SH_GENERATOR: case SH_SOLAR: case SH_MINER: case SH_PLACER: case SH_QUARRY: {
        v3 f = wallNormal(pc.rot), r = cross(v3{0, 1, 0}, f);
        auto it = powerLevel.find(chestKey(pc));
        float pw = it != powerLevel.end() ? it->second : 0.0f;
        float glow = pw > 0 ? 0.15f + 0.1f * std::sin((float)gtime * 5.0f + o.x) : 0.0f;
        DL.opaque[MESH_CUBE].push_back(mkInst(basis(r, {0, 1, 0}, f, o + v3{1, 1, 1}), def.color, 1, 0.5f, 0.15f, glow, 10.0f + def.tile));
        break;
    }
    case SH_TURRET: {  // laser turret: an iron pedestal, a brass swivel and a crystal-lensed barrel that tracks its target
        int64_t k = chestKey(pc);
        auto it = powerLevel.find(k);
        float pw = it != powerLevel.end() ? it->second : 0.0f;
        auto ai = g_turretAim.find(k);
        v3 aim = ai != g_turretAim.end() ? ai->second : v3{0, 0, -1};
        v3 iron{0.24f, 0.23f, 0.22f}, brass{0.62f, 0.45f, 0.2f};
        boxT({o + v3{0.2f, 0, 0.2f}, o + v3{1.8f, 0.35f, 1.8f}}, def.color, TL_IRON_BLOCK, 0.4f);
        boxO({o + v3{0.6f, 0.35f, 0.6f}, o + v3{1.4f, 1.1f, 1.4f}}, iron, 0.4f, 0.3f);
        v3 head = o + v3{1, 1.55f, 1};
        float yaw = std::atan2(aim.x, aim.z), pitch = std::asin(clampf(aim.y, -0.9f, 0.9f));
        m4 H = translate(head) * rotY(yaw) * rotX(-pitch);
        addO(MESH_CUBE, H * scale({0.42f, 0.32f, 0.42f}), brass, 0.6f, 0.5f);
        addO(MESH_CUBE, H * translate({0, 0, 0.55f}) * scale({0.12f, 0.12f, 0.4f}), iron, 0.5f, 0.4f);
        addO(MESH_CUBE, H * translate({0, 0, 0.98f}) * scale({0.15f, 0.15f, 0.05f}), {0.56f, 0.86f, 0.88f}, 0.9f, 0.3f, pw > 0 ? 2.0f : 0.2f);
        addO(MESH_CUBE, H * translate({0, 0.36f, -0.1f}) * scale({0.08f, 0.06f, 0.2f}), {0.56f, 0.86f, 0.88f}, 0.9f, 0.3f, pw > 0 ? 1.0f : 0.1f);
        break;
    }
    case SH_BPCORNER: {  // blueprint corner: a little brass stand with a blue crystal marker and three axis arms
        v3 brass{0.62f, 0.45f, 0.2f}, blue{0.35f, 0.55f, 0.75f};
        boxO({o + v3{0.7f, 0, 0.7f}, o + v3{1.3f, 0.12f, 1.3f}}, brass, 0.6f, 0.5f);
        addO(MESH_CUBE, translate(o + v3{1, 0.55f, 1}) * rotY((float)gtime * 0.8f) * rotX(0.6f) * rotZ(0.6f) * scale({0.2f, 0.2f, 0.2f}), blue, 0.9f, 0.3f, 1.2f);
        boxO({o + v3{1, 0.1f, 0.96f}, o + v3{1.8f, 0.16f, 1.04f}}, {0.75f, 0.3f, 0.25f}, 0.4f);   // x
        boxO({o + v3{0.96f, 0.1f, 1}, o + v3{1.04f, 0.16f, 1.8f}}, {0.3f, 0.45f, 0.75f}, 0.4f);   // z
        boxO({o + v3{0.96f, 0.1f, 0.96f}, o + v3{1.04f, 0.95f, 1.04f}}, {0.45f, 0.65f, 0.3f}, 0.4f);  // y
        break;
    }
    case SH_BUILDER: case SH_CONSTRUCTOR: case SH_COLLECTOR: case SH_CLEARER: {
        // brass body; the front tells them apart: a blue blueprint screen, a placing arm, a crystal funnel, a saw
        v3 f = wallNormal(pc.rot), r = cross(v3{0, 1, 0}, f);
        auto it = powerLevel.find(chestKey(pc));
        float pw = it != powerLevel.end() ? it->second : 0.0f;
        DL.opaque[MESH_CUBE].push_back(mkInst(basis(r, {0, 1, 0}, f, o + v3{1, 1, 1}) * scale({0.92f, 0.95f, 0.92f}), def.color, 1, 0.5f, 0.15f, 0, 10.0f + TL_GEN_SIDE));
        m4 F = basis(r, {0, 1, 0}, f, o + v3{1, 1, 1} + f * 0.94f);
        v3 iron{0.24f, 0.23f, 0.22f}, copper{0.7f, 0.38f, 0.2f};
        if (def.shape == SH_BUILDER) {
            addO(MESH_CUBE, F * scale({0.6f, 0.5f, 0.03f}), {0.2f, 0.32f, 0.5f}, 0.9f, 0.2f, pw > 0 ? 0.6f : 0.0f);
            for (int g = -2; g <= 2; g++) {
                addO(MESH_CUBE, F * translate({g * 0.22f, 0, 0.03f}) * scale({0.01f, 0.48f, 0.01f}), {0.75f, 0.85f, 0.95f}, 0.9f, 0.2f, pw > 0 ? 1.0f : 0.2f);
                addO(MESH_CUBE, F * translate({0, g * 0.18f, 0.03f}) * scale({0.58f, 0.01f, 0.01f}), {0.75f, 0.85f, 0.95f}, 0.9f, 0.2f, pw > 0 ? 1.0f : 0.2f);
            }
        } else if (def.shape == SH_CONSTRUCTOR) {
            float reach = 0.15f + 0.15f * (0.5f + 0.5f * std::sin((float)gtime * 3.0f)) * (pw > 0 ? 1.0f : 0.0f);
            addO(MESH_CUBE, F * translate({0, 0, reach}) * scale({0.12f, 0.12f, reach}), iron, 0.4f, 0.3f);
            addO(MESH_CUBE, F * translate({0, 0, reach * 2}) * scale({0.4f, 0.4f, 0.06f}), copper, 0.6f, 0.5f);
        } else if (def.shape == SH_COLLECTOR) {
            for (int ring = 0; ring < 3; ring++)
                addO(MESH_CUBE, F * translate({0, 0, 0.04f + ring * 0.08f}) * scale({0.55f - ring * 0.14f, 0.55f - ring * 0.14f, 0.04f}), ring == 2 ? v3{0.56f, 0.82f, 0.85f} : copper, 0.7f, 0.4f, ring == 2 && pw > 0 ? 1.5f : 0.0f);
        } else {  // clearer: a spinning toothed saw
            float spin = (float)gtime * 6.0f * pw;
            for (int tth = 0; tth < 8; tth++)
                addO(MESH_CUBE, F * translate({0, 0, 0.08f}) * rotZ(spin + tth * PI / 4) * translate({0.42f, 0, 0}) * scale({0.12f, 0.05f, 0.04f}), {0.75f, 0.72f, 0.68f}, 0.8f, 0.6f);
            addO(MESH_CUBE, F * translate({0, 0, 0.06f}) * rotZ(spin) * scale({0.35f, 0.35f, 0.04f}), iron, 0.6f, 0.5f);
        }
        break;
    }
    case SH_FISHER: {  // fishing machine: a brass body with a little crane arm reaching over the water, a line and a bobber
        v3 f = wallNormal(pc.rot), r = cross(v3{0, 1, 0}, f);
        int64_t k = chestKey(pc);
        auto it = powerLevel.find(k);
        float pw = it != powerLevel.end() ? it->second : 0.0f;
        DL.opaque[MESH_CUBE].push_back(mkInst(basis(r, {0, 1, 0}, f, o + v3{1, 0.7f, 1}) * scale({0.85f, 0.7f, 0.85f}), def.color, 1, 0.5f, 0.15f, 0, 10.0f + TL_GEN_SIDE));
        v3 iron{0.24f, 0.23f, 0.22f}, wood{0.5f, 0.34f, 0.2f};
        m4 B = basis(r, {0, 1, 0}, f, o + v3{1, 1.4f, 1});
        addO(MESH_CUBE, B * translate({0, 0.35f, 0}) * scale({0.08f, 0.35f, 0.08f}), iron, 0.4f, 0.3f);           // mast
        addO(MESH_CUBE, B * translate({0, 0.72f, 1.1f}) * scale({0.06f, 0.06f, 1.2f}), wood, 0.2f);              // arm out over the water
        float bob = std::sin((float)gtime * 2.5f + o.x) * 0.06f * (pw > 0 ? 1.0f : 0.0f);
        v3 tip = o + v3{1, 2.12f, 1} + f * 2.25f, bob3 = o + v3{1, 0.15f + bob, 1} + f * 2.25f;
        addO(MESH_CYL, segment(tip, bob3 + v3{0, 0.1f, 0}, 0.008f), {0.85f, 0.82f, 0.74f}, 0.3f);
        addO(MESH_CUBE, translate(bob3 + v3{0, 0.06f, 0}) * scale({0.09f, 0.06f, 0.09f}), {0.9f, 0.86f, 0.76f}, 0.5f);
        addO(MESH_CUBE, translate(bob3 - v3{0, 0.05f, 0}) * scale({0.09f, 0.06f, 0.09f}), {0.72f, 0.2f, 0.14f}, 0.5f);
        break;
    }
    case SH_HARVESTER: {  // harvester: a brass-and-iron body with a copper reel on the front that turns while it works
        v3 f = wallNormal(pc.rot), r = cross(v3{0, 1, 0}, f);
        auto it = powerLevel.find(chestKey(pc));
        float pw = it != powerLevel.end() ? it->second : 0.0f;
        DL.opaque[MESH_CUBE].push_back(mkInst(basis(r, {0, 1, 0}, f, o + v3{1, 0.85f, 1}) * scale({0.92f, 0.85f, 0.85f}), def.color, 1, 0.5f, 0.15f, 0, 10.0f + TL_GEN_SIDE));
        v3 copper{0.7f, 0.38f, 0.2f}, iron{0.24f, 0.23f, 0.22f};
        m4 Fr = basis(r, {0, 1, 0}, f, o + v3{1, 0.7f, 1} + f * 1.05f);
        addO(MESH_CUBE, Fr * scale({0.95f, 0.06f, 0.06f}), iron, 0.4f, 0.3f);  // the reel's axle
        float spin = (float)gtime * 4.0f * pw;
        for (int k = 0; k < 4; k++) {
            float a = spin + k * PI / 2;
            addO(MESH_CUBE, Fr * translate({0, std::sin(a) * 0.32f, std::cos(a) * 0.32f}) * scale({0.9f, 0.04f, 0.04f}), copper, 0.6f, 0.5f);
        }
        for (int s2 = -1; s2 <= 1; s2 += 2) addO(MESH_CUBE, Fr * translate({s2 * 0.95f, 0, -0.1f}) * scale({0.05f, 0.4f, 0.3f}), iron, 0.4f, 0.3f);
        break;
    }
    case SH_CROP: {  // wheat: furrowed soil and a 3x3 patch of stalks that grow taller and turn gold, with ears when ripe
        int st = pc.rot & 3;
        float hgt = 0.35f + 0.4f * st;
        v3 green{0.36f, 0.52f, 0.2f}, gold{0.82f, 0.66f, 0.3f};
        v3 col = st == 3 ? gold : lerp3(v3{0.3f, 0.5f, 0.18f}, v3{0.55f, 0.6f, 0.25f}, st / 3.0f);
        for (int r2 = 0; r2 < 3; r2++)
            boxO({o + v3{0.1f, 0.005f, 0.2f + r2 * 0.6f}, o + v3{1.9f, 0.04f, 0.45f + r2 * 0.6f}}, v3{0.22f, 0.15f, 0.09f}, 0.1f);
        float sway = std::sin((float)gtime * 1.6f + o.x * 0.3f + o.z * 0.2f) * 0.06f;
        for (int k = 0; k < 9; k++) {
            float x = 0.35f + (k % 3) * 0.65f + (hash3(pc.x, k, pc.z) % 10) * 0.012f, z = 0.32f + (k / 3) * 0.6f;
            float hh = hgt * (0.85f + (hash3(pc.z, k, pc.x) % 10) * 0.03f);
            m4 S = translate(o + v3{x, 0, z}) * rotZ(sway) * rotX(sway * 0.7f);
            addO(MESH_CUBE, S * translate({0, hh * 0.5f, 0}) * scale({0.035f, hh * 0.5f, 0.035f}), st == 3 ? gold * 0.85f : col, 0.15f);
            addO(MESH_CUBE, S * translate({0.07f, hh * 0.35f, 0}) * rotZ(-0.5f) * scale({0.06f, 0.015f, 0.02f}), col * 0.9f, 0.15f);  // a leaf
            if (st == 3) addO(MESH_CUBE, S * translate({0, hh + 0.12f, 0}) * scale({0.06f, 0.14f, 0.06f}), gold, 0.25f);  // the ear
        }
        break;
    }
    case SH_CRATE: {  // a plank crate with dark iron corner bands and a brass label plate on each side
        v3 iron{0.24f, 0.23f, 0.22f}, brass{0.62f, 0.45f, 0.2f};
        boxT({o + v3{0.06f, 0, 0.06f}, o + v3{1.94f, 1.9f, 1.94f}}, def.color, TL_PLANKS, 0.2f);
        for (int k = 0; k < 4; k++) {
            float x = (k & 1) ? 1.8f : 0.0f, z = (k & 2) ? 1.8f : 0.0f;
            boxO({o + v3{x, 0, z}, o + v3{x + 0.2f, 1.92f, z + 0.2f}}, iron, 0.4f, 0.3f);
        }
        boxO({o + v3{0.0f, 1.8f, 0.0f}, o + v3{2.0f, 1.95f, 2.0f}}, iron, 0.4f, 0.3f);
        for (int side = 0; side < 4; side++) {
            v3 f = wallNormal(side), r = cross(v3{0, 1, 0}, f);
            addO(MESH_CUBE, basis(r, {0, 1, 0}, f, o + v3{1, 1.05f, 1} + f * 0.95f) * scale({0.35f, 0.18f, 0.02f}), brass, 0.6f, 0.5f);
        }
        break;
    }
    case SH_TERMINAL: {  // storage terminal: iron casing, brass trim, a crystal screen with rows of entries when powered
        v3 f = wallNormal(pc.rot), r = cross(v3{0, 1, 0}, f);
        bool on = terminalPowered(chestKey(pc));
        v3 brass{0.62f, 0.45f, 0.2f};
        boxT({o + v3{0.05f, 0, 0.05f}, o + v3{1.95f, 1.95f, 1.95f}}, def.color, TL_IRON_BLOCK, 0.4f);
        m4 F = basis(r, {0, 1, 0}, f, o + v3{1, 1.1f, 1} + f * 0.96f);
        addO(MESH_CUBE, F * scale({0.75f, 0.6f, 0.03f}), brass, 0.6f, 0.5f);
        addO(MESH_CUBE, F * translate({0, 0, 0.02f}) * scale({0.65f, 0.5f, 0.03f}), on ? v3{0.3f, 0.55f, 0.58f} : v3{0.06f, 0.08f, 0.08f}, 0.9f, 0.2f, on ? 1.0f : 0.0f);
        if (on)
            for (int row = 0; row < 4; row++)
                for (int col = 0; col < 3; col++)
                    addO(MESH_CUBE, F * translate({-0.42f + col * 0.42f, 0.33f - row * 0.22f, 0.05f}) * scale({0.14f, 0.06f, 0.01f}), {0.77f, 0.94f, 0.92f}, 0.9f, 0.2f, 1.8f);
        addO(MESH_CUBE, F * translate({0, -0.8f, 0.02f}) * scale({0.6f, 0.12f, 0.06f}), brass, 0.6f, 0.5f);  // keyboard ledge
        break;
    }
    case SH_EXPORTER: {  // exporter: an iron block with a copper spout on its front
        v3 f = wallNormal(pc.rot), r = cross(v3{0, 1, 0}, f);
        v3 copper{0.7f, 0.38f, 0.2f};
        boxT({o + v3{0.1f, 0, 0.1f}, o + v3{1.9f, 1.9f, 1.9f}}, def.color, TL_IRON_BLOCK, 0.4f);
        m4 F = basis(r, {0, 1, 0}, f, o + v3{1, 0.95f, 1} + f * 0.95f);
        addO(MESH_CUBE, F * translate({0, 0, 0.1f}) * scale({0.45f, 0.45f, 0.12f}), copper, 0.6f, 0.5f);
        addO(MESH_CUBE, F * translate({0, 0, 0.2f}) * scale({0.28f, 0.28f, 0.05f}), {0.1f, 0.07f, 0.05f}, 0.4f, 0.1f);
        auto fl = chests.find(chestKey(pc));  // the filter item, shown as a small block on top
        if (fl != chests.end() && !fl->second.empty() && fl->second[0].item >= 0) {
            int tl = itemTile(fl->second[0].item);
            DL.opaque[MESH_CUBE].push_back(mkInst(translate(o + v3{1, 2.15f, 1}) * rotY((float)gtime) * scale({0.22f, 0.22f, 0.22f}), itemColor(fl->second[0].item), 1, 0.4f, 0.1f, 0.2f, tl >= 0 ? 100.0f + tl : 0.0f));
        }
        break;
    }
    case SH_ELAMP: {  // crystal lamp: an iron foot and cap, brass corner posts, glass sides around a crystal that glows when powered
        auto it = powerLevel.find(chestKey(pc));
        float pw = it != powerLevel.end() ? it->second : 0.0f;
        v3 brass{0.62f, 0.45f, 0.2f}, iron{0.24f, 0.23f, 0.22f};
        boxO({o + v3{0.1f, 0, 0.1f}, o + v3{1.9f, 0.3f, 1.9f}}, iron, 0.4f, 0.3f);
        boxO({o + v3{0.2f, 1.75f, 0.2f}, o + v3{1.8f, 2.0f, 1.8f}}, iron, 0.4f, 0.3f);
        for (int k = 0; k < 4; k++) {
            float x = (k & 1) ? 1.6f : 0.25f, z = (k & 2) ? 1.6f : 0.25f;
            boxO({o + v3{x, 0.3f, z}, o + v3{x + 0.15f, 1.75f, z + 0.15f}}, brass, 0.6f, 0.5f);
        }
        addO(MESH_CUBE, translate(o + v3{1, 1.0f, 1}) * rotY(0.785f) * scale({0.38f, 0.55f, 0.38f}), pw > 0.01f ? v3{0.75f, 0.93f, 0.95f} : v3{0.3f, 0.5f, 0.52f}, 0.9f, 0.3f, pw > 0.01f ? 2.6f : 0.0f);
        addB(MESH_CUBE, translate(o + v3{1, 1.02f, 1}) * scale({0.72f, 0.72f, 0.72f}), {0.85f, 0.95f, 0.95f}, 0.18f, 0.9f, 0.4f, pw > 0.01f ? 0.4f : 0.0f);
        break;
    }
    case SH_BATTERY: {  // a brass-banded iron cell with copper terminals and a crystal gauge showing the charge
        auto it = g_battery.find(chestKey(pc));
        float ch = it != g_battery.end() ? clampf(it->second / BATTERY_CAP, 0, 1) : 0.0f;
        v3 brass{0.62f, 0.45f, 0.2f}, copper{0.7f, 0.38f, 0.2f};
        boxT({o + v3{0.15f, 0, 0.15f}, o + v3{1.85f, 1.7f, 1.85f}}, def.color, TL_IRON_BLOCK, 0.4f);
        for (float y : {0.25f, 1.45f}) boxO({o + v3{0.1f, y, 0.1f}, o + v3{1.9f, y + 0.12f, 1.9f}}, brass, 0.6f, 0.5f);
        for (float x : {0.55f, 1.45f}) boxO({o + v3{x - 0.15f, 1.7f, 0.85f}, o + v3{x + 0.15f, 1.95f, 1.15f}}, copper, 0.6f, 0.5f);
        for (int side = 0; side < 4; side++) {  // gauge on each face: dark glass, lit up to the charge level
            v3 f = wallNormal(side), r = cross(v3{0, 1, 0}, f);
            v3 c = o + v3{1, 0.45f, 1} + f * 0.86f;
            m4 B = basis(r, {0, 1, 0}, f, c);
            addO(MESH_CUBE, B * translate({0, 0.45f, 0}) * scale({0.22f, 0.45f, 0.02f}), {0.08f, 0.1f, 0.1f}, 0.9f, 0.2f);
            if (ch > 0.01f) addO(MESH_CUBE, B * translate({0, 0.9f * ch * 0.5f, 0.015f}) * scale({0.18f, 0.45f * ch, 0.02f}), {0.56f, 0.86f, 0.88f}, 0.9f, 0.2f, 1.6f);
        }
        break;
    }
    case SH_HOPPER: {  // a wide bin on top, a narrow funnel below and a spout toward the output side
        v3 f = wallNormal(pc.rot);
        boxT({o + v3{0.1f, 1.1f, 0.1f}, o + v3{1.9f, 2.0f, 1.9f}}, def.color, TL_HOPPER, 0.5f);
        boxT({o + v3{0.55f, 0.45f, 0.55f}, o + v3{1.45f, 1.1f, 1.45f}}, def.color, TL_HOPPER, 0.5f);
        v3 c = o + v3{1, 0.6f, 1} + f * 0.75f;
        boxO({c - v3{0.22f, 0.18f, 0.22f}, c + v3{0.22f, 0.18f, 0.22f}}, def.color * 0.8f, 0.5f, 0.2f);
        break;
    }
    case SH_STUDY: {  // a plank desk; the notebook and sample show on top
        boxT({o + v3{0.1f, 1.3f, 0.25f}, o + v3{1.9f, 1.5f, 1.75f}}, def.color, TL_PLANKS, 0.15f);
        for (int i = 0; i < 4; i++) {
            float x = (i & 1) ? 1.7f : 0.3f, z = (i & 2) ? 1.55f : 0.45f;
            boxT({o + v3{x - 0.1f, 0, z - 0.1f}, o + v3{x + 0.1f, 1.3f, z + 0.1f}}, def.color * 0.8f, TL_PLANKS, 0.15f);
        }
        auto it = chests.find(chestKey(pc));
        if (it != chests.end() && it->second.size() >= 2) {
            if (it->second[0].item >= 0) boxO({o + v3{0.45f, 1.5f, 0.6f}, o + v3{1.05f, 1.62f, 1.3f}}, {0.5f, 0.34f, 0.2f}, 0.15f);
            if (it->second[1].item >= 0) {
                int id = it->second[1].item, tl = itemTile(id);
                DL.opaque[MESH_CUBE].push_back(mkInst(translate(o + v3{1.45f, 1.68f, 0.95f}) * scale({0.17f, 0.17f, 0.17f}), itemColor(id), 1, 0.3f, 0, 0, tl >= 0 ? 10.0f + tl : 0.0f));
            }
        }
        break;
    }
    case SH_POTBENCH: {  // a low bench with a stone wheel
        boxT({o + v3{0.15f, 0.85f, 0.15f}, o + v3{1.85f, 1.0f, 1.85f}}, def.color, TL_PLANKS, 0.15f);
        for (int i = 0; i < 4; i++) {
            float x = (i & 1) ? 1.65f : 0.35f, z = (i & 2) ? 1.65f : 0.35f;
            boxT({o + v3{x - 0.1f, 0, z - 0.1f}, o + v3{x + 0.1f, 0.85f, z + 0.1f}}, def.color * 0.8f, TL_PLANKS, 0.15f);
        }
        addO(MESH_CYL, segment(o + v3{1, 1.0f, 1}, o + v3{1, 1.12f, 1}, 0.6f), {0.5f, 0.48f, 0.45f}, 0.25f);
        addO(MESH_CYL, segment(o + v3{1, 1.12f, 1}, o + v3{1, 1.42f, 1}, 0.24f), {0.46f, 0.4f, 0.37f}, 0.45f);  // a lump of clay
        break;
    }
    case SH_RACK: {  // posts, two slatted shelves; the pots darken wet and pale as they dry
        bool ax = (pc.rot & 1) == 0;
        auto R3 = [&](float a, float y, float b2) { return ax ? v3{a, y, b2} : v3{b2, y, a}; };
        auto bxr = [&](float a0, float y0, float c0, float a1, float y1, float c1) {
            v3 p0 = o + R3(a0, y0, c0), p1 = o + R3(a1, y1, c1);
            return Box{v3{std::min(p0.x, p1.x), std::min(p0.y, p1.y), std::min(p0.z, p1.z)}, v3{std::max(p0.x, p1.x), std::max(p0.y, p1.y), std::max(p0.z, p1.z)}};
        };
        for (float a : {0.15f, 1.85f})
            for (float c : {0.4f, 1.6f}) boxT(bxr(a - 0.08f, 0, c - 0.08f, a + 0.08f, 2.0f, c + 0.08f), def.color * 0.8f, TL_PLANKS, 0.15f);
        for (float y : {0.6f, 1.45f})
            for (int sl = 0; sl < 4; sl++) boxT(bxr(0.1f, y, 0.45f + sl * 0.33f, 1.9f, y + 0.06f, 0.6f + sl * 0.33f), def.color, TL_PLANKS, 0.15f);
        auto it = g_pot.racks.find(chestKey(pc));
        if (it != g_pot.racks.end())
            for (int i = 0; i < pot::RACK_SLOTS; i++) {
                if (it->second.s[i].item < 0) continue;
                float fr = pot::rackFrac(it->second, i);
                v3 col = lerp3(v3{0.36f, 0.31f, 0.28f}, v3{0.80f, 0.73f, 0.62f}, fr);
                v3 base = o + R3(0.45f + i * 0.55f, 0.66f, 1.0f);
                addO(MESH_CYL, segment(base, base + v3{0, 0.5f, 0}, 0.2f), col, fr < 0.5f ? 0.6f : 0.15f);  // wet clay has a sheen
                addO(MESH_CYL, segment(base + v3{0, 0.5f, 0}, base + v3{0, 0.58f, 0}, 0.15f), col * 0.9f, 0.2f);
            }
        break;
    }
    case SH_KILN: {  // a stone kiln daubed with clay; glows and smokes while firing
        static const v3 FR4[4] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}};
        v3 f = FR4[pc.rot & 3];
        auto it = g_pot.kilns.find(chestKey(pc));
        bool firing = it != g_pot.kilns.end() && it->second.phase == pot::FIRING;
        bool done = it != g_pot.kilns.end() && it->second.phase == pot::DONE;
        boxT({o + v3{0.05f, 0, 0.05f}, o + v3{1.95f, 1.3f, 1.95f}}, {0.58f, 0.56f, 0.53f}, TL_COBBLE, 0.15f);
        boxT({o + v3{0.3f, 1.3f, 0.3f}, o + v3{1.7f, 1.75f, 1.7f}}, {0.58f, 0.56f, 0.53f}, TL_COBBLE, 0.15f);
        v3 clay = blockBaseColor(B_CLAY) * 0.95f;
        boxT({o + v3{0.0f, 1.15f, 0.0f}, o + v3{2.0f, 1.32f, 2.0f}}, clay, TL_CLAY, 0.1f);   // clay daub band
        boxT({o + v3{0.25f, 1.72f, 0.25f}, o + v3{1.75f, 1.82f, 1.75f}}, clay, TL_CLAY, 0.1f);
        addO(MESH_CYL, segment(o + v3{1, 1.8f, 1}, o + v3{1, 2.35f, 1}, 0.2f), clay * 0.9f, 0.1f);  // flue
        v3 mouth = o + v3{1, 0.45f, 1} + f * 0.97f, side = cross(v3{0, 1, 0}, f);
        v3 he = side * 0.4f + v3{0, 0.32f, 0} + f * 0.05f;
        v3 a = mouth - he, b2 = mouth + he;
        float glow = firing ? 2.2f + 0.6f * std::sin((float)gtime * 7.0f + o.x) : done ? 0.25f : 0.0f;
        boxO({v3{std::min(a.x, b2.x), std::min(a.y, b2.y), std::min(a.z, b2.z)}, v3{std::max(a.x, b2.x), std::max(a.y, b2.y), std::max(a.z, b2.z)}},
             firing ? v3{1.0f, 0.42f, 0.12f} : v3{0.08f, 0.06f, 0.05f}, 0.2f, 0, glow);
        if (firing && rng.f() < 0.12f) parts.push_back({o + v3{1, 2.4f, 1}, v3{rng.range(-0.2f, 0.2f), 1.4f, rng.range(-0.2f, 0.2f)}, {0.33f, 0.31f, 0.3f}, 2.2f, 2.2f, 0.16f, false, 0.0f});
        if (done && rng.f() < 0.03f) parts.push_back({o + v3{1, 2.3f, 1}, v3{0, 0.8f, 0}, {0.75f, 0.75f, 0.75f}, 1.2f, 1.2f, 0.1f, false, 0.0f});
        break;
    }
    case SH_PILE: {  // a bundle and a few things spilled beside it
        addO(MESH_SPHERE, translate(o + v3{1, 0.35f, 1}) * scale({0.55f, 0.35f, 0.45f}), def.color, 0.15f);
        addO(MESH_SPHERE, translate(o + v3{1, 0.68f, 1}) * scale({0.16f, 0.12f, 0.16f}), def.color * 0.75f, 0.15f);
        boxO({o + v3{0.35f, 0, 1.3f}, o + v3{0.75f, 0.18f, 1.6f}}, {0.6f, 0.58f, 0.55f}, 0.3f);
        break;
    }
    case SH_TABLE: {
        boxT({o, o + v3{2, 2, 2}}, def.color, TL_PLANKS, 0.15f);
        // darker crafting-grid top
        for (int i = 0; i < 3; i++)
            for (int k = 0; k < 3; k++)
                boxO({o + v3{0.2f + i * 0.55f, 2.0f, 0.2f + k * 0.55f}, o + v3{0.65f + i * 0.55f, 2.04f, 0.65f + k * 0.55f}}, def.color * 0.55f, 0.1f);
        break;
    }
    case SH_CHEST: {
        if (bx.empty()) break;
        static const v3 FR4[4] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}};
        v3 f = FR4[pc.rot & 3], r = cross(v3{0, 1, 0}, f);
        v3 ctr = (bx[0].mn + bx[0].mx) * 0.5f, he = (bx[0].mx - bx[0].mn) * 0.5f;
        DL.opaque[MESH_CUBE].push_back(mkInst(basis(r, {0, 1, 0}, f, ctr) * scale(he), def.color, 1, 0.2f, 0, 0, 10.0f + TL_CHEST_SIDE));
        break;
    }
    case SH_BED: {
        // two blocks long: wooden frame and legs, mattress, blanket over the foot, pillow at the head
        v3 wood{0.5f, 0.34f, 0.2f};
        boxT(bedBox(pc, 0.05f, 3.95f, 0.25f, 0.55f, 0.95f), wood, TL_PLANKS, 0.15f);
        for (float t : {0.25f, 3.75f})
            for (float sd : {-0.75f, 0.75f}) {
                Box leg = bedBox(pc, t - 0.15f, t + 0.15f, 0, 0.25f, 0.15f);
                int hx, hz;
                bedHead(pc.rot, hx, hz);
                v3 off{std::fabs((float)hz) * sd, 0, std::fabs((float)hx) * sd};
                boxO({leg.mn + off, leg.mx + off}, wood * 0.8f, 0.15f);
            }
        // linen mattress, a woven wool blanket (ember with an ochre stripe), a cream pillow and a plank headboard
        boxO(bedBox(pc, 0.12f, 3.88f, 0.55f, 0.85f, 0.88f), {0.74f, 0.68f, 0.56f}, 0.2f);
        boxO(bedBox(pc, 0.08f, 2.6f, 0.85f, 0.95f, 0.92f), {0.56f, 0.2f, 0.13f}, 0.15f);
        boxO(bedBox(pc, 1.9f, 2.15f, 0.851f, 0.951f, 0.921f), {0.78f, 0.58f, 0.24f}, 0.15f);
        boxO(bedBox(pc, 2.9f, 3.75f, 0.85f, 1.1f, 0.7f), {0.86f, 0.8f, 0.66f}, 0.25f);
        boxT(bedBox(pc, 3.85f, 4.0f, 0.25f, 1.5f, 0.95f), wood, TL_PLANKS, 0.15f);
        break;
    }
    case SH_LAMP:
    {  // a lantern post: iron pole and foot, a brass-framed lantern with a glowing pane on each side
        v3 iron{0.2f, 0.19f, 0.18f}, brass{0.62f, 0.45f, 0.2f}, L = o + v3{1, 2.15f, 1};
        addO(MESH_CUBE, translate(o + v3{1, 0.06f, 1}) * scale({0.22f, 0.06f, 0.22f}), iron, 0.3f, 0.2f);
        addO(MESH_CUBE, translate(o + v3{1, 0.95f, 1}) * scale({0.06f, 0.9f, 0.06f}), iron, 0.3f, 0.2f);
        addO(MESH_CUBE, translate(L) * scale({0.15f, 0.17f, 0.15f}), {1.0f, 0.8f, 0.45f}, 0.5f, 0, 4.0f);
        for (int k = 0; k < 4; k++) {
            float sx = (k & 1) ? 0.17f : -0.17f, sz = (k & 2) ? 0.17f : -0.17f;
            addO(MESH_CUBE, translate(L + v3{sx, 0, sz}) * scale({0.03f, 0.2f, 0.03f}), brass, 0.6f, 0.5f);
        }
        addO(MESH_CUBE, translate(L + v3{0, 0.22f, 0}) * scale({0.22f, 0.04f, 0.22f}), brass, 0.6f, 0.5f);
        addO(MESH_CUBE, translate(L + v3{0, 0.3f, 0}) * scale({0.1f, 0.05f, 0.1f}), brass, 0.6f, 0.5f);
        addO(MESH_CUBE, translate(L - v3{0, 0.21f, 0}) * scale({0.2f, 0.03f, 0.2f}), brass, 0.6f, 0.5f);
        addB(MESH_SPHERE, translate(L) * scale({0.6f, 0.6f, 0.6f}), {1.0f, 0.8f, 0.45f}, 0.12f, 0, 0, 3.0f);
    }
        break;
    }
}

static void drawRuin(const Ruin& r) {
    std::vector<Box> bx;
    ruinBoxes(r, bx);
    v3 stone{0.52f, 0.5f, 0.44f};
    for (size_t i = 0; i < bx.size(); i++) {
        Box b = bx[i];
        if (i < 5) {
            // crumbling tops
            float k = (hash3((int)i, (int)r.id, 9) % 100) / 100.0f;
            b.mx.y -= k > 0.5f ? VOX : 0.0f;  // whole blocks knocked off
        }
        boxO(b, i == 5 ? v3{0.6f, 0.58f, 0.5f} : stone * (0.9f + 0.1f * (i & 1)), 0.2f);
    }
    for (int c = 0; c < 4; c++) {
        float sx = (c & 1) ? 7.0f : -7.0f, sz = (c & 2) ? 7.0f : -7.0f;  // centre of the corner block
        v3 q = r.c + v3{sx, 0, sz};
        boxO({q + v3{-1, -4, -1}, q + v3{1, 3 * VOX, 1}}, stone * 0.95f, 0.2f);
        addO(MESH_SPHERE, translate(q + v3{0, 3 * VOX + 0.6f, 0}) * scale({0.6f, 0.6f, 0.6f}), {0.85f, 0.7f, 0.35f}, 0.9f, 0.6f);
    }
    if (!W.openedChests.count(r.id)) {
        v3 c = ruinChest(r);
        boxO({c + v3{-0.6f, 0, -0.4f}, c + v3{0.6f, 0.7f, 0.4f}}, {0.5f, 0.32f, 0.18f}, 0.2f);
        boxO({c + v3{-0.65f, 0.5f, -0.45f}, c + v3{0.65f, 0.62f, 0.45f}}, {1.0f, 0.78f, 0.25f}, 0.95f, 0.6f, 0.3f);
        float pulse = 0.5f + 0.5f * std::sin((float)gtime * 3);
        addB(MESH_SPHERE, translate(c + v3{0, 0.5f, 0}) * scale({1.2f, 1.2f, 1.2f}), {1.0f, 0.85f, 0.4f}, 0.1f + 0.08f * pulse, 0, 0, 2.0f);
    }
}

static void drawArena(int k) {
    const Arena& a = g_arenas[k];
    std::vector<Box> bx;
    arenaBoxes(k, bx);
    static const v3 cols[3] = {{0.38f, 0.48f, 0.34f}, {0.8f, 0.6f, 0.4f}, {0.75f, 0.85f, 0.95f}};
    static const v3 glow[3] = {{0.4f, 1.0f, 0.4f}, {1.0f, 0.6f, 0.2f}, {0.6f, 0.8f, 1.0f}};
    bool beaten = bossesBeaten & (1u << k);
    for (auto& b : bx) {
        v3 c = (b.mn + b.mx) * 0.5f;
        boxO(b, cols[k], k == 2 ? 0.95f : 0.25f, k == 2 ? 0.4f : 0.0f);
        addO(MESH_SPHERE, translate(v3{c.x, b.mx.y + 0.9f, c.z}) * scale({1.0f, 1.0f, 1.0f}), beaten ? v3{0.4f, 0.4f, 0.4f} : glow[k], 1.0f, 0.4f, beaten ? 0.0f : 1.5f);
    }
    addO(MESH_CYL, segment(a.pos + v3{0, -1, 0}, a.pos + v3{0, 1.2f, 0}, 3.0f), cols[k] * 0.8f, 0.3f);
    if (!boss.active || boss.kind != k)
        addO(MESH_OCTA, translate(a.pos + v3{0, 2.6f + std::sin((float)gtime) * 0.2f, 0}) * rotY((float)gtime * 0.5f) * scale({0.7f, 1.1f, 0.7f}), beaten ? v3{0.5f, 0.5f, 0.5f} : glow[k], 1.0f, 0.5f, beaten ? 0.0f : 1.2f);
}

// ---- mobs: blocky creatures built from cubes (Hearth & Wild: moss, stone, bark, copper, crystal) ----
static void mobBox(const m4& B, v3 c, v3 h, v3 col, float em, float gloss = 0.25f) {
    addO(MESH_CUBE, B * translate(c) * scale(h), col, gloss, 0, em);
}
static void mobBoxT(const m4& B, v3 c, v3 h, int tile, v3 tint, float em) {  // textured with an atlas tile
    DL.opaque[MESH_CUBE].push_back(mkInst(B * translate(c) * scale(h), tint, 1, 0.2f, 0, em, 100.0f + tile));
}
// Two square eyes on a face: a pale eye with a dark pupil, or a glowing one.
static void mobEyes(const m4& B, float fwd, float up, float sep, float size, v3 glow = {0, 0, 0}) {
    bool glowing = glow.x + glow.y + glow.z > 0;
    for (int s = -1; s <= 1; s += 2) {
        if (glowing) { addO(MESH_CUBE, B * translate({s * sep, up, -fwd}) * scale({size, size * 0.7f, 0.02f}), glow, 0.5f, 0, 2.5f); continue; }
        addO(MESH_CUBE, B * translate({s * sep, up, -fwd}) * scale({size, size, 0.02f}), {0.93f, 0.89f, 0.78f}, 0.6f);
        addO(MESH_CUBE, B * translate({s * sep + s * size * 0.3f, up - size * 0.2f, -fwd - 0.02f}) * scale({size * 0.5f, size * 0.55f, 0.02f}), {0.08f, 0.06f, 0.05f}, 0.8f);
    }
}
static void drawMob(const Mob& m) {
    const MobDef& def = MOB_DEFS[m.type];
    bool hurt = m.hurtT > 0;
    float em = hurt ? 0.8f : 0.0f;
    auto C = [&](v3 c) { return hurt ? v3{1, 1, 1} : (m.bossMinion ? c * 0.7f + v3{0.25f, 0.04f, 0.04f} : c); };
    float r = def.radius;
    m4 base = translate(m.pos) * rotY(m.yaw);  // feet on the ground, -z is forward
    float walk = std::sin(m.anim * (m.aggro ? 9.0f : 5.0f));
    switch (m.type) {
    case MOB_BLOB: {  // Gloop: a cube of moss jelly with a dark core, squashing as it hops
        float ph = m.hop - std::floor(m.hop);
        float sq = ph < 0.6f ? 0.15f * std::sin(ph / 0.6f * PI) : -0.18f * std::sin((ph - 0.6f) / 0.4f * PI);
        m4 B = translate(m.center) * rotY(m.yaw) * scale({1 - sq * 0.6f, 1 + sq, 1 - sq * 0.6f});
        mobBox(B, {0, -0.1f * r, 0}, v3{0.45f, 0.4f, 0.45f} * r, C({0.24f, 0.36f, 0.12f}), em);  // core
        addB(MESH_CUBE, B * scale(v3{r, r * 0.9f, r} * 0.95f), C({0.42f, 0.66f, 0.26f}), 0.55f, 0.8f, 0.2f, em);
        mobEyes(B, r * 0.96f, r * 0.25f, r * 0.35f, r * 0.18f);
        break;
    }
    case MOB_SPIKER: {  // Thornback: a cobble boulder bristling with ruby crystals
        m4 B = translate(m.center) * rotY(m.yaw);
        mobBoxT(B, {0, 0, 0}, v3{r, r * 0.85f, r} * 0.85f, TL_COBBLE, C({0.55f, 0.52f, 0.48f}), em);
        float spin = m.aggro ? m.anim * 2.0f : 0.0f;
        for (int k = 0; k < 7; k++) {
            float a = k * 2.4f + spin, e = 0.3f + 0.35f * (k % 3);
            v3 dir{std::cos(a) * std::cos(e), std::sin(e), std::sin(a) * std::cos(e)};
            m4 S = translate(m.center + dir * (r * 0.75f)) * rotY(-a) * rotZ(PI / 2 - e) * rotY(PI / 4);
            addO(MESH_CUBE, S * translate({0, r * 0.35f, 0}) * scale({0.12f, r * 0.45f, 0.12f}), C({0.78f, 0.2f, 0.27f}), 0.9f, 0.3f, 0.3f + em);
        }
        mobEyes(B, r * 0.73f, r * 0.15f, r * 0.3f, r * 0.15f, hurt ? v3{0, 0, 0} : v3{1.0f, 0.4f, 0.35f});
        break;
    }
    case MOB_GOLEM: {  // Monolith: a walking ruin of stone bricks with a crystal heart
        float step = walk * (m.aggro ? 0.3f : 0.1f);
        v3 st = C({0.56f, 0.53f, 0.49f});
        mobBoxT(base, {-0.5f, 0.55f, step}, {0.34f, 0.55f, 0.38f}, TL_BRICKS, st, em);
        mobBoxT(base, {0.5f, 0.55f, -step}, {0.34f, 0.55f, 0.38f}, TL_BRICKS, st, em);
        mobBoxT(base, {0, 1.75f, 0}, {0.95f, 0.7f, 0.6f}, TL_BRICKS, st, em);
        mobBoxT(base, {0, 2.8f, 0}, {0.5f, 0.38f, 0.45f}, TL_COBBLE, st, em);
        mobBoxT(base, {-1.22f, 1.55f, step * 0.5f}, {0.26f, 0.7f, 0.28f}, TL_COBBLE, st, em);
        mobBoxT(base, {1.22f, 1.55f, -step * 0.5f}, {0.26f, 0.7f, 0.28f}, TL_COBBLE, st, em);
        mobBox(base, {0, 2.45f, -0.05f}, {0.55f, 0.08f, 0.5f}, C({0.3f, 0.42f, 0.18f}), em);  // moss on the shoulders
        mobBox(base, {0.6f, 2.48f, 0.1f}, {0.25f, 0.06f, 0.3f}, C({0.36f, 0.5f, 0.2f}), em);
        addO(MESH_CUBE, base * translate({0, 1.8f, -0.61f}) * rotZ(PI / 4) * scale({0.18f, 0.18f, 0.03f}), {0.49f, 0.82f, 0.85f}, 0.9f, 0.3f, 2.0f);  // crystal heart
        mobEyes(base * translate({0, 2.85f, 0}), 0.46f, 0.02f, 0.2f, 0.1f, hurt ? v3{0, 0, 0} : v3{0.49f, 0.82f, 0.85f});
        break;
    }
    case MOB_SPITTER: {  // Snapjaw: a carnivorous flower on a swaying stalk
        float sway = std::sin(m.anim * 2.0f) * 0.15f;
        mobBox(base, {0, 0.12f, 0}, {0.55f, 0.12f, 0.55f}, C({0.24f, 0.36f, 0.14f}), em);  // leafy base
        for (int k = 0; k < 4; k++) {
            m4 L = base * rotY(k * PI / 2 + 0.4f);
            mobBox(L, {0, 0.1f, -0.75f}, {0.18f, 0.04f, 0.35f}, C({0.34f, 0.5f, 0.2f}), em);
        }
        m4 St = base * rotZ(sway) * rotX(-sway * 0.6f);
        mobBox(St, {0, 0.75f, 0}, {0.12f, 0.6f, 0.12f}, C({0.3f, 0.45f, 0.18f}), em);
        m4 H = St * translate({0, 1.55f, 0});
        mobBoxT(H, {0, 0, 0}, {0.45f, 0.42f, 0.45f}, TL_LEAVES, C({0.32f, 0.48f, 0.18f}), em);
        float open = m.aggro ? 0.08f + 0.06f * std::sin(m.anim * 8.0f) : 0.03f;
        mobBox(H, {0, -0.02f, -0.46f}, {0.3f, 0.06f + open, 0.02f}, C({0.55f, 0.12f, 0.1f}), em + 0.3f);  // the maw
        mobBox(H, {0, 0.12f + open, -0.47f}, {0.32f, 0.04f, 0.02f}, C({0.85f, 0.45f, 0.18f}), em);  // lips
        mobBox(H, {0, -0.16f - open, -0.47f}, {0.32f, 0.04f, 0.02f}, C({0.85f, 0.45f, 0.18f}), em);
        for (int k = 0; k < 4; k++) {  // petals around the head
            m4 Pt = H * rotZ(k * PI / 2);
            mobBox(Pt, {0, 0.52f, 0.05f}, {0.2f, 0.1f, 0.2f}, C({0.88f, 0.5f, 0.2f}), em);
        }
        mobEyes(H, 0.47f, 0.25f, 0.2f, 0.07f);
        break;
    }
    case MOB_WISP: {  // a shard of the old world's crystal, glowing and orbited by sparks
        float pulse = 0.6f + 0.4f * std::sin(m.anim * 6.0f);
        m4 B = translate(m.center) * rotY(m.anim * 1.2f);
        addB(MESH_CUBE, B * rotX(PI / 4) * rotZ(PI / 4) * scale(v3{r, r, r} * 0.62f), C({0.56f, 0.82f, 0.85f}), 0.85f, 0.6f, 0, 2.2f * pulse + em);
        addB(MESH_CUBE, B * translate({0, r * 0.7f, 0}) * rotX(PI / 4) * rotZ(PI / 4) * scale(v3{r, r, r} * 0.25f), C({0.77f, 0.94f, 0.92f}), 0.9f, 0.6f, 0, 2.5f);
        addB(MESH_SPHERE, translate(m.center) * scale(v3{r, r, r} * 2.0f), {0.56f, 0.82f, 0.85f}, 0.12f * pulse, 0, 0, 2.0f);
        for (int k = 0; k < 3; k++) {
            float a = m.anim * 4 + k * 2.1f;
            addB(MESH_CUBE, translate(m.center + v3{std::cos(a) * r * 1.6f, std::sin(a * 1.3f) * 0.3f, std::sin(a) * r * 1.6f}) * scale({0.06f, 0.06f, 0.06f}), {1, 1, 0.9f}, 0.9f, 0, 0, 3.0f);
        }
        break;
    }
    case MOB_SCUTTLER: {  // Coppershell: a big beetle with a split copper carapace
        v3 shell = C({0.72f, 0.4f, 0.2f}), body = C({0.25f, 0.18f, 0.12f});
        mobBox(base, {0, 0.5f, 0.05f}, {0.55f, 0.22f, 0.8f}, body, em);
        for (int s2 = -1; s2 <= 1; s2 += 2) mobBox(base, {s2 * 0.3f, 0.78f, 0.1f}, {0.29f, 0.12f, 0.82f}, shell, em, 0.7f);  // wing cases
        mobBox(base, {0, 0.84f, 0.1f}, {0.02f, 0.13f, 0.8f}, C({0.3f, 0.16f, 0.08f}), em);  // the split
        mobBox(base, {0, 0.6f, -0.95f}, {0.35f, 0.22f, 0.22f}, body, em);  // head
        for (int s2 = -1; s2 <= 1; s2 += 2)  // mandibles
            mobBox(base * translate({s2 * 0.2f, 0.5f, -1.2f}) * rotY(s2 * (0.4f + (m.aggro ? 0.25f * walk : 0))), {0, 0, -0.12f}, {0.05f, 0.05f, 0.16f}, C({0.85f, 0.55f, 0.3f}), em);
        for (int i = 0; i < 6; i++) {
            float side = (i & 1) ? 1.0f : -1.0f, z = -0.45f + (i / 2) * 0.45f;
            float step = std::sin(m.anim * 14.0f + i * 1.7f) * 0.2f;
            mobBox(base * translate({side * 0.6f, 0.45f, z + step}) * rotZ(side * -0.7f), {side * 0.3f, 0, 0}, {0.3f, 0.05f, 0.05f}, body * 0.8f, em);
        }
        mobEyes(base * translate({0, 0.65f, -0.95f}), 0.23f, 0.02f, 0.18f, 0.06f, hurt ? v3{0, 0, 0} : v3{0.95f, 0.75f, 0.3f});
        break;
    }
    case MOB_FROSTLING: {  // a hopping block of packed snow with icicle horns
        float bob = std::fabs(std::sin(m.anim * 4)) * 0.2f;
        m4 B = translate(m.pos + v3{0, bob, 0}) * rotY(m.yaw);
        mobBoxT(B, {0, 0.75f, 0}, {0.6f, 0.6f, 0.6f}, TL_SNOW, C({0.92f, 0.92f, 0.9f}), em);
        mobBoxT(B, {0, 0.12f, 0}, {0.45f, 0.12f, 0.45f}, TL_STONE, C({0.52f, 0.49f, 0.45f}), em);
        for (int s2 = -1; s2 <= 1; s2 += 2)
            addB(MESH_CUBE, B * translate({s2 * 0.38f, 1.55f, 0}) * rotZ(-s2 * 0.35f) * scale({0.09f, 0.32f, 0.09f}), C({0.68f, 0.88f, 0.92f}), 0.75f, 0.9f, 0.4f, em + 0.3f);
        mobEyes(B * translate({0, 0.8f, 0}), 0.61f, 0.1f, 0.22f, 0.1f, hurt ? v3{0, 0, 0} : v3{0.56f, 0.85f, 0.9f});
        break;
    }
    case MOB_BARKLING: {  // a walking stump: bark body, branch arms and a leafy crown
        float step = walk * (m.aggro ? 0.35f : 0.12f);
        v3 bark = C({0.42f, 0.3f, 0.19f});
        mobBoxT(base, {-0.32f, 0.45f, step}, {0.22f, 0.45f, 0.22f}, TL_LOG_SIDE, bark, em);
        mobBoxT(base, {0.32f, 0.45f, -step}, {0.22f, 0.45f, 0.22f}, TL_LOG_SIDE, bark, em);
        mobBoxT(base, {0, 1.6f, 0}, {0.6f, 0.75f, 0.55f}, TL_LOG_SIDE, bark, em);
        mobBoxT(base, {0, 2.75f, 0}, {0.95f, 0.5f, 0.9f}, TL_LEAVES, C({0.3f, 0.47f, 0.18f}), em);
        mobBoxT(base, {0.3f, 3.25f, 0.2f}, {0.5f, 0.3f, 0.5f}, TL_LEAVES, C({0.34f, 0.52f, 0.2f}), em);
        for (int s2 = -1; s2 <= 1; s2 += 2)
            mobBoxT(base * translate({s2 * 0.6f, 1.95f, 0}) * rotZ(s2 * (1.9f + step)), {0, 0.45f, 0}, {0.12f, 0.5f, 0.12f}, TL_LOG_SIDE, bark, em);
        mobBox(base, {0, 1.65f, -0.56f}, {0.25f, 0.04f, 0.02f}, {0.12f, 0.08f, 0.05f}, 0);  // a knot of a mouth
        mobEyes(base * translate({0, 1.95f, 0}), 0.56f, 0.0f, 0.22f, 0.08f, hurt ? v3{0, 0, 0} : v3{1.0f, 0.78f, 0.3f});
        break;
    }
    default: break;
    }
}

static void drawBoss() {
    if (!boss.active) return;
    bool hurt = boss.hurtT > 0;
    float em = hurt ? 0.8f : 0.0f;
    m4 base = translate(boss.pos) * rotY(boss.yaw);
    if (boss.kind == ARENA_WARDEN) {
        v3 bark = hurt ? v3{1, 1, 1} : v3{0.42f, 0.3f, 0.2f};
        float lift = boss.attack == 1 ? boss.attackT * 1.5f : 0;
        float step = std::sin(boss.t * 3) * 0.4f;
        addO(MESH_CYL, base * translate({-0.9f, 0, step}) * scale({0.55f, 2.0f, 0.55f}), bark * 0.8f, 0.1f, 0, em);
        addO(MESH_CYL, base * translate({0.9f, 0, -step}) * scale({0.55f, 2.0f, 0.55f}), bark * 0.8f, 0.1f, 0, em);
        addO(MESH_CYL, base * translate({0, 1.8f + lift, 0}) * scale({1.5f, 3.4f, 1.3f}), bark, 0.1f, 0, em);
        addO(MESH_SPHERE, base * translate({0, 6.6f + lift, 0}) * scale({3.2f, 2.4f, 3.2f}), hurt ? v3{1, 1, 1} : v3{0.2f, 0.45f, 0.15f}, 0.4f, 0.05f, em);
        for (int s = -1; s <= 1; s += 2) {
            v3 sh = boss.pos + v3{0, 4.6f + lift, 0} + v3{std::cos(boss.yaw) * s * 1.6f, 0, std::sin(boss.yaw) * s * 1.6f};
            v3 hand = sh + v3{std::cos(boss.yaw) * s * 1.2f, -2.4f + lift, std::sin(boss.yaw) * s * 1.2f};
            addO(MESH_CYL, segment(sh, hand, 0.45f), bark * 0.9f, 0.1f, 0, em);
            addO(MESH_SPHERE, translate(hand) * scale({0.7f, 0.7f, 0.7f}), {0.2f, 0.45f, 0.15f}, 0.4f);
        }
        m4 face = base * translate({0, 4.4f + lift, 0});
        for (int s = -1; s <= 1; s += 2) addO(MESH_SPHERE, face * translate({s * 0.55f, 0, -1.3f}) * scale({0.25f, 0.18f, 0.1f}), {0.5f, 1.0f, 0.3f}, 0.5f, 0, 3.0f);
    } else if (boss.kind == ARENA_COLOSSUS) {
        v3 sand = hurt ? v3{1, 1, 1} : v3{0.82f, 0.6f, 0.38f};
        float step = std::sin(boss.t * 2) * 0.6f;
        addO(MESH_CUBE, base * translate({-1.3f, 1.6f, step}) * scale({0.8f, 1.6f, 0.9f}), sand * 0.85f, 0.2f, 0, em);
        addO(MESH_CUBE, base * translate({1.3f, 1.6f, -step}) * scale({0.8f, 1.6f, 0.9f}), sand * 0.85f, 0.2f, 0, em);
        addO(MESH_CUBE, base * translate({0, 5.2f, 0}) * scale({2.4f, 2.0f, 1.4f}), sand, 0.25f, 0, em);
        addO(MESH_CUBE, base * translate({0, 8.0f, 0}) * scale({1.1f, 0.9f, 1.0f}), sand * 1.05f, 0.25f, 0, em);
        addO(MESH_CUBE, base * translate({0, 8.1f, -1.0f}) * scale({0.7f, 0.12f, 0.05f}), {1.0f, 0.5f, 0.1f}, 0.5f, 0, 3.0f);
        float throwA = boss.atkT < 0.6f ? (0.6f - boss.atkT) * 2.5f : 0;
        addO(MESH_CUBE, base * translate({-3.1f, 5.2f, 0}) * rotX(-throwA) * translate({0, -1.2f, 0}) * scale({0.6f, 1.8f, 0.7f}), sand * 0.9f, 0.2f, 0, em);
        addO(MESH_CUBE, base * translate({3.1f, 5.2f, 0}) * rotX(-throwA) * translate({0, -1.2f, 0}) * scale({0.6f, 1.8f, 0.7f}), sand * 0.9f, 0.2f, 0, em);
        addO(MESH_TORUS, base * translate({0, 3.4f, 0}) * scale({2.6f, 2.0f, 1.6f}), {1.0f, 0.8f, 0.25f}, 0.95f, 0.7f);
    } else {
        float t = boss.t;
        v3 c = hurt ? v3{1, 1, 1} : v3{0.85f, 0.6f, 1.0f};
        addO(MESH_OCTA, translate(boss.center) * rotY(t * 0.8f) * scale({3.0f, 4.6f, 3.0f}), c, 1.0f, 0.55f, 0.6f + em);
        for (int i = 0; i < 5; i++) {
            float a = t * 1.3f + i * 2 * PI / 5;
            v3 q = boss.center + v3{std::cos(a) * 6, std::sin(t * 2 + i) * 1.5f, std::sin(a) * 6};
            addO(MESH_OCTA, translate(q) * rotY(-a) * scale({0.6f, 1.1f, 0.6f}), {0.5f, 0.9f, 1.0f}, 1.0f, 0.5f, 1.2f);
        }
        if (boss.attack == 2) {
            v3 bd{std::sin(boss.beamAng), 0, -std::cos(boss.beamAng)};
            v3 a = boss.center, b = v3{boss.pos.x, P.pos.y + 1.0f, boss.pos.z} + bd * 60;
            bool live = boss.attackT > 0.8f;
            addB(MESH_CYL, segment(a, b, live ? 0.6f : 0.08f), {1.0f, 0.5f, 0.9f}, live ? 0.8f : 0.5f, 0, 0, 3.0f);
        }
    }
    if (boss.ring >= 0) {
        float a = 1.0f - boss.ring / 20.0f;
        addB(MESH_TORUS, translate(boss.pos + v3{0, 0.4f, 0}) * scale({boss.ring, 1.5f, boss.ring}), {1.0f, 0.7f, 0.3f}, a, 0, 0, 2.5f);
    }
}

// ============================================================ viewmodel
static m4 viewBasis() { return basis(camR, camU, -camF, eye); }

// The average colour of a block as drawn (its atlas tile times its tint): what its break dust looks like.
v3 blockDustColor(uint8_t t) {
    static v3 cache[256];
    static bool have[256] = {};
    if (have[t]) return cache[t];
    v3 base = blockBaseColor(t);
    if (R.blockPx.empty()) return base;
    bool topish = t == B_GRASS || t == B_SNOW || isLeafBlock(t);
    int tile = blockTile(t, topish ? 2 : 0);
    double r = 0, g = 0, b = 0;
    int n = 0;
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++) {
            const uint8_t* px = &R.blockPx[(((tile / 16) * 16 + j) * 256 + (tile % 16) * 16 + i) * 4];
            if (px[3] < 128) continue;
            r += px[0]; g += px[1]; b += px[2]; n++;
        }
    v3 c = n ? v3{base.x * (float)(r / n / 128.0), base.y * (float)(g / n / 128.0), base.z * (float)(b / n / 128.0)} : base;
    cache[t] = c;
    have[t] = true;
    return c;
}
// Placeables that are flat in hand (drawn as their sprite slab); every other placeable shows its real 3D model.
static bool flatPiece(int id) {
    if (!isPieceItem(id)) return false;
    PieceShape sh = PIECES[id - ID_PIECE].shape;
    return sh == SH_DOOR || sh == SH_TORCH || sh == SH_LADDER || sh == SH_WIRE || sh == SH_FRAME || sh == SH_CANVAS || sh == SH_SAPLING;
}
// A placeable's real model, shrunk so its largest side is 1 and centred on M's origin.
// Draws the piece as placed at the origin, then re-homes the instances it added (world UVs become object UVs).
static void drawPieceModel(int id, const m4& M, bool view) {
    Piece pc{};
    pc.def = (uint8_t)(id - ID_PIECE);
    pc.rot = PIECES[pc.def].shape == SH_TORCH ? 4 : 0;
    std::vector<Box> bx;
    pieceBoxes(pc, bx);
    if (bx.empty()) return;
    Box all = bx[0];
    for (auto& b : bx) { all.mn = v3{std::min(all.mn.x, b.mn.x), std::min(all.mn.y, b.mn.y), std::min(all.mn.z, b.mn.z)}; all.mx = v3{std::max(all.mx.x, b.mx.x), std::max(all.mx.y, b.mx.y), std::max(all.mx.z, b.mx.z)}; }
    v3 ext = all.mx - all.mn, ctr = (all.mn + all.mx) * 0.5f;
    float k = 1.0f / std::max(0.01f, std::max(ext.x, std::max(ext.y, ext.z)));
    m4 Pre = M * scale({k, k, k}) * translate(v3{0, 0, 0} - ctr);
    size_t before[2][MESH_COUNT];
    for (int m = 0; m < MESH_COUNT; m++) { before[0][m] = DL.opaque[m].size(); before[1][m] = DL.blend[m].size(); }
    drawPiece(pc, false, true);
    for (int pass = 0; pass < 2; pass++)
        for (int m = 0; m < MESH_COUNT; m++) {
            auto& list = pass == 0 ? DL.opaque[m] : DL.blend[m];
            for (size_t i = before[pass][m]; i < list.size(); i++) {
                Instance in = list[i];
                m4 X;
                memcpy(X.m, in.m, sizeof X.m);
                X = Pre * X;
                memcpy(in.m, X.m, sizeof in.m);
                if (in.mat[3] >= 10.0f && in.mat[3] < 100.0f) in.mat[3] += 90.0f;  // world-aligned texture -> per-face
                if (view) { if (pass == 0) DL.view[m].push_back(in); }  // glows and glass halos stay out of the hand
                else list[i] = in;
            }
            if (view) list.resize(before[pass][m]);
        }
}

static const uint8_t* iconSprite(int id);
// An icon sprite built as a slab of little cubes (like a held item in a block game): one pixel thick,
// same-coloured runs merged. Sprite plane: x right, y up, both -0.5..0.5; thickness 1/16 along z.
// dest: 0 world (opaque), 1 view model.
static void voxelSprite(const uint8_t* spr, const m4& M, int dest, float gloss = 0.35f) {
    const float q = 1.0f / 16.0f;
    for (int j = 0; j < 16; j++) {
        int i = 0;
        while (i < 16) {
            const uint8_t* px = spr + (j * 16 + i) * 4;
            if (px[3] < 128) { i++; continue; }
            int k = i + 1;
            while (k < 16) {
                const uint8_t* qx = spr + (j * 16 + k) * 4;
                if (qx[3] < 128 || qx[0] != px[0] || qx[1] != px[1] || qx[2] != px[2]) break;
                k++;
            }
            float cx = ((i + k) * 0.5f) * q - 0.5f, cy = 0.5f - (j + 0.5f) * q;
            m4 B = M * translate({cx, cy, 0}) * scale({(k - i) * q * 0.5f, q * 0.5f, q * 0.5f});
            // sRGB-ish sprite colours to linear-ish scene colours
            v3 c{std::pow(px[0] / 255.0f, 2.0f) * 1.6f, std::pow(px[1] / 255.0f, 2.0f) * 1.6f, std::pow(px[2] / 255.0f, 2.0f) * 1.6f};
            if (dest == 1) DL.view[MESH_CUBE].push_back(mkInst(B, c, 1, gloss, 0, 0, 0));
            else DL.opaque[MESH_CUBE].push_back(mkInst(B, c, 1, gloss, 0, 0, 0));
            i = k;
        }
    }
}

static void drawViewmodel() {
    float bobX = std::sin(P.bob) * 0.012f, bobY = std::fabs(std::cos(P.bob)) * 0.014f;
    v3 off{0.30f + bobX, -0.27f + bobY - toolSwap * 0.45f, -0.55f + recoil * 0.07f};
    m4 C = viewBasis() * translate(off) * rotX(recoil * 0.12f);
    int tid = curTool();
    const ToolDef& td = TOOLS[tid];
    float arc = std::sin(swingT * PI);
    // Swing: rotate down-left through an arc (used by every hand tool).
    m4 S = C * translate({0.02f, -0.05f, 0.1f}) * rotZ(arc * 0.9f) * rotX(-0.9f + arc * -1.4f) * translate({0, 0.05f, 0});
    int held = heldItem();
    const uint8_t* spr = held >= 0 && (!isPieceItem(held) || flatPiece(held)) ? iconSprite(held) : nullptr;
    if (isPieceItem(held) && !flatPiece(held)) {  // a placeable object: its real model, small, in the hand
        m4 B = C * translate({0.02f, 0.0f - arc * 0.06f, -0.08f}) * rotX(0.3f + arc * 0.5f) * rotY(0.75f) * scale({0.2f, 0.2f, 0.2f});
        drawPieceModel(held, B, true);
    } else if (spr) {  // tools and items: the icon as a little voxel slab, held like a tool (head up and forward)
        float use = td.kind == TK_DRILL && mouseL ? std::sin((float)gtime * 25) * 0.01f : 0;
        bool gun = td.kind == TK_BLASTER || td.kind == TK_LANCE || td.kind == TK_DRILL;
        m4 B = gun ? C * translate({0.0f, 0.02f + use, -0.08f}) * rotY(-PI / 2) * rotZ(gun && td.kind != TK_LANCE ? 0.0f : -0.6f) * scale({0.42f, 0.42f, 0.42f})
                   : S * translate({0.0f, 0.12f, 0}) * rotY(PI / 2 - 0.15f) * rotZ(-PI / 4) * scale({0.5f, 0.5f, 0.5f});
        voxelSprite(spr, B, 1);
    } else if (held >= 0) {  // a block or placeable in hand
        int tl = itemTile(held);
        m4 B = C * translate({0.02f, 0.02f - arc * 0.06f, -0.05f}) * rotX(0.35f + arc * 0.5f) * rotY(0.75f);
        float k = isPieceItem(held) && tl < 0 ? 0.07f : 0.085f;
        DL.view[MESH_CUBE].push_back(mkInst(B * scale({k, k, k}), itemColor(held), 1, 0.3f, 0, 0, tl >= 0 ? 100.0f + tl : 0.0f));
    } else {  // empty hand: a sleeved forearm and fist
        m4 A = S * translate({0.03f, -0.04f, -0.06f}) * rotX(0.25f);
        addV(MESH_CUBE, A * translate({0, -0.13f, 0}) * scale({0.042f, 0.09f, 0.042f}), {0.30f, 0.19f, 0.11f}, 0.2f, 0);  // leather sleeve
        addV(MESH_CUBE, A * translate({0, -0.04f, 0}) * scale({0.046f, 0.01f, 0.046f}), {0.62f, 0.48f, 0.24f}, 0.4f, 0);  // cuff stitching
        addV(MESH_CUBE, A * translate({0, 0.03f, 0}) * scale({0.04f, 0.06f, 0.04f}), {0.78f, 0.56f, 0.42f}, 0.25f, 0);   // fist
        addV(MESH_CUBE, A * translate({0.0f, 0.075f, -0.028f}) * scale({0.04f, 0.016f, 0.016f}), {0.70f, 0.49f, 0.36f}, 0.25f, 0);  // knuckles
    }
    if (td.ranged && recoil > 0.6f) addV(MESH_SPHERE, C * translate({0, 0.02f, -0.52f}) * scale(v3{0.06f, 0.06f, 0.1f} * recoil), td.color, 0, 0, 3.0f);
}

void drawWorld() {
    for (auto& kv : W.chunks) {
        const Chunk& c = kv.second;
        if (c.mesh < 0) continue;
        v3 ctr{(c.cx + 0.5f) * CHUNK_SIZE, (c.minH + c.maxH) * 0.5f, (c.cz + 0.5f) * CHUNK_SIZE};
        float hr = (c.maxH - c.minH) * 0.5f;
        float dx = ctr.x - eye.x, dz = ctr.z - eye.z, d2 = dx * dx + dz * dz;
        if (!FR.sphere(ctr, std::sqrt(CHUNK_SIZE * CHUNK_SIZE * 0.5f + hr * hr) + 12) && d2 > 110.0f * 110.0f) continue;
        if (d2 > 480.0f * 480.0f) continue;
        for (auto& r : c.res) {
            if (!r.alive) continue;
            float ex = r.pos.x - eye.x, ez = r.pos.z - eye.z, rd2 = ex * ex + ez * ez;
            // Keep nearby trees even off-screen so their shadows still fall into view.
            if (!FR.sphere(r.hitCenter(), r.hitRadius() * 3 + 3) && rd2 > 70.0f * 70.0f) continue;
            if ((RES_DEFS[r.type].tree || r.type == RES_BERRY) && rd2 > 140.0f * 140.0f) drawTreeLOD(r);
            else if (!RES_DEFS[r.type].tree && rd2 > 300.0f * 300.0f) continue;
            else drawResourceSway(r);
        }
        if (c.lod == 1 || c.lod == 2)  // near chunks mesh their trees as blocks; far ones draw simplified trees
            for (auto& r : c.trees)
                if (FR.sphere(r.hitCenter(), r.hitRadius() * 3 + 3)) drawTreeLOD(r);
        if (d2 < 110.0f * 110.0f)
            for (auto& d : c.decor) {
                float ex = d.pos.x - eye.x, ez = d.pos.z - eye.z;
                float lim = d.type == DEC_GRASS ? 55.0f : 75.0f;
                if (ex * ex + ez * ez < lim * lim && FR.sphere(d.pos, 1.5f)) drawDecor(d);
            }
        for (auto& r : c.ruins)
            if (FR.sphere(r.c, 14)) drawRuin(r);
    }
    for (auto& kv : W.chunks)
        for (auto& r : kv.second.res) r.shake = std::max(0.0f, r.shake - 0.016f);
    for (int k = 0; k < ARENA_COUNT; k++)
        if (FR.sphere(g_arenas[k].pos, g_arenas[k].radius + 16) && len(g_arenas[k].pos - eye) < 700) drawArena(k);
    for (auto& pc : pieces) {
        v3 c = pieceCenter(pc);
        if (FR.sphere(c, 2.5f) && len(c - eye) < 400) drawPiece(pc, false, false);
    }
    if (ghostShow && !dead) {
        if (ghostVoxel) {
            v3 o{ghost.x * VOX, ghost.y * VOX, ghost.z * VOX};
            boxB({o, o + v3{VOX, VOX, VOX}}, ghostValid ? v3{0.3f, 1.0f, 0.4f} : v3{1.0f, 0.25f, 0.2f}, 0.3f, 0.6f);
        } else drawPiece(ghost, true, ghostValid);
    }
    for (auto& ft : fallingTrees) {  // toppling trees
        m4 Rm = rotAxis(ft.axis, std::min(ft.ang, PI * 0.5f));
        for (auto& b : ft.blocks) {
            int tl = blockTile(b.t, 0);
            m4 M = translate(ft.pivot) * Rm * translate(b.rel) * scale({VOX * 0.5f, VOX * 0.5f, VOX * 0.5f});
            DL.opaque[MESH_CUBE].push_back(mkInst(M, blockBaseColor(b.t), 1, 0.2f, 0, 0, 100.0f + tl));
        }
    }
    if (!dead && !menuOpen) {  // Minecraft-style outline on the targeted block
        std::vector<Box> ob;
        if (aimedOutline(ob))
            for (auto& b0 : ob) {
                const float e = 0.004f, t = 0.006f;  // boxB pads by 0.02
                v3 mn = b0.mn - v3{e, e, e}, mx = b0.mx + v3{e, e, e};
                v3 c[2] = {mn, mx};
                for (int i = 0; i < 2; i++)
                    for (int j = 0; j < 2; j++) {
                        float y = c[i].y, z = c[j].z, x = c[i].x;
                        boxB({v3{mn.x, y - t, z - t}, v3{mx.x, y + t, z + t}}, {0.02f, 0.02f, 0.02f}, 0.8f);  // along x
                        boxB({v3{c[j].x - t, y - t, mn.z}, v3{c[j].x + t, y + t, mx.z}}, {0.02f, 0.02f, 0.02f}, 0.8f);  // along z
                        boxB({v3{x - t, mn.y, z - t}, v3{x + t, mx.y, z + t}}, {0.02f, 0.02f, 0.02f}, 0.8f);  // along y
                    }
            }
    }
    if (mineFrac > 0.02f) {  // cracking overlay on the block being mined
        float h = VOX * 0.5f + 0.03f;
        addB(MESH_CUBE, translate(mineCell) * scale({h, h, h}), {0.05f, 0.04f, 0.03f}, 0.15f + mineFrac * 0.45f, 0, 0, 0);
    }
    for (auto& m : mobs)
        if (FR.sphere(m.center, 3)) drawMob(m);
    drawBoss();
    drawLife();
    for (auto& d : drops) {
        float t = (float)gtime;
        v3 c = d.p + v3{0, 0.15f * std::sin(t * 3.0f + d.p.x), 0};
        int tl = itemTile(d.item);
        if (isPieceItem(d.item) && !flatPiece(d.item) && len(d.p - eye) < 40) {
            drawPieceModel(d.item, translate(c + v3{0, 0.2f, 0}) * rotY(t * 1.5f + d.p.z) * scale({0.6f, 0.6f, 0.6f}), false);
            continue;
        }
        const uint8_t* spr = tl < 0 ? iconSprite(d.item) : nullptr;
        if (spr && len(d.p - eye) < 40) { voxelSprite(spr, translate(c + v3{0, 0.25f, 0}) * rotY(t * 1.5f + d.p.z) * scale({0.75f, 0.75f, 0.75f}), 0); continue; }
        DL.opaque[MESH_CUBE].push_back(mkInst(translate(c) * rotY(t * 1.5f + d.p.z) * scale({0.28f, 0.28f, 0.28f}), itemColor(d.item), 1, 0.8f, 0.2f, tl >= 0 ? 0.0f : 0.25f, tl >= 0 ? 100.0f + tl : 0.0f));
    }
    if (g_bobber.active) {  // fishing: a red-and-cream bobber and a thin line back to the rod tip
        v3 bp = g_bobber.p;
        addO(MESH_CUBE, translate(bp + v3{0, 0.06f, 0}) * scale({0.09f, 0.06f, 0.09f}), {0.9f, 0.86f, 0.76f}, 0.5f);
        addO(MESH_CUBE, translate(bp - v3{0, 0.05f, 0}) * scale({0.09f, 0.06f, 0.09f}), {0.72f, 0.2f, 0.14f}, 0.5f);
        v3 tip = eye + camR * 0.35f + camU * 0.05f + camF * 1.1f;
        addO(MESH_CYL, segment(tip, bp + v3{0, 0.1f, 0}, 0.008f), {0.85f, 0.82f, 0.74f}, 0.3f);
    }
    for (auto& p : projs) addB(MESH_SPHERE, translate(p.p) * scale({p.r, p.r, p.r}), p.col, 0.9f, 0.6f, 0, 1.5f);
    // Particles are flat little squares facing the camera (block-game style); they shrink away instead of fading.
    for (auto& p : parts) {
        float a = clampf(p.life / p.max * 2, 0, 1);
        float s = p.size * (0.35f + 0.65f * a) * 1.1f;
        m4 Bb = basis(camR, v3{0, 0, 0} - camF, camU, p.p);
        addO(MESH_QUAD, Bb * scale({s, 1, s}), p.c, 0.2f, 0, p.emis);
    }
    for (auto& t : tracers) {
        float a = clampf(t.life / t.max, 0, 1);
        addB(MESH_CYL, segment(t.a, t.b, t.w), t.c, a, 0, 0, 2.5f);
        addB(MESH_CYL, segment(t.a, t.b, t.w * 3), t.c, a * 0.25f, 0, 0, 2.0f);
    }
    drawLiquids();
    g_hotLights.clear();
    drawLavaLakes(g_hotLights);
    drawFire(g_hotLights);
    {  // the sea: real water cells near the camera, a flat surface beyond (same height and look as any water cell)
        const int half = 40;
        int cx = vfloor(eye.x), cz = vfloor(eye.z);
        drawSeaNear(cx, cz, half);
        if (terrainHeight(eye.x, eye.z) < eye.y + 1.0f) {  // far plane (kept out of caves below sea level)
            float y = SEA_LEVEL - VOX * 0.125f, x0 = (cx - half) * VOX, x1 = (cx + half) * VOX, z0 = (cz - half) * VOX, z1 = (cz + half) * VOX, F = 3000;
            drawSeaStrip(x0 - F, x1 + F, z1, z1 + F, y);   // the four pieces around the near square
            drawSeaStrip(x0 - F, x1 + F, z0 - F, z0, y);
            drawSeaStrip(x0 - F, x0, z0, z1, y);
            drawSeaStrip(x1, x1 + F, z0, z1, y);
        }
    }
    if (!dead) drawViewmodel();
}

// ============================================================ HUD
static void hRect(float x, float y, float w, float h, v4 c) {
    float u = (R.atlasW - 2) / (float)R.atlasW, v = (R.atlasH - 2) / (float)R.atlasH;
    HudVert a{x, y, u, v, c.x, c.y, c.z, c.w}, b{x + w, y, u, v, c.x, c.y, c.z, c.w}, cc{x + w, y + h, u, v, c.x, c.y, c.z, c.w}, d{x, y + h, u, v, c.x, c.y, c.z, c.w};
    DL.hud.insert(DL.hud.end(), {a, b, cc, a, cc, d});
}

// ---- Hearth & Wild UI palette (docs/THEME.md) ----
static const v4 UI_WALNUT_D{0.118f, 0.090f, 0.071f, 0.94f};  // panel
static const v4 UI_WALNUT{0.180f, 0.141f, 0.106f, 0.95f};    // slot
static const v4 UI_WALNUT_DIM{0.130f, 0.100f, 0.080f, 0.95f};
static const v4 UI_OAK{0.290f, 0.227f, 0.165f, 0.95f};       // hover
static const v4 UI_BRASS{0.788f, 0.635f, 0.353f, 1.0f};
static const v4 UI_OCHRE{0.878f, 0.706f, 0.361f, 1.0f};
static const v4 UI_CREAM{0.937f, 0.890f, 0.784f, 1.0f};
static const v4 UI_INK{0.659f, 0.596f, 0.471f, 1.0f};
static const v4 UI_MOSS{0.498f, 0.627f, 0.353f, 1.0f};
static const v4 UI_EMBER{0.769f, 0.345f, 0.227f, 1.0f};
static const v4 UI_CRYSTAL{0.561f, 0.816f, 0.847f, 1.0f};
static v4 withA(v4 c, float a) { c.w = a; return c; }
static void hFrame(float x, float y, float w, float h, v4 c, float t) {
    hRect(x, y, w, t, c);
    hRect(x, y + h - t, w, t, c);
    hRect(x, y + t, t, h - 2 * t, c);
    hRect(x + w - t, y + t, t, h - 2 * t, c);
}
// A framed board: dark walnut, a brass trim and a darker inner edge.
static void hPanel(float x, float y, float w, float h, float alpha = 0.94f) {
    hRect(x, y, w, h, withA(UI_WALNUT_D, alpha));
    hFrame(x, y, w, h, withA(UI_BRASS, 0.75f * alpha), 1.5f);
    hFrame(x + 1.5f, y + 1.5f, w - 3, h - 3, v4{0.05f, 0.035f, 0.025f, 0.6f * alpha}, 2.0f);
}
// An inset slot: a slightly darker top-left edge so it reads as carved into the board.
static void hSlot(float x, float y, float s, v4 c) {
    hRect(x, y, s, s, c);
    hRect(x, y, s, 2, v4{0.04f, 0.03f, 0.02f, 0.55f});
    hRect(x, y + 2, 2, s - 2, v4{0.04f, 0.03f, 0.02f, 0.55f});
}
static float textW(const char* s, float size) { return strlen(s) * R.fontAdvance * size / R.fontCellH; }
static float hText1(float x, float y, float size, const char* s, v4 c) {
    float sc = size / R.fontCellH, adv = R.fontAdvance * sc, gw = R.fontCellW * sc;
    float x0 = x;
    for (const char* p = s; *p; p++) {
        int ch = (unsigned char)*p;
        if (ch < 32 || ch > 127) ch = '?';
        int idx = ch - 32;
        float u0 = (idx % 16) * R.fontCellW / (float)R.atlasW, v0 = (idx / 16) * R.fontCellH / (float)R.atlasH;
        float u1 = u0 + R.fontCellW / (float)R.atlasW, v1 = v0 + R.fontCellH / (float)R.atlasH;
        if (ch != ' ') {
            HudVert a{x, y, u0, v0, c.x, c.y, c.z, c.w}, b{x + gw, y, u1, v0, c.x, c.y, c.z, c.w}, cc{x + gw, y + size, u1, v1, c.x, c.y, c.z, c.w}, d{x, y + size, u0, v1, c.x, c.y, c.z, c.w};
            DL.hud.insert(DL.hud.end(), {a, b, cc, a, cc, d});
        }
        x += adv;
    }
    return x - x0;
}
static float hText(float x, float y, float size, const char* s, v4 c) {
    hText1(x + 2, y + 2, size, s, {0, 0, 0, c.w * 0.6f});
    return hText1(x, y, size, s, c);
}
static void hTextC(float cx, float y, float size, const char* s, v4 c) { hText(cx - textW(s, size) / 2, y, size, s, c); }
static bool project(v3 p, float& sx, float& sy) {
    v4 c = mulv(VP, V4(p, 1));
    if (c.w < 0.1f) return false;
    sx = (c.x / c.w * 0.5f + 0.5f) * HW;
    sy = (c.y / c.w * 0.5f + 0.5f) * HH;
    return true;
}
[[maybe_unused]] static std::string costStr(const int* cost) {
    std::string s;
    for (int i = 0; i < IT_COUNT; i++)
        if (cost[i]) {
            char b[32];
            snprintf(b, sizeof b, "%s%d %s", s.empty() ? "" : ", ", cost[i], ITEM_NAMES[i]);
            s += b;
        }
    return s;
}

// ---------------- item icons (8x8 pixel art, drawn from the block atlas or a small pattern) ----------------
static const char* ICON_STICK[8] = {"......h.", ".....h..", "....h...", "...h....", "..h.....", ".h......", "h.......", "........"};
static const char* ICON_AXE[8] = {"....ccc.", "....cch.", ".....hd.", "....h...", "...h....", "..h.....", ".h......", "........"};
static const char* ICON_PICK[8] = {".cccc...", "c...hc..", "...h..c.", "..h...c.", ".h......", "h.......", "........", "........"};
static const char* ICON_SWORD[8] = {"......cw", ".....cwc", "....cwc.", "...cwc..", "d.cwc...", ".dhc....", ".hd.....", "h..d...."};
static const char* ICON_DRILL[8] = {"........", "........", "dddcc...", "ddddcccc", "dddcc...", "hh......", "hh......", "........"};
static const char* ICON_GUN[8] = {"........", "........", "dddddccc", "dddddddd", "hh..c...", "hh......", "hh......", "........"};
static const char* ICON_GEM[8] = {"........", "...cc...", "..cwcc..", ".cwcccd.", ".ccccdd.", "..ccdd..", "...dd...", "........"};
static const char* ICON_BOX[8] = {"........", ".dddddd.", ".dccccd.", ".dcwccd.", ".dccccd.", ".dccccd.", ".dddddd.", "........"};
static const char* ICON_DOOR[8] = {"..dddd..", "..dccd..", "..dccd..", "..dccw..", "..dccd..", "..dccd..", "..dccd..", "..dddd.."};
static const char* ICON_FIRE[8] = {"...c....", "..cwc...", "..cwwc..", ".cwwwc..", "..cwc...", ".hhhhhh.", "h.h..h.h", "........"};
static const char* ICON_SHEARS[8] = {"c.....c.", ".c...c..", "..c.c...", "...c....", "..d.d...", ".dd.dd..", "d.d.d.d.", ".d...d.."};
static const char* ICON_BUCKET[8] = {"........", "d......d", "dccccccd", ".dccccd.", ".dccccd.", ".dccccd.", "..dddd..", "........"};
static const char* ICON_WBUCKET[8] = {"........", "d......d", "dwwwwwwd", ".dccccd.", ".dccccd.", ".dccccd.", "..dddd..", "........"};
static const char* ICON_HELMET[8] = {"........", "..cccc..", ".cwcccc.", ".cccccc.", ".cd..dc.", ".c....c.", "........", "........"};
static const char* ICON_CHEST[8] = {".cc..cc.", "cwccccdc", "cccccccc", ".cccccc.", ".cccccc.", ".cccccc.", ".dddddd.", "........"};
static const char* ICON_LEGS[8] = {".cccccc.", ".cwcccc.", ".ccddcc.", ".cc..cc.", ".cc..cc.", ".cc..cc.", ".dd..dd.", "........"};
static const char* ICON_BOOTS[8] = {"........", "........", ".cc..cc.", ".cc..cc.", ".cw..cw.", "ccc.ccc.", "ddd.ddd.", "........"};
static const char* ICON_BELT[8] = {"........", "........", "hhhhhhhh", "hwhccchh", "hhhcdchh", "hhhhhhhh", "........", "........"};
static const char* ICON_BONE[8] = {"ww......", "wcc.....", ".ccc....", "..ccc...", "...ccc..", "....ccc.", ".....ccw", "......ww"};
static const char* ICON_MEAT[8] = {"........", "..cccc..", ".cccccc.", "ccwcccdc", "cccccccd", ".cccccd.", "..dddw..", ".....ww."};
static const char* ICON_LEATHER[8] = {"........", ".cc..cc.", "cccccccc", "cwcccccc", "cccccccd", "cccccccd", ".cc..dd.", "........"};
static const char* ICON_LAMP[8] = {"..cccc..", "..cwwc..", "..cccc..", "...hh...", "...hh...", "...hh...", "...hh...", "..hhhh.."};

static void hQuad(v2 a, v2 b, v2 c, v2 d, v4 col) {
    float u = (R.atlasW - 2) / (float)R.atlasW, v = (R.atlasH - 2) / (float)R.atlasH;
    HudVert A{a.x, a.y, u, v, col.x, col.y, col.z, col.w}, B{b.x, b.y, u, v, col.x, col.y, col.z, col.w}, C{c.x, c.y, u, v, col.x, col.y, col.z, col.w}, D{d.x, d.y, u, v, col.x, col.y, col.z, col.w};
    DL.hud.insert(DL.hud.end(), {A, B, C, A, C, D});
}
// Isometric textured box inside the unit cube [x0,x1]x[y0,y1]x[z0,z1]; visible faces: top (y1), front-left (z1), front-right (x1).
static void isoBox(float ox, float oy, float S, v3 c, int tTop, int tLeft, int tRight, v3 mn, v3 mx) {
    float H = S * 0.56f;
    auto P = [&](float x, float y, float z) { return v2{ox + (x - z) * S * 0.5f, oy + (x + z) * S * 0.25f + (1.0f - y) * H}; };
    // Texture tiles are TS x TS; small icons are drawn with fewer, bigger cells (N per edge).
    const int TS = 16, A = 256, N = S >= 34 ? 16 : 8, step = TS / N;
    auto texel = [&](int tl, int i, int j, float shade) {
        i = std::clamp(i, 0, N - 1) * step; j = std::clamp(j, 0, N - 1) * step;
        const uint8_t* px = &R.blockPx[(((tl / 16) * TS + j) * A + (tl % 16) * TS + i) * 4];
        return v4{std::min(1.0f, c.x * px[0] / 128.0f * shade), std::min(1.0f, c.y * px[1] / 128.0f * shade), std::min(1.0f, c.z * px[2] / 128.0f * shade), 1};
    };
    const float e = 1.0f / N, g = 0.004f;  // texel size, tiny overlap to hide seams
    // Baked lighting: light from the upper left. The top is brightest toward the back corner, sides darken toward the
    // bottom, and the edges facing the light get a thin highlight so the block reads as a solid.
    int topRow = (int)std::floor((1 - mx.y) * N + 0.01f);
    auto topShade = [&](int a, int b) {
        float s = 1.08f - 0.16f * (a + b) / (2.0f * N);
        if (a == (int)std::floor(mn.x * N + 0.01f) || b == (int)std::floor(mn.z * N + 0.01f)) s *= 1.12f;  // back edges catch the light
        return s;
    };
    auto sideShade = [&](float base, int r, bool lit, bool corner) {
        float s = base * (1.02f - 0.22f * (r - topRow) / (float)N);
        if (r == topRow) s *= 1.14f;  // top lip
        if (lit) s *= 1.06f;
        if (corner) s *= 0.94f;
        return s;
    };
    for (int a = (int)std::floor(mn.x * N + 0.01f); a < (int)std::ceil(mx.x * N - 0.01f); a++)
        for (int b = (int)std::floor(mn.z * N + 0.01f); b < (int)std::ceil(mx.z * N - 0.01f); b++) {
            float x0 = a * e, z0 = b * e;
            hQuad(P(x0 - g, mx.y, z0 - g), P(x0 + e + g, mx.y, z0 - g), P(x0 + e + g, mx.y, z0 + e + g), P(x0 - g, mx.y, z0 + e + g), texel(tTop, a, b, topShade(a, b)));
        }
    for (int a = (int)std::floor(mn.x * N + 0.01f); a < (int)std::ceil(mx.x * N - 0.01f); a++)
        for (int r = (int)std::floor((1 - mx.y) * N + 0.01f); r < (int)std::ceil((1 - mn.y) * N - 0.01f); r++) {
            float x0 = a * e, y1 = 1 - r * e;
            hQuad(P(x0 - g, y1 + g, mx.z), P(x0 + e + g, y1 + g, mx.z), P(x0 + e + g, y1 - e - g, mx.z), P(x0 - g, y1 - e - g, mx.z), texel(tLeft, a, r, sideShade(0.8f, r, a == 0, x0 + e >= mx.x - 0.001f)));
        }
    for (int b = (int)std::floor(mn.z * N + 0.01f); b < (int)std::ceil(mx.z * N - 0.01f); b++)
        for (int r = (int)std::floor((1 - mx.y) * N + 0.01f); r < (int)std::ceil((1 - mn.y) * N - 0.01f); r++) {
            float z0 = b * e, y1 = 1 - r * e;
            hQuad(P(mx.x, y1 + g, z0 + e + g), P(mx.x, y1 + g, z0 - g), P(mx.x, y1 - e - g, z0 - g), P(mx.x, y1 - e - g, z0 + e + g), texel(tRight, N - 1 - b, r, sideShade(0.6f, r, z0 + e >= mx.z - 0.001f, false)));
        }
}

// The painted sprite for an item (null if it has none and is drawn another way).
static const uint8_t* iconSprite(int id) {
    static std::unordered_map<int, const uint8_t*> cache;
    auto it = cache.find(id);
    if (it != cache.end()) return it->second;
    int key = id;
    if (isPieceItem(id) && id - ID_PIECE < PIECE_COUNT) key = -(1000 + (int)PIECES[id - ID_PIECE].shape);
    if (isBlueprintItem(id)) key = ID_BLUEPRINT;
    if (isDocItem(id)) key = -(2000 + docKindOf(id));  // notebook, page, book
    const uint8_t* found = nullptr;
    for (auto& sp : ICON_SPRITES)
        if (sp.id == key) { found = sp.px; break; }
    cache[id] = found;
    return found;
}
static void drawIcon(int id, float x, float y, float sz) {
    v3 c = itemColor(id);
    float p = sz / 8;
    int tl = itemTile(id);
    if ((isPlantItem(id) || isSaplingItem(id)) && !R.blockPx.empty()) {  // plants: the flat sprite
        float q = sz / 16;
        for (int j = 0; j < 16; j++)
            for (int i = 0; i < 16; i++) {
                const uint8_t* px = &R.blockPx[(((tl / 16) * 16 + j) * 256 + (tl % 16) * 16 + i) * 4];
                if (px[3] < 128) continue;
                hRect(x + i * q, y + j * q, q + 0.6f, q + 0.6f, {std::min(1.0f, c.x * px[0] / 128.0f), std::min(1.0f, c.y * px[1] / 128.0f), std::min(1.0f, c.z * px[2] / 128.0f), 1});
            }
        return;
    }
    if (tl >= 0 && !R.blockPx.empty()) {
        // 3D isometric block icon
        PieceShape sh = isPieceItem(id) ? PIECES[id - ID_PIECE].shape : SH_VOXEL;
        uint8_t b = id < IT_COUNT ? itemBlock(id) : (uint8_t)B_AIR;
        int tTop = b != B_AIR ? blockTile(b, 2) : tl, tSide = b != B_AIR ? blockTile(b, 0) : tl;
        float ox = x + sz * 0.5f, oy = y + sz * 0.02f, S = sz * 0.98f;
        if (sh == SH_FENCE) {  // two posts joined by rails, drawn back to front
            isoBox(ox, oy, S, c, tl, tl, tl, {0.08f, 0, 0.4f}, {0.3f, 1, 0.6f});
            isoBox(ox, oy, S, c, tl, tl, tl, {0.3f, 0.55f, 0.45f}, {0.7f, 0.7f, 0.55f});
            isoBox(ox, oy, S, c, tl, tl, tl, {0.3f, 0.2f, 0.45f}, {0.7f, 0.35f, 0.55f});
            isoBox(ox, oy, S, c, tl, tl, tl, {0.7f, 0, 0.4f}, {0.92f, 1, 0.6f});
        } else if (sh == SH_STONEWALL) {
            isoBox(ox, oy, S, c, tl, tl, tl, {0.0f, 0, 0.3f}, {0.3f, 1, 0.7f});
            isoBox(ox, oy, S, c, tl, tl, tl, {0.3f, 0, 0.35f}, {0.7f, 0.8f, 0.65f});
            isoBox(ox, oy, S, c, tl, tl, tl, {0.7f, 0, 0.3f}, {1.0f, 1, 0.7f});
        } else if (sh == SH_SLAB) isoBox(ox, oy, S, c, tTop, tSide, tSide, {0, 0, 0}, {1, 0.5f, 1});
        else if (sh == SH_STAIRS) {
            isoBox(ox, oy, S, c, tTop, tSide, tSide, {0, 0, 0}, {1, 1, 0.5f});
            isoBox(ox, oy, S, c, tTop, tSide, tSide, {0, 0, 0.5f}, {1, 0.5f, 1});
        } else if (sh == SH_CHEST) isoBox(ox, oy, S, c, TL_CHEST_TOP, TL_CHEST_FRONT, TL_CHEST_SIDE, {0, 0, 0}, {1, 1, 1});
        else isoBox(ox, oy, S, c, tTop, tSide, tSide, {0, 0, 0}, {1, 1, 1});
        return;
    }
    if (const uint8_t* spr = iconSprite(id)) {  // painted 16x16 sprite (tools/icons.py)
        float q = sz / 16;
        for (int j = 0; j < 16; j++)
            for (int i = 0; i < 16; i++) {
                const uint8_t* px = spr + (j * 16 + i) * 4;
                if (px[3] < 128) continue;
                hRect(x + i * q, y + j * q, q + 0.6f, q + 0.6f, {px[0] / 255.0f, px[1] / 255.0f, px[2] / 255.0f, 1});
            }
        return;
    }
    const char** pat = ICON_GEM;
    if (id == IT_STICK) pat = ICON_STICK;
    if (id == IT_BONE) pat = ICON_BONE;
    if (id == IT_RAW_MEAT || id == IT_COOKED_MEAT) pat = ICON_MEAT;
    if (id == IT_LEATHER) pat = ICON_LEATHER;
    if (isArmorItem(id)) { static const char** P4[4] = {ICON_HELMET, ICON_CHEST, ICON_LEGS, ICON_BOOTS}; pat = P4[armorPart(id)]; }
    if (isTrinketItem(id)) {
        int k = id - ID_TRINKET;
        pat = k == TR_TORCH ? ICON_BELT : (k == TR_SPRINT || k == TR_JUMP || k == TR_DASH) ? ICON_BOOTS : ICON_GEM;
    }
    if (id == IT_BUCKET) pat = ICON_BUCKET;
    if (id == IT_WATER_BUCKET) { pat = ICON_WBUCKET; c = {0.72f, 0.74f, 0.78f}; }
    if (isToolItem(id)) {
        switch (TOOLS[id - ID_TOOL].kind) {
        case TK_STICK: pat = ICON_STICK; break;
        case TK_AXE: pat = ICON_AXE; break;
        case TK_PICK: pat = ICON_PICK; break;
        case TK_SWORD: pat = ICON_SWORD; break;
        case TK_DRILL: pat = ICON_DRILL; break;
        case TK_SHEARS: pat = ICON_SHEARS; break;
        default: pat = ICON_GUN; break;
        }
    } else if (isPieceItem(id)) {
        PieceShape sh = PIECES[id - ID_PIECE].shape;
        pat = sh == SH_DOOR ? ICON_DOOR : sh == SH_CAMPFIRE ? ICON_FIRE : sh == SH_LAMP ? ICON_LAMP : ICON_BOX;
    }
    v3 wood{0.55f, 0.37f, 0.2f};
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++) {
            char ch = pat[j][i];
            if (ch == '.') continue;
            v3 col = ch == 'h' ? wood : ch == 'd' ? c * 0.6f : ch == 'w' ? lerp3(c, v3{1, 1, 1}, 0.55f) : c;
            if (id == IT_WATER_BUCKET && ch == 'c') col = {0.25f, 0.45f, 0.95f};
            if (id == IT_STICK) col = wood;
            hRect(x + i * p, y + j * p, p + 0.6f, p + 0.6f, {col.x, col.y, col.z, 1});
        }
}
static void drawSlotContents(const Slot& sl, float x, float y, float sz, float ui) {
    if (sl.item < 0) return;
    drawIcon(sl.item, x + sz * 0.16f, y + sz * 0.12f, sz * 0.68f);
    if (sl.count > 1) {
        char b[16];
        snprintf(b, sizeof b, "%d", sl.count);
        float ts = 18 * ui;
        hText(x + sz - textW(b, ts) - 3 * ui + 1, y + sz - ts - 1 * ui + 1, ts, b, {0, 0, 0, 0.8f});
        hText(x + sz - textW(b, ts) - 3 * ui, y + sz - ts - 1 * ui, ts, b, UI_CREAM);
    }
}

// ---------------- recipe book (C): shapes to lay out in a crafting grid ----------------
static int recipeIcon(const Recipe& r) {
    if (r.kind == RK_ITEM) return r.value;
    if (r.kind == RK_TOOL) return ID_TOOL + r.value;
    return r.kind == RK_ARMOR ? IT_IRON : IT_GEL;  // upgrades: a stand-in icon
}
static void drawCraftMenu(float ui) {
    const int cols = 4;
    int rows = (RECIPE_COUNT + cols - 1) / cols;
    float cw = 400 * ui, rowH = 52 * ui, gap = 10 * ui;
    float w = cols * cw + (cols + 1) * gap, h = rows * rowH + 120 * ui;
    float x0 = (HW - w) / 2, y0 = std::max(6.0f, (HH - h) / 2);
    hRect(0, 0, HW, HH, {0.06f, 0.04f, 0.03f, 0.45f});
    hPanel(x0, y0, w, h);
    hTextC(HW / 2, y0 + 10 * ui, 30 * ui, "Recipe book  (TAB / ESC to close)", UI_OCHRE);
    const char* hoverDesc = nullptr;
    for (int i = 0; i < RECIPE_COUNT; i++) {
        const Recipe& r = RECIPES[i];
        float x = x0 + gap + (i / rows) * (cw + gap), y = y0 + 54 * ui + (i % rows) * rowH;
        bool hover = mouseX >= x && mouseX < x + cw && mouseY >= y && mouseY < y + rowH;
        bool unlocked = recipeUnlocked(i), owned = recipeOwned(i) && r.kind != RK_ITEM;
        hRect(x, y, cw, rowH - 4 * ui, owned ? v4{0.22f, 0.27f, 0.14f, 0.6f} : hover ? withA(UI_OAK, 0.8f) : withA(UI_WALNUT, 0.6f));
        // the shape, cell by cell
        float cs = 16 * ui, gx = x + 6 * ui, gy = y + 3 * ui;
        for (int cy = 0; cy < 3; cy++)
            for (int cx = 0; cx < 3; cx++) {
                hSlot(gx + cx * (cs + 1), gy + cy * (cs + 1), cs, {0.07f, 0.055f, 0.04f, 0.9f});
                if (cx < r.pw && cy < r.ph && r.cells[cy * 3 + cx] >= 0) drawIcon(r.cells[cy * 3 + cx], gx + cx * (cs + 1), gy + cy * (cs + 1), cs);
            }
        drawIcon(recipeIcon(r), x + 64 * ui, y + 10 * ui, 32 * ui);
        v4 tc = owned ? v4{0.6f, 1, 0.6f, 1} : unlocked ? UI_CREAM : v4{0.6f, 0.6f, 0.65f, 1};
        hText(x + 104 * ui, y + 4 * ui, 21 * ui, r.name, tc);
        int need = std::max(r.pw, r.ph);
        char b[96];
        snprintf(b, sizeof b, "%s%s%s", need <= 2 ? "by hand 2x2" : "crafting table 3x3",
                 r.station == ST_FORGE ? ", next to a Forge" : r.station == ST_ANVIL ? ", next to the Anvil" : "",
                 !unlocked ? (r.req == 1 ? "  (Warden Core)" : "  (Colossus Heart)") : owned ? "  (owned)" : "");
        hText(x + 104 * ui, y + 30 * ui, 16 * ui, b, withA(UI_INK, 0.95f));
        if (hover) hoverDesc = r.desc;
    }
    float yb = y0 + 54 * ui + rows * rowH + 10 * ui;
    if (hoverDesc && *hoverDesc) hTextC(HW / 2, yb, 22 * ui, hoverDesc, UI_CREAM);
    hTextC(HW / 2, yb + 30 * ui, 18 * ui, "Lay the shape out in a crafting grid (E: 2x2 by hand, Crafting table: 3x3) and take the result.", withA(UI_CREAM, 0.9f));
    menuClick = false;
}

// ---------------- inventory: hotbar, backpack and an open chest ----------------
// LMB picks up / places / swaps a stack, RMB takes half or places one, Shift+LMB moves a stack across.
static int rangeAdd(std::vector<Slot>& c, int b, int e, int item, int n) {
    int mx = stackMax(item);
    for (int i = b; i < e && n > 0; i++)
        if (c[i].item == item && c[i].count < mx) { int k = std::min(n, mx - c[i].count); c[i].count = (int16_t)(c[i].count + k); n -= k; }
    for (int i = b; i < e && n > 0; i++)
        if (c[i].item < 0) { int k = std::min(n, mx); c[i].item = (int16_t)item; c[i].count = (int16_t)k; n -= k; }
    return n;
}
// Shift held with the button down: every slot the mouse passes over is shift-clicked once (quick-moving a row).
static std::vector<const Slot*> g_dragDone;
static void slotClick(Slot& sl, bool right, bool shift, int region, std::vector<Slot>* chest) {
    if (shift && !right) {
        if (sl.item < 0) return;
        if ((region == 0 || region == 1) && (isArmorItem(sl.item) || isTrinketItem(sl.item))) {  // wear it
            int target = -1;
            if (isArmorItem(sl.item)) target = armorPart(sl.item);
            else for (int i = EQUIP_ARMOR; i < EQUIP_ARMOR + EQUIP_BELT; i++) if (equip[i].item < 0) { target = i; break; }
            if (target >= 0) { std::swap(equip[target], sl); syncEquip(); return; }
        }
        if ((region == 0 || region == 1) && (g_potShape == SH_RACK || g_potShape == SH_KILN) && potteryShiftClick(sl)) return;  // pots onto the rack / into the kiln
        if ((region == 0 || region == 1) && openFurnaceKey >= 0) {  // furnace open: smeltables to the input, fuel to the fuel slot
            auto it = furnaces.find(openFurnaceKey);
            if (it != furnaces.end()) {
                Slot* dst = smeltResult(sl.item) >= 0 ? &it->second.in : fuelTime(sl.item) > 0 ? &it->second.fuel : nullptr;
                if (dst && (dst->item < 0 || dst->item == sl.item)) {
                    int have = dst->item < 0 ? 0 : dst->count, k = std::min((int)sl.count, stackMax(sl.item) - have);
                    if (k > 0) {
                        dst->item = sl.item;
                        dst->count = (int16_t)(have + k);
                        sl.count = (int16_t)(sl.count - k);
                        if (sl.count <= 0) sl = Slot{};
                    }
                }
                return;
            }
        }
        if ((region == 0 || region == 1) && g_terminalKey >= 0) {  // terminal open: shift-click stores it in the network
            int ti = pieceIndexByKey(g_terminalKey);
            if (ti >= 0 && terminalPowered(g_terminalKey)) {
                int left2 = storageAdd(storageCrates(ti), sl.item, sl.count);
                sl.count = (int16_t)left2;
                if (left2 <= 0) sl = Slot{};
            }
            return;
        }
        int left = sl.count;
        if (region == 2 || region == 3) left = rangeAdd(pack, 0, packSize, sl.item, left);                 // chest / grid -> pack
        else if (chest) left = rangeAdd(*chest, 0, (int)chest->size(), sl.item, left);                     // pack -> chest
        else if (region == 0) left = rangeAdd(pack, HOTBAR, packSize, sl.item, left);                       // hotbar -> backpack
        else left = rangeAdd(pack, 0, HOTBAR, sl.item, left);                                               // backpack -> hotbar
        sl.count = (int16_t)left;
        if (left <= 0) sl = Slot{};
        return;
    }
    Slot& cur = cursorSlot;
    if (!right) {
        if (cur.item < 0) { cur = sl; sl = Slot{}; return; }
        if (sl.item < 0) { sl = cur; cur = Slot{}; return; }
        if (sl.item == cur.item) {
            int k = std::min((int)cur.count, stackMax(sl.item) - sl.count);
            sl.count = (int16_t)(sl.count + k);
            cur.count = (int16_t)(cur.count - k);
            if (cur.count <= 0) cur = Slot{};
            return;
        }
        std::swap(sl, cur);
        return;
    }
    if (cur.item < 0) {
        if (sl.item < 0) return;
        int k = (sl.count + 1) / 2;
        cur.item = sl.item;
        cur.count = (int16_t)k;
        sl.count = (int16_t)(sl.count - k);
        if (sl.count <= 0) sl = Slot{};
        return;
    }
    if (sl.item < 0 || (sl.item == cur.item && sl.count < stackMax(sl.item))) {
        sl.item = cur.item;
        sl.count = (int16_t)(sl.count + 1);
        if (--cur.count <= 0) cur = Slot{};
    }
}

// ---------------- pottery stations and the note reader ----------------
static bool potBtn(float x, float y, float w, float h, const char* label, float ui, bool enabled, bool active = false) {
    bool hover = mouseX >= x && mouseX < x + w && mouseY >= y && mouseY < y + h;
    hRect(x, y, w, h, !enabled ? UI_WALNUT_DIM : active ? v4{0.42f, 0.33f, 0.18f, 0.95f} : hover ? withA(UI_OAK, 0.95f) : UI_WALNUT);
    hFrame(x, y, w, h, withA(UI_BRASS, enabled ? 0.6f : 0.2f), 1.0f);
    float ts = std::min(20 * ui, h * 0.62f);
    hTextC(x + w / 2, y + (h - ts) / 2, ts, label, enabled ? UI_CREAM : withA(UI_CREAM, 0.4f));
    if (hover && enabled && menuClick) { menuClick = false; audio::play(SFX_UI, 0.5f, 1.15f); return true; }
    return false;
}
// Word-wrapped text; returns the height used. draw=false only measures.
static float wrapText(float x, float y, float w, float size, const std::string& s, v4 c, bool draw = true, float clipTop = -1e9f, float clipBot = 1e9f) {
    float lh = size * 1.25f, yy = y;
    size_t i = 0;
    while (i <= s.size()) {
        size_t e = s.find('\n', i);
        if (e == std::string::npos) e = s.size();
        std::string para = s.substr(i, e - i), line;
        size_t j = 0;
        auto flush = [&]() {
            if (draw && yy >= clipTop && yy + size <= clipBot) hText(x, yy, size, line.c_str(), c);
            yy += lh;
            line.clear();
        };
        while (j < para.size()) {
            size_t sp = para.find(' ', j);
            if (sp == std::string::npos) sp = para.size();
            std::string word = para.substr(j, sp - j);
            std::string tryl = line.empty() ? word : line + " " + word;
            if (!line.empty() && textW(tryl.c_str(), size) > w) { flush(); line = word; }
            else line = tryl;
            j = sp + 1;
        }
        flush();
        i = e + 1;
    }
    return yy - y;
}
static void potSlot(float x, float y, float sz, const Slot& s, const Slot*& hover, float ui, const char* tip = nullptr) {
    bool hv = mouseX >= x && mouseX < x + sz && mouseY >= y && mouseY < y + sz;
    hSlot(x, y, sz, hv ? UI_OAK : UI_WALNUT);
    drawSlotContents(s, x, y, sz, ui);
    if (hv && s.item >= 0) hover = &s;
    else if (hv && tip) hText(mouseX + 14 * ui, mouseY + 10 * ui, 18 * ui, tip, withA(UI_CREAM, 0.9f));
}
static bool slotHit(float x, float y, float sz) { return mouseX >= x && mouseX < x + sz && mouseY >= y && mouseY < y + sz && (menuClick || menuRClick); }
// One pot at a time between the cursor and a rack or kiln cell; shift sends it to the pack.
static void greenwareCell(Slot& cell, bool shift) {
    Slot& cur = cursorSlot;
    if (shift && cell.item >= 0) {
        if (potInv().room(cell.item) >= cell.count) { potInv().add(cell.item, cell.count); cell = Slot{}; }
        else potSay("No room in your pack.", false);
    } else if (cur.item < 0 && cell.item >= 0) { cur = cell; cell = Slot{}; }
    else if (cur.item >= 0 && pot::isGreenware(cur.item) && cell.item < 0) { cell = Slot{cur.item, 1}; if (--cur.count <= 0) cur = Slot{}; }
    else if (cur.item >= 0 && pot::isGreenware(cur.item) && cur.count == 1 && cell.item >= 0) std::swap(cur, cell);
    else if (cur.item >= 0 && cur.item == cell.item && cur.count < stackMax(cur.item)) { cur.count++; cell = Slot{}; }
    else if (cur.item >= 0) potSay("Only unfired pots go here.", false);
    syncInv();
    audio::play(SFX_UI, 0.4f, 1.1f);
    menuClick = menuRClick = false;
}

static void drawPotteryPanel(float fx, float fy, float sz, float gap, float ui, bool shift, bool& overPanel, const Slot*& hover) {
    float pw = 3 * (sz + gap) + 170 * ui, ph = 420 * ui;
    int pi = pieceIndexByKey(g_potKey);
    if (pi < 0) { potteryClose(); return; }
    v3 at = pieceCenter(pieces[pi]);
    if (len(at - P.pos) > 14.0f) { menuClose = true; return; }  // walked away
    const char* title = g_potShape == SH_RACK ? "Drying rack" : g_potShape == SH_KILN ? "Rough kiln" : g_potShape == SH_POTBENCH ? "Potter's bench" : "Study";
    hText(fx, fy - 32 * ui, 24 * ui, title, UI_OCHRE);
    hPanel(fx - 8 * ui, fy - 8 * ui, pw + 16 * ui, ph + 16 * ui);
    if (mouseX >= fx - 8 * ui && mouseX < fx + pw + 8 * ui && mouseY >= fy - 8 * ui && mouseY < fy + ph + 8 * ui) overPanel = true;
    float y = fy;
    char b[200];
    if (g_potShape == SH_RACK) {
        pot::Rack& r = g_pot.racks[g_potKey];
        for (int i = 0; i < pot::RACK_SLOTS; i++) {
            float x = fx + i * (sz + gap + 30 * ui);
            if (slotHit(x, y, sz)) greenwareCell(r.s[i], shift);
            pot::rackNormalize(r);
            potSlot(x, y, sz, r.s[i], hover, ui, "A wet pot to dry");
            float fr = pot::rackFrac(r, i);
            hRect(x, y + sz + 6 * ui, sz, 8 * ui, UI_WALNUT_D);
            v3 col = lerp3(v3{0.36f, 0.31f, 0.28f}, v3{0.86f, 0.78f, 0.62f}, fr);
            hRect(x, y + sz + 6 * ui, sz * fr, 8 * ui, {col.x, col.y, col.z, 1});
            const char* st = r.s[i].item < 0 ? "empty" : r.s[i].item == IT_POT_DRY ? "dry" : r.s[i].item == IT_POT_LEATHER ? "leather-hard" : "wet";
            hText(x, y + sz + 18 * ui, 16 * ui, st, withA(UI_CREAM, 0.85f));
        }
        y += sz + 50 * ui;
        int x0, y0, z0;
        x0 = pieces[pi].x; y0 = pieces[pi].y; z0 = pieces[pi].z;
        extern float g_rain;
        bool rained = g_rain > 0.3f && surfaceTop(x0, z0) <= y0 + 1;
        snprintf(b, sizeof b, "A pot dries in about %d s: dark and wet, then leather-hard, then pale and dry.", (int)pot::T.dry);
        y += wrapText(fx, y, pw, 18 * ui, rained ? "Rain is keeping the pots wet. A roof over the rack keeps them drying." : b, rained ? v4{0.92f, 0.55f, 0.4f, 1} : withA(UI_CREAM, 0.85f));
        y += wrapText(fx, y + 6 * ui, pw, 17 * ui, "Shift-click pots in your pack to set them on the rack. Fire only dry pots.", withA(UI_INK, 0.95f)) + 6 * ui;
    } else if (g_potShape == SH_KILN) {
        pot::Kiln& k = g_pot.kilns[g_potKey];
        static int64_t seenKey = -1;
        if (k.phase == pot::DONE && seenKey != g_potKey) { seenKey = g_potKey; potteryResultsSeen(); }
        if (k.phase != pot::DONE) seenKey = -1;
        for (int i = 0; i < pot::KILN_SLOTS; i++) {
            float x = fx + i * (sz + gap + 30 * ui);
            if (slotHit(x, y, sz)) {
                if (k.phase == pot::IDLE) greenwareCell(k.ware[i], shift);
                else if (k.phase == pot::DONE) {
                    if (!pot::kilnTakeSlot(k, i, potInv()) && k.ware[i].item >= 0) potSay("No room in your pack: it waits in the kiln.", false);
                    syncInv();
                    audio::play(SFX_PICKUP, 0.5f, 1.1f);
                    menuClick = menuRClick = false;
                } else { potSay("It's firing: wait for it to cool.", false); menuClick = menuRClick = false; }
            }
            potSlot(x, y, sz, k.ware[i], hover, ui, k.phase == pot::IDLE ? "A dry pot to fire" : nullptr);
            if (k.phase == pot::DONE && k.ware[i].item >= 0) hText(x, y + sz + 4 * ui, 15 * ui, pot::outcomeShort(k.outcome[i]), k.outcome[i] == pot::O_INTACT ? v4{0.70f, 0.80f, 0.50f, 1} : v4{0.92f, 0.55f, 0.4f, 1});
        }
        y += sz + 28 * ui;
        // firebox
        hText(fx, y + sz * 0.3f, 18 * ui, "Fuel", withA(UI_CREAM, 0.85f));
        float fxs = fx + 60 * ui;
        if (slotHit(fxs, y, sz)) {
            Slot& cur = cursorSlot;
            if (shift && k.fuel.item >= 0) { int left = packAdd(k.fuel.item, k.fuel.count); k.fuel.count = (int16_t)left; if (!left) k.fuel = Slot{}; }
            else if (cur.item < 0 || pot::isKilnFuel(cur.item)) slotClick(k.fuel, menuRClick, false, 3, nullptr);
            else potSay("The kiln burns logs.", false);
            syncInv();
            audio::play(SFX_UI, 0.4f, 1.1f);
            menuClick = menuRClick = false;
        }
        potSlot(fxs, y, sz, k.fuel, hover, ui, "A log (one per firing)");
        float bx = fxs + sz + 20 * ui, bw = (pw - (bx - fx) - 10 * ui) / 2;
        bool idle = k.phase == pot::IDLE;
        if (potBtn(bx, y, bw, 34 * ui, "Steady fire", ui, idle, k.mode == pot::STEADY)) k.mode = pot::STEADY;
        if (potBtn(bx + bw + 8 * ui, y, bw, 34 * ui, "Hard fire", ui, idle, k.mode == pot::HARD)) k.mode = pot::HARD;
        snprintf(b, sizeof b, k.mode == pot::HARD ? "Hard: hot and fast (%d s)" : "Steady: slow, even heat (%d s)", (int)(k.mode == pot::HARD ? pot::T.hard : pot::T.steady));
        hText(bx, y + 40 * ui, 16 * ui, b, withA(UI_INK, 0.95f));
        y += sz + 18 * ui;
        if (k.phase == pot::IDLE) {
            const char* why = pot::kilnCantStart(k);
            if (potBtn(fx, y, pw, 40 * ui, "Light the kiln", ui, !why)) {
                if (pot::kilnStart(k)) { potSay("The kiln is lit. It will take a while: go and do something else.", true); audio::play(SFX_HARVEST_WOOD, 0.6f, 0.6f); }
            }
            if (why) hText(fx, y + 46 * ui, 17 * ui, why, v4{0.92f, 0.55f, 0.4f, 1});
            y += 72 * ui;
        } else if (k.phase == pot::FIRING) {
            float fr = k.tMax > 0 ? k.t / k.tMax : 0;
            hRect(fx, y, pw, 26 * ui, UI_WALNUT_D);
            hRect(fx, y, pw * fr, 26 * ui, {0.95f, 0.5f, 0.18f, 0.95f});
            snprintf(b, sizeof b, "Firing (%s): %d%%, about %d s left", k.mode == pot::HARD ? "hard" : "steady", (int)(fr * 100), (int)(k.tMax - k.t + 0.99f));
            hText(fx + 8 * ui, y + 3 * ui, 18 * ui, b, UI_CREAM);
            y += 40 * ui;
        } else {
            if (potBtn(fx, y, pw, 40 * ui, "Take everything out", ui, true)) {
                if (pot::kilnTakeAll(k, potInv()) == 0) potSay("No room in your pack: the pots wait in the kiln.", false);
                syncInv();
            }
            y += 50 * ui;
            for (int i = 0; i < pot::KILN_SLOTS; i++)
                if (k.ware[i].item >= 0) y += wrapText(fx, y, pw, 16 * ui, std::to_string(i + 1) + ". " + pot::outcomeText(k.outcome[i]), k.outcome[i] == pot::O_INTACT ? v4{0.70f, 0.80f, 0.50f, 1} : v4{0.92f, 0.62f, 0.48f, 1});
        }
        y += wrapText(fx, y + 4 * ui, pw, 16 * ui, "Shift-click dry pots and logs in your pack to load them. Up to three pots per firing.", withA(UI_INK, 0.95f)) + 4 * ui;
    } else if (g_potShape == SH_POTBENCH) {
        snprintf(b, sizeof b, "Clay in your pack: %d", potInv().count(IT_CLAY));
        hText(fx, y, 20 * ui, b, UI_CREAM);
        y += 34 * ui;
        if (potBtn(fx, y, pw, 42 * ui, "Shape a pot (1 clay)", ui, potInv().count(IT_CLAY) > 0)) potteryShape(1);
        y += 52 * ui;
        const char* src = methodSourceAt(at);
        const char* why = pot::batchBlocked(potInv(), src != nullptr);
        snprintf(b, sizeof b, "Shape %d with the former (%d clay)", pot::T.batch, pot::T.batch);
        if (potBtn(fx, y, pw, 42 * ui, b, ui, !why)) potteryShape(pot::T.batch);
        y += 48 * ui;
        if (why) y += wrapText(fx, y, pw, 17 * ui, why, v4{0.92f, 0.55f, 0.4f, 1});
        snprintf(b, sizeof b, "Method: %s", src ? (std::string("read from ") + src).c_str() : "not written anywhere here");
        y += wrapText(fx, y + 6 * ui, pw, 17 * ui, b, src ? v4{0.70f, 0.80f, 0.50f, 1} : withA(UI_INK, 0.95f)) + 6 * ui;
        y += wrapText(fx, y + 6 * ui, pw, 16 * ui, "Shaped pots are wet. Dry them on a rack before firing.", withA(UI_INK, 0.95f)) + 6 * ui;
    } else if (g_potShape == SH_STUDY) {
        auto& tab = chests[g_potKey];
        if (tab.size() < pot::TABLE_SLOTS) tab.resize(pot::TABLE_SLOTS);
        if (potBtn(fx, y, pw, 40 * ui, "Study", ui, tab[0].item >= 0)) { pot::Result r = pot::study(tab, g_pot, potInv()); potSay(r.msg, r.ok); syncInv(); }
        y += 50 * ui;
        pot::Doc* nb = docOfItem(tab[0].item);
        if (!nb || nb->kind != pot::NOTEBOOK) {
            y += wrapText(fx, y, pw, 17 * ui, "Put your field notebook in the first slot above and a sample beside it, then Study. "
                                              "The sample comes back; nothing is used up. Results you fired without the notebook get written up here too.", withA(UI_INK, 0.95f));
        } else {
            snprintf(b, sizeof b, "Notebook entries (blank paper in your pack: %d)", potInv().count(IT_PAPER));
            hText(fx, y, 17 * ui, b, UI_OCHRE);
            y += 26 * ui;
            int n = (int)nb->e.size();
            g_potSel = std::max(0, std::min(g_potSel, n - 1));
            for (int i = 0; i < n && i < 8; i++) {
                float rh = 26 * ui;
                bool hv = mouseX >= fx && mouseX < fx + pw && mouseY >= y && mouseY < y + rh;
                hRect(fx, y, pw, rh - 2 * ui, i == g_potSel ? v4{0.36f, 0.28f, 0.16f, 0.95f} : hv ? withA(UI_OAK, 0.9f) : withA(UI_WALNUT, 0.7f));
                hText(fx + 6 * ui, y + 3 * ui, 17 * ui, nb->e[i].title.c_str(), nb->e[i].type == pot::E_METHOD ? v4{0.70f, 0.80f, 0.50f, 1} : UI_CREAM);
                if (hv && menuClick) { g_potSel = i; menuClick = false; audio::play(SFX_UI, 0.4f, 1.2f); }
                y += rh;
            }
            if (n == 0) { hText(fx, y, 17 * ui, "(empty)", withA(UI_CREAM, 0.5f)); y += 26 * ui; }
            y += 6 * ui;
            float bw = (pw - 16 * ui) / 3;
            int tableItem = tab[0].item;
            snprintf(b, sizeof b, "Copy to page (%d)", pot::T.pagePaper);
            if (potBtn(fx, y, bw, 36 * ui, b, ui, n > 0)) { pot::Result r = pot::copyToPage(tab, g_pot, g_potSel, potInv()); potSay(r.msg, r.ok); syncInv(); }
            snprintf(b, sizeof b, "Bind book (%d)", pot::T.bookPaper);
            if (potBtn(fx + bw + 8 * ui, y, bw, 36 * ui, b, ui, n > 0)) { pot::Result r = pot::bindBook(tab, g_pot, potInv()); potSay(r.msg, r.ok); syncInv(); }
            if (potBtn(fx + 2 * (bw + 8 * ui), y, bw, 36 * ui, "Read", ui, true)) { g_readDoc = tableItem; g_readFrameKey = -1; }
            y += 46 * ui;
        }
    }
    if (g_potMsgT > 0 && !g_potMsg.empty()) wrapText(fx, std::max(y + 8 * ui, fy + ph - 70 * ui), pw, 18 * ui, g_potMsg, withA(UI_CREAM, std::min(1.0f, g_potMsgT)));
}

// The reader: a notebook, a loose page or a book, from your hand or an item frame.
static void drawReader(float ui) {
    pot::Doc* d = docOfItem(g_readDoc);
    if (!d) { g_readDoc = -1; return; }
    hRect(0, 0, HW, HH, {0.06f, 0.04f, 0.03f, 0.55f});
    float w = std::min(HW - 40 * ui, 980 * ui), h = HH - 120 * ui, x0 = (HW - w) / 2, y0 = 50 * ui;
    hPanel(x0, y0, w, h);
    hRect(x0 + 18 * ui, y0 + 60 * ui, w - 36 * ui, h - 140 * ui, {0.90f, 0.86f, 0.76f, 0.97f});  // the paper
    hTextC(HW / 2, y0 + 14 * ui, 28 * ui, pot::docName(*d).c_str(), UI_OCHRE);
    float tx = x0 + 40 * ui, tw = w - 80 * ui, top = y0 + 72 * ui, bot = y0 + h - 92 * ui;
    static int scroll = 0;
    static int lastDoc = -1;
    if (lastDoc != g_readDoc) { scroll = 0; lastDoc = g_readDoc; }
    if (g_menuWheel != 0) { scroll = std::max(0, scroll - g_menuWheel * 3); g_menuWheel = 0; }
    float y = top - scroll * 20 * ui;
    const v4 ink{0.20f, 0.15f, 0.10f, 1}, inkHead{0.42f, 0.22f, 0.10f, 1}, inkGood{0.18f, 0.38f, 0.16f, 1};
    if (d->e.empty()) wrapText(tx, y, tw, 20 * ui, d->kind == pot::NOTEBOOK ? "Nothing written yet. Study a sample at a study table." : "Blank.", ink, true, top, bot);
    for (auto& e : d->e) {
        y += wrapText(tx, y, tw, 22 * ui, e.title, e.type == pot::E_METHOD ? inkGood : inkHead, true, top, bot) + 2 * ui;
        y += wrapText(tx, y, tw, 18 * ui, e.body, ink, true, top, bot) + 18 * ui;
    }
    float contentH = y + scroll * 20 * ui - top;
    if (contentH > bot - top) hText(x0 + w - 230 * ui, bot + 6 * ui, 15 * ui, "mouse wheel to scroll", withA(UI_CREAM, 0.6f));
    scroll = std::min(scroll, std::max(0, (int)((contentH - (bot - top)) / (20 * ui)) + 1));
    float by = y0 + h - 60 * ui, bw = 260 * ui, bx = x0 + 24 * ui;
    pot::Doc* nb = carriedNotebook();
    if (d->kind != pot::NOTEBOOK) {
        if (potBtn(bx, by, bw, 42 * ui, "Copy into my notebook", ui, nb != nullptr)) { pot::Result r = pot::copyInto(*nb, *d); potSay(r.msg, r.ok); }
        if (!nb) hText(bx, by - 22 * ui, 16 * ui, "(carry a field notebook to copy this)", withA(UI_CREAM, 0.7f));
        bx += bw + 12 * ui;
    }
    if (g_readFrameKey >= 0) {
        if (potBtn(bx, by, bw, 42 * ui, "Take it down", ui, true)) {
            auto it = chests.find(g_readFrameKey);
            if (it != chests.end() && !it->second.empty() && it->second[0].item == g_readDoc) {
                if (packAdd(it->second[0].item, 1) == 0) { it->second[0] = Slot{}; g_readDoc = -1; g_readFrameKey = -1; menuClose = true; }
                else potSay("No room in your pack.", false);
            }
        }
        bx += bw + 12 * ui;
    }
    if (potBtn(x0 + w - 24 * ui - 180 * ui, by, 180 * ui, 42 * ui, "Close", ui, true)) {
        bool fromTable = g_potKey >= 0;
        g_readDoc = -1;
        g_readFrameKey = -1;
        if (!fromTable) menuClose = true;
    }
    if (g_potMsgT > 0 && !g_potMsg.empty()) hTextC(HW / 2, by - 50 * ui, 18 * ui, g_potMsg.c_str(), withA(UI_CREAM, std::min(1.0f, g_potMsgT)));
    menuClick = menuRClick = false;
}

static void drawInventoryMenu(float ui) {
    if (g_readDoc >= 0) { drawReader(ui); if (g_readDoc >= 0) return; }
    hRect(0, 0, HW, HH, {0.06f, 0.04f, 0.03f, 0.45f});
    int cols = HOTBAR;
    float sz = 58 * ui, gap = 6 * ui, gw = cols * (sz + gap) - gap;
    auto chestIt = openChestKey >= 0 ? chests.find(openChestKey) : chests.end();
    std::vector<Slot>* chest = chestIt != chests.end() ? &chestIt->second : nullptr;
    int backRows = (packSize - HOTBAR + cols - 1) / cols, chestRows = chest ? ((int)chest->size() + cols - 1) / cols : g_terminalKey >= 0 ? 5 : 0;
    float total = (chest || g_terminalKey >= 0 ? chestRows * (sz + gap) + 70 * ui : 0) + backRows * (sz + gap) + 60 * ui + (sz + gap) + 30 * ui;
    float x0 = (HW - gw) / 2, y = std::max(50 * ui, (HH - total) / 2);
    bool shift = GetKeyState(VK_SHIFT) < 0;
    if (!menuMouseDown) g_dragDone.clear();
    bool overPanel = false;
    const Slot* hover = nullptr;
    auto grid = [&](std::vector<Slot>& c, int b, int e, float gy, int region, const char* title) {
        int rows = (e - b + cols - 1) / cols;
        if (title) hText(x0, gy - 32 * ui, 24 * ui, title, UI_OCHRE);
        hPanel(x0 - 8 * ui, gy - 8 * ui, gw + 16 * ui, rows * (sz + gap) - gap + 16 * ui);
        if (mouseX >= x0 - 8 * ui && mouseX < x0 + gw + 8 * ui && mouseY >= gy - 8 * ui && mouseY < gy + rows * (sz + gap) + 8 * ui) overPanel = true;
        for (int i = b; i < e; i++) {
            int k = i - b;
            float x = x0 + (k % cols) * (sz + gap), yy = gy + (k / cols) * (sz + gap);
            bool h = mouseX >= x && mouseX < x + sz && mouseY >= yy && mouseY < yy + sz;
            bool sel = region == 0 && i == slot;
            hSlot(x, yy, sz, h ? UI_OAK : sel ? v4{0.45f, 0.35f, 0.18f, 0.95f} : UI_WALNUT);
            drawSlotContents(c[i], x, yy, sz, ui);
            if (region == 0) {
                char nb[4];
                snprintf(nb, sizeof nb, "%d", (k + 1) % 10);
                hText(x + 4 * ui, yy + 2 * ui, 14 * ui, nb, withA(UI_CREAM, 0.5f));
            }
            if (!h) continue;
            if (c[i].item >= 0) hover = &c[i];
            if (menuClick || menuRClick) {
                if (shift && menuClick) g_dragDone.push_back(&c[i]);
                slotClick(c[i], menuRClick, shift, region, chest);
                syncInv();
                audio::play(SFX_UI, 0.4f, menuRClick ? 0.9f : 1.2f);
                menuClick = menuRClick = false;
            } else if (shift && menuMouseDown && c[i].item >= 0 && std::find(g_dragDone.begin(), g_dragDone.end(), &c[i]) == g_dragDone.end()) {
                g_dragDone.push_back(&c[i]);
                slotClick(c[i], false, true, region, chest);
                syncInv();
                audio::play(SFX_UI, 0.3f, 1.3f);
            }
        }
        return gy + rows * (sz + gap) - gap;
    };
    if (chest) {
        bool crafter = std::strncmp(openChestTitle, "Auto crafter", 12) == 0;
        if (crafter) cols = 3;  // the crafter's slots are a 3x3 grid
        y = grid(*chest, 0, (int)chest->size(), y + 34 * ui, 2, openChestTitle) + 34 * ui;
        if (crafter) {
            int ri = matchRecipe(*chest, 3);
            hText(x0 + 3 * (sz + gap) + 20 * ui, y - 34 * ui - 2 * (sz + gap), 20 * ui, ri >= 0 ? RECIPES[ri].name : "no recipe matches", ri >= 0 ? v4{0.70f, 0.80f, 0.50f, 1} : v4{0.92f, 0.48f, 0.34f, 1});
        }
        cols = HOTBAR;
    } else if (g_terminalKey >= 0) {  // storage terminal: everything in the network, most first, scrollable
        int ti = pieceIndexByKey(g_terminalKey);
        bool on = ti >= 0 && terminalPowered(g_terminalKey);
        std::vector<int64_t> crates = ti >= 0 ? storageCrates(ti) : std::vector<int64_t>{};
        std::vector<std::pair<int, int>> list = on ? storageList(crates) : std::vector<std::pair<int, int>>{};
        const int rowsV = 5;
        float gy = y + 34 * ui, ph = rowsV * (sz + gap) - gap;
        char tt[128];
        if (on) snprintf(tt, sizeof tt, "Storage terminal   %d kinds in %d crates, %d slots free", (int)list.size(), (int)crates.size(), storageFree(crates));
        else snprintf(tt, sizeof tt, "Storage terminal   no power (needs 1: two solar panels)");
        hText(x0, gy - 32 * ui, 24 * ui, tt, on ? UI_OCHRE : v4{0.92f, 0.48f, 0.34f, 1});
        hPanel(x0 - 8 * ui, gy - 8 * ui, gw + 16 * ui, ph + 16 * ui);
        bool overT = mouseX >= x0 - 8 * ui && mouseX < x0 + gw + 22 * ui && mouseY >= gy - 8 * ui && mouseY < gy + ph + 8 * ui;
        if (overT) overPanel = true;
        static int tscroll = 0;
        int totalRows = std::max(1, ((int)list.size() + cols - 1) / cols);
        if (overT && g_menuWheel != 0) { tscroll -= g_menuWheel; g_menuWheel = 0; }
        tscroll = std::max(0, std::min(tscroll, totalRows - rowsV));
        if (totalRows > rowsV) {
            float bx = x0 + gw + 12 * ui, th = (ph + 16 * ui) * rowsV / (float)totalRows;
            hRect(bx, gy - 8 * ui, 6 * ui, ph + 16 * ui, withA(UI_WALNUT_D, 0.9f));
            hRect(bx, gy - 8 * ui + (ph + 16 * ui - th) * tscroll / (float)(totalRows - rowsV), 6 * ui, th, UI_BRASS);
        }
        static Slot tipSlot;
        for (int r = 0; r < rowsV; r++)
            for (int c = 0; c < cols; c++) {
                int idx = (tscroll + r) * cols + c;
                float x = x0 + c * (sz + gap), yy = gy + r * (sz + gap);
                bool h = on && mouseX >= x && mouseX < x + sz && mouseY >= yy && mouseY < yy + sz;
                hSlot(x, yy, sz, h ? UI_OAK : UI_WALNUT);
                bool has = idx < (int)list.size();
                if (has) {
                    int item = list[idx].first, cnt = list[idx].second;
                    drawIcon(item, x + sz * 0.16f, y + 0 * ui + (yy - y) + sz * 0.12f, sz * 0.68f);
                    char cb[16];
                    if (cnt < 1000) snprintf(cb, sizeof cb, "%d", cnt);
                    else if (cnt < 10000) snprintf(cb, sizeof cb, "%.1fk", cnt / 1000.0f);
                    else snprintf(cb, sizeof cb, "%dk", cnt / 1000);
                    hText(x + sz - textW(cb, 16 * ui) - 3 * ui, yy + sz - 19 * ui, 16 * ui, cb, UI_CREAM);
                    if (h) { tipSlot = Slot{(int16_t)item, (int16_t)std::min(cnt, 32000)}; hover = &tipSlot; }
                }
                if (!h || !(menuClick || menuRClick)) continue;
                if (cursorSlot.item >= 0) {  // put what you hold into storage (RMB: just one)
                    int n = menuRClick ? 1 : cursorSlot.count;
                    int left = storageAdd(crates, cursorSlot.item, n);
                    cursorSlot.count = (int16_t)(cursorSlot.count - (n - left));
                    if (cursorSlot.count <= 0) cursorSlot = Slot{};
                } else if (has) {  // take a stack (RMB: half a stack; Shift: straight into the backpack)
                    int item = list[idx].first, cnt = list[idx].second;
                    int want = std::min(cnt, stackMax(item));
                    if (menuRClick) want = (want + 1) / 2;
                    int got = storageTake(crates, item, want);
                    if (shift && !menuRClick) {
                        int left = rangeAdd(pack, 0, packSize, item, got);
                        if (left > 0) storageAdd(crates, item, left);
                    } else cursorSlot = Slot{(int16_t)item, (int16_t)got};
                }
                syncInv();
                audio::play(SFX_UI, 0.4f, menuRClick ? 0.9f : 1.2f);
                menuClick = menuRClick = false;
            }
        if (!on) hTextC(x0 + gw / 2, gy + ph / 2 - 14 * ui, 26 * ui, "No power: items are safe, but out of reach", withA(UI_CREAM, 0.8f));
        y = gy + ph + 34 * ui;
    }
    int used = 0;
    for (int i = HOTBAR; i < packSize; i++) used += pack[i].item >= 0;
    char title[64];
    snprintf(title, sizeof title, "Backpack  %d / %d", used, packSize - HOTBAR);
    float yBack = y + 34 * ui;
    {  // equipment: armor column and toolbelt column, left of the backpack
        float ex = x0 - 2 * (sz + gap) - 44 * ui, ey = yBack;
        hText(ex, ey - 32 * ui, 24 * ui, "Gear", UI_OCHRE);
        float pw = 2 * (sz + gap) - gap, ph = 4 * (sz + gap) - gap;
        hPanel(ex - 8 * ui, ey - 8 * ui, pw + 16 * ui, ph + 16 * ui);
        if (mouseX >= ex - 8 * ui && mouseX < ex + pw + 8 * ui && mouseY >= ey - 8 * ui && mouseY < ey + ph + 8 * ui) overPanel = true;
        static const char* LBL[8] = {"Head", "Chest", "Legs", "Feet", "Belt", "Belt", "Belt", "Belt"};
        for (int i = 0; i < EQUIP_ARMOR + EQUIP_BELT; i++) {
            float x = ex + (i / 4) * (sz + gap), yy = ey + (i % 4) * (sz + gap);
            bool hv = mouseX >= x && mouseX < x + sz && mouseY >= yy && mouseY < yy + sz;
            hSlot(x, yy, sz, hv ? UI_OAK : i < 4 ? v4{0.20f, 0.16f, 0.12f, 0.95f} : v4{0.16f, 0.125f, 0.095f, 0.95f});
            if (equip[i].item < 0) hTextC(x + sz / 2, yy + sz / 2 - 8 * ui, 14 * ui, LBL[i], withA(UI_CREAM, 0.3f));
            drawSlotContents(equip[i], x, yy, sz, ui);
            if (!hv) continue;
            if (equip[i].item >= 0) hover = &equip[i];
            if (menuClick || menuRClick) {
                int c = cursorSlot.item;
                bool fits = c < 0 || (i < EQUIP_ARMOR ? isArmorItem(c) && armorPart(c) == i : isTrinketItem(c));
                if (fits) {
                    if (shift && equip[i].item >= 0) { int left = rangeAdd(pack, 0, packSize, equip[i].item, equip[i].count); if (!left) equip[i] = Slot{}; }
                    else std::swap(equip[i], cursorSlot);
                    syncEquip();
                    syncInv();
                    audio::play(SFX_UI, 0.5f, 1.0f);
                } else audio::play(SFX_UI, 0.4f, 0.6f);
                menuClick = menuRClick = false;
            }
        }
        char ab[48];
        snprintf(ab, sizeof ab, "Armor +%d HP", (int)armorHp());
        hText(ex, ey + ph + 14 * ui, 17 * ui, ab, withA(UI_CREAM, 0.9f));
    }
    y = grid(pack, HOTBAR, packSize, yBack, 1, title);
    auto furnIt = openFurnaceKey >= 0 ? furnaces.find(openFurnaceKey) : furnaces.end();
    if (g_potKey >= 0) drawPotteryPanel(x0 + gw + 50 * ui, yBack, sz, gap, ui, shift, overPanel, hover);
    else if (furnIt != furnaces.end()) {  // furnace: input, fuel, output
        FurnaceState& fs = furnIt->second;
        float fx = x0 + gw + 50 * ui, fy = yBack;
        hText(fx, fy - 32 * ui, 24 * ui, "Furnace", UI_OCHRE);
        float pw = sz * 3.4f, ph = sz * 3 + gap * 2;
        hPanel(fx - 8 * ui, fy - 8 * ui, pw + 16 * ui, ph + 16 * ui);
        if (mouseX >= fx - 8 * ui && mouseX < fx + pw + 8 * ui && mouseY >= fy - 8 * ui && mouseY < fy + ph + 8 * ui) overPanel = true;
        struct FS { Slot* s; float x, y; const char* tip; } fsl[3] = {{&fs.in, fx, fy, "To smelt: raw ore, cobblestone, stone, clay, sand"}, {&fs.fuel, fx, fy + 2 * (sz + gap), "Fuel: logs, planks or sticks"}, {&fs.out, fx + sz * 2.4f, fy + sz + gap, "Result"}};
        for (auto& e : fsl) {
            bool hv = mouseX >= e.x && mouseX < e.x + sz && mouseY >= e.y && mouseY < e.y + sz;
            hSlot(e.x, e.y, sz, hv ? UI_OAK : UI_WALNUT);
            drawSlotContents(*e.s, e.x, e.y, sz, ui);
            if (!hv) continue;
            if (e.s->item >= 0) hover = e.s;
            else hText(mouseX + 14 * ui, mouseY + 10 * ui, 18 * ui, e.tip, withA(UI_CREAM, 0.9f));
            if (menuClick || menuRClick) {
                if (e.s == &fs.out && !shift && !menuRClick && cursorSlot.item >= 0 && cursorSlot.item != fs.out.item) {}  // can't put things into the output
                else slotClick(*e.s, menuRClick, shift, 3, chest);
                syncInv();
                audio::play(SFX_UI, 0.4f, 1.1f);
                menuClick = menuRClick = false;
            }
        }
        // flame (fuel left) between input and fuel, arrow (progress) toward the output
        float fl = fs.burn > 0 ? fs.burn / std::max(0.01f, fs.burnMax) : 0;
        float flx = fx + sz * 0.3f, fly = fy + sz + gap + sz * 0.15f, flh = sz * 0.7f;
        hRect(flx, fly, sz * 0.4f, flh, UI_WALNUT);
        hRect(flx, fly + flh * (1 - fl), sz * 0.4f, flh * fl, {0.95f, 0.55f, 0.2f, 0.95f});
        float ax = fx + sz * 1.15f, ay = fy + sz + gap + sz * 0.4f, aw = sz * 1.1f;
        hRect(ax, ay, aw, sz * 0.2f, UI_WALNUT);
        hRect(ax, ay, aw * std::min(1.0f, fs.prog / 3.0f), sz * 0.2f, withA(UI_CREAM, 0.9f));
    } else
    // crafting grid + result, to the right of the backpack
    {
        int n = craftN;
        float cx0 = x0 + gw + 50 * ui, cy0 = yBack;
        const char* gt = n <= 2 ? "Crafting 2x2" : "Crafting table 3x3";
        hText(cx0, cy0 - 32 * ui, 24 * ui, gt, UI_OCHRE);
        float pw = n * (sz + gap) - gap;
        hPanel(cx0 - 8 * ui, cy0 - 8 * ui, pw + sz * 2 + 16 * ui + 40 * ui, std::max(pw, sz) + 16 * ui);
        if (mouseX >= cx0 - 8 * ui && mouseX < cx0 + pw + sz * 2 + 48 * ui && mouseY >= cy0 - 8 * ui && mouseY < cy0 + std::max(pw, sz) + 8 * ui) overPanel = true;
        for (int k = 0; k < n * n; k++) {
            float x = cx0 + (k % n) * (sz + gap), yy = cy0 + (k / n) * (sz + gap);
            bool hv = mouseX >= x && mouseX < x + sz && mouseY >= yy && mouseY < yy + sz;
            hSlot(x, yy, sz, hv ? UI_OAK : UI_WALNUT);
            drawSlotContents(craftGrid[k], x, yy, sz, ui);
            if (!hv) continue;
            if (craftGrid[k].item >= 0) hover = &craftGrid[k];
            if (menuClick || menuRClick) {
                slotClick(craftGrid[k], menuRClick, shift, 3, chest);
                syncInv();
                audio::play(SFX_UI, 0.4f, menuRClick ? 0.9f : 1.2f);
                menuClick = menuRClick = false;
            }
        }
        float ax = cx0 + pw + 10 * ui, ry = cy0 + (std::max(pw, sz) - sz) / 2;
        hText(ax, ry + sz * 0.25f, 30 * ui, "=>", withA(UI_CREAM, 0.7f));
        float rx = ax + 40 * ui;
        int ri = matchRecipe(craftGrid, n);
        const char* why = ri >= 0 ? recipeBlocked(ri) : "";
        bool hv = mouseX >= rx && mouseX < rx + sz && mouseY >= ry && mouseY < ry + sz;
        hSlot(rx, ry, sz, ri >= 0 && !*why ? (hv ? v4{0.42f, 0.33f, 0.18f, 0.95f} : v4{0.30f, 0.24f, 0.14f, 0.95f}) : UI_WALNUT_DIM);
        if (ri >= 0) {
            const Recipe& r = RECIPES[ri];
            Slot res;
            res.item = (int16_t)recipeIcon(r);
            res.count = (int16_t)(r.kind == RK_ITEM ? r.count : 1);
            drawSlotContents(res, rx, ry, sz, ui);
            hText(cx0, cy0 + std::max(pw, sz) + 14 * ui, 18 * ui, *why ? why : r.name, *why ? v4{0.92f, 0.48f, 0.34f, 1} : v4{0.70f, 0.80f, 0.50f, 1});
            if (hv && menuClick && !*why) {
                if (shift) { for (int k = 0; k < 64 && craftFromGrid(craftGrid, n, false); k++) {} }
                else craftFromGrid(craftGrid, n, true);
                menuClick = false;
            }
        }
        // Everything you can make right now with what you carry (and what's already in the grid), Minecraft-style.
        // Click to lay the recipe out in the grid; Shift+click crafts as many as you can.
        {
            auto have = [&](int item) {
                int c = 0;
                auto add = [&](const Slot& sl) { if (sl.item >= 0 && (sl.item == item || (item == IT_WOOD && isLogItem(sl.item)))) c += sl.count; };
                for (auto& sl : pack) add(sl);
                for (auto& sl : craftGrid) add(sl);
                return c;
            };
            std::vector<int> can;
            for (int i = 0; i < RECIPE_COUNT; i++) {
                const Recipe& r = RECIPES[i];
                if (r.pw > n || r.ph > n || !recipeUnlocked(i) || (r.kind != RK_ITEM && recipeOwned(i))) continue;
                std::unordered_map<int, int> need;
                for (int k = 0; k < 9; k++) if (r.cells[k] >= 0) need[r.cells[k]]++;
                bool ok = true;
                for (auto& kv : need) if (have(kv.first) < kv.second) ok = false;
                if (ok) can.push_back(i);
            }
            float ly = cy0 + std::max(pw, sz) + 44 * ui, cs = 46 * ui;
            const int per = 6;
            hText(cx0, ly, 20 * ui, can.empty() ? "Nothing craftable here yet" : "You can craft:", UI_OCHRE);
            ly += 28 * ui;
            int totalRows = ((int)can.size() + per - 1) / per;
            int rowsShown = std::min(totalRows, std::max(1, (int)((HH - ly - 120 * ui) / (cs + 4 * ui))));
            // Scrollable: the mouse wheel over the list moves it a row at a time; a brass bar shows where you are.
            static int scroll = 0;
            float panelW = per * (cs + 4 * ui) + 8 * ui, panelH = rowsShown * (cs + 4 * ui) + 8 * ui;
            bool overList = mouseX >= cx0 - 6 * ui && mouseX < cx0 - 6 * ui + panelW + 14 * ui && mouseY >= ly - 6 * ui && mouseY < ly - 6 * ui + panelH;
            if (overList && g_menuWheel != 0) { scroll -= g_menuWheel; g_menuWheel = 0; }
            scroll = std::max(0, std::min(scroll, totalRows - rowsShown));
            if (!can.empty()) hPanel(cx0 - 6 * ui, ly - 6 * ui, panelW, panelH);
            if (totalRows > rowsShown) {
                float bx = cx0 - 6 * ui + panelW + 4 * ui, by = ly - 6 * ui;
                hRect(bx, by, 6 * ui, panelH, withA(UI_WALNUT_D, 0.9f));
                float th = panelH * rowsShown / (float)totalRows, ty = by + (panelH - th) * scroll / (float)(totalRows - rowsShown);
                hRect(bx, ty, 6 * ui, th, UI_BRASS);
            }
            const char* tip = nullptr;
            for (int q = scroll * per; q < (int)can.size() && q < (scroll + rowsShown) * per; q++) {
                const Recipe& r = RECIPES[can[q]];
                int qq = q - scroll * per;
                float x = cx0 + (qq % per) * (cs + 4 * ui), yy = ly + (qq / per) * (cs + 4 * ui);
                bool hv2 = mouseX >= x && mouseX < x + cs && mouseY >= yy && mouseY < yy + cs;
                if (hv2) overPanel = true;
                bool stationOk = nearStation(r.station) != 0;
                hSlot(x, yy, cs, hv2 ? UI_OAK : stationOk ? v4{0.20f, 0.21f, 0.14f, 0.95f} : v4{0.27f, 0.14f, 0.10f, 0.95f});
                Slot res;
                res.item = (int16_t)recipeIcon(r);
                res.count = (int16_t)(r.kind == RK_ITEM ? r.count : 1);
                drawSlotContents(res, x, yy, cs, ui);
                if (!hv2) continue;
                tip = stationOk ? r.name : (r.station == ST_FORGE ? "needs a Forge nearby" : "needs the Arcane Anvil nearby");
                if (menuClick && cursorSlot.item < 0) {
                    // lay it out: put the grid back, then take one of each ingredient from the pack
                    auto fill = [&]() {
                        returnCraftGrid();
                        for (int yy2 = 0; yy2 < r.ph; yy2++)
                            for (int xx = 0; xx < r.pw; xx++) {
                                int want = r.cells[yy2 * 3 + xx];
                                if (want < 0) continue;
                                for (auto& sl : pack)
                                    if (sl.item >= 0 && (sl.item == want || (want == IT_WOOD && isLogItem(sl.item)))) {
                                        craftGrid[yy2 * n + xx] = Slot{sl.item, 1};
                                        if (--sl.count <= 0) sl = Slot{};
                                        break;
                                    }
                            }
                        syncInv();
                        return matchRecipe(craftGrid, n) >= 0;
                    };
                    if (shift) { for (int k = 0; k < 64 && fill() && craftFromGrid(craftGrid, n, false); k++) {} returnCraftGrid(); syncInv(); }
                    else fill();
                    audio::play(SFX_UI, 0.5f, 1.2f);
                    menuClick = false;
                }
            }
            if (tip) {
                hPanel(mouseX + 12 * ui, mouseY + 8 * ui, textW(tip, 20 * ui) + 12 * ui, 28 * ui);
                hText(mouseX + 18 * ui, mouseY + 10 * ui, 20 * ui, tip, UI_CREAM);
            }
        }
    }
    y = grid(pack, 0, HOTBAR, y + 52 * ui, 0, "Hotbar  (1-0)");
    // clicking outside the panels drops what you are holding
    if ((menuClick || menuRClick) && !overPanel && cursorSlot.item >= 0) {
        int n = menuRClick ? 1 : cursorSlot.count;
        dropItem(P.pos + camF * 2.0f, cursorSlot.item, n);
        cursorSlot.count = (int16_t)(cursorSlot.count - n);
        if (cursorSlot.count <= 0) cursorSlot = Slot{};
        audio::play(SFX_UI, 0.5f, 0.8f);
    }
    hTextC(HW / 2, y + 30 * ui, 19 * ui, "LMB pick up / place   RMB half / one   Shift+LMB move across   click outside to drop   E / ESC close", withA(UI_CREAM, 0.75f));
    if (cursorSlot.item >= 0) drawSlotContents(cursorSlot, mouseX - sz * 0.5f, mouseY - sz * 0.5f, sz, ui);
    else if (hover) {
        char b[80];
        snprintf(b, sizeof b, "%s x%d", itemName(hover->item), hover->count);
        hPanel(mouseX + 12 * ui, mouseY + 8 * ui, textW(b, 20 * ui) + 12 * ui, 28 * ui);
        hText(mouseX + 18 * ui, mouseY + 10 * ui, 20 * ui, b, UI_CREAM);
    }
    menuClick = false;
    menuRClick = false;
}

// ---------------- pause & settings ----------------
static bool button(float x, float y, float w, float h, const char* label, float ui, bool clicked) {
    bool hover = mouseX >= x && mouseX < x + w && mouseY >= y && mouseY < y + h;
    hRect(x, y, w, h, hover ? withA(UI_OAK, 0.95f) : UI_WALNUT);
    hTextC(x + w / 2, y + (h - 26 * ui) / 2, 26 * ui, label, UI_CREAM);
    return hover && clicked;
}

static void drawPauseMenu(float ui) {
    float cx = HW / 2;
    hRect(0, 0, HW, HH, {0.06f, 0.04f, 0.03f, 0.55f});
    hTextC(cx, HH * 0.14f, 56 * ui, "BRYCE", UI_OCHRE);
    hTextC(cx, HH * 0.14f + 64 * ui, 22 * ui, "Paused", withA(UI_CREAM, 0.8f));
    float w = 360 * ui, h = 54 * ui, x = cx - w / 2, y = HH * 0.32f;
    bool c = pauseClick;
    pauseClick = false;
    if (button(x, y, w, h, "Resume", ui, c)) pauseAction = 1;
    else if (button(x, y + 70 * ui, w, h, "Settings", ui, c)) pauseAction = 2;
    else if (button(x, y + 140 * ui, w, h, "New world", ui, c)) pauseAction = 3;
    else if (button(x, y + 210 * ui, w, h, "Respawn", ui, c)) pauseAction = 5;
    else if (button(x, y + 280 * ui, w, h, "Save & quit", ui, c)) pauseAction = 4;
    else if (c) pauseAction = 1;  // clicking anywhere else resumes
    const char* lines[] = {"WASD move   SHIFT sprint   C crouch   SPACE jump (hold to keep jumping) / swim   Q dash (boots)",
                           "1-9 hotbar   LMB attack/harvest/place   RMB dig/remove   E use   I inventory   TAB recipes   B build menu",
                           "Progress: stone tools > copper > Grove Warden > iron & gold > Dune Colossus > crystal & ruby > Prism Tyrant"};
    float ly = y + 370 * ui;
    for (auto l : lines) { hTextC(cx, ly, 20 * ui, l, withA(UI_CREAM, 0.75f)); ly += 30 * ui; }
}

static void drawSettingsMenu(float ui) {
    float cx = HW / 2;
    hRect(0, 0, HW, HH, {0.06f, 0.04f, 0.03f, 0.6f});
    float w = 900 * ui, x0 = cx - w / 2, y = HH * 0.1f;
    hPanel(x0 - 20 * ui, y - 20 * ui, w + 40 * ui, 820 * ui);
    hTextC(cx, y, 36 * ui, "Settings", UI_OCHRE);
    y += 64 * ui;
    bool changed = false;
    auto slider = [&](const char* label, float& v, float lo, float hi, const char* fmt) {
        hText(x0, y, 24 * ui, label, UI_CREAM);
        float bx = x0 + 330 * ui, bw = 420 * ui, bh = 14 * ui, by = y + 8 * ui;
        hRect(bx, by, bw, bh, UI_WALNUT);
        float f = clampf((v - lo) / (hi - lo), 0, 1);
        hRect(bx, by, bw * f, bh, UI_BRASS);
        hRect(bx + bw * f - 6 * ui, by - 6 * ui, 12 * ui, bh + 12 * ui, UI_CREAM);
        char b[32];
        snprintf(b, sizeof b, fmt, v);
        hText(bx + bw + 20 * ui, y, 24 * ui, b, withA(UI_CREAM, 0.9f));
        if (menuMouseDown && mouseY >= y - 4 * ui && mouseY < y + 34 * ui && mouseX >= bx - 10 * ui && mouseX <= bx + bw + 10 * ui) {
            v = lo + clampf((mouseX - bx) / bw, 0, 1) * (hi - lo);
            changed = true;
        }
        y += 46 * ui;
    };
    auto toggle = [&](const char* label, bool& v) {
        hText(x0, y, 24 * ui, label, UI_CREAM);
        if (button(x0 + 330 * ui, y - 6 * ui, 140 * ui, 38 * ui, v ? "On" : "Off", ui, menuClick)) { v = !v; changed = true; }
        y += 46 * ui;
    };
    slider("Field of view", S.fov, 60, 140, "%.0f");
    slider("Mouse sensitivity", S.sens, 0.2f, 3.0f, "%.2f");
    slider("Master volume", S.master, 0, 1, "%.2f");
    slider("Music volume", S.music, 0, 1.5f, "%.2f");
    slider("Effects volume", S.sfx, 0, 1.5f, "%.2f");
    float vd = (float)S.viewDist;
    slider("View distance", vd, 6, 16, "%.0f chunks");
    S.viewDist = (int)(vd + 0.5f);
    float cq = (float)S.cloudQuality;
    slider("Cloud quality", cq, 0, 3, cq < 0.5f ? "Low" : cq < 1.5f ? "Medium" : cq < 2.5f ? "High" : "Ultra");
    S.cloudQuality = (int)(cq + 0.5f);
    toggle("Shadows", S.shadows);
    toggle("V-sync", S.vsync);
    toggle("Fullscreen", S.fullscreen);
    toggle("Invert mouse Y", S.invertY);
    toggle("Head bob", S.headBob);
    toggle("FPS counter", S.showFps);
    if (button(cx - 150 * ui, y + 10 * ui, 300 * ui, 50 * ui, "Back", ui, menuClick)) { menuClose = true; }
    menuClick = false;
    if (changed) applySettings();
}

static void drawCompass(float ui) {
    float cx = HW / 2, y = 14 * ui, w = 640 * ui;
    hPanel(cx - w / 2, y, w, 34 * ui, 0.7f);
    float yaw = std::atan2(camF.x, -camF.z);
    auto mark = [&](float ang, const char* label, v4 col, float size) {
        float d = ang - yaw;
        while (d > PI) d -= 2 * PI;
        while (d < -PI) d += 2 * PI;
        if (std::fabs(d) > PI / 2) return;
        float x = cx + d / (PI / 2) * (w / 2);
        hText(x - textW(label, size) / 2, y + (34 * ui - size) / 2, size, label, col);
    };
    mark(0, "N", withA(UI_CREAM, 0.9f), 24 * ui);
    mark(PI / 2, "E", withA(UI_CREAM, 0.7f), 22 * ui);
    mark(PI, "S", withA(UI_CREAM, 0.7f), 22 * ui);
    mark(-PI / 2, "W", withA(UI_CREAM, 0.7f), 22 * ui);
    for (int k = 0; k < ARENA_COUNT; k++) {
        v3 d = g_arenas[k].pos - P.pos;
        float ang = std::atan2(d.x, -d.z);
        bool beaten = bossesBeaten & (1u << k);
        bool unlocked = k == 0 || (k == 1 && (bossesBeaten & 1)) || (k == 2 && (bossesBeaten & 3) == 3);
        char b[64];
        snprintf(b, sizeof b, "%s %dm", beaten ? "x" : "!", (int)len(v3{d.x, 0, d.z}));
        mark(ang, b, beaten ? withA(UI_INK, 0.7f) : (unlocked ? UI_CRYSTAL : withA(UI_CRYSTAL, 0.5f)), 20 * ui);
    }
    if (G.colossusHeart || G.wardenCore || true) {
        float dx = spawnPoint.x - P.pos.x, dz = spawnPoint.z - P.pos.z;
        if (dx * dx + dz * dz > 40 * 40) mark(std::atan2(dx, -dz), "home", withA(UI_MOSS, 0.9f), 18 * ui);
    }
}

void drawHud(float night) {
    HW = (float)R.width;
    HH = (float)R.height;
    float ui = std::max(0.75f, HH / 1080.0f);
    float cx = HW * 0.5f, cy = HH * 0.5f;
    if (eyeUnderwater()) hRect(0, 0, HW, HH, {0.05f, 0.25f, 0.4f, 0.35f});
    if (lavaAt(vfloor(eye.x), vfloor(eye.y), vfloor(eye.z)) > 0) hRect(0, 0, HW, HH, {0.9f, 0.3f, 0.05f, 0.85f});
    if (g_burnT > 0 && !dead) {  // on fire: flickering orange at the screen's edges
        float a = std::min(1.0f, g_burnT) * (0.35f + 0.15f * std::sin((float)gtime * 17.0f));
        float e = 90 * ui;
        hRect(0, HH - e * 1.6f, HW, e * 1.6f, {1.0f, 0.45f, 0.1f, a});
        hRect(0, 0, e, HH, {1.0f, 0.4f, 0.1f, a * 0.6f});
        hRect(HW - e, 0, e, HH, {1.0f, 0.4f, 0.1f, a * 0.6f});
    }
    if (dmgFlash > 0) hRect(0, 0, HW, HH, {0.8f, 0.05f, 0.02f, dmgFlash * 0.45f});
    v4 ch = withA(UI_CREAM, 0.85f);
    float g = 5 * ui, l = 9 * ui, t = 2 * ui;
    hRect(cx - g - l, cy - t / 2, l, t, ch);
    hRect(cx + g, cy - t / 2, l, t, ch);
    hRect(cx - t / 2, cy - g - l, t, l, ch);
    hRect(cx - t / 2, cy + g, t, l, ch);
    if (hitMarkT > 0) {
        float a = clampf(hitMarkT / 0.18f, 0, 1), m = (killMark ? 13 : 9) * ui;
        v4 hc = killMark ? v4{1, 0.3f, 0.25f, a} : v4{1, 1, 1, a};
        for (int k = 0; k < 4; k++) {
            float sx = (k & 1) ? 1.0f : -1.0f, sy = (k & 2) ? 1.0f : -1.0f;
            for (int j = 0; j < 4; j++) {
                float f = (6 + j * 2) * ui / 9.0f * (m / (9 * ui));
                hRect(cx + sx * f * 1.6f - 1.5f * ui, cy + sy * f * 1.6f - 1.5f * ui, 3 * ui, 3 * ui, hc);
            }
        }
    }
    for (auto& d : dmgNums) {
        float sx, sy;
        if (!project(d.p, sx, sy)) continue;
        float a = clampf(d.t * 2.0f, 0, 1), s = (d.txt[0] == '!' ? 40 : 26) * ui;
        hText(sx - textW(d.txt, s) / 2, sy, s, d.txt, {d.col.x, d.col.y, d.col.z, a});
    }
    if (hudRes) {
        const char* nm = RES_DEFS[hudRes->type].name;
        float s = 24 * ui;
        hTextC(cx, cy + 30 * ui, s, nm, withA(UI_CREAM, 0.95f));
        float bw = 200 * ui, bh = 10 * ui;
        hRect(cx - bw / 2, cy + 60 * ui, bw, bh, {0, 0, 0, 0.5f});
        hRect(cx - bw / 2, cy + 60 * ui, bw * hudResFrac, bh, withA(UI_OCHRE, 0.95f));
    }
    if (!hudHint.empty()) hTextC(cx, cy + 80 * ui, 22 * ui, hudHint.c_str(), withA(UI_OCHRE, 0.95f));
    for (auto& m : mobs) {
        if (m.hp >= m.maxHp) continue;
        float sx, sy;
        if (!project(m.center + v3{0, MOB_DEFS[m.type].radius + 0.6f, 0}, sx, sy)) continue;
        float dist = len(m.center - eye);
        if (dist > 60) continue;
        float bw = 70 * ui * clampf(20.0f / dist, 0.5f, 1.5f), bh = 7 * ui;
        hRect(sx - bw / 2, sy, bw, bh, withA(UI_WALNUT_D, 0.8f));
        hRect(sx - bw / 2, sy, bw * std::max(0.0f, m.hp / m.maxHp), bh, withA(UI_EMBER, 0.95f));
    }
    {
        int dIdx = aimedDoor();
        if (dIdx >= 0) hTextC(cx, cy + 110 * ui, 26 * ui, pieces[dIdx].open ? "RMB / F  close door" : "RMB / F  open door", UI_OCHRE);
        else if (aimedChest() >= 0) hTextC(cx, cy + 110 * ui, 26 * ui, "RMB  open chest", UI_OCHRE);
    }
    // chest prompt
    W.forNearbyRuins(P.pos, 20, [&](Ruin& r) {
        if (W.openedChests.count(r.id)) return;
        v3 c = ruinChest(r);
        if (len(c - P.pos) < 5.0f) hTextC(cx, cy + 110 * ui, 26 * ui, "RMB / F  open chest", UI_OCHRE);
    });
    drawCompass(ui);
    if (boss.active) {
        float w = 700 * ui, y = 62 * ui;
        hTextC(cx, y, 28 * ui, ARENA_NAMES[boss.kind], v4{0.92f, 0.48f, 0.34f, 1});
        hPanel(cx - w / 2 - 3, y + 34 * ui - 3, w + 6, 16 * ui + 6, 0.85f);
        hRect(cx - w / 2, y + 34 * ui, w * std::max(0.0f, boss.hp / boss.maxHp), 16 * ui, withA(UI_CRYSTAL, 0.95f));
    }
    // HP
    {
        float x = 30 * ui, y = HH - 60 * ui, w = 320 * ui, h = 22 * ui;
        hPanel(x - 4, y - 4, w + 8, h + 8, 0.85f);
        float f = clampf(P.hp / P.maxHp(), 0, 1);
        hRect(x, y, w * f, h, withA(UI_EMBER, 0.95f));
        char b[48];
        snprintf(b, sizeof b, "HP %d / %d", (int)std::ceil(P.hp), (int)P.maxHp());
        hText(x + 8 * ui, y - 1 * ui, h, b, UI_CREAM);
        if (inv[IT_BERRY] > 0) hText(x, y - 34 * ui, 20 * ui, "H  eat berry (+15 HP)", withA(UI_CREAM, 0.9f));
    }
    // hotbar: 10 slots, keys 1-0
    {
        float sz = 54 * ui, gap = 5 * ui, total = HOTBAR * (sz + gap) - gap, x0 = cx - total / 2, y = HH - 74 * ui;
        hPanel(x0 - 6 * ui, y - 6 * ui, total + 12 * ui, sz + 12 * ui, 0.8f);
        for (int i = 0; i < HOTBAR; i++) {
            float x = x0 + i * (sz + gap);
            hSlot(x, y, sz, i == slot ? v4{0.45f, 0.35f, 0.18f, 0.75f} : withA(UI_WALNUT, 0.7f));
            if (i == slot) {
                v4 e = UI_BRASS;
                hRect(x - 2 * ui, y - 2 * ui, sz + 4 * ui, 2 * ui, e);
                hRect(x - 2 * ui, y + sz, sz + 4 * ui, 2 * ui, e);
                hRect(x - 2 * ui, y, 2 * ui, sz, e);
                hRect(x + sz, y, 2 * ui, sz, e);
            }
            drawSlotContents(pack[i], x, y, sz, ui);
            char b[4];
            snprintf(b, sizeof b, "%d", (i + 1) % 10);
            hText(x + 3 * ui, y + 1 * ui, 14 * ui, b, withA(UI_CREAM, 0.55f));
        }
        int held = heldItem();
        const ToolDef& cur = TOOLS[curTool()];
        static const char* tiers[5] = {"wood/stone", "copper", "iron", "gold/crystal", "ruby"};
        char b[160];
        if (held < 0) snprintf(b, sizeof b, "Empty hand: punches, harvests and mines slowly");
        else if (isToolItem(held)) {
            if (cur.ranged) snprintf(b, sizeof b, "%s: %.0f dmg ranged", cur.name, cur.dmg);
            else snprintf(b, sizeof b, "%s: %.0f dmg   mining power %.1f, up to %s", cur.name, cur.dmg, cur.power, tiers[cur.tier]);
        } else if (held >= 0 && foodValue(held) > 0) snprintf(b, sizeof b, "%s: RMB or H to eat (+%d HP)", itemName(held), foodValue(held));
        else if (held == IT_BONEMEAL) snprintf(b, sizeof b, "Bonemeal: RMB a sapling to grow it, or grass to sprout plants");
        else if ((held < IT_COUNT && itemBlock(held) != B_AIR) || isPieceItem(held) || isPlantItem(held)) snprintf(b, sizeof b, "%s: RMB to place", itemName(held));
        else snprintf(b, sizeof b, "%s", itemName(held));
        hTextC(cx, y - 30 * ui, 20 * ui, b, withA(UI_CREAM, 0.7f));
    }
    // gear and boss keys
    {
        float x = 24 * ui, y = 64 * ui;
        char gb[32];
        snprintf(gb, sizeof gb, "Armor +%d HP", (int)armorHp());
        std::string gear = armorHp() > 0 ? gb : "No armor";
        for (int i = EQUIP_ARMOR; i < EQUIP_ARMOR + EQUIP_BELT; i++)
            if (equip[i].item >= 0) gear += std::string(", ") + itemName(equip[i].item);
        hText(x, y, 18 * ui, gear.c_str(), withA(UI_INK, 0.95f));
        {
            int used = 0;
            for (int i = 0; i < packSize; i++) used += pack[i].item >= 0;
            char bb[64];
            snprintf(bb, sizeof bb, "Inventory %d/%d  (E)", used, packSize);
            hText(x, y + 48 * ui, 18 * ui, bb, used >= packSize ? v4{0.92f, 0.48f, 0.34f, 1} : withA(UI_INK, 0.95f));
        }
        std::string keys;
        if (G.wardenCore) keys += "Warden Core ";
        if (G.colossusHeart) keys += "Colossus Heart ";
        if (G.prismCrown) keys += "Prism Crown";
        if (!keys.empty()) hText(x, y + 24 * ui, 18 * ui, keys.c_str(), withA(UI_OCHRE, 0.9f));
    }
    // status & messages
    {
        char b[96];
        Biome bm = biomeAt(P.pos.x, P.pos.z, P.pos.y);
        int mins = (int)(tod * 24 * 60);
        extern const char* g_weatherName;
        snprintf(b, sizeof b, "%s   %s   %02d:%02d %s", BIOME_NAMES[bm], g_weatherName, mins / 60, mins % 60, night > 0.5f ? "(night)" : "");
        float s = 24 * ui;
        hText(HW - textW(b, s) - 24 * ui, 60 * ui, s, b, withA(UI_CREAM, 0.95f));
        snprintf(b, sizeof b, S.showFps ? "%d fps" : "", (int)(g_fps + 0.5f));
        hText(HW - textW(b, 18 * ui) - 24 * ui, 90 * ui, 18 * ui, b, withA(UI_CREAM, 0.5f));
        float y = 120 * ui;
        for (auto& m : msgs) {
            float a = clampf(m.t, 0, 1);
            hText(HW - textW(m.s.c_str(), s) - 24 * ui, y, s, m.s.c_str(), {m.c.x, m.c.y, m.c.z, a});
            y += 30 * ui;
        }
    }
    if (helpT > 0 && g_captured && !menuOpen) {
        float a = clampf(helpT, 0, 1);
        hTextC(cx, HH * 0.24f, 24 * ui, "You start with nothing: punch a tree for logs, turn them into planks in your 2x2 grid (E), then make a Crafting table from 4 planks.", {1, 1, 1, a});
        hTextC(cx, HH * 0.24f + 32 * ui, 24 * ui, "Follow the ! markers on the compass to the boss arenas. Each boss unlocks the next tier.", {1, 1, 1, a});
    }
    {
        extern float g_sleepFade;
        if (g_sleepFade > 0) hRect(0, 0, HW, HH, {0, 0, 0.02f, std::min(1.0f, g_sleepFade * 1.5f)});
    }
    if (dead) {
        hRect(0, 0, HW, HH, {0.1f, 0, 0, 0.5f});
        hTextC(cx, cy - 80 * ui, 60 * ui, "Knocked out", v4{0.92f, 0.48f, 0.34f, 1});
    }
    if (victory && victoryT < 12) {
        float a = clampf(std::min(victoryT, 12 - victoryT), 0, 1);
        hRect(0, cy - 120 * ui, HW, 200 * ui, {0, 0, 0, 0.5f * a});
        hTextC(cx, cy - 100 * ui, 64 * ui, "VICTORY", {1, 0.9f, 0.5f, a});
        hTextC(cx, cy - 20 * ui, 26 * ui, "The Prism Tyrant has fallen. The world is yours to keep building.", {1, 1, 1, a});
    }
    if (menuOpen) { if (menuMode == 2) drawInventoryMenu(ui); else if (menuMode == 3) drawSettingsMenu(ui); else drawCraftMenu(ui); }
    else if (!g_captured && !g_smoke) {
        drawPauseMenu(ui);
    } else if (false) {
        hRect(0, 0, HW, HH, {0.06f, 0.04f, 0.03f, 0.55f});
        const char* lines[] = {"BRYCE  (prototype build 2)", "", "Click to play", "",
                               "WASD move   SHIFT sprint   C crouch   SPACE jump (hold to keep jumping) / swim   Q dash (boots)",
                               "1-9 hotbar (mouse wheel cycles). Every tool fights, mines and digs.",
                               "LMB attack / harvest / place    RMB dig / remove piece",
                               "TAB recipes    E open chest    H eat berry    M music    F11 fullscreen",
                               "", "Progress: stone tools > copper > Grove Warden > iron & gold",
                               "> Dune Colossus > crystal & ruby > Prism Tyrant (final boss)",
                               "", "The game autosaves. Press N here to start a brand-new world."};
        float y = HH * 0.18f;
        for (int i = 0; i < 13; i++) {
            float s = (i == 0 ? 48 : 24) * ui;
            hTextC(cx, y, s, lines[i], UI_CREAM);
            y += s * 1.3f;
        }
    } else if (showHelp) {
        hPanel(cx - 460 * ui, cy - 150 * ui, 920 * ui, 300 * ui, 0.85f);
        const char* lines[] = {"Help", "Any tool mines; picks and drills are fastest, axes are best on trees.",
                               "Tool tier unlocks ores: stone > copper, copper > iron, iron > gold & crystal, crystal > ruby.",
                               "Lamps keep wild monsters from spawning near your base.", "Ruins hold guarded chests with loot and vitality shards."};
        float y = cy - 130 * ui;
        for (int i = 0; i < 5; i++) {
            float s = (i == 0 ? 32 : 22) * ui;
            hTextC(cx, y, s, lines[i], UI_CREAM);
            y += s * 1.6f;
        }
    }
}

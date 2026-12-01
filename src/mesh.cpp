// Chunk meshes and everything drawn in the world that isn't terrain (stations, items on the ground, water,
// the held item). Meshes are lean: hidden faces are culled and equal neighbouring faces merged (greedy meshing),
// so a flat field is a handful of quads. Light comes from lightmap.cpp (classic sky and block levels).
#include "bryce.h"
#include "lightmap.h"
#include <algorithm>
#include <cstring>

// Per-chunk data kept for drawing: water surfaces and the model blocks (stations) in it, and its light.
struct WaterRect { float x0, z0, x1, z1, y; int light; };
struct ChunkDraw {
    std::vector<WaterRect> water;
    std::vector<int> models;  // packed local x, y, z
    std::vector<uint8_t> light;  // (sky << 4 | block) per cell, padded grid
    int minY = 0, maxY = 0;
};
static std::unordered_map<int64_t, ChunkDraw> g_draw;

static const int PW = CS + 2;  // padded grid width
static inline int pidx(int x, int y, int z) { return (y * PW + z) * PW + x; }

static std::vector<uint8_t> T, OPQ, EMIT, SKY, BLK;
static std::vector<Vertex> V;

static void quad(v3 a, v3 b, v3 c, v3 d, float sky, float blk, float shade, int tile, float uw, float vh, bool flipUV = false) {
    Vertex q[4];
    v3 p[4] = {a, b, c, d};
    // uv: a = (0, vh), b = (0, 0), c = (uw, 0), d = (uw, vh): b-c is the top edge of the texture
    float us[4] = {0, 0, uw, uw}, vs[4] = {vh, 0, 0, vh};
    if (flipUV) { float t[4] = {0, uw, uw, 0}, s[4] = {0, 0, vh, vh}; memcpy(us, t, sizeof us); memcpy(vs, s, sizeof vs); }
    for (int i = 0; i < 4; i++) {
        q[i].px = p[i].x; q[i].py = p[i].y; q[i].pz = p[i].z;
        q[i].nx = sky; q[i].ny = blk; q[i].nz = 0;
        q[i].r = q[i].g = q[i].b = shade;
        q[i].u = us[i]; q[i].v = vs[i]; q[i].tile = (float)tile + 1;
    }
    V.insert(V.end(), q, q + 4);
}

static inline int faceTile(uint8_t b, int dir) {
    const BlockDef& d = BLOCKS[b];
    return dir == 2 ? d.top : dir == 3 ? d.bottom : d.side;
}
static inline bool drawFace(uint8_t a, uint8_t n) {
    if (opaqueBlock(n)) return false;
    if (isLeaves(a) && n == a) return false;
    return true;
}

// Greedy meshing of cube faces. dir: 0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z.
static void greedy(int ox, int oz, int y0, int y1) {
    static const float SHADE[6] = {0.6f, 0.6f, 1.0f, 0.5f, 0.8f, 0.8f};
    static std::vector<uint32_t> mask;
    for (int dir = 0; dir < 6; dir++) {
        int axis = dir / 2, sgn = (dir & 1) ? -1 : 1;
        // slice axis d, in-plane axes u, v
        int du = axis == 0 ? 2 : 0, dv = axis == 1 ? 2 : 1;
        int dims[3] = {CS, y1 - y0 + 1, CS};
        int lo[3] = {0, y0, 0};
        int nu = dims[du], nv = dims[dv];
        mask.assign((size_t)nu * nv, 0);
        for (int s = 0; s < dims[axis]; s++) {
            int sl = lo[axis] + s;
            // build the mask: key = tile+1 | sky << 8 | block << 12 (0: no face)
            for (int v = 0; v < nv; v++)
                for (int u = 0; u < nu; u++) {
                    int c[3];
                    c[axis] = sl; c[du] = lo[du] + u; c[dv] = lo[dv] + v;
                    int x = c[0], y = c[1], z = c[2];
                    uint8_t b = T[pidx(x + 1, y, z + 1)];
                    uint32_t key = 0;
                    if (BLOCKS[b].shape == SH_CUBE) {
                        int n[3] = {x, y, z};
                        n[axis] += sgn;
                        if (n[1] >= 0 && n[1] < CH) {
                            int ni = pidx(n[0] + 1, n[1], n[2] + 1);
                            if (drawFace(b, T[ni])) key = (uint32_t)(faceTile(b, dir) + 1) | ((uint32_t)SKY[ni] << 8) | ((uint32_t)BLK[ni] << 12);
                        } else if (n[1] >= CH) {
                            key = (uint32_t)(faceTile(b, dir) + 1) | (15u << 8);
                        }
                    }
                    mask[v * nu + u] = key;
                }
            // merge rectangles
            for (int v = 0; v < nv; v++)
                for (int u = 0; u < nu;) {
                    uint32_t k = mask[v * nu + u];
                    if (!k) { u++; continue; }
                    int w = 1;
                    while (u + w < nu && mask[v * nu + u + w] == k) w++;
                    int h = 1;
                    bool ok = true;
                    while (v + h < nv && ok) {
                        for (int q = 0; q < w; q++) if (mask[(v + h) * nu + u + q] != k) { ok = false; break; }
                        if (ok) h++;
                    }
                    for (int dv2 = 0; dv2 < h; dv2++)
                        for (int q = 0; q < w; q++) mask[(v + dv2) * nu + u + q] = 0;
                    // corners in world space
                    float base[3];
                    base[axis] = (float)(sl + (sgn > 0 ? 1 : 0));
                    base[du] = (float)(lo[du] + u);
                    base[dv] = (float)(lo[dv] + v);
                    base[0] += ox; base[2] += oz;
                    auto P = [&](float uu, float vv) {
                        float p[3] = {base[0], base[1], base[2]};
                        p[du] += uu; p[dv] += vv;
                        return v3{p[0], p[1], p[2]};
                    };
                    int tile = (int)(k & 255) - 1;
                    float sky = ((k >> 8) & 15) / 15.0f, blk = ((k >> 12) & 15) / 15.0f;
                    float fw = (float)w, fh = (float)h;
                    if (axis == 1) {  // top / bottom: u = x, v = z
                        if (sgn > 0) quad(P(0, fh), P(0, 0), P(fw, 0), P(fw, fh), sky, blk, SHADE[dir], tile, fw, fh);
                        else quad(P(0, 0), P(0, fh), P(fw, fh), P(fw, 0), sky, blk, SHADE[dir], tile, fw, fh);
                    } else {  // sides: v runs up (y); the texture's top row at the top
                        // a = bottom-left, b = top-left, c = top-right, d = bottom-right as seen from outside
                        bool flip = (axis == 0) ? (sgn < 0) : (sgn > 0);
                        if (!flip) quad(P(0, 0), P(0, fh), P(fw, fh), P(fw, 0), sky, blk, SHADE[dir], tile, fw, fh);
                        else quad(P(fw, 0), P(fw, fh), P(0, fh), P(0, 0), sky, blk, SHADE[dir], tile, fw, fh);
                    }
                    u += w;
                }
        }
    }
}

static void buildChunk(Chunk& c) {
    int ox = c.cx * CS, oz = c.cz * CS;
    T.assign((size_t)PW * PW * CH, B_AIR);
    // own blocks and a one-block border from the neighbours
    Chunk* nb[3][3];
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) nb[dz + 1][dx + 1] = (dx || dz) ? W.chunk(c.cx + dx, c.cz + dz) : &c;
    int minY = CH, maxY = 0;
    for (int y = 0; y < CH; y++)
        for (int z = -1; z <= CS; z++)
            for (int x = -1; x <= CS; x++) {
                int cxi = x < 0 ? 0 : x >= CS ? 2 : 1, czi = z < 0 ? 0 : z >= CS ? 2 : 1;
                Chunk* src = nb[czi][cxi];
                uint8_t b = src->get(x - (cxi - 1) * CS, y, z - (czi - 1) * CS);
                T[pidx(x + 1, y, z + 1)] = b;
                if (b != B_AIR && x >= 0 && z >= 0 && x < CS && z < CS) { minY = std::min(minY, y); maxY = std::max(maxY, y); }
            }
    size_t n = T.size();
    OPQ.resize(n); EMIT.assign(n, 0); SKY.resize(n); BLK.resize(n);
    for (size_t i = 0; i < n; i++) OPQ[i] = opaqueBlock(T[i]) ? 1 : 0;
    computeLight(PW, CH, PW, OPQ.data(), EMIT.data(), SKY.data(), BLK.data());
    // Water lets light through but dims it a little per block: good enough as is.
    ChunkDraw& d = g_draw[colKey(c.cx, c.cz)];
    d.light.resize(n);
    for (size_t i = 0; i < n; i++) d.light[i] = (uint8_t)((SKY[i] << 4) | std::min<uint8_t>(BLK[i], 15));
    d.minY = minY; d.maxY = maxY;
    d.water.clear();
    d.models.clear();
    V.clear();
    if (minY <= maxY) {
        int y0 = std::max(0, minY), y1 = std::min(CH - 1, maxY);
        greedy(ox, oz, y0, y1);
        // ground cover, models and water
        for (int y = y0; y <= y1; y++)
            for (int z = 0; z < CS; z++)
                for (int x = 0; x < CS; x++) {
                    uint8_t b = T[pidx(x + 1, y, z + 1)];
                    if (b == B_AIR) continue;
                    Shape sh = BLOCKS[b].shape;
                    int li = pidx(x + 1, y, z + 1);
                    float sky = SKY[li] / 15.0f, blk = BLK[li] / 15.0f;
                    float X = (float)(ox + x), Y = (float)y, Z = (float)(oz + z);
                    if (sh == SH_CROSS) {
                        int tile = BLOCKS[b].side;
                        float h = b == B_REEDS ? 1.4f : 0.9f, e = 0.15f;
                        quad({X + e, Y, Z + e}, {X + e, Y + h, Z + e}, {X + 1 - e, Y + h, Z + 1 - e}, {X + 1 - e, Y, Z + 1 - e}, sky, blk, 0.85f, tile, 1, 1);
                        quad({X + 1 - e, Y, Z + e}, {X + 1 - e, Y + h, Z + e}, {X + e, Y + h, Z + 1 - e}, {X + e, Y, Z + 1 - e}, sky, blk, 0.85f, tile, 1, 1);
                    } else if (sh == SH_FLAT) {
                        float yy = Y + 0.03f;
                        quad({X, yy, Z + 1}, {X, yy, Z}, {X + 1, yy, Z}, {X + 1, yy, Z + 1}, sky, blk, 1.0f, BLOCKS[b].top, 1, 1);
                    } else if (sh == SH_MODEL) {
                        d.models.push_back((x) | (y << 8) | (z << 16));
                    } else if (sh == SH_LIQUID && T[pidx(x + 1, y + 1, z + 1)] != B_WATER && !opaqueBlock(T[pidx(x + 1, y + 1, z + 1)])) {
                        int la = pidx(x + 1, y + 1, z + 1);
                        int light = (SKY[la] << 4) | BLK[la];
                        // merge along x with the previous rect when it continues it
                        if (!d.water.empty()) {
                            WaterRect& w = d.water.back();
                            if (w.y == Y + 0.88f && w.z0 == Z && w.x1 == X && w.light == light) { w.x1 = X + 1; continue; }
                        }
                        d.water.push_back({X, Z, X + 1, Z + 1, Y + 0.88f, light});
                    }
                }
    }
    if (c.mesh >= 0) R.releaseTerrain(c.mesh);
    c.mesh = V.empty() ? -1 : R.uploadTerrain(V.data(), (uint32_t)V.size());
    c.meshDirty = false;
}

void meshChunks(int budget) {
    int pcx = fdiv((int)std::floor(PL.pos.x), CS), pcz = fdiv((int)std::floor(PL.pos.z), CS);
    extern int g_viewChunks;
    int r = g_viewChunks;
    // nearest first: rings outward
    for (int ring = 0; ring <= r && budget > 0; ring++)
        for (int dz = -ring; dz <= ring && budget > 0; dz++)
            for (int dx = -ring; dx <= ring && budget > 0; dx++) {
                if (std::max(std::abs(dx), std::abs(dz)) != ring) continue;
                if (dx * dx + dz * dz > r * r) continue;
                Chunk* c = W.chunk(pcx + dx, pcz + dz);
                if (!c->meshDirty) continue;
                buildChunk(*c);
                budget--;
            }
    // forget chunks well outside the view (edited ones stay in memory for saving)
    static int tick = 0;
    if (++tick % 60 == 0) {
        std::vector<int> freed;
        for (auto& kv : W.chunks) {
            Chunk& c = *kv.second;
            if (std::abs(c.cx - pcx) > r + 3 || std::abs(c.cz - pcz) > r + 3) {
                if (c.mesh >= 0) { R.releaseTerrain(c.mesh); c.mesh = -1; c.meshDirty = true; g_draw.erase(kv.first); }
            }
        }
        W.unloadFar(pcx, pcz, r + 3, freed);
    }
}

void freeAllMeshes() {
    for (auto& kv : W.chunks)
        if (kv.second->mesh >= 0) { R.releaseTerrain(kv.second->mesh); kv.second->mesh = -1; }
    g_draw.clear();
}

void collectChunkSlots(std::vector<int>& out) {
    Frustum F;
    F.fromVP(g_VP);
    for (auto& kv : W.chunks) {
        Chunk& c = *kv.second;
        if (c.mesh < 0) continue;
        auto it = g_draw.find(kv.first);
        float y0 = it != g_draw.end() ? (float)it->second.minY : 0, y1 = it != g_draw.end() ? (float)it->second.maxY + 2 : CH;
        v3 ctr{(c.cx + 0.5f) * CS, (y0 + y1) * 0.5f, (c.cz + 0.5f) * CS};
        float hr = (y1 - y0) * 0.5f;
        if (F.sphere(ctr, std::sqrt(CS * CS * 0.5f + hr * hr))) out.push_back(c.mesh);
    }
}

// ---------------- objects ----------------
int lightAt(int x, int y, int z) {
    if (y >= CH) return 15 << 4;
    if (y < 0) return 0;
    int cx = fdiv(x, CS), cz = fdiv(z, CS);
    auto it = g_draw.find(colKey(cx, cz));
    if (it == g_draw.end() || it->second.light.empty()) return 15 << 4;
    return it->second.light[pidx(x - cx * CS + 1, y, z - cz * CS + 1)];
}
static Instance inst(const m4& M, v3 col, float a, int light, float type, float topTile = 0, float glow = 0) {
    Instance i;
    memcpy(i.m, M.m, sizeof i.m);
    i.col[0] = col.x; i.col[1] = col.y; i.col[2] = col.z; i.col[3] = a;
    i.mat[0] = topTile; i.mat[1] = (float)light; i.mat[2] = glow; i.mat[3] = type;
    return i;
}
// A box from mn to mx (world), plain colour or a texture tile.
static void box(v3 mn, v3 mx, v3 col, int light, int tile = -1, float glow = 0) {
    v3 c = (mn + mx) * 0.5f, h = (mx - mn) * 0.5f;
    DL.opaque[MESH_CUBE].push_back(inst(translate(c) * scale(h), col, 1, light, tile >= 0 ? 100.0f + tile : 0, 0, glow));
}

// Model blocks, in a local frame facing 'f' (0: front towards -z ... ) within the unit cell.
static void stationModel(int x, int y, int z, uint8_t b) {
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
        box({x + x0, y + y0, z + z0}, {x + x1, y + y1, z + z1}, col, light, tile, glow);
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
    case B_PILE:
        B(0.15f, 0, 0.2f, 0.75f, 0.3f, 0.8f, {0.45f, 0.33f, 0.2f}, -1);
        B(0.3f, 0.3f, 0.3f, 0.7f, 0.5f, 0.65f, {0.55f, 0.42f, 0.26f}, -1);
        break;
    default: break;
    }
}

void drawModels() {
    v3 cam = g_eye;
    for (auto& kv : g_draw) {
        int cx = (int)(kv.first >> 32), cz = (int)(int32_t)(kv.first & 0xFFFFFFFF);
        float dx = (cx + 0.5f) * CS - cam.x, dz = (cz + 0.5f) * CS - cam.z;
        float d2 = dx * dx + dz * dz;
        for (int m : kv.second.models) {
            if (d2 > 96 * 96) break;
            int x = (m & 255) + cx * CS, y = (m >> 8) & 255, z = (m >> 16) + cz * CS;
            stationModel(x, y, z, W.get(x, y, z));
        }
        for (auto& w : kv.second.water) {
            v3 c{(w.x0 + w.x1) * 0.5f, w.y, (w.z0 + w.z1) * 0.5f};
            DL.blend[MESH_QUAD].push_back(inst(translate(c) * scale({(w.x1 - w.x0) * 0.5f, 1, (w.z1 - w.z0) * 0.5f}), {0.22f, 0.42f, 0.62f}, 0.8f, w.light, 1));
        }
    }
    // items on the ground: a small spinning block or a flat icon card
    for (auto& d : g_drops) {
        int light = lightAt((int)std::floor(d.p.x), (int)std::floor(d.p.y), (int)std::floor(d.p.z));
        float bob = std::sin(d.age * 2.5f) * 0.06f;
        m4 M = translate(d.p + v3{0, 0.25f + bob, 0}) * rotY(d.age * 1.4f) * scale({0.15f, 0.15f, 0.15f});
        uint8_t b = d.item < B_COUNT ? itemBlock(d.item) : B_AIR;
        int tile = b != B_AIR ? BLOCKS[b].side : -1;
        DL.opaque[MESH_CUBE].push_back(inst(M, tile >= 0 ? v3{1, 1, 1} : v3{0.75f, 0.6f, 0.4f}, 1, light, tile >= 0 ? 100.0f + tile : 0));
    }
    // the block being broken: a dark shell that thickens
    if (g_breakProg > 0 && g_breakY > -999) {
        v3 c = blockCentre(g_breakX, g_breakY, g_breakZ);
        DL.blend[MESH_CUBE].push_back(inst(translate(c) * scale({0.505f, 0.505f, 0.505f}), {0, 0, 0}, 0.1f + 0.45f * g_breakProg, 15 << 4, 0));
    }
    // aimed block outline: thin dark edges
    int x, y, z, nx, ny, nz;
    if (g_screen == SCR_NONE && aimBlock(x, y, z, nx, ny, nz)) {
        uint8_t b = W.get(x, y, z);
        float h = BLOCKS[b].shape == SH_FLAT ? 0.06f : 1.0f;
        v3 mn{(float)x, (float)y, (float)z}, mx{x + 1.0f, y + h, z + 1.0f};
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

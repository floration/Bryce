// Terrain generation: rolling wooded lowland (mostly Y +15..+80, hills higher) over 3000 blocks of rock, cut by
// one meandering river that steps down towards the ocean (Y 0) where the land falls below sea level. The player
// starts on its bank with water, wood, fibre, loose stone, flint and a clay bank all within a short walk.
// Chunks are generated a column at a time (heights, surface blocks, cover, trees) and their 32-tall sections
// are filled only when something reads them.
#include "voxel.h"
#include <algorithm>
#include <cmath>

static uint32_t ghash(int x, int y, uint32_t s) {
    uint32_t h = s * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h;
}
static float rnd(int x, int y, uint32_t s) { return (ghash(x, y, s) & 0xFFFFFF) / 16777216.0f; }
static float vnoise(float x, float y, uint32_t s) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = rnd(ix, iy, s), b = rnd(ix + 1, iy, s), c = rnd(ix, iy + 1, s), d = rnd(ix + 1, iy + 1, s);
    return lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fy);
}
static float fbm(float x, float y, uint32_t s, int oct = 4) {
    float t = 0, a = 0.5f, n = 0;
    for (int i = 0; i < oct; i++) { t += vnoise(x, y, s + i * 101) * a; n += a; a *= 0.5f; x *= 2.03f; y *= 2.03f; }
    return t / n;  // 0..1
}

float Gen::riverX(float z) const {
    float ph = (seed % 997) * 0.37f;
    return 26 * std::sin(z / 97.0f + ph) + 14 * std::sin(z / 41.0f + ph * 1.7f) + (fbm(z / 220.0f, 3.5f, seed + 7, 3) - 0.5f) * 60;
}
static float riverHalfWidth(float z, uint32_t seed) { return 4.0f + 2.5f * vnoise(z / 60.0f, 9.1f, seed + 11); }

float Gen::landBase(float x, float z) const {
    // Continentalness: broad swells a few kilometres across; where they sink below 0 the sea comes in.
    // Tuned for roughly 65-70% land over the starter region (terrain proposal).
    float b = -6 + (fbm(x / 1900.0f, z / 1900.0f, seed + 51, 3) - 0.5f) * 330;
    if (b > 40) b = 40 + (b - 40) * 0.25f;  // interiors are broad plains; relief comes from hills and ranges
    float d = std::sqrt(x * x + z * z);
    return lerpf(std::max(b, 34.0f), b, smoothstepf(600, 1600, d));  // the start is always well inland
}

float Gen::riverLevel(float z) const {
    // The river runs a few blocks under the lowland it crosses, never below the sea; whole blocks, so it falls in steps.
    return std::floor(std::max((float)SEA, landBase(riverX(z), z) - 6));
}

// Uplift: where mountain belts may rise (0..1), kept low around the starter valley.
static float upliftAt(const Gen& g, float x, float z) {
    float u = fbm(x / 2600.0f + 13.1f, z / 2600.0f - 7.7f, g.seed + 61, 3);
    float d = std::sqrt(x * x + z * z);
    return u * lerpf(0.55f, 1.0f, smoothstepf(500, 1400, d));
}

// Height above the lowland base from hills and mountain ridges (before the river valley is cut).
static float reliefAt(const Gen& g, float x, float z, float base) {
    // ordinary uplands: rolling hills, up to ~100 over the lowland
    float hills = fbm(x / 300.0f, z / 300.0f, g.seed + 3, 3);
    float r = std::max(0.0f, hills - 0.42f) * 480;  // uplands and foothills, +75..300
    // mountain belts: ridged noise (sharp crests, saddles for passes) where uplift is high
    float u = smoothstepf(0.54f, 0.7f, upliftAt(g, x, z));
    if (u > 0) {
        // warp the ridges so belts run in sweeping lines rather than blobs
        float wx = x + (fbm(x / 900.0f, z / 900.0f, g.seed + 71, 2) - 0.5f) * 800;
        float wz = z + (fbm(x / 900.0f + 5.3f, z / 900.0f, g.seed + 72, 2) - 0.5f) * 800;
        float rid = 1 - std::fabs(2 * fbm(wx / 650.0f, wz / 650.0f, g.seed + 81, 4) - 1);
        rid = rid * rid;
        float mount = u * rid * 640;                                                  // ranges +300..550, large ones to +750
        mount += smoothstepf(0.74f, 0.84f, upliftAt(g, x, z)) * rid * rid * 330;     // rare great summits, +800..930
        r += mount;
        if (r > 860) r = 860 + (r - 860) * 0.35f;  // keep summits under about +930, with room to build above
    }
    // terrain variation: occasional rocky knobs
    float knob = vnoise(x / 70.0f, z / 70.0f, g.seed + 91);
    r += smoothstepf(0.86f, 0.97f, knob) * 24 * smoothstepf(0.4f, 0.6f, hills);
    // the sea floor stays gentle: no peaks under water except islands where uplift is strong
    if (base < 0) r *= std::min(1.0f, smoothstepf(-60, 0, base) + u);
    return r;
}

float Gen::height(float x, float z) const {
    float lb = landBase(x, z);
    float relief = reliefAt(*this, x, z, lb);
    float base = lb + (fbm(x / 90.0f, z / 90.0f, seed) - 0.5f) * 22 + relief;
    float lvl = riverLevel(z);
    float d = std::fabs(x - riverX(z)), hw = riverHalfWidth(z, seed);
    if (d < hw) return lvl - 1.5f - (1 - d / hw) * 2.0f;
    float bank = lvl + 0.6f + (fbm(x / 20.0f, z / 20.0f, seed + 5, 2) - 0.5f) * 0.8f;
    // erosion: the valley widens where the river cuts through high ground (benches, not walls)
    float t = smoothstepf(hw, hw + 30 + relief * 0.8f, d);
    return lerpf(bank, base, t);  // lower land beside the river floods to its level (see waterTop)
}

int Gen::waterTop(int x, int z, int ground) const {
    int wt = ground < SEA ? SEA : YMIN - 1;
    if (std::fabs(x - riverX((float)z)) < riverHalfWidth((float)z, seed) + 31) {
        int lvl = (int)riverLevel((float)z);
        if (ground < lvl) wt = std::max(wt, lvl);
    }
    return wt;
}

v3 Gen::spawnPoint() const {
    float hw = riverHalfWidth(0, seed);
    int x = (int)std::floor(riverX(0) + hw + 6), z = 0;
    return {x + 0.5f, (float)surface(x, z) + 1.01f, z + 0.5f};
}

void Gen::clayBank(int& x, int& y, int& z) const {
    z = 7;
    float hw = riverHalfWidth((float)z, seed);
    x = (int)std::floor(riverX((float)z) + hw + 1.5f);
    y = surface(x, z);
}

static int clayDepthAt(const Gen& g, int x, int z, int h, int cx, int cz) {
    // The starter bank: a 3x3 patch two blocks deep, always on the near shore a few steps from spawn.
    if (std::abs(x - cx) <= 1 && std::abs(z - cz) <= 1) return 2;
    // Other banks: patches along the shore.
    float d = std::fabs(x - g.riverX((float)z)), hw = riverHalfWidth((float)z, g.seed);
    float reach = 1.5f + 4.0f * vnoise(x / 13.0f, z / 13.0f, g.seed + 23);  // ragged, not a band
    if (d >= hw - 1 && d < hw + reach && h <= g.riverLevel((float)z) + 1 &&
        fbm(x / 9.0f, z / 9.0f, g.seed + 21, 2) + (rnd(x, z, g.seed + 25) - 0.5f) * 0.12f > 0.62f) return 2;
    return 0;
}

// Trees: one candidate per 7x7 cell, jittered; forest density varies across the land.
struct TreeSpot { int x, z, kind, trunk, base; bool ok; };
static TreeSpot treeIn(const Gen& g, int cellX, int cellZ, float spawnX) {
    TreeSpot t{};
    uint32_t h = ghash(cellX, cellZ, g.seed + 77);
    t.x = cellX * 7 + 1 + (int)(h % 5);
    t.z = cellZ * 7 + 1 + (int)((h >> 8) % 5);
    float dens = fbm(t.x / 120.0f, t.z / 120.0f, g.seed + 31, 3);
    float sx = t.x - spawnX, sz = (float)t.z;
    if (sx * sx + sz * sz < 40 * 40) dens = std::max(dens, 0.62f);  // wood within reach of the start
    t.ok = ((h >> 16) & 255) / 255.0f < (dens - 0.38f) * 2.2f;
    if (!t.ok) return t;
    float kn = vnoise(t.x / 70.0f, t.z / 70.0f, g.seed + 41);
    t.kind = kn < 0.4f ? 0 : kn < 0.7f ? 1 : 2;  // oak, birch, pine
    t.trunk = 4 + (int)((h >> 24) % 3) + (t.kind == 2 ? 2 : 0);
    int s = g.surface(t.x, t.z);
    t.base = s + 1;
    if (g.waterTop(t.x, t.z, s) >= s - 1 || s <= SEA + 1) t.ok = false;  // not in or at the edge of water
    if (s > 380 + (int)((h & 15) * 2)) t.ok = false;                       // treeline
    float d = std::fabs(t.x - g.riverX((float)t.z));
    if (d < riverHalfWidth((float)t.z, g.seed) + 3) t.ok = false;
    return t;
}

void Gen::column(Chunk& c) const {
    int x0 = c.cx * CS, z0 = c.cz * CS;
    int hs[CS + 2][CS + 2];
    for (int z = -1; z <= CS; z++)
        for (int x = -1; x <= CS; x++) hs[z + 1][x + 1] = std::max(YFLOOR + 8, std::min(YMAX - 40, surface(x0 + x, z0 + z)));
    int ckx, cky, ckz;
    clayBank(ckx, cky, ckz);
    c.minGround = YMAX; c.maxTop = YMIN;
    for (int z = 0; z < CS; z++)
        for (int x = 0; x < CS; x++) {
            Chunk::Col& k = c.col[z * CS + x];
            int wx = x0 + x, wz = z0 + z, h = hs[z + 1][x + 1];
            int slope = 0;
            static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (auto& dd : D) slope = std::max(slope, std::abs(hs[z + 1 + dd[1]][x + 1 + dd[0]] - h));
            int wt = waterTop(wx, wz, h);
            float d = std::fabs(wx - riverX((float)wz)), hw = riverHalfWidth((float)wz, seed);
            bool under = wt > h, shore = !under && h <= std::max((float)SEA, riverLevel((float)wz)) + 1 && (h <= SEA + 1 || d < hw + 32);
            uint8_t top, sub;
            if (under) {
                top = sub = vnoise(wx / 6.0f, wz / 6.0f, seed + 13) < 0.45f ? B_GRAVEL : B_SAND;
            } else if (shore) {
                top = sub = vnoise(wx / 8.0f, wz / 8.0f, seed + 17) < 0.35f ? B_GRAVEL : B_SAND;
            } else if (slope >= 3) {
                top = sub = B_STONE;
            } else if (h > 430 + (int)(rnd(wx, wz, seed + 29) * 24)) {
                top = B_SNOW; sub = B_STONE;  // high tops
            } else {
                top = B_GRASS; sub = B_DIRT;
            }
            k.ground = (int16_t)h; k.water = (int16_t)wt; k.top = top; k.sub = sub;
            k.soil = (uint8_t)(3 + (int)(rnd(wx, wz, seed + 19) * 2));
            k.clay = (uint8_t)clayDepthAt(*this, wx, wz, h, ckx, ckz);
            k.cover = B_AIR;
            if (!under) {
                float r = rnd(wx, wz, seed + 23);
                if (top == B_GRASS) {
                    if (d < hw + 6 && r < 0.3f) k.cover = B_REEDS;
                    else if (r < 0.28f) k.cover = B_TALLGRASS;
                    else if (r < 0.30f) k.cover = B_LOOSE_STONES;
                    else if (r < 0.31f) k.cover = B_FALLEN_STICKS;
                } else if (shore && k.clay == 0) {
                    if (r < 0.10f) k.cover = B_REEDS;
                    else if (r < 0.15f) k.cover = top == B_GRAVEL ? B_FLINT_PEBBLES : B_LOOSE_STONES;
                    else if (r < 0.17f) k.cover = B_FLINT_PEBBLES;
                    else if (r < 0.25f && top == B_SAND) k.cover = B_TALLGRASS;
                } else if (top == B_STONE && r < 0.06f) {
                    k.cover = B_LOOSE_STONES;
                }
            }
            c.minGround = std::min(c.minGround, h);
            c.maxTop = std::max(c.maxTop, std::max(wt, h + 1));
            c.skyTop[z * CS + x] = h;
        }
    // Trees from this chunk's and its neighbours' cells (canopies cross chunk borders).
    c.deco.clear();
    float spawnX = spawnPoint().x;
    auto put = [&](int wx, int wy, int wz, uint8_t b, bool over) {
        int lx = wx - x0, lz = wz - z0;
        if (lx < 0 || lz < 0 || lx >= CS || lz >= CS || wy <= YFLOOR || wy > YMAX) return;
        c.deco.push_back({(uint8_t)lx, (uint8_t)lz, b, (uint8_t)over, (int16_t)wy});
        c.maxTop = std::max(c.maxTop, wy);
        if (opaqueBlock(b)) c.skyTop[lz * CS + lx] = std::max(c.skyTop[lz * CS + lx], wy);
    };
    for (int cz = fdiv(z0 - 4, 7); cz <= fdiv(z0 + CS + 4, 7); cz++)
        for (int cx = fdiv(x0 - 4, 7); cx <= fdiv(x0 + CS + 4, 7); cx++) {
            TreeSpot t = treeIn(*this, cx, cz, spawnX);
            if (!t.ok) continue;
            int base = t.base;
            uint8_t log = t.kind == 0 ? B_LOG : t.kind == 1 ? B_BIRCH_LOG : B_PINE_LOG;
            uint8_t leaf = t.kind == 0 ? B_LEAVES : t.kind == 1 ? B_BIRCH_LEAVES : B_NEEDLES;
            int top = base + t.trunk;
            if (t.kind == 2) {  // pine: stacked rings narrowing upwards
                for (int y = base + 2; y <= top + 1; y++) {
                    int r = std::max(0, (top + 1 - y) / 2 + ((y & 1) ? 0 : -1));
                    r = std::min(r, 2);
                    for (int dz = -r; dz <= r; dz++)
                        for (int dx = -r; dx <= r; dx++)
                            if (std::abs(dx) + std::abs(dz) <= r + 1) put(t.x + dx, y, t.z + dz, leaf, false);
                }
                put(t.x, top + 2, t.z, leaf, false);
            } else {
                for (int y = top - 2; y <= top + 1; y++) {
                    int r = y >= top ? 1 : 2;
                    for (int dz = -r; dz <= r; dz++)
                        for (int dx = -r; dx <= r; dx++) {
                            if (std::abs(dx) == r && std::abs(dz) == r && (r == 1 || rnd(t.x + dx * 7, y * 13 + dz, seed) < 0.6f)) continue;
                            put(t.x + dx, y, t.z + dz, leaf, false);
                        }
                }
            }
            for (int y = base; y < top; y++) put(t.x, y, t.z, log, true);
            // dead wood under the canopy
            if (rnd(t.x, t.z, seed + 91) < 0.5f) {
                int sx = t.x + 2, sz = t.z - 1;
                int lx = sx - x0, lz = sz - z0;
                if (lx >= 0 && lz >= 0 && lx < CS && lz < CS) {
                    const Chunk::Col& k = c.col[lz * CS + lx];
                    if (k.water < k.ground && k.ground > SEA + 1) put(sx, k.ground + 1, sz, B_FALLEN_STICKS, false);
                }
            }
        }
}

void Gen::fill(const Chunk& c, int s, Section& out) const {
    int y0 = secY0(s), y1 = y0 + SH - 1;
    bool decoHere = false;
    for (auto& d : c.deco) if (d.y >= y0 && d.y <= y1) { decoHere = true; break; }
    out.b.clear();
    if (!decoHere) {
        if (y0 > c.maxTop) { out.uniform = B_AIR; return; }
        if (y1 < c.minGround - 8 && y0 > YFLOOR) { out.uniform = B_STONE; return; }
    }
    out.b.resize(CS * SH * CS);
    for (int z = 0; z < CS; z++)
        for (int x = 0; x < CS; x++) {
            const Chunk::Col& k = c.col[z * CS + x];
            int h = k.ground;
            for (int ly = 0; ly < SH; ly++) {
                int y = y0 + ly;
                uint8_t b;
                if (y <= YFLOOR) b = B_BEDROCK;
                else if (y <= h) {
                    b = B_STONE;
                    if (y == h) b = k.top;
                    else if (y > h - k.soil) b = k.sub;
                    if (k.clay && y > h - k.clay) b = B_CLAY;
                } else if (y <= k.water) b = B_WATER;
                else if (y == h + 1) b = k.cover;
                else b = B_AIR;
                out.b[(ly * CS + z) * CS + x] = b;
            }
        }
    for (auto& d : c.deco) {
        if (d.y < y0 || d.y > y1) continue;
        uint8_t& cur = out.b[((d.y - y0) * CS + d.lz) * CS + d.lx];
        if (d.over || cur == B_AIR || isCover(cur)) cur = d.b;
    }
    uint8_t first = out.b[0];
    for (uint8_t v : out.b) if (v != first) return;
    out.uniform = first;  // all one block after all (a section of sea, say)
    out.b.clear();
}

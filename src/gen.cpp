// Terrain generation: rolling wooded country cut by one meandering river. The player starts on its bank with
// water, wood, fibre, loose stone, flint and a clay bank all within a short walk.
#include "voxel.h"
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

float Gen::height(float x, float z) const {
    float base = SEA + 5 + (fbm(x / 90.0f, z / 90.0f, seed) - 0.5f) * 22;
    float hills = fbm(x / 260.0f, z / 260.0f, seed + 3, 3);
    base += std::max(0.0f, hills - 0.5f) * 70;
    float d = std::fabs(x - riverX(z)), hw = riverHalfWidth(z, seed);
    if (d < hw) return SEA - 1.5f - (1 - d / hw) * 2.0f;
    float bank = SEA + 0.6f + (fbm(x / 20.0f, z / 20.0f, seed + 5, 2) - 0.5f) * 0.8f;
    float t = smoothstepf(hw, hw + 30, d);
    return lerpf(bank, std::max(base, bank), t);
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

static int clayDepthAt(const Gen& g, int x, int z, int h) {
    // The starter bank: a 3x3 patch two blocks deep, always on the near shore a few steps from spawn.
    int cx, cy, cz;
    g.clayBank(cx, cy, cz);
    if (std::abs(x - cx) <= 1 && std::abs(z - cz) <= 1) return 2;
    // Other banks: patches along the shore.
    float d = std::fabs(x - g.riverX((float)z)), hw = riverHalfWidth((float)z, g.seed);
    if (d >= hw - 1 && d < hw + 5 && h <= SEA + 1 && fbm(x / 9.0f, z / 9.0f, g.seed + 21, 2) > 0.6f) return 2;
    return 0;
}

// Trees: one candidate per 7x7 cell, jittered; forest density varies across the land.
struct TreeSpot { int x, z, kind, trunk; bool ok; };
static TreeSpot treeIn(const Gen& g, int cellX, int cellZ) {
    TreeSpot t{};
    uint32_t h = ghash(cellX, cellZ, g.seed + 77);
    t.x = cellX * 7 + 1 + (int)(h % 5);
    t.z = cellZ * 7 + 1 + (int)((h >> 8) % 5);
    float dens = fbm(t.x / 120.0f, t.z / 120.0f, g.seed + 31, 3);
    float sx = t.x - g.spawnPoint().x, sz = (float)t.z;
    if (sx * sx + sz * sz < 40 * 40) dens = std::max(dens, 0.62f);  // wood within reach of the start
    t.ok = ((h >> 16) & 255) / 255.0f < (dens - 0.38f) * 2.2f;
    float kn = vnoise(t.x / 70.0f, t.z / 70.0f, g.seed + 41);
    t.kind = kn < 0.4f ? 0 : kn < 0.7f ? 1 : 2;  // oak, birch, pine
    t.trunk = 4 + (int)((h >> 24) % 3) + (t.kind == 2 ? 2 : 0);
    int s = g.surface(t.x, t.z);
    if (s <= SEA + 1) t.ok = false;
    float d = std::fabs(t.x - g.riverX((float)t.z));
    if (d < riverHalfWidth((float)t.z, g.seed) + 3) t.ok = false;
    return t;
}

void Gen::fill(Chunk& c) const {
    int x0 = c.cx * CS, z0 = c.cz * CS;
    for (int i = 0; i < CS * CS * CH; i++) c.b[i] = B_AIR;
    int hs[CS + 2][CS + 2];
    for (int z = -1; z <= CS; z++)
        for (int x = -1; x <= CS; x++) hs[z + 1][x + 1] = surface(x0 + x, z0 + z);
    for (int z = 0; z < CS; z++)
        for (int x = 0; x < CS; x++) {
            int wx = x0 + x, wz = z0 + z, h = std::max(2, std::min(CH - 20, hs[z + 1][x + 1]));
            int slope = 0;
            for (int k = 0; k < 4; k++) {
                static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                slope = std::max(slope, std::abs(hs[z + 1 + D[k][1]][x + 1 + D[k][0]] - h));
            }
            float d = std::fabs(wx - riverX((float)wz)), hw = riverHalfWidth((float)wz, seed);
            bool under = h < SEA, shore = !under && h <= SEA + 1;
            uint8_t top, sub;
            if (under) {
                float n = vnoise(wx / 6.0f, wz / 6.0f, seed + 13);
                top = sub = n < 0.45f ? B_GRAVEL : B_SAND;
            } else if (shore) {
                top = sub = vnoise(wx / 8.0f, wz / 8.0f, seed + 17) < 0.35f ? B_GRAVEL : B_SAND;
            } else if (slope >= 3) {
                top = sub = B_STONE;
            } else {
                top = B_GRASS; sub = B_DIRT;
            }
            int soil = 3 + (int)(rnd(wx, wz, seed + 19) * 2);
            int clay = clayDepthAt(*this, wx, wz, h);
            c.at(x, 0, z) = B_BEDROCK;
            for (int y = 1; y <= h; y++) {
                uint8_t b = B_STONE;
                if (y == h) b = top;
                else if (y > h - soil) b = sub;
                if (clay && y > h - clay) b = B_CLAY;
                c.at(x, y, z) = b;
            }
            for (int y = h + 1; y <= SEA; y++) c.at(x, y, z) = B_WATER;
            if (h + 1 >= CH) continue;
            // ground cover
            uint8_t& above = c.at(x, h + 1, z);
            if (above != B_AIR) continue;
            float r = rnd(wx, wz, seed + 23);
            if (top == B_GRASS) {
                if (d < hw + 6 && r < 0.3f) above = B_REEDS;
                else if (r < 0.28f) above = B_TALLGRASS;
                else if (r < 0.30f) above = B_LOOSE_STONES;
                else if (r < 0.31f) above = B_FALLEN_STICKS;
            } else if (shore && clay == 0) {
                if (r < 0.10f) above = B_REEDS;
                else if (r < 0.15f) above = top == B_GRAVEL ? B_FLINT_PEBBLES : B_LOOSE_STONES;
                else if (r < 0.17f) above = B_FLINT_PEBBLES;
                else if (r < 0.25f && top == B_SAND) above = B_TALLGRASS;
            } else if (top == B_STONE && r < 0.06f) {
                above = B_LOOSE_STONES;
            }
        }
    // Trees from this chunk and its neighbours' cells (canopies cross chunk borders).
    for (int cz = fdiv(z0 - 4, 7); cz <= fdiv(z0 + CS + 4, 7); cz++)
        for (int cx = fdiv(x0 - 4, 7); cx <= fdiv(x0 + CS + 4, 7); cx++) {
            TreeSpot t = treeIn(*this, cx, cz);
            if (!t.ok) continue;
            int base = surface(t.x, t.z) + 1;
            if (base + t.trunk + 3 >= CH) continue;
            uint8_t log = t.kind == 0 ? B_LOG : t.kind == 1 ? B_BIRCH_LOG : B_PINE_LOG;
            uint8_t leaf = t.kind == 0 ? B_LEAVES : t.kind == 1 ? B_BIRCH_LEAVES : B_NEEDLES;
            auto put = [&](int wx, int wy, int wz, uint8_t b, bool over) {
                int lx = wx - x0, lz = wz - z0;
                if (lx < 0 || lz < 0 || lx >= CS || lz >= CS || wy < 1 || wy >= CH) return;
                uint8_t& cur = c.at(lx, wy, lz);
                if (over || cur == B_AIR || isCover(cur)) cur = b;
            };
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
                int sy = surface(sx, sz) + 1;
                int lx = sx - x0, lz = sz - z0;
                if (lx >= 0 && lz >= 0 && lx < CS && lz < CS && sy < CH && sy > SEA + 1 && c.at(lx, sy, lz) == B_AIR)
                    c.at(lx, sy, lz) = B_FALLEN_STICKS;
            }
        }
}

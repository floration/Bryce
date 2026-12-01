// Procedural block textures, Hearth & Wild style (docs/THEME.md).
// Each tile is designed as real colours: small hand-picked ramps (3-5 tones per material), shapes with a light
// from the top-left (bright top-left edges, dark bottom-right edges), and very little per-texel noise.
// The renderer multiplies a texel by the block's vertex colour (half scale: 128 = 1.0), so every designed colour
// is stored as a ratio to that tile's in-game tint (tileTint). Alpha 0 = cut-out (plants, glass, ladders).
#include "vkr.h"
#include "world.h"
#include <algorithm>
#include <cmath>
#include <vector>

// The usual vertex colour each tile is drawn with (also used to tint the -atlas export).
v3 tileTint(int t) {
    switch (t) {
    case TL_GRASS_TOP: return blockBaseColor(B_GRASS);
    case TL_GRASS_SIDE: case TL_DIRT: return blockBaseColor(B_DIRT);
    case TL_SAND: return blockBaseColor(B_SAND);
    case TL_SNOW: return blockBaseColor(B_SNOW);
    case TL_PLANKS: case TL_LADDER: return blockBaseColor(B_PLANKS);
    case TL_BRICKS: return blockBaseColor(B_BRICKS);
    case TL_LOG_SIDE: case TL_LOG_TOP: return blockBaseColor(B_LOG);
    case TL_BIRCH_SIDE: return blockBaseColor(B_BIRCH_LOG);
    case TL_REDWOOD_SIDE: return blockBaseColor(B_REDWOOD_LOG);
    case TL_PALM_SIDE: return blockBaseColor(B_PALM_LOG);
    case TL_LEAVES: case TL_BUSH: case TL_SAPLING: return blockBaseColor(B_LEAVES);
    case TL_NEEDLES: return blockBaseColor(B_NEEDLES);
    case TL_CACTUS: return blockBaseColor(B_CACTUS);
    case TL_CHEST_SIDE: case TL_CHEST_FRONT: case TL_CHEST_TOP: return {0.62f, 0.42f, 0.24f};
    case TL_TALLGRASS: return {0.42f, 0.62f, 0.2f};
    case TL_COBBLE: return blockBaseColor(B_COBBLE);
    case TL_SMOOTH_STONE: return blockBaseColor(B_SMOOTH_STONE);
    case TL_CLAY: return blockBaseColor(B_CLAY);
    case TL_GLASS: return blockBaseColor(B_GLASS);
    case TL_GRAVEL: return blockBaseColor(B_GRAVEL);
    case TL_RED_BRICKS: return blockBaseColor(B_RED_BRICKS);
    case TL_RED_SAND: return blockBaseColor(B_REDSAND);
    case TL_SMOKED_WOOD: return blockBaseColor(B_SMOKED_WOOD);
    case TL_TNT_SIDE: case TL_TNT_TOP: return blockBaseColor(B_TNT);
    case TL_LAVA: return {1.0f, 0.5f, 0.15f};
    case TL_BONE_SIDE: case TL_BONE_TOP: return blockBaseColor(B_BONE);
    case TL_COPPER_BLOCK: case TL_IRON_BLOCK: case TL_GOLD_BLOCK: return blockBaseColor(B_IRON_BLOCK);
    case TL_CRYSTAL_BLOCK: return blockBaseColor(B_CRYSTAL_BLOCK);
    case TL_RUBY_BLOCK: return blockBaseColor(B_RUBY_BLOCK);
    case TL_HOPPER: return {0.5f, 0.5f, 0.54f};
    case TL_FURNACE_SIDE: case TL_FURNACE_FRONT: case TL_FURNACE_TOP: return {0.5f, 0.48f, 0.46f};
    default:
        if (t >= TL_FLOWER_YELLOW && t <= TL_REED && t != TL_BUSH) return {1, 1, 1};
        if (t >= TL_GEN_SIDE && t <= TL_SOLAR_TOP) return {0.62f, 0.62f, 0.66f};
        if (t >= TL_QUARRY_SIDE && t <= TL_QUARRY_TOP) return {0.62f, 0.62f, 0.66f};
        if (t >= TL_GLASS_CT && t <= TL_GLASS_CT_END) return blockBaseColor(B_GLASS);
        return blockBaseColor(B_STONE);  // stone, snow sides, ores
    }
}

namespace {
const int A = 256, T = 16;

// ---------------- helpers ----------------
float h(int x, int y, int t) {  // white noise per texel, 0..1
    uint32_t v = ((uint32_t)x * 73856093u) ^ ((uint32_t)y * 19349663u) ^ ((uint32_t)t * 83492791u);
    v ^= v >> 13; v *= 0x5bd1e995; v ^= v >> 15;
    return (v & 1023) / 1023.0f;
}
int wrap(int v) { return ((v % T) + T) % T; }
float smooth(float x, float y, int t, float scale) {  // tileable value noise
    float fx = x / scale, fy = y / scale;
    int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy), p = (int)(16 / scale);
    float tx = fx - x0, ty = fy - y0;
    tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
    auto at = [&](int i, int j) { return h(((i % p) + p) % p, ((j % p) + p) % p, t + 101); };
    float a = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * tx, b = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * tx;
    return a + (b - a) * ty;
}
// Tileable cellular pattern: jittered points on a grid of `cell` texels. Returns the nearest point's id,
// how close the texel is to a border (edge: small = border) and where it sits relative to its point.
struct Cell { int id; float edge; float dx, dy; float d1; };
Cell cells(int x, int y, int cell, int seed, float jitter = 0.8f) {
    int n = T / cell;
    Cell best{0, 99, 0, 0, 99};
    float d1 = 1e9f, d2 = 1e9f;
    int gx = x / cell, gy = y / cell;
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            int cx = gx + i, cy = gy + j;
            int wx = ((cx % n) + n) % n, wy = ((cy % n) + n) % n;
            float px = cx * cell + cell * 0.5f + (h(wx, wy, seed) - 0.5f) * cell * jitter;
            float py = cy * cell + cell * 0.5f + (h(wx, wy, seed + 7) - 0.5f) * cell * jitter;
            float dx = x + 0.5f - px, dy = y + 0.5f - py, d = dx * dx + dy * dy;
            if (d < d1) { d2 = d1; d1 = d; best.id = wy * n + wx; best.dx = dx; best.dy = dy; }
            else if (d < d2) d2 = d;
        }
    best.d1 = std::sqrt(d1);
    best.edge = std::sqrt(d2) - std::sqrt(d1);
    return best;
}

struct Col { float r, g, b; };
Col hex(uint32_t c) { return {((c >> 16) & 255) / 255.0f, ((c >> 8) & 255) / 255.0f, (c & 255) / 255.0f}; }
Col mixc(Col a, Col b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
float sat(float v) { return std::max(0.0f, std::min(0.999f, v)); }
// Pick from a ramp (dark to light) with a 0..1 value.
Col ramp(const uint32_t* R, int n, float v) {
    int i = std::max(0, std::min(n - 1, (int)std::floor(sat(v) * n)));
    return hex(R[i]);
}

struct Texel { Col c{1, 1, 1}; bool solid = true; };

// ---------------- material ramps (dark -> light) ----------------
const uint32_t STONE[5] = {0x4a4540, 0x5f5952, 0x736c63, 0x878075, 0x9b9387};
const uint32_t DIRT[5] = {0x3b2a1d, 0x4f3826, 0x614530, 0x74553b, 0x8a6a4b};
const uint32_t GRASS[5] = {0x3f5a22, 0x4f6d2a, 0x617f33, 0x74913d, 0x8aa34a};
const uint32_t SAND[4] = {0xb59a6a, 0xc7ad7c, 0xd6bd8d, 0xe3cc9f};
const uint32_t REDSAND[4] = {0x8e4a2a, 0xa35a33, 0xb86b3e, 0xc97e4f};
const uint32_t WOOD[5] = {0x5a3c22, 0x6f4b2b, 0x845b35, 0x986c42, 0xab7e51};
const uint32_t BARK[5] = {0x2f2117, 0x3e2c1e, 0x4e3826, 0x604630, 0x6f533a};
const uint32_t RING[4] = {0x8a6440, 0x9d754d, 0xb0875c, 0xc29a6d};
const uint32_t LEAF[5] = {0x23401a, 0x305522, 0x3e6a2a, 0x4f7f33, 0x64933f};
const uint32_t NEEDLE[4] = {0x1a3020, 0x244129, 0x2f5233, 0x3c633e};
const uint32_t SNOW[4] = {0xcfcfcb, 0xdedcd6, 0xebe8e0, 0xf6f3ea};
const uint32_t CLAY[4] = {0x8a7f79, 0x9a8f88, 0xa89d95, 0xb6aba2};
const uint32_t BRICK[4] = {0x7d3a28, 0x8f4530, 0xa1523a, 0xb26246};
const uint32_t BONE[4] = {0xb9ad94, 0xcabfa6, 0xd9cfb7, 0xe6ddc7};
const uint32_t BRASS[5] = {0x5e4422, 0x7f5f2f, 0xa07c3e, 0xc39b52, 0xdcb86c};
const uint32_t IRON[5] = {0x2a2828, 0x3a3836, 0x4c4946, 0x605c57, 0x77716a};
const uint32_t COPPER[5] = {0x5c2c19, 0x7f3f22, 0xa0552d, 0xbf6d3b, 0xd88a52};
const uint32_t STEEL[5] = {0x5d5a57, 0x77736e, 0x8f8a83, 0xa9a39a, 0xc4bdb2};
const uint32_t GOLD[5] = {0x6e4f12, 0x95701c, 0xbb9228, 0xd9b03f, 0xf0cf66};
const uint32_t CRYSTAL[5] = {0x1f5560, 0x2f7f86, 0x4aa6aa, 0x7ccfcd, 0xc4f0ea};
const uint32_t RUBY[5] = {0x4a0d18, 0x76182a, 0xa3243a, 0xcf3d4f, 0xf08a8a};

// Stone body shared by stone, ores and snowy sides: soft plates with faint cracks between them.
Col stoneAt(int x, int y, int seed) {
    Cell c = cells(x, y, 8, seed, 0.9f);
    float v = 0.35f + 0.35f * h(c.id, 3, seed) + 0.2f * smooth((float)x, (float)y, seed, 4);
    if (c.edge < 0.9f) v -= 0.28f;                          // the crack
    else if (c.edge < 1.8f && c.dx + c.dy < 0) v += 0.15f;  // lit lip beside the crack
    if (h(x, y, seed + 3) > 0.94f) v -= 0.15f;
    return ramp(STONE, 5, v);
}
// Rounded stones with dark gaps and lit top-left rims (cobble, furnace).
Col pebbles(int x, int y, int cell, int seed, const uint32_t* R, int n, float gap) {
    Cell c = cells(x, y, cell, seed, 0.85f);
    if (c.edge < gap) return hex(R[0]);
    float v = 0.3f + 0.45f * h(c.id, 1, seed);
    if (c.edge < gap + 1.0f) v += (c.dx + c.dy < 0) ? 0.3f : -0.2f;
    return ramp(R, n, v + 0.05f * h(x, y, seed));
}
// A beveled panel edge: +1 top-left highlight, -1 bottom-right shadow, 0 inside.
int bevelSide(int x, int y, int x0, int y0, int x1, int y1) {
    if (x == x0 || y == y0) return 1;
    if (x == x1 || y == y1) return -1;
    return 0;
}

Texel paint(int t, int x, int y) {
    Texel o;
    Col& c = o.c;
    bool& solid = o.solid;
    float n = h(x, y, t);
    switch (t) {
    case TL_GRASS_TOP: {  // short blades in tufts over a soft mottle
        float v = 0.2f + 0.35f * smooth((float)x, (float)y, t, 8) + 0.12f * smooth((float)x, (float)y, t + 1, 4);
        if (h(x, y / 2, t + 3) > 0.78f && (y % 2 == 0)) v += 0.3f;   // a blade catching light
        if (h(x / 2, (y + 1) / 2, t + 4) > 0.82f) v -= 0.25f;      // a shadowed gap
        if (n > 0.97f) v += 0.3f;
        c = ramp(GRASS, 5, v);
        break;
    }
    case TL_GRASS_SIDE: {  // dirt with a ragged turf lip hanging over it
        Cell k = cells(x, y, 4, TL_DIRT + 9, 0.9f);
        float v = 0.35f + 0.35f * h(k.id, 2, TL_DIRT) + (k.edge < 0.8f ? -0.25f : 0.0f);
        c = ramp(DIRT, 5, v);
        int lip = 3 + (int)(h(x, 0, t + 5) * 2.2f) + (h(x / 2, 1, t + 6) > 0.7f ? 2 : 0);
        if (y < lip) c = ramp(GRASS, 5, 0.45f + (y == 0 ? 0.35f : 0.0f) + 0.2f * h(x, y, t + 8));
        else if (y == lip) c = hex(DIRT[0]);  // shadow under the turf
        break;
    }
    case TL_DIRT: {  // clods with dark gaps, a few pebbles
        Cell k = cells(x, y, 4, t + 9, 0.9f);
        float v = 0.3f + 0.4f * h(k.id, 2, t) + (k.edge < 0.8f ? -0.25f : (k.edge < 1.6f && k.dx + k.dy < 0 ? 0.15f : 0.0f));
        c = ramp(DIRT, 5, v);
        if (h(x / 3, y / 3, t + 20) > 0.93f && n > 0.4f) c = hex(0x8c8478);  // pebble
        break;
    }
    case TL_SAND: {  // fine grains with faint wind ripples
        float rip = std::sin(x * 0.7f + y * 1.6f + std::sin(y * 0.8f) * 1.5f);
        c = ramp(SAND, 4, 0.45f + 0.18f * rip + 0.25f * (n - 0.5f));
        if (n > 0.97f) c = hex(0x9c8459);
        break;
    }
    case TL_LAVA: {  // molten rock: bright orange-yellow channels between darker cooling crusts
        static const uint32_t LV[5] = {0x5a1606, 0x8a2a08, 0xc24a0e, 0xec7a1c, 0xfcc04a};
        Cell k = cells(x, y, 5, t, 0.9f);
        float v = 0.25f + 0.25f * h(k.id, 2, t) + 0.15f * smooth((float)x, (float)y, t, 4);
        if (k.edge < 1.0f) v = 0.85f + 0.15f * n;          // glowing seams between the crust plates
        else if (k.edge < 1.6f) v += 0.25f;
        c = ramp(LV, 5, v);
        break;
    }
    case TL_SMOKED_WOOD: {  // charred wood: sooty near-black with cracked plates and the odd ember-brown seam
        static const uint32_t CH[5] = {0x0d0b0a, 0x171310, 0x211a15, 0x2c231c, 0x3a2d22};
        int fx = wrap(x + (int)std::lround(1.2f * std::sin(y * 0.45f + (x / 4) * 2.0f)));
        Cell k = cells(fx, y, 4, t + 3, 0.6f);
        float v = 0.3f + 0.4f * h(k.id, 1, t) + 0.2f * (n - 0.5f);
        if (std::fabs(k.dx) > 1.3f && k.edge < 1.0f) v = 0.0f;  // deep cracks
        c = ramp(CH, 5, v);
        if (k.edge < 0.6f && h(x, y / 3, t + 9) > 0.8f) c = hex(0x5a2a12);  // a seam that still glowed when it went out
        if ((y * 7 + x * 3) % 11 == 0 && n > 0.6f) c = hex(0x4a4540);   // grey ash flecks
        break;
    }
    case TL_TNT_SIDE: case TL_TNT_TOP: {  // a bundle of red paper sticks with a pale band; the top shows the stick ends and a fuse
        static const uint32_t RD[4] = {0x6a1a12, 0x8e2a1a, 0xb03a24, 0xc85236};
        if (t == TL_TNT_SIDE) {
            int sx = x % 4;
            float v = sx == 0 ? 0.05f : sx == 1 ? 0.85f : 0.55f - (sx - 2) * 0.15f;
            c = ramp(RD, 4, v + 0.06f * (n - 0.5f));
            if (y >= 6 && y <= 9) c = (y == 6 || y == 9) ? hex(0x6a5e48) : ramp(SAND, 4, 0.5f + 0.2f * (n - 0.5f));  // paper band
            if (y >= 7 && y <= 8 && (x % 4 == 1)) c = hex(0x2a211a);  // printed dashes on the band
        } else {
            float dx = (x % 4) - 1.5f, dy = (y % 4) - 1.5f;
            c = dx * dx + dy * dy < 1.6f ? ramp(SAND, 4, 0.6f) : ramp(RD, 4, (dx + dy < 0) ? 0.8f : 0.3f);
            if ((x == 7 || x == 8) && (y == 7 || y == 8)) c = hex(0x1e1712);  // fuse
            if (x == 8 && y == 6) c = hex(0x6a5e48);
        }
        break;
    }
    case TL_RED_SAND: {
        float rip = std::sin(x * 0.7f + y * 1.6f + std::sin(y * 0.8f) * 1.5f);
        c = ramp(REDSAND, 4, 0.45f + 0.2f * rip + 0.25f * (n - 0.5f));
        break;
    }
    case TL_STONE: c = stoneAt(x, y, TL_STONE); break;
    case TL_SNOW: {
        c = ramp(SNOW, 4, 0.55f + 0.25f * smooth((float)x, (float)y, t, 8) + 0.1f * (n - 0.5f));
        if (n > 0.985f) c = hex(0xffffff);  // a glint
        break;
    }
    case TL_SNOW_SIDE: {  // stone with a snow cap that drips down in rounded tongues
        c = stoneAt(x, y, TL_STONE);
        int cap = 3 + (int)(2.5f * (0.5f + 0.5f * std::sin(x * 1.3f + 1.0f))) + (h(x, 0, t) > 0.8f ? 1 : 0);
        if (y < cap) c = ramp(SNOW, 4, y == cap - 1 ? 0.3f : 0.6f + 0.3f * h(x, y, t));
        else if (y == cap) c = hex(STONE[0]);
        break;
    }
    case TL_PLANKS: {  // four boards, each its own shade, long grain lines, end joints and nail pairs
        int row = y / 4, yy = y % 4, joint = (row * 9 + 5) % T;
        float grain = smooth((float)x * 0.25f + row * 3, (float)yy * 1.7f, t + row, 2);
        float v = 0.35f + 0.3f * h(row, 0, t) + 0.2f * grain;
        if (yy == 0) v += 0.2f;  // lit top edge
        if ((x == wrap(joint + 2) || x == wrap(joint - 2)) && yy == 1) v = 0.0f;  // nails
        if (yy == 1 && h(x / 3, row, t + 9) > 0.92f) v -= 0.2f;  // knot
        c = ramp(WOOD, 5, v);
        if (yy == 3 || x == joint) c = hex(0x3a2716);  // gaps between boards
        break;
    }
    case TL_BRICKS: {  // squared stone blocks: two courses of big blocks with beveled faces and dark joints
        int row = y / 8, off = (row % 2) * 4;
        int bx = wrap(x + off) / 8, lx = wrap(x + off) % 8, ly = y % 8;
        if (lx == 7 || ly == 7) { c = hex(0x3c3833); break; }
        float v = 0.4f + 0.3f * h(bx, row, t) + 0.08f * (n - 0.5f) + bevelSide(lx, ly, 0, 0, 6, 6) * 0.25f;
        if (h(lx + bx * 8, ly + row * 8, t + 5) > 0.95f) v -= 0.15f;  // chips
        c = ramp(STONE, 5, v);
        break;
    }
    case TL_LOG_SIDE: {  // bark plates separated by deep vertical fissures
        int fx = wrap(x + (int)std::lround(1.2f * std::sin(y * 0.45f + (x / 4) * 2.0f)));
        Cell k = cells(fx, y, 4, t + 3, 0.5f);
        float v = 0.35f + 0.35f * h(k.id, 1, t);
        if (std::fabs(k.dx) > 1.4f && k.edge < 1.0f) v = 0.0f;  // fissure
        else if (k.dx < -0.8f) v += 0.25f;                      // the plate's lit left side
        c = ramp(BARK, 5, v);
        break;
    }
    case TL_LOG_TOP: {  // growth rings, a heart, a crack and a bark rim
        float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy) + 0.6f * smooth((float)x, (float)y, t, 4);
        if (d > 7.0f) { c = ramp(BARK, 5, 0.3f + 0.4f * n); break; }
        c = ramp(RING, 4, ((int)(d / 1.4f)) % 2 ? 0.35f : 0.75f);
        if (d < 1.4f) c = hex(RING[0]);
        if (std::fabs(dx - dy * 0.15f) < 0.5f && dy > 1.5f) c = hex(0x5a3c22);  // radial crack
        break;
    }
    case TL_BIRCH_SIDE: {  // papery bark: grey-cream with fibres, dashed lenticels, peeling patches and dark knots
        float v = 0.4f + 0.4f * smooth((float)x * 2.0f, (float)y * 0.5f, t, 4) + 0.35f * (n - 0.5f);
        if (h(x, y / 3, t + 4) > 0.7f) v -= 0.2f;  // vertical fibres
        static const uint32_t BI[5] = {0x948a78, 0xaea492, 0xc4bba8, 0xd6cebd, 0xe6dfcf};
        c = ramp(BI, 5, v);
        int row = y / 3;
        int dashX = (int)(h(row, 0, t + 1) * 16), dashL = 2 + (int)(h(row, 1, t + 2) * 4);
        if (y % 3 == 1 && wrap(x - dashX) < dashL && h(row, 2, t + 3) > 0.1f) c = h(x, y, t + 9) > 0.3f ? hex(0x4a3f34) : hex(0x6a5d4e);
        if (smooth((float)x, (float)y, t + 7, 8) > 0.72f && n > 0.3f) c = mixc(c, hex(0xc9a47c), 0.45f);  // peeling, warmer underbark
        Cell k = cells(x, y, 8, t + 5, 0.7f);
        if (h(k.id, 0, t) > 0.35f) {
            float ax = k.dx * 0.8f, ay = k.dy * 1.6f, d = std::sqrt(ax * ax + ay * ay);
            if (d < 1.2f) c = hex(0x1f1a16);
            else if (d < 1.9f && ay < 0) c = hex(0x5a4e42);
        }
        break;
    }
    case TL_REDWOOD_SIDE: {  // tall stringy fibres, deep straight furrows
        static const uint32_t RW[5] = {0x3a1a10, 0x52261a, 0x6a3322, 0x80432c, 0x945638};
        float v = 0.35f + 0.35f * h(x / 3, y / 6, t) + 0.15f * h(x, y / 2, t + 1);
        if (x % 3 == 2 && h(x, y / 5, t + 2) > 0.2f) v = 0.0f;
        else if (x % 3 == 0) v += 0.2f;
        c = ramp(RW, 5, v);
        break;
    }
    case TL_PALM_SIDE: {  // stacked leaf-scar rings, each overlapping the one below
        static const uint32_t PM[5] = {0x4a3826, 0x5e4830, 0x73593c, 0x896c4a, 0x9f805a};
        int seg = y % 5;
        float v = seg == 0 ? 0.05f : seg == 1 ? 0.85f : 0.4f + 0.2f * h(x / 2, y / 5, t) - (seg - 2) * 0.08f;
        if (seg == 0 && h(x, y, t + 3) > 0.7f) v = 0.3f;
        c = ramp(PM, 5, v);
        break;
    }
    case TL_LEAVES: {  // overlapping leaf clumps, each lit from the top-left, with dark gaps between
        Cell k = cells(x, y, 4, t + 2, 0.9f);
        float v = 0.35f + 0.25f * h(k.id, 4, t);
        if (k.edge < 0.7f) v = 0.0f;
        else if (k.dx + k.dy < -1.0f) v += 0.3f;
        else if (k.dx + k.dy > 1.2f) v -= 0.15f;
        if (n > 0.96f) v = 0.95f;
        c = ramp(LEAF, 5, v);
        break;
    }
    case TL_NEEDLES: {  // dense needle sprays fanning diagonally both ways
        int d1 = wrap(x + y), d2 = wrap(x - y);
        float v = 0.25f + 0.25f * smooth((float)x, (float)y, t, 4);
        if (d1 % 4 == 0 && h(x / 4, y / 2, t + 11) > 0.35f) v += 0.45f;
        else if (d2 % 4 == 2 && h(x / 2, y / 4, t + 12) > 0.45f) v += 0.3f;
        if (n < 0.06f) v = 0.0f;
        c = ramp(NEEDLE, 4, v);
        break;
    }
    case TL_CACTUS: {  // vertical ribs (lit left face, dark right face) with spine tufts
        static const uint32_t CA[4] = {0x2c4a22, 0x3d602b, 0x4f7535, 0x648a42};
        int rx = x % 5;
        float v = (rx == 0 ? 0.1f : rx == 1 ? 0.85f : rx == 2 ? 0.6f : 0.4f) + 0.08f * (n - 0.5f);
        c = ramp(CA, 4, v);
        if (rx == 2 && y % 4 == 1) c = hex(0xe8dcb8);
        break;
    }
    case TL_CHEST_SIDE: case TL_CHEST_FRONT: case TL_CHEST_TOP: {  // planked box with brass corner bands
        int yy = y % 5;
        float v = 0.35f + 0.25f * h(y / 5, 1, t) + 0.15f * smooth((float)x * 0.3f, (float)y, t, 2);
        if (yy == 4) v = 0.0f;
        if (yy == 0) v += 0.15f;
        c = ramp(WOOD, 5, v);
        bool band = x <= 1 || x >= 14 || y <= 1 || y >= 14;
        if (band) c = ramp(BRASS, 5, (x == 0 || y == 0) ? 0.85f : (x == 15 || y == 15) ? 0.2f : 0.55f);
        if ((x <= 1 || x >= 14) && (y <= 1 || y >= 14)) c = hex(BRASS[4]);  // corner caps
        if (t == TL_CHEST_SIDE && y == 6 && !band) c = hex(0x3a2716);  // lid line
        if (t == TL_CHEST_FRONT) {
            if (y == 6 && !band) c = hex(0x3a2716);
            if (x >= 6 && x <= 9 && y >= 5 && y <= 9) {  // brass latch with a keyhole
                c = ramp(BRASS, 5, (x == 6 || y == 5) ? 0.9f : (x == 9 || y == 9) ? 0.25f : 0.65f);
                if (x >= 7 && x <= 8 && y == 7) c = hex(0x1e1712);
            }
        }
        break;
    }
    case TL_ORE_COPPER: case TL_ORE_IRON: case TL_ORE_GOLD: case TL_ORE_CRYSTAL: case TL_ORE_RUBY: {
        c = stoneAt(x, y, TL_STONE);
        int k = t - TL_ORE_COPPER;
        static const uint32_t* OR[5] = {COPPER, STEEL, GOLD, CRYSTAL, RUBY};
        if (k >= 3) {  // gems: little crystal shards poking out of the rock
            Cell g = cells(x, y, 5, t + 30, 0.8f);
            bool on = h(g.id, 2, t) > 0.4f;
            if (on && g.d1 < 2.2f) {
                float side = g.dx * 0.8f + g.dy;
                c = ramp(OR[k], 5, side < -0.6f ? 0.95f : side < 0.4f ? 0.65f : 0.3f);
                if (g.d1 < 0.6f) c = hex(0xffffff);
            } else if (on && g.d1 < 3.0f) c = hex(STONE[0]);
        } else {  // metals: rounded nuggets with a dark rim and a bright glint
            Cell g = cells(x, y, 4, t + 30, 0.9f);
            bool on = h(g.id, 2, t) > 0.5f;
            if (on && g.d1 < 1.6f) {
                c = ramp(OR[k], 5, (g.dx + g.dy < -0.5f) ? 0.85f : (g.dx + g.dy < 0.5f) ? 0.55f : 0.3f);
                if (g.dx < -0.5f && g.dy < -0.5f && g.d1 < 1.0f) c = hex(OR[k][4]);
            } else if (on && g.d1 < 2.3f) c = hex(STONE[0]);
        }
        break;
    }
    case TL_FURNACE_SIDE: case TL_FURNACE_FRONT: case TL_FURNACE_TOP: {
        c = pebbles(x, y, 5, TL_COBBLE + 3, STONE, 5, 0.7f);
        if (x == 0 || y == 0) c = hex(STONE[3]);
        if (x == 15 || y == 15) c = hex(STONE[0]);
        if (t == TL_FURNACE_FRONT) {
            float dx = x - 7.5f, dy = y - 9.0f;
            bool arch = (y >= 9 && y <= 13 && x >= 4 && x <= 11) || (dx * dx + dy * dy < 16.5f && y < 9 && y >= 5);
            bool archRim = !arch && ((y >= 8 && y <= 14 && x >= 3 && x <= 12) || (dx * dx + dy * dy < 25.0f && y < 9 && y >= 4));
            if (archRim) c = ramp(STONE, 5, x < 7 ? 0.85f : 0.45f);
            if (arch) {  // the firebox: dark inside, embers glowing along the bottom
                c = hex(0x1a120d);
                if (y >= 12) c = h(x, y, t) > 0.4f ? hex(0xd8762e) : hex(0x8a3a1c);
                if (y == 11 && h(x, y, t) > 0.6f) c = hex(0x8a3a1c);
            }
        }
        if (t == TL_FURNACE_TOP && x >= 5 && x <= 10 && y >= 5 && y <= 10)  // the flue
            c = (x == 5 || y == 5) ? hex(STONE[0]) : (x == 10 || y == 10) ? hex(STONE[3]) : hex(0x15100c);
        break;
    }
    case TL_COPPER_BLOCK: case TL_IRON_BLOCK: case TL_GOLD_BLOCK: {  // a stack of four cast ingots
        static const uint32_t* MR[3] = {COPPER, STEEL, GOLD};
        const uint32_t* R = MR[t - TL_COPPER_BLOCK];
        int lx = x % 8, ly = y % 8, s = bevelSide(lx, ly, 0, 0, 7, 7);
        float v;
        if (s > 0) v = 0.92f;
        else if (s < 0) v = 0.12f;
        else {
            v = 0.5f + 0.12f * (n - 0.5f);
            if (lx + ly == 5 || lx + ly == 6) v = 0.8f;  // diagonal sheen
            if (lx == 1 || ly == 1) v = 0.7f;
        }
        c = ramp(R, 5, v);
        break;
    }
    case TL_CRYSTAL_BLOCK: case TL_RUBY_BLOCK: {  // cut gem: diamond facets with bright edges
        const uint32_t* R = t == TL_CRYSTAL_BLOCK ? CRYSTAL : RUBY;
        int fx = x % 8, fy = y % 8, d = std::abs(fx - 4) + std::abs(fy - 4);
        float v = d == 4 ? 0.95f : (fx < 4) == (fy < 4) ? ((fx < 4) ? 0.75f : 0.35f) : ((fx < 4) ? 0.55f : 0.45f);
        if (d == 0) v = 0.99f;
        if (x == 0 || y == 0) v = 0.85f;
        if (x == 15 || y == 15) v = 0.1f;
        c = ramp(R, 5, v);
        break;
    }
    case TL_COBBLE: c = pebbles(x, y, 5, TL_COBBLE, STONE, 5, 0.6f); if (c.r < 0.3f) c = hex(STONE[1]); break;
    case TL_GRAVEL: {  // small mixed pebbles: greys with a few warm brown ones
        static const uint32_t BR[5] = {0x4f3f30, 0x63503d, 0x77634c, 0x8a755c, 0x9c876c};
        Cell k = cells(x, y, 3, t, 0.9f);
        if (k.edge < 0.55f) { c = hex(0x3b3631); break; }
        bool brown = h(k.id, 5, t) > 0.7f;
        c = ramp(brown ? BR : STONE, 5, 0.3f + 0.4f * h(k.id, 1, t) + (k.dx + k.dy < -0.4f ? 0.25f : 0.0f));
        break;
    }
    case TL_SMOOTH_STONE: {  // a polished slab with a cut border
        float v = 0.55f + 0.15f * smooth((float)x, (float)y, t, 8) + 0.05f * (n - 0.5f);
        int s = bevelSide(x, y, 0, 0, 15, 15);
        if (s > 0) v = 0.9f;
        else if (s < 0) v = 0.15f;
        else if (x == 1 || y == 1) v = 0.4f;
        c = ramp(STONE, 5, v);
        break;
    }
    case TL_CLAY: {  // smooth with soft smears
        float v = 0.45f + 0.25f * smooth((float)x * 0.5f, (float)y * 2.0f, t, 4) + 0.08f * (n - 0.5f);
        if (h(x / 4, y, t + 3) > 0.93f) v -= 0.25f;
        c = ramp(CLAY, 4, v);
        break;
    }
    case TL_RED_BRICKS: {  // fired bricks: each its own shade, pale mortar, lit top edges
        int row = y / 4, off = (row % 2) * 4;
        int lx = wrap(x + off) % 8, bx = wrap(x + off) / 8, ly = y % 4;
        if (ly == 3 || lx == 7) { c = hex(0xb5a894); break; }
        float v = 0.25f + 0.45f * h(bx, row, t) + (ly == 0 ? 0.2f : 0.0f) + 0.08f * (n - 0.5f);
        if (lx == 6) v -= 0.15f;
        c = ramp(BRICK, 4, v);
        break;
    }
    case TL_GLASS: {  // a pale frame and two glints; the middle is see-through
        bool edge = x == 0 || x == 15 || y == 0 || y == 15;
        bool glint = (x - y == 7 && x >= 9 && x <= 12) || (x - y == 9 && x >= 12 && x <= 13);
        solid = edge || glint;
        c = edge ? hex(0xd9e4dd) : hex(0xf4fbf6);
        break;
    }
    case TL_LADDER: {  // two side rails with pegged rungs
        bool rail = (x >= 2 && x <= 3) || (x >= 12 && x <= 13);
        bool rung = (y % 4 == 1) && x > 3 && x < 12;
        solid = rail || rung;
        float v = rail ? (x == 2 || x == 12 ? 0.75f : 0.45f) : 0.6f;
        if (rung && (x == 4 || x == 11)) v = 0.2f;  // pegs
        if (rail && y % 4 == 1) v = 0.2f;
        c = ramp(WOOD, 5, v);
        break;
    }
    case TL_SAPLING: {  // a sprout: thin stem and three leaves
        solid = false;
        bool stem = (x == 7 || x == 8) && y >= 7;
        float dx1 = x - 4.5f, dy1 = y - 8.0f, dx2 = x - 10.5f, dy2 = y - 6.5f, dx3 = x - 7.5f, dy3 = y - 3.5f;
        bool l1 = dx1 * dx1 * 0.5f + dy1 * dy1 < 4.0f, l2 = dx2 * dx2 * 0.5f + dy2 * dy2 < 4.0f, l3 = dx3 * dx3 + dy3 * dy3 * 0.6f < 6.0f;
        if (stem) { solid = true; c = x == 7 ? hex(0x6f5a3a) : hex(0x564529); }
        else if (l1 || l2 || l3) {
            solid = true;
            bool lit = (l1 && dy1 < 0) || (l2 && dy2 < 0) || (l3 && dy3 < 0);
            c = ramp(LEAF, 5, lit ? 0.85f : 0.5f);
        }
        break;
    }
    case TL_TALLGRASS: {  // a clump of blades, darker at the root, lit tips
        solid = false;
        static const int BX[8] = {1, 3, 4, 6, 8, 10, 12, 14};
        for (int k = 0; k < 8; k++) {
            int hgt = 6 + (int)(h(k, 1, t) * 9), lean = (int)(h(k, 2, t) * 5) - 2;
            int bx = BX[k] + ((15 - y) * lean) / 12;
            if (x == bx && y >= 16 - hgt) {
                solid = true;
                c = ramp(GRASS, 5, 0.15f + 0.8f * (16 - y) / (float)hgt);
            }
        }
        break;
    }
    case TL_FLOWER_YELLOW: case TL_FLOWER_RED: case TL_FLOWER_PURPLE: case TL_FLOWER_WHITE: case TL_FLOWER_ORANGE: case TL_FLOWER_BLUE: {
        // a five-petal bloom on a leafy stem; petals shaded light to dark from the top-left
        static const uint32_t PET[6][3] = {{0xb08a1c, 0xe0b83a, 0xf5dc78}, {0x8a2028, 0xb83a3a, 0xde6a5c},
                                           {0x5a3a7a, 0x7d58a0, 0xa686c4}, {0xb8b0a0, 0xddd6c6, 0xf6f1e4},
                                           {0xa04a18, 0xcf6e2a, 0xeb9a50}, {0x2f4f86, 0x4a72aa, 0x7ea0cc}};
        const uint32_t* P = PET[t - TL_FLOWER_YELLOW];
        solid = false;
        bool stem = x == 7 && y >= 8;
        bool leafL = (y == 11 && (x == 5 || x == 6)) || (y == 10 && x == 4);
        bool leafR = (y == 12 && (x == 8 || x == 9)) || (y == 11 && x == 10);
        float dx = x - 7.0f, dy = y - 5.0f;
        float a = std::atan2(dy, dx), r = std::sqrt(dx * dx + dy * dy);
        float petalR = 3.0f + 1.4f * std::cos(a * 5.0f + 0.6f);
        if (r < 1.2f) { solid = true; c = t == TL_FLOWER_YELLOW ? hex(0x8a5a1a) : hex(0xe8c048); }
        else if (r < petalR) { solid = true; c = hex(P[(dx + dy < -1.5f) ? 2 : (dx + dy < 1.5f) ? 1 : 0]); }
        else if (stem) { solid = true; c = hex(0x3e6a2a); }
        else if (leafL || leafR) { solid = true; c = hex(leafL ? 0x4f7f33 : 0x305522); }
        break;
    }
    case TL_BUSH: {  // a round shrub of leaf clumps on a short stem, tinted per plant
        float dx = x - 7.5f, dy = y - 7.5f;
        bool inside = dx * dx + dy * dy * 1.3f < 46.0f;
        Cell k = cells(x, y, 4, t + 2, 0.9f);
        solid = inside && k.edge > 0.5f;
        c = ramp(LEAF, 5, 0.35f + 0.25f * h(k.id, 4, t) + (k.dx + k.dy < -1.0f ? 0.3f : 0.0f) + (dy > 3 ? -0.15f : 0.0f));
        if ((x == 7 || x == 8) && y >= 13) { solid = true; c = hex(0x4e3826); }
        break;
    }
    case TL_REED: {  // three stalks, one with a cattail head
        solid = false;
        static const int RX[3] = {4, 8, 11};
        for (int k = 0; k < 3; k++)
            if (x == RX[k] && y >= 2 + k) { solid = true; c = ramp(GRASS, 5, 0.2f + 0.6f * (16 - y) / 16.0f); }
        if ((x == 8 || x == 9) && y >= 2 && y <= 6) { solid = true; c = x == 8 ? hex(0x6b4426) : hex(0x50301a); }
        break;
    }
    case TL_BONE_SIDE: {  // bundled bones: rounded rods with lit left sides
        int rx = x % 5;
        float v = rx == 4 ? 0.05f : rx == 0 ? 0.9f : 0.55f - rx * 0.1f;
        if (y == 0 || y == 15) v *= 0.6f;
        c = ramp(BONE, 4, v + 0.05f * (n - 0.5f));
        break;
    }
    case TL_BONE_TOP: {  // the rod ends, each with a marrow dot
        float dx = x % 5 - 2.0f, dy = y % 5 - 2.0f, d = dx * dx + dy * dy;
        c = ramp(BONE, 4, d > 5.0f ? 0.05f : d < 1.1f ? 0.25f : (dx + dy < 0 ? 0.9f : 0.55f));
        break;
    }
    case TL_HOPPER: {  // an iron funnel seen from above: rim, sloping walls, dark throat
        int d = std::max(std::abs(x * 2 - 15), std::abs(y * 2 - 15)) / 2;  // 0 centre .. 7 rim
        float v = d >= 7 ? (x == 0 || y == 0 ? 0.9f : 0.15f) : d >= 6 ? 0.6f : d <= 1 ? 0.0f : 0.25f + d * 0.06f;
        if (d >= 2 && d <= 5 && (x == y || x == 15 - y)) v -= 0.12f;  // the funnel's folds
        c = ramp(IRON, 5, v);
        break;
    }
    case TL_QUARRY_SIDE: case TL_QUARRY_FRONT: case TL_QUARRY_TOP: {  // dark iron casing banded in brass
        c = ramp(IRON, 5, 0.45f + 0.15f * h(x, y / 4, t) + 0.05f * (n - 0.5f));
        if (x == 0 || y == 0) c = hex(IRON[4]);
        if (x == 15 || y == 15) c = hex(IRON[0]);
        if (t != TL_QUARRY_TOP && (y == 2 || y == 3 || y == 12 || y == 13)) c = ramp(BRASS, 5, y == 2 || y == 12 ? 0.85f : 0.4f);
        if (t != TL_QUARRY_TOP && (y == 3 || y == 13) && x % 4 == 1) c = hex(BRASS[4]);  // rivets
        if (t == TL_QUARRY_TOP) {  // the drill head
            float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy);
            if (d < 5.5f) c = ramp(STEEL, 5, ((int)(std::atan2(dy, dx) * 2.5f + 8) % 2) ? 0.85f : 0.3f);
            if (d < 1.5f) c = hex(IRON[0]);
        }
        if (t == TL_QUARRY_FRONT && x >= 5 && x <= 10 && y >= 5 && y <= 10)  // a crystal-lit gauge
            c = (x == 5 || y == 5 || x == 10 || y == 10) ? hex(BRASS[3]) : ((x + y) % 3 ? hex(CRYSTAL[2]) : hex(CRYSTAL[4]));
        break;
    }
    default:
        if (t >= TL_GEN_SIDE && t <= TL_SOLAR_TOP) {
            // workshop machines: a brass panel in an iron frame with corner rivets; each front/top has its own part
            int s = bevelSide(x, y, 0, 0, 15, 15);
            c = ramp(BRASS, 5, 0.45f + 0.12f * h(x / 4, y, t) + 0.05f * (n - 0.5f));
            if (x <= 1 || y <= 1 || x >= 14 || y >= 14) c = ramp(IRON, 5, s > 0 ? 0.85f : s < 0 ? 0.05f : 0.45f);
            if ((x == 1 || x == 14) && (y == 1 || y == 14)) c = hex(BRASS[4]);
            if (t == TL_GEN_FRONT && x >= 4 && x <= 11 && y >= 5 && y <= 12) {  // firebox with a grate
                c = (x == 6 || x == 9) ? hex(IRON[1]) : (y >= 10 ? (h(x, y, t) > 0.4f ? hex(0xe08a34) : hex(0x9a3e1a)) : hex(0x2a1810));
                if (x == 4 || y == 5) c = hex(IRON[0]);
            }
            if (t == TL_GEN_TOP && (x == 4 || x == 11) && y > 3 && y < 12) c = hex(IRON[0]);  // vents
            if (t == TL_GEN_SIDE && y >= 6 && y <= 9 && x >= 2 && x <= 13) c = ramp(COPPER, 5, y == 6 ? 0.85f : y == 9 ? 0.2f : 0.55f);  // a copper pipe
            if (t == TL_MINER_FRONT) {  // the drill bit, in concentric steel teeth
                float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy);
                if (d < 5.5f) c = ramp(STEEL, 5, ((int)(d * 1.2f) % 2) ? 0.3f : 0.85f);
                if (d < 1.2f) c = hex(IRON[0]);
            }
            if (t == TL_MINER_TOP && x >= 5 && x <= 10 && y >= 5 && y <= 10) c = ramp(COPPER, 5, (x + y) % 2 ? 0.7f : 0.4f);
            if (t == TL_PLACER_FRONT && x >= 4 && x <= 11 && y >= 4 && y <= 11)  // a push plate in a dark slot
                c = (x == 4 || x == 11 || y == 4 || y == 11) ? hex(IRON[0]) : ramp(STEEL, 5, (x == 5 || y == 5) ? 0.9f : 0.55f);
            if (t == TL_PLACER_TOP && (x == 7 || x == 8 || y == 7 || y == 8) && x > 3 && x < 12 && y > 3 && y < 12) c = hex(COPPER[3]);
            if (t == TL_SOLAR_TOP) {  // crystal cells in a brass lattice: the old world's light catchers
                bool grid = x % 5 == 0 || y % 5 == 0;
                c = grid ? hex(BRASS[3]) : ramp(CRYSTAL, 5, ((x % 5) + (y % 5) < 4) ? 0.75f : 0.4f);
            }
            if ((t == TL_SOLAR_FRONT || t == TL_SOLAR_SIDE) && y >= 13) c = ramp(IRON, 5, 0.3f);
            break;
        }
        if (t >= TL_GLASS_CT && t <= TL_GLASS_CT_END) {  // glass that joins its neighbours: frames only on open edges
            int m = t - TL_GLASS_CT;
            bool edge = ((m & 1) && y == 0) || ((m & 2) && y == T - 1) || ((m & 4) && x == 0) || ((m & 8) && x == T - 1);
            bool glint = (x - y == 7 && x >= 9 && x <= 12) || (x - y == 9 && x >= 12 && x <= 13);
            solid = edge || glint;
            c = edge ? hex(0xd9e4dd) : hex(0xf4fbf6);
        }
        break;
    }
    return o;
}
// How much natural grain a tile gets (0 = made things that should stay crisp).
float grit(int t) {
    switch (t) {
    case TL_SMOKED_WOOD: return 0.2f;
    case TL_BIRCH_SIDE: case TL_SNOW: case TL_SNOW_SIDE: case TL_SAND: case TL_RED_SAND: case TL_CLAY: return 0.22f;
    case TL_LOG_TOP: case TL_CACTUS: case TL_PALM_SIDE: case TL_REDWOOD_SIDE: case TL_LOG_SIDE: case TL_BONE_SIDE: case TL_BONE_TOP: return 0.2f;
    case TL_GRASS_TOP: case TL_GRASS_SIDE: case TL_DIRT: case TL_STONE: case TL_GRAVEL: case TL_COBBLE: case TL_LEAVES: case TL_NEEDLES: return 0.14f;
    case TL_ORE_COPPER: case TL_ORE_IRON: case TL_ORE_GOLD: case TL_ORE_CRYSTAL: case TL_ORE_RUBY: return 0.12f;
    case TL_TALLGRASS: case TL_BUSH: case TL_REED: case TL_SAPLING: return 0.16f;
    case TL_PLANKS: case TL_LADDER: case TL_CHEST_SIDE: case TL_CHEST_FRONT: case TL_CHEST_TOP: return 0.1f;
    case TL_FURNACE_SIDE: case TL_FURNACE_FRONT: case TL_FURNACE_TOP: case TL_BRICKS: case TL_RED_BRICKS: case TL_SMOOTH_STONE: return 0.08f;
    default: return 0;
    }
}
}  // namespace

void paintBlockAtlas(std::vector<uint8_t>& px) {
    for (int t = 0; t < TL_COUNT; t++) {
        v3 tint = tileTint(t);
        for (int y = 0; y < T; y++)
            for (int x = 0; x < T; x++) {
                Texel o = paint(t, x, y);
                float g = grit(t);
                if (g > 0 && o.solid) {  // natural materials: fine per-texel grain plus a soft mottle, so nothing reads as clean
                    float k = 1.0f + g * (h(x, y, t + 777) - 0.5f) + g * 0.8f * (smooth((float)x, (float)y, t + 778, 4) - 0.5f);
                    o.c.r *= k; o.c.g *= k; o.c.b *= k;
                }
                int tx = (t % 16) * T + x, ty = (t / 16) * T + y;
                uint8_t* p = &px[(ty * A + tx) * 4];
                // stored as a ratio to the tile's tint, half scale (the shader doubles it back)
                p[0] = (uint8_t)std::min(255.0f, o.c.r / std::max(0.05f, tint.x) * 128.0f);
                p[1] = (uint8_t)std::min(255.0f, o.c.g / std::max(0.05f, tint.y) * 128.0f);
                p[2] = (uint8_t)std::min(255.0f, o.c.b / std::max(0.05f, tint.z) * 128.0f);
                p[3] = o.solid ? 255 : 0;
            }
    }
}

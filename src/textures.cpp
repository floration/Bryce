// Procedural block textures: every tile is a 16x16 grid of colour multipliers.
// The vertex/instance colour supplies the block's hue; a texel stores how much brighter or darker (and which tint)
// that pixel is, at half scale (128 = 1.0) so tiles can both darken and brighten. Alpha 0 = cut-out (plants, glass, ladders).
#include "vkr.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
const int A = 256, T = 16;

// ---- noise helpers ----
float h(int x, int y, int t) {  // white noise per texel, 0..1
    uint32_t v = ((uint32_t)x * 73856093u) ^ ((uint32_t)y * 19349663u) ^ ((uint32_t)t * 83492791u);
    v ^= v >> 13; v *= 0x5bd1e995; v ^= v >> 15;
    return (v & 1023) / 1023.0f;
}
float clump(int x, int y, int t) { return 0.6f * h(x / 2, y / 2, t + 31) + 0.4f * h(x, y, t); }  // soft 2-texel clumps
float smooth(float x, float y, int t, float scale) {  // bilinear value noise, wraps every 16 texels so tiles stay seamless
    float fx = x / scale, fy = y / scale;
    int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy), p = (int)(16 / scale);
    float tx = fx - x0, ty = fy - y0;
    tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
    auto at = [&](int i, int j) { return h(((i % p) + p) % p, ((j % p) + p) % p, t + 101); };
    float a = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * tx, b = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * tx;
    return a + (b - a) * ty;
}
bool rim(int x, int y, int w = 1) { return x < w || y < w || x >= T - w || y >= T - w; }
// Running-bond pattern: true on mortar lines. rowH texels per course, brickW per brick, alternate rows shifted half a brick.
bool mortar(int x, int y, int rowH, int brickW) {
    int row = y / rowH;
    return (y % rowH) == rowH - 1 || ((x + (row % 2) * (brickW / 2)) % brickW) == 0;
}
// Beveled metal/gem plate: bright top-left edge, dark bottom-right edge, a diagonal sheen.
float bevel(int x, int y, float sheen) {
    if (x == 0 || y == 0) return 1.35f;
    if (x == T - 1 || y == T - 1) return 0.6f;
    if (x == 1 || y == 1) return 1.15f;
    if (x == T - 2 || y == T - 2) return 0.78f;
    float d = std::fabs((x + y) - 12.0f);
    return 0.95f + sheen * std::max(0.0f, 1.0f - d / 3.0f);
}

struct Texel { float r = 1, g = 1, b = 1, v = 1; bool solid = true; };

Texel paint(int t, int x, int y) {
    Texel o;
    float n = h(x, y, t), c = clump(x, y, t);
    float& v = o.v;
    float& r = o.r;
    float& g = o.g;
    float& b = o.b;
    bool& solid = o.solid;
    (void)r; (void)g; (void)b; (void)solid;
    switch (t) {
    case TL_GRASS_TOP:  // soft patches plus short bright blade tips
        v = 0.78f + 0.3f * smooth((float)x, (float)y, t, 4) + 0.14f * n;
        if (h(x, y / 2, t + 3) > 0.86f) v *= 1.18f;
        if (n < 0.06f) v *= 0.78f;
        break;
    case TL_GRASS_SIDE: {
        v = 0.8f + 0.35f * c;
        int fringe = 3 + (h(x, 0, t + 5) > 0.5f) + (h(x, 1, t + 6) > 0.75f) * 2;  // ragged green edge
        if (y < fringe) { r = 0.9f; g = 1.9f; b = 0.85f; v = 0.85f + 0.3f * n; }
        break;
    }
    case TL_DIRT:  // clods with dark crumbs and the odd pale pebble
        v = 0.74f + 0.3f * smooth((float)x, (float)y, t, 4) + 0.16f * n;
        if (h(x / 2, y / 2, t + 7) > 0.9f) v = 0.58f;
        if (n < 0.03f) { v = 1.25f; r = 1.05f; g = 1.0f; b = 0.95f; }
        break;
    case TL_SAND: v = 0.9f + 0.18f * c; if (n > 0.96f) v = 0.8f; break;
    case TL_STONE: {  // large soft blotches, a few hairline cracks
        v = 0.78f + 0.26f * smooth((float)x, (float)y, t, 8) + 0.12f * n;
        float s2 = smooth((float)x + 3, (float)y, t + 5, 4);
        if (s2 > 0.72f) v *= 0.84f;
        if (std::abs(x - (int)(8 + 4 * std::sin(y * 0.7f + 1.3f))) == 0 && h(0, y / 3, t + 9) > 0.55f) v *= 0.72f;  // crack
        break;
    }
    case TL_SNOW: v = 0.95f + 0.08f * c; break;
    case TL_SNOW_SIDE: {
        v = 0.85f + 0.25f * n;
        int fringe = 3 + (h(x, 0, t + 5) > 0.45f) * 2;
        if (y < fringe) { r = 1.7f; g = 1.75f; b = 1.8f; v = 0.97f + 0.05f * n; }
        break;
    }
    case TL_PLANKS: {  // four boards with grain streaks, end joints and nail heads
        int row = y / 4, joint = (row * 7 + 3) % T;
        bool seam = (y % 4) == 3 || x == joint;
        float grain = smooth((float)x * 0.25f, (float)y * 2.0f, t + row, 2);
        v = seam ? 0.66f : 0.88f + 0.16f * grain + 0.05f * n;
        if (!seam && (y % 4) == 0) v *= 1.06f;  // light catches the top edge of each board
        if (!seam && (x == (joint + 1) % T || x == (joint + T - 1) % T) && (y % 4) == 1) v = 0.6f;  // nails
        if (!seam && h(x / 2, row, t + 3) > 0.95f) v = 0.72f;  // knots
        break;
    }
    case TL_BRICKS: {  // stone bricks: per-brick shade, lit top edges, deep mortar
        int row = y / 4;
        if (mortar(x, y, 4, 8)) { v = 1.3f; break; }
        v = 0.8f + 0.14f * h((x + (row % 2) * 4) / 8, row, t) + 0.1f * n;
        if (y % 4 == 0) v *= 1.08f;
        if (y % 4 == 2) v *= 0.95f;
        break;
    }
    case TL_LOG_SIDE: {  // bark: furrows of varying width that wander slightly down the trunk
        int fx = (x + (int)(1.5f * std::sin(y * 0.5f + x))) & 15;
        float furrow = smooth((float)fx, 0, t, 2);
        v = (furrow > 0.6f ? 0.68f : 0.95f + 0.12f * furrow) * (0.9f + 0.15f * h(x, y / 3, t));
        break;
    }
    case TL_BIRCH_SIDE: v = 1.0f - 0.08f * n; if (h(x / 2, y / 3, t) > 0.8f) v = 0.22f; if ((y % 5 == 0) && h(x, y, t + 7) > 0.6f) v = 0.6f; break;
    case TL_LOG_TOP: {
        float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy);
        v = (((int)(d / 1.5f)) % 2 ? 0.86f : 1.08f) * (0.95f + 0.1f * n);
        if (d > 6.8f) v = 0.65f + 0.1f * n;  // bark rim
        break;
    }
    case TL_LEAVES: {  // leaf clusters: lit upper-left of each clump, dark gaps between
        float s3 = smooth((float)x, (float)y, t, 4);
        v = n > 0.86f ? 0.38f : 0.68f + 0.45f * s3 + 0.12f * c;
        if (s3 > 0.62f && h(x + 1, y + 1, t) < 0.4f) v *= 1.15f;
        break;
    }
    case TL_NEEDLES: {  // short broken needle strokes instead of one continuous diagonal
        bool stroke = ((x + y * 3) % 4 == 0) && h(x / 3, y / 2, t + 11) > 0.3f;
        v = stroke ? 1.12f + 0.1f * n : 0.72f + 0.3f * c;
        if (n < 0.05f) v *= 0.75f;
        break;
    }
    case TL_CACTUS:
        v = (x == 2 || x == 7 || x == 12) ? 0.72f : 1.0f + 0.12f * n;
        if ((x == 2 || x == 7 || x == 12) && y % 4 == 1) v = 1.6f;  // spines
        break;
    case TL_CHEST_SIDE: v = (y <= 1 || y >= 14 || x <= 1 || x >= 14) ? 0.68f : (y == 6 ? 0.7f : 0.95f + 0.1f * h(x / 3, y, t) + 0.05f * n); break;
    case TL_CHEST_FRONT:
        v = (y <= 1 || y >= 14 || x <= 1 || x >= 14) ? 0.68f : 0.95f + 0.1f * h(x / 3, y, t) + 0.05f * n;
        if (y == 6) v = 0.6f;
        if (x >= 6 && x <= 9 && y >= 5 && y <= 9) { r = 2.0f; g = 1.6f; b = 0.6f; v = (x == 6 || x == 9 || y == 5 || y == 9) ? 0.75f : 1.0f; }  // latch
        break;
    case TL_CHEST_TOP: v = (x <= 1 || x >= 14 || y <= 1 || y >= 14) ? 0.68f : 0.95f + 0.1f * h(x / 3, y, t) + 0.05f * n; break;
    case TL_ORE_COPPER: case TL_ORE_IRON: case TL_ORE_GOLD: case TL_ORE_CRYSTAL: case TL_ORE_RUBY: {
        // stone with coloured flecks; the vertex colour is the stone grey, so flecks are ore/stone ratios
        static const float OC[5][3] = {{0.95f, 0.5f, 0.25f}, {0.92f, 0.8f, 0.68f}, {1.0f, 0.82f, 0.2f}, {0.35f, 0.9f, 1.0f}, {1.0f, 0.15f, 0.3f}};
        const float* oc = OC[t - TL_ORE_COPPER];
        // same soft blotches as plain stone, so ore blocks sit in the rock instead of looking grainier
        v = 0.78f + 0.26f * smooth((float)x, (float)y, TL_STONE, 8) + 0.12f * n;
        if (smooth((float)x + 3, (float)y, TL_STONE + 5, 4) > 0.72f) v *= 0.84f;
        // flecks in a few clusters, each with a dark rim so they read against the stone
        bool fleck = h(x / 2, y / 2, t + 50) > 0.7f && h(x, y, t + 70) > 0.3f;
        bool rimFleck = !fleck && (h((x + 1) / 2, y / 2, t + 50) > 0.7f || h(x / 2, (y + 1) / 2, t + 50) > 0.7f);
        if (rimFleck) v *= 0.7f;
        if (fleck) { r = oc[0] / 0.5f; g = oc[1] / 0.48f; b = oc[2] / 0.46f; v = (h(x, y, t + 90) > 0.5f ? 0.95f : 0.78f) * (t == TL_ORE_IRON ? 1.12f : 1.0f); }
        break;
    }
    case TL_FURNACE_SIDE: case TL_FURNACE_FRONT: case TL_FURNACE_TOP: {
        // cobbled stone with a rim; the front has a dark firebox and a grate
        v = 0.78f + 0.3f * h(x / 2, y / 2, TL_STONE + 40) + 0.08f * n;
        if (x == 0 || x == 15 || y == 0 || y == 15) v = 0.62f;
        if (t == TL_FURNACE_FRONT) {
            if (y >= 8 && y <= 13 && x >= 3 && x <= 12) v = (y == 8 || x == 3 || x == 12) ? 0.45f : 0.16f;
            if (y >= 3 && y <= 5 && x >= 4 && x <= 11 && (x % 2 == 0)) v = 0.3f;
        }
        if (t == TL_FURNACE_TOP && x >= 5 && x <= 10 && y >= 5 && y <= 10) v = 0.55f;
        break;
    }
    case TL_COPPER_BLOCK: case TL_IRON_BLOCK: case TL_GOLD_BLOCK: {  // beveled metal plate with a sheen and a seam
        static const float MC[3][3] = {{1.0f, 0.6f, 0.4f}, {1.0f, 1.0f, 1.05f}, {1.05f, 0.95f, 0.5f}};
        const float* m = MC[t - TL_COPPER_BLOCK];
        r = m[0]; g = m[1]; b = m[2];
        v = bevel(x, y, 0.35f) * (0.95f + 0.05f * n);
        if ((x == 7 || y == 7) && !rim(x, y, 2)) v *= 0.82f;  // the plate is four ingots pressed together
        break;
    }
    case TL_CRYSTAL_BLOCK: case TL_RUBY_BLOCK: {  // faceted gem block: diamond facets with bright edges
        int fx = x % 8, fy = y % 8;
        int d = std::abs(fx - 4) + std::abs(fy - 4);
        v = d == 4 ? 1.45f : (fx < 4) == (fy < 4) ? 1.05f + 0.1f * n : 0.82f + 0.08f * n;
        if (d == 0) v = 1.6f;
        if (rim(x, y)) v = 0.65f;
        break;
    }
    case TL_QUARRY_SIDE: case TL_QUARRY_FRONT: case TL_QUARRY_TOP: {
        v = 0.88f + 0.08f * h(x, y / 4, t) + 0.04f * n;  // heavy steel casing with hazard stripes
        if (rim(x, y)) v = 0.5f;
        if (t != TL_QUARRY_TOP && (y <= 2 || y >= 13) && !rim(x, y)) {
            bool stripe = ((x + y) / 2) % 2 == 0;
            if (stripe) { r = 1.9f; g = 1.5f; b = 0.3f; v = 0.75f; } else v = 0.3f;
        }
        if (t == TL_QUARRY_TOP) {  // the drill head seen from above
            float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy);
            if (d < 5.0f) { v = ((int)(std::atan2(dy, dx) * 2.5f + 8) % 2) ? 1.25f : 0.55f; r = 1.05f; g = 1.0f; b = 0.9f; }
            if (d < 1.5f) v = 0.3f;
        }
        if (t == TL_QUARRY_FRONT && x >= 5 && x <= 10 && y >= 5 && y <= 10) { r = 0.5f; g = 1.8f; b = 0.6f; v = (x + y) % 2 ? 0.9f : 0.6f; }  // status panel
        break;
    }
    case TL_RED_SAND: {  // wind ripples across the dunes
        float rip = std::sin((x + std::sin(y * 0.7f) * 2.0f) * 0.9f + y * 0.35f);
        v = 0.88f + 0.08f * rip + 0.12f * c;
        if (n > 0.95f) v = 0.78f;
        break;
    }
    case TL_REDWOOD_SIDE: {  // deep, straight, fibrous furrows
        bool furrow = (x % 5 == 0) || ((x % 5 == 3) && h(x, y / 4, t) > 0.5f);
        v = furrow ? 0.62f : 0.92f + 0.14f * h(x, y / 2, t + 2);
        break;
    }
    case TL_PALM_SIDE: {  // ringed segments like a palm trunk
        int seg = y % 5;
        v = seg == 0 ? 0.62f : seg == 1 ? 1.12f : 0.92f + 0.08f * h(x / 2, y, t);
        if (seg == 0 && h(x, y, t + 3) > 0.7f) v = 0.75f;
        break;
    }
    case TL_COBBLE: {  // irregular rounded stones with dark gaps
        int row = y / 4, ox = (row % 2) * 2;
        int cx = (x + ox) / 4;
        bool gap = (y % 4 == 0) || ((x + ox) % 4 == 0 && h(cx, row, t + 3) > 0.35f);
        v = gap ? 0.5f : 0.78f + 0.32f * h(cx, row, t) + 0.1f * n;
        break;
    }
    case TL_SMOOTH_STONE: v = 0.95f + 0.06f * n; if (y == 0 || y == 15) v = 0.78f; if (x == 0 || x == 15) v = 0.86f; break;
    case TL_CLAY: v = 0.92f + 0.12f * c; if (n > 0.95f) v = 0.82f; break;
    case TL_GLASS: {
        solid = x == 0 || x == 15 || y == 0 || y == 15 || (x - y == 7 && x >= 9 && x <= 12) || (x - y == 9 && x >= 12 && x <= 13);
        v = (x == 0 || x == 15 || y == 0 || y == 15) ? 1.05f : 1.4f;
        break;
    }
    case TL_GRAVEL: v = n < 0.14f ? 0.58f : 0.72f + 0.38f * h(x / 2, y / 2, t) + 0.08f * n; break;  // softer contrast
    case TL_RED_BRICKS: {
        int row = y / 4;
        if (mortar(x, y, 4, 8)) { r = 1.4f; g = 2.2f; b = 2.3f; v = 0.72f; break; }  // pale mortar against the red tint
        v = 0.85f + 0.12f * h((x + (row % 2) * 4) / 8, row, t) + 0.1f * n;
        if (y % 4 == 0) v *= 1.07f;
        break;
    }
    case TL_SAPLING: {  // a small sprout: stem and a few leaves, tinted per tree
        solid = false;
        bool stem = (x == 7 || x == 8) && y >= 8;
        float dx = x - 7.5f, dy = y - 6.0f;
        bool leaf = dx * dx * 0.6f + dy * dy < 16.0f && n > 0.25f;
        bool side = (y == 10 && (x == 4 || x == 5 || x == 10 || x == 11)) || (y == 11 && (x == 5 || x == 10));
        if (stem) { solid = true; r = 0.8f; g = 0.55f; b = 0.45f; v = 0.9f; }
        else if (leaf || side) { solid = true; v = 0.75f + 0.45f * c; }
        break;
    }
    case TL_GEN_SIDE: case TL_MINER_SIDE: case TL_PLACER_SIDE: case TL_SOLAR_SIDE: case TL_SOLAR_FRONT:
    case TL_GEN_TOP: case TL_MINER_TOP: case TL_PLACER_TOP: case TL_HOPPER:
    case TL_GEN_FRONT: case TL_MINER_FRONT: case TL_PLACER_FRONT: case TL_SOLAR_TOP: {
        // brushed metal panel with a dark rim and corner rivets; fronts and tops get their own feature
        v = 0.9f + 0.08f * h(x, y / 4, t) + 0.04f * n;
        bool rim = x == 0 || x == 15 || y == 0 || y == 15;
        if (rim) v = 0.55f;
        if ((x == 2 || x == 13) && (y == 2 || y == 13)) v = 1.25f;
        if (t == TL_HOPPER) { v = 0.6f + 0.1f * n; if (rim) v = 0.4f; if (x >= 4 && x <= 11 && y >= 4 && y <= 11) v = 0.25f; }
        if (t == TL_GEN_FRONT && x >= 4 && x <= 11 && y >= 6 && y <= 12) {  // a fire window
            bool bar = x == 6 || x == 9;
            if (bar) v = 0.4f;
            else { r = 2.0f; g = 1.1f; b = 0.4f; v = 0.7f + 0.3f * n; }
        }
        if (t == TL_GEN_TOP && (x == 4 || x == 11) && y > 3 && y < 12) v = 0.45f;  // vents
        if (t == TL_MINER_FRONT) {  // a drill bit: concentric teeth
            float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy);
            if (d < 5.5f) { v = ((int)(d * 1.2f) % 2) ? 0.5f : 1.3f; r = 1.1f; g = 1.0f; b = 0.8f; }
            if (d < 1.2f) v = 0.3f;
        }
        if (t == TL_MINER_TOP && x >= 5 && x <= 10 && y >= 5 && y <= 10) { r = 1.6f; g = 1.0f; b = 0.5f; v = 0.8f; }
        if (t == TL_PLACER_FRONT && x >= 4 && x <= 11 && y >= 4 && y <= 11) v = (x == 4 || x == 11 || y == 4 || y == 11) ? 1.3f : 0.2f;  // a push plate
        if (t == TL_PLACER_TOP && (x == 7 || x == 8 || y == 7 || y == 8) && x > 3 && x < 12 && y > 3 && y < 12) { r = 0.6f; g = 1.6f; b = 0.6f; v = 0.8f; }
        if (t == TL_SOLAR_TOP) {  // blue photovoltaic cells in a silver grid
            bool grid = x % 5 == 0 || y % 5 == 0;
            if (!grid) { r = 0.45f; g = 0.65f; b = 1.6f; v = 0.55f + 0.15f * h(x / 5, y / 5, t) + 0.05f * n; }
            else v = 1.1f;
        }
        break;
    }
    case TL_BONE_SIDE: v = (x % 5 == 2 ? 0.82f : 1.0f) * (0.94f + 0.08f * h(x, y / 4, t)); if (y == 0 || y == 15) v *= 0.85f; break;
    case TL_BONE_TOP: {
        float dx = x - 7.5f, dy = y - 7.5f, d = std::sqrt(dx * dx + dy * dy);
        v = d > 6.8f ? 0.82f : d < 2.5f ? 0.7f + 0.1f * n : 0.98f + 0.05f * n;  // marrow in the middle
        break;
    }
    case TL_LADDER: {
        bool rail = x == 2 || x == 3 || x == 12 || x == 13;
        bool rung = (y % 4 == 1) && x > 3 && x < 12;
        solid = rail || rung;
        v = (rail ? (x == 2 || x == 12 ? 0.8f : 1.0f) : 0.95f) + 0.08f * n;
        break;
    }
    case TL_TALLGRASS: {  // blades, tinted by the grass colour
        solid = false;
        static const int BX[7] = {1, 3, 5, 7, 9, 11, 14};
        for (int k = 0; k < 7; k++) {
            int hgt = 7 + (int)(h(k, 1, t) * 8), lean = (int)(h(k, 2, t) * 5) - 2;
            int bx = BX[k] + ((15 - y) * lean) / 12;
            if (x == bx && y >= 16 - hgt) { solid = true; v = 0.75f + 0.45f * (1.0f - y / 16.0f) + 0.1f * n; }
        }
        break;
    }
    case TL_FLOWER_YELLOW: case TL_FLOWER_RED: case TL_FLOWER_PURPLE: case TL_FLOWER_WHITE: case TL_FLOWER_ORANGE: case TL_FLOWER_BLUE: {
        static const float FC[6][3] = {{1.0f, 0.9f, 0.25f}, {0.95f, 0.22f, 0.28f}, {0.68f, 0.4f, 1.0f}, {0.98f, 0.98f, 0.98f}, {1.0f, 0.52f, 0.12f}, {0.35f, 0.58f, 1.0f}};
        const float* fc = FC[t - TL_FLOWER_YELLOW];
        solid = false;
        float dx = x - 7.5f, dy = y - 5.0f;
        bool stem = (x == 7 || x == 8) && y >= 7;
        bool leaf = (y == 11 && (x == 5 || x == 6 || x == 9 || x == 10)) || (y == 10 && (x == 4 || x == 11));
        bool petal = dx * dx * 0.8f + dy * dy < 9.5f;
        bool centre = dx * dx + dy * dy < 1.6f;
        if (centre) { solid = true; r = 1.0f; g = 0.82f; b = 0.25f; }
        else if (petal) { solid = true; r = fc[0]; g = fc[1]; b = fc[2]; v = 0.88f + 0.15f * n; }
        else if (stem || leaf) { solid = true; r = 0.25f; g = 0.5f; b = 0.16f; v = 0.85f + 0.2f * n; }
        break;
    }
    case TL_BUSH: {  // leafy clump on a short stem, tinted
        float dx = x - 7.5f, dy = y - 8.0f;
        solid = dx * dx + dy * dy * 1.3f < 44.0f && n > 0.18f;
        v = 0.7f + 0.5f * c;
        if ((x == 7 || x == 8) && y >= 13) { solid = true; v = 0.5f; }
        break;
    }
    case TL_REED: {
        solid = false;
        static const int RX[3] = {4, 8, 11};
        for (int k = 0; k < 3; k++)
            if (x == RX[k] && y >= 2 + k) { solid = true; r = 0.35f; g = 0.48f; b = 0.18f; v = 0.85f + 0.2f * n; }
        if ((x == 8 || x == 9) && y >= 2 && y <= 6) { solid = true; r = 0.42f; g = 0.26f; b = 0.12f; v = 1; }  // cattail head
        break;
    }
    default:
        if (t >= TL_GLASS_CT && t <= TL_GLASS_CT_END) {  // glass that joins its neighbours: only the edges in the mask get a frame
            int m = t - TL_GLASS_CT;
            bool edge = ((m & 1) && y == 0) || ((m & 2) && y == T - 1) || ((m & 4) && x == 0) || ((m & 8) && x == T - 1);
            bool glint = (x - y == 7 && x >= 9 && x <= 12) || (x - y == 9 && x >= 12 && x <= 13);
            solid = edge || glint;
            v = edge ? 1.05f : 1.4f;
        }
        break;
    }
    return o;
}
}  // namespace

void paintBlockAtlas(std::vector<uint8_t>& px) {
    for (int t = 0; t < TL_COUNT; t++)
        for (int y = 0; y < T; y++)
            for (int x = 0; x < T; x++) {
                Texel o = paint(t, x, y);
                int tx = (t % 16) * T + x, ty = (t / 16) * T + y;
                uint8_t* p = &px[(ty * A + tx) * 4];
                p[0] = (uint8_t)std::min(255.0f, o.r * o.v * 128.0f);
                p[1] = (uint8_t)std::min(255.0f, o.g * o.v * 128.0f);
                p[2] = (uint8_t)std::min(255.0f, o.b * o.v * 128.0f);
                p[3] = o.solid ? 255 : 0;
            }
}

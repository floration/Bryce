// Terrain generation: lowland (mostly Y +15..+80), uplands and mountain ranges over 3000 blocks of rock, cut by
// one meandering river that steps down towards the ocean (Y 0) where the land falls below sea level. The player
// starts on its bank with water, wood, fibre, loose stone, flint and a clay bank all within a short walk.
//
// Layers, broad to fine: height; climate (temperature falls with height, moisture) picks a biome, which sets the
// soil, ground cover and trees; bedrock comes in provinces (granite, plain stone, sedimentary strata of
// sandstone, limestone and slate that dip across the land, and rare basalt) and shows on every cliff; ores sit
// in their host rock by depth (coal seams in the strata, tin in granite, copper and iron more widely); caves
// wind through the top CAVE_DEPTH blocks. The start is always temperate.
// Chunks are generated a column at a time (heights, surface blocks, cover, trees) and their 32-tall sections
// are filled only when something reads them.
#include "lang.h"
#include "biome_detail.h"
#include "mob_data.h"
#include <mutex>
#include "voxel.h"
#include <cstring>
#include <climits>
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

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
static uint32_t ghash3(int x, int y, int z, uint32_t s) { return ghash(x, (int)((uint32_t)y * 0x632BE5ABu ^ (uint32_t)z * 0x1B873593u), s); }  // (unsigned: no overflow UB)
static float rnd3(int x, int y, int z, uint32_t s) { return (ghash3(x, y, z, s) & 0xFFFFFF) / 16777216.0f; }
// The kind of lava at a depth: a new kind every 900 blocks down from Y 0, each hotter and slower than the one
// above (B_LAVA above Y -900, then B_LAVA2, B_LAVA3, and B_LAVA4 from Y -2700 to the floor); the changes are ragged.
static float vnoise3(float x, float y, float z, uint32_t s);
static BlockId lavaAt(uint32_t seed, int x, int y, int z) {
    if (y > -660) return B_LAVA;
    float d = -y + (vnoise3(x / 900.0f, 0.5f, z / 900.0f, seed + 953) - 0.5f) * 420  // (the changes tilt and sag across the land)
              + (vnoise3(x / 23.0f, y / 11.0f, z / 23.0f, seed + 951) - 0.5f) * 30 + (rnd3(x, y, z, seed + 952) - 0.5f) * 8;
    return d < 900 ? B_LAVA : d < 1800 ? B_LAVA2 : d < 2700 ? B_LAVA3 : B_LAVA4;
}
static float vnoise3(float x, float y, float z, uint32_t s) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y), iz = (int)std::floor(z);
    float fx = x - ix, fy = y - iy, fz = z - iz;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy); fz = fz * fz * (3 - 2 * fz);
    float c[2][2][2];
    for (int k = 0; k < 2; k++)
        for (int j = 0; j < 2; j++)
            for (int i = 0; i < 2; i++) c[k][j][i] = rnd3(ix + i, iy + j, iz + k, s);
    float a = lerpf(lerpf(c[0][0][0], c[0][0][1], fx), lerpf(c[0][1][0], c[0][1][1], fx), fy);
    float b = lerpf(lerpf(c[1][0][0], c[1][0][1], fx), lerpf(c[1][1][0], c[1][1][1], fx), fy);
    return lerpf(a, b, fz);
}

// ---------------- tectonic plates ----------------
// The world is cut into large drifting plates (a warped Voronoi pattern, one plate per cell of plate_scale),
// each continental or oceanic and moving its own way. What happens along an edge depends on how the two plates
// move against each other there:
//   collide, both continental: the great ranges, along the seam on both sides;
//   collide, ocean under continent: a deep trench offshore and a coastal range a little inland;
//   collide, both oceanic: an island arc;
//   pull apart: a rift valley on land (long lakes), a ridge on the sea floor;
//   slide past: a fault line, a straight ravine.
// Far from any edge is the calm interior, where most land lies: plains and gentle hills.
// The continent noise (raw block coordinates): broad swells, warped out of round, with ragged finer octaves.
// Where it stands above a plate's threshold the plate carries continental crust (land and shelf).
static float contNoise(const Gen& g, float x, float z, int oct = 5, float big = 1) {
    const GenKnobs& k = g.k;
    float ws = k.cont_scale * k.world_scale * 0.625f;
    float wx = x + (fbm(x / ws, z / ws, g.seed + 52, 2) - 0.5f) * k.cont_warp * k.world_scale;
    float wz = z + (fbm(x / ws + 6.1f, z / ws, g.seed + 53, 2) - 0.5f) * k.cont_warp * k.world_scale;
    float cs = k.cont_scale * k.world_scale * big;
    return fbm(wx / cs, wz / cs, g.seed + 51 + (big != 1 ? 7 : 0), oct);
}
Gen::Tect Gen::tect(float x, float z) const {
    struct Slot { float x = 1e30f, z = 1e30f; uint32_t key = 0; Tect t; };
    static thread_local Slot cache[64];
    uint32_t hx, hz;
    std::memcpy(&hx, &x, 4); std::memcpy(&hz, &z, 4);
    Slot& slot = cache[((hx * 0x9E3779B1u) ^ (hz * 0x85EBCA77u)) >> 26];
    if (slot.x == x && slot.z == z && slot.key == key()) return slot.t;
    const float ox = x, oz = z;
    x /= k.world_scale; z /= k.world_scale;  // (the whole plate pattern shrinks with the world scale)
    Tect t{};
    float P = k.plate_scale;
    // wander the edges: a broad bend and a finer wobble
    float ws = P * 0.6f;
    float wx = x + (fbm(x / ws, z / ws, seed + 501, 2) - 0.5f) * k.plate_warp + (fbm(x / 900.0f, z / 900.0f, seed + 503, 2) - 0.5f) * 500;
    float wz = z + (fbm(x / ws + 4.7f, z / ws, seed + 502, 2) - 0.5f) * k.plate_warp + (fbm(x / 900.0f + 2.9f, z / 900.0f, seed + 504, 2) - 0.5f) * 500;
    int ci = (int)std::floor(wx / P), cj = (int)std::floor(wz / P);
    float d1 = 1e30f, d2 = 1e30f, d3 = 1e30f, p1x = 0, p1z = 0, p2x = 0, p2z = 0;
    int c1i = 0, c1j = 0, c2i = 0, c2j = 0, c3i = 0, c3j = 0;
    // plates come in random sizes: each seed point has a weight, and a heavier plate reaches further before
    // meeting its neighbours (a weighted Voronoi; distance less the weight), so a few are huge and some small
    // (a few great plates reach several cells: search far enough to find them)
    const int SR = 2 + (int)std::ceil(k.plate_great * 1.0f);
    for (int j = cj - SR; j <= cj + SR; j++)
        for (int i = ci - SR; i <= ci + SR; i++) {
            bool great = rnd(i, j, seed + 517) < k.plate_great_share;
            if (!great && (std::abs(i - ci) > 2 || std::abs(j - cj) > 2)) continue;  // (only great plates reach that far)
            float px = (i + 0.1f + 0.8f * rnd(i, j, seed + 511)) * P, pz = (j + 0.1f + 0.8f * rnd(i, j, seed + 512)) * P;
            float wgt = rnd(i, j, seed + 516);
            wgt = wgt * wgt * k.plate_size_var * P;
            if (great) wgt = std::max(wgt, (0.4f + 0.6f * rnd(i, j, seed + 518)) * k.plate_great * P);
            float dd = std::sqrt((wx - px) * (wx - px) + (wz - pz) * (wz - pz)) - wgt;
            if (dd < d1) { d3 = d2; c3i = c2i; c3j = c2j; d2 = d1; p2x = p1x; p2z = p1z; c2i = c1i; c2j = c1j; d1 = dd; p1x = px; p1z = pz; c1i = i; c1j = j; }
            else if (dd < d2) { d3 = d2; c3i = c2i; c3j = c2j; d2 = dd; p2x = px; p2z = pz; c2i = i; c2j = j; }
            else if (dd < d3) { d3 = dd; c3i = i; c3j = j; }
        }
    float ex = p2x - p1x, ez = p2z - p1z, el = std::sqrt(ex * ex + ez * ez);
    t.edge = (d2 - d1) * 0.5f;  // distance to the edge with the nearest neighbour plate (about)
    ex /= el; ez /= el;
    // crust: a plate that carries continents has them where the continent noise stands above its threshold;
    // the rest of it is ocean floor (so many coasts lie inside a plate: calm, with a wide shelf)
    // (the crust's edge is bent hard at several scales, so continents get ragged outlines: gulfs, peninsulas, capes)
    const float L = k.world_scale;
    float qx = ox + ((fbm(ox / (7000 * L), oz / (7000 * L), seed + 741, 3) - 0.5f) * 6000 +
                     (fbm(ox / (1800 * L), oz / (1800 * L), seed + 743, 2) - 0.5f) * 1400) * L * k.coast_jag;
    float qz = oz + ((fbm(ox / (7000 * L) + 4.4f, oz / (7000 * L), seed + 742, 3) - 0.5f) * 6000 +
                     (fbm(ox / (1800 * L) + 2.2f, oz / (1800 * L), seed + 744, 2) - 0.5f) * 1400) * L * k.coast_jag;
    const float cn = contNoise(*this, qx, qz, 4, k.crust_scale);  // (broad: crust comes in big pieces)
    auto crust = [&](int i, int j) {
        // continents cluster: neighbouring plates tend to share (a broad noise over the plate grid), so land comes
        // as big continents and island chains in one world ocean rather than land rings around lakes of sea
        float cl = fbm((i + 0.5f) / k.cont_cluster, (j + 0.5f) / k.cont_cluster, seed + 520, 2);
        if (rnd(i, j, seed + 513) >= k.plate_land + (cl - 0.5f) * 3.0f * k.cont_cluster_amt) return 0.0f;  // an all-ocean plate
        float thr = k.cont_bias - 0.115f + (rnd(i, j, seed + 519) - 0.5f) * 0.14f;
        return smoothstepf(thr - 0.035f, thr + 0.015f, cn);
    };
    float crA = crust(c1i, c1j), crB = crust(c2i, c2j);
    t.crust = crA;
    auto plate = [&](int i, int j, bool& cont, float& vx, float& vz) {
        cont = (i == c1i && j == c1j ? crA : crB) > 0.5f;
        float a = rnd(i, j, seed + 514) * 6.2831853f, sp = 0.4f + 0.6f * rnd(i, j, seed + 515);
        vx = std::cos(a) * sp; vz = std::sin(a) * sp;
    };
    bool cA, cB;
    float vax, vaz, vbx, vbz;
    plate(c1i, c1j, cA, vax, vaz);
    plate(c2i, c2j, cB, vbx, vbz);
    t.continental = cA;
    float rvx = vax - vbx, rvz = vaz - vbz;
    float conv = rvx * ex + rvz * ez;          // > 0 closing, < 0 parting
    float shear = std::fabs(rvx * ez - rvz * ex);
    t.conv = conv;
    // continental level: this plate's, blending into the neighbour's across the edge
    float sa = crA * 2 - 1, sb = crB * 2 - 1;
    // (blended over the three nearest plates by how near each is, so it stays smooth where three plates meet)
    {
        float w2 = smoothstepf(5000, 0, d2 - d1), w3 = smoothstepf(5000, 0, d3 - d1);
        float sc = crust(c3i, c3j) * 2 - 1;
        t.level = (sa + sb * w2 + sc * w3) / (1 + w2 + w3);
    }
    float d = t.edge;
    // along the edge some stretches are more active than others
    float along = 0.8f + 0.6f * vnoise(x / 3000.0f, z / 3000.0f, seed + 521);
    // near a meeting of three plates the edge changes character: fade the effects out there instead of
    // switching on a straight line
    along *= smoothstepf(0, 1800, (d3 - d2) * 0.5f);
    float push = smoothstepf(0.0f, 0.4f, conv) * along;
    float pull = smoothstepf(0.15f, 0.9f, -conv) * along;
    float slide = smoothstepf(0.5f, 1.2f, shear) * (1 - smoothstepf(0.2f, 0.6f, std::fabs(conv)));
    if (push > 0) {
        // what meets what, blended by how continental each side is here (a hard switch at crust 0.5 flipped a
        // coastal range into a trench in one block: a wall)
        float wA = smoothstepf(0.25f, 0.75f, crA), wB = smoothstepf(0.25f, 0.75f, crB);
        float cc = wA * wB, co = wA * (1 - wB), oc = (1 - wA) * wB, oo = (1 - wA) * (1 - wB);
        // continents collide: the great ranges, on both sides of the seam
        float coll = 1 - smoothstepf(0, k.range_width, d);
        // the giant peaks: only along the heart of a collision between continents, on continental crust, and
        // only inside rare 'mountainness' districts (so a few great ranges in the world, not every seam)
        float mtn = fbm(x / 26000.0f, z / 26000.0f, seed + 571, 2);
        float lo = 0.66f - 0.06f * k.great_ranges;
        t.great = push * cc * (1 - smoothstepf(0, k.range_width * 0.75f, d)) * std::min(crA, crB) * smoothstepf(lo, lo + 0.08f, mtn) *
                  (k.great_ranges > 0 ? 1.0f : 0.0f);
        // a continent over a subducting ocean: the coastal range inland; the ocean side: the trench offshore
        float q = (d - k.coast_range) / (k.coast_range * 0.75f);
        float coastal = std::exp(-q * q);
        float trench = smoothstepf(0, 1100, d) * (1 - smoothstepf(1300, 3200, d));
        // two ocean plates: an island arc on the side that rides over (the lower cell id), a trench on the other
        bool over = c1i * 7919 + c1j < c2i * 7919 + c2j;
        float qa = (d - 700) / 450;
        float arc = over ? 0.55f * std::exp(-qa * qa) : 0.0f;
        float arcTrench = over ? 0.0f : smoothstepf(0, 900, d) * (1 - smoothstepf(1100, 2600, d));
        t.uplift = push * (cc * coll + co * coastal + oo * arc);
        t.volcanic = push * (co * coastal + oo * arc);
        t.trench = push * (oc * trench + oo * arcTrench);
    }
    // old ranges: worn-down chains along ancient seams inside the continents, far from any active edge
    // (so a continent with no plate edge still has a spine of hills and mountains)
    if (k.old_ranges > 0 && crA > 0) {
        // (one octave, broad warp: long sweeping chains, not worms)
        float S = 22000.0f;
        float ox2 = x + (fbm(x / 15000.0f, z / 15000.0f, seed + 561, 2) - 0.5f) * 8000;
        float oz2 = z + (fbm(x / 15000.0f + 3.1f, z / 15000.0f, seed + 562, 2) - 0.5f) * 8000;
        float line = 1 - std::fabs(2 * vnoise(ox2 / S, oz2 / S, seed + 563) - 1);
        float dist = smoothstepf(0.35f, 0.6f, fbm(x / 30000.0f, z / 30000.0f, seed + 564, 2));  // (some districts)
        float w = 0.9f - 0.04f * k.old_ranges;
        // a soft cross-profile: wide foothill shoulders rising to a crest line, not a plateau with a hard rim
        float prof = 0.3f * smoothstepf(w - 0.12f, w + 0.02f, line) + 0.7f * smoothstepf(w, 1.0f, line);
        // broken into separate massifs with low gaps between, and of uneven height
        float seg = 0.25f + 0.75f * smoothstepf(0.3f, 0.65f, vnoise(x / 7000.0f, z / 7000.0f, seed + 566));
        float old = prof * seg * dist * crA * (0.5f + 0.4f * vnoise(x / 4000.0f, z / 4000.0f, seed + 565));
        t.uplift = std::max(t.uplift, old * std::min(1.0f, k.old_ranges));
    }
    if (pull > 0) t.rift = pull * (1 - smoothstepf(0, k.rift_width, d));
    if (slide > 0) t.fault = slide * along * (1 - smoothstepf(0, 140, d));  // (a broad trough with sloping sides, not a sheer slot)
    t.interior = smoothstepf(k.interior_lo, k.interior_hi, d);
    t.edge *= k.world_scale;  // (reported in blocks)
    slot.x = ox; slot.z = oz; slot.key = key(); slot.t = t;
    return t;
}

// Archipelago districts: patches of open ocean (on ocean floor, away from the continents) where hotspots raise
// island chains, atolls and volcanoes out of the sea. 0 none .. 1 the heart of a district.
static float archAt(const Gen& g, float x, float z, const Gen::Tect& t) {
    if (g.k.archipelago <= 0) return 0;
    float deep = smoothstepf(-0.2f, -0.8f, t.level);  // (open ocean only)
    if (deep <= 0) return 0;
    float L = g.k.world_scale;
    float wx = x + (fbm(x / (9000.0f * L), z / (9000.0f * L), g.seed + 701, 2) - 0.5f) * 9000.0f * L;
    float d = fbm(wx / (22000.0f * L), z / (14000.0f * L), g.seed + 702, 3);  // (stretched: chains, not round blobs)
    return smoothstepf(0.7f - 0.05f * g.k.archipelago, 0.78f - 0.05f * g.k.archipelago, d) * deep;
}
float Gen::landBase(float x, float z) const {
    // Continentalness: broad swells a few kilometres across; where they sink below 0 the sea comes in.
    // Tuned for a bit over half land (lowered from 65-70%: more sea, lower lowlands).
    // Continents tens of kilometres across, with ragged coasts (the finer octaves) and warped so they
    // aren't round; the sea between them is broad ocean, with inland seas and offshore islands here and there.
    Tect t = tect(x, z);
    float cnz = contNoise(*this, x, z);
    if (t.level < -0.3f) cnz = lerpf(cnz, contNoise(*this, x, z, 2), smoothstepf(-0.3f, -0.8f, t.level));  // (the deep floor is broad and calm)
    float b = -32 + (cnz - k.cont_bias) * k.cont_amp;
    b += t.level * k.plate_lift - t.trench * k.trench_depth;  // continents ride high, oceans sit low, trenches deeper
    if (float ar = archAt(*this, x, z, t); ar > 0) {
        // islands: seamount blobs a few hundred blocks to a few km across, the biggest breaking the surface
        float L = k.world_scale;
        float bl = fbm(x / (1500.0f * L), z / (1500.0f * L), seed + 703, 4);
        float isl = smoothstepf(0.6f, 0.8f, bl);
        b = lerpf(b, std::max(b, -130.0f + isl * 210.0f), ar);  // (between the islands the sea stays deep)
    }
    const float L = k.world_scale;
    // the continental margin: coast features and shelves belong here, not out on an ocean plate's deep floor
    // (a swell in the floor there was read as a coast and turned into a maze of shoals)
    const float margin = smoothstepf(-0.9f, -0.55f, t.level);
    // ragged coasts: near sea level the shore is pushed in and out at a few scales (bays, headlands, peninsulas,
    // inlets and offshore islets), so coastlines are not smooth curves
    if (k.coast_jag > 0) {
        float nearShore = b > 0 ? smoothstepf(260, 20, b) : smoothstepf(-150, -40, b);  // (not out on the deep floor: it broke into shoals)
        if (nearShore > 0) {
            float jx = x + (fbm(x / (2500 * L), z / (2500 * L), seed + 711, 2) - 0.5f) * 1500 * L;
            float jz = z + (fbm(x / (2500 * L) + 3.3f, z / (2500 * L), seed + 714, 2) - 0.5f) * 1500 * L;
            float rg = 1 - std::fabs(fbm(jx / (900 * L), jz / (900 * L), seed + 716, 3) - 0.5f) * 2;  // (ridged: sharp capes and coves)
            // how ragged varies by stretch of coast: some smooth sandy bights, some shattered rocky shores
            float wild = 0.4f + 1.2f * fbm(x / (12000 * L), z / (12000 * L), seed + 717, 2);
            float j = ((fbm(jx / (4000 * L), jz / (4000 * L), seed + 718, 2) - 0.5f) * 420 +
                       (fbm(jx / (1800 * L), jz / (1800 * L), seed + 712, 3) - 0.5f) * 220 +
                       (rg - 0.6f) * 140 + (fbm(x / (300 * L), z / (300 * L), seed + 713, 2) - 0.5f) * 80) * wild;
            b += j * nearShore * k.coast_jag;
        }
    }
    // features off the coast, on the shelf and shallow sea:
    //  - islands and islets scattered offshore
    //  - peninsulas: long fingers of land running out to sea along noise lines, in random directions
    //  - along a plate edge near the coast: capes and island chains that follow the edge
    if (b > -260 && b < 40 && k.coast_features > 0) {
        float cf = k.coast_features;
        float off = smoothstepf(-190, -110, b) * smoothstepf(40, 0, b) * margin;  // (the sea near land)
        if (off > 0) {
            float isl = smoothstepf(0.64f, 0.76f, fbm(x / (700 * L), z / (700 * L), seed + 721, 3));
            isl *= smoothstepf(0.35f, 0.6f, fbm(x / (5000 * L), z / (5000 * L), seed + 722, 2));  // (in clusters)
            float px = x + (fbm(x / (3000 * L), z / (3000 * L), seed + 723, 2) - 0.5f) * 2500 * L;
            float pz = z + (fbm(x / (3000 * L) + 5.1f, z / (3000 * L), seed + 724, 2) - 0.5f) * 2500 * L;
            float line = 1 - std::fabs(fbm(px / (7000 * L), pz / (7000 * L), seed + 725, 2) - 0.5f) * 2;
            float wid = 0.955f + 0.02f * vnoise(x / (1500 * L), z / (1500 * L), seed + 726);
            float pen = smoothstepf(wid, wid + 0.02f, line) * smoothstepf(0.45f, 0.65f, fbm(x / (9000 * L), z / (9000 * L), seed + 727, 2));
            float arc = smoothstepf(700 * L, 150 * L, t.edge) * smoothstepf(0.5f, 0.62f, fbm(x / (900 * L), z / (900 * L), seed + 728, 2)) *
                        smoothstepf(0.4f, 0.6f, fbm(x / (8000 * L), z / (8000 * L), seed + 729, 2));
            float up = std::max({isl, pen, arc}) * off * cf;
            if (up > 0) b = std::max(b, lerpf(b, 12.0f + 25.0f * vnoise(x / (200 * L), z / (200 * L), seed + 730), std::min(1.0f, up)));
        }
    }
    // shelves: a calm coast (a continent's edge inside its plate) has a wide shallow shelf before the deep sea;
    // an active one (with a trench offshore) drops steeply
    if (b < 0 && k.shelf > 0) {
        float calm = (1 - smoothstepf(0.0f, 0.3f, t.trench)) * k.shelf * margin;
        float sh = b > -110 ? b * 0.27f : std::max(b, -29.7f + (b + 110) * 2.2f);
        b = lerpf(b, sh, calm);
        if (b > -1 && b < 0) b = -1;
    }
    if (b < -60 && k.seamounts > 0) {
        // seamounts: lone underwater mountains on the deep floor, a few nearly reaching the surface
        // grouped into provinces and chains (a hotspot track), with wide open abyss between them
        float C = 3200 * L;
        int ci = (int)std::floor(x / C), cj = (int)std::floor(z / C);
        for (int dj = -1; dj <= 1; dj++)
            for (int di = -1; di <= 1; di++) {
                int i = ci + di, j = cj + dj;
                float px = (i + 0.5f) * C, pz = (j + 0.5f) * C;
                float wx = px + (fbm(px / (30000 * L), pz / (30000 * L), seed + 756, 2) - 0.5f) * 30000 * L;
                float chain = 1 - std::fabs(fbm(wx / (60000 * L), pz / (60000 * L), seed + 757, 2) - 0.5f) * 2;
                float prov = std::max(smoothstepf(0.93f, 0.975f, chain), smoothstepf(0.6f, 0.72f, vnoise(px / (25000 * L), pz / (25000 * L), seed + 758)));
                if (rnd(i, j, seed + 751) > 0.75f * k.seamounts * prov) continue;
                float sx = (i + rnd(i, j, seed + 752)) * C, sz = (j + rnd(i, j, seed + 753)) * C;
                float r = (450 + 850 * rnd(i, j, seed + 754)) * L * 2, hgt = 70 + 170 * rnd(i, j, seed + 755);
                float d = std::sqrt((x - sx) * (x - sx) + (z - sz) * (z - sz)) / r;
                // (a third are guyots: their tops planed flat by the waves long ago, then sunk)
                float cap = rnd(i, j, seed + 759) < 0.35f ? -35.0f - 30 * rnd(i, j, seed + 760) : -8.0f;
                if (d < 1) b = std::max(b, std::min(cap, b + hgt * (1 - d * d) * (1 - d * d)));
            }
    }
    if (b < -40 && t.rift > 0) b += t.rift * 70;  // (where ocean plates part: a mid-ocean ridge stands up from the floor)
    if (b > -22 && b < -2 && k.sandbars > 0) {
        // sandbars and barrier islands: long thin shoals running along calm coasts, some just breaking the surface
        float calm = 1 - smoothstepf(0.0f, 0.3f, t.trench);
        float sx = x + (fbm(x / (1200 * L), z / (1200 * L), seed + 761, 2) - 0.5f) * 900 * L;
        float line = 1 - std::fabs(fbm(sx / (2200 * L), z / (2200 * L), seed + 762, 2) - 0.5f) * 2;
        float bar = smoothstepf(0.965f, 0.99f, line) * smoothstepf(0.45f, 0.6f, fbm(x / (6000 * L), z / (6000 * L), seed + 763, 2));
        b = lerpf(b, 1.5f + 2.5f * vnoise(x / (90 * L), z / (90 * L), seed + 764), bar * calm * k.sandbars);
    }
    // seaways: narrow winding straits through low land, so the seas join up (straits, sounds, inland channels)
    if (k.seaways > 0 && b < 70 && b > -45) {
        float ss = 5000.0f * k.world_scale;
        float sx = x + (fbm(x / (ss * 0.5f), z / (ss * 0.5f), seed + 56, 2) - 0.5f) * ss * 0.4f;
        float f = std::fabs(fbm(sx / ss, z / ss, seed + 55, 3) - 0.5f);
        float w = 0.025f + 0.025f * vnoise(x / (ss * 0.6f), z / (ss * 0.6f), seed + 57);
        b -= smoothstepf(w, w * 0.3f, f) * smoothstepf(70, 15, b) * smoothstepf(-45, -15, b) * 80 * k.seaways;  // (only low coastal land: it joins seas, not inland ponds)
    }
    // broad tilt of the interiors: raised plateaus in some, low basins in others (well inland only)
    b += (fbm(x / (14000 * L), z / (14000 * L), seed + 715, 2) - 0.5f) * 2 * k.interior_tilt * smoothstepf(10, 70, b);
    if (b > k.lowland_cap) b = k.lowland_cap + (b - k.lowland_cap) * 0.25f;  // interiors are broad plains; relief comes from hills and ranges
    return b;
}

// Uplift: mountain range strength (0..1), from the plates (see tect).
static float upliftAt(const Gen& g, float x, float z) { return g.tect(x, z).uplift; }

// Rivers: a drainage network. The land is sampled on a grid of jittered points (one per 160-block cell); each
// point drains to its lowest neighbour, and a river runs along those links wherever enough land drains through
// (the number of cells upstream). So creeks rise in the hills, join into streams and rivers that widen
// downstream, and run on to the sea; rivers never cross. The water level steps down toward the mouth.
static float coneAt(const Gen& g, float x, float z, bool* crater = nullptr);
static float ageAt(const Gen& g, float x, float z);
namespace {
constexpr float RC = 160.0f;  // drainage cell size, blocks
struct DrainCell {
    int i = INT32_MIN, j = 0; uint32_t key = 0;
    float px, pz, elev, lb;
    int8_t di, dj;      // downstream neighbour (0,0: none: a sink, or the sea)
    bool sea;
    bool linked = false;  // (di, dj worked out)
    bool jump = false;    // (drains over a hollow's rim to a cell further off)
    float age;          // geological age here (old ground: deeper, bendier rivers, more creeks)
    float acc = -1;     // cells draining through here (counting itself)
    float level = -1e9f;  // water level here
};
struct DrainCache {
    // (a map, not a small hash table: working out how much drains through a cell walks far upstream, and a
    // table that evicted cells on the way made it redo the same work over and over)
    std::unordered_map<uint64_t, DrainCell> m;
    uint32_t key = 0;
};
}
static DrainCache& drainCache() { static thread_local DrainCache cache; return cache; }
// Clears the cache for a new world, or when it has grown large. Only at the start of a query: the drainage
// functions hold references to cells while they look up others, and clearing in the middle of a walk left them
// pointing at freed memory (a crash while the far terrain was built, whose coarse cells walk far).
static void drainTrim(const Gen& g) {
    DrainCache& cache = drainCache();
    if (cache.key != g.key() || cache.m.size() > 400000) { cache.m.clear(); cache.key = g.key(); }
}
static DrainCell& drainCell(const Gen& g, int i, int j) {
    DrainCache& cache = drainCache();
    if (cache.key != g.key()) { cache.m.clear(); cache.key = g.key(); }  // (a new world: nothing from the old one is held)
    uint64_t id = ((uint64_t)(uint32_t)i << 32) | (uint32_t)j;
    auto [it, fresh] = cache.m.try_emplace(id);
    DrainCell& c = it->second;
    if (!fresh) return c;
    c = DrainCell{};
    c.i = i; c.j = j; c.key = g.key();
    c.px = (i + 0.2f + 0.6f * rnd(i, j, g.seed + 341)) * RC;
    c.pz = (j + 0.2f + 0.6f * rnd(i, j, g.seed + 342)) * RC;
    c.lb = g.landBase(c.px, c.pz);
    c.sea = c.lb < SEA;
    // what the water feels: the base land, the ranges standing on it, and a broad gentle tilt so flats still drain
    c.elev = c.lb + g.tect(c.px, c.pz).uplift * g.k.mount_height * 0.6f + coneAt(g, c.px, c.pz) +
             (fbm(c.px / 3000.0f, c.pz / 3000.0f, g.seed + 343, 2) - 0.5f) * 40;
    c.age = ageAt(g, c.px, c.pz);
    c.di = c.dj = 0;
    return c;
}
// The downstream neighbour (cells link to the lowest of their 8 neighbours, if lower).
static DrainCell& drainDown(const Gen& g, int i, int j) {
    DrainCell& c = drainCell(g, i, j);
    if (c.linked || c.sea) return c;  // (links already worked out; the sea doesn't drain)
    float best = c.elev;
    int bi = 0, bj = 0;
    for (int dj = -1; dj <= 1; dj++)
        for (int di = -1; di <= 1; di++) {
            if (!di && !dj) continue;
            float e = drainCell(g, i + di, j + dj).elev;
            if (di && dj) e += (c.elev - e) * 0.29f;  // (diagonals are further: compare by slope)
            if (e < best) { best = e; bi = di; bj = dj; }
        }
    if (!bi && !bj) {
        // a hollow: the water fills it until it spills over the lowest point of its rim. Flood outward from
        // here in order of height until reaching a cell that drains away outside the flooded ground; the river
        // runs on from here to that pour point (across the lake that fills the hollow).
        constexpr int R = 9, W = 2 * R + 1;
        bool seen[W * W] = {};
        struct Q { float e; int8_t a, b; };
        Q heap[W * W];
        int hn = 0;
        auto push = [&](float e, int a, int b) {
            if (a < -R || a > R || b < -R || b > R || seen[(b + R) * W + a + R]) return;
            seen[(b + R) * W + a + R] = true;
            int k = hn++;
            heap[k] = {e, (int8_t)a, (int8_t)b};
            while (k > 0 && heap[(k - 1) / 2].e > heap[k].e) { std::swap(heap[k], heap[(k - 1) / 2]); k = (k - 1) / 2; }
        };
        auto pop = [&]() {
            Q top = heap[0];
            heap[0] = heap[--hn];
            for (int k = 0;;) {
                int l = 2 * k + 1, r = l + 1, m = k;
                if (l < hn && heap[l].e < heap[m].e) m = l;
                if (r < hn && heap[r].e < heap[m].e) m = r;
                if (m == k) break;
                std::swap(heap[k], heap[m]); k = m;
            }
            return top;
        };
        push(c.elev, 0, 0);
        while (hn > 0) {
            Q q = pop();
            float qe = drainCell(g, i + q.a, j + q.b).elev;
            if (q.a || q.b) {
                if (drainCell(g, i + q.a, j + q.b).sea) { bi = q.a; bj = q.b; break; }
                // its own way down, strictly lower: out of the flooded ground?
                float nb = qe; int ei0 = 0, ej0 = 0;
                for (int ej = -1; ej <= 1; ej++)
                    for (int ei = -1; ei <= 1; ei++) {
                        if (!ei && !ej) continue;
                        float e = drainCell(g, i + q.a + ei, j + q.b + ej).elev;
                        if (ei && ej) e += (qe - e) * 0.29f;
                        if (e < nb) { nb = e; ei0 = ei; ej0 = ej; }
                    }
                int ta = q.a + ei0, tb = q.b + ej0;
                bool inside = ta >= -R && ta <= R && tb >= -R && tb <= R && seen[(tb + R) * W + ta + R];
                if ((ei0 || ej0) && !inside) {
                    // follow it down (strictly) to where it ends: the sea, or a hollow lower than this one. (A
                    // hollow no lower could spill back here: a loop.)
                    int a = i + ta, b = j + tb;
                    bool ok = false;
                    for (int st = 0; st < 400; st++) {
                        DrainCell& u = drainCell(g, a, b);
                        if (u.sea) { ok = true; break; }
                        float ue = u.elev, ub = ue; int ua = 0, uc = 0;
                        for (int ej = -1; ej <= 1; ej++)
                            for (int ei = -1; ei <= 1; ei++) {
                                if (!ei && !ej) continue;
                                float e = drainCell(g, a + ei, b + ej).elev;
                                if (ei && ej) e += (ue - e) * 0.29f;
                                if (e < ub) { ub = e; ua = ei; uc = ej; }
                            }
                        if (!ua && !uc) { ok = ue < c.elev - 0.01f || (ue < c.elev + 0.01f && (a < i || (a == i && b < j))); break; }
                        a += ua; b += uc;
                    }
                    if (ok) { bi = q.a; bj = q.b; break; }
                }
            }
            for (int ej = -1; ej <= 1; ej++)
                for (int ei = -1; ei <= 1; ei++)
                    if (ei || ej) push(std::max(qe, drainCell(g, i + q.a + ei, j + q.b + ej).elev), q.a + ei, q.b + ej);
        }
    }
    DrainCell& again = drainCell(g, i, j);  // (the cache slot may have been reused)
    again.di = (int8_t)bi; again.dj = (int8_t)bj; again.linked = true;
    again.jump = std::abs(bi) > 1 || std::abs(bj) > 1;
    return again;
}
static float drainAcc(const Gen& g, int i, int j, int depth = 0) {
    {
        DrainCell& c = drainCell(g, i, j);
        if (c.acc >= 0) return c.acc;
    }
    DrainCell& c0 = drainDown(g, i, j);
    float acc = 1;
    if (depth < 90 && !c0.sea)
        for (int dj = -1; dj <= 1; dj++)
            for (int di = -1; di <= 1; di++) {
                if (!di && !dj) continue;
                DrainCell& n = drainDown(g, i + di, j + dj);
                if (!n.sea && n.i + n.di == i && n.j + n.dj == j) acc += drainAcc(g, i + di, j + dj, depth + 1);
            }
    // hollows further off that spill to here
    if (depth < 90 && !c0.sea)
        for (int dj = -9; dj <= 9; dj++)
            for (int di = -9; di <= 9; di++) {
                if (std::abs(di) <= 1 && std::abs(dj) <= 1) continue;
                DrainCell& n = drainDown(g, i + di, j + dj);
                if (n.jump && n.i + n.di == i && n.j + n.dj == j) acc += drainAcc(g, i + di, j + dj, depth + 1);
            }
    DrainCell& c = drainCell(g, i, j);
    c.acc = acc;
    return acc;
}
// Water level at a cell: a few blocks under its land, but never below the level downstream (so it only falls
// toward the mouth; where the land dips on the way the river ponds a little).
static float drainLevel(const Gen& g, int i, int j) {
    int ci[260], cj[260], n = 0;
    float lv = (float)SEA;
    for (int ii = i, jj = j; n < 260; n++) {
        DrainCell& c = drainDown(g, ii, jj);
        if (c.level > -1e8f) { lv = c.level; break; }
        if (c.sea) { lv = (float)SEA; break; }
        ci[n] = ii; cj[n] = jj;
        if (!c.di && !c.dj) { lv = std::max((float)SEA, c.lb - 2 - 6 * c.age); n++; break; }  // a sink
        ii += c.di; jj += c.dj;
    }
    for (int q = n - 1; q >= 0; q--) {
        DrainCell& c = drainCell(g, ci[q], cj[q]);
        lv = std::max(lv, std::floor(std::max((float)SEA, c.lb - 2 - 6 * c.age)));  // (old ground: cut deeper)
        c.level = lv;
    }
    return drainCell(g, i, j).level > -1e8f ? drainCell(g, i, j).level : lv;
}
static thread_local int tlLodCell = 0;
void Gen::lodCell(int cell) { tlLodCell = cell; }
Gen::River Gen::river(float x, float z) const {
    River best{1e9f, 0, (float)SEA, x, z, 1, 0};
    // far terrain in cells of 128+ blocks: a river and its valley are under a cell wide, and walking the drainage
    // that far out costs most of the far-terrain build
    if (tlLodCell >= 128) return best;
    drainTrim(*this);
    // meanders: the query point is warped, so the links between cell points bend and wind
    // (older ground winds more: its streams have had longer to meander)
    float age = drainCell(*this, (int)std::floor(x / RC), (int)std::floor(z / RC)).age;
    float mw = lerpf(70.0f, 160.0f, age);
    float qx = x + (fbm(x / 230.0f, z / 230.0f, seed + 345, 2) - 0.5f) * mw + (fbm(x / 95.0f, z / 95.0f, seed + 358, 2) - 0.5f) * mw * 0.45f + (vnoise(x / 60.0f, z / 60.0f, seed + 347) - 0.5f) * (8 + 18 * age)
                 + (vnoise(x / 14.0f, z / 14.0f, seed + 349) - 0.5f) * 5 + (fbm(x / 38.0f, z / 38.0f, seed + 357, 2) - 0.5f) * 16;  // (ragged banks up close; creeks wiggle)
    float qz = z + (fbm(x / 230.0f + 3.7f, z / 230.0f, seed + 346, 2) - 0.5f) * mw + (fbm(x / 95.0f + 2.2f, z / 95.0f, seed + 359, 2) - 0.5f) * mw * 0.45f + (vnoise(x / 60.0f + 1.3f, z / 60.0f, seed + 348) - 0.5f) * (8 + 18 * age)
                 + (vnoise(x / 14.0f + 5.1f, z / 14.0f, seed + 350) - 0.5f) * 5 + (fbm(x / 38.0f + 2.9f, z / 38.0f, seed + 361, 2) - 0.5f) * 16;
    int ci = (int)std::floor(qx / RC), cj = (int)std::floor(qz / RC);
    // old ground: more creeks (they show with less land behind them) and narrower, deeper rivers; young ground:
    // fewer creeks, rivers wide and shallow
    const float minAcc = this->k.river_min_acc * lerpf(1.8f, 0.55f, age), wk = this->k.river_width / 4.5f * lerpf(1.3f, 0.9f, age);
    auto width = [&](float acc) { return std::min(13.0f, (0.55f + 0.33f * std::sqrt(acc))) * wk; };
    for (int j = cj - 2; j <= cj + 2; j++)
        for (int i = ci - 2; i <= ci + 2; i++) {
            DrainCell& c = drainDown(*this, i, j);
            if (c.sea || (!c.di && !c.dj)) continue;
            float ax = c.px, az = c.pz;
            int di = c.di, dj = c.dj;
            float acc = drainAcc(*this, i, j);
            if (acc < minAcc) continue;
            DrainCell& dn = drainCell(*this, i + di, j + dj);
            float bx = dn.px, bz = dn.pz;
            float vx = bx - ax, vz = bz - az, L2 = vx * vx + vz * vz;
            float t = clampf(((qx - ax) * vx + (qz - az) * vz) / L2, 0, 1);
            float ex = qx - (ax + vx * t), ez = qz - (az + vz * t);
            float d = std::sqrt(ex * ex + ez * ez);
            float accD = dn.sea ? acc : drainAcc(*this, i + di, j + dj);
            float hw = lerpf(width(acc), width(std::max(acc, accD)), t * t);
            // (a creek fades in at its source)
            hw *= smoothstepf(minAcc - 0.5f, minAcc + 2.5f, acc + t * (accD - acc));
            // (the width wanders: pools and narrows, not a ruled channel)
            // (but a creek never pinches out to nothing part way: it keeps a trickle's width)
            hw = std::max(hw * (0.72f + 0.56f * fbm(x / 45.0f, z / 45.0f, seed + 351, 2)), std::min(hw, 0.62f));
            if (hw < 0.5f) continue;
            if (d - hw >= best.d - best.hw) continue;
            float la = drainLevel(*this, i, j), lb2 = dn.sea ? (float)SEA : drainLevel(*this, i + di, j + dj);
            best.d = d; best.hw = hw;
            float L = std::sqrt(L2);
            // the normal, pointing from the line toward the point
            if (d > 1e-3f) { best.nx = ex / d; best.nz = ez / d; } else { best.nx = -vz / L; best.nz = vx / L; }
            best.cx = x - best.nx * d; best.cz = z - best.nz * d;
            best.level = std::floor(lerpf(la, std::min(la, lb2), t));
            best.fallH = 0; best.damH = 0; best.damX = 0;
            // waterfalls: where a link drops steeply the river keeps its level to a ledge of hard rock and falls
            // over it at once, into a plunge pool, rather than running down a long ramp
            if (la - lb2 >= 7 && hw >= 2.0f) {
                float tf = 0.35f + 0.3f * rnd(i, j, seed + 3601);
                best.fallD = (t - tf) * L;
                // (some are landslide dams instead: a heap of rubble across the valley with a lake behind it)
                if (hw >= 2.0f && rnd(i, j, seed + 3602) < 0.3f) { best.damH = la - lb2; best.damX = (la - lb2) * std::min(t, tf); }
                else best.fallH = la - lb2;
                best.level = std::floor(best.fallD < 0 ? la : std::min(la, lb2));
            }
            best.strength = 1 - smoothstepf(10, 80, coneAt(*this, x, z));
        }
    return best;
}

// Height above the lowland base from hills and mountain ridges (before the river valley is cut).
// Plains: broad districts (a few kilometres) of very low relief, where the hills fade out.
// Hill country: broad districts (several km) of rolling hills and uplands inside the continents, between the
// plains, so a continent isn't one flat sheet. 0 none .. 1 the heart of a district.
static float hillCountry(const Gen& g, float x, float z) {
    float L = g.k.world_scale;
    return smoothstepf(0.47f, 0.62f, fbm(x / (7000.0f * L) - 3.3f, z / (7000.0f * L) + 1.9f, g.seed + 155, 3));
}
static float plainsAt(const Gen& g, float x, float z) {
    // the plate interiors, with some variety: a few hill districts inside them, some plains nearer the edges
    float s = g.k.plains_scale * g.k.world_scale;
    float v = 0.15f + g.tect(x, z).interior * 0.3f + (fbm(x / s + 4.4f, z / s - 2.2f, g.seed + 151, 2) - 0.5f) * 1.2f;  // (mostly its own noise)
    v -= hillCountry(g, x, z) * 1.3f * g.k.hill_country;  // (hill country breaks the plains up)
    return smoothstepf(-0.1f, 0.25f, v);
}

// Erosion (0 young and sharp .. 1 old and worn): young ranges have knife ridges, deep gullies and crags; old
// ones are lower, rounded, with smooth shoulders and gentle hills. Weirdness (0 ordinary .. 1): rare districts
// of strange land, each one of three kinds by a second slow field: mesas, hoodoo spires, or karst towers.
static float erosionAt(const Gen& g, float x, float z) {
    float s = g.k.erosion_scale * g.k.world_scale;
    return clampf(0.5f + (fbm(x / s, z / s, g.seed + 541, 3) - 0.5f) * 2.5f * g.k.erosion_amount, 0, 1);
}
// Geological age of the ground: 0 recent .. 1 older. Old where crust has sat still a long time (the calm
// interiors of continental plates, the cratons), young near active plate edges, on volcanic ground and on ocean
// floor, with a slow noise of its own so ages come in broad provinces. What lies under each age (oil, fossils,
// tar pits, geysers, hot springs, bones) reads this; four bands: recent < 0.25 < aged < 0.5 < old < 0.75 < older.
static float volcAt(const Gen& g, float x, float z);
static float ageAt(const Gen& g, float x, float z) {
    float L = g.k.world_scale;
    Gen::Tect t = g.tect(x, z);
    // (mostly its own patchwork: a broad noise warped hard, plus a finer one, so provinces are irregular;
    // the plates only lean on it a little)
    float S = g.k.age_scale * L;
    float wx = x + (fbm(x / (S * 0.7f), z / (S * 0.7f), g.seed + 583, 2) - 0.5f) * S * 0.8f;
    float wz = z + (fbm(x / (S * 0.7f) + 4.1f, z / (S * 0.7f), g.seed + 584, 2) - 0.5f) * S * 0.8f;
    float a = 0.5f + (fbm(wx / S, wz / S, g.seed + 581, 3) - 0.5f) * 2.2f + (fbm(x / (S * 0.25f), z / (S * 0.25f), g.seed + 582, 2) - 0.5f) * 0.6f;
    a += 0.08f * t.crust - 0.08f * t.rift;
    a -= 0.3f * smoothstepf(0.5f, 0.85f, volcAt(g, x, z));  // fresh lava stays young
    return clampf(a, 0, 1);
}
static int weirdKind(const Gen& g, float x, float z) {  // 0 mesas, 1 hoodoos, 2 karst towers
    float v = vnoise(x / (5000.0f * g.k.world_scale), z / (5000.0f * g.k.world_scale), g.seed + 552);
    return v < 0.38f ? 0 : v < 0.66f ? 1 : 2;
}
static void climateAt(const Gen& g, float x, float z, float h, float& T, float& M);
// Mesa country in the wet tropics is tepui country (by the climate at sea level, so the land doesn't feed back).
static bool tepuiCountry(const Gen& g, float x, float z) {
    float T, M;
    climateAt(g, x, z, SEA, T, M);
    return T > 0.7f && M > 0.5f;
}
// Tepuis: lone sandstone table mountains with sheer walls 100+ high, rising out of the rainforest in their own
// sparse districts of the wet tropics. The height they add here (0 off them).
static float tepuiLand(const Gen& g, float x, float z, float* on = nullptr) {
    if (on) *on = 0;
    float td = smoothstepf(0.66f, 0.72f, vnoise(x / 4500.0f + 3.3f, z / 4500.0f - 8.1f, g.seed + 567));
    if (td <= 0) return 0;
    float m = fbm(x / 420.0f, z / 420.0f, g.seed + 568, 3);
    if (m < 0.56f) return 0;
    if (!tepuiCountry(g, x, z)) return 0;
    td *= smoothstepf(0.18f, 0.06f, upliftAt(g, x, z));  // (out on the old lowland shields, not in the ranges)
    if (td <= 0) return 0;
    td = std::min(1.0f, td * 3);  // (full height but for a thin margin of the district)
    if (on) *on = td * smoothstepf(0.56f, 0.6f, m);  // (the land round a tepui flattened into a forest plain)
    // (returns the summit's height over the land round it, level bar a little rock garden, times how far on it)
    float top = 110 + 60 * vnoise(x / 1800.0f, z / 1800.0f, g.seed + 562) + smoothstepf(0.64f, 0.7f, m) * 8 * vnoise(x / 25.0f, z / 25.0f, g.seed + 563);
    return td * smoothstepf(0.6f, 0.61f, m) * top;
}
static float weirdAt(const Gen& g, float x, float z) {
    float s = g.k.weird_scale * g.k.world_scale;
    float w = smoothstepf(g.k.weird_lo, g.k.weird_lo + 0.06f, fbm(x / s + 1.7f, z / s - 3.1f, g.seed + 551, 3));
    // hoodoo country is a rare find: only small patches inside its districts (about 0.1% of the land)
    if (w > 0 && weirdKind(g, x, z) == 1)
        w *= smoothstepf(g.k.hoodoo_lo, g.k.hoodoo_lo + 0.05f, fbm(x / 700.0f, z / 700.0f, g.seed + 578, 2));
    return w;
}
// The strange landforms, added on top of the relief (r) in a weird district.
static float weirdLand(const Gen& g, float x, float z, float base, float r, float w) {
    int kind = weirdKind(g, x, z);
    if (kind == 0) {
        // mesas and buttes: flat-topped tables with sheer sides, in two or three tiers, over a low plain
        float m = fbm(x / 380.0f, z / 380.0f, g.seed + 561, 3);
        float tier = 45 + 40 * vnoise(x / 1500.0f, z / 1500.0f, g.seed + 562);
        // (thresholds low enough that every stretch of mesa country has tables in sight, not just open plain)
        float top = smoothstepf(0.43f, 0.442f, m) * tier + smoothstepf(0.55f, 0.562f, m) * tier * 0.7f +
                    smoothstepf(0.66f, 0.67f, m) * tier * 0.5f;
        // (and the plain between them is broken by low eroded mounds and gullies, the painted-hill ground)
        float mounds = 14 * std::pow(1 - std::fabs(2 * fbm(x / 70.0f, z / 70.0f, g.seed + 579, 2) - 1), 3.0f) * smoothstepf(0.43f, 0.3f, m);
        return lerpf(r, r * 0.25f + top + mounds, w);
    }
    if (kind == 1) {
        // hoodoos: clusters of slender rock spires, scattered (each 22-block cell may hold one anywhere in it)
        int cx = (int)std::floor(x / 22.0f), cz = (int)std::floor(z / 22.0f);
        float add = 0;
        float clump = smoothstepf(0.45f, 0.75f, vnoise(x / 120.0f, z / 120.0f, g.seed + 577));  // in clusters, open ground between
        for (int j = cz - 1; j <= cz + 1; j++)
            for (int i = cx - 1; i <= cx + 1; i++) {
                if (rnd(i, j, g.seed + 571) >= 0.65f * clump) continue;
                float px = (i + rnd(i, j, g.seed + 572)) * 22, pz = (j + rnd(i, j, g.seed + 573)) * 22;
                float rad = 3.0f + rnd(i, j, g.seed + 574) * 4.0f, hgt = 10 + rnd(i, j, g.seed + 575) * 26;
                float q = std::sqrt((x - px) * (x - px) + (z - pz) * (z - pz)) + (vnoise(x / 2.5f, z / 2.5f, g.seed + 576) - 0.5f) * 1.5f;
                if (q < rad) add = std::max(add, hgt * std::pow(1 - q / rad, 0.25f));
            }
        return r * lerpf(1, 0.6f, w) + add * w;
    }
    // karst towers: steep rounded limestone towers rising from a flat plain (in shallow sea, a bay of islets)
    if (base < -45) return r;
    int cx = (int)std::floor(x / 110.0f), cz = (int)std::floor(z / 110.0f);
    float add = 0;
    for (int j = cz - 1; j <= cz + 1; j++)
        for (int i = cx - 1; i <= cx + 1; i++) {
            if (rnd(i, j, g.seed + 581) > 0.7f) continue;
            float px = i * 110 + 20 + rnd(i, j, g.seed + 582) * 70, pz = j * 110 + 20 + rnd(i, j, g.seed + 583) * 70;
            float rad = 16 + rnd(i, j, g.seed + 584) * 22, hgt = 70 + rnd(i, j, g.seed + 585) * 110;
            float q = std::sqrt((x - px) * (x - px) + (z - pz) * (z - pz)) + (vnoise(x / 6.0f, z / 6.0f, g.seed + 586) - 0.5f) * 6;
            if (q < rad) add = std::max(add, hgt * std::pow(1 - q / rad, 0.3f) - std::min(0.0f, base) * (1 - q / rad));
        }
    return r * lerpf(1, 0.2f, w) + add * w;
}

// Volcanism (0..1), graded: low, lava only deep underground; medium, more of it nearer the surface, basalt
// ground and black sand; high, lava lakes and flows on the surface; very high (hotspot centres), a true cone
// with a lava crater. It comes from hotspots and from the arcs over subducting plates.
static float volcAt(const Gen& g, float x, float z) {
    if (g.k.volcano_amount <= 0) return 0;
    float L = g.k.world_scale;
    float hs = smoothstepf(g.k.hotspot_lo, g.k.hotspot_lo + 0.12f, fbm(x / (8000.0f * L) + 2.2f, z / (8000.0f * L) - 1.3f, g.seed + 621, 3));
    Gen::Tect tt = g.tect(x, z);
    hs *= 1 - 0.3f * tt.crust;  // (hotspots mostly punch through thin ocean crust; fewer on the continents)
    float arc = std::max(tt.volcanic * 0.65f, archAt(g, x, z, tt) * 0.95f);  // (arcs, and the island hotspots)
    float bg = 0.15f * fbm(x / (3000.0f * L), z / (3000.0f * L), g.seed + 622, 2);
    return clampf((std::max(hs, arc) + bg) * g.k.volcano_amount, 0, 1);
}
// A volcano's cone near a point: one candidate per 4000-block cell, raised where volcanism is very high.
struct Cone { bool ok; float x, z, h, r; bool active; uint8_t type; float rcf; };  // type 0 stratovolcano, 1 shield, 2 caldera; rcf: crater radius / r  // active: lava in the crater and on the flanks (young ground)
static Cone coneIn(const Gen& g, int cx, int cz) {
    struct Slot { int cx, cz; uint32_t key; Cone c; bool used; };
    static thread_local Slot cache[64];
    Slot& s = cache[(uint32_t)(cx * 13 + cz * 7) & 63];
    if (s.used && s.cx == cx && s.cz == cz && s.key == g.key()) return s.c;
    Cone c{};
    float C = 4000 * g.k.world_scale;
    c.x = (cx + 0.2f + rnd(cx, cz, g.seed + 631) * 0.6f) * C;
    c.z = (cz + 0.2f + rnd(cx, cz, g.seed + 632) * 0.6f) * C;
    c.ok = g.k.volcano_cones > 0 && volcAt(g, c.x, c.z) > 0.85f && g.landBase(c.x, c.z) > -40;
    c.h = 320 + rnd(cx, cz, g.seed + 633) * 260;
    c.r = c.h * 2.6f;
    // the kind: a steep stratovolcano; a broad low shield of runny basalt; or a caldera, the top fallen in
    float ty = rnd(cx, cz, g.seed + 637);
    c.type = ty < 0.5f ? 0 : ty < 0.75f ? 1 : 2;
    c.rcf = 0.12f;
    if (c.type == 1) { c.h *= 0.55f; c.r = c.h * 8.0f; c.rcf = 0.06f; }
    if (c.type == 2) c.rcf = 0.3f;
    // live or dormant: the younger the ground, the likelier it still has lava in it
    c.active = c.ok && rnd(cx, cz, g.seed + 636) < lerpf(0.8f, 0.12f, smoothstepf(0.05f, 0.6f, ageAt(g, c.x, c.z)));
    s = {cx, cz, g.key(), c, true};
    return c;
}
// Height the cone adds at a point, and whether the point is in its lava crater.
static float coneAt(const Gen& g, float x, float z, bool* crater) {
    if (crater) *crater = false;
    if (g.k.volcano_cones <= 0 || g.k.volcano_amount <= 0) return 0;
    int cx = (int)std::floor(x / (4000.0f * g.k.world_scale)), cz = (int)std::floor(z / (4000.0f * g.k.world_scale));
    // the nearest cone (it can reach over a cell edge)
    Cone c{};
    float best = 1e30f;
    for (int j = cz - 1; j <= cz + 1; j++)
        for (int i = cx - 1; i <= cx + 1; i++) {
            Cone q = coneIn(g, i, j);
            if (!q.ok) continue;
            float dd = (x - q.x) * (x - q.x) + (z - q.z) * (z - q.z);
            if (dd < best) { best = dd; c = q; }
        }
    if (!c.ok) return 0;
    float dx = x - c.x, dz = z - c.z;
    float d = std::sqrt(dx * dx + dz * dz) + (fbm(x / 60.0f, z / 60.0f, g.seed + 634, 2) - 0.5f) * 40;
    if (d >= c.r) return 0;
    float rc = c.r * c.rcf;
    if (c.type == 1) {  // a shield: a broad gentle dome, a pit crater at the top
        float q = d / c.r;
        if (d < rc) { if (crater) *crater = d < rc * 0.7f; return c.h * (1 - std::pow(rc / c.r, 1.6f)) - 25 * (1 - d / rc); }
        return c.h * (1 - std::pow(q, 1.6f)) * (0.96f + 0.06f * fbm(x / 90.0f, z / 90.0f, g.seed + 638, 2));
    }
    float rim = c.h * std::pow(1 - rc / c.r, 1.4f);
    if (d < rc) {  // the crater: a bowl to a flat lava floor (a caldera's is broad, its walls sheer)
        if (crater) *crater = d < rc * 0.8f;
        float drop = c.type == 2 ? 150.0f : 70.0f;
        return c.type == 2 ? rim - drop * smoothstepf(rc, rc * 0.85f, d) : std::max(rim - drop, rim - drop * (1 - d / rc) * 3);
    }
    // the flanks, with lava-carved ribs
    float rib = 1 - std::fabs(2 * fbm(std::atan2(dz, dx) * 6.0f, d / 120.0f, g.seed + 635, 2) - 1);
    return c.h * std::pow(1 - d / c.r, 1.4f) * (0.92f + 0.12f * rib);
}
// The nearest volcano cone to a point (false: none within reach) and the distance to its centre.
static bool coneNear(const Gen& g, float x, float z, Cone& out, float& d) {
    if (g.k.volcano_cones <= 0 || g.k.volcano_amount <= 0) return false;
    float C = 4000.0f * g.k.world_scale;
    int cx = (int)std::floor(x / C), cz = (int)std::floor(z / C);
    float best = 1e30f;
    for (int j = cz - 1; j <= cz + 1; j++)
        for (int i = cx - 1; i <= cx + 1; i++) {
            Cone q = coneIn(g, i, j);
            if (!q.ok) continue;
            float dd = (x - q.x) * (x - q.x) + (z - q.z) * (z - q.z);
            if (dd < best) { best = dd; out = q; }
        }
    if (best > 1e29f) return false;
    d = std::sqrt(best);
    return d < out.r * 1.8f;
}
// The volcanic surface at a column: 0 ordinary, else the block (lava flow, basalt field, obsidian, black sand).
// A live cone has a lava crater, glowing streaks and lava rivers down its ribs, cinders near the top; a dormant
// one has cooled: a crater lake (see column), old basalt and tuff showing through grass on ashy soil.
static BlockId volcSurface(const Gen& g, int x, int z, int h, bool wet, bool shore) {
    float v = volcAt(g, (float)x, (float)z);
    if (v < 0.4f) return 0;
    bool crater;
    float c = coneAt(g, (float)x, (float)z, &crater);
    Cone cn{}; float cd = 0;
    bool near = c > 0 && coneNear(g, (float)x, (float)z, cn, cd);
    bool live = near && cn.active;
    if (crater) return live ? B_LAVA : B_BASALT;
    if (c > 30 && !wet) {
        float streak = vnoise(x / 9.0f, z / 9.0f, g.seed + 645) * 0.6f + vnoise(x / 40.0f, z / 40.0f, g.seed + 646) * 0.4f;
        if (live) {
            // lava rivers: a few winding channels from near the rim down the flanks
            float ang = std::atan2(z - cn.z, x - cn.x);
            float ch = std::fabs(fbm(ang * 2.2f + cd / 260.0f, cd / 900.0f, g.seed + 647, 2) - 0.5f);
            float w = 0.016f * smoothstepf(cn.r * 0.85f, cn.r * 0.3f, cd);
            if (ch < w) return B_LAVA;
            if (ch < w * 1.8f) return B_BASALT;
            if (c > 300 && streak < 0.16f) return B_LAVA;
            if (cd < cn.r * 0.45f && streak < 0.5f) return B_SCORIA;  // cinders near the top
            if (streak < 0.62f) return B_BASALT;
            return vnoise(x / 14.0f, z / 14.0f, g.seed + 648) > 0.55f ? B_ASH : B_SCORIA;
        }
        // dormant: old flows weathered to basalt ribs and tuff, grass taking the rest
        if (streak < 0.2f) return B_BASALT;
        float tu = vnoise((0.8f * x + 0.6f * z) / 19.0f, (-0.6f * x + 0.8f * z) / 13.0f, g.seed + 649) + (rnd(x, z, g.seed + 650) - 0.5f) * 0.12f;
        if (tu > 0.84f) return B_TUFF;  // (pale tuff outcrops, apart from the basalt)
        return 0;
    }
    if (shore || (wet && h > SEA - 4)) return v > 0.45f ? (vnoise(x / 30.0f, z / 30.0f, g.seed + 651) > 0.62f ? B_PUMICE : B_BLACK_SAND) : 0;  // (pumice rafts washed up)
    if (wet) return 0;
    // lava flows: winding tongues along noise contours, where volcanism is high (molten only on young ground)
    if (v > 0.6f) {
        float wx = x + (fbm(x / 120.0f, z / 120.0f, g.seed + 641, 2) - 0.5f) * 80;
        float f = std::fabs(fbm(wx / 420.0f, z / 420.0f, g.seed + 642, 3) - 0.5f);
        float w = 0.004f + 0.012f * smoothstepf(0.6f, 1.0f, v);
        if (f < w) return h <= SEA + 2 ? B_OBSIDIAN : ageAt(g, (float)x, (float)z) < 0.3f ? B_LAVA : B_PAHOEHOE;
        if (f < w * 1.6f) return B_AA;  // the cooled crust along its sides: rough clinker
    }
    // basalt fields: bare black rock in patches, more of it the hotter the ground
    // (frozen lava fields: smooth ropy sheets and rough clinker in tongues, older basalt between)
    if (vnoise(x / 26.0f, z / 26.0f, g.seed + 643) * 0.7f + vnoise(x / 7.0f, z / 7.0f, g.seed + 644) * 0.3f < (v - 0.42f) * 1.3f) {
        float k = vnoise((0.8f * x + 0.6f * z) / 60.0f, (-0.6f * x + 0.8f * z) / 25.0f, g.seed + 652);
        return k < 0.4f ? B_PAHOEHOE : k < 0.62f ? B_AA : B_BASALT;
    }
    return 0;
}


// ---------------- magma pockets ----------------
// Pools of magma lie here and there under the ground, apart from the volcanoes: more where volcanism is high, a
// few even in quiet country. What is under the ground shows above it: over a pocket the ground is hot, with hot
// springs in travertine rims, sulfur crust and mud pots, dead grass, no snow in the cold, and over a shallow one
// a geyser or two whose pipe runs down toward the magma (the vent block is where the engine will make it spout).
struct HotPool { float x, z, r; int level; };          // a hot spring: pool radius and water level
struct Geyser { int x, z, top, pipeLo; float r; };     // a vent on a sinter mound; its pipe holds water down to pipeLo
struct Magma {
    bool ok; float x, z, r, ry, R; int cy, lava, surf;  // chamber centre and radii, lava level, ground above; R hot zone
    int nPool, nGey; HotPool pool[6]; Geyser gey[2];
};
static constexpr float MAGMA_CELL = 640;
static Magma magmaIn(const Gen& g, int cx, int cz) {
    struct Slot { int cx, cz; uint32_t key; Magma m; bool used; };
    static thread_local Slot cache[64];
    Slot& sl = cache[(uint32_t)(cx * 31 + cz * 17) & 63];
    if (sl.used && sl.cx == cx && sl.cz == cz && sl.key == g.key()) return sl.m;
    Magma m{};
    uint32_t S = g.seed + 1301;
    m.x = (cx + 0.15f + 0.7f * rnd(cx, cz, S)) * MAGMA_CELL;
    m.z = (cz + 0.15f + 0.7f * rnd(cx, cz, S + 1)) * MAGMA_CELL;
    float v = volcAt(g, m.x, m.z);
    m.ok = rnd(cx, cz, S + 2) < 0.07f + 0.45f * v && g.k.volcano_amount > 0;
    if (m.ok) {
        m.surf = g.surface((int)m.x, (int)m.z);
        if (m.surf < SEA + 3 || coneAt(g, m.x, m.z) > 0) m.ok = false;  // (not under the sea, nor a volcano's own)
        v3 sp = g.spawnPoint();
        if (std::hypot(m.x - sp.x, m.z - sp.z) < 450) m.ok = false;  // (the start is ordinary ground; hot ground is a walk away)
    }
    if (m.ok) {
        float depth = lerpf(45, 230, std::pow(rnd(cx, cz, S + 3), 1.3f)) * (1 - 0.35f * v);
        m.r = 20 + 36 * std::pow(rnd(cx, cz, S + 4), 1.5f);
        m.ry = m.r * (0.4f + 0.2f * rnd(cx, cz, S + 5));
        m.cy = m.surf - (int)std::max(depth, m.ry + 30);
        if (m.cy - m.ry < YFLOOR + 20) m.cy = YFLOOR + 20 + (int)m.ry;
        m.lava = m.cy + (int)(m.ry * 0.1f);  // (more than half full: a lava lake under a low dome)
        int dep = m.surf - m.cy;
        m.R = m.r * 1.2f + 40 + std::max(0, 160 - dep) * 0.35f;  // (a shallow pocket heats more ground)
        // hot springs: pools in basins on gentle ground, held in by a travertine rim
        int want = 2 + (int)(rnd(cx, cz, S + 6) * 4);
        for (int i = 0; i < want * 2 && m.nPool < want && m.nPool < 6; i++) {
            float a = rnd(cx, cz, S + 10 + i) * 6.2832f, dd = std::sqrt(rnd(cx, cz, S + 30 + i)) * m.R * 0.7f;
            HotPool p{m.x + std::cos(a) * dd, m.z + std::sin(a) * dd, 2.5f + 4.5f * rnd(cx, cz, S + 50 + i), 0};
            int hc = g.surface((int)p.x, (int)p.z), lo = hc, hi = hc;
            for (int k = 0; k < 8; k++) {
                float b = k * 0.785f;
                int hh = g.surface((int)(p.x + std::cos(b) * (p.r + 1)), (int)(p.z + std::sin(b) * (p.r + 1)));
                lo = std::min(lo, hh); hi = std::max(hi, hh);
            }
            if (hi - lo > 4 || hc <= SEA + 1 || g.waterTop((int)p.x, (int)p.z, hc) >= hc) continue;
            Gen::River rv = g.river(p.x, p.z);
            if (rv.d < rv.hw + p.r + 4) continue;
            p.level = lo;  // (the rim is raised to the level where the ground around is lower)
            m.pool[m.nPool++] = p;
        }
        // geysers: over a shallow pocket, on a sinter mound near the middle
        if (dep < 160) {
            int n = 1 + (rnd(cx, cz, S + 7) < 0.4f ? 1 : 0);
            for (int i = 0; i < n; i++) {
                float a = rnd(cx, cz, S + 70 + i) * 6.2832f, dd = rnd(cx, cz, S + 72 + i) * m.R * 0.35f;
                Geyser q{(int)(m.x + std::cos(a) * dd), (int)(m.z + std::sin(a) * dd), 0, 0, 5 + 4 * rnd(cx, cz, S + 74 + i)};
                int hq = g.surface(q.x, q.z);
                if (hq <= SEA + 1 || g.waterTop(q.x, q.z, hq) >= hq) continue;
                q.top = hq + 2 + (int)(rnd(cx, cz, S + 76 + i) * 2);
                q.pipeLo = m.cy + (int)m.ry + 6;
                m.gey[m.nGey++] = q;
            }
        }
    }
    sl = {cx, cz, g.key(), m, true};
    return m;
}
// The pockets whose hot ground or chamber might reach a box (x0..x1, z0..z1); returns how many.
static int magmaNear(const Gen& g, float x0, float z0, float x1, float z1, Magma* out, int cap) {
    int n = 0;
    for (int j = (int)std::floor(z0 / MAGMA_CELL) - 1; j <= (int)std::floor(z1 / MAGMA_CELL) + 1; j++)
        for (int i = (int)std::floor(x0 / MAGMA_CELL) - 1; i <= (int)std::floor(x1 / MAGMA_CELL) + 1; i++) {
            Magma m = magmaIn(g, i, j);
            if (!m.ok || m.x + m.R < x0 || m.x - m.R > x1 || m.z + m.R < z0 || m.z - m.R > z1) continue;
            if (n < cap) out[n++] = m;
        }
    return n;
}
// How hot the ground is over a pocket (0 none, 1 over its heart); the edge of the hot ground is ragged.
static float magmaHeatOf(const Gen& g, const Magma& m, float x, float z) {
    float dx = x - m.x, dz = z - m.z;
    float d = std::sqrt(dx * dx + dz * dz) + (fbm(x / 40.0f, z / 40.0f, g.seed + 1311, 3) - 0.5f) * m.R * 0.7f;
    return smoothstepf(m.R, m.R * 0.3f, d);
}
static float magmaHeat(const Gen& g, float x, float z) {
    Magma ms[4];
    int n = magmaNear(g, x, z, x, z, ms, 4);
    float h = 0;
    for (int i = 0; i < n; i++) h = std::max(h, magmaHeatOf(g, ms[i], x, z));
    return h;
}

// Cave-ins: where a deep cavern's chamber lies under the land, its roof has given way here and there. The ground
// over it has sagged into a broad shallow bowl, cracked to rubble at the edge of an open shaft that drops, widening
// like a bell, right down into the chamber. Rare (about one in fifteen 480-block cells that have a chamber under
// them), never in water, on a volcano or near the start.
struct CaveIn { float x, z, r, R, sag; int yb, surf; bool ok; };
static constexpr float CAVEIN_CELL = 480;
static CaveIn caveInIn(const Gen& g, int cx, int cz) {
    struct Slot { int cx, cz; uint32_t key; CaveIn c; bool used; };
    static thread_local Slot cache[64];
    Slot& sl = cache[(uint32_t)(cx * 31 + cz * 17) & 63];
    if (sl.used && sl.cx == cx && sl.cz == cz && sl.key == g.key()) return sl.c;
    CaveIn c{};
    uint32_t S = g.seed + 1701;
    c.x = (cx + 0.2f + 0.6f * rnd(cx, cz, S)) * CAVEIN_CELL;
    c.z = (cz + 0.2f + 0.6f * rnd(cx, cz, S + 1)) * CAVEIN_CELL;
    c.ok = rnd(cx, cz, S + 2) < 0.8f;
    if (c.ok) {
        // a chamber of the deep caverns under it (their room field, sampled at a few depths)
        c.ok = false;
        for (int yp = -150; yp >= -390 && !c.ok; yp -= 60)
            if (vnoise3(c.x / 110.0f, yp / 46.0f, c.z / 110.0f, g.seed + 527) > 0.84f) { c.ok = true; c.yb = yp - 8; }
    }
    if (c.ok) {
        c.surf = g.surface((int)c.x, (int)c.z);
        c.r = 5 + 6 * rnd(cx, cz, S + 3);
        c.R = c.r * 2.5f + 10 + 14 * rnd(cx, cz, S + 4);
        c.sag = 3 + 5 * rnd(cx, cz, S + 5);
        Gen::River rv = g.river(c.x, c.z);
        if (c.surf < SEA + 4 || c.surf - c.yb < 140 || coneAt(g, c.x, c.z) > 0 || rv.d < rv.hw + c.R + 8 ||
            g.waterTop((int)c.x, (int)c.z, c.surf) >= c.surf) c.ok = false;
        v3 sp = g.spawnPoint();
        if (c.ok && std::hypot(c.x - sp.x, c.z - sp.z) < 400) c.ok = false;
    }
    sl = {cx, cz, g.key(), c, true};
    return c;
}
static int caveInNear(const Gen& g, float x0, float z0, float x1, float z1, CaveIn* out, int cap) {
    int n = 0;
    for (int j = (int)std::floor(z0 / CAVEIN_CELL) - 1; j <= (int)std::floor(z1 / CAVEIN_CELL) + 1; j++)
        for (int i = (int)std::floor(x0 / CAVEIN_CELL) - 1; i <= (int)std::floor(x1 / CAVEIN_CELL) + 1; i++) {
            CaveIn c = caveInIn(g, i, j);
            float m = c.R * 1.4f + 4;
            if (!c.ok || c.x + m < x0 || c.x - m > x1 || c.z + m < z0 || c.z - m > z1) continue;
            if (n < cap) out[n++] = c;
        }
    return n;
}
// Distance from the shaft's axis in shaft radii, the rim lobed and ragged (below 1: open)
static float caveInD(const Gen& g, const CaveIn& c, float x, float z) {
    float dx = x - c.x, dz = z - c.z, rr = std::sqrt(dx * dx + dz * dz);
    float ca = rr > 0.01f ? dx / rr : 1, sa = rr > 0.01f ? dz / rr : 0;
    float lobe = 1 + 0.45f * (fbm(ca * 1.3f + c.x * 0.013f, sa * 1.3f + c.z * 0.017f, g.seed + 1711, 2) - 0.5f) * 2;
    return rr / (c.r * lobe) + (vnoise(x / 3.0f, z / 3.0f, g.seed + 1713) - 0.5f) * 0.25f;
}

static float reliefAt(const Gen& g, float x, float z, float base) {
    // ordinary uplands: rolling hills, up to ~100 over the lowland
    const GenKnobs& K = g.k;
    float hills = fbm(x / K.hill_scale, z / K.hill_scale, g.seed + 3, 3);
    float r = std::max(0.0f, hills - K.hill_thresh) * K.hill_amp;  // uplands and foothills, +75..300
    float ero = erosionAt(g, x, z);
    r *= lerpf(1.05f, 0.7f, ero);  // worn country: lower, smoother hills
    // mountain belts: ridged noise (sharp crests, saddles for passes) where uplift is high
    float upl = upliftAt(g, x, z);
    float u = smoothstepf(0.0f, 0.45f, upl);     // the mountain zone: foothills up to the flanks
    float crest = smoothstepf(0.15f, 1.0f, upl);  // the belt's cross-profile: highest along its middle
    float mountAdd = 0;
    const float RS = std::sqrt(K.world_scale);  // (ridges tighten less than the world: they'd turn to needles)
    if (u > 0) {
        // warp the ridges so belts run in sweeping lines rather than blobs
        float wx = x + (fbm(x / (900.0f * RS), z / (900.0f * RS), g.seed + 71, 2) - 0.5f) * 800 * RS;
        float wz = z + (fbm(x / (900.0f * RS) + 5.3f, z / (900.0f * RS), g.seed + 72, 2) - 0.5f) * 800 * RS;
        float rs = K.ridge_scale * RS;
        float rid = 1 - std::fabs(2 * fbm(wx / rs, wz / rs, g.seed + 81, 3) - 1);
        rid = rid * rid;  // spurs and side ridges
        // some ranges are broad massifs with big shoulders rather than knife-edge ridges
        float massif = smoothstepf(0.45f, 0.65f, vnoise(x / (1700.0f * RS), z / (1700.0f * RS), g.seed + 87));
        float dome = smoothstepf(0.3f, 0.78f, fbm(wx / rs, wz / rs, g.seed + 88, 3));
        rid = lerpf(rid, dome * (0.75f + 0.25f * rid), massif * K.massif_mix);
        rid = lerpf(rid, std::sqrt(std::max(rid, 0.0f)) * 0.85f, ero * 0.8f);  // worn ranges: rounded shoulders
        // along a crest: summits and saddles (a ridge at one height all along reads as a wall of teeth)
        float peaks = 0.45f + 0.65f * smoothstepf(0.28f, 0.78f, fbm(x / (420.0f * RS), z / (420.0f * RS), g.seed + 84, 2));
        // the main crest from the belt's profile, the spurs and side ridges on it: ranges +300..550, big ones +750
        // ordinary ranges stay moderate (about +200..330); only the rare great ranges stand at full height
        float great = g.tect(x, z).great;
        float mount = (crest * (0.55f + 0.45f * rid) * K.mount_height + u * rid * K.mount_spur) * peaks * lerpf(0.75f, 1.0f, great);
        mount += great * smoothstepf(0.85f, 1.0f, upl) * smoothstepf(0.7f, 0.9f, peaks) * rid * K.mount_summit;  // great summits, +800..930
        // erosion: spurs and gullies down the flanks (ridged noise, stronger higher up), and rough crags, so a
        // mountainside isn't one smooth slope and its height reads
        // gullies: ridged noise, strongly warped so the flutes wander, deepening with the height of the face;
        // and a fainter finer set inside them
        float gx = x + (fbm(x / 70.0f, z / 70.0f, g.seed + 89, 2) - 0.5f) * 110;
        float gz = z + (fbm(x / 70.0f + 3.7f, z / 70.0f, g.seed + 90, 2) - 0.5f) * 110;
        float gul = 1 - std::fabs(2 * fbm(gx / 160.0f, gz / 160.0f, g.seed + 83, 3) - 1);
        float fine = 1 - std::fabs(2 * fbm(gx / 48.0f, gz / 48.0f, g.seed + 85, 2) - 1);
        mount *= 1 + lerpf(1.15f, 0.35f, ero) * (-0.18f + 0.22f * std::pow(gul, 1.5f) + 0.04f * fine);  // (young: deep gullies)
        mount *= lerpf(1.12f, 0.6f, ero);  // young ranges stand tall, old ones are worn down
        mount += (vnoise(x / 13.0f, z / 13.0f, g.seed + 86) - 0.5f) * 10 * smoothstepf(60, 300, mount);  // broken rock
        // ordinary ranges top out near y 500 (a soft cap); only the great ranges climb to 900-950
        float cap = lerpf(400.0f, 900.0f, great);
        if (mount > cap - 60) mount = cap - 60 + (1 - std::exp(-(mount - cap + 60) / 60.0f)) * 60;
        r += mount;
        mountAdd = mount;
        if (r > 860) r = 860 + (r - 860) * 0.35f;  // keep summits under about +930, with room to build above
    }
    // rolling hills of the hill country: broad swells and knolls a kilometre or so across, up to ~110
    if (float hc = hillCountry(g, x, z) * K.hill_country; hc > 0) {
        float roll = fbm(x / 1100.0f, z / 1100.0f, g.seed + 156, 3);
        float knoll = fbm(x / 380.0f, z / 380.0f, g.seed + 157, 2);
        r += std::max(0.0f, (roll - 0.32f) * 170 + (knoll - 0.5f) * 40) * hc * lerpf(1.0f, 0.7f, ero);
    }
    const float far = 1;  // (no special start area: the spawn is searched for instead)
    // rough uplands: ridged detail on the hills, so they aren't all smooth swells
    float up = smoothstepf(0.36f, 0.52f, hills);
    if (up > 0) {
        // (warped and turned off the noise grid, and the crest rounded a little, so the ridgelets wander rather
        // than run in straight creases and square corners)
        float wx = x + (fbm(x / 90.0f, z / 90.0f, g.seed + 88, 2) - 0.5f) * 50, wz = z + (fbm(x / 90.0f + 3.3f, z / 90.0f, g.seed + 89, 2) - 0.5f) * 50;
        float rx = wx * 0.866f + wz * 0.5f, rz = -wx * 0.5f + wz * 0.866f;
        float e = 2 * fbm(rx / 60.0f, rz / 60.0f, g.seed + 93, 3) - 1;
        r += (1 - std::sqrt(e * e + 0.012f)) * 14 * up * (1 - 0.7f * ero);
    }
    // terraces: in some districts the slopes step into benches and sheer risers (cliffs that show the strata)
    // (uncommon: a district here and there, not the whole country)
    // (uplands only: on mountains the risers stacked into rows of sheer slabs, a sawtooth crest from afar)
    float tm = smoothstepf(K.terrace_lo, K.terrace_lo + 0.08f, vnoise(x / 700.0f, z / 700.0f, g.seed + 95)) * (1 - smoothstepf(120, 220, r)) * far;
    tm *= 1 - u;  // (not on a range: stacked risers there stood up as sheer flat-sided columns)
    if (tm > 0 && r - mountAdd > 2) {
        float hr = r - mountAdd;  // (the hills only)
        float step = 9 + 14 * vnoise(x / 300.0f, z / 300.0f, g.seed + 96);
        // (uneven: benches of different heights, the risers sharp in places and slumped in others, the bench
        // lines wandering up and down along the slope)
        float wob = (fbm(x / 150.0f, z / 150.0f, g.seed + 97, 2) - 0.5f) * 0.7f;
        float t = hr / step + wob;
        t += (vnoise(t * 0.9f, 1.5f, g.seed + 98) - 0.5f) * 0.62f;
        float f = t - std::floor(t);
        float c0 = lerpf(0.45f, 0.72f, vnoise(x / 90.0f, z / 90.0f, g.seed + 99));
        float rt = (std::floor(t) + smoothstepf(c0, c0 + lerpf(0.06f, 0.25f, vnoise(std::floor(t) * 2.3f, 0.5f, g.seed + 101)), f) - wob) * step;
        // (the risers break up along their length: stretches of step, then plain slope, then step again, so they
        // don't run as unbroken contour lines across the hills)
        float brk = smoothstepf(0.3f, 0.62f, vnoise((x * 0.7f + z * 0.7f) / 70.0f, (z * 0.7f - x * 0.7f) / 45.0f, g.seed + 103));
        r = mountAdd + lerpf(hr, rt, tm * (0.15f + 0.85f * brk));
    }
    // spire clusters: rare groups of 3-5 tall needles of rock (cells 480 across, about one in eight has one)
    {
        int cx = (int)std::floor(x / 480.0f), cz = (int)std::floor(z / 480.0f);
        if (rnd(cx, cz, g.seed + 131) < K.spire_chance && far > 0.99f) {
            float ccx = cx * 480 + 120 + rnd(cx, cz, g.seed + 132) * 240, ccz = cz * 480 + 120 + rnd(cx, cz, g.seed + 133) * 240;
            int n = 3 + (int)(rnd(cx, cz, g.seed + 134) * 3);
            float best = 0;
            for (int i = 0; i < n; i++) {
                float a = rnd(cx * 7 + i, cz, g.seed + 135) * 6.283f, dd = 10 + rnd(cx, cz * 7 + i, g.seed + 136) * 34;
                float px = ccx + std::cos(a) * dd, pz = ccz + std::sin(a) * dd;
                float rad = 6 + rnd(cx + i, cz - i, g.seed + 137) * 9, hgt = 45 + rnd(cx - i, cz + i, g.seed + 138) * 85;
                float q = std::sqrt((x - px) * (x - px) + (z - pz) * (z - pz)) + (vnoise(x / 4.0f, z / 4.0f, g.seed + 139) - 0.5f) * 4;
                if (q < rad) best = std::max(best, hgt * std::pow(1 - q / rad, 0.55f));
            }
            r += best;
        }
    }
    // crags: occasional steep-sided rock towers with jagged tops (rare spires in rough country)
    // (warped, turned off the noise grid and tapered, so they're rough knobs, not flat-topped lenses and
    // rounded boxes)
    float kx = x + (fbm(x / 40.0f, z / 40.0f, g.seed + 87, 2) - 0.5f) * 40, kz = z + (fbm(x / 40.0f + 6.1f, z / 40.0f, g.seed + 85, 2) - 0.5f) * 40;
    float knob = vnoise((kx * 0.77f + kz * 0.64f) / 70.0f, (-kx * 0.64f + kz * 0.77f) / 70.0f, g.seed + 91);
    float crag = std::pow(smoothstepf(K.crag_lo, K.crag_lo + 0.09f, knob), 1.6f) * (1 - ero);
    if (crag > 0) r += crag * (14 + 22 * fbm(x / 16.0f, z / 16.0f, g.seed + 92, 2)) * smoothstepf(0.3f, 0.55f, hills + 0.15f * u);
    // the sea floor stays gentle: no peaks under water except islands where uplift is strong
    if (base < 0) r *= std::min(1.0f, smoothstepf(-60, 0, base) + u);
    mountAdd = std::min(mountAdd, std::max(0.0f, r));
    r = (r - mountAdd) * (1 - K.plains_flatten * plainsAt(g, x, z)) + mountAdd;  // plains: the hills fade to gentle swells (ranges stay)
    float w = weirdAt(g, x, z);
    if (w > 0 && u < 0.5f) r = weirdLand(g, x, z, base, r, w * (1 - 2 * u));  // (strange districts, not on the high ranges)
    if (base > 15 && u < 0.5f) { float on, tp = tepuiLand(g, x, z, &on); if (on > 0) { float k = on * smoothstepf(15, 45, base) * (1 - 2 * u); r = lerpf(r, std::max(r * 0.12f, tp), k); } }
    float cone = coneAt(g, x, z);
    if (cone > 0) r = std::max(r * 0.4f, cone + r * 0.15f);  // a volcano's cone
    return r;
}

// Cuts into the land: fjords (sea inlets winding into coastal mountains), ravines (narrow, sheer, tens of blocks
// deep) and sinkholes (round shafts; below the sea they fill as pools). Away from the start.
struct RockColumn { int province; float tilt; uint32_t layerSeed; float p, v; int x, z; uint8_t setting; float uncY, dipx, dipz; bool red; };  // setting: 0 plain, 1 volcanic arc, 2 rift, 3 old craton; uncY: unconformity (old strata)  // (p, v: the province fields, for ragged contacts)
static RockColumn rockColumn(const Gen& g, int x, int z);
// Diamond country: on old craton cores, fields of kimberlite pipes (3-8 in a few hundred blocks, cells of 2500)
// rising from the bedrock floor as narrow dikes and flaring into carrot-shaped pipes near the top; garnet
// indicator grains through them and, rarely, diamond-bearing pockets.
struct GeoNode { uint8_t setting; float hgt, age, dipx, dipz, upl; };
static GeoNode geoNode(const Gen& g, int gx, int gz);
struct KPipe { float x, z, r, lx, lz; };
static int kimbField(const Gen& g, int cx, int cz, KPipe* out) {
    struct Slot { int cx = INT32_MIN, cz = 0; uint32_t key = 0; int n; KPipe p[8]; };
    static thread_local Slot cache[16];
    Slot& sl = cache[(ghash(cx, cz, 89) >> 8) & 15];
    if (!(sl.cx == cx && sl.cz == cz && sl.key == g.key())) {
        sl.cx = cx; sl.cz = cz; sl.key = g.key(); sl.n = 0;
        float fx = cx * 2500.0f + 600 + rnd(cx, cz, g.seed + 3001) * 1300, fz = cz * 2500.0f + 600 + rnd(cx, cz, g.seed + 3002) * 1300;
        if (geoNode(g, fdiv((int)fx, 64), fdiv((int)fz, 64)).setting == 3 || rnd(cx, cz, g.seed + 3003) < 0.04f) {
            int n = 3 + (int)(rnd(cx, cz, g.seed + 3004) * 6);
            for (int i = 0; i < n; i++) {
                KPipe& k = sl.p[sl.n++];
                float a = rnd(cx + i, cz, g.seed + 3005) * 6.2832f, d = 60 + 300 * rnd(cx + i, cz, g.seed + 3006);
                k.x = fx + std::cos(a) * d; k.z = fz + std::sin(a) * d;
                k.r = 7 + 14 * rnd(cx + i, cz, g.seed + 3007);
                k.lx = (rnd(cx + i, cz, g.seed + 3008) - 0.5f) * 0.15f; k.lz = (rnd(cx + i, cz, g.seed + 3009) - 0.5f) * 0.15f;
            }
        }
    }
    for (int i = 0; i < sl.n; i++) out[i] = sl.p[i];
    return sl.n;
}
static int kimbNear(const Gen& g, int x0, int z0, int x1, int z1, KPipe* out, int maxN) {
    int n = 0;
    KPipe f[8];
    for (int cx = fdiv(x0, 2500) - 1; cx <= fdiv(x1, 2500); cx++)
        for (int cz = fdiv(z0, 2500) - 1; cz <= fdiv(z1, 2500); cz++) {
            int m = kimbField(g, cx, cz, f);
            for (int i = 0; i < m && n < maxN; i++) {
                float rr = f[i].r * 1.2f + 3200 * 0.075f + 4;  // (with the lean over the full depth)
                if (f[i].x + rr >= x0 && f[i].x - rr <= x1 && f[i].z + rr >= z0 && f[i].z - rr <= z1) out[n++] = f[i];
            }
        }
    return n;
}
static BlockId kimbAt(const Gen& g, const KPipe* ps, int n, int x, int y, int z, int depth, BlockId host) {
    for (int i = 0; i < n; i++) {
        const KPipe& k = ps[i];
        float ax = k.x + k.lx * y, az = k.z + k.lz * y;
        float rad = std::max(1.6f, k.r * (1 - depth / 900.0f)) * (0.85f + 0.3f * vnoise3(x / 7.0f, y / 7.0f, z / 7.0f, g.seed + 3011));
        float dx = x + 0.5f - ax, dz = z + 0.5f - az;
        if (dx * dx + dz * dz >= rad * rad) continue;
        float r = rnd3(x, y, z, g.seed + 3012);
        return r < 0.004f ? B_DIAMOND_GRAVEL : r < 0.05f ? B_GARNET : B_KIMBERLITE;
    }
    return host;
}
// Spiral shafts: rare corkscrew passages winding down round a central rock pillar, from a little under the ground
// (open to the sky at the top) to a deep cave level (one in about four 700-block cells; never in the sea or right by the start).
struct Spiral { float x, z, R, r, pitch, ph; int top, bot; bool on; };
static Spiral spiralCell(const Gen& g, int cx, int cz) {
    struct Slot { int cx = INT32_MIN, cz = 0; uint32_t key = 0; Spiral s; };
    static thread_local Slot cache[16];
    Slot& sl = cache[(ghash(cx, cz, 131) >> 8) & 15];
    if (sl.cx == cx && sl.cz == cz && sl.key == g.key()) return sl.s;
    Spiral s{};
    uint32_t S = g.seed + 3231;
    if (rnd(cx, cz, S) < 0.25f) {
        s.x = cx * 700.0f + 80 + rnd(cx, cz, S + 1) * 540; s.z = cz * 700.0f + 80 + rnd(cx, cz, S + 2) * 540;
        s.R = 6 + 5 * rnd(cx, cz, S + 3); s.r = 2.2f + 1.0f * rnd(cx, cz, S + 4); s.pitch = 11 + 6 * rnd(cx, cz, S + 5); s.ph = rnd(cx, cz, S + 6) * 6.2831853f;
        float lb = (float)g.surface((int)s.x, (int)s.z);
        s.top = (int)lb + 20; s.bot = s.top - 110 - (int)(170 * rnd(cx, cz, S + 7));
        v3 sp = g.spawnPoint();
        s.on = lb > SEA + 6 && std::hypot(s.x - sp.x, s.z - sp.z) > 300;
    }
    sl.cx = cx; sl.cz = cz; sl.key = g.key(); sl.s = s;
    return s;
}
static bool spiralAt(const Gen& g, int x, int y, int z) {
    Spiral s = spiralCell(g, fdiv(x, 700), fdiv(z, 700));
    if (!s.on || y > s.top || y < s.bot) return false;
    float dx = x + 0.5f - s.x, dz = z + 0.5f - s.z;
    if (std::fabs(dx) > s.R + s.r + 1 || std::fabs(dz) > s.R + s.r + 1) return false;
    float a = (s.top - y) / s.pitch * 6.2831853f + s.ph;
    float ex = dx - s.R * std::cos(a), ez = dz - s.R * std::sin(a);
    float hd = std::sqrt(dx * dx + dz * dz);
    if (y < s.bot + 8) return hd < s.R + s.r;  // (it opens into a round chamber at the bottom)
    return ex * ex + ez * ez < s.r * s.r * 1.6f;
}
// Megacaverns: very rare (one in several 3000-block cells), chambers 300-500 blocks across and 120-220 tall,
// 400-2000 down, with an underground sea over the lower part of the floor; each grows a whole ecosystem (a glowing
// fungus or giant mushroom forest, or a glow-plant jungle).
struct Mega { float x, y, z, R, H; int theme; bool on; };
static Mega megaCell(const Gen& g, int cx, int cz) {
    struct Slot { int cx = INT32_MIN, cz = 0; uint32_t key = 0; Mega m; };
    static thread_local Slot cache[16];
    Slot& sl = cache[(ghash(cx, cz, 97) >> 8) & 15];
    if (sl.cx == cx && sl.cz == cz && sl.key == g.key()) return sl.m;
    Mega m{};
    if (rnd(cx, cz, g.seed + 3101) < 0.22f) {
        m.x = cx * 3000.0f + 700 + rnd(cx, cz, g.seed + 3102) * 1600; m.z = cz * 3000.0f + 700 + rnd(cx, cz, g.seed + 3103) * 1600;
        m.R = 150 + 100 * rnd(cx, cz, g.seed + 3104); m.H = 60 + 50 * rnd(cx, cz, g.seed + 3105);
        m.y = std::min((float)SEA, g.landBase(m.x, m.z)) - 400 - 1600 * rnd(cx, cz, g.seed + 3106);
        float t = rnd(cx, cz, g.seed + 3107);
        m.theme = t < 0.4f ? Gen::CT_GLOWFUNGUS : t < 0.75f ? Gen::CT_GIANT_MUSH : Gen::CT_GLOWPLANT;
        m.on = m.y - m.H > YFLOOR + 40;
    }
    sl.cx = cx; sl.cz = cz; sl.key = g.key(); sl.m = m;
    return m;
}
static int megaNear(const Gen& g, int x0, int y0, int z0, int x1, int y1, int z1, Mega* out) {
    int n = 0;
    for (int cx = fdiv(x0, 3000) - 1; cx <= fdiv(x1, 3000); cx++)
        for (int cz = fdiv(z0, 3000) - 1; cz <= fdiv(z1, 3000); cz++) {
            Mega m = megaCell(g, cx, cz);
            if (!m.on || n >= 2) continue;
            float rr = m.R * 1.3f, hh = m.H * 1.4f;
            if (m.x + rr >= x0 && m.x - rr <= x1 && m.z + rr >= z0 && m.z - rr <= z1 && m.y + hh >= y0 && m.y - hh <= y1) out[n++] = m;
        }
    return n;
}
// 0 rock, 1 air, 2 water (the sea on the floor)
static int megaAt(const Gen& g, const Mega& m, int x, int y, int z) {
    float dx = (x + 0.5f - m.x) / m.R, dz = (z + 0.5f - m.z) / m.R, dy = (y + 0.5f - m.y) / m.H;
    float w = 1 + 0.25f * (vnoise3(x / 60.0f, y / 40.0f, z / 60.0f, g.seed + 3111) - 0.5f) * 2 + 0.06f * (vnoise3(x / 12.0f, y / 12.0f, z / 12.0f, g.seed + 3112) - 0.5f) * 2;
    float fl = dy < 0 ? dy * 1.6f : dy;  // (a flatter floor than roof)
    if (dx * dx + dz * dz + fl * fl >= w * w) return 0;
    return y < m.y - m.H * 0.35f ? 2 : 1;
}
// Meteorite craters: very rare (one in a few 4800-block cells), 100-440 across: a bowl with a raised rim and
// ejecta apron; big ones have a central peak. Under the floor shattered rock (breccia) and impact glass, and at
// the middle the buried iron-nickel of the impactor.
struct Crater { float x, z, R, D; bool on; };
static Crater craterCell(const Gen& g, int cx, int cz) {
    Crater c{};
    if (rnd(cx, cz, g.seed + 2901) > 0.3f) return c;
    c.x = cx * 4800.0f + 900 + rnd(cx, cz, g.seed + 2902) * 3000; c.z = cz * 4800.0f + 900 + rnd(cx, cz, g.seed + 2903) * 3000;
    c.R = 50 + 170 * rnd(cx, cz, g.seed + 2904) * rnd(cx, cz, g.seed + 2905);
    c.D = c.R * 0.22f;
    c.on = true;
    return c;
}
static Crater craterAt(const Gen& g, float x, float z, float& q) {
    Crater c = craterCell(g, (int)std::floor(x / 4800.0f), (int)std::floor(z / 4800.0f));
    if (!c.on) return c;
    float dx = x - c.x, dz = z - c.z;
    if (std::fabs(dx) > c.R * 2.6f || std::fabs(dz) > c.R * 2.6f) { c.on = false; return c; }
    float a = std::atan2(dz, dx);
    q = std::sqrt(dx * dx + dz * dz) / (c.R * (1 + 0.08f * (vnoise(std::cos(a) * 2 + 5, std::sin(a) * 2, g.seed + 2906) - 0.5f) * 2));
    if (q > 2.5f) c.on = false;
    return c;
}
static float cutsAt(const Gen& g, float x, float z, float lb, float base) {
    const float d = 1e9f;  // (no special start area)
    // fjords: where the coast meets uplift, channels along a noise contour run in from the sea
    float fjm = g.k.fjords > 0 ? g.k.fjords * smoothstepf(100, 35, lb) * smoothstepf(0.1f, 0.4f, upliftAt(g, x, z)) : 0;
    if (fjm > 0) {
        float wx = x + (fbm(x / 500.0f, z / 500.0f, g.seed + 113, 2) - 0.5f) * 400;
        float wz = z + (fbm(x / 500.0f + 7.1f, z / 500.0f, g.seed + 114, 2) - 0.5f) * 400;
        float dist = std::fabs(fbm(wx / (1100.0f * g.k.world_scale), wz / (1100.0f * g.k.world_scale), g.seed + 111, 3) - 0.5f);
        float w = 0.012f + 0.012f * vnoise(x / 600.0f, z / 600.0f, g.seed + 112);
        float in = smoothstepf(w * 2.2f, w * 0.5f, dist) * fjm;  // (steep U-shaped sides, not sheer walls)
        if (in > 0) base = lerpf(base, std::min(base, -14.0f - 16.0f * vnoise(x / 80.0f, z / 80.0f, g.seed + 115)), in);
    }
    // plate edges: rift valleys (a flat floor sunk below the land where plates part; at sea a ridge) and fault
    // ravines (straight, sheer cuts where plates slide past)
    Gen::Tect t = g.tect(x, z);
    if (t.rift > 0) {
        float rf = smoothstepf(0.0f, 0.55f, t.rift);
        if (lb > SEA) {
            float floorY = lb - g.k.rift_depth * (0.7f + 0.3f * vnoise(x / 700.0f, z / 700.0f, g.seed + 531)) +
                           (fbm(x / 120.0f, z / 120.0f, g.seed + 532, 2) - 0.5f) * 12;
            base = lerpf(base, std::min(base, floorY), rf);
        } else base += rf * 0.5f * std::min(60.0f, -lb);
    }
    if (t.fault > 0 && base > SEA + 6) {
        float cut = smoothstepf(0.0f, 0.6f, t.fault);
        float depth = g.k.fault_depth * (0.6f + 0.8f * vnoise(x / 300.0f, z / 300.0f, g.seed + 533));
        base = lerpf(base, std::max((float)SEA + 2, base - depth), cut);
    }
    // ravines: rare districts, narrow cuts along a noise contour, sheer below a short sloping lip
    float rv = smoothstepf(g.k.ravine_lo, g.k.ravine_lo + 0.11f, vnoise(x / (1400.0f * g.k.world_scale), z / (1400.0f * g.k.world_scale), g.seed + 97)) * smoothstepf(500, 900, d);
    if (rv > 0 && base > SEA + 6) {
        // (warped both ways and turned off the noise grid, so the cuts don't run in straight runs and square
        // corners along it)
        float wx = x + (fbm(x / 200.0f, z / 200.0f, g.seed + 98, 2) - 0.5f) * 120;
        float wz = z + (fbm(x / 200.0f + 5.3f, z / 200.0f, g.seed + 102, 2) - 0.5f) * 120;
        float rx = wx * 0.799f + wz * 0.602f, rz = -wx * 0.602f + wz * 0.799f;
        float dist = std::fabs(fbm(rx / 420.0f, rz / 420.0f, g.seed + 99, 3) - 0.5f);
        const float w = 0.011f;
        // (a steep V with a short floor, not sheer walls: walls read as a cliff line from afar)
        float cut = 0.7f * smoothstepf(w * 1.5f, w * 0.45f, dist) + 0.3f * smoothstepf(w * 3.0f, w * 1.2f, dist);
        if (cut > 0) {
            float depth = 18 + 40 * vnoise(x / 260.0f, z / 260.0f, g.seed + 100);
            float floorY = std::max((float)SEA + 2, base - depth);
            base = lerpf(base, floorY, cut * rv);
        }
    }
    // sinkholes: about one in five 160-block cells. Most are dolines (broad, lobed bowls a few blocks deep);
    // the rest are collapse shafts, their rims lobed and slumped, with a ledge part way down on some sides
    int cx = (int)std::floor(x / 160.0f), cz = (int)std::floor(z / 160.0f);
    // (mostly in the layered sedimentary rock, where limestone dissolves; a few elsewhere)
    if (rnd(cx, cz, g.seed + 121) < g.k.sinkhole_chance * (rockColumn(g, cx * 160 + 80, cz * 160 + 80).province == 2 ? 0.9f : 0.15f)) {
        float sx = cx * 160 + 34 + rnd(cx, cz, g.seed + 122) * 92, sz = cz * 160 + 34 + rnd(cx, cz, g.seed + 123) * 92;
        bool shaft = rnd(cx, cz, g.seed + 130) < 0.45f;
        float rad = shaft ? 3 + 6 * rnd(cx, cz, g.seed + 124) : 10 + 18 * rnd(cx, cz, g.seed + 124);
        float an = rnd(cx, cz, g.seed + 128) * 6.2832f, el = 1 + rnd(cx, cz, g.seed + 129) * 0.9f;
        float ux = (x - sx) * std::cos(an) + (z - sz) * std::sin(an), uz = -(x - sx) * std::sin(an) + (z - sz) * std::cos(an);
        float rr = std::sqrt(ux * ux / el + uz * uz * el);
        if (rr < rad * 1.6f + 14 && base > SEA + 4) {
            // lobes: the radius wanders around the rim (noise on the circle, so it closes up)
            float ca = rr > 0.01f ? ux / rr : 1, sa = rr > 0.01f ? uz / rr : 0;
            float lobe = 1 + 0.55f * (fbm(ca * 1.4f + cx * 3.1f, sa * 1.4f + cz * 1.7f, g.seed + 131, 2) - 0.5f) * 2;
            float dd = rr / lobe + (vnoise(x / 3.0f, z / 3.0f, g.seed + 125) - 0.5f) * 1.6f + (vnoise(x / 9.0f, z / 9.0f, g.seed + 127) - 0.5f) * rad * 0.35f;
            if (!shaft) {
                float depth = 4 + 10 * rnd(cx, cz, g.seed + 126);
                float q = clampf(dd / rad, 0, 1);
                base -= depth * (1 - q * q) * (1 - q * q);  // (a soft bowl, no wall)
            } else {
                float depth = 25 + 45 * rnd(cx, cz, g.seed + 126);
                float lipW = 5 + 6 * rnd(cx, cz, g.seed + 132);
                base = lerpf(base, base - 4 - lipW * 0.5f, smoothstepf(rad + lipW, rad + 1, dd));  // the slumped funnel
                // a ledge part way down where the lobe noise says so
                float ledge = smoothstepf(0.55f, 0.7f, vnoise(ca * 2.0f + 7.7f, sa * 2.0f, g.seed + 133));
                float wall = smoothstepf(rad + 1.5f, rad, dd);
                float inner = smoothstepf(rad - 1.0f, rad - 3.0f, dd);
                base -= depth * (ledge > 0 ? lerpf(wall, 0.35f * wall + 0.65f * inner, ledge) : wall);
            }
        }
    }
    {
        float q;
        Crater cr = craterAt(g, x, z, q);
        if (cr.on && base > SEA + 2) {
            float Hr = cr.R * 0.07f, off;
            if (q < 1) {
                off = -cr.D * (1 - q * q) + Hr * smoothstepf(0.7f, 1.0f, q);
                if (cr.R > 110) off += cr.D * 0.65f * smoothstepf(0.22f, 0.0f, q) * (0.8f + 0.4f * vnoise(x / 9.0f, z / 9.0f, g.seed + 2907));  // central peak
                off = std::max(off, -cr.D * 0.8f);  // (a flat-ish floor of fallback)
            } else off = Hr * std::exp(-(q - 1) * 3.5f) * (0.85f + 0.3f * vnoise(x / 13.0f, z / 13.0f, g.seed + 2908));  // rim and ejecta
            base += off;
        }
    }
    return base;
}

// The base land averaged over a few hundred blocks (on a 128-block grid of cached nodes, blended)
static float lbSmooth(const Gen& g, float x, float z) {
    struct Slot { int ix = INT32_MIN, iz = 0; uint32_t key = 0; float v = 0; };
    static thread_local Slot cache[1024];
    const float G = 128, R = 260;
    float fx = x / G, fz = z / G;
    int ix = (int)std::floor(fx), iz = (int)std::floor(fz);
    fx -= ix; fz -= iz;
    float v[4];
    for (int c = 0; c < 4; c++) {
        int nx = ix + (c & 1), nz = iz + (c >> 1);
        Slot& s = cache[((uint32_t)nx * 0x9E3779B1u ^ (uint32_t)nz * 0x85EBCA77u) >> 22];
        if (s.ix != nx || s.iz != nz || s.key != g.key()) {
            float px = nx * G, pz = nz * G;
            s.v = (g.landBase(px, pz) * 2 + g.landBase(px + R, pz) + g.landBase(px - R, pz) + g.landBase(px, pz + R) + g.landBase(px, pz - R)
                   + g.landBase(px + R * 0.7f, pz + R * 0.7f) + g.landBase(px - R * 0.7f, pz - R * 0.7f)
                   + g.landBase(px + R * 0.7f, pz - R * 0.7f) + g.landBase(px - R * 0.7f, pz + R * 0.7f)) / 10;
            s.ix = nx; s.iz = nz; s.key = g.key();
        }
        v[c] = s.v;
    }
    return lerpf(lerpf(v[0], v[1], fx), lerpf(v[2], v[3], fx), fz);
}
// Open flats (0..1)
static float flatsAt(const Gen& g, float x, float z, float pl) {
    float s = g.k.flats_scale * g.k.world_scale;
    float v = fbm(x / s + 1.7f, z / s - 6.1f, g.seed + 390, 3) + 0.25f * (pl - 0.5f) + 0.05f * (g.k.flats - 1);
    return smoothstepf(0.56f, 0.66f, v);
}
// The ground before lakes and the river.
static float landAt(const Gen& g, float x, float z, float* reliefOut = nullptr) {
    float lb = g.landBase(x, z);
    float relief = reliefAt(g, x, z, lb);
    if (reliefOut) *reliefOut = relief;
    float pl = plainsAt(g, x, z);
    float swell = (fbm(x / 90.0f, z / 90.0f, g.seed) - 0.5f) * 22 * (1 - 0.7f * pl) + 22 * pl;  // (plains sit a little up, not sunk)
    // open flats: broad districts (a few km) of nearly level ground, room to build big without levelling; mostly
    // inside plains, never on the ranges (their hills and swells die down to a few blocks over hundreds)
    float fl = flatsAt(g, x, z, pl);
    if (fl > 0) {
        float mountAdd = g.tect(x, z).uplift * g.k.mount_height;
        float keep = 1 - 0.985f * fl * (1 - smoothstepf(20, 120, mountAdd));
        swell = lerpf(swell, 22 * pl + (fbm(x / 700.0f, z / 700.0f, g.seed + 391, 2) - 0.5f) * 6, 1 - keep);
        relief *= keep;
        // (the base land is evened out too: averaged over a few hundred blocks, its small rises smoothed away)
        if (lb > 0) lb = lerpf(lb, std::max(lbSmooth(g, x, z), 2.0f), fl * (1 - smoothstepf(20, 120, mountAdd)));
    }
    return cutsAt(g, x, z, lb, lb + swell + relief);
}

// Lakes above the sea: one per 700-block cell where it fits (lowland and plains mostly), an irregular basin
// 45-150 across whose level is just under the lowest point of its rim, so the shore is level and holds.
struct Lake { bool ok; float x, z, r, level, depth; bool lava; float ca, sa, el, lob, lr; };  // (shape: axis, stretch, second lobe)
static Lake lakeIn(const Gen& g, int cx, int cz) {
    struct Slot { int cx, cz; uint32_t seed; Lake l; bool used; };
    static thread_local Slot cache[256];
    Slot& s = cache[(uint32_t)(cx * 31 + cz * 17) & 255];
    if (s.used && s.cx == cx && s.cz == cz && s.seed == g.key()) return s.l;
    Lake l{};
    l.x = cx * 700 + 170 + rnd(cx, cz, g.seed + 161) * 360;
    l.z = cz * 700 + 170 + rnd(cx, cz, g.seed + 162) * 360;
    float pl = plainsAt(g, l.x, l.z);
    l.ok = rnd(cx, cz, g.seed + 163) < g.k.lake_chance + 0.4f * pl + 0.5f * g.tect(l.x, l.z).rift &&
           g.river(l.x, l.z).d > 220;
    if (l.ok) {
        l.r = 45 + rnd(cx, cz, g.seed + 164) * 105;
        // shape: stretched along an axis, often with a second lobe (kidney, peanut, long finger lakes)
        float an = rnd(cx, cz, g.seed + 168) * 6.2832f;
        l.ca = std::cos(an); l.sa = std::sin(an);
        l.el = 1 + rnd(cx, cz, g.seed + 169) * rnd(cx, cz, g.seed + 170) * 1.6f;
        l.lob = rnd(cx, cz, g.seed + 171) < 0.6f ? (0.5f + 0.5f * rnd(cx, cz, g.seed + 172)) * (rnd(cx, cz, g.seed + 173) < 0.5f ? 1 : -1) : 0;
        l.lr = 0.45f + 0.35f * rnd(cx, cz, g.seed + 174);
        l.depth = 4 + rnd(cx, cz, g.seed + 165) * 10;
        // rift lakes: long, narrow and deep, lying along the rift floor
        if (Gen::Tect tr = g.tect(l.x, l.z); tr.rift > 0.3f) {
            l.el = 4 + 3 * rnd(cx, cz, g.seed + 178); l.lob = 0; l.r *= 1.3f;
            l.depth = 18 + 30 * rnd(cx, cz, g.seed + 179);
        }
        float relief;
        float c = landAt(g, l.x, l.z, &relief);
        float rim = 1e9f;
        for (int k = 0; k < 16; k++) {
            float a = k * 0.3927f, ca = std::cos(a), sa = std::sin(a);
            // (around the stretched shape: further out along its long axis)
            float along = std::fabs(ca * l.ca + sa * l.sa);
            float R = l.r * 1.15f * (1 + along * (std::sqrt(l.el) - 1 + std::fabs(l.lob) * 0.8f));
            rim = std::min(rim, landAt(g, l.x + ca * R, l.z + sa * R));
        }
        l.level = std::floor(rim) - 1;
        // only where it makes a basin: lowish ground, not a mountainside, above the sea
        l.ok = l.level > SEA + 3 && l.level < 420 && relief < 160 && c < rim + 40;
        float v = volcAt(g, l.x, l.z);
        l.lava = v > 0.55f && rnd(cx, cz, g.seed + 167) < (v - 0.5f) * 1.6f;
    }
    s = {cx, cz, g.key(), l, true};
    return l;
}
// How far into the lake's basin a point is (< 1 inside its shore), or a big number.
static float lakeReach1(const Gen& g, const Lake& l, float x, float z) {
    float dx = x - l.x, dz = z - l.z;
    float ext = l.r * (1.5f * std::sqrt(l.el) + std::fabs(l.lob) * 0.8f + 0.6f);
    if (dx * dx + dz * dz > ext * ext) return 1e9f;
    // a ragged, wandering shore: the point is warped, the edge pushed in and out at a few scales
    dx += (fbm(x / 70.0f, z / 70.0f, g.seed + 175, 2) - 0.5f) * l.r * 0.5f;
    dz += (fbm(x / 70.0f + 4.1f, z / 70.0f, g.seed + 176, 2) - 0.5f) * l.r * 0.5f;
    float u = dx * l.ca + dz * l.sa, v = -dx * l.sa + dz * l.ca;
    float se = std::sqrt(l.el);
    float q = std::sqrt((u / se) * (u / se) + (v * se) * (v * se)) / l.r;
    if (l.lob != 0) {
        float u2 = u - l.lob * l.r * se * 0.9f;
        q = std::min(q, std::sqrt(u2 * u2 + v * v * 1.3f) / (l.r * l.lr * 1.3f));
    }
    return q / (0.78f + 0.3f * fbm(x / 38.0f, z / 38.0f, g.seed + 166, 3) + 0.1f * vnoise(x / 11.0f, z / 11.0f, g.seed + 177));
}
static float lakeReach(const Gen& g, float x, float z, Lake& out) {
    // far terrain in cells of 128+ blocks: a lake is a cell or two across out there (like the rivers, it drops out),
    // and finding each lake's rim walks the land a dozen times: it was most of the farthest levels' cost
    if (tlLodCell >= 128) { out.ok = false; return 1e9f; }
    int cx = (int)std::floor(x / 700.0f), cz = (int)std::floor(z / 700.0f);
    float best = 1e9f;
    // (this cell's lake and its neighbours', since a stretched lake can reach over the cell edge)
    for (int j = cz - 1; j <= cz + 1; j++)
        for (int i = cx - 1; i <= cx + 1; i++) {
            Lake l = lakeIn(g, i, j);
            if (!l.ok) continue;
            float q = lakeReach1(g, l, x, z);
            if (q < best) { best = q; out = l; }
        }
    if (best >= 1e9f) out.ok = false;
    return best;
}

// Canyon country: how far the tableland is lifted here (0 outside it)
static float canyonLift(const Gen& g, float x, float z, float base, float q) {
    if (g.k.canyons <= 0 || base <= SEA + 8) return 0;
    float lo = 0.80f - 0.05f * g.k.canyons;
    float pm = smoothstepf(lo, lo + 0.07f, fbm(x / 9000.0f, z / 9000.0f, g.seed + 360, 3) + 0.08f * (ageAt(g, x, z) - 0.5f))
             * smoothstepf(SEA + 8, SEA + 50, base) * smoothstepf(0.9f, 2.5f, q);
    return pm > 0 ? (55 + 110 * fbm(x / 2500.0f, z / 2500.0f, g.seed + 361, 2)) * pm : 0;
}
static void climateAt(const Gen& g, float x, float z, float h, float& T, float& M);
static float wetAt(const Gen& g, float x, float z, float* seaOut);
// Salt in the ground (0..1): sea spray and salt marsh along coasts, crusts in dry low basins where water
// evaporates (salt flats), a little over old raised seabed; washed out of wet uplands. Loosely, with a noise
// of its own, so it doesn't just copy the climate.
static float saltAt(const Gen& g, float x, float z, float h) {
    float T, M, sea;
    climateAt(g, x, z, h, T, M);
    wetAt(g, x, z, &sea);
    float basin = smoothstepf(160, 30, h) * plainsAt(g, x, z);
    float v = 0.55f * smoothstepf(0.15f, 0.7f, sea) * smoothstepf(SEA + 40, SEA + 2, h)  // coasts
            + 0.95f * smoothstepf(0.34f, 0.12f, M) * smoothstepf(0.2f, 0.6f, T) * basin      // dry basins
            + 0.15f * smoothstepf(0.6f, 0.9f, ageAt(g, x, z)) * smoothstepf(200, 60, h)  // old seabed
            - 0.3f * smoothstepf(0.5f, 0.8f, M)                                            // rain washes it out
            + (fbm(x / 2200.0f, z / 2200.0f, g.seed + 392, 3) - 0.5f) * 0.45f;
    return clampf(v, 0, 1);
}
// Soil pH (0..1 for pH 4..9): set by the rock (limestone and basalt sweeten it, granite sours it), soured by
// rain leaching and by conifer and rainforest litter, sweetened in dry and salty ground; a noise of its own.
static float phAt(const Gen& g, float x, float z, float h) {
    float T, M;
    climateAt(g, x, z, h, T, M);
    // (the rock provinces blended smoothly at their borders, not stepped: see rockColumn)
    float p = fbm(x / 2400.0f + 11.0f, z / 2400.0f - 5.0f, g.seed + 301, 2), q = fbm(x / 1800.0f - 3.0f, z / 1800.0f + 9.0f, g.seed + 307, 2);
    float basalt = smoothstepf(0.66f, 0.74f, q), granite = smoothstepf(0.44f, 0.36f, p) * (1 - basalt);
    float strata = smoothstepf(0.52f, 0.6f, p) * (1 - basalt);
    float ph = 6.5f + 0.8f * strata + 0.4f * basalt - 0.8f * granite
             - 1.6f * smoothstepf(0.45f, 0.9f, M) + 1.1f * smoothstepf(0.35f, 0.12f, M)
             - 0.5f * smoothstepf(0.35f, 0.22f, T) * smoothstepf(0.4f, 0.7f, M)  // (cold, wet: conifers and peat)
             + 1.2f * saltAt(g, x, z, h)
             + (fbm(x / 1800.0f, z / 1800.0f, g.seed + 393, 3) - 0.5f) * 1.4f;
    return clampf((ph - 4) / 5, 0, 1);
}
// Soil depth in blocks: deep in valleys and plains and under lush growth, thin on high ground, on old worn land
// and in salty or very sour or alkaline ground.
static float vegAt(const Gen& g, float x, float z, float h);
static float soilAt(const Gen& g, float x, float z, float h) {
    float v = 2.5f + 3 * plainsAt(g, x, z) + 3 * vegAt(g, x, z, h) - 2.5f * smoothstepf(150, 420, h)
            + (fbm(x / 600.0f, z / 600.0f, g.seed + 394, 2) - 0.5f) * 3;
    return clampf(v, 1, 9);
}
static float fungiAt(const Gen& g, float x, float z, float h);
// Vegetation (0..1): how much grows here, from moisture, warmth, height and a slow district noise of its own (so
// one biome has dense woods, open woodland, glades and barrens). Bands: bare rock/gravel < 0.18 < grass < 0.4 <
// scattered trees < 0.6 < forest < 0.8 < dense old forest.
static float vegAt(const Gen& g, float x, float z, float h) {
    float T, M;
    climateAt(g, x, z, h, T, M);
    float v = 0.2f + 0.55f * M + (fbm(x / 1400.0f, z / 1400.0f, g.seed + 380, 3) - 0.5f) * 1.3f
            - 0.3f * smoothstepf(0.1f, -0.15f, T)            // cold: tundra, little grows
            - 0.25f * smoothstepf(150, 360, h)                 // high: thin soil
            - 0.06f * (ageAt(g, x, z) - 0.5f)                  // (old, worn land a little barer)
            - 0.4f * smoothstepf(0.5f, 0.9f, saltAt(g, x, z, h));  // salty ground: little grows
    return clampf(v + (vnoise(x / 9.0f, z / 9.0f, g.seed + 381) - 0.5f) * 0.06f, 0, 1);  // (dithered band edges)
}
// Soil texture: the share of sand, of clay (with silt) and of organic matter, from the rock it weathered out of,
// the water (heavy rain on slopes and high ground washes the fine stuff and the nutrients away, leaving it sandy
// and thin; it settles in the low flat ground as silt and clay; dry country stays sandy, blown), the plants
// (roots hold soil and nutrients: lush cover makes dark loam, sparse cover leaves it sandy), the fungi (they
// feed it) and age (old ground weathers to clay). A noise of its own so it doesn't copy any one layer.
struct SoilTex { float sand, clay, org; };
static SoilTex soilTexAt(const Gen& g, float x, float z, float h) {
    float T, M;
    climateAt(g, x, z, h, T, M);
    float p = fbm(x / 2400.0f + 11.0f, z / 2400.0f - 5.0f, g.seed + 301, 2), q = fbm(x / 1800.0f - 3.0f, z / 1800.0f + 9.0f, g.seed + 307, 2);
    float basalt = smoothstepf(0.66f, 0.74f, q), granite = smoothstepf(0.44f, 0.36f, p) * (1 - basalt);
    float strata = smoothstepf(0.52f, 0.6f, p) * (1 - basalt);
    float pl = plainsAt(g, x, z), veg = vegAt(g, x, z, h), fun = fungiAt(g, x, z, h), age = ageAt(g, x, z);
    float wash = smoothstepf(0.4f, 0.85f, M) * (1 - pl) * smoothstepf(90, 320, h);       // runoff carries the fines off
    float depo = smoothstepf(0.3f, 0.75f, M) * pl * smoothstepf(220, 40, h);             // and lays them down low
    float dry = smoothstepf(0.35f, 0.12f, M);
    SoilTex t;
    t.sand = 0.35f + 0.22f * granite + 0.12f * strata - 0.2f * basalt + 0.3f * wash - 0.28f * depo - 0.35f * (veg - 0.4f) + 0.3f * dry
           + (fbm(x / 1300.0f, z / 1300.0f, g.seed + 420, 3) - 0.5f) * 0.4f;
    t.clay = 0.25f + 0.28f * basalt + 0.1f * strata + 0.35f * depo + 0.15f * (age - 0.5f) - 0.22f * wash - 0.15f * dry
           + (fbm(x / 1500.0f, z / 1500.0f, g.seed + 421, 3) - 0.5f) * 0.4f;
    t.org = 0.08f + 0.5f * veg + 0.3f * fun + 0.2f * smoothstepf(0.6f, 0.9f, M) * smoothstepf(0.45f, 0.25f, T) - 0.25f * wash
          + (fbm(x / 900.0f, z / 900.0f, g.seed + 422, 2) - 0.5f) * 0.25f;
    t.sand = clampf(t.sand, 0, 1); t.clay = clampf(t.clay, 0, 1); t.org = clampf(t.org, 0, 1);
    return t;
}

// Tablelands (rare): high plateaus, a few kilometres across, standing on the land with a level top 120-380 above it
// and cliffs round the edge. The edge stands in two or three tiers of cliff and talus, bitten into by bays and
// spurs; rivers that cross keep their level and cut a gorge through (see the river valley in height).
static float tablelandAt(const Gen& g, float x, float z, float base, float q) {
    if (g.k.tablelands <= 0 || base <= SEA + 4) return base;
    float S = 7000 * g.k.world_scale;
    // the outline: a broad noise, its edge made ragged with finer ones (bays, spurs, outliers standing off it)
    float wx = x + (fbm(x / 900.0f, z / 900.0f, g.seed + 410, 2) - 0.5f) * 500, wz = z + (fbm(x / 900.0f + 3.1f, z / 900.0f, g.seed + 411, 2) - 0.5f) * 500;
    float m = fbm(wx / S, wz / S, g.seed + 412, 3) + 0.1f * upliftAt(g, x, z) + (fbm(x / 160.0f, z / 160.0f, g.seed + 413, 2) - 0.5f) * 0.035f;
    float lo = 0.8f - 0.03f * g.k.tablelands;
    if (m < lo - 0.004f) return base;
    // the top's height: its own slow noise, the same over a plateau
    float top = SEA + 120 + 260 * fbm(x / 20000.0f, z / 20000.0f, g.seed + 414, 2);
    if (top < base + 20) return base;
    // the edge, in tiers: where m crosses each tier's line the ground climbs steeply (a cliff over a talus foot)
    float e = (m - lo) / 0.012f;  // 0 at the foot .. 1 at the rim (about 60-120 blocks of edge)
    float tiers = 2 + (int)(3 * vnoise(x / 3000.0f, z / 3000.0f, g.seed + 415));
    float u = clampf(e, 0, 1) * tiers, kk = std::floor(u), fr = u - kk;
    float cliff = lerpf(0.45f, 0.75f, vnoise(kk * 2.1f, x / 400.0f + z / 500.0f, g.seed + 416));
    float f = std::min(1.0f, (kk + smoothstepf(cliff - 0.1f, cliff + 0.12f, fr) * 0.85f + smoothstepf(0, cliff, fr) * 0.15f) / tiers);
    if (e < 0) f = 0;
    // the top: level, with a little of the ground's own swell left, and shallow hollows (ponds after rain)
    float tp = top + (base - top) * 0.06f + (fbm(x / 300.0f, z / 300.0f, g.seed + 417, 2) - 0.5f) * 6;
    float h = lerpf(base, std::max(base, tp), f);
    return lerpf(base, h, smoothstepf(0.9f, 2.5f, q));  // (not over a lake)
}
// Bare ground (0..1): the lowest vegetation, where the soil is thin and the bedrock, scree or gravel shows
static float bareAt(const Gen& g, float x, float z, float h) {
    // (broken into smaller patches: outcrops, scree fields and pavements rather than one grey sheet)
    // (about 3-5% of dry land away from cliffs: the owner wants 2-5%; tools/surface_stats measures it)
    return smoothstepf(0.10f, 0.04f, vegAt(g, x, z, h) + (fbm(x / 260.0f, z / 260.0f, g.seed + 395, 2) - 0.5f) * 0.22f);
}
// ---------------- landforms (round 2) ----------------
// The slow fields the landforms read (climate at sea level, sea nearby, uplift, volcanism, age, karst rock), on a
// 128-block grid of cached nodes, blended.
static RockColumn rockColumn(const Gen& g, int x, int z);
struct FormNode { float T, M, sea, upl, volc, age, karst; };
static FormNode formNode(const Gen& g, int gx, int gz) {
    struct Slot { int gx = INT32_MIN, gz = 0; uint32_t key = 0; FormNode n; };
    static thread_local Slot cache[1024];
    Slot& sl = cache[(ghash(gx, gz, 91) >> 8) & 1023];
    if (sl.gx == gx && sl.gz == gz && sl.key == g.key()) return sl.n;
    float x = gx * 128.0f, z = gz * 128.0f;
    FormNode n{};
    climateAt(g, x, z, 60, n.T, n.M);
    wetAt(g, x, z, &n.sea);
    n.upl = g.tect(x, z).uplift; n.volc = volcAt(g, x, z); n.age = ageAt(g, x, z);
    n.karst = rockColumn(g, (int)x, (int)z).province == 2 ? 1.0f : 0.0f;
    sl.gx = gx; sl.gz = gz; sl.key = g.key(); sl.n = n;
    return n;
}
static FormNode formAt(const Gen& g, float x, float z) {
    float fx = x / 128.0f, fz = z / 128.0f;
    int ix = (int)std::floor(fx), iz = (int)std::floor(fz);
    fx -= ix; fz -= iz;
    FormNode a = formNode(g, ix, iz), b = formNode(g, ix + 1, iz), c = formNode(g, ix, iz + 1), d = formNode(g, ix + 1, iz + 1);
    auto L = [&](float FormNode::*m) { return lerpf(lerpf(a.*m, b.*m, fx), lerpf(c.*m, d.*m, fx), fz); };
    return {L(&FormNode::T), L(&FormNode::M), L(&FormNode::sea), L(&FormNode::upl), L(&FormNode::volc), L(&FormNode::age), L(&FormNode::karst)};
}
// Ice-carved country (0..1): the cold lands, and districts of once-cold land the ice left long ago.
static float glacAt(const Gen& g, const FormNode& f, float x, float z) {
    float cold = smoothstepf(0.34f, 0.18f, f.T);
    float relic = smoothstepf(0.6f, 0.7f, vnoise(x / 9000.0f, z / 9000.0f, g.seed + 3301)) * smoothstepf(0.52f, 0.4f, f.T);
    return std::max(cold, relic);
}
static float dryAt(const FormNode& f) { return smoothstepf(0.6f, 0.7f, f.T) * smoothstepf(0.34f, 0.22f, f.M); }
// The prevailing wind over a region (for dunes and yardangs): one steady direction through each wind region, a
// warped cell about 12 km across. (A direction that turned smoothly from place to place would shear the dune rows:
// far from the origin a tiny turn moves a ridge by a whole wavelength, and the rows broke into streaks.) Where two
// regions meet, out2 and w2 give the neighbour's direction and how much of it shows (0..0.5, over about 150 blocks).
static void windRegions(const Gen& g, float x, float z, float& ux, float& uz, float* ux2 = nullptr, float* uz2 = nullptr, float* w2 = nullptr, float* r1 = nullptr, float* r2 = nullptr) {
    const float C = 12000;
    float wx = x + (fbm(x / 6000.0f, z / 6000.0f, g.seed + 3303, 2) - 0.5f) * 5000;
    float wz = z + (fbm(x / 6000.0f + 4.7f, z / 6000.0f, g.seed + 3304, 2) - 0.5f) * 5000;
    int ci = (int)std::floor(wx / C), cj = (int)std::floor(wz / C);
    float d1 = 1e30f, d2 = 1e30f; int i1 = 0, j1 = 0, i2 = 0, j2 = 0;
    for (int j = cj - 1; j <= cj + 1; j++)
        for (int i = ci - 1; i <= ci + 1; i++) {
            float px = (i + 0.15f + 0.7f * rnd(i, j, g.seed + 3305)) * C, pz = (j + 0.15f + 0.7f * rnd(i, j, g.seed + 3306)) * C;
            float d = std::sqrt((wx - px) * (wx - px) + (wz - pz) * (wz - pz));
            if (d < d1) { d2 = d1; i2 = i1; j2 = j1; d1 = d; i1 = i; j1 = j; }
            else if (d < d2) { d2 = d; i2 = i; j2 = j; }
        }
    float a = rnd(i1, j1, g.seed + 3302) * 6.2832f;
    ux = std::cos(a); uz = std::sin(a);
    if (r1) { *r1 = rnd(i1, j1, g.seed + 3307); *r2 = rnd(i2, j2, g.seed + 3307); }
    if (w2) {
        float b = rnd(i2, j2, g.seed + 3302) * 6.2832f;
        *ux2 = std::cos(b); *uz2 = std::sin(b);
        *w2 = 0.5f * smoothstepf(150, 0, (d2 - d1) * 0.5f);  // (half the gap between the two distances: the distance to the border)
    }
}
static void windDir(const Gen& g, float x, float z, float& ux, float& uz) { windRegions(g, x, z, ux, uz); }
// Sand seas (ergs) 0..1: hot dry lowland in big patches. The dune sea biome takes the strong part (see Gen::biome),
// so the biome and the dunes agree.
static float ergAt(const Gen& g, const FormNode& f, float x, float z) {
    return smoothstepf(0.45f, 0.53f, vnoise(x / 5000.0f, z / 5000.0f, g.seed + 3351)) * smoothstepf(0.5f, 0.58f, f.T) * smoothstepf(0.34f, 0.27f, f.M);
}
// The dunes of a sand sea: how high the sand stands over the ground here. erg 0..1 is how much sand there is (thin
// at the edges, deep in the heart). The kind follows the wind and the sand supply, blending from one to the next:
//  - barchans: lone crescents, horns pointing downwind, on thin sand (the edges, and some whole fields)
//  - transverse ridges: rows across the wind, a long gentle windward slope and a steep slip face, crests that wander,
//    fade out and pick up again between their neighbours, and swell into crescents along their length
//  - linear (seif) dunes: long sharp-crested ridges along the wind with flat corridors between, joining in Ys
//  - star dunes: great pyramids with three or four sharp arms, where the wind swings round
// Deep sand also gathers into draa: mega-ridges a kilometre apart that the smaller dunes ride on.
// (ux, uz: the wind; rg 0..1 the wind region's draw, for the dunes' spacing: a spacing that changed from place to
// place would squeeze the rows far from the origin, as a turning wind would)
static float duneFieldDir(const Gen& g, float x, float z, float erg, float ux, float uz, float rg) {
    const uint32_t S = g.seed;
    float u = x * ux + z * uz, v = -x * uz + z * ux;  // u downwind, v across
    float sup = erg * (0.65f + 0.35f * vnoise(x / 2600.0f, z / 2600.0f, S + 3390));
    // far terrain in coarse cells: the small dunes are under a cell wide and would alias; they show as their mean
    const float det = smoothstepf(64, 16, (float)tlLodCell);
    float ty = vnoise(x / 7000.0f + 1.1f, z / 7000.0f, S + 3352);
    float wBar = std::max(smoothstepf(0.33f, 0.25f, ty), smoothstepf(0.4f, 0.15f, erg));
    float wLin = smoothstepf(0.25f, 0.33f, ty) * smoothstepf(0.58f, 0.5f, ty);
    float wTra = smoothstepf(0.5f, 0.58f, ty) * smoothstepf(0.84f, 0.76f, ty);
    float wSta = smoothstepf(0.76f, 0.84f, ty);
    float sum = wLin + wTra + wSta;
    if (sum > 0) { float k = (1 - wBar) / std::max(sum, 1e-4f); wLin *= k; wTra *= k; wSta *= k; }
    float add = 0;
    if (wBar > 0.01f) {
        float a = 0;
        if (det > 0) {
            const float C = 85;
            int cu = (int)std::floor(u / C), cv = (int)std::floor(v / C);
            for (int jv = cv - 1; jv <= cv + 1; jv++)
                for (int iu = cu - 1; iu <= cu + 1; iu++) {
                    if (rnd(iu, jv, S + 3353) > 0.35f + 0.5f * sup) continue;
                    float pu = (iu + rnd(iu, jv, S + 3354)) * C, pv = (jv + rnd(iu, jv, S + 3355)) * C;
                    float R = 13 + 15 * rnd(iu, jv, S + 3356), H = 4 + 9 * rnd(iu, jv, S + 3357);
                    float du = (u - pu) / R, dv = (v - pv) / R;
                    // the body: a rounded heap, longer on the windward side
                    float bu = du < 0 ? du * 0.75f : du * 1.25f;
                    float hump = 1 - (bu * bu + dv * dv);
                    // the horns: two tails trailing downwind from the flanks
                    float hu = du - 0.15f, hv = std::fabs(dv) - 0.62f - 0.25f * std::max(0.0f, hu);
                    float horn = hu > 0 && hu < 1.5f ? (1 - (hv * hv) / 0.06f) * (1 - hu / 1.5f) * 0.45f : 0;
                    float body = std::max(hump, horn);
                    if (body <= 0) continue;
                    // the slip face: the lee side scooped out in a curve between the horns
                    float su = du - 0.45f, scoop = std::sqrt(su * su * 1.3f + dv * dv) / 0.62f;
                    float lee = smoothstepf(0.8f, 1.05f, scoop);
                    float b = body * body * (3 - 2 * body);
                    a = std::max(a, H * b * (du > 0.1f ? lee : 1.0f));
                }
        }
        add += wBar * lerpf(1.2f, a, det);
    }
    if (wTra > 0.01f) {
        float lam = 70 + 55 * rg;
        float s = u / lam + 1.6f * (fbm(v / 380.0f, u / 700.0f, S + 3361, 2) - 0.5f) + 0.45f * (vnoise(v / 110.0f, u / 260.0f, S + 3389) - 0.5f);
        float kc = std::floor(s), fs = s - kc;
        float p = fs < 0.72f ? fs / 0.72f : (1 - fs) / 0.28f;
        p = p * p * (3 - 2 * p);
        float along = smoothstepf(0.3f, 0.65f, vnoise(v / 300.0f + kc * 3.71f, kc * 1.37f, S + 3391));
        float lingu = 0.75f + 0.25f * std::cos(v / (lam * 0.9f) + kc * 2.1f + 2.5f * vnoise(v / 500.0f, kc, S + 3395));
        float H = (5 + 14 * sup) * (0.25f + 0.75f * along) * lingu;
        add += wTra * lerpf(H * 0.45f, H * p, det);
    }
    if (wLin > 0.01f) {
        float lam = 170 + 150 * std::fmod(rg * 7.31f, 1.0f);
        float s = v / lam + 1.6f * (fbm(u / 750.0f, v / 380.0f, S + 3392, 3) - 0.5f);
        float kc = std::floor(s), fs = s - kc;
        float w = 0.24f + 0.1f * vnoise(u / 400.0f + kc * 5.1f, kc * 0.9f, S + 3393);
        float d = std::fabs(fs - 0.5f) / w;
        float p = d < 1 ? 1 - std::pow(d, 1.25f) : 0;
        p = p * (0.85f + 0.15f * p);
        float along = smoothstepf(0.2f, 0.55f, vnoise(u / 900.0f + kc * 2.3f, kc * 0.7f, S + 3394));
        float H = (10 + 24 * sup) * (0.2f + 0.8f * along) * (0.85f + 0.3f * vnoise(u / 160.0f, kc * 1.9f, S + 3397));
        add += wLin * lerpf(H * w * 0.9f, H * p, det);
    }
    if (wSta > 0.01f) {
        const float C = 260;
        int ci = (int)std::floor(x / C), cj = (int)std::floor(z / C);
        float a = 0;
        for (int j = cj - 1; j <= cj + 1; j++)
            for (int i = ci - 1; i <= ci + 1; i++) {
                float px = (i + 0.25f + 0.5f * rnd(i, j, S + 3363)) * C, pz = (j + 0.25f + 0.5f * rnd(i, j, S + 3364)) * C;
                float R = 85 + 55 * rnd(i, j, S + 3365), H = (25 + 45 * rnd(i, j, S + 3366)) * (0.5f + 0.5f * sup);
                float dx = x - px, dz = z - pz, d = std::sqrt(dx * dx + dz * dz);
                if (d >= R * 1.25f) continue;
                int na = 3 + (rnd(i, j, S + 3367) > 0.55f ? 1 : 0);
                // the arms: sharp ridges curling out from the peak (they swing round a little as they run out)
                float ang = std::atan2(dz, dx) * na + rnd(i, j, S + 3368) * 6.28f + d / 45.0f;
                float arm = 0.5f + 0.5f * std::cos(ang);
                float q = d / R;
                float cone = std::pow(std::max(0.0f, 1 - q), 1.4f) * (0.55f + 0.45f * arm);
                float ridge = std::pow(arm, 4.0f) * std::pow(std::max(0.0f, 1 - q * 0.8f), 0.9f) * 0.8f;
                a = std::max(a, H * std::max(cone, ridge));
            }
        // low sand between them
        a += 3 * sup * fbm(x / 120.0f, z / 120.0f, S + 3369, 2);
        add += wSta * a;
    }
    // draa: on deep sand, broad mega-ridges across the wind with the dunes riding on them
    float dra = smoothstepf(0.55f, 0.85f, sup) * (1 - wSta);
    if (dra > 0.01f) {
        float lam = 900 + 600 * std::fmod(rg * 13.7f, 1.0f);
        // (across the wind, or along it among the linear dunes)
        auto ridge = [&](float a, float b, float lee) {
            float s = a / lam + 0.8f * (fbm(b / 1500.0f, a / 3000.0f, S + 3399, 2) - 0.5f);
            float fs = s - std::floor(s);
            float p = fs < lee ? fs / lee : (1 - fs) / (1 - lee);
            return p * p * (3 - 2 * p);
        };
        float p = wLin < 0.99f ? ridge(u, v, 0.65f) : 0.0f;
        if (wLin > 0.01f) p = lerpf(p, ridge(v, u, 0.5f), wLin);
        add += dra * (12 + 26 * vnoise(x / 3000.0f, z / 3000.0f, S + 3400)) * p;
    }
    // the edge of the sea: the sand thins out onto the ground round it
    return add * smoothstepf(0.0f, 0.35f, erg);
}
static float duneField(const Gen& g, float x, float z, float erg) {
    float ux, uz, ux2, uz2, w2, r1, r2;
    windRegions(g, x, z, ux, uz, &ux2, &uz2, &w2, &r1, &r2);
    float a = duneFieldDir(g, x, z, erg, ux, uz, r1);
    if (w2 > 0.01f) a = lerpf(a, duneFieldDir(g, x, z, erg, ux2, uz2, r2), w2);
    return a;
}
enum FormKind : uint8_t {
    FK_NONE, FK_ESKER, FK_MORAINE, FK_DRUMLIN, FK_DUNE, FK_YARDANG, FK_SLOT, FK_FAN, FK_CINDER, FK_TUFF, FK_DOME, FK_NECK,
    FK_COLUMNS, FK_RAISED, FK_STACK, FK_BLUEHOLE, FK_TIANKENG, FK_CIRQUE, FK_ABYSS, FK_SEACANYON, FK_SPIT, FK_TOMBOLO
};
static const char* const FORM_NAMES[] = {"", "esker", "moraine", "drumlin field", "dunes", "yardangs", "slot canyon", "alluvial fan",
    "cinder cone", "tuff ring", "lava dome", "volcanic neck", "basalt causeway", "raised beach", "sea stacks", "blue hole",
    "giant sinkhole", "cirque", "abyssal plain", "submarine canyon", "spit", "tombolo"};

// Small ponds in their own basins: kettles in ice-left lowland, maars (explosion craters with a tuff rim) in
// volcanic fields, cenotes (water at the foot of a sheer limestone shaft) in warm karst. One chance per 128-block
// cell; the water stands a step under the lowest point of the rim.
struct Pond { bool on; uint8_t kind; float x, z, r, level, depth; };  // kind 1 kettle, 2 maar, 3 cenote, 4 a little pond
static constexpr float POND_C = 128;
static Pond pondCell(const Gen& g, int i, int j) {
    struct Slot { int i = INT32_MIN, j = 0; uint32_t key = 0; Pond p; };
    static thread_local Slot cache[256];
    Slot& sl = cache[(ghash(i, j, 93) >> 8) & 255];
    if (sl.i == i && sl.j == j && sl.key == g.key()) return sl.p;
    Pond p{};
    p.x = (i + 0.25f + 0.5f * rnd(i, j, g.seed + 3311)) * POND_C; p.z = (j + 0.25f + 0.5f * rnd(i, j, g.seed + 3312)) * POND_C;
    float lb = g.landBase(p.x, p.z);
    if (lb > SEA + 4) {
        FormNode f = formAt(g, p.x, p.z);
        float r = rnd(i, j, g.seed + 3313), gl = glacAt(g, f, p.x, p.z);
        if (gl > 0.35f && lb < 260 && r < 0.4f * gl) { p.kind = 1; p.r = 5 + 9 * rnd(i, j, g.seed + 3314); p.depth = 3 + 3 * rnd(i, j, g.seed + 3315); }
        else if (f.volc > 0.5f && r < 0.1f * f.volc) { p.kind = 2; p.r = 22 + 22 * rnd(i, j, g.seed + 3314); p.depth = 8 + 10 * rnd(i, j, g.seed + 3315); }
        else if (f.karst > 0.5f && f.T > 0.55f && f.M > 0.4f && r < 0.1f) { p.kind = 3; p.r = 4 + 5 * rnd(i, j, g.seed + 3314); p.depth = 14 + 14 * rnd(i, j, g.seed + 3315); }
        else if (f.M > 0.3f && lb < 320 && r < 0.45f * f.M) { p.kind = 4; p.r = 3 + 4 * rnd(i, j, g.seed + 3314); p.depth = 1.5f + 2 * rnd(i, j, g.seed + 3315); }  // a little pond in a hollow
        if (p.kind) {
            float c = landAt(g, p.x, p.z), rim = c;
            for (int k = 0; k < 8; k++) rim = std::min(rim, landAt(g, p.x + std::cos(k * 0.785f) * p.r * 1.4f, p.z + std::sin(k * 0.785f) * p.r * 1.4f));
            p.level = p.kind == 3 ? std::floor(c) - 9 : std::floor(rim) - (p.kind == 2 ? 3 : 1);
            p.on = p.level > SEA + 2 && c - rim < (p.kind == 4 ? 3 : 25);
        }
    }
    sl.i = i; sl.j = j; sl.key = g.key(); sl.p = p;
    return p;
}
// how far into a pond's basin (< 1 under its water), and the pond
static float pondReach(const Gen& g, float x, float z, Pond& out) {
    if (tlLodCell >= 128) return 1e9f;  // (far terrain in cells of 128+: a pond is under a cell wide; see lakeReach)
    int ci = (int)std::floor(x / POND_C), cj = (int)std::floor(z / POND_C);
    float best = 1e9f;
    for (int j = cj - 1; j <= cj + 1; j++)
        for (int i = ci - 1; i <= ci + 1; i++) {
            Pond p = pondCell(g, i, j);
            if (!p.on) continue;
            float dx = x - p.x, dz = z - p.z;
            if (std::fabs(dx) > p.r * 2.2f || std::fabs(dz) > p.r * 2.2f) continue;
            float q = (std::sqrt(dx * dx + dz * dz) + (vnoise(x / 5.0f, z / 5.0f, g.seed + 3316) - 0.5f) * p.r * 0.35f) / p.r;
            if (q < best) { best = q; out = p; }
        }
    return best;
}
// Cirques: on high cold ground, bowls the ice plucked out of the mountainside (a steep headwall round a flat floor,
// a tarn in it); where several bite into one peak it is left as a sharp horn between them. 320-block cells.
struct Cirque { bool on; float x, z, R, floorY; };
static Cirque cirqueCell(const Gen& g, int i, int j) {
    struct Slot { int i = INT32_MIN, j = 0; uint32_t key = 0; Cirque c; };
    static thread_local Slot cache[64];
    Slot& sl = cache[(ghash(i, j, 95) >> 8) & 63];
    if (sl.i == i && sl.j == j && sl.key == g.key()) return sl.c;
    Cirque c{};
    c.x = (i + 0.2f + 0.6f * rnd(i, j, g.seed + 3321)) * 320; c.z = (j + 0.2f + 0.6f * rnd(i, j, g.seed + 3322)) * 320;
    FormNode f = formAt(g, c.x, c.z);
    if (glacAt(g, f, c.x, c.z) > 0.3f && f.upl > 0.15f && rnd(i, j, g.seed + 3323) < 0.75f) {
        float top = landAt(g, c.x, c.z);
        if (top > 260) {
            c.R = 50 + 45 * rnd(i, j, g.seed + 3324);
            c.floorY = std::floor(top - 30 - 45 * rnd(i, j, g.seed + 3325));
            c.on = true;
        }
    }
    sl.i = i; sl.j = j; sl.key = g.key(); sl.c = c;
    return c;
}
// a cirque's bowl over a point: the most the ground can be here (1e9 none), and the tarn's level if under it
static float cirqueCut(const Gen& g, float x, float z, float& tarn) {
    tarn = -1e9f;
    if (tlLodCell >= 128) return 1e9f;  // (far terrain in cells of 128+: a bowl is a cell across; see lakeReach)
    int ci = (int)std::floor(x / 320), cj = (int)std::floor(z / 320);
    float cap = 1e9f;
    for (int j = cj - 1; j <= cj + 1; j++)
        for (int i = ci - 1; i <= ci + 1; i++) {
            Cirque c = cirqueCell(g, i, j);
            if (!c.on) continue;
            float dx = x - c.x, dz = z - c.z;
            if (std::fabs(dx) > c.R * 1.6f || std::fabs(dz) > c.R * 1.6f) continue;
            float a = std::atan2(dz, dx);
            float q = std::sqrt(dx * dx + dz * dz) / (c.R * (0.85f + 0.3f * vnoise(std::cos(a) * 1.5f + i * 3.1f, std::sin(a) * 1.5f + j * 1.7f, g.seed + 3326)));
            if (q > 1.5f) continue;
            cap = std::min(cap, c.floorY + 320 * std::pow(std::max(0.0f, q - 0.4f) / 1.1f, 2.0f) + (vnoise(x / 7.0f, z / 7.0f, g.seed + 3327) - 0.5f) * 3);
            if (q < 0.3f) { cap = std::min(cap, c.floorY - 1 - 4 * (1 - q / 0.3f)); tarn = std::max(tarn, c.floorY); }
        }
    return cap;
}

// Spits and tombolos: ridges of sand the waves build along the coast. One chance per 700-block cell.
//  - spit: from a low shore the drift (with the wind along the coast) carries sand on past the point and out over
//    the shallows, a long narrow beach ridge that curls back toward the land in a hook at its end; one that reaches
//    across a bay to the far shore closes it off as a lagoon (a bay bar)
//  - tombolo: a bar of sand joining an island (or a headland) to the shore across a shallow strait
// Each is a line of points; the ridge stands a block or three above the sea along it.
struct CoastBar { bool on; uint8_t kind; int n; float px[12], pz[12]; float hw, crest; float minX, maxX, minZ, maxZ; };
static constexpr float BAR_C = 700;
static CoastBar coastBarCell(const Gen& g, int i, int j) {
    struct Slot { int i = INT32_MIN, j = 0; uint32_t key = 0; CoastBar b; };
    static thread_local Slot cache[256];
    Slot& sl = cache[(ghash(i, j, 97) >> 8) & 255];
    if (sl.i == i && sl.j == j && sl.key == g.key()) return sl.b;
    CoastBar b{};
    const uint32_t S = g.seed;
    const int lodWas = tlLodCell; tlLodCell = 0;  // (the same bar at every detail level)
    float r = rnd(i, j, S + 3463);
    // (a few tries in the cell for a spot on the shore, or in the shallows)
    float px = 0, pz = 0, lb = -1e9f;
    for (int t = 0; t < 10; t++) {
        px = (i + 0.15f + 0.7f * rnd(i * 13 + t, j, S + 3461)) * BAR_C; pz = (j + 0.15f + 0.7f * rnd(i, j * 13 + t, S + 3462)) * BAR_C;
        lb = landAt(g, px, pz);
        if (r < 0.5f ? (lb > -14 && lb < -1) : (lb > 0.5f && lb < 7)) break;
    }
    if (r < 0.5f && !(lb > -14 && lb < -1)) lb = -1e9f;
    auto add = [&](float x, float z) { if (b.n < 12) { b.px[b.n] = x; b.pz[b.n] = z; b.n++; } };
    if (lb > -14 && lb < -1 && r < 0.5f) {
        // a tombolo: land within reach on two opposite sides, over shallow water all the way
        float dist[16];
        for (int k = 0; k < 16; k++) {
            float ca = std::cos(k * 0.3927f), sa = std::sin(k * 0.3927f);
            dist[k] = -1;
            for (float d = 12; d <= 300; d += 12) {
                float l = landAt(g, px + ca * d, pz + sa * d);
                if (l < -18) break;
                if (l > 1.5f) { dist[k] = d; break; }
            }
        }
        float best = 1e9f; int k1 = -1, k2 = -1;
        for (int a = 0; a < 16; a++)
            for (int c = a + 6; c <= a + 10 && c < a + 16; c++) {  // (135..225 degrees apart)
                int cc = c & 15;
                if (dist[a] < 0 || dist[cc] < 0) continue;
                float s = dist[a] + dist[cc];
                if (s < best) { best = s; k1 = a; k2 = cc; }
            }
        if (k1 >= 0 && best > 60 && best < 420) {
            float a1 = k1 * 0.3927f, a2 = k2 * 0.3927f;
            float d1 = dist[k1] + 10, d2 = dist[k2] + 10;  // (a little into the land at both ends)
            add(px + std::cos(a1) * d1, pz + std::sin(a1) * d1);
            add(px + std::cos(a1) * d1 * 0.5f, pz + std::sin(a1) * d1 * 0.5f);
            add(px, pz);
            add(px + std::cos(a2) * d2 * 0.5f, pz + std::sin(a2) * d2 * 0.5f);
            add(px + std::cos(a2) * d2, pz + std::sin(a2) * d2);
            b.kind = 2; b.on = true;
            b.hw = 6 + 8 * rnd(i, j, S + 3464);
        }
    } else if (lb > 0.5f && lb < 7 && r >= 0.5f && r < 0.9f) {
        // a spit: off a low shore, along it with the drift, over the shallows
        float gx = landAt(g, px + 20, pz) - landAt(g, px - 20, pz), gz = landAt(g, px, pz + 20) - landAt(g, px, pz - 20);
        float gl = std::sqrt(gx * gx + gz * gz);
        if (gl > 0.05f) {
            float nx = -gx / gl, nz = -gz / gl;  // (seaward)
            float tx = -nz, tz = nx;              // (along the shore)
            float wx, wz; windDir(g, px, pz, wx, wz);
            if (tx * wx + tz * wz < 0 || (std::fabs(tx * wx + tz * wz) < 0.2f && rnd(i, j, S + 3465) < 0.5f)) { tx = -tx; tz = -tz; }
            // out to the shoreline first
            float sx = px, sz = pz;
            for (int k = 0; k < 12 && landAt(g, sx, sz) > 0; k++) { sx += nx * 8; sz += nz * 8; }
            if (landAt(g, sx, sz) <= 0) {
                float L = 160 + 360 * rnd(i, j, S + 3466), bend = (rnd(i, j, S + 3467) - 0.3f) * 0.5f;
                add(sx - nx * 12, sz - nz * 12);
                float ex = sx, ez = sz, wet = 0, s = 0, dx = tx, dz = tz;
                bool ok = true, closed = false;
                for (s = 40; s <= L; s += 40) {
                    // (curving a little seaward, or toward the land, as it goes)
                    float a = bend * s / L;
                    dx = tx * std::cos(a) + nx * std::sin(a); dz = tz * std::cos(a) + nz * std::sin(a);
                    float qx = ex + dx * 40, qz = ez + dz * 40, l = landAt(g, qx, qz);
                    if (l < -16) break;                               // (too deep: it ends here)
                    if (l > 1.5f) { if (s > 120) { add(qx + dx * 10, qz + dz * 10); closed = true; } else ok = false; break; }
                    if (l < 0) wet += 40;
                    ex = qx; ez = qz;
                    add(ex, ez);
                    if (b.n >= 9) break;
                }
                if (ok && wet >= 100 && b.n >= 3) {
                    if (!closed) {  // the hook: the end curls back toward the land
                        float R = 25 + 30 * rnd(i, j, S + 3468);
                        for (int k = 1; k <= 3 && b.n < 12; k++) {
                            float th = k * 0.75f;
                            add(ex + dx * R * std::sin(th) - nx * R * (1 - std::cos(th)), ez + dz * R * std::sin(th) - nz * R * (1 - std::cos(th)));
                        }
                    }
                    b.kind = 1; b.on = true;
                    b.hw = 4 + 5 * rnd(i, j, S + 3464);
                } else b.n = 0;
            }
        }
    }
    if (b.on) {
        b.crest = SEA + 1.5f + 2.0f * rnd(i, j, S + 3469);
        b.minX = b.maxX = b.px[0]; b.minZ = b.maxZ = b.pz[0];
        for (int k = 1; k < b.n; k++) { b.minX = std::min(b.minX, b.px[k]); b.maxX = std::max(b.maxX, b.px[k]); b.minZ = std::min(b.minZ, b.pz[k]); b.maxZ = std::max(b.maxZ, b.pz[k]); }
    }
    tlLodCell = lodWas;
    sl.i = i; sl.j = j; sl.key = g.key(); sl.b = b;
    return b;
}
// the ground a spit or tombolo raises here (-1e9 none); kind gets 1 spit, 2 tombolo
static float coastBarAt(const Gen& g, float x, float z, uint8_t& kind) {
    if (tlLodCell >= 32) return -1e9f;  // (far terrain: a bar is under a cell wide)
    int ci = (int)std::floor(x / BAR_C), cj = (int)std::floor(z / BAR_C);
    float top = -1e9f;
    for (int j = cj - 1; j <= cj + 1; j++)
        for (int i = ci - 1; i <= ci + 1; i++) {
            CoastBar b = coastBarCell(g, i, j);
            if (!b.on) continue;
            const float M = b.hw * 4 + 30;
            if (x < b.minX - M || x > b.maxX + M || z < b.minZ - M || z > b.maxZ + M) continue;
            // nearest point on the line, and how far along it (0..1)
            float best = 1e9f, along = 0, tot = 0, run = 0;
            for (int k = 0; k + 1 < b.n; k++) tot += std::hypot(b.px[k + 1] - b.px[k], b.pz[k + 1] - b.pz[k]);
            for (int k = 0; k + 1 < b.n; k++) {
                float ax = b.px[k], az = b.pz[k], vx = b.px[k + 1] - ax, vz = b.pz[k + 1] - az;
                float L2 = vx * vx + vz * vz, len = std::sqrt(L2);
                float t = L2 > 0 ? std::clamp(((x - ax) * vx + (z - az) * vz) / L2, 0.0f, 1.0f) : 0;
                float dx = x - ax - vx * t, dz = z - az - vz * t, d = dx * dx + dz * dz;
                if (d < best) { best = d; along = (run + t * len) / std::max(tot, 1.0f); }
                run += len;
            }
            float d = std::sqrt(best) + (vnoise(x / 9.0f, z / 9.0f, g.seed + 3470) - 0.5f) * b.hw * 0.5f;
            // the width breathes along it, and the ridge has a low line of dunes on its crest
            float hw = b.hw * (0.75f + 0.5f * vnoise(along * 9.0f, (float)i, g.seed + 3471));
            float crest = b.crest + 1.5f * vnoise(x / 14.0f, z / 14.0f, g.seed + 3472) * smoothstepf(1, 0.3f, d / hw);
            if (b.kind == 1) crest -= 2.5f * smoothstepf(0.75f, 1.0f, along);  // (the hook's tip runs out under the water)
            float h = d < hw ? crest - 1.5f * (d / hw) * (d / hw) : crest - 1.5f - (d - hw) * 0.45f;
            if (h > top) { top = h; kind = b.kind; }
        }
    return top;
}
struct FormSlot { int x = INT32_MIN, z = 0; uint32_t key = 0; uint8_t k = 0; };
static thread_local FormSlot tlFormKind[4096];
// The landforms on the base land (before lakes, rivers and the hummocks): ice-carved, desert, volcanic, coastal and
// sea-floor forms. kind (if not null) gets the form here, for the ground cover.
static float formsAdd(const Gen& g, float x, float z, float base, float relief, uint8_t* kind) {
    uint8_t fk = FK_NONE;
    FormNode f = formAt(g, x, z);
    const uint32_t S = g.seed;
    if (base > SEA + 2) {
        float gl = glacAt(g, f, x, z);
        if (gl > 0.25f && base < SEA + 260) {
            float low = smoothstepf(SEA + 260, SEA + 120, base) * smoothstepf(0.25f, 0.45f, gl);
            // drumlins: swarms of low streamlined hills all pointing the way the ice went
            float df = smoothstepf(0.5f, 0.62f, vnoise(x / 3000.0f, z / 3000.0f, S + 3331)) * low;
            if (df > 0) {
                float a = vnoise(x / 20000.0f, z / 20000.0f, S + 3332) * 6.2832f, ca = std::cos(a), sa = std::sin(a);
                float u = x * ca + z * sa, v = -x * sa + z * ca;
                int cu = (int)std::floor(u / 95), cv = (int)std::floor(v / 48);
                float add = 0;
                for (int jv = cv - 1; jv <= cv + 1; jv++)
                    for (int iu = cu - 1; iu <= cu + 1; iu++) {
                        if (rnd(iu, jv, S + 3333) > 0.7f) continue;
                        float pu = (iu + 0.2f + 0.6f * rnd(iu, jv, S + 3334)) * 95, pv = (jv + 0.25f + 0.5f * rnd(iu, jv, S + 3335)) * 48;
                        float L = 30 + 18 * rnd(iu, jv, S + 3336), W = 10 + 7 * rnd(iu, jv, S + 3337), H = 5 + 7 * rnd(iu, jv, S + 3338);
                        float du = (u - pu) / L, dv = (v - pv) / W;
                        du *= du < 0 ? 0.8f : 1.15f;  // (blunt up-ice end, tapering tail)
                        float q = du * du + dv * dv;
                        if (q < 1) add = std::max(add, H * (1 - q) * (1 - q));
                    }
                if (add > 0.5f) { base += add * df; fk = FK_DRUMLIN; }
            }
            // eskers: long snaking gravel ridges left by rivers that ran under the ice
            float ed = smoothstepf(0.45f, 0.6f, vnoise(x / 4000.0f + 5.5f, z / 4000.0f, S + 3341)) * low;
            if (ed > 0) {
                float wx = x + (fbm(x / 300.0f, z / 300.0f, S + 3342, 2) - 0.5f) * 220, wz = z + (fbm(x / 300.0f + 3.3f, z / 300.0f, S + 3343, 2) - 0.5f) * 220;
                float n = std::fabs(fbm(wx / 1500.0f, wz / 1500.0f, S + 3344, 2) - 0.5f);
                float r = smoothstepf(0.006f, 0.0f, n);
                if (r > 0) { base += r * r * (5 + 5 * vnoise(x / 200.0f, z / 200.0f, S + 3345)) * ed; if (r > 0.3f) fk = FK_ESKER; }
            }
            // moraines: broad lumpy ridges of rubble where the ice front stood, in arcs across the valleys
            float md = smoothstepf(0.4f, 0.55f, vnoise(x / 5000.0f - 2.2f, z / 5000.0f, S + 3346)) * smoothstepf(0.25f, 0.4f, gl);
            if (md > 0) {
                float wx = x + (fbm(x / 600.0f, z / 600.0f, S + 3347, 2) - 0.5f) * 500;
                float n = std::fabs(fbm(wx / 2600.0f, z / 2600.0f, S + 3348, 2) - 0.5f);
                float r = smoothstepf(0.012f, 0.0f, n);
                if (r > 0) { base += r * (6 + 10 * fbm(x / 40.0f, z / 40.0f, S + 3349, 2)) * md; if (r > 0.35f) fk = FK_MORAINE; }
            }
        }
        float dr = dryAt(f);
        const float base0 = base;
        // sand seas: dunes all through them (the dune sea biome is where ergAt is strong; see Gen::biome)
        float erg = smoothstepf(0.3f, 0.6f, ergAt(g, f, x, z)) * smoothstepf(130, 50, relief) * smoothstepf(SEA + 275, SEA + 195, base0);
        if (erg > 0.02f) {
            float add = duneField(g, x, z, erg);
            base += add;
            if (erg > 0.2f || add > 1) fk = FK_DUNE;
        }
        if (dr > 0.3f && base0 < SEA + 260 && relief < 90) {
            float ux, uz; windDir(g, x, z, ux, uz);
            float u = x * ux + z * uz, v = -x * uz + z * ux;
            if (erg <= 0.02f) {
                // yardangs: rows of wind-carved ridges in bare soft rock, all lined up with the wind
                float yd = smoothstepf(0.62f, 0.7f, vnoise(x / 4000.0f + 7.7f, z / 4000.0f, S + 3368)) * smoothstepf(0.4f, 0.7f, dr);
                if (yd > 0) {
                    float r = 1 - std::fabs(2 * fbm(v / 22.0f, u / 260.0f, S + 3369, 2) - 1);
                    float add = 12 * smoothstepf(0.55f, 0.95f, r) * yd;
                    if (add > 1) { base += add; fk = FK_YARDANG; }
                }
            }
            // slot canyons: deep cracks a few blocks wide wandering through the high desert rock
            if (base > SEA + 30 && fk != FK_DUNE) {
                float sd = smoothstepf(0.6f, 0.66f, vnoise(x / 3000.0f + 4.4f, z / 3000.0f, S + 3371)) * smoothstepf(0.35f, 0.6f, dr);
                if (sd > 0) {
                    float wx = x + (fbm(x / 120.0f, z / 120.0f, S + 3372, 2) - 0.5f) * 60, wz = z + (fbm(x / 120.0f + 6.1f, z / 120.0f, S + 3373, 2) - 0.5f) * 60;
                    float n = std::fabs(fbm(wx / 900.0f, wz / 900.0f, S + 3374, 2) - 0.5f);
                    if (n < 0.0035f * sd) { base -= 22 + 22 * vnoise(x / 150.0f, z / 150.0f, S + 3375); fk = FK_SLOT; }
                }
            }
        }
        // alluvial fans: cones of gravel spread where the streams leave the mountain front, in dry country
        if (f.M < 0.5f) {
            int ci = (int)std::floor(x / 500), cj = (int)std::floor(z / 500);
            for (int j = cj - 1; j <= cj + 1; j++)
                for (int i = ci - 1; i <= ci + 1; i++) {
                    if (rnd(i, j, S + 3381) > 0.5f) continue;
                    float px = (i + rnd(i, j, S + 3382)) * 500, pz = (j + rnd(i, j, S + 3383)) * 500;
                    float R = 110 + 110 * rnd(i, j, S + 3384), d = std::hypot(x - px, z - pz) / R;
                    if (d >= 1) continue;
                    FormNode fc = formAt(g, px, pz);  // (decided at the apex, so a fan is whole)
                    if (fc.upl < 0.02f || fc.upl > 0.25f) continue;
                    float add = (14 + 16 * rnd(i, j, S + 3385)) * std::pow(1 - d, 1.5f) * smoothstepf(0.45f, 0.3f, fc.M);
                    if (add > 1) { base += add; if (add > 2) fk = FK_FAN; }
                }
        }
        // volcanic fields: cinder cones, tuff rings, lava domes and rows of cones along a fissure
        if (f.volc > 0.36f) {
            int ci = (int)std::floor(x / 360), cj = (int)std::floor(z / 360);
            for (int j = cj - 1; j <= cj + 1; j++)
                for (int i = ci - 1; i <= ci + 1; i++) {
                    float pr = rnd(i, j, S + 3391);
                    if (pr > 0.55f) continue;
                    float px = (i + 0.2f + 0.6f * rnd(i, j, S + 3392)) * 360, pz = (j + 0.2f + 0.6f * rnd(i, j, S + 3393)) * 360;
                    if (std::fabs(x - px) > 260 || std::fabs(z - pz) > 260) continue;
                    if (pr > 0.55f * smoothstepf(0.42f, 0.7f, formAt(g, px, pz).volc)) continue;  // (decided at the vent, so a cone is whole)
                    float t = rnd(i, j, S + 3394);
                    auto cone = [&](float cx, float cz, float R, float H) {
                        float d = std::hypot(x - cx, z - cz) / R;
                        if (d >= 1) return;
                        float hh = H * (1 - d);
                        if (d < 0.25f) hh = H * 0.75f - H * 0.3f * (1 - d / 0.25f);  // (the crater at the top)
                        if (hh > 1) { base += hh; fk = FK_CINDER; }
                    };
                    if (t < 0.4f) cone(px, pz, 35 + 30 * rnd(i, j, S + 3395), 20 + 28 * rnd(i, j, S + 3396));
                    else if (t < 0.55f) {  // tuff ring: a wide low rim round a flat floor
                        float R = 40 + 30 * rnd(i, j, S + 3395), d = std::hypot(x - px, z - pz) / R;
                        if (d < 1.4f) {
                            float rim = (6 + 5 * rnd(i, j, S + 3396)) * std::exp(-(d - 0.85f) * (d - 0.85f) * 40);
                            base += rim - (d < 0.8f ? 2.5f : 0);
                            if (rim > 1) fk = FK_TUFF;
                        }
                    } else if (t < 0.75f) {  // lava dome: a steep rounded heap of stiff lava
                        float R = 30 + 25 * rnd(i, j, S + 3395), d = std::hypot(x - px, z - pz) / R;
                        if (d < 1) { base += (25 + 25 * rnd(i, j, S + 3396)) * std::sqrt(1 - d * d) * (0.9f + 0.2f * vnoise(x / 6.0f, z / 6.0f, S + 3397)); fk = FK_DOME; }
                    } else {  // a row of small cones along a fissure
                        float a = rnd(i, j, S + 3395) * 3.1416f;
                        int n = 3 + (int)(3 * rnd(i, j, S + 3396));
                        for (int k = 0; k < n; k++) {
                            float off = (k - (n - 1) * 0.5f) * 38;
                            cone(px + std::cos(a) * off, pz + std::sin(a) * off, 16 + 10 * rnd(i + k, j, S + 3398), 8 + 10 * rnd(i, j + k, S + 3399));
                        }
                    }
                }
        }
        // volcanic necks: the hard plug of an old volcano, left standing alone when the cone wore away
        if (f.volc > 0.25f && f.age > 0.4f) {
            int ci = (int)std::floor(x / 1200), cj = (int)std::floor(z / 1200);
            for (int j = cj - 1; j <= cj + 1; j++)
                for (int i = ci - 1; i <= ci + 1; i++) {
                    if (rnd(i, j, S + 3401) > 0.45f) continue;
                    float px = (i + 0.2f + 0.6f * rnd(i, j, S + 3402)) * 1200, pz = (j + 0.2f + 0.6f * rnd(i, j, S + 3403)) * 1200;
                    float R = 14 + 12 * rnd(i, j, S + 3404), d = std::hypot(x - px, z - pz) + (vnoise(x / 5.0f, z / 5.0f, S + 3405) - 0.5f) * 5;
                    if (d < R * 1.6f) {
                        FormNode fc = formAt(g, px, pz);
                        if (fc.volc < 0.3f || fc.age < 0.45f) continue;
                        float H = 70 + 80 * rnd(i, j, S + 3406);
                        base += H * smoothstepf(R, R * 0.75f, d) + H * 0.12f * smoothstepf(R * 1.6f, R, d);  // (with a skirt of rubble)
                        if (d < R) fk = FK_NECK;
                    }
                }
        }
        // raised beaches: where the coast has risen, an old beach stands as a level bench above the sea
        if (base < SEA + 45 && f.sea > 0.25f) {
            float bench = SEA + 7 + 7 * vnoise(x / 2500.0f, z / 2500.0f, S + 3411);
            float w = smoothstepf(6, 1.5f, std::fabs(base - bench)) * smoothstepf(0.55f, 0.65f, vnoise(x / 1800.0f, z / 1800.0f, S + 3412))
                    * smoothstepf(0.25f, 0.4f, f.sea) * std::max(smoothstepf(0.03f, 0.1f, f.upl), smoothstepf(0.4f, 0.3f, f.age));
            if (w > 0) { base = lerpf(base, bench, 0.85f * w); if (w > 0.5f) fk = FK_RAISED; }
        }
    }
    // foredunes: on low sandy shores, a ridge or two of marram-held dunes just behind the beach, following the shore
    // (the ground's own height stands in for the distance from the sea: on a gentle shore it rises a block every ten
    // or twenty), broken here and there by blowouts and gaps
    if (base > SEA + 0.5f && base < SEA + 9 && f.sea > 0.25f && f.T > 0.25f && f.M < 0.62f && relief < 60 && fk == FK_NONE) {
        float fd = smoothstepf(0.42f, 0.55f, vnoise(x / 2200.0f + 9.1f, z / 2200.0f, S + 3481)) * smoothstepf(0.25f, 0.4f, f.sea) * smoothstepf(60, 25, relief);
        if (fd > 0) {
            float e = base - SEA;
            float r1 = std::exp(-(e - 2.6f) * (e - 2.6f) / 0.9f), r2 = std::exp(-(e - 5.0f) * (e - 5.0f) / 1.4f);
            float gaps = smoothstepf(0.25f, 0.5f, vnoise(x / 45.0f, z / 45.0f, S + 3482));
            float H = (3 + 4 * vnoise(x / 300.0f, z / 300.0f, S + 3483)) * gaps * fd;
            float add = H * std::max(r1, 0.6f * r2) * (0.8f + 0.4f * vnoise(x / 11.0f, z / 11.0f, S + 3484));
            if (add > 0.3f) { base += add; if (add > 1) fk = FK_DUNE; }
        }
    }
    // spits and tombolos: sand ridges over the shallows (only ever raising the ground)
    if (base < SEA + 5 && base > -30) {
        uint8_t bk = 0;
        float bt = coastBarAt(g, x, z, bk);
        if (bt > base) { base = bt; fk = bk == 1 ? FK_SPIT : FK_TOMBOLO; }
    }
    // the sea: stacks off rocky shores, basalt causeways, blue holes, submarine canyons down the slope, abyssal hills
    if (base <= SEA + 8 && base > -20) {
        if (f.volc > 0.4f && base > -6 && smoothstepf(0.55f, 0.62f, vnoise(x / 1500.0f, z / 1500.0f, S + 3421)) > 0) {
            // columnar basalt stepping out into the sea, a hexagon at a time
            const float HX = 2.6f;
            float qx = x / (HX * 1.5f), qz = (z - (((int)std::floor(qx)) & 1) * HX * 0.866f) / (HX * 1.732f);
            int hi = (int)std::floor(qx), hj = (int)std::floor(qz);
            float top = SEA - 2 + std::floor(6 * rnd(hi, hj, S + 3422)) + std::max(0.0f, base - SEA) * 0.5f;
            base = top; fk = FK_COLUMNS;
        } else if (base < SEA && f.sea > 0.2f && smoothstepf(0.5f, 0.6f, vnoise(x / 2000.0f, z / 2000.0f, S + 3423)) > 0) {
            int ci = (int)std::floor(x / 34), cj = (int)std::floor(z / 34);
            for (int j = cj - 1; j <= cj + 1; j++)
                for (int i = ci - 1; i <= ci + 1; i++) {
                    if (rnd(i, j, S + 3424) > 0.3f) continue;
                    float px = (i + rnd(i, j, S + 3425)) * 34, pz = (j + rnd(i, j, S + 3426)) * 34;
                    float R = 3 + 4 * rnd(i, j, S + 3427), d = std::hypot(x - px, z - pz) + (vnoise(x / 2.5f, z / 2.5f, S + 3428) - 0.5f) * 2;
                    if (d < R && g.landBase(px, pz) > -16) { base = std::max(base, SEA + 6 + 22 * rnd(i, j, S + 3429) - (d > R - 1 ? 2 : 0)); fk = FK_STACK; }
                }
        }
        if (base < -2 && base > -30) {
            int ci = (int)std::floor(x / 1600), cj = (int)std::floor(z / 1600);
            if (rnd(ci, cj, S + 3431) < 0.55f) {
                float px = (ci + 0.2f + 0.6f * rnd(ci, cj, S + 3432)) * 1600, pz = (cj + 0.2f + 0.6f * rnd(ci, cj, S + 3433)) * 1600;
                float R = 22 + 30 * rnd(ci, cj, S + 3434), d = std::hypot(x - px, z - pz) + (vnoise(x / 6.0f, z / 6.0f, S + 3435) - 0.5f) * 4;
                if (d < R && formAt(g, px, pz).T > 0.55f && g.landBase(px, pz) > -30) { base = lerpf(base, -95 - 45 * rnd(ci, cj, S + 3436), smoothstepf(R, R - 5, d)); fk = FK_BLUEHOLE; }
            }
        }
    }
    if (base < -25 && base > -400 && tlLodCell < 128) {
        float wx = x + (fbm(x / 500.0f, z / 500.0f, S + 3441, 2) - 0.5f) * 400, wz = z + (fbm(x / 500.0f + 4.4f, z / 500.0f, S + 3446, 2) - 0.5f) * 400;
        float n = std::fabs(fbm(wx / 1200.0f, wz / 1200.0f, S + 3442, 2) - 0.5f);
        float c = smoothstepf(0.02f, 0.004f, n);
        if (c > 0) {
            float l0 = g.landBase(x, z), gx = g.landBase(x + 24, z) - l0, gz = g.landBase(x, z + 24) - l0;
            c *= smoothstepf(-25, -60, base) * smoothstepf(-400, -250, base) * smoothstepf(0.15f, 0.4f, std::sqrt(gx * gx + gz * gz) / 24);
        }
        if (c > 0) { base -= c * (35 + 55 * vnoise(x / 900.0f, z / 900.0f, S + 3443)); if (c > 0.4f) fk = FK_SEACANYON; }
    }
    if (base < -160) {
        float a = vnoise(x / 40000.0f, z / 40000.0f, S + 3444) * 6.2832f, u = x * std::cos(a) + z * std::sin(a), v = -x * std::sin(a) + z * std::cos(a);
        base += (fbm(u / 220.0f, v / 900.0f, S + 3445, 2) - 0.5f) * 24 * smoothstepf(-160, -260, base);
        fk = FK_ABYSS;
    }
    // giant sinkholes (tiankeng): very rare, in wet karst, a sheer shaft a hundred blocks and more across, with a
    // forest growing on its floor far below
    if (base > SEA + 20) {
        int ci = (int)std::floor(x / 5000), cj = (int)std::floor(z / 5000);
        if (rnd(ci, cj, S + 3451) < 0.6f) {
            float px = (ci + 0.25f + 0.5f * rnd(ci, cj, S + 3452)) * 5000, pz = (cj + 0.25f + 0.5f * rnd(ci, cj, S + 3453)) * 5000;
            float R = 60 + 70 * rnd(ci, cj, S + 3454), d = std::hypot(x - px, z - pz) + (fbm(x / 25.0f, z / 25.0f, S + 3455, 2) - 0.5f) * 18;
            FormNode fc;
            if (d < R + 6 && (fc = formAt(g, px, pz)).karst > 0.5f && fc.M > 0.4f && g.landBase(px, pz) > SEA + 20) {
                float floorY = std::max((float)SEA + 8, base - 160 - 120 * rnd(ci, cj, S + 3456)) + (fbm(x / 30.0f, z / 30.0f, S + 3457, 2) - 0.5f) * 10;
                base = lerpf(base, floorY, smoothstepf(R + 6, R, d));
                if (d < R) fk = FK_TIANKENG;
            }
        }
    }
    if (kind) *kind = fk;
    if (x == std::floor(x) && z == std::floor(z)) {  // (the form at whole-block columns, for the ground cover: see formKindAt)
        int xi = (int)x, zi = (int)z;
        FormSlot& s = tlFormKind[(((uint32_t)xi & 63) << 6) | ((uint32_t)zi & 63)];
        s.x = xi; s.z = zi; s.key = g.key(); s.k = fk;
    }
    return base;
}

float Gen::height0(float x, float z) const {
    float relief;
    float base = landAt(*this, x, z, &relief);
    if (base > 900) base = 900 + (base - 900) * 0.4f;  // (summits and spires stay under about +960)
    Lake lk;
    float q = lakeReach(*this, x, z, lk);
    // canyon country (rare): a broad tableland lifted on old ground; the streams keep their level and cut down
    // through it (see the gorge below)
    float plateau = canyonLift(*this, x, z, base, q);
    base += plateau;
    base = tablelandAt(*this, x, z, base, q);
    uint8_t fk0 = FK_NONE;
    base = formsAdd(*this, x, z, base, relief, &fk0);
    if (base > SEA + 2 && tlLodCell < 8 && fk0 != FK_DUNE) {  // (none on the dunes: wind-smoothed sand)  // (far terrain in coarse cells can't show them: skip the cost)
        // hummocks: knee-high lumps and hollows over much of the land, in patches (none on the factory flats), so
        // open ground isn't a smooth sheet
        float patch = smoothstepf(0.35f, 0.65f, vnoise(x / 260.0f + 3.3f, z / 260.0f, seed + 1601));
        float fl = flatsAt(*this, x, z, plainsAt(*this, x, z));
        float amp = (0.5f + 1.6f * patch) * (1 - 0.9f * fl);
        if (amp > 0.05f) {
            float hx = x * 0.83f + z * 0.56f, hz = -x * 0.56f + z * 0.83f;
            base += (fbm(hx / 8.0f, hz / 10.0f, seed + 1603, 2) - 0.5f) * 2 * amp + (vnoise(x / 3.0f, z / 3.0f, seed + 1605) - 0.5f) * 0.5f * amp
                  + (fbm(hx / 45.0f, hz / 60.0f, seed + 1606, 2) - 0.5f) * 5 * amp;  // (and broader swells and dips)
        }
    }
    if (q < 1.2f) {
        // the bowl under the water, a lip of ground at the level around it so the water stays put
        // (ground above the shore slopes down to it over the lip, rather than dropping in a wall at the waterline)
        base = lerpf(base, std::min(base, lk.level + 1.0f), smoothstepf(1.2f, 0.88f, q));
        if (q < 0.85f) base = std::min(base, lk.level - 1 - lk.depth * smoothstepf(0.85f, 0.15f, q));
        else base = std::max(base, lk.level + 1.0f);
    }
    River r = river(x, z);
    // the valley: its width grows with the river (a creek runs in a small gully, a big river in a broad vale)
    float vsz = smoothstepf(0.8f, 9.0f, r.hw);
    float vw = 6 + r.hw * 3 + (relief * 0.6f + 20) * vsz;
    vw *= 0.65f + 0.7f * fbm(x / 110.0f, z / 110.0f, seed + 352, 2);  // (the valley opens and pinches)
    // ice-carved valleys in the mountains: broad and U-shaped, a flat floor between steep walls
    FormNode fn = formAt(*this, x, z);
    float uv = glacAt(*this, fn, x, z) * smoothstepf(SEA + 120, SEA + 320, base) * smoothstepf(1.0f, 3.0f, r.hw);
    vw *= 1 + 1.6f * uv;
    // canyons: inside a canyon plateau every stream has cut a gorge with stepped walls; it narrows to a box
    // head where the creek starts
    float cW = plateau > 1 ? (20 + plateau * 1.1f) * smoothstepf(0.5f, 2.0f, r.hw) : 0;
    if (r.d > r.hw + std::max(vw + 10, cW)) return base;
    float lvl = r.level, d = r.d, hw = r.hw;
    if (r.damH > 0 && r.fallD < 0) lvl -= r.damX;  // (behind a landslide dam the valley floods: shaped to the old river, under the lake)
    float damW = 0, mound = 0;
    if (r.damH > 0 && r.fallD > -4 && r.fallD < 16 + hw * 2 && d < hw + 34 && base > SEA) {  // the dam: a hummocky heap of rubble
        float Ld = 12 + hw * 2, q = clampf(r.fallD / Ld, 0, 1);
        mound = r.level + r.damH + 2 - 6 * (2 * q - 1) * (2 * q - 1) + (fbm(x / 7.0f, z / 7.0f, seed + 3604, 2) - 0.5f) * 4;
        mound = std::max(mound, base);
        damW = smoothstepf(-4, 1, r.fallD) * smoothstepf(Ld + 4, Ld - 1, r.fallD) * smoothstepf(hw + 34, hw + 22, d);
    }
    auto damUp = [&](float hv) { return damW > 0 ? lerpf(hv, mound, damW) : hv; };
    // a creek in the hills runs in a shallow swale near the surface, not a deep slot cut down to the level of the
    // big rivers (it drops to them where it joins); its water shows where the ground dips to its level
    // (streams up to about 8 wide too: high above the valley's level they'd otherwise saw a deep dry slot down
    // toward it, a dark line wandering over the uplands)
    if (hw < 4.0f && base > lvl) lvl = std::max(lvl, base - (1.5f + 2.5f * hw) * (0.7f + 0.6f * fbm(x / 60.0f, z / 60.0f, seed + 359, 2)));
    // deltas: where a big river meets a calm sea it builds a fan of low wet land, cut by branching channels
    if (hw >= 4 && base > SEA - 16 && base < SEA + 3 && d > hw && d < hw * 14) {
        float w = smoothstepf(hw * 14, hw * 3, d) * smoothstepf(SEA - 16, SEA - 7, base) * smoothstepf(0.4f, 0.55f, vnoise(x / 3000.0f, z / 3000.0f, seed + 3461));
        if (w > 0) {
            float wx = x + (fbm(x / 60.0f, z / 60.0f, seed + 3462, 2) - 0.5f) * 50;
            float ch = std::fabs(fbm(wx / 110.0f, z / 110.0f, seed + 3463, 2) - 0.5f);
            float top = ch < 0.025f ? SEA - 2.0f : SEA + 0.6f + 1.4f * fbm(x / 30.0f, z / 30.0f, seed + 3464, 2);
            return lerpf(base, top, w);
        }
    }
    // out at sea a river only deepens (its bank would otherwise lift the sea floor into shallow streaks)
    if (base < SEA - 10) return base;  // (no river channels running on across the sea floor)
    if (base < SEA) return d < hw ? std::min(base, lerpf(base, lvl - 1.5f - (1 - d / hw) * 2.0f, r.strength)) : base;
    // the bed: deeper pools and shallow riffles, stones and bars
    float bed = lvl - 1.0f - (1 - d / hw) * 2.0f * (0.4f + 1.2f * fbm(x / 18.0f, z / 18.0f, seed + 353, 2))
              + (vnoise(x / 3.0f, z / 3.0f, seed + 354) - 0.5f) * 1.2f;
    // braided rivers: wide shallow gravel-bedded rivers off the mountains and the ice split round bars and islets
    float braid = smoothstepf(3.0f, 6.0f, hw) * std::max(glacAt(*this, fn, x, z), smoothstepf(0.04f, 0.2f, fn.upl)) *
                  smoothstepf(0.4f, 0.55f, vnoise(x / 2500.0f, z / 2500.0f, seed + 3465));
    if (braid > 0 && d < hw * 0.9f) {
        float al = -r.nz * x + r.nx * z, ac = r.nx * x + r.nz * z;
        if (fbm(al / 45.0f, ac / 9.0f, seed + 3466, 2) > 0.62f - 0.08f * braid) return damUp(lvl + 0.3f);
    }
    if (r.fallH > 0 && r.fallD >= 0 && r.fallD < 4 + hw * 2.5f && d < hw * 1.6f + 2)  // the plunge pool under a waterfall
        bed = std::min(bed, lvl - 2 - std::min(9.0f, r.fallH * 0.45f) * (1 - r.fallD / (4 + hw * 2.5f)) * (1 - d / (hw * 1.6f + 2)));
    if (d < hw || (r.fallH > 0 && r.fallD >= 0 && r.fallD < 4 + hw * 2.5f && d < hw * 1.6f + 2))
        return damUp(lerpf(base, std::min(bed, lvl - 0.6f), r.strength * smoothstepf(0.3f, 1.5f, hw)));  // (even a trickle cuts a bed)
    // the floodplain beside it is bumpy: hummocks, little levees, scattered rocks
    float bank = lvl + 0.6f + (fbm(x / 20.0f, z / 20.0f, seed + 5, 2) - 0.5f) * 2.2f
               + (vnoise(x / 6.0f, z / 6.0f, seed + 355) - 0.5f) * 1.2f + smoothstepf(hw + 4, hw, d) * 0.8f;
    // erosion: the valley widens where the river cuts through high ground (benches, not walls); toward its
    // source in the hills it fades out
    float t = std::max(smoothstepf(hw, hw + vw, d), 1 - r.strength);
    if (uv > 0) t = lerpf(t, smoothstepf(0.45f, 1.0f, t), uv);  // (the U: floor, then wall)
    t = std::max(t, 1 - smoothstepf(0.5f, 3.0f, hw));  // (a stream fading in or out takes its valley with it, not a wall)
    // rough valley sides: gullies and spurs down the slope, rocky ledges where it's steep and old
    float rough = fbm(x / 26.0f, z / 26.0f, seed + 356, 3) - 0.5f;
    t = clampf(t + rough * 0.45f * t * (1 - t) * 4, 0, 1);
    float h = lerpf(bank, base, t);
    // river terraces: in some valleys the old floodplains stand as steps up the sides
    if (hw >= 2 && h > lvl + 3 && vnoise(x / 1800.0f, z / 1800.0f, seed + 3467) > 0.55f) {
        float st = 4 + 3 * vnoise(x / 700.0f, z / 700.0f, seed + 3468), qq = (h - lvl) / st, kk = std::floor(qq);
        h = lvl + st * (kk + smoothstepf(0.65f, 1.0f, qq - kk));
    }
    // oxbow lakes: on the plains old loops cut off from a meandering river hold crescent ponds beside it
    if (hw >= 3 && d > hw + 5 && d < hw + 29 && plainsAt(*this, x, z) > 0.4f) {
        int ci = (int)std::floor(x / 70), cj = (int)std::floor(z / 70);
        for (int j = cj - 1; j <= cj + 1; j++)
            for (int i = ci - 1; i <= ci + 1; i++) {
                if (rnd(i, j, seed + 3471) > 0.35f) continue;
                float px = (i + rnd(i, j, seed + 3472)) * 70, pz = (j + rnd(i, j, seed + 3473)) * 70;
                float R = 11 + 8 * rnd(i, j, seed + 3474), dd = std::hypot(x - px, z - pz);
                float a = std::atan2(z - pz, x - px) - rnd(i, j, seed + 3475) * 6.2832f;
                a -= 6.2832f * std::floor(a / 6.2832f);
                if (std::fabs(dd - R) < 2.5f && a < 4.4f) h = std::min(h, lvl - 1.5f);
            }
    }
    float side = t * (1 - t) * 4 * std::max(0.0f, base - bank);  // (only on the slope, scaled by its drop)
    {   // (gullies of uneven spacing: warped, several scales, so the slope isn't combed)
        float wx = x + (vnoise(x / 23.0f, z / 23.0f, seed + 364) - 0.5f) * 14, wz = z + (vnoise(x / 23.0f + 7.7f, z / 23.0f, seed + 365) - 0.5f) * 14;
        h += (fbm(wx / 11.0f, wz / 11.0f, seed + 357, 3) - 0.5f) * std::min(5.0f, side * 0.14f);
    }
    if (cW > 0 && d < hw + cW) {
        // the gorge: cliffs and benches, ragged along the rim
        // the rim wanders at several scales (bays, buttresses, notches), the layers vary in thickness from place
        // to place, and fallen rock piles at the foot of each cliff
        float wob = (fbm(x / 140.0f, z / 140.0f, seed + 366, 2) - 0.5f) * 0.3f + (fbm(x / 30.0f, z / 30.0f, seed + 362, 3) - 0.5f) * 0.16f
                  + (vnoise(x / 9.0f + 2.3f, z / 11.0f, seed + 367) - 0.5f) * 0.05f;
        float sv = clampf((d - hw) / cW + wob, 0, 1);
        // the rock lies in beds: hard ones stand as cliffs, soft ones weather back to benches, at the same height
        // all along the gorge (so the ledges follow the contours, not the river), with fallen rock at each foot
        float H = (base - lvl - 1) * std::pow(sv, 0.8f);
        float T = 9 + 13 * fbm(x / 600.0f, z / 600.0f, seed + 368, 2);
        float u = H / T + (fbm(x / 250.0f, z / 250.0f, seed + 371, 2) - 0.5f) * 0.6f;
        u += (vnoise(u * 0.9f, 0.5f, seed + 372) - 0.5f) * 0.62f;  // (beds of uneven thickness: some steps tall, some short)
        float kk = std::floor(u), fr = u - kk;
        float cliff = lerpf(0.3f, 0.65f, vnoise(kk * 3.1f, 0.5f, seed + 369));  // (each bed its own hardness)
        // (risers of differing steepness: sheer in some beds, steep slopes of broken rock in others, so the walls
        // aren't rows of flat-faced prisms)
        float rw = lerpf(0.1f, 0.42f, vnoise(kk * 1.7f + 0.3f, x / 140.0f + z / 170.0f, seed + 373));
        float Hs = T * (kk + smoothstepf(cliff, cliff + rw, fr)) - (fbm(x / 250.0f, z / 250.0f, seed + 371, 2) - 0.5f) * 0.6f * T;
        float talus = smoothstepf(cliff, cliff - 0.25f, fr) * smoothstepf(0, 0.12f, fr) * fbm(x / 5.0f, z / 5.0f, seed + 370, 2) * 5;
        float wall = lvl + 1 + std::min(base - lvl - 1, std::max(0.0f, Hs + talus)) + (fbm(x / 8.0f, z / 8.0f, seed + 363, 2) - 0.5f) * 1.5f;
        h = std::min(h, wall);
    }
    return damUp(h);  // lower land beside the river floods to its level (see waterTop)
}

// The ground, with the small basins cut last so their water levels hold: ponds (kettles, maars, cenotes) and the
// cirques' bowls and tarns.
float Gen::height(float x, float z) const {
    float h = height0(x, z);
    float tarn, cap = cirqueCut(*this, x, z, tarn);
    if (cap < h) h = cap;
    Pond p;
    float q = pondReach(*this, x, z, p);
    if (q < 1.6f) {
        if (p.kind == 3) { if (q < 1) h = std::min(h, p.level - p.depth); }  // a cenote: sheer walls down to its pool
        else if (q < 1) h = std::min(h, p.level - 1 - p.depth * (1 - q * q));
        else {
            if (p.kind == 2) h += 6 * std::exp(-(q - 1.2f) * (q - 1.2f) * 25);  // a maar's tuff rim
            if (q < 1.25f) h = std::max(h, p.level + 1);
        }
    }
    return h;
}
// the landform at a whole-block column (FK_*)
static uint8_t formKindAt(const Gen& g, int x, int z) {
    FormSlot& s = tlFormKind[(((uint32_t)x & 63) << 6) | ((uint32_t)z & 63)];
    if (s.x != x || s.z != z || s.key != g.key()) g.height((float)x, (float)z);
    return s.x == x && s.z == z ? s.k : FK_NONE;
}

int Gen::waterTop(int x, int z, int ground) const {
    int wt = ground < SEA ? SEA : YMIN - 1;
    Lake lk;
    if (lakeReach(*this, (float)x, (float)z, lk) < 1.0f && ground < lk.level) wt = std::max(wt, (int)lk.level);
    {   // ponds and tarns
        Pond p;
        if (pondReach(*this, (float)x, (float)z, p) < 1.0f && ground < p.level) wt = std::max(wt, (int)p.level);
        float tarn;
        cirqueCut(*this, (float)x, (float)z, tarn);
        if (ground < tarn) wt = std::max(wt, (int)tarn);
    }
    River r = river((float)x, (float)z);
    if (r.d < r.hw + 31 + (r.damH > 0 && r.fallD < 0 ? 50 : 0) && r.hw >= 1.0f && ground < (int)r.level) wt = std::max(wt, (int)r.level);  // (a dammed lake spreads wider)
    else if (r.d < r.hw && r.hw >= 0.5f && r.hw < 4.0f && ground >= (int)r.level && ground > SEA) {
        // a creek in its hillside swale runs above the valley's level: water in its bed, a block or two deep but
        // under the banks on either side
        float bx = (float)x + 0.5f + r.nx * (r.hw - r.d + 1.5f), bz = (float)z + 0.5f + r.nz * (r.hw - r.d + 1.5f);
        float ox = (float)x + 0.5f - r.nx * (r.hw + r.d + 1.5f), oz = (float)z + 0.5f - r.nz * (r.hw + r.d + 1.5f);
        int bank = (int)std::floor(std::min(height(bx, bz), height(ox, oz)));
        int lvlW = std::min(bank - 1, ground + 1 + (r.hw > 1.0f ? 1 : 0) + (r.hw > 2.5f ? 1 : 0));
        if (lvlW > ground) wt = std::max(wt, lvlW);
    }
    return wt;
}

// ---------------- climate and biomes ----------------
// Temperature and moisture vary over a few kilometres; temperature also falls with height. Both are held at
// temperate values around the start and released with distance.
// Where the rain comes from: wet near the sea, drier deep inside a continent, and dry in the shadow behind a
// mountain range (the prevailing wind blows from the west, swinging a little by region). Worked out on a
// 256-block grid and blended between nodes (it changes over kilometres, and each node looks a long way round).
struct WetNode { float wet, sea; };
static WetNode wetNode(const Gen& g, int ix, int iz) {
    const float G = 256.0f;
    float x = ix * G, z = iz * G, ws = g.k.world_scale * 2;  // (radii tuned at half scale)
    static const float R[3] = {700, 1800, 4000}, W[3] = {1.0f, 0.7f, 0.45f};
    float sea = 0, tot = 0;
    for (int ri = 0; ri < 3; ri++)
        for (int a = 0; a < 8; a++) {
            float an = a * 0.785398f + ri * 0.39f;
            float r = R[ri] * ws;
            if (g.landBase(x + std::cos(an) * r, z + std::sin(an) * r) < 0) sea += W[ri];
            tot += W[ri];
        }
    sea /= tot;
    if (g.landBase(x, z) < 0) sea = std::max(sea, 0.8f);
    // rain shadow: high ground upwind
    float wa = (vnoise(x / 40000.0f, z / 40000.0f, g.seed + 251) - 0.5f) * 1.6f;  // wind from the west, +-45 degrees
    float wx = -std::cos(wa), wz = -std::sin(wa);
    auto relief = [&](float px, float pz) { return std::max(0.0f, g.landBase(px, pz)) + g.tect(px, pz).uplift * g.k.mount_height; };
    float here = relief(x, z), shadow = 0;
    static const float D[4] = {500, 1100, 1900, 3000};
    for (int i = 0; i < 4; i++) {
        float up = relief(x + wx * D[i] * ws, z + wz * D[i] * ws);
        shadow = std::max(shadow, smoothstepf(80, 380, up - here) * (1 - i * 0.15f));
    }
    return {sea * 0.9f - shadow * 0.55f, sea};
}
// (also gives how much sea lies around, 0 deep inland .. 1 open sea, in *seaOut)
static float wetAt(const Gen& g, float x, float z, float* seaOut = nullptr) {
    struct Slot { int ix = INT32_MIN, iz = 0; uint32_t key = 0; WetNode v{}; };
    static thread_local Slot cache[1024];
    // (far terrain in coarse cells reads every 4th node: the same nodes, so far and near agree; otherwise
    // nearly every coarse sample would compute fresh ones)
    const int st = tlLodCell >= 128 ? 4 : 1;
    const float G = 256.0f * st;
    float fx = x / G, fz = z / G;
    int ix = (int)std::floor(fx), iz = (int)std::floor(fz);
    fx -= ix; fz -= iz;
    WetNode v[4];
    for (int c = 0; c < 4; c++) {
        int nx = (ix + (c & 1)) * st, nz = (iz + (c >> 1)) * st;
        Slot& s = cache[((uint32_t)nx * 0x9E3779B1u ^ (uint32_t)nz * 0x85EBCA77u) >> 22];
        if (s.ix != nx || s.iz != nz || s.key != g.key()) { s.ix = nx; s.iz = nz; s.key = g.key(); s.v = wetNode(g, nx, nz); }
        v[c] = s.v;
    }
    // (plain bilinear: the smoothstep blend left the 256-block grid showing as soft squares)
    if (seaOut) *seaOut = lerpf(lerpf(v[0].sea, v[1].sea, fx), lerpf(v[2].sea, v[3].sea, fx), fz);
    return lerpf(lerpf(v[0].wet, v[1].wet, fx), lerpf(v[2].wet, v[3].wet, fx), fz);
}
static void climateAt(const Gen& g, float x, float z, float h, float& T, float& M) {
    const GenKnobs& K = g.k;
    x /= K.world_scale; z /= K.world_scale;
    // zone size varies by region, like the plates: in some regions the climate changes over a few kilometres,
    // in others one climate runs on and on (a slow noise blends a fine-grained and a broad version)
    auto zoned = [&](float s, float ox, float oz, uint32_t sd) {
        float big = fbm(x / s + ox, z / s + oz, sd, 3);
        if (K.clim_size_var <= 0) return big;
        float small = fbm(x / (s * 0.3f) - oz, z / (s * 0.3f) + ox, sd + 5, 3);
        float r = smoothstepf(0.38f, 0.62f, fbm(x / (s * 2.2f) + 9.1f, z / (s * 2.2f) - 4.4f, sd + 7, 2));
        return lerpf(big, small, r * std::min(1.0f, K.clim_size_var));
    };
    T = 0.58f + (zoned(K.temp_scale, 3.3f, -1.1f, g.seed + 201) - 0.5f) * K.temp_amp;
    M = 0.5f + (zoned(K.moist_scale, -7.0f, 2.0f, g.seed + 211) - 0.5f) * K.moist_amp * (1 - 0.5f * K.rain_geo);
    float sea = 0.5f;
    float wet = wetAt(g, x * K.world_scale, z * K.world_scale, &sea);  // (x, z were unscaled above)
    if (K.rain_geo > 0) M += (wet - 0.12f) * K.rain_geo;
    // the sea evens temperature out: coasts and islands mild, deep continental interiors hotter and colder
    // (the swing from the mean is squeezed near the sea and stretched far inland)
    if (K.ocean_temper > 0) {
        float inland = 1 - smoothstepf(0.05f, 0.55f, sea);
        float f = lerpf(0.62f, 1.3f, inland);
        // rare stretches of sea (a cold current, a hot shallow sea) do the opposite: coast and open water run to
        // extremes there
        float odd = smoothstepf(0.74f, 0.8f, vnoise(x / 30000.0f + 7.7f, z / 30000.0f - 2.4f, g.seed + 261));
        f = lerpf(f, 1.9f, odd * (1 - inland));
        T = 0.58f + (T - 0.58f) * lerpf(1.0f, f, std::min(1.0f, K.ocean_temper));
    }
    T -= std::max(0.0f, h - 80) / K.temp_lapse;
    // feathering: a wobble at a few scales so no threshold (biome, snow line, sea ice, desert edge) runs as a
    // clean wall; borders fray into tongues, outliers and interleaved patches instead
    {
        float rx = x * K.world_scale, rz = z * K.world_scale;
        T += (fbm(rx / 650.0f, rz / 650.0f, g.seed + 271, 3) - 0.5f) * 0.11f + (vnoise(rx / 38.0f, rz / 38.0f, g.seed + 272) - 0.5f) * 0.045f;
        M += (fbm(rx / 700.0f, rz / 700.0f, g.seed + 273, 3) - 0.5f) * 0.13f + (vnoise(rx / 42.0f, rz / 42.0f, g.seed + 274) - 0.5f) * 0.05f;
    }
}
static int disturbAt(const Gen& g, float x, float z);
// The biome at a point: picked by code, not a table. The climate (temperature and moisture, cooled with height),
// the height zone, then overlays in order: ocean floor by depth and warmth, the nival and alpine zones, the
// mountain zone, volcanic ground, the coast, wetlands, the strange districts, and last the climate grid
// (polar, boreal, cool, temperate, warm, tropical, each split by moisture). Within a group the kind comes from a
// district: warped cells about a kilometre across, each with its own draw, so a region is one kind for a while.
// Each biome has a base (one of the first 15) whose ways it shares in the generator; see biomes.h.
int Gen::biome(float x, float z, float h) const {
    // Borders blend over about 8 blocks: each block reads the climate up to 4 blocks away in a random
    // direction, so near a border the two biomes interleave instead of meeting on a hard line.
    int xi = (int)std::floor(x), zi = (int)std::floor(z), hi = (int)std::floor(h);
    struct Slot { int x = INT32_MIN, z = 0, h = 0; uint32_t key = 0; int bi = 0; };
    static thread_local Slot cache[1024];
    Slot& sl = cache[(((uint32_t)xi * 0x9E3779B1u) ^ ((uint32_t)zi * 0x85EBCA77u) ^ ((uint32_t)hi * 0xC2B2AE3Du)) >> 22];
    if (sl.x == xi && sl.z == zi && sl.h == hi && sl.key == key()) return sl.bi;
    x += (rnd(xi, zi, seed + 221) - 0.5f) * 8.0f;
    z += (rnd(xi, zi, seed + 223) - 0.5f) * 8.0f;
    float T, M;
    climateAt(*this, x, z, h, T, M);
    const float Ts = T + std::max(0.0f, h - 80) / k.temp_lapse;  // the climate at the foot of the hills
    // height zone, jittered so the zones don't follow the contours exactly
    float hb = h + (vnoise(x / 70.0f, z / 70.0f, seed + 243) - 0.5f) * 50.0f;
    FormNode f = formAt(*this, x, z);
    // districts: warped cells, each with a uniform draw
    auto district = [&](float S, uint32_t sd) {
        float wx = x + (fbm(x / (S * 0.8f), z / (S * 0.8f), seed + sd + 1, 2) - 0.5f) * S * 1.1f;
        float wz = z + (fbm(x / (S * 0.8f) + 5.3f, z / (S * 0.8f), seed + sd + 2, 2) - 0.5f) * S * 1.1f;
        return rnd((int)std::floor(wx / S), (int)std::floor(wz / S), seed + sd);
    };
    // (sized so each biome reads as a place of its own from the air: about 3.5 km and 1.6 km districts)
    const float u = district(3500.0f, 4401), v = district(1600.0f, 4411);
    auto pick = [](float r, std::initializer_list<std::pair<int, float>> L) {
        float s = 0;
        for (auto& p : L) s += p.second;
        float t = r * s;
        for (auto& p : L) { if (t < p.second) return p.first; t -= p.second; }
        return L.begin()->first;
    };
    auto done = [&](int b) { sl.x = xi; sl.z = zi; sl.h = hi; sl.key = key(); sl.bi = b; return b; };
    auto on = [](bool c, float w) { return c ? w : 0.0f; };
    // ---- the sea floor
    if (h < SEA - 2) {
        float dep = SEA - h;
        if (Ts < 0.1f) return done(pick(u, {{BI_COLD_OCEAN, 1}, {BI_FROZEN_SEA, on(dep < 20, 1.5f)}, {BI_ICE_SHELF, on(Ts < 0.05f && dep < 40, 1)}, {BI_ICEBERG_SEA, 1}}));
        if (dep < 10) {
            if (Ts > 0.72f) return done(pick(v, {{BI_CORAL_REEF, 1.2f}, {BI_WARM_REEF, 1}, {BI_SEAGRASS_MEADOW, 1}, {BI_SANDBAR_SHOALS, 0.6f}, {BI_BLUE_HOLE_SEA, on(f.karst > 0.5f, 0.4f)}}));
            if (Ts > 0.45f) return done(pick(v, {{BI_SEAGRASS_MEADOW, 1}, {BI_SANDBAR_SHOALS, 0.8f}, {BI_ROCKY_INTERTIDAL, 0.7f}, {BI_SHALLOW_SEA, 1.5f}}));
            return done(pick(v, {{BI_KELP_FOREST, 1.2f}, {BI_ROCKY_INTERTIDAL, 0.8f}, {BI_SHALLOW_SEA, 1}}));
        }
        if (dep < 45) {
            if (Ts > 0.66f) return done(pick(v, {{BI_CORAL_REEF, 0.8f}, {BI_WARM_OCEAN, 2}, {BI_CONTINENTAL_SHELF, 1}}));
            if (Ts < 0.3f) return done(pick(v, {{BI_KELP_FOREST, 1}, {BI_COLD_OCEAN, 2}, {BI_CONTINENTAL_SHELF, 1}}));
            return done(pick(v, {{BI_CONTINENTAL_SHELF, 3}, {BI_KELP_FOREST, on(Ts < 0.5f, 0.7f)}, {BI_SEAGRASS_MEADOW, 0.5f}}));
        }
        if (dep < 100) return done(pick(u, {{BI_CONTINENTAL_SLOPE, 3}, {BI_SUBMARINE_CANYON, 1}, {BI_COLD_SEEP, 0.25f}}));
        if (f.volc > 0.55f) return done(pick(u, {{BI_MID_OCEAN_RIDGE, 2}, {BI_SEAMOUNT, 1}}));
        return done(pick(u, {{BI_ABYSSAL_PLAIN, 4}, {BI_NODULE_FIELD, 0.8f}, {BI_OCEAN_TRENCH, on(dep > 160, 1)}, {BI_SEAMOUNT, 0.4f},
                             {BI_COLD_SEEP, 0.25f}, {BI_WHALE_FALL_GROUNDS, 0.15f}}));
    }
    // ---- the nival zone: snow, ice and bare summits
    if (hb >= 470) {
        if (T < 0.22f) return done(pick(v, {{BI_SNOWY_PEAKS, 3}, {BI_GLACIER, on(M > 0.35f, 1.5f)}, {BI_SNOWFIELD, 1.2f}, {BI_CRYOCONITE, 0.3f},
                                            {BI_ICE_CAVE_VALLEY, on(M > 0.4f, 0.3f)}, {BI_NUNATAK, 0.5f}}));
        return done(pick(v, {{BI_ROCKY_PEAKS, 3}, {BI_SHATTERED_SUMMIT, 1.2f}, {BI_ACTIVE_VOLCANO, on(f.volc > 0.75f && f.age < 0.3f, 3)}}));
    }
    // ---- the alpine zone: above the trees
    if (hb >= 350) {
        if (M < 0.35f) return done(pick(v, {{BI_ROCKY_PEAKS, 2}, {BI_SCREE_ALPINE, 1.2f}, {BI_ROCK_GLACIER, on(T < 0.3f, 0.8f)}, {BI_SHATTERED_SUMMIT, 0.5f}}));
        if (Ts > 0.75f && M > 0.5f) return done(pick(v, {{BI_PARAMO, 3}, {BI_ALPINE, 1}}));
        if (hb < 395) return done(pick(v, {{BI_ALPINE, 2}, {BI_KRUMMHOLZ, 1.4f}, {BI_SUBALPINE_MEADOW, 1.4f}, {BI_SCREE_ALPINE, 0.4f}}));
        return done(pick(v, {{BI_ALPINE, 2.2f}, {BI_ALPINE_TUNDRA, on(T < 0.35f, 1.5f)}, {BI_SCREE_ALPINE, 0.7f}, {BI_ROCK_GLACIER, on(T < 0.25f, 0.4f)}}));
    }
    const float wd = weirdAt(*this, x, z);
    // ---- tepui summits
    if (h > SEA + 70 && tepuiLand(*this, x, z) > 70) return done(BI_TEPUI);
    // ---- sand seas: the dune sea biome where the land is dunes (the ergs in formsAdd, from the same ergAt)
    if (hb < SEA + 250 && h > SEA + 2 && ergAt(*this, f, x, z) > 0.5f)
        return done(pick(v, {{BI_DUNE_SEA, 5}, {BI_WHITE_SANDS, 0.5f}, {BI_RED_DESERT, 0.5f}, {BI_OASIS, on(v > 0.95f, 8)}}));
    // ---- the strange landforms' districts
    if (wd > 0.5f) {
        int wk = weirdKind(*this, x, z);
        if (wk == 0) {
            return done(M < 0.4f ? pick(v, {{BI_DESERT_MESAS, 1}, {BI_MESA_COUNTRY, 1.5f}, {BI_RAINBOW_HILLS, 0.5f}}) : BI_MESA_COUNTRY);
        }
        if (wk == 1) return done(BI_HOODOO_VALLEY);
        return done(Ts > 0.72f && M > 0.5f ? BI_KARST_JUNGLE : BI_KARST_TOWERS);
    }
    // ---- the mountain zone
    if (hb >= 220) {
        if (f.volc > 0.62f) return done(pick(v, {{BI_VOLCANIC_HIGHLAND, 3}, {BI_ACTIVE_VOLCANO, on(f.volc > 0.8f && f.age < 0.3f, 1)}, {BI_FUMAROLE_FIELD, 0.4f}}));
        if (T < 0.62f && M >= 0.3f) {
            if (Ts > 0.72f) return done(pick(u, {{BI_TROPICAL_HIGHLAND, 2}, {BI_BAMBOO_HIGHLAND, 1}, {BI_CLOUD_FOREST, on(M > 0.55f, 1.5f)}, {BI_FLOATING_ROCKS, 0.12f}}));
            if (T < 0.3f) return done(pick(u, {{BI_HIGHLAND, 1.5f}, {BI_COLD_MOUNTAIN_FOREST, 1.5f}, {BI_KRUMMHOLZ, on(hb > 300, 0.6f)}}));
            return done(pick(u, {{BI_HIGHLAND, 2}, {BI_TEMPERATE_HIGHLAND_FOREST, 1.4f}, {BI_OAK_PINE_HIGHLANDS, on(Ts > 0.55f, 1.2f)}, {BI_BONSAI_CLIFFS, 0.12f}, {BI_FLOATING_ROCKS, 0.08f}}));
        }
    }
    // ---- volcanic ground
    if (f.volc > 0.72f && v < 0.85f) {
        bool trop = Ts > 0.72f && M > 0.5f;
        return done(pick(v, {{BI_LAVA_FIELD, on(f.age < 0.25f, 1.5f)}, {BI_ASH_PLAINS, 1.2f}, {BI_CINDER_FIELD, 1}, {BI_BASALT_COLUMNS, 0.7f},
                             {BI_OBSIDIAN_FIELDS, 0.4f}, {BI_GEYSER_BASIN, 0.5f}, {BI_FUMAROLE_FIELD, 0.4f}, {BI_MUD_POT_FLATS, on(M > 0.45f, 0.5f)},
                             {BI_CALDERA_LAKE, 0.25f}, {BI_VOLCANIC_JUNGLE, on(trop, 3)}, {BI_VOLCANIC_ISLAND, on(f.sea > 0.6f && Ts > 0.6f, 2)}}));
    }
    // ---- the coast
    if (h <= SEA + 10 && f.sea > 0.4f && v < 0.75f) {
        if (Ts < 0.12f) return done(BI_POLAR_COAST);
        if (T >= 0.31f && M >= 0.3f) {  // a big river's mouth: estuary mud flats (mangroves in the tropics)
            River rv = river(x, z);
            if (rv.hw >= 2 && rv.d < rv.hw + 45) return done(Ts >= 0.8f && M > 0.5f ? BI_MANGROVE_DELTA : BI_ESTUARY_FLATS);
        }
        if (T < 0.31f) return done(pick(v, {{BI_COLD_KELP_COAST, 1}, {BI_COLD_COAST_HEATH, 1}, {BI_FJORDLAND, on(f.upl > 0.3f, 1.5f)}, {BI_SEA_STACK_COAST, 0.6f}}));
        if (M < 0.36f) return done(pick(v, {{BI_FOG_DESERT, 1.5f}, {BI_SKELETON_COAST, on(T > 0.45f, 1.5f)}, {BI_COASTAL_DUNES, 1}, {BI_BLACK_SANDS, on(f.volc > 0.3f, 1)}}));
        if (Ts >= 0.8f) return done(pick(v, {{BI_TROPICAL_COAST, 2}, {BI_PALM_GROVE, 1}, {BI_MANGROVE_DELTA, on(M > 0.5f, 1)}, {BI_TROPICAL_LAGOON, 0.8f}, {BI_CORAL_ATOLL, f.sea > 0.75f ? 1.5f : 0.6f}, {BI_ESTUARY_FLATS, 0.4f}}));
        if (Ts >= 0.66f) return done(pick(v, {{BI_WARM_COAST, 2}, {BI_LAGOON_COAST, 1}, {BI_MANGROVE, on(M > 0.55f, 1)}, {BI_ESTUARY_FLATS, 1}, {BI_SEA_STACK_COAST, 0.5f}, {BI_CORAL_ATOLL, on(f.sea > 0.8f, 0.5f)}}));
        return done(pick(v, {{BI_COASTAL_DUNES, 1.2f}, {BI_SALT_MARSH, on(M > 0.45f, 1)}, {BI_MACHAIR, on(T < 0.5f, 0.7f)}, {BI_TEMPERATE_CLIFFS, 0.8f},
                             {BI_SEA_STACK_COAST, 1.2f}, {BI_ESTUARY_FLATS, 1}}));
    }
    // ---- wetlands: low and very wet
    if (M >= 0.68f && hb < 70) {
        if (T < 0.13f) return done(pick(v, {{BI_WET_TUNDRA, 2}, {BI_THERMOKARST, 1}, {BI_FROZEN_BOG, 1}, {BI_PINGO_FIELD, 0.4f}}));
        if (T < 0.31f) return done(pick(v, {{BI_MUSKEG, 2}, {BI_STRING_BOG, 1}, {BI_COOL_FEN, 1}, {BI_BOREAL_FLOODPLAIN, 1}}));
        if (T < 0.66f) {
            if (u > 0.9f && M > 0.8f && T > 0.38f) return done(BI_GLOW_MUSHROOM_MARSH);
            if (T < 0.5f) return done(pick(v, {{BI_MARSH, 2.5f}, {BI_FEN, 1}, {BI_REED_BED, 1}, {BI_TEMPERATE_SWAMP, 1}, {BI_WET_MEADOW, 0.8f}}));
            return done(pick(v, {{BI_MARSH, 2}, {BI_CYPRESS_SWAMP, 1.2f}, {BI_BAYOU, 1}, {BI_REED_BED, 0.7f}, {BI_TEMPERATE_SWAMP, 0.6f}}));
        }
        if (M >= 0.9f && hb < 40) return done(pick(v, {{BI_FLOODED_FOREST, 1.3f}, {BI_TROPICAL_SWAMP, 1}, {BI_FLOODED_GRASSLAND, 0.7f}}));
    }
    // ---- rare and strange districts
    {
        float q = 9;
        Crater c = craterAt(*this, x, z, q);
        if (c.on && q < 1.4f) return done(M < 0.35f && T > 0.5f ? BI_GLASS_DESERT : BI_CRATER_FIELD);
        // the old mushroom districts
        if (T >= 0.38f && T < 0.66f && M >= 0.62f && hb < 220 && vnoise(x / 900.0f, z / 900.0f, seed + 241) > 0.62f) return done(BI_MUSHROOM);
        float rare = vnoise(x / 1300.0f, z / 1300.0f, seed + 4421);
        if (rare > 0.8f) {
            float r2 = district(2600.0f, 4431);
            bool dry = M < 0.35f, warm = T > 0.5f;
            int b = pick(r2, {{BI_ROCK_SPIKES, 0.2f}, {BI_PETRIFIED_FOREST, on(dry && warm, 1)}, {BI_CRYSTAL_FLATS, on(dry && warm, 0.6f)},
                              {BI_SINKHOLE_FOREST, on(f.karst > 0.5f && M > 0.5f && warm, 1.5f)}, {BI_FOSSIL_BADLANDS, on(dry && f.age > 0.5f, 1)},
                              {BI_TAR_PIT_PLAIN, on(f.age > 0.45f && M < 0.5f && warm, 1)}, {BI_REACTOR_VALLEY, on(f.age > 0.75f && dry, 0.6f)},
                              {BI_RAINBOW_HILLS, on(dry, 0.6f)}, {BI_GIANT_TREE_GROVE, on(M > 0.6f && T > 0.3f && T < 0.6f, 1.2f)},
                              {BI_BONSAI_CLIFFS, on(hb > 120, 0.5f)}, {BI_FLOATING_ROCKS, on(hb > 150 && M > 0.4f, 0.4f)}});
            if (b != BI_ROCK_SPIKES || rare > 0.87f) return done(b);
        }
    }
    // ---- the climate grid
    const bool low = hb < 60, hilly = hb >= 120;
    const float sandy = fbm(x / 1600.0f, z / 1600.0f, seed + 4441, 2);  // (a stand-in for sandy ground)
    if (T < 0.13f) {  // polar
        if (T < 0.04f && M > 0.3f && u < 0.35f) return done(BI_ICE_SHEET);
        if (M < 0.3f) return done(pick(u, {{BI_POLAR_DESERT, 2}, {BI_COLD_DUNES, 0.8f}, {BI_TUNDRA, 1}, {BI_ICE_SPIKES, on(T < 0.08f, 0.3f)}}));
        return done(pick(u, {{BI_TUNDRA, 3}, {BI_FROST_HEAVE, 1}, {BI_TUNDRA_STEPPE, on(M < 0.5f, 1)}, {BI_SHRUB_TUNDRA, on(T > 0.07f, 1.2f)},
                             {BI_GLACIER_FOREFIELD, on(hilly, 1)}, {BI_PINGO_FIELD, on(M > 0.5f, 0.6f)}, {BI_WET_TUNDRA, on(M > 0.55f, 0.8f)},
                             {BI_ICE_SPIKES, on(T < 0.08f, 0.25f)}}));
    }
    if (T < 0.31f) {  // boreal
        int dist = disturbAt(*this, x, z);
        if (dist == 1) return done(BI_BURNED_TAIGA);
        if (M < 0.3f) return done(pick(u, {{BI_COLD_DESERT, 1}, {BI_COOL_STEPPE, 1.3f}, {BI_COLD_CANYONLANDS, on(hilly, 1.2f)}, {BI_FROST_HOLLOW, 0.3f}}));
        if (dist == 5) return done(BI_OLD_TAIGA);
        float glac = glacAt(*this, f, x, z);
        return done(pick(u, {{BI_TAIGA, 3.5f}, {BI_SNOWY_TAIGA, on(T < 0.2f, 1.5f)}, {BI_LARCH_TAIGA, on(T < 0.24f, 1)}, {BI_LICHEN_WOODLAND, on(T < 0.19f && M < 0.5f, 0.9f)},
                             {BI_PERMAFROST_FOREST, on(T < 0.18f, 0.6f)}, {BI_SPRUCE_FIR, on(M > 0.5f, 1)}, {BI_OLD_TAIGA, 0.5f}, {BI_BOREAL_LAKES, on(M > 0.5f && !hilly, 0.8f)},
                             {BI_ESKER_FOREST, on(glac > 0.5f, 0.5f)}, {BI_BOREAL_KARST, on(f.karst > 0.5f, 1.5f)}, {BI_COOL_RAINFOREST, on(M > 0.72f && T > 0.22f && f.sea > 0.35f, 2)},
                             {BI_BIRCH_FOREST, on(T > 0.22f, 0.6f)}, {BI_FJORDLAND, on(f.sea > 0.5f && f.upl > 0.35f && h < 150, 1.5f)}}));
    }
    if (T < 0.66f) {  // cool and temperate (the old meadow, forest and heath)
        bool cool = T < 0.42f, mild = T > 0.55f;
        float glac = glacAt(*this, f, x, z);
        if (M < 0.33f) {
            if (M < 0.26f && mild) return done(pick(u, {{BI_SAGEBRUSH, 1.2f}, {BI_SEMI_DESERT, 1}, {BI_LOESS_HILLS, on(hilly, 0.8f)}, {BI_BADLANDS, 0.6f}, {BI_DUST_BOWL, 0.4f}, {BI_HEATH, 0.6f}}));
            if (M < 0.26f) return done(pick(u, {{BI_COOL_STEPPE, on(cool, 1.2f)}, {BI_STEPPE, 1.2f}, {BI_SHORTGRASS_PRAIRIE, 1}, {BI_HEATH, 1}, {BI_FROST_HOLLOW, on(cool, 0.3f)}, {BI_DUST_BOWL, 0.25f}}));
            return done(pick(u, {{BI_HEATH, 2.5f}, {BI_COOL_HEATH, on(cool, 1.2f)}, {BI_MOORLAND, on(cool || hilly, 1)}, {BI_PINE_BARRENS, on(sandy > 0.55f, 1.2f)},
                                 {BI_LIMESTONE_PAVEMENT, on(f.karst > 0.5f, 1.2f)}, {BI_SHORTGRASS_PRAIRIE, on(!cool, 0.6f)}}));
        }
        if (M < 0.46f) return done(pick(u, {{BI_MEADOW, 2.5f}, {BI_FLOWER_MEADOW, 1}, {BI_TALLGRASS_PRAIRIE, on(M > 0.4f && !hilly, 1.2f)}, {BI_HEDGEROW, on(!cool, 0.8f)},
                                            {BI_OAK_SAVANNA, on(mild, 1)}, {BI_WILD_ORCHARD, on(!cool, 0.5f)}, {BI_SUNFLOWER_PLAINS, on(mild && !hilly, 0.6f)},
                                            {BI_FAIRY_MEADOW, 0.25f}, {BI_CHALK_DOWNS, on(f.karst > 0.5f || hilly, 0.6f)}, {BI_ASPEN_PARKLAND, on(cool, 1.2f)},
                                            {BI_DRUMLIN_FIELD, on(glac > 0.5f, 1)}, {BI_ERRATIC_PLAIN, on(glac > 0.5f, 0.6f)}, {BI_RIVER_FLOODPLAIN, on(low, 0.7f)},
                                            {BI_FOOTHILLS, on(hilly, 2)}}));
        int dist = disturbAt(*this, x, z);
        if (dist == 5) return done(BI_OLD_FOREST);
        if (M > 0.82f && T < 0.5f && f.sea > 0.3f) return done(pick(u, {{BI_TEMPERATE_RAINFOREST, 2}, {BI_FERN_GULLY, 0.6f}, {BI_FOREST, 0.5f}}));
        if (mild && M > 0.6f && u > 0.75f) return done(pick(v, {{BI_LAUREL_FOREST, 1}, {BI_SUBTROPICAL_EVERGREEN, 1}}));
        return done(pick(u, {{BI_FOREST, 3}, {BI_MIXED_FOREST, 1.5f}, {BI_BIRCH_FOREST, on(cool, 1.5f)}, {BI_BEECH_FOREST, on(!cool, 1)}, {BI_MAPLE_FOREST, 1},
                             {BI_OLD_FOREST, 0.4f}, {BI_BLUEBELL_WOOD, on(!cool, 0.5f)}, {BI_COPPICE_WOOD, 0.4f}, {BI_RIPARIAN_WOODLAND, on(low, 0.8f)},
                             {BI_FERN_GULLY, on(M > 0.65f && hilly, 0.6f)}, {BI_TEMPERATE_RAINFOREST, on(M > 0.75f, 0.5f)}}));
    }
    if (T < 0.8f) {  // warm
        if (M < 0.3f) return done(pick(u, {{BI_DESERT, 3}, {BI_HAMADA, 1}, {BI_REG, 0.8f}, {BI_CACTUS_DESERT, 1.2f}, {BI_JOSHUA_SCRUB, on(hilly, 1)},
                                           {BI_SALT_FLAT, on(low, 0.6f)}, {BI_PLAYA, on(low, 0.5f)}, {BI_WADI, 0.5f}, {BI_RED_DESERT, 0.6f}, {BI_RED_ROCK, on(hilly, 0.8f)},
                                           {BI_CANYONLANDS, on(hilly, 0.8f)}, {BI_DESERT_CANYONS, on(hilly, 0.5f)}, {BI_SEMI_DESERT, on(M > 0.24f, 1.2f)},
                                           {BI_OASIS, on(v > 0.93f, 6)}, {BI_BLACK_SANDS, on(f.volc > 0.3f, 1)}, {BI_FOG_DESERT, on(f.sea > 0.3f, 1)}, {BI_SKELETON_COAST, on(f.sea > 0.35f, 0.8f)}}));
        if (M < 0.48f) return done(pick(u, {{BI_SAVANNA, 2.5f}, {BI_MEDITERRANEAN, 1.2f}, {BI_CHAPARRAL, 1}, {BI_CORK_OAK, 0.6f}, {BI_OLIVE_HILLS, on(hilly, 1)},
                                            {BI_LAVENDER_FIELDS, 0.5f}, {BI_WILD_VINES, on(hilly, 0.6f)}, {BI_JUNIPER_WOODLAND, on(hilly, 0.8f)},
                                            {BI_PINE_SAVANNA, on(sandy > 0.5f, 0.8f)}, {BI_WARM_STEPPE, on(M < 0.38f, 1)}, {BI_SUBTROPICAL_GRASSLAND, on(M > 0.4f, 1)},
                                            {BI_WARM_HEATH, on(sandy > 0.55f, 0.6f)}, {BI_THORNBUSH, on(M < 0.36f, 0.6f)}}));
        return done(pick(u, {{BI_WARM_FOREST, 3}, {BI_SUBTROPICAL_EVERGREEN, 1.2f}, {BI_LAUREL_FOREST, on(M > 0.6f, 1)}, {BI_BAMBOO_FOREST, 0.8f},
                             {BI_CLOUD_FOREST, on(hilly && M > 0.6f, 1.5f)}, {BI_WARM_FLOODPLAIN, on(low, 0.8f)}, {BI_TERRACED_HILLS, on(hilly, 0.5f)},
                             {BI_CYPRESS_SWAMP, on(low && M > 0.62f, 0.4f)}}));
    }
    // tropical
    if (M < 0.3f) return done(pick(u, {{BI_DESERT, 2}, {BI_HAMADA, 1}, {BI_REG, 1}, {BI_YARDANG_FIELD, 0.5f}, {BI_DESERT_BADLANDS, on(hilly, 0.8f)},
                                       {BI_WHITE_SANDS, 0.25f}, {BI_BLACK_SANDS, on(f.volc > 0.3f, 1.5f)}, {BI_FOG_DESERT, on(f.sea > 0.3f, 1)}, {BI_SKELETON_COAST, on(f.sea > 0.35f, 0.8f)}, {BI_SALT_LAKE, on(low, 0.6f)}, {BI_THORNBUSH, on(M > 0.24f, 1)},
                                       {BI_SEMI_DESERT, on(M > 0.22f, 1)}, {BI_OASIS, on(v > 0.93f, 6)}}));
    if (M < 0.48f) return done(pick(u, {{BI_SAVANNA, 2}, {BI_TREE_SAVANNA, 1.2f}, {BI_BAOBAB_SAVANNA, 0.8f}, {BI_TERMITE_PLAINS, 0.7f}, {BI_TROPICAL_GRASSLAND, 1},
                                        {BI_TROPICAL_DRY_FOREST, on(M > 0.4f, 1.2f)}, {BI_THORNBUSH, on(M < 0.38f, 0.8f)}}));
    return done(pick(u, {{BI_WARM_FOREST, 1.5f}, {BI_TROPICAL_RAINFOREST, on(M > 0.66f, 3)}, {BI_LOWLAND_JUNGLE, 1.5f}, {BI_MONSOON_FOREST, on(M < 0.62f, 1.5f)},
                         {BI_SPICE_FOREST, 0.5f}, {BI_KERANGAS, on(sandy > 0.58f, 0.8f)}, {BI_JUNGLE_RIVER, on(low, 0.8f)}, {BI_WATERFALL_GORGE, on(hilly, 0.6f)},
                         {BI_CENOTE_JUNGLE, on(f.karst > 0.5f, 1.5f)}, {BI_KARST_JUNGLE, on(f.karst > 0.5f, 0.8f)}, {BI_BAMBOO_FOREST, 0.5f}}));
}

void Gen::surfaceBlocks(int x, int z, int h, int slope, int water, BlockId& top, BlockId& sub, int& soil) const {
    bool under = water > h, shore = !under && (h <= SEA + 1 || [&] {
        River r = river((float)x, (float)z);
        return r.d < r.hw + 32 && h <= std::max((float)SEA, r.level) + 1;
    }());
    int bi = biome((float)x, (float)z, (float)h);
    soil = 3 + (int)(rnd(x, z, seed + 19) * 2);
    if (under) {
        top = sub = (biomeBase(bi) == BI_DESERT || vnoise(x / 6.0f, z / 6.0f, seed + 13) >= 0.45f) ? B_SAND : B_GRAVEL;
        if (biomeBase(bi) == BI_MARSH && vnoise(x / 9.0f, z / 9.0f, seed + 15) < 0.5f) top = sub = B_MUD;
    } else if (shore) {
        top = sub = (biomeBase(bi) == BI_DESERT || vnoise(x / 8.0f, z / 8.0f, seed + 17) >= 0.35f) ? B_SAND : B_GRAVEL;
        if (biomeBase(bi) == BI_MARSH) { top = B_MUD; sub = B_MUD; }
    } else if (h > 330 && [&] {
                   // snow: patchy, lying on ledges and in streaks down the faces, more of it higher up
                   float line = 430 + (vnoise(x / 90.0f, z / 90.0f, seed + 29) - 0.5f) * 90;
                   float c = smoothstepf(line - 90, line + 70, (float)h);
                   if (slope <= 1) return rnd(x, z, seed + 30) < c * 1.3f;
                   float streak = vnoise(x / 2.5f, z / 2.5f, seed + 31) * 0.5f + vnoise(x / 9.0f, z / 9.0f, seed + 32) * 0.5f;
                   return streak < c * (slope >= 6 ? 0.45f : 0.8f);
               }()) {
        top = B_SNOW; sub = rockAt(x, h - 1, z); soil = 1;
    } else if (slope >= 5 || (slope >= 3 && vnoise((0.8f * x + 0.6f * z) / 6.0f, (-0.6f * x + 0.8f * z) / 9.0f, seed + 1613) + (rnd(x, z, seed + 1615) - 0.5f) * 0.3f > 0.62f)) {
        // cliffs show the bedrock (a low step only here and there: grassed over elsewhere, so the little terrace
        // risers don't draw grey contour lines across the hills)
        top = sub = rockAt(x, h, z);
        soil = 0;
    } else if (slope <= 1 && h > SEA + 2 && [&] {
                   // salt flats: a white crust on the flattest, driest, saltiest ground (patchy at the edges)
                   float sl = saltAt(*this, (float)x, (float)z, (float)h);
                   return sl > 0.6f && rnd(x, z, seed + 386) < smoothstepf(0.6f, 0.75f, sl) * 1.2f;
               }()) {
        top = B_SALT; sub = B_SAND; soil = 2;
    } else if ([&] {
                   // deep in a canyon: bare rock, the soil thinning out on the way down
                   if (k.canyons <= 0) return false;
                   River r = river((float)x, (float)z);
                   if (r.hw < 0.5f) return false;
                   float lift = canyonLift(*this, (float)x, (float)z, std::max((float)h, r.level + 60), 9);
                   if (lift < 20 || r.d > r.hw + 20 + lift * 1.1f) return false;
                   float depth = (r.level + lift - h) / lift;  // 0 at the rim, 1 at the floor
                   // (bare on the floor by the channel and on the steeper steps; on the gentler benches only in
                   // patches, more of them deeper down: not one sheet of stone down a whole side)
                   if (r.d < r.hw + 12 && depth > 0.7f) return true;
                   float p = smoothstepf(0.35f, 0.95f, depth) * 0.5f + (slope >= 2 ? 0.35f : 0.0f);
                   return fbm(x / 23.0f, z / 23.0f, seed + 388, 2) - 0.5f + (rnd(x, z, seed + 382) - 0.5f) * 0.3f < p - 0.35f;
               }()) {
        // stone, with scree and gravel lying on it here and there
        float sc = fbm(x / 17.0f, z / 17.0f, seed + 389, 2) + (rnd(x, z, seed + 390) - 0.5f) * 0.2f;
        top = sc < 0.38f ? B_GRAVEL : sc < 0.46f ? B_COBBLE : rockAt(x, h, z);
        sub = rockAt(x, h - 1, z);
        soil = top == B_GRAVEL ? 1 : 0;
    } else if (float bare = bareAt(*this, (float)x, (float)z, (float)h); bare > 0
               // (even the barest ground is broken outcrops among turf, never one sheet: at most about 60% cover)
               && fbm(x / 21.0f, z / 21.0f, seed + 391, 2) + (rnd(x, z, seed + 383) - 0.5f) * 0.25f < 0.2f + 0.25f * bare
               && biomeBase(biome((float)x, (float)z, (float)h)) != BI_MARSH) {
        // thin soil: the local rock (limestone pavement, granite slabs, sandstone flats, slate), gravel and scree
        float kind = 0.6f * vnoise(x / 260.0f, z / 260.0f, seed + 384) + 0.4f * fbm(x / 55.0f, z / 55.0f, seed + 392, 2) + (vnoise(x / 13.0f, z / 13.0f, seed + 385) - 0.5f) * 0.2f;
        top = kind < 0.4f ? B_GRAVEL : kind < 0.47f ? B_COBBLE : kind < 0.6f ? B_LIMESTONE : rockAt(x, h, z);
        sub = top == B_GRAVEL ? B_GRAVEL : rockAt(x, h - 1, z);
        soil = top == B_GRAVEL ? 2 : 0;
    } else {
        const BiomeDef& d = biomeDef(bi);
        if (d.top == 0) { top = sub = rockAt(x, h, z); soil = 0; }
        else {
            top = d.top; sub = d.sub;
            if (d.soil >= 0) soil = d.soil + (biomeBase(bi) == BI_DESERT ? (int)(rnd(x, z, seed + 27) * 3) - 1 : 0);
            else soil = (int)(soilAt(*this, (float)x, (float)z, (float)h) + rnd(x, z, seed + 387));  // (the soil layer)
            if (top == B_GRASS && sub == B_DIRT) {
                // the soil texture: peat bogs, dark loam under lush grass, thin grass over sand, clay under the turf
                SoilTex st = soilTexAt(*this, (float)x, (float)z, (float)h);
                float jit = (rnd(x, z, seed + 388) - 0.5f) * 0.1f;  // (dithered edges)
                float T, M;
                climateAt(*this, (float)x, (float)z, (float)h, T, M);
                if (st.org + jit > 0.93f && M > 0.7f && slope <= 1) { top = B_PEAT; sub = B_PEAT; soil = std::max(soil, 5); }
                else if (st.sand + jit > 0.58f) { top = B_SANDY_GRASS; sub = B_SAND; }
                else if (st.org + jit > 0.68f && st.sand < 0.5f) top = B_LUSH_GRASS;
                if (st.clay + jit > 0.58f && top != B_PEAT) sub = B_CLAY;
            }
            if (top == B_GRASS && biomeBase(bi) != BI_MARSH) {
                float jit = (rnd(x, z, seed + 388) - 0.5f) * 0.1f, T, M;
                climateAt(*this, (float)x, (float)z, (float)h, T, M);
                // meadow mosaic: broad irregular swathes of sun-dried grass and of deep green sward, so open
                // country reads as a patchwork from above instead of one even green
                float wu = x + (vnoise(x / 70.0f, z / 70.0f, seed + 1631) - 0.5f) * 90, wv = z + (vnoise(x / 70.0f, z / 70.0f, seed + 1633) - 0.5f) * 90;
                float mq = 0.55f * vnoise(wu / 150.0f, wv / 110.0f, seed + 1635) + 0.3f * vnoise(wu / 47.0f, wv / 61.0f, seed + 1637) + 0.15f * vnoise(wu / 13.0f, wv / 13.0f, seed + 1639);
                mq = 0.5f + (mq - 0.5f) * 2.4f + jit;   // (smooth noise bunches at the middle: stretch it)
                float dry = 0.86f + 0.12f * smoothstepf(0.3f, 0.75f, M);   // (drier climates: more of it)
                if (mq > dry && slope <= 3) top = B_DRY_GRASS;
                else if (mq < 0.22f - 0.08f * smoothstepf(0.6f, 0.3f, M)) top = biomeBase(bi) == BI_HEATH ? B_SANDY_GRASS : B_LUSH_GRASS;  // (heath: thin sandy turf)
            }
            if (biomeBase(bi) == BI_MARSH && vnoise(x / 7.0f, z / 7.0f, seed + 33) < 0.45f) top = B_MUD;
            // the soil under the turf: grey-brown podzol under the northern conifers and heaths, black earth under
            // the prairies and steppes, loess on the loess hills, red terra rossa over Mediterranean limestone,
            // and a white caliche hardpan under the dry scrublands
            BlockId zs = 0;
            if (bi == BI_CHALK_DOWNS) { sub = B_CHALK; soil = std::min(soil, 2); }  // (thin turf on the chalk)
            switch (bi) {
                case BI_TAIGA: case BI_OLD_TAIGA: case BI_LARCH_TAIGA: case BI_SPRUCE_FIR: case BI_ESKER_FOREST: case BI_BOREAL_LAKES: case BI_PINE_BARRENS:
                case BI_HEATH: case BI_COOL_HEATH: case BI_MOORLAND: case BI_COLD_MOUNTAIN_FOREST: zs = B_PODZOL; break;
                case BI_TALLGRASS_PRAIRIE: case BI_SHORTGRASS_PRAIRIE: case BI_STEPPE: case BI_COOL_STEPPE: case BI_WARM_STEPPE: case BI_SUNFLOWER_PLAINS:
                case BI_ASPEN_PARKLAND: case BI_FLOWER_MEADOW: case BI_TUNDRA_STEPPE: zs = B_CHERNOZEM; break;
                case BI_LOESS_HILLS: case BI_DUST_BOWL: zs = B_LOESS; break;
                case BI_MEDITERRANEAN: case BI_OLIVE_HILLS: case BI_LAVENDER_FIELDS: case BI_LIMESTONE_PAVEMENT: case BI_CORK_OAK: case BI_WILD_VINES: zs = B_TERRA_ROSSA; break;
                case BI_SEMI_DESERT: case BI_SAGEBRUSH: case BI_JOSHUA_SCRUB: case BI_CHAPARRAL: case BI_CACTUS_DESERT: case BI_THORNBUSH: zs = B_CALICHE; break;
                default: break;
            }
            if (zs && (sub == B_DIRT || sub == B_LOAM || sub == B_SILT || sub == B_CLAY_SOIL || (zs == B_CALICHE && (sub == B_SAND || sub == B_GRAVEL)) || (zs == B_LOESS && sub != B_CLAY))) {
                sub = zs;
                if (zs == B_CALICHE) soil = std::min(soil, 2);
                if (zs == B_LOESS) soil = std::max(soil, 6);  // (loess lies deep)
            }
            if (biomeBase(bi) == BI_ROCKY_PEAKS || (biomeBase(bi) == BI_HIGHLAND && vnoise(x / 11.0f, z / 11.0f, seed + 35) < 0.2f)) top = B_GRAVEL;
        }
    }
    // glaciers: on cold high ground the snow has packed to ice, a few blocks deep (snow lies on the flats)
    if (!under && h > 200 && slope < 6) {
        float T, M;
        climateAt(*this, (float)x, (float)z, (float)h, T, M);
        if (T < -0.04f) {
            top = slope <= 1 ? B_SNOW : B_PACKED_ICE; sub = B_PACKED_ICE;
            soil = 3 + (int)(6 * smoothstepf(-0.04f, -0.25f, T));
        }
    }
}

// Disturbance and succession (as generated, nothing grows at runtime): in wooded country with dry seasons, burn
// scars a few hundred blocks across, each at its own stage: freshly burned (ash, no trees), grass coming back,
// shrubs, young forest; and elsewhere patches of old growth (bigger trees). 0 none, 1 burned, 2 grass, 3 shrub,
// 4 young forest, 5 old growth.
static int disturbAt(const Gen& g, float x, float z) {
    int cx = (int)std::floor(x / 420.0f), cz = (int)std::floor(z / 420.0f);
    float r = rnd(cx, cz, g.seed + 3301);
    if (r > 0.4f) return 0;
    float px = cx * 420.0f + 90 + rnd(cx, cz, g.seed + 3302) * 240, pz = cz * 420.0f + 90 + rnd(cx, cz, g.seed + 3303) * 240;
    float rad = 60 + 110 * rnd(cx, cz, g.seed + 3304);
    float d = std::hypot(x - px, z - pz) + (vnoise(x / 30.0f, z / 30.0f, g.seed + 3305) - 0.5f) * 60;
    if (d > rad) return 0;
    if (r < 0.12f) return 5;
    float T, M;
    climateAt(g, px, pz, 60, T, M);
    if (M > 0.62f || T < 0.25f) return 0;  // (wet or cold country seldom burns)
    return 1 + (int)(rnd(cx, cz, g.seed + 3306) * 4);
}
float Gen::treeChance(float x, float z, float h, BlockId& leaf) const {
    int bi = biome(x, z, h);
    float dens = std::min(1.0f, std::max(0.0f, (fbm(x / 120.0f, z / 120.0f, seed + 31, 3) - 0.38f) * 2.2f));
    float kn = vnoise(x / 70.0f, z / 70.0f, seed + 41);
    float mult = 1;
    leaf = kn < 0.55f ? B_LEAVES : B_BIRCH_LEAVES;
    const BiomeDef& d = biomeDef(bi);
    mult = d.trees;
    if (d.leaf) leaf = d.leaf;
    if (biomeBase(bi) == BI_MUSHROOM) dens = std::max(dens, 0.5f);
    if (h > 380) mult = 0;  // treeline
    {   // the vegetation bands: none on bare ground or grassland, scattered, then forest, then dense old forest
        float v = vegAt(*this, x, z, h);
        mult *= smoothstepf(0.4f, 0.62f, v) * (0.7f + 0.8f * smoothstepf(0.62f, 0.85f, v));
        if (biomeBase(bi) == BI_SAVANNA) { mult = std::max(mult, 0.16f); dens = std::max(dens, 0.6f); }  // (savanna: lone acacias scattered over the grass)
        dens = std::max(dens, 0.85f * smoothstepf(0.74f, 0.94f, v));
    }
    static const float STAGE[6] = {1, 0, 0.02f, 0.15f, 0.7f, 1.15f};
    if (mult > 0) mult *= STAGE[disturbAt(*this, x, z)];
    return std::min(1.0f, dens * mult);
}

// ---------------- bedrock ----------------
// Provinces a few kilometres across: granite; plain stone; sedimentary strata (sandstone, limestone, slate and
// stone in layers 6-14 thick that dip across the land, so a cliff shows bands); and rare basalt fields.
// The tectonic setting under a place decides its rock families (on a 64-block grid, cached): volcanic arcs lay
// down tuff, basalt and cinder beds; rifts flood basalt; old craton cores show banded iron and greenstone; old
// strata are cut by an unconformity (steeply tilted old beds planed off under flat younger ones).
static GeoNode geoNode(const Gen& g, int gx, int gz) {
    struct Slot { int gx = INT32_MIN, gz = 0; uint32_t key = 0; GeoNode n; };
    static thread_local Slot cache[256];
    Slot& sl = cache[(ghash(gx, gz, 87) >> 8) & 255];
    if (sl.gx == gx && sl.gz == gz && sl.key == g.key()) return sl.n;
    float x = gx * 64.0f, z = gz * 64.0f;
    Gen::Tect t = g.tect(x, z);
    float age = ageAt(g, x, z);
    GeoNode n{};
    n.setting = t.volcanic > 0.45f && t.rift < 0.4f ? 1 : t.rift > 0.45f ? 2 : (t.interior > 0.55f && age > 0.7f) ? 3 : 0;
    n.hgt = std::max((float)SEA, g.landBase(x, z)); n.age = age; n.upl = t.uplift;  // (not height: that reads the rock for sinkholes)
    float a = vnoise(x / 3000.0f, z / 3000.0f, g.seed + 321) * 6.2832f;
    n.dipx = std::cos(a) * 0.7f; n.dipz = std::sin(a) * 0.7f;
    sl.gx = gx; sl.gz = gz; sl.key = g.key(); sl.n = n;
    return n;
}
static RockColumn rockColumn(const Gen& g, int x, int z) {
    RockColumn r;
    {
        int jx = x + (int)((vnoise(x / 40.0f, z / 40.0f, g.seed + 323) - 0.5f) * 70), jz = z + (int)((vnoise(x / 40.0f + 4.4f, z / 40.0f, g.seed + 324) - 0.5f) * 70);
        GeoNode n = geoNode(g, fdiv(jx + 32, 64), fdiv(jz + 32, 64));
        r.setting = n.setting; r.dipx = n.dipx; r.dipz = n.dipz;
        r.uncY = n.age > 0.6f && n.upl < 0.2f ? n.hgt - 35 - 50 * vnoise(x / 300.0f, z / 300.0f, g.seed + 325) : -1e9f;
    }
    float p = fbm(x / 2400.0f + 11.0f, z / 2400.0f - 5.0f, g.seed + 301, 2);
    float v = fbm(x / 1800.0f - 3.0f, z / 1800.0f + 9.0f, g.seed + 307, 2);
    r.province = v > 0.7f ? 3 : p < 0.4f ? 0 : p < 0.56f ? 1 : 2;  // 0 granite, 1 stone, 2 strata, 3 basalt
    r.p = p; r.v = v; r.x = x; r.z = z;
    r.tilt = (fbm(x / 700.0f, z / 700.0f, g.seed + 311, 2) - 0.5f) * 140.0f;
    r.layerSeed = g.seed + 313;
    r.red = vnoise(x / 6000.0f, z / 6000.0f, g.seed + 3531) > 0.55f;  // (red beds: laid down in a hot dry age)
    return r;
}
static BlockId rockIn(const RockColumn& r, int y) {
    // near a contact between provinces the boundary leans with depth and interfingers, rather than standing
    // as a sheer wall under the ground
    int prov = r.province;
    if (std::fabs(r.p - 0.4f) < 0.05f || std::fabs(r.p - 0.56f) < 0.05f || std::fabs(r.v - 0.7f) < 0.05f) {
        float j = (vnoise3(r.x / 13.0f, y / 7.0f, r.z / 13.0f, r.layerSeed + 9) - 0.5f) * 0.05f + y * 0.00012f;
        float p = r.p + j, v = r.v - j;
        prov = v > 0.7f ? 3 : p < 0.4f ? 0 : p < 0.56f ? 1 : 2;
    }
    if (r.setting == 1 && prov != 0) {  // volcanic arc: andesite flows (the arc's own lava), welded tuff, dacite and rhyolite domes, basalt, cinder
        float yy = y + r.tilt * 0.3f;
        int L = (int)std::floor(yy / 8.0f);
        uint32_t hh = ghash(L, 17, r.layerSeed);
        int k = hh % 20;
        return k < 6 ? B_ANDESITE : k < 11 ? B_TUFF : k < 13 ? B_DACITE : k < 15 ? B_RHYOLITE : k < 17 ? B_BASALT : k < 19 ? B_SCORIA : B_OBSIDIAN;
    }
    if (r.setting == 2 && prov != 0) {  // rift: flood basalts, flow on flow, a sandstone or ash bed between
        int L = (int)std::floor((y + r.tilt * 0.15f) / 14.0f);
        int k = ghash(L, 19, r.layerSeed) % 20;
        return k < 15 ? B_BASALT : k < 18 ? B_SANDSTONE : B_TUFF;
    }
    if (r.setting == 3 && prov != 1 && prov != 3) {  // old craton core: banded iron in slate, greenstone belts
        float g2 = vnoise3(r.x / 260.0f, y / 120.0f, r.z / 260.0f, r.layerSeed + 21);
        if (g2 > 0.6f) { int k = ghash((int)std::floor((y + r.tilt) / 9.0f), 23, r.layerSeed) % 6; return k < 3 ? B_SCHIST : k < 5 ? B_SERPENTINITE : B_PERIDOTITE; }  // (greenstone: schist, serpentinite, slivers of mantle peridotite)
        if (g2 < 0.4f) {  // banded iron formation: red jasper-hematite and black magnetite in thin bands
            int L = (int)std::floor((y + r.x * r.dipx * 0.3f + r.z * r.dipz * 0.3f) / 2.0f);
            int k = ghash(L, 29, r.layerSeed) % 100;
            return k < 30 ? B_MAGNETITE : k < 72 ? B_BANDED_IRON : k < 80 ? B_JASPER : B_SLATE;
        }
    }
    switch (prov) {
    case 0: {
        // pegmatite dikes cutting the granite (thin sheets, coarse crystals), and diorite toward the margins
        float dk = vnoise3((r.x * 0.8f + y * 0.3f) / 22.0f, y / 60.0f, (r.z * 0.8f - y * 0.2f) / 22.0f, r.layerSeed + 51);
        if (std::fabs(dk - 0.5f) < 0.012f) return B_PEGMATITE;
        if (r.p > 0.36f && vnoise3(r.x / 90.0f, y / 90.0f, r.z / 90.0f, r.layerSeed + 53) > 0.55f) return B_DIORITE;
        return B_GRANITE;
    }
    case 1: return B_STONE;
    case 3: return B_BASALT;
    default: {
        if (y < r.uncY) {  // under the unconformity: older beds tilted steeply, planed off at the old surface
            float yy = y + r.x * r.dipx + r.z * r.dipz;
            int L = (int)std::floor(yy / 7.0f);
            static const BlockId OLD[4] = {B_SLATE, B_SANDSTONE, B_SLATE, B_LIMESTONE};
            return OLD[ghash(L, 31, r.layerSeed) % 4];
        }
        if (y >= (int)r.uncY - 1 && y <= (int)r.uncY + 1 && r.uncY > -1e8f) return B_CONGLOMERATE;  // (the basal conglomerate)
        // layer boundaries every 6-14 blocks along the dipping bedding
        float yy = y + r.tilt;
        int L = (int)std::floor(yy / 10.0f);
        float frac = yy / 10.0f - L;
        float cut = 0.3f + 0.4f * ((ghash(L, 7, r.layerSeed) & 255) / 255.0f);  // uneven layer thicknesses
        int layer = L * 2 + (frac > cut);
        // (each basin its own sea: chalk seas in some, muddy shelves in others)
        static const BlockId KINDS[3][7] = {{B_SANDSTONE, B_LIMESTONE, B_SHALE, B_SLATE, B_STONE, B_LIMESTONE, B_SHALE},
                                            {B_SANDSTONE, B_MUDSTONE, B_SILTSTONE, B_SHALE, B_MARL, B_LIMESTONE, B_MUDSTONE},
                                            {B_CHALK, B_CHALK, B_MARL, B_CHALK, B_LIMESTONE, B_SHALE, B_CHALK}};
        float basin = vnoise(r.x / 3000.0f, r.z / 3000.0f, r.layerSeed + 57);
        int bk = basin < 0.42f ? 0 : basin < 0.66f ? 1 : 2;
        uint32_t lh = ghash(layer, 3, r.layerSeed);
        if (lh % 19 == 4) return B_CONGLOMERATE;  // (now and then a pebble bed: an old river channel)
        if (lh % 23 == 0 && frac > cut && frac < cut + 0.15f) return y > -40 ? B_LIGNITE : y < -260 || r.setting == 3 ? B_ANTHRACITE : B_COAL_ORE;  // (a thin coal seam on top of some beds: brown coal near the top, anthracite deep)
        if (lh % 29 == 7) return B_OIL_SHALE;  // (a bed of oil shale)
        if (lh % 31 == 11 && bk != 2) return B_COQUINA;  // (a shell bank)
        if (lh % 13 == 1 && rnd3(r.x, y, r.z, r.layerSeed + 41) < 0.06f) return B_FOSSIL;  // (fossil beds: shells and bones through some layers)
        BlockId k = KINDS[bk][lh % 7];
        if (k == B_SANDSTONE) {
            // red beds, and cross-bedding: thin laminae slanting across each bed (old dunes and river bars)
            BlockId other = r.red ? B_SANDSTONE : B_RED_SANDSTONE;
            if (r.red) k = B_RED_SANDSTONE;
            float a = ((lh >> 8) & 255) / 255.0f * 6.2832f;
            float lam = (r.x * std::cos(a) + r.z * std::sin(a)) * 0.5f + yy * 1.3f;
            if (lam - 4 * std::floor(lam / 4) < (r.red ? 1.0f : 0.6f)) k = other;
        } else if (k == B_LIMESTONE || k == B_CHALK) {
            float c = rnd3(r.x, y, r.z, r.layerSeed + 43);
            if (c < (k == B_CHALK ? 0.02f : 0.006f)) return B_FLINT_BAND;  // (flint nodules: thick in the chalk)
            if (c < 0.009f) return B_CHERT;                                // (chert lenses)
        } else if (k == B_SLATE || k == B_SHALE) {
            float c = rnd3(r.x, y, r.z, r.layerSeed + 44);
            if (c < 0.003f) return B_SEPTARIAN;      // (septarian concretions)
            if (c < 0.007f) return B_BOG_IRON;       // (ironstone nodules)
        }
        return k;
    }
    }
}
BlockId Gen::rockAt(int x, int y, int z) const { return rockIn(rockColumn(*this, x, z), y); }

// ---------------- deep rock bands ----------------
// Under the named rock of the surface provinces (band 0, the skin) the crust goes down in bands, each 200-300
// blocks thick: deep layered sediments, then metamorphic rock (slate, schist, marble), then gneiss and granite,
// then gabbro and basalt with serpentinite at the bottom. Every band's thickness varies on its own across the
// land (one can be thick where the next is thin), and all are thinner where the ground is old and worn, so the
// deep rock comes closer to the surface there, and thicker on young ground. The stack rides up under mountain
// belts. Which rock a band is varies across the land too, from a short list for its depth (consecutive lists
// share no rock, so two bands never merge into one). Contacts between bands are warped and dithered.
static const int NBAND = 20;
static const BlockId BAND_LAYERED = 0;  // (a band of bedded sediments: sandstone, slate, limestone, stone)
static const BlockId BAND_ROCKS[][3] = {  // (the middle one is the most common)
    {0, 0, 0},                                    // 0: the skin (the provinces)
    {B_SANDSTONE, BAND_LAYERED, B_STONE},         // 1
    {B_SLATE, B_LIMESTONE, B_SLATE},              // 2
    {B_QUARTZITE, B_SCHIST, B_GNEISS},            // 3 (quartzite: the sandstone baked hard)
    {B_SLATE, B_STONE, B_GRANITE},                // 4
    {B_MARBLE, B_SCHIST, B_GNEISS},               // 5
    {B_GRANITE, B_DIORITE, B_GABBRO},             // 6
    {B_SCHIST, B_GNEISS, B_MARBLE},               // 7
    {B_GRANITE, B_GABBRO, B_BASALT},              // 8
    {B_SCHIST, B_GNEISS, B_SERPENTINITE},         // 9
    {B_GRANITE, B_GABBRO, B_BASALT},              // 10
    {B_GNEISS, B_SERPENTINITE, B_SCHIST},         // 11
    {B_BASALT, B_GABBRO, B_GRANITE},              // 12
    {B_SERPENTINITE, B_PERIDOTITE, B_SERPENTINITE},  // 13 (the mantle's peridotite, half turned to serpentinite)
    {B_GABBRO, B_BASALT, B_GABBRO},               // 14 (and on down, alternating with 13)
};
static int bandList(int j) { return j <= 14 ? j : 13 + ((j - 13) & 1); }
struct BandNode { float bot[NBAND], kv[NBAND], lean; };
// (on a 32-block grid, cached: the fields under it are slow, and interpolated between nodes)
static const BandNode& bandNode(const Gen& g, int gx, int gz) {
    struct Slot { int gx = INT32_MIN, gz = 0; uint32_t key = 0; BandNode n; };
    static thread_local Slot cache[1024];
    Slot& sl = cache[(ghash(gx, gz, 77) >> 8) & 1023];
    if (sl.gx == gx && sl.gz == gz && sl.key == g.key()) return sl.n;
    sl.gx = gx; sl.gz = gz; sl.key = g.key();
    float x = gx * 32.0f, z = gz * 32.0f;
    float wear = 0.5f * ageAt(g, x, z) + 0.5f * erosionAt(g, x, z);  // (0 young and fresh .. 1 old and worn)
    float upl = upliftAt(g, x, z);
    // (the whole stack dips: gently under old plains, steeply where the crust is pushed up)
    float ref = 20 + 0.45f * upl * g.k.mount_height + (fbm(x / 1100.0f, z / 1100.0f, g.seed + 881, 2) - 0.5f) * (160 + 560 * upl);
    // (contacts between the rocks of a band lean, by a regional angle)
    sl.n.lean = (vnoise(x / 3000.0f, z / 3000.0f, g.seed + 883) - 0.5f) * 2 * (0.0007f + 0.0022f * upl);
    // folds: where the crust is squeezed (mountain belts) the whole stack buckles into anticlines and synclines,
    // trains of them along a regional axis, a few hundred blocks apart, the axis plunging and wandering
    {   // (two fold trends at a fixed angle each, blended region by region: smooth, long arches, never a comb)
        float a1 = rnd(3, 5, g.seed + 891) * 3.14159f, a2 = a1 + 1.2f;
        auto fold = [&](float a, uint32_t sd) {
            float c = std::cos(a), sn = std::sin(a);
            float u = x * c + z * sn, v = -x * sn + z * c;
            return (vnoise(u / 260.0f, v / 1400.0f, sd) - 0.5f) * 2;  // (across the axis ~500 per arch; along it ~3000)
        };
        float w = smoothstepf(0.35f, 0.65f, vnoise(x / 5000.0f, z / 5000.0f, g.seed + 894));
        float f = lerpf(fold(a1, g.seed + 892), fold(a2, g.seed + 893), w);
        float amp = 25 + 210 * smoothstepf(0.15f, 0.7f, upl);
        ref += amp * f;
    }
    float y = ref;
    for (int j = 0; j < NBAND; j++) {
        float n = clampf((vnoise(x / 1400.0f + j * 3.1f, z / 1400.0f, g.seed + 820 + j * 5) - 0.5f) * 2.2f + 0.5f, 0, 1);
        float t = 200 + 100 * clampf(0.5f * (1 - wear) + 0.5f * n, 0, 1);
        y -= t;
        sl.n.bot[j] = y;
        sl.n.kv[j] = clampf((vnoise(x / 2600.0f, z / 2600.0f + j * 2.7f, g.seed + 850 + j * 5) - 0.5f) * 2.2f + 0.5f, 0, 0.999f);
    }
    return sl.n;
}
struct RockBands { float bot[NBAND], kv[NBAND], lean; };
static void rockBands(const Gen& g, int x, int z, int h, RockBands& rb) {
    int gx = fdiv(x, 32), gz = fdiv(z, 32);
    float fx = (x - gx * 32) / 32.0f, fz = (z - gz * 32) / 32.0f;
    const BandNode &a = bandNode(g, gx, gz), &b = bandNode(g, gx + 1, gz), &c = bandNode(g, gx, gz + 1), &d = bandNode(g, gx + 1, gz + 1);
    for (int j = 0; j < NBAND; j++) {
        rb.bot[j] = (a.bot[j] * (1 - fx) + b.bot[j] * fx) * (1 - fz) + (c.bot[j] * (1 - fx) + d.bot[j] * fx) * fz;
        rb.kv[j] = (a.kv[j] * (1 - fx) + b.kv[j] * fx) * (1 - fz) + (c.kv[j] * (1 - fx) + d.kv[j] * fx) * fz;
    }
    rb.lean = (a.lean * (1 - fx) + b.lean * fx) * (1 - fz) + (c.lean * (1 - fx) + d.lean * fx) * fz;
    rb.bot[0] = std::min(rb.bot[0], (float)(h - 30));  // (always some skin under the ground)
    for (int j = 1; j < NBAND; j++) rb.bot[j] = std::min(rb.bot[j], rb.bot[j - 1] - 120);
}
static int bandIndex(const RockBands& rb, float y) {
    int j = 0;
    while (j < NBAND - 1 && y < rb.bot[j]) j++;
    return j;
}
// the band a block is in, its contacts warped and dithered
static int bandAt(const Gen& g, const RockBands& rb, int x, int y, int z) {
    int j = bandIndex(rb, (float)y);
    float near = std::min(std::fabs(y - rb.bot[j]), j ? std::fabs(y - rb.bot[j - 1]) : 1e9f);
    if (near < 9) {
        float e = (vnoise3(x / 13.0f, y / 7.0f, z / 13.0f, g.seed + 871) - 0.5f) * 16 + (rnd3(x, y, z, g.seed + 872) - 0.5f) * 5;
        j = bandIndex(rb, y + e);
    }
    return j;
}
// Intrusions: plutons of granite (a quarter of them gabbro) a few hundred blocks across, risen into the bands
// and cooled there, in cells of 1500 blocks (more under mountain belts and volcanic arcs). Their edges are ragged;
// the outer rind carries pegmatite pods (feldspar, clear quartz, mica, spodumene, tin, uraninite); around them,
// carbonate rock is cooked into skarn (garnet, magnetite, copper, scheelite) and other rock is shot with quartz
// veins carrying tin and tungsten.
struct Pluton { float x, y, z, R, Rv; BlockId rock; bool on; };
static constexpr int PLU_C = 1500;
static Pluton plutonCell(const Gen& g, int i, int j) {
    struct Slot { int i = INT32_MIN, j = 0; uint32_t key = 0; Pluton p; };
    static thread_local Slot cache[32];
    Slot& sl = cache[(ghash(i, j, 81) >> 8) & 31];
    if (sl.i == i && sl.j == j && sl.key == g.key()) return sl.p;
    Pluton p{};
    float px = (i + 0.25f + 0.5f * rnd(i, j, g.seed + 2601)) * PLU_C, pz = (j + 0.25f + 0.5f * rnd(i, j, g.seed + 2602)) * PLU_C;
    Gen::Tect t = g.tect(px, pz);
    if (rnd(i, j, g.seed + 2603) < 0.3f + 0.35f * t.uplift + 0.3f * t.volcanic) {
        float h = g.height(px, pz);
        p.x = px; p.z = pz;
        p.R = 110 + 190 * rnd(i, j, g.seed + 2604);
        p.Rv = p.R * (0.5f + 0.4f * rnd(i, j, g.seed + 2605));
        p.y = std::max((float)YFLOOR + p.Rv + 60, std::min(h, (float)SEA) - 250 - 1800 * rnd(i, j, g.seed + 2606));
        p.rock = rnd(i, j, g.seed + 2607) < 0.25f ? B_GABBRO : B_GRANITE;
        p.on = true;
    }
    sl.i = i; sl.j = j; sl.key = g.key(); sl.p = p;
    return p;
}
static int plutonsNear(const Gen& g, int x0, int y0, int z0, int x1, int y1, int z1, Pluton* out, int maxN) {
    int n = 0;
    for (int i = fdiv(x0, PLU_C) - 1; i <= fdiv(x1, PLU_C) + 1; i++)
        for (int j = fdiv(z0, PLU_C) - 1; j <= fdiv(z1, PLU_C) + 1; j++) {
            Pluton p = plutonCell(g, i, j);
            if (!p.on || n >= maxN) continue;
            float m = 1.45f;  // (the ragged edge and the halo)
            if (p.x + p.R * m < x0 || p.x - p.R * m > x1 || p.z + p.R * m < z0 || p.z - p.R * m > z1 || p.y + p.Rv * m < y0 || p.y - p.Rv * m > y1) continue;
            out[n++] = p;
        }
    return n;
}
static BlockId plutonAt(const Gen& g, const Pluton* ps, int n, int x, int y, int z, BlockId host) {
    for (int i = 0; i < n; i++) {
        const Pluton& p = ps[i];
        float dx = (x + 0.5f - p.x) / p.R, dy = (y + 0.5f - p.y) / p.Rv, dz = (z + 0.5f - p.z) / p.R;
        float q0 = dx * dx + dy * dy + dz * dz;
        if (q0 > 1.45f * 1.45f) continue;
        float q = std::sqrt(q0) * (0.85f + 0.3f * vnoise3(x / 45.0f, y / 30.0f, z / 45.0f, g.seed + 2611)) + (rnd3(x, y, z, g.seed + 2612) - 0.5f) * 0.03f;
        if (q < 1) {
            if (q > 0.8f && p.rock == B_GRANITE && vnoise3(x / 8.0f, y / 6.0f, z / 8.0f, g.seed + 2613) > 0.76f) {  // pegmatite
                float r = rnd3(x, y, z, g.seed + 2614);
                return r < 0.4f ? B_FELDSPAR : r < 0.6f ? B_CLEAR_QUARTZ : r < 0.78f ? B_MICA : r < 0.88f ? B_SPODUMENE : r < 0.96f ? B_TIN_ORE : B_URANINITE;
            }
            return p.rock;
        }
        if (q < 1.14f && (host == B_LIMESTONE || host == B_MARBLE || host == B_DOLOSTONE)) {  // skarn
            float r = rnd3(x, y, z, g.seed + 2615);
            return r < 0.3f ? B_GARNET : r < 0.48f ? B_MAGNETITE : r < 0.6f ? B_COPPER_ORE : r < 0.66f ? B_SCHEELITE : B_MARBLE;
        }
        if (q < 1.24f && (host == B_SLATE || host == B_SHALE || host == B_SANDSTONE || host == B_RED_SANDSTONE || host == B_STONE || host == B_SCHIST)) return B_HORNFELS;  // (baked by the heat)
        if (q < 1.4f && isHostRock(host) && vnoise3(x / 5.0f, y / 14.0f, z / 5.0f, g.seed + 2616) > 0.82f) {  // vein swarm
            float r = rnd3(x, y, z, g.seed + 2617);
            return r < 0.8f ? B_QUARTZ : r < 0.9f ? B_TIN_ORE : B_WOLFRAMITE;
        }
    }
    return host;
}
// Black smokers: on deep sea floor along spreading ridges (and some volcanic seas), chimneys of sulfide ore a few
// to a dozen blocks tall in small fields, standing on a mound of the same.
static int smokerAt(const Gen& g, int x, int z, BlockId& core) {
    int cx = fdiv(x, 40), cz = fdiv(z, 40);
    if (rnd(cx, cz, g.seed + 2811) > 0.5f) return 0;
    float px = cx * 40 + 8 + rnd(cx, cz, g.seed + 2812) * 24, pz = cz * 40 + 8 + rnd(cx, cz, g.seed + 2813) * 24;
    float d = std::hypot(x + 0.5f - px, z + 0.5f - pz);
    if (d > 3.2f) return 0;
    Gen::Tect t = g.tect(cx * 40.0f, cz * 40.0f);
    if (rnd(cx, cz, g.seed + 2814) > 0.03f + 0.95f * smoothstepf(0.0f, 0.4f, t.rift) + 0.3f * t.volcanic) return 0;
    int H = 4 + (int)(rnd(cx, cz, g.seed + 2815) * 9);
    float r = rnd3(x, 0, z, g.seed + 2816);
    core = r < 0.4f ? B_SPHALERITE : r < 0.65f ? B_GALENA : r < 0.85f ? B_BASALT : B_NATIVE_COPPER;
    if (d < 1.1f) return H;
    if (d < 2.2f) return std::max(1, (int)(H * (0.55f - 0.15f * r)));
    return 1;  // (the mound)
}
// Underground rivers: winding water-cut tunnels at a level 50-130 under the ground (smoothed over the land, so
// they keep level and run on), wide and many in karst (the layered strata, where limestone dissolves), narrower
// and in some regions only elsewhere. The lower part carries water; above it an air gap to the arched roof.
// They cut through the caves on their level, so the cave systems connect along them.
struct RiverNode { float lvl, karst; };
static RiverNode riverNode(const Gen& g, int gx, int gz) {
    struct Slot { int gx = INT32_MIN, gz = 0; uint32_t key = 0; RiverNode n; };
    static thread_local Slot cache[256];
    Slot& sl = cache[(ghash(gx, gz, 83) >> 8) & 255];
    if (sl.gx == gx && sl.gz == gz && sl.key == g.key()) return sl.n;
    float x = gx * 64.0f, z = gz * 64.0f;
    float h = g.height(x, z);
    sl.n.lvl = h - 50 - 80 * vnoise(x / 900.0f, z / 900.0f, g.seed + 2701);
    sl.n.karst = rockColumn(g, (int)x, (int)z).province == 2 ? 1.0f : 0.0f;
    sl.gx = gx; sl.gz = gz; sl.key = g.key();
    return sl.n;
}
struct URiver { float lvl, t; bool on; };  // (per column: the water level and how far from the channel's middle 0..1)
static URiver uriverAt(const Gen& g, int x, int z, int h) {
    URiver r{0, 1, false};
    int gx = fdiv(x, 64), gz = fdiv(z, 64);
    float fx = (x - gx * 64) / 64.0f, fz = (z - gz * 64) / 64.0f;
    RiverNode a = riverNode(g, gx, gz), b = riverNode(g, gx + 1, gz), c = riverNode(g, gx, gz + 1), d = riverNode(g, gx + 1, gz + 1);
    float karst = lerpf(lerpf(a.karst, b.karst, fx), lerpf(c.karst, d.karst, fx), fz);
    float reg = smoothstepf(0.58f, 0.66f, vnoise(x / 1500.0f, z / 1500.0f, g.seed + 2702));
    float on = std::max(karst, reg);
    if (on <= 0) return r;
    float wx = x + (vnoise(x / 90.0f, z / 90.0f, g.seed + 2703) - 0.5f) * 50, wz = z + (vnoise(x / 90.0f + 3.1f, z / 90.0f, g.seed + 2704) - 0.5f) * 50;
    float n = vnoise(wx / 280.0f, wz / 280.0f, g.seed + 2705);
    float w = (0.009f + 0.012f * karst) * on;
    float t = std::fabs(n - 0.5f) / w;
    if (t >= 1) return r;
    r.lvl = std::floor(lerpf(lerpf(a.lvl, b.lvl, fx), lerpf(c.lvl, d.lvl, fx), fz));
    if (r.lvl > h - 14) return r;  // (keep under the ground)
    r.t = t; r.on = true;
    return r;
}
// the river tunnel at height y over a column: 0 rock, 1 air, 2 water
static int uriverCut(const URiver& r, int y) {
    if (!r.on) return 0;
    float c = 1 - r.t * r.t;
    float top = r.lvl + 1 + 6 * c, bot = r.lvl - 1 - 3 * c;
    if (y > top || y < bot) return 0;
    return y <= r.lvl ? 2 : 1;
}
// Faults: planes leaning 5-70 degrees off vertical (steep normal faults in rifts, low thrusts in mountain belts) and curving flatter with depth, in cells of 900 blocks (more where the plates grind: tect fault and uplift), a few hundred
// to 1600 blocks long and tapering out at their ends. The rock on one side is dropped or lifted 12-75 blocks, so
// the bands step across the fault; along the plane itself a zone of crushed rock and clay gouge with quartz veins
// (galena and gold in them deep down).
struct Fault { float px, pz, nx, nz, cot, lis, T, half; bool on; };
static constexpr int FAULT_C = 900;
static Fault faultCell(const Gen& g, int i, int j) {
    struct Slot { int i = INT32_MIN, j = 0; uint32_t key = 0; Fault f; };
    static thread_local Slot cache[64];
    Slot& sl = cache[(ghash(i, j, 79) >> 8) & 63];
    if (sl.i == i && sl.j == j && sl.key == g.key()) return sl.f;
    Fault f{};
    float px = (i + 0.2f + 0.6f * rnd(i, j, g.seed + 2501)) * FAULT_C, pz = (j + 0.2f + 0.6f * rnd(i, j, g.seed + 2502)) * FAULT_C;
    Gen::Tect t = g.tect(px, pz);
    float p = 0.3f + 0.45f * t.fault + 0.3f * t.uplift + 0.2f * t.rift;
    if (rnd(i, j, g.seed + 2503) < p) {
        float a = rnd(i, j, g.seed + 2504) * 3.14159f;
        f.px = px; f.pz = pz; f.nx = std::cos(a); f.nz = std::sin(a);
        // lean off vertical (cot of the dip): rifts ~60 deg normal faults, collision belts low 20-40 deg thrusts,
        // elsewhere 5-45 deg off vertical; never under 5 deg
        float r5 = rnd(i, j, g.seed + 2505), cot = 0.09f + 0.91f * r5 * r5;
        if (t.rift > 0.4f) cot = lerpf(cot, 0.45f + 0.3f * r5, std::min(1.f, (t.rift - 0.4f) * 2.5f));
        if (t.uplift > 0.45f && t.rift < 0.3f && rnd(i, j, g.seed + 2510) < 0.6f) cot = 1.2f + 1.5f * r5;
        f.cot = std::max(0.0875f, cot) * (rnd(i, j, g.seed + 2506) < 0.5f ? -1 : 1);
        f.lis = 0.0003f + 0.0005f * rnd(i, j, g.seed + 2512);  // (listric: the plane flattens with depth)
        f.T = (25 + 115 * rnd(i, j, g.seed + 2507)) * (rnd(i, j, g.seed + 2508) < 0.5f ? -1 : 1);
        f.half = 250 + 550 * rnd(i, j, g.seed + 2509);
        f.on = true;
    }
    sl.i = i; sl.j = j; sl.key = g.key(); sl.f = f;
    return f;
}
struct ColFaults { int n; float s0[6], k[6], q[6], T[6]; };  // (per column: the signed distance to each plane is s0 + k*y - q*min(y,0)^2)
static void colFaults(const Gen& g, int x, int z, ColFaults& cf) {
    cf.n = 0;
    int ci = fdiv(x, FAULT_C), cj = fdiv(z, FAULT_C);
    for (int i = ci - 1; i <= ci + 1; i++)
        for (int j = cj - 1; j <= cj + 1 && cf.n < 6; j++) {
            Fault f = faultCell(g, i, j);
            if (!f.on) continue;
            float dx = x + 0.5f - f.px, dz = z + 0.5f - f.pz;
            float u = std::fabs(-f.nz * dx + f.nx * dz);
            if (u >= f.half) continue;
            float taper = smoothstepf(f.half, f.half * 0.55f, u);
            cf.s0[cf.n] = dx * f.nx + dz * f.nz; cf.k[cf.n] = f.cot; cf.q[cf.n] = f.cot < 0 ? -f.lis : f.lis; cf.T[cf.n] = std::round(f.T * taper);
            cf.n++;
        }
}
static int faultShift(const ColFaults& cf, int y, float& nearest) {
    float sh = 0; nearest = 1e9f;
    for (int i = 0; i < cf.n; i++) {
        float ym = (float)std::min(y, 0), d = cf.s0[i] + cf.k[i] * y - cf.q[i] * ym * ym;
        // the throw dies out 450-850 blocks from the plane (drag), so a fault never ends in a wall where the 3x3
        // cell window stops seeing it
        float fade = smoothstepf(850.f, 450.f, std::fabs(d));
        if (d > 0) sh += cf.T[i] * fade;
        if (cf.T[i] != 0 && fade > 0) nearest = std::min(nearest, std::fabs(d));
    }
    return (int)std::lround(sh);
}
static BlockId faultGouge(const Gen& g, int x, int y, int z, int depth) {
    float r = rnd3(x, y, z, g.seed + 2511);
    float qz = 0.19f * (1 - 0.75f * smoothstepf(300, 1800, (float)depth));  // (quartz veining thins out deep down)
    if (r < 0.42f) return B_GRAVEL;
    if (r < 0.74f) return B_CLAY;
    if (r < 0.74f + qz) return B_QUARTZ;
    if (r < 0.93f) return depth > 600 ? B_SCHIST : B_CLAY;  // (deep: sheared rock, mylonite)
    if (depth > 300 && r < 0.965f) return B_GALENA;
    if (depth > 500) return B_GOLD_ORE;
    return B_QUARTZ;
}
// which rock band j is at this block: the contacts between one rock and the next lean (alternately one way and
// the other band by band), ragged, and dithered over a few blocks
static float bandKv(const Gen& g, const RockBands& rb, int j, int x, int y, int z) {
    float lean = (j & 1) ? rb.lean : -rb.lean;
    return rb.kv[j] + (y - rb.bot[j]) * lean + (vnoise3(x / 11.0f, y / 9.0f, z / 11.0f, g.seed + 861 + j * 3) - 0.5f) * 0.035f;  // (3D: blobby, no vertical comb)
}
static BlockId bandPick(int j, float kv) { return BAND_ROCKS[bandList(j)][std::min(2, std::max(0, (int)(kv * 3)))]; }
static const float BAND_DITHER = 0.014f;
static BlockId bandKind(const Gen& g, const RockBands& rb, int j, int x, int y, int z) {
    return bandPick(j, bandKv(g, rb, j, x, y, z) + (rnd3(x, y, z, g.seed + 862 + j) - 0.5f) * 2 * BAND_DITHER);
}
static BlockId bandRock(const Gen& g, const RockBands& rb, int j, const RockColumn& rc, int x, int y, int z) {
    BlockId k = bandKind(g, rb, j, x, y, z);
    if (k != BAND_LAYERED) return k;
    // bedded sediments, beds 12-28 thick along the dipping bedding
    float yy = y + rc.tilt * 0.6f + (vnoise3(x / 40.0f, y / 20.0f, z / 40.0f, g.seed + 873) - 0.5f) * 6;
    int L = (int)std::floor(yy / 20.0f);
    float cut = 0.3f + 0.4f * ((ghash(L, 9, g.seed + 874) & 255) / 255.0f);
    int layer = L * 2 + (yy / 20.0f - L > cut);
    static const BlockId KINDS[9] = {B_SANDSTONE, B_SHALE, B_LIMESTONE, B_STONE, B_SLATE, B_SANDSTONE, B_SHALE, B_LIMESTONE, B_CONGLOMERATE};
    return KINDS[ghash(layer, 5, g.seed + 875) % 9];
}
// ---------------- rock detail (round 2) ----------------
// Salt domes: in the sedimentary basins, columns of rock salt that rose through the beds from the deep salt, a cap
// of gypsum, calcite and sulfur over the top and oil trapped against their flanks. 2400-block cells.
struct SaltDome { bool on; float x, z, R, top; };
static SaltDome saltDomeCell(const Gen& g, int i, int j) {
    struct Slot { int i = INT32_MIN, j = 0; uint32_t key = 0; SaltDome d; };
    static thread_local Slot cache[32];
    Slot& sl = cache[(ghash(i, j, 97) >> 8) & 31];
    if (sl.i == i && sl.j == j && sl.key == g.key()) return sl.d;
    SaltDome d{};
    d.x = (i + 0.25f + 0.5f * rnd(i, j, g.seed + 3541)) * 2400; d.z = (j + 0.25f + 0.5f * rnd(i, j, g.seed + 3542)) * 2400;
    if (rnd(i, j, g.seed + 3543) < 0.22f && rockColumn(g, (int)d.x, (int)d.z).province == 2) {
        d.R = 60 + 80 * rnd(i, j, g.seed + 3544);
        d.top = std::min(g.height(d.x, d.z), (float)SEA + 40) - 40 - 90 * rnd(i, j, g.seed + 3545);
        d.on = true;
    }
    sl.i = i; sl.j = j; sl.key = g.key(); sl.d = d;
    return d;
}
// Crystal caves: deep in hot gypsum ground, a chamber crossed by selenite beams many blocks long. 3000-block cells.
struct CrystalCave { bool on; float x, y, z, R, Ry; int n; float ax[12], ay[12], az[12], bx[12], by[12], bz[12], br[12]; };
static const CrystalCave& crystalCell(const Gen& g, int i, int j) {
    struct Slot { int i = INT32_MIN, j = 0; uint32_t key = 0; CrystalCave c; };
    static thread_local Slot cache[16];
    Slot& sl = cache[(ghash(i, j, 99) >> 8) & 15];
    if (sl.i == i && sl.j == j && sl.key == g.key()) return sl.c;
    CrystalCave& c = sl.c;
    c = CrystalCave{};
    sl.i = i; sl.j = j; sl.key = g.key();
    if (rnd(i, j, g.seed + 3551) > 0.4f) return c;
    c.x = (i + 0.25f + 0.5f * rnd(i, j, g.seed + 3552)) * 3000; c.z = (j + 0.25f + 0.5f * rnd(i, j, g.seed + 3553)) * 3000;
    c.y = std::min(g.landBase(c.x, c.z), (float)SEA) - 250 - 350 * rnd(i, j, g.seed + 3554);
    c.R = 22 + 18 * rnd(i, j, g.seed + 3555); c.Ry = 12 + 8 * rnd(i, j, g.seed + 3556);
    c.n = 12;
    for (int k = 0; k < c.n; k++) {
        float a = rnd(i * 13 + k, j, g.seed + 3557) * 6.2832f, e = (rnd(i, j * 13 + k, g.seed + 3558) - 0.5f) * 0.9f;
        float L = (15 + 20 * rnd(i + k, j - k, g.seed + 3559)) * 0.5f;
        float ox = (rnd(i - k, j, g.seed + 3560) - 0.5f) * c.R, oy = (rnd(i, j - k, g.seed + 3561) - 0.6f) * c.Ry, oz = (rnd(i + 2 * k, j, g.seed + 3562) - 0.5f) * c.R;
        float dx = std::cos(a) * std::cos(e), dy = std::sin(e), dz = std::sin(a) * std::cos(e);
        c.ax[k] = c.x + ox - dx * L; c.ay[k] = c.y + oy - dy * L; c.az[k] = c.z + oz - dz * L;
        c.bx[k] = c.x + ox + dx * L; c.by[k] = c.y + oy + dy * L; c.bz[k] = c.z + oz + dz * L;
        c.br[k] = 0.8f + 0.9f * rnd(i + k, j + k, g.seed + 3563);
    }
    c.on = true;
    return c;
}
static BlockId crystalAt(const CrystalCave& c, int x, int y, int z) {
    float dx = (x + 0.5f - c.x) / c.R, dy = (y + 0.5f - c.y) / c.Ry, dz = (z + 0.5f - c.z) / c.R;
    float q = dx * dx + dy * dy + dz * dz;
    if (q > 1.35f) return 0;
    float px = x + 0.5f, py = y + 0.5f, pz = z + 0.5f;
    for (int k = 0; k < c.n; k++) {
        float ux = c.bx[k] - c.ax[k], uy = c.by[k] - c.ay[k], uz = c.bz[k] - c.az[k];
        float t = ((px - c.ax[k]) * ux + (py - c.ay[k]) * uy + (pz - c.az[k]) * uz) / (ux * ux + uy * uy + uz * uz);
        t = clampf(t, 0, 1);
        float ex = c.ax[k] + ux * t - px, ey = c.ay[k] + uy * t - py, ez = c.az[k] + uz * t - pz;
        if (ex * ex + ey * ey + ez * ez < c.br[k] * c.br[k]) return B_SELENITE;
    }
    if (q < 1) return B_AIR;
    return B_GYPSUM;  // (the walls)
}
// Natural reactors: very rare lenses of uranium ore in sandstone that once ran as a reactor (they glow). 9000 cells.
struct Reactor { bool on; float x, y, z; };
static Reactor reactorCell(const Gen& g, int i, int j) {
    Reactor r{};
    if (rnd(i, j, g.seed + 3571) > 0.5f) return r;
    r.x = (i + 0.3f + 0.4f * rnd(i, j, g.seed + 3572)) * 9000; r.z = (j + 0.3f + 0.4f * rnd(i, j, g.seed + 3573)) * 9000;
    r.y = std::min(g.landBase(r.x, r.z), (float)SEA) - 70 - 180 * rnd(i, j, g.seed + 3574);
    r.on = true;
    return r;
}
// Ophiolites: along the low thrust faults of old collision belts, a slice of ocean crust pushed up onto the land:
// serpentinite with chromite pods at the sole, gabbro, then pillow basalt (0: none here)
static BlockId ophioliteAt(const ColFaults& cf, int y, int x, int z, uint32_t sd) {
    for (int i = 0; i < cf.n; i++) {
        if (std::fabs(cf.k[i]) < 1.1f || cf.T[i] <= 0) continue;
        float ym = (float)std::min(y, 0), d = cf.s0[i] + cf.k[i] * y - cf.q[i] * ym * ym;
        if (d <= 0) continue;
        float perp = d / std::sqrt(1 + cf.k[i] * cf.k[i]);
        if (perp > 26) continue;
        float r = rnd3(x, y, z, sd);
        if (perp < 7) return r < 0.035f ? B_CHROMITE : B_SERPENTINITE;
        if (perp < 15) return B_GABBRO;
        return B_PILLOW_BASALT;
    }
    return 0;
}
// a whole section in one band of one rock? (for the deep fast path; 0 if not)
static BlockId uniformBand(const Gen& g, const Chunk& ch, int x0, int z0, int y0, int y1) {
    RockBands rb;
    ColFaults cf;
    float n0, n1;
    colFaults(g, x0, z0, cf);
    int s00 = faultShift(cf, y0, n0);
    rockBands(g, x0, z0, ch.col[0].ground, rb);
    int j = bandIndex(rb, y1 + s00 + 12.0f);
    if (j == 0) return 0;
    BlockId k = 0xFFFF;
    for (int z = 0; z < CS; z++)
        for (int x = 0; x < CS; x++) {
            colFaults(g, x0 + x, z0 + z, cf);
            int sa = faultShift(cf, y0, n0), sb = faultShift(cf, y1, n1);
            if (sa != sb || n0 < 32 || n1 < 32) return 0;  // (a fault through here)
            int ya = y0 + sa, yb = y1 + sa;
            rockBands(g, x0 + x, z0 + z, ch.col[z * CS + x].ground, rb);
            if (!(rb.bot[j] <= ya - 12 && rb.bot[j - 1] > yb + 12)) return 0;
            float ka = bandKv(g, rb, j, x0 + x, ya, z0 + z), kb = bandKv(g, rb, j, x0 + x, yb, z0 + z);  // (linear in y)
            float lo = std::min(ka, kb) - BAND_DITHER - 0.035f, hi = std::max(ka, kb) + BAND_DITHER + 0.035f;  // (the 3D wobble can swing either way between the ends)
            auto idx = [](float v) { return std::min(2, std::max(0, (int)(v * 3))); };
            BlockId b = bandPick(j, lo);
            if (b == BAND_LAYERED || idx(lo) != idx(hi) || (k != 0xFFFF && b != k)) return 0;
            k = b;
        }
    return k;
}

// Lumps: the bands are not solid masses. Bodies of other rock, sand, gravel, dirt and clay lie scattered
// through the rock in three sizes (large 20-40 across, medium 6-15, small 2-5), and the medium and small ones
// include sealed pockets: water, oil sand and gas in the upper layers, lava deep down. Loose stuff (sand,
// gravel, dirt, clay) and water thin out with depth; lava only deep.
static const int LUMP_CELL[3] = {72, 28, 12};
static const float LUMP_P[3] = {0.55f, 0.4f, 0.09f};
static const float LUMP_R0[3] = {10, 3, 1.0f}, LUMP_R1[3] = {20, 7.5f, 2.5f};
static BlockId lumpAt(const Gen& g, int x, int y, int z, int depth, int bj, BlockId host) {
    if (!isRock(host) || depth < 8) return host;
    for (int t = 0; t < 3; t++) {
        int C = LUMP_CELL[t];
        int cx = fdiv(x, C), cy = fdiv(y, C), cz = fdiv(z, C);
        uint32_t h = ghash3(cx, cy, cz, g.seed + 1951 + t * 13);
        if ((h & 1023) / 1023.0f > LUMP_P[t]) continue;
        float r = LUMP_R0[t] + (LUMP_R1[t] - LUMP_R0[t]) * (((h >> 10) & 255) / 255.0f);
        float room = C * 0.5f;
        r = std::min(r, room - 0.5f);
        float ox = cx * C + room + ((((h >> 18) & 15) / 15.0f) - 0.5f) * (C - 2 * r);
        float oy = cy * C + room + ((((h >> 22) & 15) / 15.0f) - 0.5f) * (C - 2 * r);
        float oz = cz * C + room + ((((h >> 26) & 15) / 15.0f) - 0.5f) * (C - 2 * r);
        float dx = (x + 0.5f - ox) / r, dy = (y + 0.5f - oy) / (r * 0.65f), dz = (z + 0.5f - oz) / (r * 0.9f);
        float rag = (vnoise3(x / (2.0f + r * 0.4f), y / (2.0f + r * 0.3f), z / (2.0f + r * 0.4f), g.seed + 1953 + t) - 0.5f) * 0.9f;
        if (dx * dx + dy * dy + dz * dz + rag >= 1.0f) continue;
        // what it is: picked by the lump, its depth and its band
        uint32_t m = ghash3(cx, cy, cz, g.seed + 1957 + t * 13);
        float q = (m & 1023) / 1023.0f;
        int cd = depth + (int)((y + 0.5f) - oy);  // (the depth of its centre: one lump, one stuff)
        bool shallow = cd < 700, mid = cd < 1500, deep = cd > 1800;
        auto otherRock = [&]() -> BlockId {
            int jj = std::max(1, std::min(NBAND - 1, bj + (((m >> 12) & 1) ? 1 : -1)));
            BlockId k = BAND_ROCKS[bandList(jj)][(m >> 14) % 3];
            return k == BAND_LAYERED ? B_SANDSTONE : k == host ? (host == B_STONE ? B_GRANITE : B_STONE) : k;
        };
        if (t == 0) {  // large: other rock mostly; sand, gravel and clay bodies in the upper layers; magma deep down
            if (cd > 2200 && q < 0.12f + 0.2f * smoothstepf(2200, 2900, (float)cd)) return lavaAt(g.seed, x, y, z);
            if (shallow && q < 0.14f) return B_GRAVEL;
            if (shallow && q < 0.24f) return B_SAND;
            if (shallow && q < 0.3f) return B_CLAY;
            return otherRock();
        }
        float pocket = t == 1 ? 0.2f : 0.3f, loose = t == 1 ? 0.35f : 0.45f;
        if (q < pocket) {  // a sealed pocket
            float u = q / pocket;
            if (deep) return u < 0.6f ? lavaAt(g.seed, x, y, z) : u < 0.85f ? B_CO2 : B_SOUR_GAS;
            if (shallow) return u < 0.5f ? B_WATER : u < 0.75f ? B_OIL_SAND : B_METHANE;
            if (mid) return u < 0.35f ? B_WATER : u < 0.55f ? B_OIL_SAND : u < 0.85f ? B_METHANE : B_CO2;
            return u < 0.3f ? lavaAt(g.seed, x, y, z) : u < 0.6f ? B_WATER : B_CO2;
        }
        if (q < loose && cd < 1400) {  // loose stuff, rarer with depth
            float u = (q - pocket) / (loose - pocket);
            if (u * 1400 < cd) return otherRock();
            return u < 0.4f ? B_GRAVEL : u < 0.7f ? B_SAND : u < 0.85f ? B_DIRT : B_CLAY;
        }
        return otherRock();
    }
    return host;
}
// Gem pockets: small clusters of crystals, each gem in the rock it forms in (ruby and lapis in marble, emerald in
// schist, aquamarine, topaz and tourmaline in pegmatite, agate and sapphire in basalt, jade in serpentinite and
// peridotite, opal in sandstone near the surface, turquoise in the weathered top of the porphyry volcanics).
// One pocket at most in each 10-block cell, a few blocks across, speckled through its host.
static BlockId gemAt(const Gen& g, int x, int y, int z, int depth, BlockId host) {
    float P;
    BlockId a, b = 0;
    switch (host) {
    case B_MARBLE: P = 0.05f; a = B_RUBY; b = B_LAPIS; break;
    case B_SCHIST: P = 0.03f; a = B_EMERALD; break;
    case B_PEGMATITE: P = 0.3f; a = B_AQUAMARINE; b = B_TOPAZ; break;
    case B_GRANITE: P = 0.004f; a = B_TOPAZ; b = B_TOURMALINE; break;
    case B_BASALT: P = 0.035f; a = B_AGATE; b = B_SAPPHIRE; break;
    case B_SERPENTINITE: case B_PERIDOTITE: P = 0.04f; a = B_JADE; break;
    case B_SANDSTONE: case B_RED_SANDSTONE: if (depth > 90) return host; P = 0.02f; a = B_OPAL; break;
    case B_ANDESITE: case B_DACITE: case B_RHYOLITE: if (depth > 150) return host; P = 0.06f; a = B_TURQUOISE; b = B_AGATE; break;
    default: return host;
    }
    const int C = 10;
    int cx = fdiv(x, C), cy = fdiv(y, C), cz = fdiv(z, C);
    uint32_t h = ghash3(cx, cy, cz, g.seed + 3971);
    if ((h & 1023) / 1024.0f >= P) return host;
    float ox = cx * C + 3 + (int)((h >> 10) & 3), oy = cy * C + 3 + (int)((h >> 12) & 3), oz = cz * C + 3 + (int)((h >> 14) & 3);  // (int: unsigned would wrap below zero)
    float r = 1.3f + ((h >> 16) & 7) * 0.15f;
    float dx = x + 0.5f - ox, dy = y + 0.5f - oy, dz = z + 0.5f - oz;
    if (dx * dx + dy * dy + dz * dz > r * r) return host;
    if (rnd3(x, y, z, g.seed + 3973) > 0.6f) return host;
    BlockId gem = b && ((h >> 20) & 3) == 0 ? b : a;
    if (host == B_PEGMATITE && ((h >> 22) & 3) == 1) gem = B_TOURMALINE;
    return gem;
}
// (could any lump reach this section? conservative)
static bool lumpsIn(const Gen& g, int x0, int y0, int z0) {
    int y1 = y0 + SH - 1;
    for (int t = 0; t < 3; t++) {
        int C = LUMP_CELL[t];
        for (int cy = fdiv(y0, C); cy <= fdiv(y1, C); cy++)
            for (int cz = fdiv(z0, C); cz <= fdiv(z0 + CS - 1, C); cz++)
                for (int cx = fdiv(x0, C); cx <= fdiv(x0 + CS - 1, C); cx++) {
                    uint32_t h = ghash3(cx, cy, cz, g.seed + 1951 + t * 13);
                    if ((h & 1023) / 1023.0f > LUMP_P[t]) continue;
                    // (its box, with room for the ragged edge, against the section's)
                    float r = std::min(LUMP_R0[t] + (LUMP_R1[t] - LUMP_R0[t]) * (((h >> 10) & 255) / 255.0f), C * 0.5f - 0.5f);
                    float room = C * 0.5f, m = r * 1.3f + 1;
                    float ox = cx * C + room + ((((h >> 18) & 15) / 15.0f) - 0.5f) * (C - 2 * r);
                    float oy = cy * C + room + ((((h >> 22) & 15) / 15.0f) - 0.5f) * (C - 2 * r);
                    float oz = cz * C + room + ((((h >> 26) & 15) / 15.0f) - 0.5f) * (C - 2 * r);
                    if (ox + m >= x0 && ox - m <= x0 + CS && oy + m >= y0 && oy - m <= y1 + 1 && oz + m >= z0 && oz - m <= z0 + CS) return true;
                }
    }
    return false;
}

// ---------------- ores ----------------
// Named deposits, each in the rock it belongs to and in a district of its own, following the design's ore spec
// (docs/design-master.md: ore generation, worldgen resource catalog). Districts are broad regions a few km
// across: coal basins and iron belts in the layered rock, tin uplands in granite, copper districts (more of
// them near volcanic ground), lead-zinc in the limestone. Within them:
//  - coal: continuous seams along the dipping bedding, 2-14 thick (most 2-5), patchy over hundreds of blocks,
//    fireclay (seat earth) right under each seam
//  - ironstone: red hematite beds 3-15 thick in the iron belts, dark magnetite lenses in parts of them
//  - flint: nodule bands in the limestone near the surface
//  - lead-zinc: sphalerite lenses along the limestone bedding, galena zones inside them
//  - tin: branching cassiterite lodes in granite with quartz selvages; barren quartz veins elsewhere
//  - copper: broad chalcopyrite stockworks (a zone of veinlets, rich at the core) under a green malachite cap;
//    native copper pockets and stringers in old basalt near the surface
// Placers (tin gravel in streams) and bog iron (marsh margins, seeps) are laid in the surface pass.
struct OreDist { float coal, tin, cu, fe, pbzn, mafic, gold, evap, alk, weather, coast, fuel, carb, kimb, volc; };
static OreDist oreDist(const Gen& g, float x, float z) {
    struct Slot { int cx = INT32_MIN, cz = 0; uint32_t key = 0; OreDist v; };
    static thread_local Slot cache[256];
    int cx = (int)std::floor(x / 64.0f), cz = (int)std::floor(z / 64.0f);
    Slot& s = cache[((uint32_t)cx * 0x9E3779B1u ^ (uint32_t)cz * 0x85EBCA77u) >> 24];
    if (s.cx == cx && s.cz == cz && s.key == g.key()) return s.v;
    float px = cx * 64 + 32.0f, pz = cz * 64 + 32.0f;
    float age = ageAt(g, px, pz), volc = volcAt(g, px, pz);
    OreDist d;
    d.coal = smoothstepf(0.48f, 0.64f, fbm(px / 4200.0f, pz / 3100.0f, g.seed + 1801, 2) + 0.15f * (age - 0.5f));
    d.fe = smoothstepf(0.47f, 0.64f, fbm(px / 3600.0f + 3.1f, pz / 4400.0f, g.seed + 1803, 2));
    d.tin = smoothstepf(0.49f, 0.65f, fbm(px / 3800.0f, pz / 3800.0f - 7.3f, g.seed + 1805, 2));
    d.cu = smoothstepf(0.51f, 0.67f, fbm(px / 3300.0f - 1.7f, pz / 3300.0f, g.seed + 1807, 2) + 0.2f * volc);
    d.pbzn = smoothstepf(0.5f, 0.66f, fbm(px / 3000.0f + 5.5f, pz / 3000.0f + 2.2f, g.seed + 1809, 2));
    // the other deposit families (design doc, deposit families to generate together)
    float lb = g.landBase(px, pz), T, M;
    climateAt(g, px, pz, std::max(lb, (float)SEA) + 10, T, M);
    d.volc = volc;
    d.mafic = smoothstepf(0.54f, 0.68f, fbm(px / 4600.0f - 6.1f, pz / 3900.0f, g.seed + 1811, 2) + 0.15f * volc);  // mafic and ultramafic belts
    d.gold = smoothstepf(0.53f, 0.67f, fbm(px / 3500.0f, pz / 4100.0f + 8.8f, g.seed + 1813, 2) + 0.1f * d.cu);
    float dry = smoothstepf(0.4f, 0.15f, M) * smoothstepf(260, 40, lb);
    d.evap = std::max(dry, 0.6f * smoothstepf(0.6f, 0.9f, age) * smoothstepf(0.55f, 0.7f, fbm(px / 5000.0f, pz / 5000.0f, g.seed + 1815, 2)));  // dry basins, old buried seas
    d.alk = dry * smoothstepf(0.45f, 0.6f, fbm(px / 2500.0f + 1.1f, pz / 2500.0f, g.seed + 1817, 2));      // alkaline playas: borax, trona
    d.weather = smoothstepf(0.5f, 0.75f, T) * smoothstepf(0.45f, 0.75f, M) * smoothstepf(0.3f, 0.6f, age);  // deep warm weathering: laterite, bauxite
    d.coast = smoothstepf(60, 5, std::fabs(lb - 5)) * smoothstepf(0.45f, 0.6f, fbm(px / 2600.0f, pz / 2600.0f - 3.3f, g.seed + 1819, 2));  // heavy-mineral shores
    d.fuel = smoothstepf(0.35f, 0.75f, age) * smoothstepf(0.45f, 0.62f, fbm(px / 5500.0f + 2.7f, pz / 4800.0f, g.seed + 1951, 2));  // oil and gas basins
    d.carb = smoothstepf(0.64f, 0.74f, fbm(px / 4000.0f, pz / 4000.0f + 4.4f, g.seed + 1953, 2));  // rare carbonatite districts
    d.kimb = smoothstepf(0.6f, 0.72f, fbm(px / 4400.0f + 9.1f, pz / 4400.0f, g.seed + 1955, 2)) * smoothstepf(0.45f, 0.8f, age);  // old cratons
    s = {cx, cz, g.key(), d};
    return d;
}

// A copper stockwork: one possible per 768-block cell in a copper district, a rotated ellipsoid zone
struct CuBody { float x, z, y, rx, ry, rz, ca, sa; int surf; bool ok; };
static constexpr float CU_CELL = 768;
static CuBody cuIn(const Gen& g, int cx, int cz) {
    struct Slot { int cx, cz; uint32_t key; CuBody b; bool used; };
    static thread_local Slot cache[64];
    Slot& sl = cache[(uint32_t)(cx * 31 + cz * 17) & 63];
    if (sl.used && sl.cx == cx && sl.cz == cz && sl.key == g.key()) return sl.b;
    CuBody b{};
    uint32_t S = g.seed + 1821;
    b.x = (cx + 0.2f + 0.6f * rnd(cx, cz, S)) * CU_CELL;
    b.z = (cz + 0.2f + 0.6f * rnd(cx, cz, S + 1)) * CU_CELL;
    b.ok = rnd(cx, cz, S + 2) < 0.75f * oreDist(g, b.x, b.z).cu;
    if (b.ok) {
        b.surf = g.surface((int)b.x, (int)b.z);
        if (b.surf < SEA - 40) b.ok = false;
        b.rx = 28 + 62 * rnd(cx, cz, S + 3); b.rz = b.rx * (0.4f + 0.4f * rnd(cx, cz, S + 4)); b.ry = 12 + 38 * rnd(cx, cz, S + 5);
        b.y = b.surf - (b.ry * 0.6f + 25 + 90 * rnd(cx, cz, S + 6));  // (the top of the zone 10-100 under the ground)
        float a = rnd(cx, cz, S + 7) * 6.2832f; b.ca = std::cos(a); b.sa = std::sin(a);
    }
    sl = {cx, cz, g.key(), b, true};
    return b;
}
static int cuNear(const Gen& g, float x0, float z0, float x1, float z1, CuBody* out, int cap) {
    int n = 0;
    for (int j = (int)std::floor(z0 / CU_CELL) - 1; j <= (int)std::floor(z1 / CU_CELL) + 1; j++)
        for (int i = (int)std::floor(x0 / CU_CELL) - 1; i <= (int)std::floor(x1 / CU_CELL) + 1; i++) {
            CuBody b = cuIn(g, i, j);
            float m = b.rx * 1.3f + 8;
            if (!b.ok || b.x + m < x0 || b.x - m > x1 || b.z + m < z0 || b.z - m > z1) continue;
            if (n < cap) out[n++] = b;
        }
    return n;
}
// how far inside a body's footprint (0 at the axis, 1 at the edge), ragged
static float cuFoot(const Gen& g, const CuBody& b, float x, float z) {
    float dx = x - b.x, dz = z - b.z;
    float u = (dx * b.ca + dz * b.sa) / b.rx, v = (-dx * b.sa + dz * b.ca) / b.rz;
    return std::sqrt(u * u + v * v) + (vnoise(x / 17.0f, z / 17.0f, g.seed + 1823) - 0.5f) * 0.35f;
}

// What the ore pass needs per column (computed once, not per block)
struct OreCol {
    OreDist d;
    bool coal, fe, flint, pz, natCu, cuAny;
    float coalTh, feTh, pzTh;
    int nb; CuBody b[3]; float foot[3];
    float podJit[3];  // (the pod tiers' wandering depth windows, per column)
};
static OreCol oreCol(const Gen& g, int x, int z, const CuBody* bodies, int nbod) {
    OreCol o{};
    o.d = oreDist(g, (float)x, (float)z);
    float wx = x + (vnoise(x / 60.0f, z / 60.0f, g.seed + 1831) - 0.5f) * 50;  // (warped: lens edges not round)
    float wz = z + (vnoise(x / 60.0f + 4.4f, z / 60.0f, g.seed + 1833) - 0.5f) * 50;
    if (o.d.coal > 0) {
        float m = vnoise(wx / 190.0f, wz / 130.0f, g.seed + 1835) * 0.7f + vnoise(wx / 40.0f, wz / 40.0f, g.seed + 1837) * 0.3f;
        float t = 0.62f - 0.22f * o.d.coal;
        o.coal = m > t;
        o.coalTh = (2 + 4 * smoothstepf(0.5f, 0.85f, m) + 8 * std::pow(vnoise(wx / 400.0f, wz / 400.0f, g.seed + 1839), 3.0f)) * smoothstepf(t, t + 0.1f, m);  // (seams pinch out at their ends)
    }
    {
        float m = vnoise(wx / 150.0f, wz / 110.0f, g.seed + 1841) * 0.75f + vnoise(wx / 35.0f, wz / 35.0f, g.seed + 1843) * 0.25f;
        float t = 0.74f - 0.28f * o.d.fe;  // (a few beds outside the iron belts too)
        o.fe = m > t;
        o.feTh = (3 + 4 * smoothstepf(0.55f, 0.85f, m) + 6 * std::pow(vnoise(wx / 300.0f, wz / 300.0f, g.seed + 1845), 2.0f)) * smoothstepf(t, t + 0.1f, m);
    }
    o.flint = vnoise(wx / 70.0f, wz / 45.0f, g.seed + 1847) > 0.42f;  // (common in the limestone)
    if (o.d.pbzn > 0) {
        float m = vnoise(wx / 45.0f, wz / 32.0f, g.seed + 1849);
        float t = 0.8f - 0.12f * o.d.pbzn;
        o.pz = m > t;
        o.pzTh = (2 + 10 * smoothstepf(0.7f, 0.95f, m)) * smoothstepf(t, t + 0.08f, m);
    }
    o.natCu = vnoise(wx / 260.0f, wz / 260.0f, g.seed + 1851) > 0.55f - 0.2f * o.d.cu;
    for (int i = 0; i < nbod && o.nb < 3; i++) {
        float f = cuFoot(g, bodies[i], (float)x, (float)z);
        if (f < 1.25f) { o.b[o.nb] = bodies[i]; o.foot[o.nb++] = f; }
    }
    o.cuAny = o.nb > 0;
    for (int t = 0; t < 3; t++) o.podJit[t] = (vnoise(x / 300.0f, z / 300.0f, g.seed + 1917 + t) - 0.5f) * 160;
    return o;
}

// Common pockets: bodies of the everyday ores scattered all through the rock. Near the top they are many and
// small; the deeper, the rarer but bigger (three tiers: small pockets in the top ~250, larger bodies down to ~1000,
// a few big masses below). Richer in their districts.
static BlockId podTier(const Gen& g, const OreCol& oc, int x, int y, int z, int depth, BlockId host, int tier) {
    static const float CELL[3] = {9, 26, 70}, P[3] = {0.55f, 0.22f, 0.14f}, R0[3] = {1.2f, 3.0f, 7.0f}, RS[3] = {0.45f, 1.0f, 2.6f};
    static const int D0[3] = {3, 150, 800}, D1[3] = {300, 1100, 3060};
    // (the window's edges wander by column, so they don't stand as level lines)
    float jit = oc.podJit[tier];
    if (depth < D0[tier] + jit * (tier > 0) || depth > D1[tier] + jit) return host;
    int C = (int)CELL[tier];
    int cx = fdiv(x, C), cy = fdiv(y, C), cz = fdiv(z, C);
    uint32_t h = ghash3(cx, cy, cz, g.seed + 1901 + tier * 7);
    float r = (h & 1023) / 1023.0f;
    int kind = (h >> 10) % 6;  // 0 coal, 1 iron, 2 copper, 3 tin, 4 lead-zinc, 5 iron
    float dist = kind == 0 ? oc.d.coal : kind == 2 ? oc.d.cu : kind == 3 ? oc.d.tin : kind == 4 ? oc.d.pbzn : oc.d.fe;
    float fade = tier == 0 ? smoothstepf(300, 60, (float)depth) : smoothstepf((float)D0[tier], D0[tier] + 120.0f, (float)depth) * smoothstepf((float)D1[tier], D1[tier] - 200.0f, (float)depth);
    fade *= 1 - 0.7f * smoothstepf(500, 2200, (float)depth);  // (the everyday ores thin out with depth)
    if (r > P[tier] * (0.55f + 0.9f * dist) * fade) return host;
    bool strata = host == B_SANDSTONE || host == B_SLATE || host == B_SHALE || host == B_LIMESTONE || host == B_DOLOSTONE;
    BlockId ore;
    switch (kind) {
    case 0: if (!strata && host != B_STONE) return host; ore = B_COAL_ORE; break;
    case 2: ore = depth < 14 ? B_MALACHITE : (host == B_GABBRO || host == B_SERPENTINITE) && ((h >> 29) & 1) ? B_PENTLANDITE : (h >> 30) ? B_COPPER_ORE : B_NATIVE_COPPER; break;  // (nickel with the copper in the deep dark rock)
    case 3: if (host != B_GRANITE && host != B_STONE && host != B_GNEISS) return host; ore = B_TIN_ORE; break;
    case 4: if (host != B_LIMESTONE && host != B_DOLOSTONE && host != B_MARBLE) return host; ore = (h >> 29) & 1 ? B_GALENA : B_SPHALERITE; break;
    default:
        if (host == B_GRANITE) return host;
        ore = host == B_SERPENTINITE ? B_CHROMITE : host == B_GABBRO || host == B_BASALT ? ((h >> 28) % 2 ? B_MAGNETITE : B_IRON_ORE) : (h >> 28) % 4 == 0 ? B_MAGNETITE : B_IRON_ORE;  // (chromite in the ultramafic rock)
        break;
    }
    float room = CELL[tier] * 0.5f;
    float rx = R0[tier] + ((h >> 21) & 3) * RS[tier];
    rx = std::min(rx, room - 0.5f);
    float ox = cx * C + room + ((((h >> 12) & 7) / 7.0f) - 0.5f) * (C - 2 * rx), oy = cy * C + room + ((((h >> 15) & 7) / 7.0f) - 0.5f) * (C - 2 * rx), oz = cz * C + room + ((((h >> 18) & 7) / 7.0f) - 0.5f) * (C - 2 * rx);
    float ry = kind == 0 ? std::max(0.9f, rx * 0.35f) : rx * 0.8f, rz = rx * 1.1f;
    if (kind == 0) { rx *= 1.8f; rz *= 1.6f; rx = std::min(rx, room); rz = std::min(rz, room); }  // (coal: flat lenses)
    float dx = (x + 0.5f - ox) / rx, dy = (y + 0.5f - oy) / ry, dz = (z + 0.5f - oz) / rz;
    float rag = tier == 0 ? (rnd3(x, y, z, g.seed + 1903) - 0.5f) * 0.6f : (vnoise3(x / 4.0f, y / 4.0f, z / 4.0f, g.seed + 1905) - 0.5f) * 0.9f;
    float q = dx * dx + dy * dy + dz * dz + rag;
    if (q >= 1.0f) return host;
    // the style of the ore varies by district (each kind its own map): massive lenses; disseminated grains through
    // the body; a single steep vein through it; or a stockwork, a net of veinlets
    float sv = vnoise(x / 2600.0f + kind * 3.7f, z / 2600.0f - kind * 1.9f, g.seed + 1911);
    int style = kind == 0 ? 0 : sv < 0.3f ? 1 : sv < 0.62f ? 0 : sv < 0.82f ? 2 : 3;
    float r3 = rnd3(x, y, z, g.seed + 1913);
    if (style == 1 && r3 > 0.75f - 0.55f * q) return host;
    if (style == 2) {
        float nx = (int)((h >> 3) & 7) - 3.5f, nz = (int)((h >> 6) & 7) - 3.5f, ny = 1.2f;  // (a steep plane, its own strike)
        float nl = std::sqrt(nx * nx + ny * ny + nz * nz);
        float pd = ((x + 0.5f - ox) * nx + (y + 0.5f - oy) * ny * 0.3f + (z + 0.5f - oz) * nz) / nl;
        if (std::fabs(pd) > 0.7f + 1.3f * (1 - q) * (tier + 1) * 0.5f) return host;
    }
    if (style == 3) {
        float v1 = std::fabs(vnoise3(x / 5.0f, y / 4.0f, z / 5.0f, g.seed + 1915) - 0.5f), v2 = std::fabs(vnoise3(z / 5.0f + 2.2f, x / 4.0f, y / 5.0f, g.seed + 1916) - 0.5f);
        float w = 0.05f + 0.07f * (1 - q);
        if (v1 > w && v2 > w) return host;
    }
    // zoning: a rich core and a different rim, and the minerals that come along with each ore
    bool core = q < 0.3f;
    switch (kind) {
    case 1: case 5: if (ore == B_IRON_ORE && core && ((h >> 25) & 1)) return B_MAGNETITE; if (ore == B_MAGNETITE && !core && r3 < 0.3f) return B_IRON_ORE; break;
    case 2: if (ore == B_COPPER_ORE && !core && r3 < 0.12f) return depth > 400 ? B_PENTLANDITE : B_NATIVE_COPPER;
            if (core && depth > 250 && r3 < 0.05f) return B_GOLD_ORE; break;  // (deep copper bodies carry a little gold)
    case 3: if (!core && r3 < 0.25f) return B_QUARTZ; if (core && depth > 300 && r3 < 0.08f) return B_WOLFRAMITE; break;
    case 4: if (core) return r3 < 0.04f ? B_SILVER_ORE : B_GALENA; if (r3 < 0.7f) return B_SPHALERITE; if (r3 < 0.78f) return B_FLUORITE; break;
    default: break;
    }
    return ore;
}
// (could any pod reach this section? conservative: any cell that might hold one)
static bool podsIn(const Gen& g, int x0, int y0, int z0, int minG, int maxG) {
    static const int CELL[3] = {9, 26, 70}, D0[3] = {3, 150, 800}, D1[3] = {300, 1100, 3060};
    static const float P[3] = {0.55f, 0.22f, 0.14f};
    int y1 = y0 + SH - 1;
    for (int t = 0; t < 3; t++) {
        if (maxG - y0 < D0[t] || minG - y1 > D1[t]) continue;
        int C = CELL[t];
        for (int cy = fdiv(y0, C); cy <= fdiv(y1, C); cy++)
            for (int cz = fdiv(z0, C); cz <= fdiv(z0 + CS - 1, C); cz++)
                for (int cx = fdiv(x0, C); cx <= fdiv(x0 + CS - 1, C); cx++) {
                    uint32_t h = ghash3(cx, cy, cz, g.seed + 1901 + t * 7);
                    if ((h & 1023) / 1023.0f <= P[t] * 1.45f) return true;
                }
    }
    return false;
}
static BlockId podAt(const Gen& g, const OreCol& oc, int x, int y, int z, int depth, BlockId host) {
    for (int t = 0; t < 3; t++) { BlockId b = podTier(g, oc, x, y, z, depth, host, t); if (b != host) return b; }
    return host;
}
static BlockId oreAt0(const Gen& g, const RockColumn& rc, const OreCol& oc, int x, int y, int z, int depth, BlockId host);
static BlockId oreAt(const Gen& g, const RockColumn& rc, const OreCol& oc, int x, int y, int z, int depth, BlockId host) {
    BlockId b = oreAt0(g, rc, oc, x, y, z, depth, host);
    return b == host ? podAt(g, oc, x, y, z, depth, host) : b;
}
static BlockId oreAt0(const Gen& g, const RockColumn& rc, const OreCol& oc, int x, int y, int z, int depth, BlockId host) {
    // copper stockworks (any host) and the malachite cap over them
    for (int i = 0; i < oc.nb; i++) {
        const CuBody& b = oc.b[i];
        float dy = (y - b.y) / b.ry, f = oc.foot[i];
        float e = f * f + dy * dy + (vnoise3(x / 15.0f, y / 12.0f, z / 15.0f, g.seed + 1866) - 0.5f) * 0.5f;  // (a ragged edge)
        if (e < 1.0f && depth >= 6) {
            float grade = 1 - e;  // (rich at the core, a thin halo of veinlets at the edge)
            // a stockwork: a mesh of thin veinlets (two crossing sets), thicker and closer toward the core, with
            // disseminated grains between them in the richest part
            float w = 0.025f + 0.05f * grade;
            float u1 = 0.8f * x + 0.36f * y + 0.48f * z, u2 = -0.6f * x + 0.48f * y + 0.64f * z, u3 = -0.6f * y + 0.8f * z - 0.0f * x;  // (turned off the noise grid)
            float v1 = std::fabs(vnoise3(u1 / 11.0f, u2 / 9.0f, u3 / 11.0f, g.seed + 1861) - 0.5f);
            float v2 = std::fabs(vnoise3(u2 / 9.0f + 3.3f, u3 / 13.0f, u1 / 9.0f, g.seed + 1862) - 0.5f);
            if (v1 < w || v2 < w * 0.8f || (grade > 0.55f && rnd3(x, y, z, g.seed + 1864) < 0.25f * grade)) {
                // (about one body in five carries molybdenum: grey flakes in the richest veinlets)
                if (grade > 0.6f && (ghash((int)b.x, (int)b.z, g.seed + 1868) % 5) == 0 && rnd3(x, y, z, g.seed + 1869) < 0.12f) return B_MOLYBDENITE;
                return B_COPPER_ORE;
            }
        }
        if (depth <= 30 && f < 0.9f && y > b.y && vnoise3(x / 9.0f, y / 4.0f, z / 9.0f, g.seed + 1863) > 0.74f + 0.15f * f)
            return B_MALACHITE;  // (oxidised lenses along fractures, above the body)
    }
    int prov = rc.province;
    if (host == B_BASALT) {
        if (oc.natCu && depth <= 45 && vnoise3(x / 6.0f, y / 3.0f, z / 4.0f, g.seed + 1865) > 0.88f) return B_NATIVE_COPPER;
        return host;
    }
    if (host == B_GRANITE) {
        if (depth >= 10 && depth <= 150) {
            float n = std::fabs(vnoise3(x / 38.0f, y / 30.0f, z / 38.0f, g.seed + 1867) - 0.5f);
            if (n < 0.03f) {
                bool lode = oc.d.tin > 0 && depth <= 115 && vnoise(x / 120.0f, z / 120.0f, g.seed + 1869) > 0.6f - 0.25f * oc.d.tin;
                if (lode && n < 0.014f) return B_TIN_ORE;
                if (lode || (n < 0.008f && vnoise(x / 200.0f, z / 200.0f, g.seed + 1871) > 0.68f)) return B_QUARTZ;
            }
        }
        return host;
    }
    if (host == B_STONE && prov == 1 && depth <= 150) {  // quartz veins in the plain stone too, now and then
        float n = std::fabs(vnoise3(x / 34.0f, y / 26.0f, z / 34.0f, g.seed + 1873) - 0.5f);
        if (n < 0.007f && vnoise(x / 200.0f, z / 200.0f, g.seed + 1871) > 0.68f) return B_QUARTZ;
    }
    if (prov != 2) return host;
    // the layered rock: beds along the dipping bedding (the same frame the strata use)
    float yy = y + rc.tilt;
    int L = (int)std::floor(yy / 10.0f);
    float in = yy - L * 10.0f;  // 0..10 up through this bedding unit
    if (oc.coal && depth >= 6 && depth <= 175 && (ghash(L, 23, g.seed + 1875) & 3) == 0) {
        if (in < oc.coalTh) {  // the coal's rank by basin: young brown lignite, ordinary bituminous coal, old anthracite
            float rank = vnoise(x / 5000.0f, z / 5000.0f, g.seed + 1879);
            return rank > 0.72f ? B_ANTHRACITE : rank < 0.25f ? B_LIGNITE : B_COAL_ORE;
        }
    }
    if (oc.coal && depth >= 3 && depth <= 175 && (ghash(L + 1, 23, g.seed + 1875) & 3) == 0 && in > 10 - 1.5f - oc.coalTh * 0.25f)
        return B_FIRECLAY;  // (seat earth under the seam above)
    if (oc.fe && depth <= 150 && (ghash(L, 29, g.seed + 1877) % 8) == 0 && in >= 1 + oc.feTh * 0.3f * (1 - smoothstepf(0, 6, oc.feTh)) && in < 1 + oc.feTh) {
        if (vnoise3(x / 20.0f, y / 7.0f, z / 20.0f, g.seed + 1879) > 0.7f) return B_MAGNETITE;
        return B_IRON_ORE;
    }
    if (host == B_LIMESTONE) {
        if (oc.pz && depth >= 18 && depth <= 170 && (ghash(L, 31, g.seed + 1881) % 3) == 0 && in >= 3 && in < 3 + oc.pzTh) {
            if (vnoise3(x / 8.0f, y / 4.0f, z / 8.0f, g.seed + 1883) > 0.66f) return B_GALENA;
            return B_SPHALERITE;
        }
        if (oc.flint && depth <= 35 && (int)in % 4 == 1 && rnd3(x, y, z, g.seed + 1885) < 0.4f) return B_FLINT_BAND;
    }
    return host;
}


// ---------------- the deposit catalog ----------------
// Every other deposit of the design's resource catalog as a body of its own: a lens (pods, beds, reservoirs), a
// vein (lodes, dikes: a wavy steep sheet), a pipe (kimberlite, carbonatite: a tapering column) or a weathered
// cap (laterite, bauxite, rare-earth clay: a layer just under the ground). Each kind has its host, district,
// depth range, size range and rarity (per suitable 512-1024 block cell); what fills the body can vary inside it
// (zones: a pegmatite's quartz core, an evaporite's salt, potash and gypsum layers, an oil field's gas cap).
enum DepShape : uint8_t { DS_LENS, DS_VEIN, DS_PIPE, DS_CAP };
enum DepHost : uint8_t { DH_ANY, DH_GRANITE, DH_STRATA, DH_STONE, DH_BASALT, DH_CONTACT, DH_META };  // META: stone or strata (slate)
enum DepDist : uint8_t { DD_ALL, DD_TIN, DD_CU, DD_FE, DD_PBZN, DD_COAL, DD_MAFIC, DD_GOLD, DD_EVAP, DD_ALK, DD_WEATHER, DD_COAST, DD_FUEL, DD_CARB, DD_KIMB, DD_VOLC };
enum DepKind : uint8_t {
    DK_GOLD_LODE, DK_SILVER, DK_ULTRAMAFIC, DK_NICKEL, DK_LATERITE, DK_SCHEELITE, DK_WOLFRAMITE, DK_BAUXITE, DK_BAUXITE_KARST,
    DK_MAGNESITE, DK_MANGANESE, DK_PEGMATITE, DK_CARBONATITE, DK_URANIUM, DK_KAOLIN, DK_SILICA, DK_GARNET, DK_GRAPHITE,
    DK_EVAPORITE, DK_PLAYA, DK_PHOSPHORITE, DK_FLUORITE, DK_SULFUR, DK_KIMBERLITE, DK_OIL, DK_GAS, DK_BRINE, DK_HOTROCK,
    DK_DOLOSTONE, DK_REE_CLAY, DK_DEEP_IRON, DK_DEEP_CU, DK_DEEP_NICKEL, DK_DEEP_REE, DK_DEEP_TIN, DK_FIRECLAY,
    DK_GAS_COAL, DK_GAS_DEEP, DK_GAS_CO2, DK_GAS_SOUR, DK_IRON_LENS, DK_CU_POCKET, DK_KIMB_POD, DK_COUNT
};
struct DepDef { uint8_t shape, host, dist; float cell, chance, dLo, dHi, L0, L1, W0, W1, T0, T1; };
// (sizes: L length, W width or down-dip extent, T thickness; for a pipe L is the top diameter and W the depth
// it reaches; for a cap L x W is the footprint and T the deepest part of the profile)
static const DepDef DEP[DK_COUNT] = {
    /* gold lode     */ {DS_VEIN, DH_ANY, DD_GOLD, 768, 0.12f, 40, 1600, 15, 75, 20, 60, 1, 5},
    /* silver vein   */ {DS_VEIN, DH_ANY, DD_PBZN, 768, 0.15f, 25, 170, 12, 60, 20, 50, 1, 3},
    /* ultramafic    */ {DS_LENS, DH_ANY, DD_MAFIC, 1024, 0.7f, 30, 260, 120, 320, 60, 160, 30, 90},
    /* nickel sulf.  */ {DS_LENS, DH_ANY, DD_MAFIC, 768, 0.3f, 60, 1800, 25, 110, 12, 55, 3, 22},
    /* ni laterite   */ {DS_CAP, DH_ANY, DD_MAFIC, 640, 0.6f, 0, 30, 40, 155, 25, 95, 3, 18},
    /* scheelite     */ {DS_LENS, DH_CONTACT, DD_TIN, 512, 0.25f, 40, 1200, 10, 55, 6, 25, 2, 10},
    /* wolframite    */ {DS_VEIN, DH_GRANITE, DD_TIN, 640, 0.25f, 40, 1200, 16, 70, 20, 50, 1, 5},
    /* bauxite cap   */ {DS_CAP, DH_ANY, DD_WEATHER, 768, 0.55f, 0, 30, 35, 140, 20, 80, 2, 12},
    /* bauxite karst */ {DS_LENS, DH_STRATA, DD_WEATHER, 512, 0.35f, 2, 30, 10, 40, 8, 25, 3, 8},
    /* magnesite     */ {DS_LENS, DH_ANY, DD_MAFIC, 640, 0.45f, 15, 130, 12, 60, 8, 32, 2, 10},
    /* manganese     */ {DS_LENS, DH_STRATA, DD_FE, 768, 0.45f, 5, 105, 18, 85, 10, 55, 1, 7},
    /* pegmatite     */ {DS_VEIN, DH_GRANITE, DD_TIN, 384, 0.6f, 4, 145, 16, 85, 20, 60, 2, 10},
    /* carbonatite   */ {DS_PIPE, DH_ANY, DD_CARB, 1024, 0.5f, 90, 2200, 40, 110, 120, 260, 0, 0},
    /* uranium front */ {DS_LENS, DH_STRATA, DD_FUEL, 1024, 0.15f, 25, 260, 24, 120, 12, 50, 1, 7},
    /* kaolin        */ {DS_LENS, DH_GRANITE, DD_ALL, 640, 0.35f, 2, 60, 18, 75, 10, 40, 2, 10},
    /* silica sand   */ {DS_LENS, DH_STRATA, DD_ALL, 640, 0.4f, 0, 75, 20, 130, 8, 60, 2, 16},
    /* garnet schist */ {DS_LENS, DH_META, DD_ALL, 640, 0.35f, 0, 115, 12, 65, 6, 30, 1, 7},
    /* graphite      */ {DS_LENS, DH_META, DD_ALL, 768, 0.3f, 14, 150, 22, 110, 8, 45, 2, 12},
    /* evaporite     */ {DS_LENS, DH_ANY, DD_EVAP, 1024, 0.8f, 15, 190, 90, 260, 50, 140, 10, 34},
    /* playa beds    */ {DS_LENS, DH_ANY, DD_ALK, 640, 0.6f, 0, 65, 15, 85, 8, 45, 1, 8},
    /* phosphorite   */ {DS_LENS, DH_STRATA, DD_ALL, 1024, 0.35f, 30, 700, 25, 100, 12, 60, 1, 8},
    /* fluorite vein */ {DS_VEIN, DH_ANY, DD_PBZN, 640, 0.4f, 40, 1200, 14, 70, 20, 50, 1, 6},
    /* native sulfur */ {DS_LENS, DH_ANY, DD_VOLC, 768, 0.35f, 0, 80, 6, 32, 4, 20, 1, 8},
    /* kimberlite    */ {DS_PIPE, DH_ANY, DD_KIMB, 1024, 0.5f, 10, 60, 10, 34, 300, 2600, 0, 0},  // (roots reach far down)
    /* oil reservoir */ {DS_LENS, DH_ANY, DD_FUEL, 1024, 0.55f, 200, 1800, 120, 380, 80, 240, 10, 40},
    /* gas reservoir */ {DS_LENS, DH_ANY, DD_FUEL, 1024, 0.35f, 250, 1800, 120, 400, 80, 260, 10, 45},
    /* brine         */ {DS_LENS, DH_ANY, DD_EVAP, 1024, 0.5f, 200, 1800, 120, 400, 80, 260, 10, 40},
    /* hot rock      */ {DS_LENS, DH_ANY, DD_VOLC, 1024, 0.6f, 90, 3000, 60, 260, 40, 200, 30, 120},
    /* dolostone     */ {DS_LENS, DH_STRATA, DD_ALL, 640, 0.55f, 8, 150, 50, 220, 25, 120, 4, 25},
    /* ree clay      */ {DS_CAP, DH_GRANITE, DD_WEATHER, 768, 0.45f, 0, 60, 20, 100, 15, 65, 2, 12},
    /* deep iron     */ {DS_LENS, DH_ANY, DD_FE, 1024, 0.6f, 170, 950, 80, 320, 40, 160, 10, 50},
    /* deep copper   */ {DS_LENS, DH_ANY, DD_CU, 1024, 0.55f, 170, 950, 80, 300, 50, 180, 40, 160},
    /* deep nickel   */ {DS_LENS, DH_ANY, DD_MAFIC, 1024, 0.5f, 300, 2600, 60, 220, 30, 110, 10, 40},
    /* deep REE      */ {DS_PIPE, DH_ANY, DD_CARB, 1024, 0.45f, 500, 3000, 60, 160, 300, 900, 0, 0},
    /* deep tin/W    */ {DS_VEIN, DH_ANY, DD_TIN, 768, 0.4f, 250, 1700, 40, 140, 60, 200, 2, 8},
    /* fireclay      */ {DS_LENS, DH_STRATA, DD_ALL, 512, 0.35f, 3, 65, 15, 90, 7, 50, 1, 6},  // (a reachable starter seam away from coal too)
    // gas pockets: sealed cavities full of gas, a few to a couple of dozen blocks across
    /* methane, coal */ {DS_LENS, DH_STRATA, DD_COAL, 192, 0.55f, 10, 300, 5, 22, 4, 16, 3, 8},
    /* methane, deep */ {DS_LENS, DH_ANY, DD_FUEL, 256, 0.6f, 60, 1800, 6, 30, 5, 22, 3, 10},
    /* carbon dioxide*/ {DS_LENS, DH_ANY, DD_VOLC, 256, 0.6f, 15, 1500, 5, 26, 4, 20, 3, 10},
    /* sour gas      */ {DS_LENS, DH_ANY, DD_FUEL, 384, 0.35f, 150, 1800, 5, 22, 4, 16, 3, 8},
    // mid-game supply everywhere in medium amounts (not only in the districts): ironstone lenses, copper pockets
    /* iron lens     */ {DS_LENS, DH_ANY, DD_ALL, 640, 0.45f, 8, 150, 35, 135, 18, 70, 3, 14},
    /* copper pocket */ {DS_LENS, DH_ANY, DD_ALL, 448, 0.4f, 2, 45, 6, 22, 3, 10, 2, 5},
    /* kimberlite pod*/ {DS_LENS, DH_ANY, DD_ALL, 160, 0.35f, 250, 3000, 3, 9, 3, 8, 2, 5},  // (small diamond-bearing pods deep down, everywhere)
};
// The campaign stage (1-15, design doc "Raw materials by stage") each kind is first needed at. Abundance follows
// it: early needs common and close by, mid-game medium bodies at medium spacing, late-game the big rich rare ones
// far apart. (For the census tools; the rarities in DEP are set to match.)
static const uint8_t DEP_STAGE[DK_COUNT] = {
    11, 10, 7, 11, 11, 11, 11, 13, 13, 6, 7, 9, 13, 14, 9, 11, 7, 9,   // gold .. graphite
    8, 11, 13, 13, 13, 13, 14, 14, 13, 14, 6, 15, 9, 9, 11, 15, 11, 3,  // evaporite .. fireclay
    8, 8, 8, 8, 6, 4, 13,                                                    // gas pockets (hazards from steam-era mining), iron lens, copper pocket
};
static float depDist(const OreDist& d, uint8_t dd) {
    switch (dd) {
    case DD_TIN: return d.tin; case DD_CU: return d.cu; case DD_FE: return d.fe; case DD_PBZN: return d.pbzn; case DD_COAL: return d.coal;
    case DD_MAFIC: return d.mafic; case DD_GOLD: return d.gold; case DD_EVAP: return d.evap; case DD_ALK: return d.alk;
    case DD_WEATHER: return d.weather; case DD_COAST: return d.coast; case DD_FUEL: return d.fuel; case DD_CARB: return d.carb;
    case DD_KIMB: return d.kimb; case DD_VOLC: return smoothstepf(0.15f, 0.5f, d.volc);
    default: return 1;
    }
}
struct DepBody { float x, z, y, L, W, T, ca, sa, dip; int surf; uint8_t kind, var; bool ok; };
static DepBody depIn(const Gen& g, int kind, int cx, int cz) {
    struct Slot { int cx, cz, kind; uint32_t key; DepBody b; bool used; };
    static thread_local Slot cache[2048];
    Slot& sl = cache[((uint32_t)(cx * 31 + cz * 17) * 37u + (uint32_t)kind * 101u) & 2047];
    if (sl.used && sl.cx == cx && sl.cz == cz && sl.kind == kind && sl.key == g.key()) return sl.b;
    const DepDef& D = DEP[kind];
    DepBody b{};
    b.kind = (uint8_t)kind;
    uint32_t S = g.seed + 2001 + kind * 13;
    b.x = (cx + 0.15f + 0.7f * rnd(cx, cz, S)) * D.cell;
    b.z = (cz + 0.15f + 0.7f * rnd(cx, cz, S + 1)) * D.cell;
    OreDist od = oreDist(g, b.x, b.z);
    b.ok = rnd(cx, cz, S + 2) < D.chance * depDist(od, D.dist);
    if (b.ok) {
        RockColumn rc = rockColumn(g, (int)b.x, (int)b.z);
        switch (D.host) {
        case DH_GRANITE: b.ok = rc.province == 0; break;
        case DH_STRATA: b.ok = rc.province == 2; break;
        case DH_STONE: b.ok = rc.province == 1; break;
        case DH_BASALT: b.ok = rc.province == 3; break;
        case DH_CONTACT: b.ok = std::fabs(rc.p - 0.4f) < 0.06f; break;   // (granite against the country rock)
        case DH_META: b.ok = rc.province == 1 || rc.province == 2; break;
        default: break;
        }
    }
    if (b.ok) {
        b.surf = g.surface((int)b.x, (int)b.z);
        if (D.shape == DS_CAP && b.surf < SEA + 3) b.ok = false;
        float r3 = rnd(cx, cz, S + 3), r4 = rnd(cx, cz, S + 4), r5 = rnd(cx, cz, S + 5);
        b.L = lerpf(D.L0, D.L1, r3 * r3); b.W = lerpf(D.W0, D.W1, r4); b.T = lerpf(D.T0, D.T1, r5 * r5);
        // (late-game ores lie mostly deep: their bodies crowd toward the bottom of their range, and only now and
        // then one sits high up; the rest lean shallow)
        bool deepLate = DEP_STAGE[kind] >= 11 && D.shape != DS_CAP && kind != DK_SILICA && kind != DK_PLAYA && kind != DK_SULFUR &&
                        kind != DK_BAUXITE_KARST && kind != DK_URANIUM && kind != DK_OIL && kind != DK_GAS && kind != DK_BRINE && kind != DK_HOTROCK;
        float dep = lerpf(D.dLo, D.dHi, std::pow(rnd(cx, cz, S + 6), deepLate ? 0.4f : 1.4f));
        b.y = D.shape == DS_PIPE ? b.surf - dep : b.surf - dep - (D.shape == DS_LENS ? b.T * 0.5f : 0);
        if (D.shape == DS_VEIN) b.y = b.surf - dep - b.W * 0.5f;
        if (b.y < YFLOOR + 40) b.y = YFLOOR + 40 + b.T;
        float a = rnd(cx, cz, S + 7) * 6.2832f; b.ca = std::cos(a); b.sa = std::sin(a);
        b.dip = D.shape == DS_VEIN ? 0.25f + 0.5f * rnd(cx, cz, S + 8) : (rnd(cx, cz, S + 8) - 0.5f) * 0.15f;  // (veins steep, lenses near flat)
        b.var = (uint8_t)(ghash(cx, cz, S + 9) & 255);
    }
    sl = {cx, cz, kind, g.key(), b, true};
    return b;
}
// horizontal reach of a body from its centre
static float depReach(const DepBody& b) {
    switch (DEP[b.kind].shape) {
    case DS_VEIN: return b.L * 0.6f + b.W * 0.5f + 6;
    case DS_PIPE: return b.L * 1.1f + 6;
    default: return b.L * 0.65f + 6;
    }
}
static int depNear0(const Gen& g, float x0, float z0, float x1, float z1, int ylo, int yhi, DepBody* out, int cap);
// (the bodies over an area, whatever their depth, are kept for the last few areas asked about: the sections down a
// chunk all ask about the same one)
static int depNear(const Gen& g, float x0, float z0, float x1, float z1, int ylo, int yhi, DepBody* out, int cap) {
    struct Area { float x0, z0, x1, z1; uint32_t key; int n; DepBody b[128]; };
    static thread_local std::unique_ptr<Area[]> areas;
    static thread_local int next = 0;
    if (!areas) { areas.reset(new Area[4]()); for (int i = 0; i < 4; i++) areas[i].n = -1; }
    Area* A = nullptr;
    for (int i = 0; i < 4; i++)
        if (areas[i].n >= 0 && areas[i].x0 == x0 && areas[i].z0 == z0 && areas[i].x1 == x1 && areas[i].z1 == z1 && areas[i].key == g.key()) A = &areas[i];
    if (!A) {
        A = &areas[next]; next = (next + 1) & 3;
        A->x0 = x0; A->z0 = z0; A->x1 = x1; A->z1 = z1; A->key = g.key();
        A->n = depNear0(g, x0, z0, x1, z1, INT_MIN / 2, INT_MAX / 2, A->b, 128);
    }
    int n = 0;  // (then those reaching these depths)
    for (int i = 0; i < A->n; i++) {
        const DepBody& b = A->b[i];
        const DepDef& D = DEP[b.kind];
        float top, bot;
        if (D.shape == DS_PIPE) { top = b.y + 2; bot = b.y - b.W; }
        else if (D.shape == DS_CAP) { top = b.surf + 40; bot = b.surf - b.T - 60; }
        else if (D.shape == DS_VEIN) { top = b.y + b.W * 0.6f + b.L * 0.3f; bot = b.y - b.W * 0.6f - b.L * 0.3f; }
        else { top = b.y + b.T * 0.7f + b.L * 0.1f + 4; bot = b.y - b.T * 0.7f - b.L * 0.1f - 4; }
        if (top < ylo || bot > yhi) continue;
        if (n < cap) out[n++] = b;
    }
    return n;
}
static int depNear0(const Gen& g, float x0, float z0, float x1, float z1, int ylo, int yhi, DepBody* out, int cap) {
    int n = 0;
    for (int k = 0; k < DK_COUNT; k++) {
        float C = DEP[k].cell;
        for (int j = (int)std::floor(z0 / C) - 1; j <= (int)std::floor(z1 / C) + 1; j++)
            for (int i = (int)std::floor(x0 / C) - 1; i <= (int)std::floor(x1 / C) + 1; i++) {
                DepBody b = depIn(g, k, i, j);
                if (!b.ok) continue;
                float m = depReach(b);
                if (b.x + m < x0 || b.x - m > x1 || b.z + m < z0 || b.z - m > z1) continue;
                // vertical extent
                float top, bot;
                const DepDef& D = DEP[k];
                if (D.shape == DS_PIPE) { top = b.y + 2; bot = b.y - b.W; }
                else if (D.shape == DS_CAP) { top = b.surf + 40; bot = b.surf - b.T - 60; }
                else if (D.shape == DS_VEIN) { top = b.y + b.W * 0.6f + b.L * 0.3f; bot = b.y - b.W * 0.6f - b.L * 0.3f; }
                else { top = b.y + b.T * 0.7f + b.L * 0.1f + 4; bot = b.y - b.T * 0.7f - b.L * 0.1f - 4; }
                if (top < ylo || bot > yhi) continue;
                if (n < cap) out[n++] = b;
            }
    }
    return n;
}
// Inside test: returns the zone (0 core .. 1 edge) or -1 outside. depth: blocks under the ground here.
static float depZone(const Gen& g, const DepBody& b, int x, int y, int z, int depth) {
    float dx = x + 0.5f - b.x, dz = z + 0.5f - b.z;
    float u = dx * b.ca + dz * b.sa, v = -dx * b.sa + dz * b.ca;
    const DepDef& D = DEP[b.kind];
    float rag = (vnoise3(x / 9.0f, y / 7.0f, z / 9.0f, g.seed + 2101 + b.kind) - 0.5f);
    switch (D.shape) {
    case DS_LENS: {
        float yy = y + 0.5f - b.y - u * b.dip;  // (gently tilted)
        float e = (u * u) / (0.25f * b.L * b.L) + (v * v) / (0.25f * b.W * b.W) + (yy * yy) / (0.25f * b.T * b.T) + rag * 0.5f;
        return e < 1 ? std::max(0.0f, e) : -1;
    }
    case DS_VEIN: {
        float yy = y + 0.5f - b.y;
        float s = (u * u) / (0.25f * b.L * b.L) + (yy * yy) / (0.25f * b.W * b.W) + rag * 0.3f;  // (the vein's outline in its plane)
        if (s >= 1) return -1;
        float wave = (vnoise(u / 23.0f, yy / 19.0f, g.seed + 2131 + b.kind) - 0.5f) * b.L * 0.12f;  // (wavy, not a flat sheet)
        float dist = std::fabs(v - yy * b.dip - wave);
        float half = 0.5f * b.T * std::sqrt(1 - s) * (0.6f + 0.8f * vnoise(u / 7.0f, yy / 7.0f, g.seed + 2137)) + 0.35f;  // (pinch and swell)
        return dist < half ? dist / half : -1;
    }
    case DS_PIPE: {
        if (y > b.y + 1 || y < b.y - b.W) return -1;
        float t = (b.y - y) / b.W;  // 0 top .. 1 root
        float r = 0.5f * b.L * (1 - 0.7f * t) * (1 + rag * 0.4f) * (0.8f + 0.4f * vnoise(y / 17.0f, b.x * 0.01f, g.seed + 2143));
        float ox = (vnoise(y / 41.0f, b.z * 0.01f, g.seed + 2145) - 0.5f) * b.L * 0.8f, oz = (vnoise(y / 43.0f, b.x * 0.01f, g.seed + 2147) - 0.5f) * b.L * 0.8f;  // (the column wanders)
        float d = std::sqrt((dx - ox) * (dx - ox) + (dz - oz) * (dz - oz));
        return d < r ? d / r : -1;
    }
    default: {  // weathered cap: from the ground down, thickest under the middle of its footprint
        float f = (u * u) / (0.25f * b.L * b.L) + (v * v) / (0.25f * b.W * b.W) + rag * 0.4f;
        if (f >= 1) return -1;
        float th = b.T * (1 - f) * (0.6f + 0.8f * vnoise(x / 13.0f, z / 13.0f, g.seed + 2141));
        return depth >= 1 && depth <= th ? depth / std::max(1.0f, th) : -1;
    }
    }
}
// What fills a body at a zone (and where it varies inside it); 0: leave the host
static BlockId depFill(const Gen& g, const DepBody& b, float t, int x, int y, int z, BlockId host) {
    float n = rnd3(x, y, z, g.seed + 2151 + b.kind);
    float rel = (y + 0.5f - b.y) / std::max(1.0f, b.T * 0.5f);  // -1 bottom .. 1 top (lenses)
    switch (b.kind) {
    case DK_GOLD_LODE: return vnoise3(x / 5.0f, y / 5.0f, z / 5.0f, g.seed + 2161) > 0.7f ? B_GOLD_ORE : n > 0.9f ? B_STIBNITE : B_QUARTZ;  // (rich shoots in the quartz; stibnite with it)
    case DK_SILVER: return t < 0.6f ? B_SILVER_ORE : (n < 0.5f ? B_GALENA : B_QUARTZ);
    case DK_ULTRAMAFIC: {
        if (std::fabs(vnoise3(x / 30.0f, y / 6.0f, z / 30.0f, g.seed + 2163) - 0.5f) < 0.03f) return B_CHROMITE;  // chromite bands
        if (std::fabs(vnoise3(x / 18.0f, y / 18.0f, z / 18.0f, g.seed + 2165) - 0.5f) < 0.012f) return B_MAGNESITE;  // magnesite veins
        if (rel < -0.55f && vnoise3(x / 12.0f, y / 6.0f, z / 12.0f, g.seed + 2167) > 0.6f) return B_PENTLANDITE;  // nickel along the base
        if (n > 0.996f) return B_PLATINUM;  // (platinum grains in the chromite-bearing rock)
        if (n < 0.25f) return B_PERIDOTITE;  // (fresh peridotite not yet turned to serpentinite)
        return B_SERPENTINITE;
    }
    case DK_NICKEL: case DK_DEEP_NICKEL: return n > 0.95f ? B_COBALTITE : n < 0.55f + 0.3f * (1 - t) ? B_PENTLANDITE : B_SERPENTINITE;  // (cobalt with the nickel)
    case DK_LATERITE: return t < 0.15f ? B_GOSSAN : B_LATERITE;  // (an iron crust on top)
    case DK_SCHEELITE: return n < 0.65f ? B_SCHEELITE : 0;
    case DK_WOLFRAMITE: return t < 0.5f ? B_WOLFRAMITE : n > 0.93f ? B_BISMUTH : B_QUARTZ;  // (bismuth in the tungsten veins)
    case DK_BAUXITE: case DK_BAUXITE_KARST: return B_BAUXITE;
    case DK_MAGNESITE: return B_MAGNESITE;
    case DK_MANGANESE: return ((int)std::floor(y + 0.5f * x * 0.0f) & 3) != 0 ? B_MANGANESE : 0;  // (bands)
    case DK_PEGMATITE: {
        bool li = (b.var & 3) == 0, clear = (b.var & 12) == 0;
        if (t < 0.22f) return n > 0.9f ? ((b.var & 16) ? B_TOPAZ : (b.var & 32) ? B_TOURMALINE : B_AQUAMARINE) : clear ? B_CLEAR_QUARTZ : B_QUARTZ;  // (gem pockets in the quartz core)
        if (t < 0.5f) return li ? B_SPODUMENE : B_FELDSPAR;
        return n < 0.3f ? B_MICA : B_FELDSPAR;
    }
    case DK_CARBONATITE: case DK_DEEP_REE: {
        if (t < 0.35f) return n < 0.8f ? B_BASTNASITE : B_CARBONATITE;
        if (t < 0.6f && (b.var & 1)) return n < 0.6f ? B_PYROCHLORE : B_CARBONATITE;
        return n < 0.06f ? B_BASTNASITE : B_CARBONATITE;
    }
    case DK_URANIUM: return n < 0.6f ? B_URANINITE : 0;
    case DK_KAOLIN: return B_KAOLIN;
    case DK_SILICA: return B_SILICA_SAND;
    case DK_GARNET: return n < 0.7f ? B_GARNET : 0;
    case DK_GRAPHITE: return ((int)std::floor(y * 0.7f) % 3) != 0 ? B_GRAPHITE : 0;
    case DK_EVAPORITE: return rel < -0.45f && (b.var & 1) ? B_POTASH : rel > 0.5f ? B_GYPSUM : B_HALITE;  // (salt, potash under it in some, gypsum on top)
    case DK_PLAYA: return ((b.var & 1) != 0) == (rel > 0) ? B_BORAX : B_TRONA;  // (a layer of each, borax on top in half of them)
    case DK_PHOSPHORITE: return n < 0.75f ? B_PHOSPHORITE : 0;
    case DK_FLUORITE: return t < 0.7f ? B_FLUORITE : n < 0.5f ? B_BARITE : B_QUARTZ;  // (barite in the gangue)
    case DK_SULFUR: return B_SULFUR;
    case DK_KIMBERLITE: return B_KIMBERLITE;
    case DK_OIL: return rel > 0.55f && (b.var & 1) ? B_GAS_ROCK : rel > -0.2f && n < 0.3f ? B_CRUDE_OIL : B_OIL_SAND;  // (a gas cap on some; pools of crude in the richest sand)
    case DK_GAS: return B_GAS_ROCK;
    case DK_BRINE: return n < 0.3f ? B_BRINE : B_BRINE_ROCK;  // (pockets of the brine itself)
    case DK_HOTROCK: return t < 0.12f && n < 0.3f ? B_CINNABAR : B_HOT_ROCK;  // (mercury ore where the hot water rose)
    case DK_DOLOSTONE: return B_DOLOSTONE;
    case DK_REE_CLAY: return B_REE_CLAY;
    case DK_DEEP_IRON: return vnoise3(x / 20.0f, y / 8.0f, z / 20.0f, g.seed + 2169) > 0.62f ? B_MAGNETITE : B_IRON_ORE;
    case DK_DEEP_CU: return n < 0.35f + 0.4f * (1 - t) ? B_COPPER_ORE : (n > 0.97f ? B_MOLYBDENITE : 0);
    case DK_DEEP_TIN: return t < 0.45f ? ((b.var & 1) ? B_WOLFRAMITE : B_TIN_ORE) : n > 0.95f ? B_BISMUTH : B_QUARTZ;
    case DK_FIRECLAY: return B_FIRECLAY;
    case DK_GAS_COAL: case DK_GAS_DEEP: return B_METHANE;
    case DK_GAS_CO2: return B_CO2;
    case DK_IRON_LENS: return vnoise3(x / 20.0f, y / 8.0f, z / 20.0f, g.seed + 2169) > 0.65f ? B_MAGNETITE : (n < 0.85f ? B_IRON_ORE : 0);
    case DK_KIMB_POD: return B_KIMBERLITE;
    case DK_CU_POCKET: return t < 0.5f && (b.var & 1) ? B_NATIVE_COPPER : n < 0.75f ? B_MALACHITE : 0;
    case DK_GAS_SOUR: return B_SOUR_GAS;
    }
    return 0;
}
static BlockId depositAt(const Gen& g, const DepBody* bs, int nb, int x, int y, int z, int depth, BlockId b) {
    if (b == B_AIR || isLiquid(b) || b == B_BEDROCK || isLava(b)) return b;
    for (int i = 0; i < nb; i++) {
        const DepBody& d = bs[i];
        if (DEP[d.kind].shape != DS_CAP && depth < 1) continue;
        if (d.kind >= DK_GAS_COAL && depth < 6) continue;  // (gas pockets stay sealed under a roof of rock)
        float t = depZone(g, d, x, y, z, depth);
        if (t < 0) continue;
        BlockId f = depFill(g, d, t, x, y, z, b);
        if (f) return f;
    }
    return b;
}

// The spawn: on a river's bank (water, flint and clay close by), at the nearest place to 0,0 that is temperate
// (meadow, forest or heath), between Y 10 and 100, and flat or hilly (no more than 120 of relief within 100
// blocks). The starter clay is on the same bank a few steps downstream. Remembered per seed.
struct SpawnSite { int x, z, clayX, clayZ; };
static SpawnSite spawnSite(const Gen& g) {
    static thread_local uint32_t cachedSeed = 0;
    static thread_local bool cached = false;
    static thread_local SpawnSite site;
    if (cached && cachedSeed == g.key()) return site;
    site = {0, 0, 3, 3};
    // rings of points outward from 0,0; each one near a river steps to that river's bank. First pass: only
    // where a mountain range stands within sight (1.5-4 km); if there is none, anywhere suitable.
    // home: the start goes on a big land, so search from the most continental point within 40 km of 0,0
    float homeX = 0, homeZ = 0;
    {
        int best = -1;
        for (int j = -10; j <= 10; j++)
            for (int i = -10; i <= 10; i++) {
                float cx = i * 4000.0f, cz = j * 4000.0f;
                int land = 0;
                for (int r = 1; r <= 3; r++)
                    for (int q = 0; q < 12; q++)
                        land += g.landBase(cx + r * 4000 * std::cos(q * 0.5236f), cz + r * 4000 * std::sin(q * 0.5236f)) > 0;
                land = land * 4 - (std::abs(i) + std::abs(j));  // (nearer 0,0 wins ties)
                if (land > best) { best = land; homeX = cx; homeZ = cz; }
            }
    }
    bool done = false;
    for (int pass = 0; pass < 2 && !done; pass++)
    for (int ring = 0; ring < (pass ? 160 : 400); ring++) {
        int n = ring == 0 ? 1 : ring * 8;
        for (int k = 0; k < n && !done; k++) {
            float a = k * 6.2831853f / n, rad = ring * 40.0f;
            float px = homeX + std::cos(a) * rad, pz = homeZ + std::sin(a) * rad;
            Gen::River r = g.river(px, pz);
            if (r.hw < 3.5f || r.d > 400) continue;
            for (int it = 0; it < 4 && r.d > 0.5f; it++) r = g.river(r.cx, r.cz);  // (onto the line: the estimate is rough far off)
            if (r.hw < 3.5f || r.d > 2 || r.strength < 0.95f) continue;
            {
                int wx = (int)std::floor(r.cx), wz = (int)std::floor(r.cz), wh = g.surface(wx, wz);
                if (g.waterTop(wx, wz, wh) <= wh) continue;  // (open water in the channel)
            }
            float bx = r.cx + r.nx * (r.hw + 6), bz = r.cz + r.nz * (r.hw + 6);
            float h = g.height(bx, bz);
            if (h < 10 || h > 100 || h < r.level + 1 || volcAt(g, bx, bz) > 0.35f || weirdAt(g, bx, bz) > 0) continue;
            {
                bool wet = false;  // (dry land to stand on, not a lake or the sea over the bank)
                for (int q = 0; q < 3 && !wet; q++) {
                    float dx = bx + r.nx * q * 12, dz = bz + r.nz * q * 12;
                    int ix = (int)std::floor(dx), iz = (int)std::floor(dz), ih = g.surface(ix, iz);
                    wet = g.waterTop(ix, iz, ih) > ih;
                }
                if (wet) continue;
            }
            int bi = g.biome(bx, bz, h);
            if (!biomeDef(bi).spawnOk) continue;
            float mx = h, mn = h;
            for (int q = 0; q < 8; q++) {
                float hh = g.height(bx + 100 * std::cos(q * 0.785f), bz + 100 * std::sin(q * 0.785f));
                mx = std::max(mx, hh); mn = std::min(mn, hh);
            }
            if (mx - mn > 120) continue;
            {
                bool weird = false;  // (no strange districts near the start)
                for (int q = 0; q < 8 && !weird; q++) weird = weirdAt(g, bx + 700 * std::cos(q * 0.785f), bz + 700 * std::sin(q * 0.785f)) > 0;
                if (weird) continue;
            }
            if (pass == 0) {
                int land = 0;  // (on a sizeable land, not a small island: land most of the way round 2.5 km out)
                for (int q = 0; q < 8; q++) land += g.landBase(bx + 2500 * std::cos(q * 0.785f), bz + 2500 * std::sin(q * 0.785f)) > 0;
                if (land < 6) continue;
                land = 0;  // (and a continent: land a good way round 8 km out too)
                for (int q = 0; q < 16; q++) land += g.landBase(bx + 8000 * std::cos(q * 0.3927f), bz + 8000 * std::sin(q * 0.3927f)) > 0;
                if (land < 8) continue;
                bool view = false;
                for (int q = 0; q < 16 && !view; q++)
                    for (float dr = 3000 * g.k.world_scale; dr <= 8000 * g.k.world_scale && !view; dr += 500)
                        if (g.height(bx + dr * std::cos(q * 0.3927f), bz + dr * std::sin(q * 0.3927f)) > 330) view = true;
                if (!view) continue;
            }
            // the clay: along the bank, at the water's edge on the same side
            float tx = -r.nz, tz = r.nx;
            Gen::River c = g.river(bx + tx * 7, bz + tz * 7);
            if (c.hw < 2.5f || c.d > 40 || c.nx * r.nx + c.nz * r.nz < 0.5f) continue;
            int clx = (int)std::floor(c.cx + c.nx * (c.hw + 1.5f)), clz = (int)std::floor(c.cz + c.nz * (c.hw + 1.5f));
            if (g.surface(clx, clz) < (int)c.level) continue;
            site = {(int)std::floor(bx), (int)std::floor(bz), clx, clz};
            done = true;
        }
        if (done) break;
    }
    cachedSeed = g.key(); cached = true;
    return site;
}

// Within d of the start? (false while the start itself is being found, which reads the land but never this)
static bool nearSpawn(const Gen& g, int x, int z, int d) {
    static thread_local bool busy = false;
    if (busy) return false;
    busy = true;
    SpawnSite s = spawnSite(g);
    busy = false;
    float dx = (float)(x - s.x), dz = (float)(z - s.z);
    return dx * dx + dz * dz < (float)d * d;
}
v3 Gen::spawnPoint() const {
    SpawnSite s = spawnSite(*this);
    return {s.x + 0.5f, (float)surface(s.x, s.z) + 1.01f, s.z + 0.5f};
}

void Gen::clayBank(int& x, int& y, int& z) const {
    SpawnSite s = spawnSite(*this);
    x = s.clayX; z = s.clayZ;
    y = surface(x, z);
}

static int clayDepthAt(const Gen& g, int x, int z, int h, int cx, int cz) {
    // The starter bank: a 3x3 patch two blocks deep, always on the near shore a few steps from spawn.
    if (std::abs(x - cx) <= 1 && std::abs(z - cz) <= 1) return 2;
    // (v132) the first metal's other needs, a short walk from the start (the return value is kind * 10 + depth):
    // a pale fireclay cutbank back from the river, a green malachite outcrop to one side, and tin gravel in the
    // stream bed past the clay. Without them some worlds had no fireclay or tin for hundreds of blocks.
    {
        SpawnSite s = spawnSite(g);
        float ax = (float)(cx - s.x), az = (float)(cz - s.z), al = std::sqrt(ax * ax + az * az);
        if (al > 0.5f && al < 40) {
            ax /= al; az /= al;  // (towards the clay: along the bank and down to the water)
            int fx = (int)std::floor(s.x - ax * 9 + 0.5f), fz = (int)std::floor(s.z - az * 9 + 0.5f);
            int mx = (int)std::floor(s.x - az * 11 + 0.5f), mz = (int)std::floor(s.z + ax * 11 + 0.5f);
            int tx = (int)std::floor(cx + ax * 3 + 0.5f), tz = (int)std::floor(cz + az * 3 + 0.5f);
            if (x >= fx - 2 && x <= fx + 1 && z >= fz - 2 && z <= fz + 1) return 13;
            if (std::abs(x - mx) <= 1 && std::abs(z - mz) <= 1) return 32;
            if (std::abs(x - tx) <= 1 && std::abs(z - tz) <= 1) return 22;
        }
    }
    // Other banks: patches along the shore.
    Gen::River r = g.river((float)x, (float)z);
    float d = r.d, hw = r.hw;
    float reach = 1.5f + 4.0f * vnoise(x / 13.0f, z / 13.0f, g.seed + 23);  // ragged, not a band
    if (hw >= 1.5f && d >= hw - 1 && d < hw + reach && h <= r.level + 1 &&
        fbm(x / 9.0f, z / 9.0f, g.seed + 21, 2) + (rnd(x, z, g.seed + 25) - 0.5f) * 0.12f > 0.62f) return 2;
    return 0;
}

// Trees: one candidate per 7x7 cell, jittered; forest density varies across the land.
// ---------------- what shows over things underground ----------------
// Springs where a water table meets a hillside; tar seeps where oil rises in old sedimentary ground; rusty
// gossan soil over a shallow body of iron or copper ore. (Hot ground over magma pockets is above.)
static bool inWaterTable(const Gen& g, int x, int y, int z, float off);
struct Seep { bool ok; bool tar; float x, z, r; int level; bool hole, wet; int depth; };  // hole: an erosion pothole (wet: a pond)
static constexpr int SEEP_CELL = 48;
static Seep seepIn(const Gen& g, int cx, int cz) {
    struct Slot { int cx, cz; uint32_t key; Seep s; bool used; };
    static thread_local Slot cache[128];
    Slot& sl = cache[(uint32_t)(cx * 29 + cz * 13) & 127];
    if (sl.used && sl.cx == cx && sl.cz == cz && sl.key == g.key()) return sl.s;
    Seep e{};
    uint32_t S = g.seed + 1401;
    e.x = (cx + 0.2f + 0.6f * rnd(cx, cz, S)) * SEEP_CELL;
    e.z = (cz + 0.2f + 0.6f * rnd(cx, cz, S + 1)) * SEEP_CELL;
    float roll = rnd(cx, cz, S + 2);
    if (roll < 0.3f) {
        int ix = (int)e.x, iz = (int)e.z, h = g.surface(ix, iz);
        if (h > SEA + 2 && g.waterTop(ix, iz, h) < h) {
            int lo = h, hi = h;
            e.r = 1.4f + 1.6f * rnd(cx, cz, S + 3);
            for (int k = 0; k < 8; k++) {
                float b = k * 0.785f;
                int hh = g.surface((int)(e.x + std::cos(b) * (e.r + 1)), (int)(e.z + std::sin(b) * (e.r + 1)));
                lo = std::min(lo, hh); hi = std::max(hi, hh);
            }
            Gen::River rv = g.river(e.x, e.z);
            bool clear = rv.d > rv.hw + e.r + 4;
            float wtOff = (fbm(ix / 500.0f, iz / 500.0f, g.seed + 701, 2) - 0.5f) * 80;
            if (clear && roll < 0.25f && hi - lo >= 1 && hi - lo <= 7 && inWaterTable(g, ix, h - 2, iz, wtOff)) {
                e.ok = true; e.level = lo;  // a spring: the water table comes out of the slope
            } else if (clear && roll < 0.04f && hi - lo <= 3 && h < 90 && ageAt(g, e.x, e.z) > 0.55f && rockColumn(g, ix, iz).province == 2) {
                e.ok = true; e.tar = true; e.r += 1.5f + 2.5f * rnd(cx, cz, S + 4); e.level = lo;  // a tar seep over old oil-bearing strata
            }
        }
    }
    if (!e.ok && roll >= 0.3f) {
        // potholes: where erosion is strong, round scoured hollows in gentle ground; the bigger ones hold a pond
        float ero = erosionAt(g, e.x, e.z);
        if (roll < 0.3f + 0.25f * smoothstepf(0.45f, 0.9f, ero)) {
            int ix = (int)e.x, iz = (int)e.z, h = g.surface(ix, iz);
            e.r = 2 + 5.5f * std::pow(rnd(cx, cz, S + 5), 1.6f) * (0.6f + 0.6f * ero);
            int lo = h, hi = h;
            for (int k = 0; k < 8; k++) {
                float b = k * 0.785f + 0.3f;
                int hh = g.surface((int)(e.x + std::cos(b) * (e.r + 1)), (int)(e.z + std::sin(b) * (e.r + 1)));
                lo = std::min(lo, hh); hi = std::max(hi, hh);
            }
            Gen::River rv = g.river(e.x, e.z);
            if (h > SEA + 2 && hi - lo <= 4 && g.waterTop(ix, iz, h) < h && rv.d > rv.hw + e.r + 3) {
                e.ok = e.hole = true; e.level = lo;
                e.depth = 2 + (int)(e.r * (0.35f + 0.4f * rnd(cx, cz, S + 6)));
                float T, M;
                climateAt(g, e.x, e.z, (float)h, T, M);
                e.wet = e.r > 3.5f && rnd(cx, cz, S + 7) < 0.25f + 0.6f * M;
            }
        }
    }
    sl = {cx, cz, g.key(), e, true};
    return e;
}
// Erosion at work on steep ground (more of it the stronger the erosion): rockslides (a bare scar down a steep
// slope and a fan of rubble and boulders where it levels out), caves dug into mountainsides, and where the sea
// meets steep land, sea caves and narrow crevices cut in at the waterline.
struct Slide { float x, z, ux, uz, L1, L2, w, fx, fz, fr; };   // scar centre, downhill dir, extent up/down, width; fan
struct Bore { float x, z, y, ux, uz, len, rw, rh; bool sea; };  // mouth (floor y), direction into the hill, size
struct EroSite { bool slide, bore; Slide s; Bore b; };
static constexpr int ERO_CELL = 160;
static EroSite eroIn(const Gen& g, int cx, int cz) {
    struct Slot { int cx, cz; uint32_t key; EroSite e; bool used; };
    static thread_local Slot cache[64];
    Slot& sl = cache[(uint32_t)(cx * 23 + cz * 11) & 63];
    if (sl.used && sl.cx == cx && sl.cz == cz && sl.key == g.key()) return sl.e;
    EroSite e{};
    uint32_t S = g.seed + 1451;
    float x = (cx + 0.15f + 0.7f * rnd(cx, cz, S)) * ERO_CELL, z = (cz + 0.15f + 0.7f * rnd(cx, cz, S + 1)) * ERO_CELL;
    float ero = erosionAt(g, x, z);
    float roll = rnd(cx, cz, S + 2), roll2 = rnd(cx, cz, S + 3);
    auto grad = [&](float px, float pz, float& gx, float& gz) {
        gx = (g.height(px + 6, pz) - g.height(px - 6, pz)) / 12.0f;
        gz = (g.height(px, pz + 6) - g.height(px, pz - 6)) / 12.0f;
    };
    if (roll < 0.15f + 0.55f * smoothstepf(0.35f, 0.85f, ero)) {
        float gx, gz;
        grad(x, z, gx, gz);
        float sm = std::sqrt(gx * gx + gz * gz);
        float h = g.height(x, z);
        if (sm > 0.75f && h > SEA + 8) {
            Slide& s = e.s;
            s.x = x; s.z = z; s.ux = -gx / sm; s.uz = -gz / sm;
            s.L1 = 14 + 26 * rnd(cx, cz, S + 4); s.L2 = 10 + 20 * rnd(cx, cz, S + 5); s.w = 4 + 6 * rnd(cx, cz, S + 6);
            // the fan: follow the slope down until it levels out
            float px = x, pz = z;
            for (int i = 0; i < 30; i++) {
                float ax, az; grad(px, pz, ax, az);
                float m = std::sqrt(ax * ax + az * az);
                if (m < 0.25f || g.height(px, pz) <= SEA + 1) break;
                px -= ax / m * 4; pz -= az / m * 4;
            }
            float dd = std::hypot(px - x, pz - z);
            if (dd < 100) {
                s.fx = px; s.fz = pz; s.fr = 7 + 0.35f * (s.L1 + s.L2) * (0.6f + 0.6f * rnd(cx, cz, S + 7));
                e.slide = true;
            }
        }
    }
    // a cave into a steep mountainside, or at the waterline on a steep coast
    float bx = (cx + 0.2f + 0.6f * rnd(cx, cz, S + 20)) * ERO_CELL, bz = (cz + 0.2f + 0.6f * rnd(cx, cz, S + 21)) * ERO_CELL;
    {   // (by the sea, look along a few points for the waterline under steep ground)
        float h0 = g.height(bx, bz);
        if (h0 > SEA - 30 && h0 < SEA + 40 && !(h0 > SEA - 2 && h0 < SEA + 3))
            for (int k = 0; k < 8; k++) {
                float tx = (cx + 0.1f + 0.8f * rnd(cx, cz, S + 30 + k)) * ERO_CELL, tz = (cz + 0.1f + 0.8f * rnd(cx, cz, S + 40 + k)) * ERO_CELL;
                float th = g.height(tx, tz);
                if (th > SEA - 2 && th < SEA + 3) { bx = tx; bz = tz; break; }
            }
    }
    float bero = erosionAt(g, bx, bz);
    if (roll2 < 0.1f + 0.5f * smoothstepf(0.35f, 0.85f, bero)) {
        float gx, gz;
        grad(bx, bz, gx, gz);
        float sm = std::sqrt(gx * gx + gz * gz), h = g.height(bx, bz);
        Bore& b = e.b;
        if (sm > 0.15f) { b.ux = gx / sm; b.uz = gz / sm; }  // (into the hill: uphill)
        b.x = bx; b.z = bz;
        if (h > SEA - 2 && h < SEA + 3) {
            // the coast: steep land just inland?
            float hin = g.height(bx + b.ux * 14, bz + b.uz * 14);
            if (sm > 0.15f && hin > SEA + 12) {
                bool crevice = rnd(cx, cz, S + 22) < 0.45f;
                b.sea = true; b.y = SEA - 2;
                b.len = crevice ? 10 + 14 * rnd(cx, cz, S + 23) : 14 + 22 * rnd(cx, cz, S + 23);
                b.rw = crevice ? 1.1f + 0.7f * rnd(cx, cz, S + 24) : 2.5f + 3 * rnd(cx, cz, S + 24);
                b.rh = crevice ? 7 + 5 * rnd(cx, cz, S + 25) : 3.5f + 2.5f * rnd(cx, cz, S + 25);
                e.bore = true;
            }
        } else if (sm > 0.8f && h > SEA + 12) {
            b.y = h - 1;
            b.len = 22 + 40 * rnd(cx, cz, S + 23);
            b.rw = 3 + 3.5f * rnd(cx, cz, S + 24);
            b.rh = 3 + 2.5f * rnd(cx, cz, S + 25);
            e.bore = true;
        }
    }
    sl = {cx, cz, g.key(), e, true};
    return e;
}
static int eroNear(const Gen& g, float x0, float z0, float x1, float z1, EroSite* out, int cap) {
    int n = 0;
    for (int j = (int)std::floor((z0 - 130) / ERO_CELL); j <= (int)std::floor((z1 + 130) / ERO_CELL); j++)
        for (int i = (int)std::floor((x0 - 130) / ERO_CELL); i <= (int)std::floor((x1 + 130) / ERO_CELL); i++) {
            EroSite e = eroIn(g, i, j);
            if ((e.slide || e.bore) && n < cap) out[n++] = e;
        }
    return n;
}
// Inside a bore? 0 no, 1 open, 2 water (a sea cave below the sea's level).
static int boreAt(const Gen& g, const Bore& b, int x, int y, int z) {
    float px = x + 0.5f - b.x, pz = z + 0.5f - b.z;
    float t = px * b.ux + pz * b.uz;
    if (t < -8 || t > b.len) return 0;
    float n = -px * b.uz + pz * b.ux;
    n += (vnoise(t / 9.0f, b.x * 0.01f, g.seed + 1461) - 0.5f) * b.rw * 2.2f;  // (it winds)
    float rr = b.rw * (1 - 0.65f * smoothstepf(b.len * 0.6f, b.len, t)) * (0.8f + 0.4f * vnoise(t / 5.0f, 3.3f, g.seed + 1463));
    float rh = b.rh * (1 - 0.5f * smoothstepf(b.len * 0.6f, b.len, t));
    float cy = b.y + rh * 0.55f + std::max(0.0f, t) * (b.sea ? 0.0f : 0.06f);
    float v = (y + 0.5f - cy) / rh;
    if (v < -0.55f) return 0;  // (a floor, not a round tube)
    float q = (n / rr) * (n / rr) + v * v + (rnd3(x, y, z, g.seed + 1465) - 0.5f) * 0.2f;
    if (q >= 1) return 0;
    return b.sea && y <= SEA ? 2 : 1;
}
// Where a rockslide lies: 0 none, 1 its scar, 2 its fan of rubble (d: how far into it, 0 edge .. 1 middle).
static int slideMark(const Gen& g, const Slide& s, float x, float z, float& d) {
    float px = x - s.x, pz = z - s.z;
    float t = px * s.ux + pz * s.uz, n = -px * s.uz + pz * s.ux;
    n += (vnoise(t / 7.0f, s.x * 0.01f, g.seed + 1467) - 0.5f) * s.w * 0.9f;
    float taper = 1 - 0.6f * smoothstepf(0, s.L1, -t);  // (narrowing up to the break-away)
    if (t > -s.L1 && t < s.L2 && std::fabs(n) < s.w * taper) { d = 1 - std::fabs(n) / (s.w * taper); return 1; }
    float fx = x - s.fx, fz = z - s.fz;
    float ft = fx * s.ux + fz * s.uz, fn = -fx * s.uz + fz * s.ux;
    float fd = std::sqrt(ft * ft * 0.6f + fn * fn) + (vnoise(x / 4.0f, z / 4.0f, g.seed + 1469) - 0.5f) * s.fr * 0.5f;
    if (fd < s.fr) { d = 1 - fd / s.fr; return 2; }
    return 0;
}
// A shallow ore body (iron or copper) under a 12-cell: its centre, depth under the ground and whether there is one.
struct TreeSpot { int x, z, kind, trunk, base, size; BlockId leaf, log; bool ok; int sp = -1; };  // size 0 ordinary, 1 big; sp: TreeSp or -1
// The tree roster: species by bark and foliage, grown in one of the tree shapes (kind: 0 oak, 1 birch, 2 pine,
// 4 acacia, 5 jungle, 6 willow, 7 palm), and which biomes grow which.
enum TreeSp { SP_OAK, SP_BIRCH, SP_PINE, SP_ACACIA, SP_JUNGLE, SP_WILLOW, SP_SPRUCE, SP_FIR, SP_LARCH, SP_CEDAR, SP_REDWOOD, SP_CYPRESS,
              SP_MAPLE, SP_RED_MAPLE, SP_BEECH, SP_CHERRY, SP_OLIVE, SP_CORK, SP_EUCALYPTUS, SP_BAOBAB, SP_MANGROVE, SP_JOSHUA, SP_DRAGON,
              SP_MAHOGANY, SP_ASPEN, SP_JUNIPER, SP_TREE_FERN, SP_LAUREL, SP_RUBBER, SP_TEAK, SP_KAPOK, SP_BANANA, SP_POPLAR, SP_ALDER, SP_APPLE, SP_HAZEL, SP_COCONUT, SP_PALM,
              SP_ASH, SP_ELM, SP_LINDEN, SP_CHESTNUT, SP_WALNUT, SP_YEW, SP_HEMLOCK, SP_GINKGO, SP_MONKEY_PUZZLE, SP_BANYAN, SP_DATE_PALM, SP_BRISTLECONE, SP_EBONY, SP_COUNT };
struct TreeSpecies { BlockId log, leaf; int kind; };
static const TreeSpecies TREE_SPECIES[SP_COUNT] = {
    {B_LOG, B_LEAVES, 0}, {B_BIRCH_LOG, B_BIRCH_LEAVES, 1}, {B_PINE_LOG, B_NEEDLES, 2}, {B_ACACIA_LOG, B_ACACIA_LEAVES, 4},
    {B_JUNGLE_LOG, B_JUNGLE_LEAVES, 5}, {B_LOG, B_WILLOW_LEAVES, 6}, {B_SPRUCE_LOG, B_SPRUCE_NEEDLES, 2}, {B_SPRUCE_LOG, B_FIR_NEEDLES, 2},
    {B_PINE_LOG, B_LARCH_NEEDLES, 2}, {B_CEDAR_LOG, B_CEDAR_LEAVES, 2}, {B_REDWOOD_LOG, B_REDWOOD_NEEDLES, 2}, {B_CYPRESS_LOG, B_CYPRESS_LEAVES, 6},
    {B_MAPLE_LOG, B_MAPLE_LEAVES, 0}, {B_MAPLE_LOG, B_AUTUMN_LEAVES, 0}, {B_BEECH_LOG, B_BEECH_LEAVES, 0}, {B_CHERRY_LOG, B_CHERRY_BLOSSOM, 0},
    {B_OLIVE_LOG, B_OLIVE_LEAVES, 4}, {B_CORK_LOG, B_LEAVES, 0}, {B_EUCALYPTUS_LOG, B_EUCALYPTUS_LEAVES, 1}, {B_BAOBAB_LOG, B_ACACIA_LEAVES, 4},
    {B_MANGROVE_LOG, B_MANGROVE_LEAVES, 6}, {B_JOSHUA_LOG, B_JOSHUA_LEAVES, 4}, {B_DRAGON_LOG, B_DRAGON_LEAVES, 4}, {B_MAHOGANY_LOG, B_JUNGLE_LEAVES, 5},
    {B_ASPEN_LOG, B_ASPEN_LEAVES, 1}, {B_JUNIPER_LOG, B_JUNIPER_LEAVES, 0}, {B_PALM_LOG, B_TREE_FERN_FRONDS, 7}, {B_LOG, B_MANGROVE_LEAVES, 0},
    {B_RUBBER_LOG, B_RUBBER_LEAVES, 5}, {B_TEAK_LOG, B_TEAK_LEAVES, 0}, {B_KAPOK_LOG, B_JUNGLE_LEAVES, 5}, {B_BANANA_LOG, B_BANANA_LEAVES, 7},
    {B_POPLAR_LOG, B_POPLAR_LEAVES, 1}, {B_ALDER_LOG, B_ALDER_LEAVES, 0}, {B_APPLE_LOG, B_APPLE_LEAVES, 0}, {B_HAZEL_LOG, B_HAZEL_LEAVES, 0},
    {B_PALM_LOG, B_COCONUT_FRONDS, 7}, {B_PALM_LOG, B_PALM_LEAVES, 7},
    {B_ASH_LOG, B_ASH_LEAVES, 0}, {B_ELM_LOG, B_ELM_LEAVES, 0}, {B_LINDEN_LOG, B_LINDEN_LEAVES, 0}, {B_CHESTNUT_LOG, B_CHESTNUT_LEAVES, 0},
    {B_WALNUT_LOG, B_WALNUT_LEAVES, 0}, {B_YEW_LOG, B_YEW_NEEDLES, 0}, {B_HEMLOCK_LOG, B_HEMLOCK_NEEDLES, 2}, {B_GINKGO_LOG, B_GINKGO_LEAVES, 1},
    {B_MONKEY_PUZZLE_LOG, B_MONKEY_PUZZLE_LEAVES, 2}, {B_BANYAN_LOG, B_BANYAN_LEAVES, 5}, {B_DATE_PALM_LOG, B_DATE_PALM_FRONDS, 7},
    {B_BRISTLECONE_LOG, B_BRISTLECONE_NEEDLES, 4}, {B_EBONY_LOG, B_EBONY_LEAVES, 5},
};
// each species' sapling
static const BlockId SAPLING_OF[SP_COUNT] = {
    B_OAK_SAPLING, B_BIRCH_SAPLING, B_PINE_SAPLING, B_ACACIA_SAPLING, B_JUNGLE_SAPLING, B_WILLOW_SAPLING, B_SPRUCE_SAPLING, B_FIR_SAPLING,
    B_LARCH_SAPLING, B_CEDAR_SAPLING, B_REDWOOD_SAPLING, B_CYPRESS_SAPLING, B_MAPLE_SAPLING, B_MAPLE_SAPLING, B_BEECH_SAPLING, B_CHERRY_SAPLING,
    B_OLIVE_SAPLING, B_CORK_SAPLING, B_EUCALYPTUS_SAPLING, B_BAOBAB_SAPLING, B_MANGROVE_SAPLING, B_JOSHUA_SAPLING, B_DRAGON_SAPLING, B_MAHOGANY_SAPLING,
    B_ASPEN_SAPLING, B_JUNIPER_SAPLING, B_TREE_FERN_SAPLING, B_OAK_SAPLING, B_RUBBER_SAPLING, B_TEAK_SAPLING, B_KAPOK_SAPLING, B_BANANA_SAPLING,
    B_POPLAR_SAPLING, B_ALDER_SAPLING, B_APPLE_SAPLING, B_HAZEL_SAPLING, B_COCONUT_SAPLING, B_PALM_SAPLING,
    B_ASH_SAPLING, B_ELM_SAPLING, B_LINDEN_SAPLING, B_CHESTNUT_SAPLING, B_WALNUT_SAPLING, B_YEW_SAPLING, B_HEMLOCK_SAPLING, B_GINKGO_SAPLING,
    B_MONKEY_PUZZLE_SAPLING, B_BANYAN_SAPLING, B_DATE_PALM_SAPLING, B_BRISTLECONE_SAPLING, B_EBONY_SAPLING,
};
static int speciesOfLeaf(BlockId leaf) {
    for (int i = 0; i < SP_COUNT; i++) if (TREE_SPECIES[i].leaf == leaf) return i;
    return leaf == B_AUTUMN_LEAVES ? SP_RED_MAPLE : leaf == B_GOLD_LEAVES ? SP_LARCH : -1;
}
bool Gen::saplingTree(BlockId sap, BlockId& log, BlockId& leaf, int& kind) {
    for (int i = 0; i < SP_COUNT; i++)
        if (SAPLING_OF[i] == sap) { log = TREE_SPECIES[i].log; leaf = TREE_SPECIES[i].leaf; kind = TREE_SPECIES[i].kind; return true; }
    return false;
}
BlockId Gen::leafSapling(BlockId leaf) {
    int sp = speciesOfLeaf(leaf);
    return sp >= 0 ? SAPLING_OF[sp] : (BlockId)B_AIR;
}
static int treeSpeciesFor(int bi, float u) {
    auto pick = [&](std::initializer_list<std::pair<int, float>> L) {
        float tot = 0;
        for (auto& p : L) tot += p.second;
        float t = u * tot;
        for (auto& p : L) { if (t < p.second) return p.first; t -= p.second; }
        return L.begin()->first;
    };
    switch (bi) {
        case BI_TAIGA: return pick({{SP_SPRUCE, 3}, {SP_PINE, 2}, {SP_FIR, 1}, {SP_BIRCH, 0.5f}});
        case BI_SNOWY_TAIGA: return pick({{SP_SPRUCE, 3}, {SP_FIR, 2}});
        case BI_OLD_TAIGA: return pick({{SP_SPRUCE, 3}, {SP_FIR, 2}, {SP_PINE, 1}});
        case BI_LARCH_TAIGA: return SP_LARCH;
        case BI_SPRUCE_FIR: return pick({{SP_SPRUCE, 1}, {SP_FIR, 1}});
        case BI_PERMAFROST_FOREST: return pick({{SP_LARCH, 2}, {SP_SPRUCE, 1}});
        case BI_BURNED_TAIGA: return pick({{SP_PINE, 2}, {SP_SPRUCE, 1}, {SP_ASPEN, 0.5f}});
        case BI_COLD_MOUNTAIN_FOREST: return pick({{SP_FIR, 2}, {SP_SPRUCE, 2}, {SP_LARCH, 1}});
        case BI_KRUMMHOLZ: case BI_SUBALPINE_MEADOW: return pick({{SP_FIR, 1}, {SP_LARCH, 1}, {SP_BRISTLECONE, 1}});
        case BI_ESKER_FOREST: return pick({{SP_PINE, 2}, {SP_SPRUCE, 1}, {SP_BIRCH, 1}});
        case BI_BOREAL_LAKES: case BI_MUSKEG: case BI_BOREAL_KARST: return pick({{SP_SPRUCE, 2}, {SP_BIRCH, 1}, {SP_LARCH, 1}});
        case BI_BOREAL_FLOODPLAIN: return pick({{SP_ALDER, 2}, {SP_SPRUCE, 1}, {SP_BIRCH, 1}});
        case BI_LICHEN_WOODLAND: return pick({{SP_SPRUCE, 3}, {SP_LARCH, 1}});
        case BI_FJORDLAND: return pick({{SP_SPRUCE, 2}, {SP_BIRCH, 1}, {SP_FIR, 1}});
        case BI_ASPEN_PARKLAND: return SP_ASPEN;
        case BI_FOREST: return pick({{SP_OAK, 3}, {SP_BIRCH, 1}, {SP_MAPLE, 1}, {SP_BEECH, 1}, {SP_HAZEL, 0.3f}, {SP_POPLAR, 0.3f}, {SP_APPLE, 0.15f}, {SP_ASH, 0.8f}, {SP_ELM, 0.5f}, {SP_LINDEN, 0.5f}});
        case BI_MIXED_FOREST: return pick({{SP_OAK, 2}, {SP_SPRUCE, 1}, {SP_BIRCH, 1}, {SP_MAPLE, 1}, {SP_PINE, 1}, {SP_ALDER, 0.2f}, {SP_ASH, 0.5f}, {SP_LINDEN, 0.5f}, {SP_HEMLOCK, 0.6f}});
        case BI_OLD_FOREST: return pick({{SP_OAK, 3}, {SP_BEECH, 2}, {SP_MAPLE, 1}, {SP_YEW, 0.6f}, {SP_CHESTNUT, 0.6f}, {SP_LINDEN, 0.6f}});
        case BI_BEECH_FOREST: return SP_BEECH;
        case BI_MAPLE_FOREST: return pick({{SP_RED_MAPLE, 2}, {SP_MAPLE, 1}});
        case BI_BLUEBELL_WOOD: return pick({{SP_BEECH, 2}, {SP_OAK, 1}});
        case BI_COPPICE_WOOD: return pick({{SP_HAZEL, 2}, {SP_OAK, 1}, {SP_BEECH, 1}});
        case BI_HEDGEROW: return pick({{SP_OAK, 2}, {SP_HAZEL, 1}, {SP_APPLE, 0.4f}, {SP_CHERRY, 0.3f}, {SP_ELM, 0.8f}, {SP_ASH, 0.6f}, {SP_WALNUT, 0.3f}});
        case BI_TEMPERATE_RAINFOREST: return pick({{SP_SPRUCE, 2}, {SP_CEDAR, 2}, {SP_REDWOOD, 1}, {SP_HEMLOCK, 2}});
        case BI_COOL_RAINFOREST: return pick({{SP_CEDAR, 2}, {SP_SPRUCE, 2}, {SP_FIR, 1}, {SP_HEMLOCK, 2}, {SP_YEW, 0.4f}});
        case BI_GIANT_TREE_GROVE: return SP_REDWOOD;
        case BI_LAUREL_FOREST: return pick({{SP_LAUREL, 3}, {SP_TREE_FERN, 1}, {SP_DRAGON, 0.2f}});
        case BI_TEMPERATE_HIGHLAND_FOREST: return pick({{SP_FIR, 1}, {SP_BEECH, 1}, {SP_MAPLE, 1}, {SP_MONKEY_PUZZLE, 0.6f}, {SP_GINKGO, 0.3f}});
        case BI_OAK_PINE_HIGHLANDS: return pick({{SP_OAK, 1}, {SP_PINE, 1}});
        case BI_PINE_BARRENS: case BI_PINE_SAVANNA: return SP_PINE;
        case BI_RIPARIAN_WOODLAND: return pick({{SP_WILLOW, 2}, {SP_POPLAR, 1}, {SP_ALDER, 1}, {SP_OAK, 0.5f}});
        case BI_FLOODED_FOREST: return pick({{SP_CYPRESS, 2}, {SP_WILLOW, 1}});
        case BI_CYPRESS_SWAMP: return SP_CYPRESS;
        case BI_BAYOU: return pick({{SP_CYPRESS, 2}, {SP_WILLOW, 1}});
        case BI_TEMPERATE_SWAMP: return pick({{SP_WILLOW, 2}, {SP_CYPRESS, 1}, {SP_MAPLE, 1}, {SP_ALDER, 1}});
        case BI_TROPICAL_SWAMP: return pick({{SP_JUNGLE, 2}, {SP_MANGROVE, 1}});
        case BI_MANGROVE: case BI_MANGROVE_DELTA: return SP_MANGROVE;
        case BI_MEDITERRANEAN: return pick({{SP_OLIVE, 2}, {SP_CYPRESS, 1}, {SP_CORK, 1}, {SP_CEDAR, 0.5f}});
        case BI_OLIVE_HILLS: return SP_OLIVE;
        case BI_CORK_OAK: return SP_CORK;
        case BI_CHAPARRAL: return pick({{SP_JUNIPER, 1}, {SP_OAK, 1}});
        case BI_JUNIPER_WOODLAND: return pick({{SP_JUNIPER, 3}, {SP_BRISTLECONE, 2}});
        case BI_SCREE_ALPINE: case BI_COLD_DESERT: return SP_BRISTLECONE;
        case BI_WILD_ORCHARD: return pick({{SP_APPLE, 3}, {SP_CHERRY, 2}, {SP_OAK, 0.5f}, {SP_WALNUT, 1}, {SP_CHESTNUT, 1}});
        case BI_TERRACED_HILLS: return pick({{SP_CHERRY, 1}, {SP_CEDAR, 1}, {SP_GINKGO, 0.6f}});
        case BI_SUBTROPICAL_EVERGREEN: return pick({{SP_LAUREL, 1}, {SP_EUCALYPTUS, 1}, {SP_OAK, 1}, {SP_GINKGO, 0.5f}});
        case BI_WARM_FOREST: case BI_WARM_HEATH: return pick({{SP_EUCALYPTUS, 2}, {SP_OAK, 1}});
        case BI_SPICE_FOREST: return pick({{SP_JUNGLE, 2}, {SP_MAHOGANY, 1}, {SP_EBONY, 1}});
        case BI_MONSOON_FOREST: return pick({{SP_TEAK, 2}, {SP_MAHOGANY, 1}, {SP_JUNGLE, 1}, {SP_BANYAN, 0.6f}});
        case BI_TROPICAL_DRY_FOREST: return pick({{SP_ACACIA, 1}, {SP_TEAK, 1}, {SP_MAHOGANY, 0.5f}, {SP_BAOBAB, 0.2f}, {SP_BANYAN, 0.4f}, {SP_EBONY, 0.3f}});
        case BI_TROPICAL_RAINFOREST: case BI_LOWLAND_JUNGLE: case BI_KARST_JUNGLE: case BI_CENOTE_JUNGLE:
            return pick({{SP_JUNGLE, 3}, {SP_MAHOGANY, 1}, {SP_RUBBER, 1}, {SP_KAPOK, 0.5f}, {SP_TREE_FERN, 0.4f}, {SP_EBONY, 0.4f}, {SP_BANYAN, 0.3f}});
        case BI_JUNGLE_RIVER: case BI_VOLCANIC_JUNGLE: return pick({{SP_JUNGLE, 2}, {SP_BANANA, 1}, {SP_RUBBER, 0.5f}});
        case BI_PALM_GROVE: case BI_TROPICAL_COAST: return pick({{SP_COCONUT, 1}, {SP_PALM, 1}, {SP_BANANA, 0.3f}});
        case BI_OASIS: case BI_WADI: return pick({{SP_DATE_PALM, 3}, {SP_PALM, 1}});
        case BI_CLOUD_FOREST: return pick({{SP_TREE_FERN, 2}, {SP_JUNGLE, 1}, {SP_MAHOGANY, 1}});
        case BI_FERN_GULLY: return pick({{SP_TREE_FERN, 3}, {SP_EUCALYPTUS, 1}});
        case BI_TROPICAL_HIGHLAND: case BI_TEPUI: return pick({{SP_TREE_FERN, 1}, {SP_CEDAR, 1}, {SP_MONKEY_PUZZLE, 0.5f}});
        case BI_SINKHOLE_FOREST: case BI_WATERFALL_GORGE: return pick({{SP_TREE_FERN, 1}, {SP_JUNGLE, 1}, {SP_CEDAR, 1}});
        case BI_BAOBAB_SAVANNA: return pick({{SP_BAOBAB, 1}, {SP_ACACIA, 2}});
        case BI_SAVANNA: case BI_TREE_SAVANNA: return pick({{SP_ACACIA, 6}, {SP_BAOBAB, 0.3f}});
        case BI_THORNBUSH: return SP_ACACIA;
        case BI_JOSHUA_SCRUB: return SP_JOSHUA;
        case BI_FOG_DESERT: return SP_DRAGON;
        case BI_OAK_SAVANNA: return SP_OAK;
        case BI_BONSAI_CLIFFS: return pick({{SP_JUNIPER, 1}, {SP_PINE, 1}});
        default: return -1;
    }
}
static TreeSpot treeIn(const Gen& g, int cellX, int cellZ, float spawnX, float spawnZ) {
    TreeSpot t{};
    uint32_t h = ghash(cellX, cellZ, g.seed + 77);
    t.x = cellX * 7 + (int)(h % 7);  // anywhere in the cell, so dense forest isn't a planted grid
    t.z = cellZ * 7 + (int)((h >> 8) % 7);
    int s = g.surface(t.x, t.z);
    BlockId leaf;
    float p = std::min(0.8f, g.treeChance((float)t.x, (float)t.z, (float)s, leaf));  // (gaps even in thick forest)
    float sx = t.x - spawnX, sz = t.z - spawnZ;
    if (sx * sx + sz * sz < 40 * 40) p = std::max(p, 0.53f);  // wood within reach of the start
    if (sx * sx + sz * sz < 9 * 9) return t;                    // (but not on the spot itself: branches reach)
    float roll = ((h >> 16) & 255) / 255.0f;
    if (p < 0.3f && roll < 0.32f && roll >= p && s > SEA + 1) {
        // a green strip along rivers and streams, even through dry country (not on bare rock or in the cold)
        Gen::River rv = g.river((float)t.x, (float)t.z);
        if (rv.hw >= 0.8f && rv.d < rv.hw + 30) {
            float T2, M2;
            climateAt(g, (float)t.x, (float)t.z, (float)s, T2, M2);
            p = std::max(p, 0.32f * smoothstepf(rv.hw + 30, rv.hw + 6, rv.d) * smoothstepf(0.2f, 0.35f, T2) * (1 - bareAt(g, (float)t.x, (float)t.z, (float)s)));
        }
    }
    {   // palms along warm coasts
        if (s >= SEA + 2 && s <= SEA + 9 && roll < 0.3f && g.landBase((float)t.x, (float)t.z) < SEA + 12) {
            float T3, M3;
            climateAt(g, (float)t.x, (float)t.z, (float)s, T3, M3);
            if (T3 > 0.62f) { p = std::max(p, 0.22f); leaf = B_PALM_LEAVES; }
        }
    }
    t.ok = roll < p;
    if (!t.ok) return t;
    float tv = rnd(t.x, t.z, g.seed + 79);
    // the lusher the land, the more mixed the woods: other kinds of tree among the main one (no pines in the warm)
    float veg = vegAt(g, (float)t.x, (float)t.z, (float)s), T, M;
    climateAt(g, (float)t.x, (float)t.z, (float)s, T, M);
    const int tbi = g.biome((float)t.x, (float)t.z, (float)s);
    const bool pure = biomeDef(tbi).pure;  // (stands of one kind: birch wood, larch taiga, pine barrens...)
    if (!pure && leaf != B_MUSH_CAP_RED && rnd(t.x, t.z, g.seed + 84) < 0.45f * smoothstepf(0.55f, 0.9f, veg)) {
        // (sour ground leans to birch and pine, sweet ground to broadleaf oak)
        float k = rnd(t.x, t.z, g.seed + 85) + (phAt(g, (float)t.x, (float)t.z, (float)s) - 0.5f) * 0.6f;
        leaf = k > 0.55f ? B_LEAVES : k > 0.25f || T > 0.55f ? B_BIRCH_LEAVES : B_NEEDLES;
    }
    // the warm and wet kinds: acacia on savanna, jungle trees in rainforest, willows in wetlands and by rivers
    if (!pure && leaf != B_MUSH_CAP_RED && leaf != B_PALM_LEAVES) {
        int bi = tbi;
        if (biomeBase(bi) == BI_SAVANNA || (T > 0.62f && M < 0.4f && veg < 0.62f)) leaf = B_ACACIA_LEAVES;
        else if (T > 0.7f && veg > 0.78f && leaf != B_BIRCH_LEAVES && rnd(t.x, t.z, g.seed + 88) < 0.75f) leaf = B_JUNGLE_LEAVES;
        else if (T > 0.3f && (biomeBase(bi) == BI_MARSH || wetAt(g, (float)t.x, (float)t.z) > 0.85f) && rnd(t.x, t.z, g.seed + 87) < 0.4f) leaf = B_WILLOW_LEAVES;
    }
    t.kind = leaf == B_LEAVES ? 0 : leaf == B_BIRCH_LEAVES ? 1 : leaf == B_ACACIA_LEAVES ? 4 : leaf == B_JUNGLE_LEAVES ? 5 : leaf == B_WILLOW_LEAVES ? 6 : leaf == B_PALM_LEAVES ? 7 : leaf == B_AUTUMN_LEAVES ? 0 : 2;  // (maple: an oak's shape; larch: a pine's)  oak, birch, pine, (3 mushroom), acacia, jungle, willow, palm
    t.log = t.kind == 0 || t.kind == 6 ? B_LOG : t.kind == 1 ? B_BIRCH_LOG : t.kind == 4 ? B_ACACIA_LOG : t.kind == 5 ? B_JUNGLE_LOG : t.kind == 7 ? B_PALM_LOG : B_PINE_LOG;
    if (leaf == B_PALM_LEAVES && (tbi == BI_OASIS || tbi == BI_WADI) && rnd(t.x, t.z, g.seed + 93) < 0.75f) {  // (desert palms are date palms)
        leaf = B_DATE_PALM_FRONDS; t.log = B_DATE_PALM_LOG; t.sp = SP_DATE_PALM;
    } else if (leaf == B_PALM_LEAVES && rnd(t.x, t.z, g.seed + 92) < 0.5f) { leaf = B_COCONUT_FRONDS; t.sp = SP_COCONUT; }
    if (leaf != B_MUSH_CAP_RED && leaf != B_PALM_LEAVES && leaf != B_COCONUT_FRONDS && leaf != B_DATE_PALM_FRONDS) {  // each biome's own species (the tree roster)
        int sp = treeSpeciesFor(tbi, rnd(t.x, t.z, g.seed + 91));
        if (sp >= 0) { const TreeSpecies& d = TREE_SPECIES[sp]; leaf = d.leaf; t.log = d.log; t.kind = d.kind; t.sp = sp; }
    }
    t.leaf = leaf;
    // (autumn colours come with the seasons later, not from generation)
    // (now and then a giant mushroom among the trees where the fungi are richest, not only in mushroom woods)
    if (leaf != B_MUSH_CAP_RED && rnd(t.x, t.z, g.seed + 86) < 0.04f && fungiAt(g, (float)t.x, (float)t.z, (float)s) > 0.6f) leaf = B_MUSH_CAP_RED;
    if (leaf == B_MUSH_CAP_RED) { t.kind = 3; t.leaf = tv < 0.5f ? B_MUSH_CAP_RED : tv < 0.88f ? B_MUSH_CAP_BROWN : B_MUSH_CAP_WHITE; }
    // big trees: a tall spruce or a broad oak, more of them the lusher it is; in the lushest warm, wet land
    // (rainforest) giants stand over the canopy
    t.size = (t.kind != 1 && t.kind != 3 && t.kind != 4 && t.kind != 7 && tv > lerpf(0.86f, 0.6f, smoothstepf(0.6f, 0.92f, veg))) ? 1 : 0;
    if (t.size && (t.kind == 0 || t.kind == 5) && veg > 0.82f && T > 0.5f && tv > (t.kind == 5 ? 0.65f : 0.8f)) t.size = 2;
    t.trunk = 4 + (int)((h >> 24) % 3) + (t.kind == 2 ? 2 : 0);
    if (t.size) t.trunk += t.kind == 2 ? 6 + (int)((h >> 28) % 6) : 3;
    if (t.size == 2) t.trunk = 15 + (int)((h >> 26) % 9);
    if (t.kind == 3) t.trunk = 5 + (int)((h >> 24) % 7);  // giant mushroom stem
    if (t.kind == 7) t.trunk = 6 + (int)((h >> 24) % 5);  // palm
    if (t.kind == 4) t.trunk = 4 + (int)((h >> 24) % 3);  // acacia
    t.base = s + 1;
    if ((g.waterTop(t.x, t.z, s) >= s - 1 && t.kind != 6) || s <= SEA + 1) t.ok = false;  // not in or at the edge of water (willows may)
    if (s > 380 + (int)((h & 15) * 2)) t.ok = false;                       // treeline (ragged)
    Gen::River r = g.river((float)t.x, (float)t.z);
    if (r.d < r.hw + 3) t.ok = false;
    if (t.ok && magmaHeat(g, (float)t.x, (float)t.z) > 0.45f) t.ok = false;  // (nothing grows on the hot ground)
    if (t.ok) {
        CaveIn ci[2];
        int n = caveInNear(g, (float)t.x, (float)t.z, (float)t.x, (float)t.z, ci, 2);
        for (int i = 0; i < n; i++) if (caveInD(g, ci[i], t.x + 0.5f, t.z + 0.5f) < 2.6f) t.ok = false;  // (not on a cave-in's brink)
    }
    for (int j = (int)std::floor((t.z - 130.0f) / ERO_CELL); t.ok && j <= (int)std::floor((t.z + 130.0f) / ERO_CELL); j++)
        for (int i = (int)std::floor((t.x - 130.0f) / ERO_CELL); i <= (int)std::floor((t.x + 130.0f) / ERO_CELL); i++) {
            EroSite e = eroIn(g, i, j);
            float d;
            if (e.slide && slideMark(g, e.s, (float)t.x, (float)t.z, d) && d > 0.2f) t.ok = false;  // (a slide swept it away)
        }
    for (int j = fdiv(t.z, SEEP_CELL) - 1; t.ok && j <= fdiv(t.z, SEEP_CELL) + 1; j++)
        for (int i = fdiv(t.x, SEEP_CELL) - 1; i <= fdiv(t.x, SEEP_CELL) + 1; i++) {
            Seep e = seepIn(g, i, j);
            if (e.ok && std::hypot(t.x - e.x, t.z - e.z) < e.r + 2.5f) t.ok = false;  // (not in a spring or tar pit)
        }
    return t;
}

// Ice in the coldest places: on a very cold sea, floes and then a solid shelf standing out of the water; icebergs
// drifting in cold seas; on cold flat land, clusters of ice spikes; on cold high ground, glaciers (see column).
// Sets the column's ice run (lo..hi, inclusive) or leaves it empty.
static void iceAt(const Gen& g, int x, int z, int h, int wt, float T, Chunk::Col& k) {
    if (T > 0.17f) return;
    bool sea = wt == SEA && h < SEA;
    if (sea) {
        // the shelf: a broad plain of ice a few blocks above the water, ragged at its seaward edge
        float edge = smoothstepf(0.04f, -0.05f, T) + (vnoise(x / 60.0f, z / 60.0f, g.seed + 801) - 0.5f) * 0.35f;
        if (edge > 0.5f) {
            int top = SEA + 2 + (int)(5 * vnoise(x / 220.0f, z / 220.0f, g.seed + 802) * smoothstepf(0.5f, 0.8f, edge));
            k.ice = B_ICE; k.iceLo = (int16_t)std::max(h + 1, SEA - 8); k.iceHi = (int16_t)top;
            return;
        }
        // icebergs: one candidate per 140-block cell, more often the colder the sea
        int cx = (int)std::floor(x / 140.0f), cz = (int)std::floor(z / 140.0f);
        for (int j = cz - 1; j <= cz + 1; j++)
            for (int i = cx - 1; i <= cx + 1; i++) {
                if (rnd(i, j, g.seed + 803) > 0.45f * smoothstepf(0.17f, 0.02f, T)) continue;
                float bx = (i + 0.2f + 0.6f * rnd(i, j, g.seed + 804)) * 140, bz = (j + 0.2f + 0.6f * rnd(i, j, g.seed + 805)) * 140;
                float r = 6 + 14 * rnd(i, j, g.seed + 806), up = 5 + 22 * rnd(i, j, g.seed + 807);
                float d = std::sqrt((x - bx) * (x - bx) + (z - bz) * (z - bz)) / r + (vnoise(x / 5.0f, z / 5.0f, g.seed + 808) - 0.5f) * 0.35f;
                if (d >= 1) continue;
                int hi = SEA + (int)(up * std::pow(1 - d * d, 0.8f)), lo = std::max(h + 1, SEA - (int)(up * 2.5f * (1 - d * d)));
                if (hi <= SEA) hi = SEA;
                k.ice = B_PACKED_ICE; k.iceLo = (int16_t)lo; k.iceHi = (int16_t)hi;
                return;
            }
        // floes: broken sea ice on the surface
        if (T < 0.1f && vnoise(x / 18.0f, z / 18.0f, g.seed + 809) > 0.45f + 2.5f * T) { k.ice = B_ICE; k.iceLo = k.iceHi = SEA; }
        return;
    }
    // ice spikes: on very cold, lowish, fairly flat land, clusters of tall needles of packed ice
    if (wt <= h && T < -0.06f && h < 260) {
        if (vnoise(x / 400.0f, z / 400.0f, g.seed + 811) < 0.45f) return;  // (in fields, not everywhere)
        int cx = (int)std::floor(x / 13.0f), cz = (int)std::floor(z / 13.0f);
        float best = 0;
        for (int j = cz - 1; j <= cz + 1; j++)
            for (int i = cx - 1; i <= cx + 1; i++) {
                if (rnd(i, j, g.seed + 812) > 0.45f) continue;
                float sx = (i + rnd(i, j, g.seed + 813)) * 13, sz = (j + rnd(i, j, g.seed + 814)) * 13;
                float r = 1.2f + 2.3f * rnd(i, j, g.seed + 815), hgt = 6 + 34 * std::pow(rnd(i, j, g.seed + 816), 1.6f);
                float d = std::sqrt((x - sx) * (x - sx) + (z - sz) * (z - sz)) / r;
                if (d < 1) best = std::max(best, hgt * std::pow(1 - d, 1.3f));
            }
        if (best >= 1) { k.ice = B_PACKED_ICE; k.iceLo = (int16_t)(h + 1); k.iceHi = (int16_t)(h + (int)best); }
    }
}

bool Gen::iceRun(int x, int z, int h, int water, int& lo, int& hi, BlockId& block) const {
    float T, M;
    climateAt(*this, (float)x, (float)z, (float)std::max(h, (int)SEA), T, M);
    Chunk::Col k{};
    iceAt(*this, x, z, h, water, T, k);
    if (!k.ice) return false;
    lo = k.iceLo; hi = k.iceHi; block = k.ice;
    return true;
}


// Plant communities: what covers the ground, by climate, soil, cover and the edges between biomes (richest where
// two meet): ferns and shrubs and berry bushes under the woods, flower meadows in patches of one colour or
// another, heather on cold peat, cactus, dead bush and succulents in hot dry sand; in warm shallow seas coral
// reefs, in mild ones seagrass beds.
static int caveThemeAt(const Gen& g, int x, int y, int z);
static void plantCommunity(const Gen& g, int x, int z, int h, int wt, bool under, int bi, float T, float M, Chunk::Col& k) {
    const uint32_t S = g.seed;
    if (under) {
        int dep = wt - h;
        if (wt > SEA) return;
        bool floor = k.top == B_SAND || k.top == B_GRAVEL || isRock(k.top);
        if (dep >= 2 && dep <= 16 && T > 0.66f && floor && vnoise(x / 14.0f, z / 14.0f, S + 1641) > 0.45f)
            k.top = vnoise(x / 5.0f, z / 5.0f, S + 1642) < 0.5f ? B_CORAL_RED : B_CORAL_YELLOW;
        else if (dep >= 1 && dep <= 12 && T > 0.3f && k.top == B_SAND && vnoise(x / 20.0f, z / 20.0f, S + 1643) > 0.5f) k.top = B_SEAGRASS_BED;
        return;
    }
    if (k.cover != B_TALLGRASS && k.cover != B_AIR) return;
    float r = rnd(x, z, S + 1631), r2 = rnd(x, z, S + 1632);
    bool soil0 = k.top == B_GRASS || k.top == B_LUSH_GRASS || k.top == B_DRY_GRASS || k.top == B_SANDY_GRASS;
    if (soil0) {
        int st = disturbAt(g, (float)x, (float)z);
        if (st == 5 && r < 0.12f) { k.cover = B_FERN; }  // (old growth: ferny floor)
        if (st == 1) {  // fresh burn: ash and dry grass, charred sticks
            k.top = r < 0.5f ? B_ASH : B_DRY_GRASS; k.cover = r2 < 0.1f ? B_FALLEN_STICKS : B_AIR; return;
        }
        if (st == 2) { k.cover = r < 0.75f ? B_TALLGRASS : r < 0.85f ? B_FLOWERS_R : B_AIR; return; }  // (fireweed and grass)
        if (st == 3) { k.cover = r < 0.35f ? B_SHRUB : r < 0.45f ? B_BERRY_BUSH : r < 0.8f ? B_TALLGRASS : B_AIR; return; }
        // fairy rings: where the fungi layer is rich, mushrooms in circles a few blocks across
        float fu = fungiAt(g, (float)x, (float)z, (float)h);
        if (fu > 0.35f) {
            int cx = fdiv(x, 24), cz = fdiv(z, 24);
            if (rnd(cx, cz, S + 3311) < fu * 0.6f) {
                float px = cx * 24 + 8 + rnd(cx, cz, S + 3312) * 8, pz = cz * 24 + 8 + rnd(cx, cz, S + 3313) * 8, rr = 2.5f + 4 * rnd(cx, cz, S + 3314);
                float d = std::hypot(x + 0.5f - px, z + 0.5f - pz);
                if (std::fabs(d - rr) < 0.55f && r < 0.85f) { k.cover = B_MUSHROOMS; return; }
            }
        }
    }
    // what's under shows on top: over themed caves near the surface, a hint of them
    if (soil0 || k.top == B_SAND || isRock(k.top)) {
        int th = caveThemeAt(g, x, h - 30, z);
        float hr = rnd(x, z, S + 3321);
        switch (th) {
            case Gen::CT_GIANT_MUSH: case Gen::CT_MYCELIUM: case Gen::CT_GLOWFUNGUS: case Gen::CT_SPORE: case Gen::CT_ROT:
                if (hr < 0.06f && soil0) { k.cover = th == Gen::CT_SPORE ? B_PUFFBALL : th == Gen::CT_GLOWFUNGUS ? B_GLOWCAP : B_MUSHROOMS; return; } break;
            case Gen::CT_GLACIER: case Gen::CT_FROST: case Gen::CT_FROZEN:
                if (hr < 0.08f) { k.top = B_SNOW; return; } break;
            case Gen::CT_SULFUR: if (hr < 0.05f) { k.top = B_SULFUR; k.cover = B_AIR; return; } break;
            case Gen::CT_MOSS: case Gen::CT_ROOT: case Gen::CT_VINE: case Gen::CT_GLOWPLANT:
                if (hr < 0.08f && soil0) { k.cover = B_FERN; return; } break;
            case Gen::CT_SHARD: case Gen::CT_RICH: if (hr < 0.03f) { k.cover = B_LOOSE_STONES; return; } break;
            case Gen::CT_NEST: case Gen::CT_LAIR: case Gen::CT_BLIGHT:
                if (hr < 0.012f) { k.cover = B_BONES; return; } if (hr < 0.02f && th == Gen::CT_NEST) { k.cover = B_WEB; return; } break;
            default: break;
        }
    }
    if ((k.top == B_SAND || k.top == B_DRY_GRASS || k.top == B_SANDY_GRASS) && M < 0.32f && T > 0.5f) {  // hot dry country
        if (r < 0.012f) k.cover = B_CACTUS;
        else if (r < 0.04f) k.cover = B_DEAD_BUSH;
        else if (r < 0.058f) k.cover = B_SUCCULENT;
        return;
    }
    bool soil = k.top == B_GRASS || k.top == B_LUSH_GRASS || k.top == B_DRY_GRASS || k.top == B_PEAT || k.top == B_SANDY_GRASS;
    if (!soil) return;
    float veg = vegAt(g, (float)x, (float)z, (float)h);
    float edge = g.biome((float)(x + 9), (float)(z + 7), (float)h) != bi ? 1.0f : 0.0f;  // (an ecotone: more kinds, more of them)
    if (T < 0.3f) {  // cold: heath and berries
        if ((k.top == B_PEAT || k.top == B_DRY_GRASS || biomeBase(bi) == BI_HEATH || biomeBase(bi) == BI_TUNDRA) && r < 0.28f + 0.1f * edge) k.cover = B_HEATHER;
        else if (r2 < 0.03f + 0.02f * edge) k.cover = B_BERRY_BUSH;
        return;
    }
    if (veg > 0.62f) {  // under the woods: ferns (the damper the more), shrubs, berry bushes
        if (r < 0.08f + 0.3f * smoothstepf(0.4f, 0.8f, M)) k.cover = B_FERN;
        else if (r2 < 0.06f + 0.04f * edge) k.cover = T > 0.4f && r2 < 0.025f ? B_BERRY_BUSH : B_SHRUB;
        else if (edge > 0 && r2 > 0.95f) k.cover = B_FLOWERS_Y;
        return;
    }
    // open country: flower patches (each patch one colour, warm country redder), shrubs scattered, more at edges
    float patch = vnoise(x / 9.0f, z / 9.0f, S + 1633) + 0.08f * edge;
    if (patch > 0.68f && r < 0.55f) {
        float c = vnoise(x / 40.0f, z / 40.0f, S + 1634) + (T - 0.55f) * 0.5f;
        k.cover = c < 0.4f ? B_FLOWERS_B : c < 0.66f ? B_FLOWERS_Y : B_FLOWERS_R;
    } else if (r2 < 0.015f + 0.04f * smoothstepf(0.35f, 0.62f, veg) + 0.03f * edge) k.cover = B_SHRUB;
    else if (edge > 0 && r2 > 0.97f) k.cover = B_FLOWERS_R;
}
// Each biome's own small things on the ground, after the plant communities: its signature cover (lavender in rows,
// bluebells under the beeches, heather on the moors, sagebrush, cactus, bones on the skeleton coast, sulfur round
// the fumaroles, frost crystals on the ice...) and a few ground patches (moss in the rainforests, lichen on the
// tundra, ash in burned taiga). On the sea floor: nodules, coral and seagrass by biome.
// Plants that stand under water on the bed (the cell is still water to swim in: see isWaterPlant)
static inline bool underCover(BlockId b) { return isWaterPlant(b) || b == B_STARFISH || (b >= B_BRAIN_CORAL && b <= B_ENCRUSTING_SPONGE); }
// How many blocks tall a ground cover stands (cactus, bamboo, cane, maize, papyrus, 2-high grass, kelp)
static inline int tallCoverH(BlockId b, int wx, int wz, uint32_t seed) {
    switch (b) {
        case B_CACTUS: return 1 + (int)(rnd(wx, wz, seed + 1635) * 3.0f);
        case B_BAMBOO: return 3 + (int)(rnd(wx, wz, seed + 1638) * 5.0f);
        case B_SUGAR_CANE: return 2 + (int)(rnd(wx, wz, seed + 1639) * 2.0f);
        case B_WILD_MAIZE: case B_PAPYRUS: case B_DOUBLE_GRASS: return 2;
        case B_KELP: return 3 + (int)(rnd(wx, wz, seed + 1640) * 14.0f);
        default: return 1;
    }
}
static void biomeFlora(const Gen& g, int x, int z, bool under, int bi, Chunk::Col& k) {
    const uint32_t S = g.seed;
    const float r = rnd(x, z, S + 3801), r2 = rnd(x, z, S + 3803);
    const float pp = 0.3f + 1.4f * vnoise(x / 11.0f, z / 11.0f, S + 3802);  // (patches, not even scatter)
    const float big = vnoise(x / 23.0f, z / 23.0f, S + 3804);
    // each biome's own ground: a mix of a few blocks in patches (R_ the local bedrock), over the generic ground
    constexpr BlockId R_ = 0xFFFE;
    auto mix = [&](float sc, std::initializer_list<std::pair<BlockId, float>> L) -> BlockId {
        float v = 0.75f * vnoise(x / sc, z / sc, S + 3811) + 0.25f * vnoise(x / (sc * 0.3f), z / (sc * 0.3f), S + 3812) + (rnd(x, z, S + 3813) - 0.5f) * 0.08f;
        v = clampf(0.5f + (v - 0.5f) * 2.3f, 0, 0.9999f);  // (smooth noise bunches in the middle: stretch it to about even shares)
        float tot = 0;
        for (auto& p : L) tot += p.second;
        float t = v * tot;
        for (auto& p : L) { if (t < p.second) return p.first == R_ ? g.rockAt(x, k.ground, z) : p.first; t -= p.second; }
        return L.begin()->first;
    };
    if (under) {
        bool floor = k.top == B_SAND || k.top == B_GRAVEL || k.top == B_MUD || k.top == B_CLAY || k.top == B_NODULES || k.top == B_SILT || isRock(k.top);
        if (!floor) return;
        BlockId nb = 0;
        switch (bi) {
            case BI_NODULE_FIELD: nb = mix(6, {{B_NODULES, 0.6f}, {B_CLAY, 0.4f}}); break;
            case BI_ABYSSAL_PLAIN: nb = mix(14, {{B_CLAY, 0.8f}, {B_NODULES, 0.2f}}); break;
            case BI_OCEAN_TRENCH: nb = mix(10, {{B_CLAY, 0.55f}, {B_BASALT, 0.45f}}); break;
            case BI_MID_OCEAN_RIDGE: nb = mix(7, {{B_PILLOW_BASALT, 0.6f}, {B_BASALT, 0.3f}, {B_BLACK_SAND, 0.1f}}); break;
            case BI_SEAMOUNT: nb = mix(8, {{B_PILLOW_BASALT, 0.5f}, {B_BASALT, 0.3f}, {B_NODULES, 0.2f}}); break;
            case BI_COLD_SEEP: nb = mix(5, {{B_LIMESTONE, 0.4f}, {B_MUD, 0.4f}, {B_CLAY, 0.2f}}); break;
            case BI_CONTINENTAL_SLOPE: nb = mix(12, {{B_SILT, 0.6f}, {B_CLAY, 0.4f}}); break;
            case BI_CONTINENTAL_SHELF: nb = mix(12, {{B_SAND, 0.6f}, {B_SILT, 0.4f}}); break;
            case BI_SUBMARINE_CANYON: nb = mix(6, {{B_GRAVEL, 0.5f}, {B_COBBLE, 0.3f}, {R_, 0.2f}}); break;
            case BI_WHALE_FALL_GROUNDS: nb = mix(9, {{B_CLAY, 0.7f}, {B_SILT, 0.3f}}); break;
            case BI_WARM_OCEAN: nb = mix(10, {{B_SAND, 0.7f}, {B_LIMESTONE, 0.3f}}); break;
            case BI_COLD_OCEAN: case BI_ICEBERG_SEA: case BI_FROZEN_SEA: case BI_ICE_SHELF: nb = mix(9, {{B_GRAVEL, 0.5f}, {B_SILT, 0.3f}, {B_COBBLE, 0.2f}}); break;
            case BI_SHALLOW_SEA: case BI_SANDBAR_SHOALS: nb = B_SAND; break;
            case BI_ROCKY_INTERTIDAL: nb = mix(5, {{R_, 0.6f}, {B_GRAVEL, 0.4f}}); break;
            case BI_KELP_FOREST: nb = mix(6, {{B_GRAVEL, 0.4f}, {R_, 0.3f}, {B_SEAGRASS_BED, 0.3f}}); break;
            case BI_SEAGRASS_MEADOW: nb = mix(6, {{B_SEAGRASS_BED, 0.7f}, {B_SAND, 0.3f}}); break;
            case BI_WARM_REEF: nb = mix(5, {{B_SAND, 0.55f}, {B_CORAL_YELLOW, 0.25f}, {B_CORAL_RED, 0.2f}}); break;
            case BI_CORAL_REEF: nb = mix(4, {{B_CORAL_RED, 0.4f}, {B_CORAL_YELLOW, 0.4f}, {B_LIMESTONE, 0.2f}}); break;
            case BI_BLUE_HOLE_SEA: nb = mix(6, {{B_LIMESTONE, 0.5f}, {B_CORAL_YELLOW, 0.3f}, {B_SAND, 0.2f}}); break;
            case BI_TROPICAL_LAGOON: case BI_LAGOON_COAST: nb = mix(6, {{B_SAND, 0.6f}, {B_SEAGRASS_BED, 0.3f}, {B_MUD, 0.1f}}); break;
            case BI_CORAL_ATOLL: nb = mix(5, {{B_SAND, 0.5f}, {B_CORAL_RED, 0.25f}, {B_LIMESTONE, 0.25f}}); break;
            default: break;
        }
        if (nb) k.top = nb;
        // life on the bed: kelp, sea grass, corals, sponges and the rest; weeds in fresh water; things floating on the top
        const int depth = k.water - k.ground;
        const float r3 = rnd(x, z, S + 3921), d3 = vnoise(x / 7.0f, z / 7.0f, S + 3922);
        auto pickD = [&](std::initializer_list<BlockId> L) { int n = (int)L.size(); return L.begin()[std::min(n - 1, (int)(d3 * n * 1.15f) % n)]; };
        BlockId wp = 0;
        const bool fresh = k.water > SEA || k.liq == B_WATER || k.liq == B_MUDDY_WATER;
        if (depth >= 2) switch (bi) {
            case BI_KELP_FOREST: case BI_COLD_KELP_COAST: wp = r3 < 0.4f ? B_KELP : r3 < 0.44f ? B_SEA_URCHIN : r3 < 0.46f ? B_STARFISH : 0; break;
            case BI_SEAGRASS_MEADOW: case BI_SANDBAR_SHOALS: wp = r3 < 0.45f ? B_EELGRASS : r3 < 0.47f ? B_STARFISH : 0; break;
            case BI_CORAL_REEF: case BI_WARM_REEF: case BI_CORAL_ATOLL: case BI_BLUE_HOLE_SEA:
                if (r3 < (bi == BI_CORAL_REEF ? 0.5f : 0.3f)) wp = pickD({B_BRANCH_CORAL, B_FAN_CORAL, B_BRAIN_CORAL, B_SOFT_CORAL, B_TABLE_CORAL, B_TUBE_SPONGE, B_BARREL_SPONGE, B_ANEMONE, B_ENCRUSTING_SPONGE, B_GIANT_CLAM});
                break;
            case BI_TROPICAL_LAGOON: case BI_LAGOON_COAST: wp = r3 < 0.2f ? B_EELGRASS : r3 < 0.23f ? B_GIANT_CLAM : r3 < 0.25f ? B_STARFISH : 0; break;
            case BI_ROCKY_INTERTIDAL: if (r3 < 0.16f) wp = pickD({B_ANEMONE, B_SEA_URCHIN, B_STARFISH, B_SEA_LETTUCE}); break;
            case BI_SHALLOW_SEA: case BI_WARM_OCEAN: case BI_CONTINENTAL_SHELF: case BI_COLD_OCEAN: if (r3 < 0.04f) wp = pickD({B_SEA_LETTUCE, B_STARFISH, B_SEA_URCHIN}); break;
            case BI_COLD_SEEP: case BI_WHALE_FALL_GROUNDS: case BI_SEAMOUNT: if (r3 < 0.03f) wp = pickD({B_TUBE_SPONGE, B_BARREL_SPONGE}); break;
            default: if (fresh && r3 < 0.2f) wp = pickD({B_POND_WEED, B_HORNWORT, B_EELGRASS}); break;
        }
        if (wp) k.cover = wp;
        if (fresh && depth <= 3) {  // on the top of still, shallow fresh water
            switch (bi) {
                case BI_BAYOU: case BI_TROPICAL_SWAMP: case BI_OASIS: case BI_FLOODED_FOREST: case BI_WARM_FLOODPLAIN: case BI_JUNGLE_RIVER: case BI_TERRACED_HILLS:
                    k.floatP = d3 < 0.55f ? B_LOTUS : B_LILY_PAD; break;
                case BI_MARSH: case BI_TEMPERATE_SWAMP: case BI_CYPRESS_SWAMP: case BI_REED_BED: case BI_FEN: case BI_COOL_FEN: case BI_WET_MEADOW:
                    k.floatP = d3 < 0.5f ? B_DUCKWEED : B_LILY_PAD; break;
                default: break;
            }
        }
        return;
    }
    if (k.cover != B_AIR && k.cover != B_TALLGRASS) return;
    {   // the land's ground mix by biome (not on special ground: pools, springs, cliffs, quicksand, salt crust)
        BlockId t0 = k.top;
        bool soft0 = t0 == B_GRASS || t0 == B_LUSH_GRASS || t0 == B_DRY_GRASS || t0 == B_SANDY_GRASS || t0 == B_DIRT || t0 == B_MOSS || t0 == B_PEAT ||
                     t0 == B_MUD || t0 == B_CLAY || t0 == B_SILT || t0 == B_LICHEN || t0 == B_LOAM || t0 == B_REGOLITH ||
                     t0 == B_PODZOL || t0 == B_CHERNOZEM || t0 == B_LOESS || t0 == B_TERRA_ROSSA;
        bool grit0 = t0 == B_SAND || t0 == B_GRAVEL;
        bool cold0 = t0 == B_SNOW || t0 == B_PACKED_ICE;
        int bb = biomeBase(bi);
        bool gritOk = bb == BI_DESERT || bb == BI_TUNDRA || bb == BI_ROCKY_PEAKS || bb == BI_SNOWY_PEAKS || bb == BI_ALPINE || k.ground > SEA + 3;
        bool snowy = bb == BI_SNOWY_PEAKS || bb == BI_TUNDRA || bb == BI_ROCKY_PEAKS || bi == BI_PARAMO || bi == BI_ALPINE_TUNDRA;
        if ((soft0 || (grit0 && gritOk) || (cold0 && snowy)) && k.cover != B_REEDS) {
            BlockId nb = 0;
            switch (bi) {
                // ice and snow
                case BI_SNOWY_PEAKS: nb = mix(9, {{B_SNOW, 0.75f}, {R_, 0.25f}}); break;
                case BI_SNOWFIELD: nb = B_SNOW; break;
                case BI_NUNATAK: nb = mix(16, {{B_SNOW, 0.5f}, {R_, 0.5f}}); break;
                case BI_CRYOCONITE: nb = mix(3, {{B_PACKED_ICE, 0.7f}, {B_SNOW, 0.2f}, {B_BASALT, 0.1f}}); break;
                case BI_GLACIER: nb = mix(8, {{B_PACKED_ICE, 0.6f}, {B_BLUE_ICE, 0.3f}, {B_SNOW, 0.1f}}); break;
                case BI_ICE_SHEET: nb = mix(14, {{B_PACKED_ICE, 0.7f}, {B_SNOW, 0.3f}}); break;
                case BI_ICE_SPIKES: nb = mix(7, {{B_SNOW, 0.6f}, {B_PACKED_ICE, 0.4f}}); break;
                case BI_ICE_CAVE_VALLEY: nb = mix(7, {{B_BLUE_ICE, 0.5f}, {B_PACKED_ICE, 0.3f}, {B_GRAVEL, 0.2f}}); break;
                case BI_PARAMO: nb = mix(6, {{B_DRY_GRASS, 0.6f}, {B_GRASS, 0.25f}, {B_PEAT, 0.15f}}); break;
                case BI_ALPINE_TUNDRA: nb = mix(6, {{B_LICHEN, 0.45f}, {B_GRAVEL, 0.25f}, {B_SNOW, 0.3f}}); break;
                case BI_SHATTERED_SUMMIT: nb = mix(5, {{B_SCREE, 0.5f}, {B_GRAVEL, 0.3f}, {R_, 0.2f}}); break;
                case BI_ROCK_GLACIER: nb = mix(6, {{B_COBBLE, 0.4f}, {B_SCREE, 0.3f}, {B_PACKED_ICE, 0.3f}}); break;
                case BI_SCREE_ALPINE: nb = mix(5, {{B_SCREE, 0.7f}, {B_GRAVEL, 0.3f}}); break;
                case BI_ROCKY_PEAKS: nb = mix(7, {{R_, 0.5f}, {B_GRAVEL, 0.3f}, {B_SCREE, 0.2f}}); break;
                case BI_POLAR_DESERT: nb = mix(8, {{B_GRAVEL, 0.5f}, {B_REGOLITH, 0.3f}, {B_SNOW, 0.2f}}); break;
                case BI_COLD_DESERT: nb = mix(9, {{B_GRAVEL, 0.5f}, {B_SAND, 0.3f}, {B_DRY_GRASS, 0.2f}}); break;
                case BI_COLD_DUNES: nb = mix(10, {{B_SAND, 0.7f}, {B_SNOW, 0.3f}}); break;
                case BI_GLACIER_FOREFIELD: nb = mix(7, {{B_GRAVEL, 0.5f}, {B_SILT, 0.3f}, {B_LICHEN, 0.2f}}); break;
                case BI_FROST_HEAVE: nb = mix(4, {{B_GRAVEL, 0.4f}, {B_GRASS, 0.3f}, {B_LICHEN, 0.3f}}); break;
                // deserts
                case BI_DESERT: case BI_DUNE_SEA: nb = B_SAND; break;
                case BI_REACTOR_VALLEY: nb = mix(9, {{B_SANDSTONE, 0.5f}, {B_SAND, 0.3f}, {B_RED_SANDSTONE, 0.2f}}); break;
                case BI_RED_DESERT: nb = mix(10, {{B_RED_SANDSTONE, 0.45f}, {B_SAND, 0.3f}, {B_CLAY, 0.25f}}); break;
                case BI_GLASS_DESERT: nb = mix(6, {{B_SAND, 0.55f}, {B_IMPACT_GLASS, 0.3f}, {B_BLACK_SAND, 0.15f}}); break;
                case BI_SKELETON_COAST: nb = mix(8, {{B_SAND, 0.6f}, {B_GRAVEL, 0.3f}, {B_BLACK_SAND, 0.1f}}); break;
                case BI_HAMADA: nb = mix(6, {{R_, 0.5f}, {B_GRAVEL, 0.3f}, {B_COBBLE, 0.2f}}); break;
                case BI_REG: nb = mix(9, {{B_GRAVEL, 0.7f}, {B_SAND, 0.3f}}); break;
                case BI_SEMI_DESERT: nb = mix(7, {{B_GRAVEL, 0.35f}, {B_SAND, 0.25f}, {B_DRY_GRASS, 0.25f}, {B_CALICHE, 0.15f}}); break;
                case BI_JOSHUA_SCRUB: nb = mix(7, {{B_SAND, 0.5f}, {B_GRAVEL, 0.3f}, {B_REGOLITH, 0.2f}}); break;
                case BI_SALT_FLAT: nb = mix(12, {{B_SALT, 0.8f}, {B_CLAY, 0.2f}}); break;
                case BI_PLAYA: nb = mix(12, {{B_CLAY, 0.7f}, {B_SILT, 0.3f}}); break;
                case BI_SALT_LAKE: nb = mix(10, {{B_SALT, 0.6f}, {B_CLAY, 0.25f}, {B_MUD, 0.15f}}); break;
                case BI_WADI: nb = mix(6, {{B_GRAVEL, 0.5f}, {B_SAND, 0.3f}, {B_SILT, 0.2f}}); break;
                case BI_YARDANG_FIELD: nb = mix(8, {{B_SAND, 0.5f}, {B_SANDSTONE, 0.5f}}); break;
                case BI_DUST_BOWL: nb = mix(12, {{B_SILT, 0.7f}, {B_DRY_GRASS, 0.3f}}); break;
                case BI_CANYONLANDS: case BI_DESERT_CANYONS: nb = mix(8, {{B_SANDSTONE, 0.6f}, {B_SAND, 0.4f}}); break;
                case BI_RED_ROCK: nb = mix(8, {{B_RED_SANDSTONE, 0.7f}, {B_SAND, 0.3f}}); break;
                case BI_HOODOO_VALLEY: nb = mix(7, {{B_CLAY, 0.5f}, {B_SANDSTONE, 0.3f}, {B_RED_SANDSTONE, 0.2f}}); break;
                case BI_CRATER_FIELD: nb = mix(6, {{B_GRAVEL, 0.5f}, {B_IMPACT_GLASS, 0.2f}, {R_, 0.3f}}); break;
                case BI_PETRIFIED_FOREST: nb = mix(8, {{B_DRY_GRASS, 0.4f}, {B_ASH, 0.35f}, {B_SAND, 0.25f}}); break;
                // grass and scrub
                case BI_BAOBAB_SAVANNA: nb = mix(10, {{B_DRY_GRASS, 0.7f}, {B_CLAY_SOIL, 0.3f}}); break;
                case BI_TERMITE_PLAINS: nb = mix(8, {{B_DRY_GRASS, 0.6f}, {B_CLAY_SOIL, 0.25f}, {B_LATERITE, 0.15f}}); break;
                case BI_STEPPE: nb = mix(12, {{B_DRY_GRASS, 0.7f}, {B_GRASS, 0.2f}, {B_SILT, 0.1f}}); break;
                case BI_OAK_SAVANNA: nb = mix(12, {{B_DRY_GRASS, 0.5f}, {B_GRASS, 0.5f}}); break;
                case BI_TREE_SAVANNA: nb = mix(12, {{B_DRY_GRASS, 0.7f}, {B_GRASS, 0.3f}}); break;
                case BI_HEDGEROW: nb = mix(10, {{B_GRASS, 0.7f}, {B_LUSH_GRASS, 0.3f}}); break;
                case BI_DRUMLIN_FIELD: nb = mix(9, {{B_GRASS, 0.7f}, {B_GRAVEL, 0.15f}, {B_DIRT, 0.15f}}); break;
                case BI_FOOTHILLS: nb = mix(10, {{B_GRASS, 0.6f}, {B_DRY_GRASS, 0.2f}, {B_GRAVEL, 0.2f}}); break;
                case BI_MEADOW: nb = mix(10, {{B_GRASS, 0.6f}, {B_LUSH_GRASS, 0.4f}}); break;
                case BI_SAGEBRUSH: nb = mix(8, {{B_DRY_GRASS, 0.45f}, {B_SILT, 0.25f}, {B_GRAVEL, 0.15f}, {B_CALICHE, 0.15f}}); break;
                case BI_LOESS_HILLS: nb = mix(9, {{B_DRY_GRASS, 0.45f}, {B_GRASS, 0.25f}, {B_LOESS, 0.3f}}); break;
                case BI_MEDITERRANEAN: nb = mix(8, {{B_DRY_GRASS, 0.5f}, {B_TERRA_ROSSA, 0.3f}, {B_LIMESTONE, 0.2f}}); break;
                case BI_LAVENDER_FIELDS: nb = mix(10, {{B_DRY_GRASS, 0.6f}, {B_LIMESTONE, 0.15f}, {B_TERRA_ROSSA, 0.25f}}); break;
                case BI_CORK_OAK: nb = mix(9, {{B_DRY_GRASS, 0.5f}, {B_SAND, 0.3f}, {B_CLAY_SOIL, 0.2f}}); break;
                case BI_OLIVE_HILLS: nb = mix(8, {{B_DRY_GRASS, 0.5f}, {B_LIMESTONE, 0.2f}, {B_TERRA_ROSSA, 0.3f}}); break;
                case BI_JUNIPER_WOODLAND: nb = mix(8, {{B_DRY_GRASS, 0.5f}, {B_REGOLITH, 0.3f}, {B_GRAVEL, 0.2f}}); break;
                case BI_WILD_VINES: nb = mix(8, {{B_GRASS, 0.5f}, {B_CLAY_SOIL, 0.3f}, {B_REGOLITH, 0.2f}}); break;
                case BI_TROPICAL_DRY_FOREST: nb = mix(9, {{B_DRY_GRASS, 0.6f}, {B_CLAY_SOIL, 0.2f}, {B_LATERITE, 0.2f}}); break;
                case BI_SUBTROPICAL_GRASSLAND: nb = mix(12, {{B_GRASS, 0.7f}, {B_LUSH_GRASS, 0.3f}}); break;
                case BI_RIVER_FLOODPLAIN: nb = mix(9, {{B_GRASS, 0.4f}, {B_LUSH_GRASS, 0.3f}, {B_SILT, 0.3f}}); break;
                case BI_KARST_TOWERS: nb = mix(7, {{B_LUSH_GRASS, 0.5f}, {B_LIMESTONE, 0.3f}, {B_GRASS, 0.2f}}); break;
                // woods
                case BI_FOREST: nb = mix(10, {{B_GRASS, 0.7f}, {B_LUSH_GRASS, 0.2f}, {B_DIRT, 0.1f}}); break;
                case BI_MIXED_FOREST: nb = mix(9, {{B_GRASS, 0.6f}, {B_DIRT, 0.2f}, {B_MOSS, 0.2f}}); break;
                case BI_TAIGA: nb = mix(8, {{B_GRASS, 0.4f}, {B_MOSS, 0.25f}, {B_PEAT, 0.1f}, {B_PODZOL, 0.25f}}); break;
                case BI_OLD_TAIGA: nb = mix(8, {{B_MOSS, 0.45f}, {B_PEAT, 0.25f}, {B_PODZOL, 0.3f}}); break;
                case BI_OLD_FOREST: nb = mix(8, {{B_MOSS, 0.5f}, {B_DIRT, 0.3f}, {B_LUSH_GRASS, 0.2f}}); break;
                case BI_LAUREL_FOREST: nb = mix(8, {{B_MOSS, 0.7f}, {B_LUSH_GRASS, 0.3f}}); break;
                case BI_GIANT_TREE_GROVE: nb = mix(9, {{B_MOSS, 0.5f}, {B_DIRT, 0.3f}, {B_PEAT, 0.2f}}); break;
                case BI_TEMPERATE_RAINFOREST: nb = mix(7, {{B_MOSS, 0.8f}, {B_MUD, 0.2f}}); break;
                case BI_COOL_RAINFOREST: nb = mix(7, {{B_MOSS, 0.6f}, {B_PEAT, 0.4f}}); break;
                case BI_WATERFALL_GORGE: nb = mix(6, {{B_MOSS, 0.6f}, {R_, 0.4f}}); break;
                case BI_SPRUCE_FIR: nb = mix(8, {{B_MOSS, 0.5f}, {B_DIRT, 0.3f}, {B_GRASS, 0.2f}}); break;
                case BI_PERMAFROST_FOREST: nb = mix(8, {{B_GRASS, 0.4f}, {B_PEAT, 0.3f}, {B_LICHEN, 0.3f}}); break;
                case BI_BOREAL_LAKES: nb = mix(9, {{B_GRASS, 0.5f}, {B_PEAT, 0.3f}, {B_SAND, 0.2f}}); break;
                case BI_BAMBOO_FOREST: nb = mix(8, {{B_DIRT, 0.4f}, {B_GRASS, 0.4f}, {B_LUSH_GRASS, 0.2f}}); break;
                case BI_ASPEN_PARKLAND: nb = mix(10, {{B_GRASS, 0.7f}, {B_LUSH_GRASS, 0.3f}}); break;
                case BI_FLOATING_ROCKS: case BI_BONSAI_CLIFFS: nb = mix(6, {{B_MOSS, 0.5f}, {R_, 0.3f}, {B_GRASS, 0.2f}}); break;
                // wetlands
                case BI_BAYOU: nb = mix(6, {{B_MUD, 0.5f}, {B_MUDDY_WATER, 0.3f}, {B_LUSH_GRASS, 0.2f}}); break;
                case BI_TEMPERATE_SWAMP: nb = mix(7, {{B_MUD, 0.5f}, {B_PEAT, 0.3f}, {B_GRASS, 0.2f}}); break;
                case BI_CYPRESS_SWAMP: nb = mix(6, {{B_MUD, 0.5f}, {B_MUDDY_WATER, 0.3f}, {B_PEAT, 0.2f}}); break;
                case BI_FLOODED_FOREST: nb = mix(6, {{B_MUD, 0.6f}, {B_MUDDY_WATER, 0.4f}}); break;
                case BI_COOL_FEN: nb = mix(6, {{B_PEAT, 0.6f}, {B_MOSS, 0.2f}, {B_MUD, 0.2f}}); break;
                // coasts
                case BI_TROPICAL_COAST: nb = mix(8, {{B_SAND, 0.7f}, {B_SANDY_GRASS, 0.3f}}); break;
                case BI_MACHAIR: nb = mix(9, {{B_SANDY_GRASS, 0.6f}, {B_GRASS, 0.4f}}); break;
                case BI_COLD_KELP_COAST: nb = mix(6, {{B_GRAVEL, 0.6f}, {B_COBBLE, 0.4f}}); break;
                default: break;
            }
            if (nb && nb != t0) {
                k.top = nb;
                bool plantable = nb == B_GRASS || nb == B_LUSH_GRASS || nb == B_DRY_GRASS || nb == B_SANDY_GRASS || nb == B_MOSS || nb == B_PEAT || nb == B_DIRT || nb == B_MUD || nb == B_LOAM || nb == B_CLAY_SOIL || nb == B_SILT || nb == B_PODZOL || nb == B_LOESS || nb == B_TERRA_ROSSA || nb == B_CHERNOZEM;
                if (!plantable && k.cover != B_LOOSE_STONES) k.cover = B_AIR;
            }
        }
    }
    const BlockId t = k.top;
    const bool turf = t == B_GRASS || t == B_LUSH_GRASS || t == B_DRY_GRASS || t == B_SANDY_GRASS;
    const bool soft = turf || t == B_PEAT || t == B_MOSS || t == B_LICHEN || t == B_DIRT || t == B_LOAM || t == B_MUD || t == B_SILT || t == B_CLAY_SOIL || t == B_MYCELIUM ||
                      t == B_PODZOL || t == B_CHERNOZEM || t == B_LOESS || t == B_TERRA_ROSSA;
    const bool grit = t == B_SAND || t == B_GRAVEL || t == B_GYPSUM || t == B_BLACK_SAND || t == B_CLAY || t == B_SILT || t == B_REGOLITH || t == B_SCREE || isRock(t);
    const bool ice = t == B_SNOW || t == B_PACKED_ICE || t == B_BLUE_ICE || t == B_ICE;
    auto C = [&](float p, BlockId b) { if (r < p) { k.cover = b; return true; } return false; };
    auto flowers = [&]() { float c = vnoise(x / 25.0f, z / 25.0f, S + 3805); return c < 0.4f ? B_FLOWERS_B : c < 0.62f ? B_FLOWERS_Y : B_FLOWERS_R; };
    switch (bi) {
        // meadows and grassland
        case BI_FLOWER_MEADOW: case BI_MACHAIR: if (soft && r < 0.42f * pp) k.cover = flowers(); break;
        case BI_FAIRY_MEADOW: if (soft) C(0.035f, B_PUFFBALL); break;
        case BI_LAVENDER_FIELDS: if (soft && (((x + (int)std::floor(z * 0.35f)) & 3) < 2) && r < 0.8f) k.cover = B_FLOWERS_B; break;
        case BI_SUNFLOWER_PLAINS: if (soft && r < 0.4f * pp) k.cover = B_FLOWERS_Y; break;
        case BI_TALLGRASS_PRAIRIE: if (soft) { if (r < 0.72f) k.cover = B_TALLGRASS; else if (r < 0.77f) k.cover = flowers(); } break;
        case BI_SHORTGRASS_PRAIRIE: case BI_STEPPE: case BI_COOL_STEPPE: case BI_WARM_STEPPE: case BI_TUNDRA_STEPPE:
            if (soft) { if (r < 0.32f) k.cover = B_TALLGRASS; else if (r < 0.335f) k.cover = B_DEAD_BUSH; } break;
        case BI_HEDGEROW: {
            int hx = ((x % 26) + 26) % 26, hz = ((z % 31) + 31) % 31;
            if (soft && (hx == 0 || hz == 0) && big > 0.25f) k.cover = r < 0.25f ? B_BERRY_BUSH : B_SHRUB;
            break;
        }
        case BI_WILD_ORCHARD: if (soft) { if (r < 0.06f) k.cover = B_BERRY_BUSH; else if (r < 0.12f) k.cover = flowers(); } break;
        case BI_OAK_SAVANNA: case BI_TERRACED_HILLS: if (soft) C(0.4f, B_TALLGRASS); break;
        case BI_CHALK_DOWNS: if (soft) { if (r < 0.08f) k.cover = flowers(); else if (r < 0.11f) k.cover = B_FLINT_PEBBLES; } break;
        case BI_LIMESTONE_PAVEMENT: C(0.1f, B_FERN); break;
        case BI_DRUMLIN_FIELD: case BI_ERRATIC_PLAIN: C(0.04f, B_LOOSE_STONES); break;
        case BI_RIVER_FLOODPLAIN: case BI_RIPARIAN_WOODLAND: case BI_BOREAL_FLOODPLAIN: case BI_WARM_FLOODPLAIN:
            if (soft) { if (r < 0.08f) k.cover = B_REEDS; else if (r < 0.45f) k.cover = B_TALLGRASS; } break;
        // woods
        case BI_FERN_GULLY: if (soft) C(0.55f, B_FERN); break;
        case BI_TEMPERATE_RAINFOREST: case BI_COOL_RAINFOREST: case BI_CLOUD_FOREST: case BI_LAUREL_FOREST: case BI_GIANT_TREE_GROVE:
            if (turf && big > 0.55f) k.top = B_MOSS;
            if (soft) { if (r < 0.3f) k.cover = B_FERN; else if (r < 0.32f) k.cover = B_MUSHROOMS; } break;
        case BI_OLD_FOREST: case BI_OLD_TAIGA:
            if (soft) { if (r < 0.15f) k.cover = B_FERN; else if (r < 0.2f) k.cover = B_FALLEN_STICKS; else if (r < 0.22f) k.cover = B_MUSHROOMS; } break;
        case BI_BEECH_FOREST: if (soft) k.cover = r < 0.06f ? B_FALLEN_STICKS : r < 0.3f ? k.cover : B_AIR; break;  // (bare leaf-litter floor)
        case BI_BLUEBELL_WOOD: if (soft && r < 0.45f * pp) k.cover = B_FLOWERS_B; break;
        case BI_BIRCH_FOREST: case BI_ASPEN_PARKLAND: if (soft) { if (r < 0.04f) k.cover = B_FLOWERS_Y; else if (r < 0.12f) k.cover = B_FERN; } break;
        case BI_MAPLE_FOREST: if (soft) { if (r < 0.05f) k.cover = B_FALLEN_STICKS; else if (r < 0.13f) k.cover = B_FERN; } break;
        case BI_COPPICE_WOOD: if (soft) { if (r < 0.1f) k.cover = B_FALLEN_STICKS; else if (r < 0.2f) k.cover = B_SHRUB; } break;
        case BI_SPRUCE_FIR: case BI_SNOWY_TAIGA: case BI_LARCH_TAIGA: case BI_PERMAFROST_FOREST: case BI_ESKER_FOREST:
            if (turf && bi == BI_SPRUCE_FIR && big > 0.5f) k.top = B_MOSS;
            if (soft) { if (r < 0.04f) k.cover = B_BERRY_BUSH; else if (r < 0.08f) k.cover = B_FALLEN_STICKS; } break;
        case BI_LICHEN_WOODLAND: if (soft) C(0.03f, B_BERRY_BUSH); break;
        case BI_BURNED_TAIGA: if (turf && big > 0.4f) k.top = B_ASH; if (soft) C(0.06f, B_FALLEN_STICKS); break;
        case BI_KRUMMHOLZ: if (soft) C(0.2f, B_SHRUB); break;
        // cold ground
        case BI_SHRUB_TUNDRA: if (soft) { if (r < 0.15f) k.cover = B_SHRUB; else if (r < 0.23f) k.cover = B_BERRY_BUSH; } break;
        case BI_TUNDRA: case BI_FROST_HEAVE: case BI_POLAR_DESERT: case BI_GLACIER_FOREFIELD: case BI_ALPINE_TUNDRA:
            if ((turf || t == B_GRAVEL || t == B_DIRT) && big > 0.62f) k.top = B_LICHEN;
            if (bi == BI_ALPINE_TUNDRA && soft && r < 0.04f) k.cover = flowers();
            else C(0.04f, B_LOOSE_STONES);
            break;
        case BI_WET_TUNDRA: case BI_THERMOKARST: case BI_PINGO_FIELD: case BI_FROZEN_BOG:
            if (soft) { if (r < 0.15f) k.cover = B_REEDS; else if (r < 0.25f) k.cover = B_HEATHER; } break;
        case BI_ICE_SPIKES: case BI_ICE_SHEET: case BI_SNOWFIELD: case BI_GLACIER: case BI_CRYOCONITE:
            if (ice) C(0.015f, B_FROST_CRYSTAL); break;
        // bogs, heaths and marshes
        case BI_MUSKEG: case BI_STRING_BOG: case BI_FEN: case BI_COOL_FEN:
            if (turf && big > 0.6f) k.top = B_MOSS;
            if (soft) { if (r < 0.25f) k.cover = B_REEDS; else if (r < 0.35f) k.cover = B_HEATHER; else if (r < 0.39f) k.cover = B_BERRY_BUSH; } break;
        case BI_MOORLAND: case BI_COOL_HEATH: case BI_HEATH: case BI_PINE_BARRENS: case BI_COLD_COAST_HEATH: case BI_KERANGAS:
            if (soft || t == B_SAND) C(0.35f * pp, B_HEATHER); break;
        case BI_WARM_HEATH: if (soft || t == B_SAND) { if (r < 0.2f) k.cover = B_HEATHER; else if (r < 0.3f) k.cover = B_SHRUB; } break;
        case BI_REED_BED: if (soft) C(0.7f, B_REEDS); break;
        case BI_SALT_MARSH: if (soft) { if (r < 0.3f) k.cover = B_REEDS; else if (r < 0.32f) k.cover = B_SHELLS; } break;
        case BI_ESTUARY_FLATS: if (soft || grit) { if (r < 0.04f) k.cover = B_SHELLS; else if (r < 0.14f) k.cover = B_REEDS; } break;
        case BI_WET_MEADOW: if (soft) { if (r < 0.15f) k.cover = B_FLOWERS_Y; else if (r < 0.3f) k.cover = B_REEDS; } break;
        case BI_MARSH: case BI_TEMPERATE_SWAMP: if (soft) C(0.2f, B_REEDS); break;
        case BI_BAYOU: case BI_CYPRESS_SWAMP: case BI_MANGROVE: case BI_MANGROVE_DELTA: case BI_FLOODED_FOREST: case BI_TROPICAL_SWAMP:
            if (soft) { if (r < 0.1f) k.cover = B_REEDS; else if (r < 0.2f) k.cover = B_FERN; } break;
        case BI_FLOODED_GRASSLAND: if (soft) { if (r < 0.3f) k.cover = B_REEDS; else if (r < 0.7f) k.cover = B_TALLGRASS; } break;
        case BI_GLOW_MUSHROOM_MARSH: if (soft) { if (r < 0.08f) k.cover = B_GLOWCAP; else if (r < 0.18f) k.cover = B_MUSHROOMS; else if (r < 0.28f) k.cover = B_REEDS; } break;
        case BI_MUSHROOM: if (soft) C(0.03f, B_PUFFBALL); break;
        // warm and dry
        case BI_SAVANNA: case BI_TREE_SAVANNA: case BI_BAOBAB_SAVANNA: case BI_TERMITE_PLAINS: case BI_TROPICAL_GRASSLAND: case BI_SUBTROPICAL_GRASSLAND:
            if (soft) { if (r < 0.55f) k.cover = B_TALLGRASS; else if (r < 0.57f) k.cover = B_DEAD_BUSH; else if (r < 0.6f) k.cover = B_SHRUB; } break;
        case BI_MEDITERRANEAN: case BI_CHAPARRAL: case BI_CORK_OAK: case BI_OLIVE_HILLS: case BI_JUNIPER_WOODLAND: case BI_THORNBUSH: case BI_TROPICAL_DRY_FOREST:
            if (soft || grit) { if (r < 0.18f) k.cover = B_SHRUB; else if (r < 0.22f && soft) k.cover = B_FLOWERS_R; else if (r < 0.25f) k.cover = B_DEAD_BUSH; } break;
        case BI_WILD_VINES: if (soft || grit) { if (r < 0.1f) k.cover = B_BERRY_BUSH; else if (r < 0.18f) k.cover = B_SHRUB; } break;
        case BI_SAGEBRUSH: if (soft || grit) { if (r < 0.25f * pp) k.cover = B_SHRUB; else if (r < 0.28f) k.cover = B_DEAD_BUSH; } break;
        case BI_SEMI_DESERT: case BI_JOSHUA_SCRUB: if (soft || grit) { if (r < 0.06f) k.cover = B_SUCCULENT; else if (r < 0.11f) k.cover = B_DEAD_BUSH; else if (r < 0.16f) k.cover = B_SHRUB; } break;
        case BI_CACTUS_DESERT: if (soft || grit) { if (r < 0.05f) k.cover = B_CACTUS; else if (r < 0.09f) k.cover = B_SUCCULENT; else if (r < 0.12f) k.cover = B_DEAD_BUSH; } break;
        case BI_FOG_DESERT: if (grit) { if (big > 0.6f) k.top = B_LICHEN; C(0.03f, B_SUCCULENT); } break;
        case BI_DESERT: case BI_DUNE_SEA: case BI_RED_DESERT: case BI_WHITE_SANDS: case BI_BLACK_SANDS: case BI_COLD_DUNES: case BI_YARDANG_FIELD:
        case BI_DESERT_CANYONS: case BI_CANYONLANDS: case BI_RED_ROCK: case BI_MESA_COUNTRY: case BI_DESERT_MESAS: case BI_LOESS_HILLS:
        case BI_DUST_BOWL: case BI_BADLANDS: case BI_DESERT_BADLANDS: case BI_RAINBOW_HILLS: case BI_COLD_DESERT: case BI_COLD_CANYONLANDS:
            if (soft || grit) C(0.015f, B_DEAD_BUSH); break;
        case BI_HAMADA: case BI_REG: C(0.07f, B_LOOSE_STONES); break;
        case BI_WADI: if (soft || grit) { if (r < 0.08f) k.cover = B_SHRUB; else if (r < 0.12f) k.cover = B_DEAD_BUSH; else if (r < 0.18f) k.cover = B_LOOSE_STONES; } break;
        case BI_OASIS: if (soft) { if (r < 0.4f) k.cover = B_TALLGRASS; else if (r < 0.5f) k.cover = B_REEDS; else if (r < 0.53f) k.cover = flowers(); } break;
        case BI_SKELETON_COAST: case BI_FOSSIL_BADLANDS: C(0.01f, B_BONES); break;
        case BI_TAR_PIT_PLAIN: if (soft) { if (r < 0.008f) k.cover = B_BONES; else if (r < 0.4f) k.cover = B_TALLGRASS; } break;
        case BI_PETRIFIED_FOREST: if (soft || grit) { if (r < 0.03f) k.cover = B_DEAD_BUSH; else if (r < 0.06f) k.cover = B_LOOSE_STONES; } break;
        case BI_CRYSTAL_FLATS: C(0.03f, B_CRYSTAL_SHARD); break;
        case BI_SALT_FLAT: case BI_SALT_LAKE: C(0.004f, B_CRYSTAL_SHARD); break;
        // volcanic
        case BI_FUMAROLE_FIELD: C(0.05f, B_SULFUR_CRYSTAL); break;
        case BI_ASH_PLAINS: C(0.02f, B_DEAD_BUSH); break;
        case BI_CINDER_FIELD: case BI_OBSIDIAN_FIELDS: C(0.05f, B_LOOSE_STONES); break;
        case BI_LAVA_FIELD: if (big > 0.7f) k.top = B_LICHEN; break;
        case BI_VOLCANIC_HIGHLAND: if (soft) C(0.1f, B_FERN); break;
        // tropical woods
        case BI_TROPICAL_RAINFOREST: case BI_LOWLAND_JUNGLE: case BI_SPICE_FOREST: case BI_CENOTE_JUNGLE: case BI_KARST_JUNGLE: case BI_JUNGLE_RIVER:
        case BI_WATERFALL_GORGE: case BI_SINKHOLE_FOREST: case BI_MONSOON_FOREST: case BI_VOLCANIC_JUNGLE: case BI_TROPICAL_HIGHLAND:
            if (soft) { if (r < 0.35f) k.cover = B_FERN; else if (r < 0.45f) k.cover = B_SHRUB; else if (r < 0.48f) k.cover = B_BERRY_BUSH; } break;
        case BI_BAMBOO_FOREST: case BI_BAMBOO_HIGHLAND: if (soft) { if (r < 0.3f) k.cover = B_TALLGRASS; else if (r < 0.4f) k.cover = B_FERN; } break;
        case BI_WARM_FOREST: case BI_SUBTROPICAL_EVERGREEN: if (soft) C(0.15f, B_FERN); break;
        // high ground
        case BI_ALPINE: case BI_SUBALPINE_MEADOW: if (soft && r < 0.22f * pp) k.cover = big < 0.5f ? B_FLOWERS_B : B_FLOWERS_Y; break;
        case BI_PARAMO: if (soft) { if (r < 0.05f) k.cover = B_SUCCULENT; else if (r < 0.45f) k.cover = B_TALLGRASS; } break;
        case BI_SCREE_ALPINE: case BI_ROCK_GLACIER: case BI_SHATTERED_SUMMIT: C(0.1f, B_LOOSE_STONES); break;
        // coasts
        case BI_COASTAL_DUNES: if (t == B_SAND || soft) C(0.3f * pp, B_TALLGRASS); break;
        case BI_WARM_COAST: case BI_TROPICAL_COAST: case BI_LAGOON_COAST: case BI_PALM_GROVE: case BI_CORAL_ATOLL: case BI_TROPICAL_LAGOON:
            if (t == B_SAND) C(0.03f, B_SHELLS); break;
        case BI_POLAR_COAST: case BI_COLD_KELP_COAST: if (r < 0.003f) k.cover = B_BONES; else C(0.05f, B_LOOSE_STONES); break;
        case BI_TEMPERATE_CLIFFS: case BI_SEA_STACK_COAST: if (soft && r < 0.12f * pp) k.cover = big < 0.5f ? B_FLOWERS_R : B_FLOWERS_B; break;
        default: break;
    }
    // the plant roster: each biome's own shrubs and flowers, in drifts (a patch noise picks the kind, so a
    // drift is mostly one flower), over the cover above
    const bool rosterOk = (soft || grit || t == B_SAND) && k.cover != B_REEDS && k.cover != B_LILY_PAD;
    const float drift = vnoise(x / 9.0f, z / 9.0f, S + 3905);
    auto P = [&](float p, std::initializer_list<BlockId> L) {
        if (!rosterOk || r2 >= p * (0.35f + 1.3f * pp)) return;
        int n = (int)L.size();
        k.cover = L.begin()[std::min(n - 1, (int)(drift * n * 1.1f) % n)];
    };
    switch (bi) {
        // meadows and grassland
        case BI_FLOWER_MEADOW: P(0.3f, {B_POPPY, B_CORNFLOWER, B_DAISY, B_BUTTERCUP, B_LUPINE}); break;
        case BI_FAIRY_MEADOW: P(0.25f, {B_FOXGLOVE, B_DAISY, B_SAXIFRAGE, B_BLUEBELL}); break;
        case BI_MEADOW: P(0.12f, {B_DAISY, B_BUTTERCUP, B_CLOVER}); break;
        case BI_SUNFLOWER_PLAINS: P(0.35f, {B_SUNFLOWER}); break;
        case BI_TALLGRASS_PRAIRIE: P(0.08f, {B_LUPINE, B_SUNFLOWER, B_CORNFLOWER}); break;
        case BI_SHORTGRASS_PRAIRIE: P(0.04f, {B_DESERT_MARIGOLD, B_CLOVER}); break;
        case BI_STEPPE: case BI_WARM_STEPPE: P(0.06f, {B_TULIP, B_POPPY, B_SAGEBRUSH}); break;
        case BI_COOL_STEPPE: case BI_TUNDRA_STEPPE: P(0.05f, {B_SAGEBRUSH, B_EDELWEISS}); break;
        case BI_HEDGEROW: P(0.06f, {B_HAWTHORN, B_POPPY, B_DAISY, B_HOLLY}); break;
        case BI_WILD_ORCHARD: P(0.1f, {B_DAISY, B_CLOVER, B_TULIP}); break;
        case BI_CHALK_DOWNS: P(0.1f, {B_ORCHID, B_CLOVER, B_POPPY}); break;
        case BI_LIMESTONE_PAVEMENT: P(0.06f, {B_SAXIFRAGE, B_ORCHID}); break;
        case BI_TERRACED_HILLS: P(0.05f, {B_TEA_BUSH, B_IRIS}); break;
        case BI_LAVENDER_FIELDS: if (k.cover == B_FLOWERS_B) k.cover = B_LAVENDER; P(0.04f, {B_ROSEMARY, B_POPPY}); break;
        case BI_OAK_SAVANNA: P(0.05f, {B_CALIFORNIA_POPPY, B_LUPINE}); break;
        case BI_LOESS_HILLS: case BI_DUST_BOWL: P(0.03f, {B_SAGEBRUSH, B_SUNFLOWER}); break;
        // woods
        case BI_BLUEBELL_WOOD: if (k.cover == B_FLOWERS_B) k.cover = B_BLUEBELL; P(0.05f, {B_HOLLY}); break;
        case BI_FOREST: P(0.04f, {B_HAWTHORN, B_FOXGLOVE, B_BLUEBERRY}); break;
        case BI_MIXED_FOREST: P(0.05f, {B_BLUEBERRY, B_HOLLY, B_FOXGLOVE}); break;
        case BI_OLD_FOREST: P(0.04f, {B_HOLLY, B_RHODODENDRON}); break;
        case BI_BEECH_FOREST: P(0.03f, {B_HOLLY}); break;
        case BI_MAPLE_FOREST: P(0.04f, {B_FOXGLOVE, B_BLUEBERRY}); break;
        case BI_COPPICE_WOOD: P(0.06f, {B_BLUEBELL, B_HAWTHORN}); break;
        case BI_BIRCH_FOREST: case BI_ASPEN_PARKLAND: P(0.06f, {B_FIREWEED, B_BLUEBERRY, B_DAISY}); break;
        case BI_TAIGA: case BI_SNOWY_TAIGA: case BI_OLD_TAIGA: case BI_SPRUCE_FIR: case BI_ESKER_FOREST: P(0.06f, {B_BLUEBERRY, B_FIREWEED}); break;
        case BI_LARCH_TAIGA: case BI_PERMAFROST_FOREST: case BI_LICHEN_WOODLAND: P(0.05f, {B_BLUEBERRY, B_DWARF_WILLOW}); break;
        case BI_BURNED_TAIGA: P(0.3f, {B_FIREWEED}); break;
        case BI_TEMPERATE_RAINFOREST: case BI_COOL_RAINFOREST: case BI_GIANT_TREE_GROVE: P(0.04f, {B_RHODODENDRON, B_BLUEBERRY}); break;
        case BI_LAUREL_FOREST: case BI_CLOUD_FOREST: P(0.05f, {B_ORCHID, B_RHODODENDRON}); break;
        case BI_TEMPERATE_HIGHLAND_FOREST: case BI_COLD_MOUNTAIN_FOREST: P(0.05f, {B_RHODODENDRON, B_BLUEBERRY, B_GENTIAN}); break;
        case BI_OAK_PINE_HIGHLANDS: case BI_PINE_SAVANNA: P(0.05f, {B_BROOM, B_LUPINE}); break;
        case BI_KRUMMHOLZ: P(0.08f, {B_DWARF_WILLOW, B_GENTIAN}); break;
        // cold ground
        case BI_SHRUB_TUNDRA: P(0.12f, {B_DWARF_WILLOW, B_BLUEBERRY}); break;
        case BI_TUNDRA: case BI_FROST_HEAVE: P(0.05f, {B_COTTON_GRASS, B_SAXIFRAGE, B_DWARF_WILLOW}); break;
        case BI_ALPINE_TUNDRA: P(0.08f, {B_CUSHION_PLANT, B_SAXIFRAGE, B_GENTIAN}); break;
        case BI_POLAR_DESERT: case BI_GLACIER_FOREFIELD: P(0.03f, {B_CUSHION_PLANT, B_SAXIFRAGE}); break;
        case BI_WET_TUNDRA: case BI_THERMOKARST: case BI_PINGO_FIELD: case BI_FROZEN_BOG: P(0.15f, {B_COTTON_GRASS}); break;
        case BI_ALPINE: case BI_SUBALPINE_MEADOW: P(0.15f, {B_GENTIAN, B_EDELWEISS, B_SAXIFRAGE, B_LUPINE}); break;
        case BI_PARAMO: P(0.12f, {B_GIANT_ROSETTE, B_CUSHION_PLANT}); break;
        case BI_HIGHLAND: P(0.05f, {B_GORSE, B_EDELWEISS}); break;
        // bogs, heaths and marshes
        case BI_MUSKEG: case BI_STRING_BOG: case BI_FEN: case BI_COOL_FEN: P(0.12f, {B_COTTON_GRASS, B_MARSH_MARIGOLD, B_BLUEBERRY}); break;
        case BI_MOORLAND: case BI_COOL_HEATH: case BI_HEATH: case BI_COLD_COAST_HEATH: P(0.1f, {B_GORSE, B_BLUEBERRY, B_BROOM}); break;
        case BI_PINE_BARRENS: P(0.06f, {B_BLUEBERRY, B_LUPINE}); break;
        case BI_WARM_HEATH: case BI_KERANGAS: P(0.1f, {B_PROTEA, B_GORSE}); break;
        case BI_WET_MEADOW: P(0.18f, {B_MARSH_MARIGOLD, B_IRIS}); break;
        case BI_MARSH: case BI_TEMPERATE_SWAMP: P(0.1f, {B_IRIS, B_MARSH_MARIGOLD}); break;
        case BI_REED_BED: case BI_FLOODED_GRASSLAND: P(0.08f, {B_PAPYRUS, B_IRIS}); break;
        case BI_SALT_MARSH: case BI_ESTUARY_FLATS: P(0.08f, {B_SALTBUSH}); break;
        case BI_BAYOU: case BI_CYPRESS_SWAMP: P(0.06f, {B_IRIS}); break;
        case BI_TROPICAL_SWAMP: case BI_MANGROVE: case BI_MANGROVE_DELTA: P(0.06f, {B_PAPYRUS}); break;
        // warm and dry
        case BI_SAVANNA: case BI_TREE_SAVANNA: case BI_BAOBAB_SAVANNA: case BI_TERMITE_PLAINS: P(0.04f, {B_THORNBUSH}); break;
        case BI_TROPICAL_GRASSLAND: case BI_SUBTROPICAL_GRASSLAND: P(0.06f, {B_BIRD_OF_PARADISE, B_THORNBUSH}); break;
        case BI_THORNBUSH: P(0.25f, {B_THORNBUSH}); break;
        case BI_MEDITERRANEAN: P(0.12f, {B_ROSEMARY, B_LAVENDER, B_POPPY}); break;
        case BI_CHAPARRAL: P(0.2f, {B_ROSEMARY, B_BROOM, B_CALIFORNIA_POPPY}); break;
        case BI_CORK_OAK: case BI_OLIVE_HILLS: P(0.08f, {B_LAVENDER, B_ROSEMARY, B_POPPY}); break;
        case BI_JUNIPER_WOODLAND: P(0.06f, {B_SAGEBRUSH}); break;
        case BI_TROPICAL_DRY_FOREST: P(0.06f, {B_THORNBUSH, B_BIRD_OF_PARADISE}); break;
        case BI_SAGEBRUSH: P(0.3f, {B_SAGEBRUSH}); break;
        case BI_SEMI_DESERT: P(0.1f, {B_CREOSOTE, B_DESERT_MARIGOLD}); break;
        case BI_JOSHUA_SCRUB: P(0.12f, {B_CREOSOTE, B_DESERT_MARIGOLD}); break;
        case BI_CACTUS_DESERT: P(0.05f, {B_CREOSOTE, B_DESERT_MARIGOLD}); break;
        case BI_WADI: case BI_OASIS: P(0.06f, {B_PAPYRUS, B_SALTBUSH}); break;
        case BI_SALT_FLAT: case BI_SALT_LAKE: case BI_PLAYA: P(0.01f, {B_SALTBUSH}); break;
        case BI_SKELETON_COAST: case BI_FOG_DESERT: P(0.02f, {B_SALTBUSH}); break;
        // tropical woods
        case BI_TROPICAL_RAINFOREST: case BI_LOWLAND_JUNGLE: case BI_CENOTE_JUNGLE: case BI_KARST_JUNGLE: case BI_JUNGLE_RIVER: case BI_VOLCANIC_JUNGLE:
            P(0.05f, {B_ORCHID, B_BIRD_OF_PARADISE}); break;
        case BI_SPICE_FOREST: case BI_MONSOON_FOREST: P(0.06f, {B_TEA_BUSH, B_ORCHID}); break;
        case BI_TROPICAL_HIGHLAND: P(0.08f, {B_RHODODENDRON, B_ORCHID, B_TEA_BUSH}); break;
        case BI_BAMBOO_FOREST: case BI_BAMBOO_HIGHLAND: P(0.45f, {B_BAMBOO}); break;
        case BI_WARM_FOREST: case BI_SUBTROPICAL_EVERGREEN: P(0.05f, {B_RHODODENDRON, B_ORCHID}); break;
        case BI_TEPUI: P(0.08f, {B_GIANT_ROSETTE, B_ORCHID}); break;
        // coasts
        case BI_MACHAIR: P(0.25f, {B_CLOVER, B_DAISY, B_BUTTERCUP, B_ORCHID}); break;
        case BI_COASTAL_DUNES: P(0.04f, {B_SALTBUSH, B_BROOM}); break;
        case BI_TEMPERATE_CLIFFS: case BI_SEA_STACK_COAST: P(0.06f, {B_SAXIFRAGE, B_GORSE}); break;
        case BI_POLAR_COAST: P(0.02f, {B_SAXIFRAGE}); break;
        case BI_TROPICAL_COAST: case BI_WARM_COAST: P(0.02f, {B_BIRD_OF_PARADISE}); break;
        default: break;
    }
    // grasses by kind: the plain tall grass turned to each grassland's own (2-high prairie grass, bunches in the
    // steppe, marram on dunes, sedge and rushes in the wet, short turf on lawns of meadow)
    const float r3 = rnd(x, z, S + 3931), g3 = vnoise(x / 6.0f, z / 6.0f, S + 3932);
    if (k.cover == B_TALLGRASS) {
        switch (bi) {
            case BI_TALLGRASS_PRAIRIE: case BI_SAVANNA: case BI_TREE_SAVANNA: case BI_FLOODED_GRASSLAND: if (r3 < 0.55f) k.cover = B_DOUBLE_GRASS; break;
            case BI_SUBTROPICAL_GRASSLAND: case BI_TROPICAL_GRASSLAND: k.cover = r3 < 0.1f ? B_PAMPAS : r3 < 0.5f ? B_DOUBLE_GRASS : B_TALLGRASS; break;
            case BI_STEPPE: case BI_COOL_STEPPE: case BI_WARM_STEPPE: case BI_TUNDRA_STEPPE: case BI_SHORTGRASS_PRAIRIE: k.cover = g3 < 0.45f ? B_BUNCHGRASS : r3 < 0.4f ? B_TUSSOCK : B_SHORT_GRASS; break;
            case BI_COASTAL_DUNES: case BI_MACHAIR: k.cover = B_MARRAM; break;
            case BI_PARAMO: case BI_HIGHLAND: case BI_MOORLAND: k.cover = r3 < 0.6f ? B_TUSSOCK : B_TALLGRASS; break;
            case BI_MEADOW: case BI_FLOWER_MEADOW: case BI_SUBALPINE_MEADOW: case BI_ALPINE: case BI_CHALK_DOWNS: case BI_FAIRY_MEADOW: if (r3 < 0.5f) k.cover = B_SHORT_GRASS; break;
            case BI_BAMBOO_FOREST: case BI_BAMBOO_HIGHLAND: if (r3 < 0.25f) k.cover = B_BAMBOO_SHOOTS; break;
            default: if (g3 > 0.62f) k.cover = B_SHORT_GRASS; break;
        }
    }
    if (k.cover == B_REEDS) {
        switch (bi) {
            case BI_WET_TUNDRA: case BI_THERMOKARST: case BI_PINGO_FIELD: case BI_FROZEN_BOG: case BI_MUSKEG: case BI_STRING_BOG: k.cover = g3 < 0.5f ? B_SEDGE : B_COTTON_GRASS; break;
            case BI_MARSH: case BI_FEN: case BI_COOL_FEN: case BI_WET_MEADOW: case BI_TEMPERATE_SWAMP: if (g3 < 0.5f) k.cover = r3 < 0.5f ? B_RUSHES : B_SEDGE; break;
            case BI_TROPICAL_SWAMP: case BI_BAYOU: case BI_OASIS: case BI_WADI: if (g3 < 0.4f) k.cover = B_PAPYRUS; break;
            default: break;
        }
    }
    // mushrooms by kind (on the forest floor): chanterelles and porcini under beech, oak and spruce, fly agaric
    // under birch, morels, field mushrooms and inkcaps in the open, ghost fungus in the warm woods
    if (k.cover == B_MUSHROOMS) {
        int base = biomeBase(bi);
        if (base == BI_TAIGA || bi == BI_BIRCH_FOREST || bi == BI_ASPEN_PARKLAND) k.cover = g3 < 0.4f ? B_FLY_AGARIC : g3 < 0.7f ? B_PORCINI : B_CHANTERELLE;
        else if (base == BI_FOREST) k.cover = g3 < 0.3f ? B_CHANTERELLE : g3 < 0.5f ? B_PORCINI : g3 < 0.6f ? B_DEATH_CAP : g3 < 0.72f ? B_MOREL : g3 < 0.84f ? B_OYSTER_MUSHROOM : B_MUSHROOMS;
        else if (base == BI_WARM_FOREST) k.cover = g3 < 0.3f ? B_GHOST_FUNGUS : g3 < 0.6f ? B_INKCAP : B_MUSHROOMS;
        else k.cover = g3 < 0.4f ? B_FIELD_MUSHROOM : g3 < 0.7f ? B_BUTTON_MUSHROOM : B_INKCAP;
    }
    if (!rosterOk || (k.cover != B_AIR && k.cover != B_TALLGRASS && k.cover != B_SHORT_GRASS)) return;
    // a few of each biome's own: wild crops, berries and the last flowers, in small patches
    auto Q = [&](float p, std::initializer_list<BlockId> L) {
        if (r3 >= p * (0.2f + 1.6f * smoothstepf(0.45f, 0.8f, g3))) return;
        int n = (int)L.size();
        k.cover = L.begin()[std::min(n - 1, (int)(vnoise(x / 17.0f, z / 17.0f, S + 3933) * n * 1.1f) % n)];
    };
    switch (bi) {
        case BI_STEPPE: case BI_WARM_STEPPE: case BI_SHORTGRASS_PRAIRIE: Q(0.05f, {B_WILD_WHEAT, B_WILD_BARLEY, B_YARROW}); break;
        case BI_TALLGRASS_PRAIRIE: Q(0.04f, {B_ASTER, B_WILD_GRAIN}); break;
        case BI_MEADOW: case BI_FLOWER_MEADOW: Q(0.05f, {B_FLAX, B_WILD_CARROT, B_TIGER_LILY, B_YARROW}); break;
        case BI_MEDITERRANEAN: case BI_WILD_VINES: case BI_OLIVE_HILLS: Q(0.05f, {B_WILD_GRAPES, B_WILD_BEANS, B_OLEANDER}); break;
        case BI_HEDGEROW: Q(0.06f, {B_BLACKBERRY, B_HOPS, B_WILD_CARROT, B_PRIMROSE}); break;
        case BI_FOREST: case BI_MIXED_FOREST: case BI_COPPICE_WOOD: Q(0.03f, {B_RASPBERRY, B_BLACKBERRY, B_PRIMROSE, B_WINDFLOWER}); break;
        case BI_BEECH_FOREST: case BI_OLD_FOREST: case BI_BLUEBELL_WOOD: Q(0.04f, {B_WINDFLOWER, B_PRIMROSE}); break;
        case BI_BIRCH_FOREST: case BI_ASPEN_PARKLAND: case BI_BURNED_TAIGA: Q(0.03f, {B_RASPBERRY}); break;
        case BI_MUSKEG: case BI_STRING_BOG: case BI_FEN: case BI_FROZEN_BOG: Q(0.06f, {B_CRANBERRY}); break;
        case BI_MOORLAND: case BI_CHALK_DOWNS: Q(0.04f, {B_HEATH_ORCHID}); break;
        case BI_WET_MEADOW: case BI_RIPARIAN_WOODLAND: Q(0.06f, {B_FORGET_ME_NOT}); break;
        case BI_TROPICAL_HIGHLAND: case BI_CLOUD_FOREST: Q(0.04f, {B_COFFEE_BUSH, B_WILD_POTATO}); break;
        case BI_PARAMO: Q(0.03f, {B_WILD_POTATO}); break;
        case BI_TROPICAL_RAINFOREST: case BI_LOWLAND_JUNGLE: case BI_SPICE_FOREST: Q(0.03f, {B_CACAO, B_HIBISCUS}); break;
        case BI_FLOODED_GRASSLAND: case BI_WARM_FLOODPLAIN: case BI_RIVER_FLOODPLAIN: Q(0.05f, {B_WILD_RICE}); break;
        case BI_SUBTROPICAL_GRASSLAND: case BI_TROPICAL_GRASSLAND: Q(0.04f, {B_WILD_MAIZE, B_WILD_SQUASH, B_WILD_COTTON}); break;
        case BI_TROPICAL_COAST: case BI_WARM_COAST: case BI_JUNGLE_RIVER: Q(0.05f, {B_SUGAR_CANE, B_HIBISCUS}); break;
        case BI_TERRACED_HILLS: case BI_SUBTROPICAL_EVERGREEN: Q(0.05f, {B_PEONY, B_WILD_RICE}); break;
        case BI_SEMI_DESERT: case BI_FOG_DESERT: case BI_CACTUS_DESERT: Q(0.04f, {B_ALOE}); break;
        case BI_WILD_ORCHARD: Q(0.04f, {B_WILD_BEANS, B_RASPBERRY}); break;
        default: break;
    }
}
// ---------------- rare natural sights (v57) ----------------
// Big, rare things found anywhere their ground suits, not tied to a biome: dinosaur skeletons weathering out of
// dry sedimentary rock and cliffs (and more buried deeper), whale skeletons on beaches and raised shores and in old
// seabed rock far inland, mammoth bones in frozen ground, ammonite beds, small fresh meteorite craters with the iron
// still in them, giant crystal clusters, natural arches, giant trees, lightning-struck trees with fulgurites round
// them, fields of petrified logs, amber banks with insects in the amber, and huge erratic boulders left by old ice.
// Each kind has candidate spots in big cells (K a cell, each kept or not by the ground there); findSite finds them.
struct RareSite { bool ok; int kind, x, z, g; int var; uint32_t h; };
struct RareDef { float cell; int K; };
static const RareDef RARE_DEF[Gen::SITE_COUNT - Gen::SITE_DINO] = {
    {2600, 5}, {2400, 6}, {2600, 5}, {2000, 4}, {5000, 2}, {4000, 3}, {3000, 4}, {2500, 4}, {1200, 3}, {3000, 4}, {2500, 4}, {1500, 3}};
static bool sedRock(BlockId b) { return b == B_LIMESTONE || b == B_SANDSTONE || b == B_SHALE || b == B_RED_SANDSTONE || b == B_CONGLOMERATE || b == B_DOLOSTONE; }
static RareSite rareIn(const Gen& g, int kind, int i, int j, int k) {
    RareSite s{};
    const RareDef& d = RARE_DEF[kind - Gen::SITE_DINO];
    s.kind = kind;
    s.h = ghash(i * 8 + k, j, g.seed + 7100 + kind * 31);
    s.x = (int)std::floor((i + 0.08f + 0.84f * ((s.h & 0xFFFF) / 65536.0f)) * d.cell);
    s.z = (int)std::floor((j + 0.08f + 0.84f * (((s.h >> 16) & 0xFFFF) / 65536.0f)) * d.cell);
    const float keep = (ghash(s.x, s.z, g.seed + 7101) & 0xFFFF) / 65536.0f;
    s.var = (int)(ghash(s.x, s.z, g.seed + 7102) & 0xFFFF);
    if (std::abs(s.x) > WORLD_R - 200 || std::abs(s.z) > WORLD_R - 200) return s;
    s.g = g.surface(s.x, s.z);
    if (s.g < SEA + 1) return s;
    if (g.waterTop(s.x, s.z, s.g) >= s.g) return s;
    v3 sp = g.spawnPoint();
    if (std::hypot(sp.x - s.x, sp.z - s.z) < 80) return s;
    float T, M;
    climateAt(g, (float)s.x, (float)s.z, (float)s.g, T, M);
    auto grade = [&](float R) {
        float a = g.height(s.x + R, s.z) - g.height(s.x - R, s.z), b = g.height(s.x, s.z + R) - g.height(s.x, s.z - R);
        return std::sqrt(a * a + b * b) / (2 * R);
    };
    auto seaNear = [&](int R) {
        for (int a = 0; a < 8; a++) {
            int px = s.x + (int)std::lround(R * std::cos(a * 0.785f)), pz = s.z + (int)std::lround(R * std::sin(a * 0.785f));
            int gg = g.surface(px, pz);
            if (gg < SEA && g.waterTop(px, pz, gg) >= SEA - 1) return true;
        }
        return false;
    };
    // open ground: few trees, so a sight lying on the ground shows from above
    auto openGround = [&]() {
        BlockId lf;
        for (int a = 0; a < 5; a++) {
            float px = s.x + (a ? 12 * std::cos(a * 1.571f) : 0), pz = s.z + (a ? 12 * std::sin(a * 1.571f) : 0);
            if (g.treeChance(px, pz, (float)s.g, lf) > 0.05f) return false;
        }
        return true;
    };
    const BlockId rock = g.rockAt(s.x, s.g - 5, s.z);
    switch (kind) {
    case Gen::SITE_DINO:  // var bit 0..: exposed (on dry or steep sedimentary ground), else now and then buried
        if (!sedRock(rock) || s.g < SEA + 6) return s;
        if ((M < 0.4f || (grade(5) > 0.9f && M < 0.5f)) && openGround()) { s.ok = keep < 0.8f; s.var &= ~1; }
        else { s.ok = keep < 0.35f; s.var |= 1; }
        break;
    case Gen::SITE_WHALE:  // var bit 0: fossil in old seabed rock inland (else a bleached one on a shore)
        if (s.g <= SEA + 12 && seaNear(s.g <= SEA + 4 ? 14 : 32)) { s.ok = keep < 0.85f; s.var &= ~1; }
        else if (s.g > SEA + 25 && M < 0.4f && sedRock(rock) && openGround()) { s.ok = keep < 0.4f; s.var |= 1; }
        break;
    case Gen::SITE_MAMMOTH: s.ok = T < 0.24f && grade(4) < 0.6f && keep < 0.85f; break;
    case Gen::SITE_AMMONITE: s.ok = sedRock(rock) && M < 0.5f && openGround() && keep < 0.8f; break;
    case Gen::SITE_METEORITE: s.ok = grade(6) < 0.35f && keep < 0.9f; break;
    case Gen::SITE_CRYSTAL: s.ok = s.g > SEA + 15 && keep < 0.75f; break;
    case Gen::SITE_ARCH: s.ok = s.g > SEA + 5 && (M < 0.5f || sedRock(rock)) && keep < 0.8f; break;
    case Gen::SITE_GIANT_TREE: case Gen::SITE_LIGHTNING_TREE: {
        BlockId leaf;
        float tc = g.treeChance((float)s.x, (float)s.z, (float)s.g, leaf);
        s.ok = tc > (kind == Gen::SITE_GIANT_TREE ? 0.22f : 0.06f) && keep < 0.85f && grade(4) < 0.8f;
        break;
    }
    case Gen::SITE_PETRIFIED: s.ok = M < 0.36f && grade(5) < 0.6f && keep < 0.85f; break;
    case Gen::SITE_AMBER: s.ok = (sedRock(rock) || seaNear(20)) && keep < 0.75f; break;
    case Gen::SITE_ERRATIC: s.ok = T < 0.55f && grade(6) < 0.4f && keep < 0.85f; break;
    default: break;
    }
    return s;
}
static bool rareShows(const RareSite& s) { return s.ok && !(s.kind == Gen::SITE_DINO && (s.var & 1)); }  // (buried ones: not a sight)

// Builds one rare site into a chunk, through put (world x, y, z, block, over) and ground (the ground height there).
template <class Put, class Ground>
static void buildRare(const Gen& g, const RareSite& s, Put&& put0, Ground&& ground) {
    uint32_t S = g.seed + 7200 + s.kind * 17;
    // (a buried dinosaur: the same bones dropped well into the rock, over whatever is there)
    const int drop = s.kind == Gen::SITE_DINO && (s.var & 1) ? 10 + (int)(rnd(s.x, s.z, S + 99) * 20) : 0;
    auto put = [&](int x, int y, int z, BlockId b, bool over) { put0(x, y - drop, z, b, drop ? true : over); };
    auto R = [&](int k) { return rnd(s.x + k * 31, s.z - k * 17, S + k); };
    const float ang = R(0) * 6.2832f, ax = std::cos(ang), az = std::sin(ang);
    const int gx = s.x, gz = s.z, g0 = s.g;
    // local frame: u along the axis, w across it
    auto W = [&](float u, float w, float y, BlockId b, bool over) {
        put((int)std::floor(gx + u * ax - w * az), (int)std::floor(y), (int)std::floor(gz + u * az + w * ax), b, over);
    };
    auto ball = [&](float u, float w, float y, float r, BlockId b, bool over) {
        int ri = (int)std::ceil(r);
        for (int dy = -ri; dy <= ri; dy++) for (int dw = -ri; dw <= ri; dw++) for (int du = -ri; du <= ri; du++)
            if (du * du + dw * dw + dy * dy <= r * r + 0.3f) W(u + du, w + dw, y + dy, b, over);
    };
    auto seg = [&](float u0, float w0, float y0, float u1, float w1, float y1, float r, BlockId b, bool over) {
        float L = std::sqrt((u1 - u0) * (u1 - u0) + (w1 - w0) * (w1 - w0) + (y1 - y0) * (y1 - y0));
        int n = std::max(1, (int)std::ceil(L * 2));
        for (int k = 0; k <= n; k++) {
            float t = (float)k / n, u = u0 + (u1 - u0) * t, w = w0 + (w1 - w0) * t, y = y0 + (y1 - y0) * t;
            if (r < 0.75f) W(u, w, y, b, over); else ball(u, w, y, r, b, over);
        }
    };
    // a ground height in the local frame
    auto gl = [&](float u, float w) { return ground((int)std::floor(gx + u * ax - w * az), (int)std::floor(gz + u * az + w * ax)); };
    // a skeleton: a spine from the tail (u 0) to the head (u L), ribs over [r0, r1]; upright (ribs hanging down to the
    // ground on both sides) or lying on its side (ribs flat, fanned out on one side, half sunk in the ground)
    struct Bones { float L, r0, r1, ribR, neckUp, skullL, skullW, skullH; int legs; float legL; bool upright; BlockId b; };
    auto skeleton = [&](const Bones& k) {
        const float base = k.upright ? g0 + k.ribR * 0.85f : g0 + 1.2f;  // (lying: on the bared rock, the rib ends sunk in it)
        auto spineY = [&](float u) {
            if (!k.upright) return gl(u, k.r1 < u ? -std::pow((u - k.r1) / std::max(1.0f, k.L - k.r1), 2.0f) * k.L * 0.25f : 0.0f) + 1.2f;  // (lying: following the ground)
            float y = base;
            if (u < k.r0) y = lerpf((float)g0 + 0.5f, base, smoothstepf(0, k.r0, u));  // (the tail drops to the ground)
            if (u > k.r1) y = base + (u - k.r1) * k.neckUp / std::max(1.0f, k.L - k.skullL - k.r1);
            return y;
        };
        // (lying: the neck thrown back in an arc, the death pose)
        auto spineW = [&](float u) { return k.upright ? 0.0f : u > k.r1 ? -std::pow((u - k.r1) / std::max(1.0f, k.L - k.r1), 2.0f) * k.L * 0.25f : 0.0f; };
        float pu = 0, pw = spineW(0), py = spineY(0);
        for (float u = 0.5f; u <= k.L - k.skullL + 0.01f; u += 0.5f) {
            float w = spineW(u), y = spineY(u);
            seg(pu, pw, py, u, w, y, 0, k.b, true);
            pu = u; pw = w; py = y;
        }
        // ribs every 2 blocks over the chest, biggest in the middle
        for (float u = k.r0; u <= k.r1; u += 2) {
            float m = std::sin(3.1416f * (u - k.r0 + 1) / (k.r1 - k.r0 + 2));
            float rr = k.ribR * (0.55f + 0.45f * m);
            float y0 = spineY(u);
            for (int side = -1; side <= 1; side += 2) {
                if (!k.upright && side < 0) continue;
                float qu = u, qw = 0, qy = y0;
                for (int q = 1; q <= 8; q++) {
                    float th = q / 8.0f * 2.6f;
                    float nw = side * rr * std::sin(th) * (k.upright ? 1.0f : 1.1f), nu = u + (k.upright ? 0 : rr * 0.35f * (1 - std::cos(th)));
                    float ny = k.upright ? y0 - rr * (1 - std::cos(th)) * 0.95f : gl(nu, nw) + 1.2f + rr * 0.55f * std::sin(th * 1.1f) - (q > 6 ? 1 : 0);  // (lying: the ribs still arch up out of the rock)
                    if (k.upright && ny < gl(nu, nw) - 0.5f) break;  // (into the ground)
                    seg(qu, qw, qy, nu, nw, ny, 0, k.b, true);
                    qu = nu; qw = nw; qy = ny;
                }
            }
        }
        // legs (hips at r0, shoulders at r1): thigh and shin, splayed out flat or standing collapsed
        for (int l = 0; l < k.legs; l++) {
            float u = l < 2 ? k.r0 : k.r1, side = (l % 2) ? 1.0f : -1.0f;
            if (!k.upright) side = 1;
            float L = k.legL * (l < 2 ? 1.0f : (k.legs == 4 ? 0.85f : 0.4f));
            float y = spineY(u);
            float ku = u + (l % 2 ? 1.5f : -1.0f), kw = side * (k.ribR + L * 0.5f), ky = k.upright ? g0 + 1.0f : gl(ku, kw) + 1.2f;
            float fu = ku + (l % 2 ? -1.5f : 1.5f), fw = side * (k.ribR + L), fy = k.upright ? g0 + 0.5f : gl(fu, fw) + 1.2f;
            seg(u, 0, y, ku, kw, ky, 0, k.b, true);
            seg(ku, kw, ky, fu, fw, fy, 0, k.b, true);
        }
        // the skull at the head end
        float hu = k.L - k.skullL, hw = spineW(hu), hy = spineY(hu);
        for (float u = 0; u <= k.skullL; u += 0.5f) {
            float t = u / std::max(1.0f, k.skullL), hw2 = k.skullW * (1 - 0.5f * t) * 0.5f, hh = k.skullH * (1 - 0.4f * t);
            for (float w = -hw2; w <= hw2 + 0.01f; w += 0.5f)
                for (float y = 0; y < hh; y += 1) if (y == 0 || std::abs(w) >= hw2 - 0.5f || y >= hh - 1) W(hu + u, hw + w, hy + y - (k.upright ? hh * 0.5f : 0), k.b, true);
        }
    };
    switch (s.kind) {
    case Gen::SITE_DINO: {
        const bool buried = s.var & 1;
        int sp = (s.var >> 1) % 3;  // 0 a big two-legged hunter, 1 a long-necked giant, 2 a frilled three-horn
        Bones k{};
        k.b = B_FOSSIL_BONE; k.upright = false;
        if (sp == 0) { k.L = 17 + R(2) * 6; k.r0 = k.L * 0.42f; k.r1 = k.L * 0.62f; k.ribR = 2.6f; k.neckUp = 0; k.skullL = 3.5f; k.skullW = 2; k.skullH = 2; k.legs = 4; k.legL = 5; }
        else if (sp == 1) { k.L = 24 + R(2) * 8; k.r0 = k.L * 0.38f; k.r1 = k.L * 0.58f; k.ribR = 4.2f; k.neckUp = 0; k.skullL = 2; k.skullW = 1.5f; k.skullH = 1; k.legs = 4; k.legL = 6.5f; }
        else { k.L = 12 + R(2) * 3; k.r0 = k.L * 0.35f; k.r1 = k.L * 0.68f; k.ribR = 3; k.neckUp = 0; k.skullL = 3; k.skullW = 3; k.skullH = 2; k.legs = 4; k.legL = 4; }
        if (!buried) {
        // the rock bared round it
            BlockId rk = g.rockAt(gx, g0 - 5, gz);
            for (float u = -4; u <= k.L + 4; u += 1) for (float w = -k.L * 0.3f - 3; w <= k.ribR + k.legL + 4; w += 1) {
                float e = rnd((int)(u * 7), (int)(w * 5), S + 9);
                if (e < 0.8f) { float y = gl(u, w); if (std::abs(y - g0) <= 3) { W(u, w, y, rk, true); W(u, w, y + 1, B_AIR, false); } }
            }
        }
        skeleton(k);
        if (buried) break;  // (sealed in the rock a way down: only digging finds it)
        if (sp == 2) {  // the frill and horns
            float hu = k.L - k.skullL;
            for (float a = -1.6f; a <= 1.6f; a += 0.12f) { float w = 3.6f * std::sin(a); W(hu - 0.5f, w, gl(hu - 0.5f, w) + 1.2f + 2.0f * std::cos(a), k.b, true); }
            float hy = gl(k.L, 0) + 1.2f;
            seg(k.L - 1, -0.8f, hy + 1, k.L + 2, -1.2f, hy + 2.5f, 0, k.b, true);
            seg(k.L - 1, 0.8f, hy + 1, k.L + 2, 1.2f, hy + 2.5f, 0, k.b, true);
        }
        break;
    }
    case Gen::SITE_WHALE: {
        const bool fossil = s.var & 1;
        Bones k{};
        k.L = 20 + R(2) * 10; k.r0 = k.L * 0.42f; k.r1 = k.L * 0.72f; k.ribR = fossil ? 3.5f : 3.6f + R(3) * 1.4f; k.neckUp = 0.5f;
        k.skullL = k.L * 0.24f; k.skullW = 4; k.skullH = 2; k.legs = 0; k.upright = !fossil; k.b = fossil ? B_FOSSIL_BONE : B_BONE_BLOCK;
        if (fossil) {  // (weathering out of a bared pavement of the old seabed rock)
            BlockId rk = g.rockAt(gx, g0 - 5, gz);
            for (float u = -4; u <= k.L + 4; u += 1) for (float w = -k.ribR - 4; w <= k.ribR + 4; w += 1) {
                float e = rnd((int)(u * 7), (int)(w * 5), S + 9);
                if (e < 0.8f) { float y = gl(u, w); if (std::abs(y - g0) <= 3) { W(u, w, y, rk, true); W(u, w, y + 1, B_AIR, false); } }
            }
        }
        skeleton(k);
        // the two great jawbones alongside the skull, bowed outward
        float hu = k.L - k.skullL, hy = fossil ? g0 + 0.2f : g0 + 0.5f;
        for (int side = -1; side <= 1; side += 2) {
            float pu = hu - 1, pw = side * 1.5f;
            for (int q = 1; q <= 8; q++) {
                float t = q / 8.0f, nu = hu - 1 + (k.skullL + 2) * t, nw = side * (1.5f + 1.8f * std::sin(3.1416f * t));
                seg(pu, pw, hy, nu, nw, hy, 0, k.b, true);
                pu = nu; pw = nw;
            }
        }
        if (!fossil) for (int q = 0; q < 10; q++) {  // loose vertebrae and flipper bones strewn about
            float u = R(10 + q) * k.L, w = (R(30 + q) - 0.5f) * 10;
            W(u, w, gl(u, w) + 1, k.b, false);
        }
        break;
    }
    case Gen::SITE_MAMMOTH: {
        Bones k{};
        k.L = 8 + R(2) * 2; k.r0 = 2.5f; k.r1 = 5.5f; k.ribR = 2.5f; k.neckUp = 0.5f; k.skullL = 2.5f; k.skullW = 3; k.skullH = 3; k.legs = 4; k.legL = 3;
        k.upright = true; k.b = B_BONE_BLOCK;
        // a bank of frozen ground the hind half still sticks out of
        for (float u = -4; u <= 4; u += 1) for (float w = -5; w <= 5; w += 1) {
            float q = (u * u) / 16 + (w * w) / 25;
            if (q < 1) { float y0 = gl(u, w); int top = (int)(g0 + 3 * std::sqrt(1 - q)); for (int y = (int)y0; y <= top; y++) W(u, w, (float)y, B_PERMAFROST, true); }
        }
        skeleton(k);
        // tusks: from the skull, out, down, up and curling in
        float hu = k.L - 0.5f, hy = g0 + k.ribR * 0.85f + 0.5f;
        for (int side = -1; side <= 1; side += 2) {
            float pu = hu, pw = side * 1.0f, py = hy;
            for (int q = 1; q <= 14; q++) {
                float t = q / 14.0f;
                float nu = hu + 5.5f * std::sin(t * 2.2f), nw = side * (1.0f + 2.6f * std::sin(t * 3.1416f) - 1.2f * t), ny = hy - 1.2f * std::sin(t * 3.1416f) + 3.5f * t * t;
                seg(pu, pw, py, nu, nw, ny, 0, B_IVORY, true);
                pu = nu; pw = nw; py = ny;
            }
        }
        break;
    }
    case Gen::SITE_AMMONITE: {
        float rad = 10 + R(2) * 6;
        BlockId rk = g.rockAt(gx, g0 - 5, gz);
        if (!sedRock(rk)) rk = B_LIMESTONE;
        for (float u = -rad; u <= rad; u += 1) for (float w = -rad; w <= rad; w += 1) {
            float d2 = (u * u + w * w) / (rad * rad) + (rnd((int)u, (int)w, S + 3) - 0.5f) * 0.4f;
            if (d2 >= 1) continue;
            float y = gl(u, w);
            if (std::abs(y - g0) > 3) continue;
            W(u, w, y, rnd((int)u + 99, (int)w, S + 4) < 0.45f ? B_AMMONITE : rk, true);
            W(u, w, y + 1, B_AIR, false);  // (the plants off the pavement)
            if (rnd((int)u, (int)w + 99, S + 5) < 0.2f) W(u, w, y - 1, B_AMMONITE, true);
        }
        int n = 3 + (int)(R(3) * 3);
        for (int q = 0; q < n; q++) {  // giant coiled shells standing on edge, half sunk
            float u = (R(10 + q) - 0.5f) * rad, w = (R(20 + q) - 0.5f) * rad, r = 2.2f + R(30 + q) * 2.0f, y = gl(u, w);
            for (float a = -r; a <= r; a += 1) for (float b = -r; b <= r; b += 1)
                if (a * a + b * b <= r * r + 0.3f) W(u + a, w, y + 0.5f + b, B_AMMONITE, true);
        }
        break;
    }
    case Gen::SITE_METEORITE: {
        float rad = 5 + R(2) * 4, dep = rad * 0.45f;
        int ri = (int)std::ceil(rad) + 2;
        for (int dz = -ri; dz <= ri; dz++) for (int dx = -ri; dx <= ri; dx++) {
            float d = std::sqrt((float)(dx * dx + dz * dz)) / rad;
            int px = gx + dx, pz = gz + dz, gg = ground(px, pz);
            if (d < 1) {
                int floorY = g0 - (int)std::round(dep * (1 - d * d));
                for (int y = floorY + 1; y <= std::max(gg, g0) + 3; y++) put(px, y, pz, B_AIR, true);
                put(px, floorY, pz, rnd(px, pz, S + 6) < 0.4f ? B_IMPACT_GLASS : B_GRAVEL, true);
            } else if (d < 1.35f) {  // the thrown-up rim
                put(px, gg + 1, pz, rnd(px, pz, S + 7) < 0.25f ? B_IMPACT_GLASS : B_GRAVEL, true);
                if (rnd(px, pz, S + 8) < 0.15f) put(px, gg + 2, pz, B_COBBLE, false);
            }
        }
        float mr = 1.2f + R(3) * 1.2f;
        ball(0, 0, g0 - dep + mr * 0.4f, mr, B_METEORITE, true);
        break;
    }
    case Gen::SITE_CRYSTAL: {
        float m = R(2);
        BlockId cb = m < 0.6f ? B_CLEAR_QUARTZ : m < 0.85f ? B_AMETHYST : B_SELENITE;
        int n = 5 + (int)(R(3) * 5);
        for (int q = 0; q < n; q++) {
            float a = R(10 + q) * 6.2832f, tilt = q == 0 ? 0.08f : 0.25f + R(20 + q) * 0.5f;
            float L = q == 0 ? 12 + R(4) * 8 : 5 + R(30 + q) * 9, r = q == 0 ? 2.2f : 1 + R(40 + q) * 0.9f;
            float bu = q == 0 ? 0 : std::cos(a) * 2, bw = q == 0 ? 0 : std::sin(a) * 2;
            float du = std::cos(a) * std::sin(tilt), dw = std::sin(a) * std::sin(tilt), dy = std::cos(tilt);
            for (float t = -2; t <= L; t += 0.5f) {
                float rr = t > L * 0.65f ? r * (L - t) / (L * 0.35f) : r;
                ball(bu + du * t, bw + dw * t, g0 + dy * t, std::max(0.0f, rr), cb, true);
            }
        }
        for (int q = 0; q < 14; q++) { float u = (R(60 + q) - 0.5f) * 14, w = (R(80 + q) - 0.5f) * 14; W(u, w, gl(u, w) + 1, B_CRYSTAL_SHARD, false); }
        break;
    }
    case Gen::SITE_ARCH: {
        BlockId rk = g.rockAt(gx, g0 - 6, gz);
        if (!isRock(rk) && !sedRock(rk)) rk = B_SANDSTONE;
        float S2 = 7 + R(2) * 8, H = S2 * (0.9f + R(3) * 0.6f), th = 3 + R(4) * 2, dep = 2 + (int)(R(5) * 3);
        float ao = S2 + th, bo = H + th;
        for (float u = -ao - 1; u <= ao + 1; u += 1) for (float w = -dep; w <= dep; w += 1) {
            float lo = gl(u, w) - 2;
            for (float y = lo; y <= g0 + bo + 1; y += 1) {
                float yy = y - g0;
                float qo = (u * u) / (ao * ao) + (yy > 0 ? yy * yy / (bo * bo) : 0);
                float qi = (u * u) / (S2 * S2) + (yy > 0 ? yy * yy / (H * H) : 0);
                float e = (rnd3((int)u, (int)y, (int)w, S + 10) - 0.5f) * 0.12f;
                if (qo < 1 + e && qi > 1 + e * 0.5f) W(u, w, y, rk, true);
            }
        }
        break;
    }
    case Gen::SITE_GIANT_TREE: {
        int bi = g.biome((float)gx, (float)gz, (float)g0);
        BlockId leaf; g.treeChance((float)gx, (float)gz, (float)g0, leaf);
        BlockId log = B_LOG;
        int sp = treeSpeciesFor(bi, R(9));
        if (sp >= 0) { log = TREE_SPECIES[sp].log; leaf = TREE_SPECIES[sp].leaf; }
        if (leaf == B_PALM_LEAVES || leaf == B_COCONUT_FRONDS || leaf == B_DATE_PALM_FRONDS || leaf == B_MUSH_CAP_RED) { leaf = B_LEAVES; log = B_LOG; }
        float Rt = 2.6f + R(2) * 1.2f; int Ht = std::min(46 + (int)(R(3) * 24), YMAX - g0 - 12);
        for (int y = -3; y <= Ht; y++) {
            float r = Rt * (1 - 0.4f * y / Ht);
            int ri = (int)std::ceil(r);
            for (int dz = -ri; dz <= ri; dz++) for (int dx = -ri; dx <= ri; dx++) if (dx * dx + dz * dz <= r * r + 0.5f) put(gx + dx, g0 + y, gz + dz, log, true);
        }
        int nr = 5 + (int)(R(4) * 3);
        for (int q = 0; q < nr; q++) {  // buttress roots
            float a = q * 6.2832f / nr + R(10 + q) * 0.5f, L = 6 + R(20 + q) * 4;
            float eu = std::cos(a) * L, ew = std::sin(a) * L;
            seg(std::cos(a) * Rt, std::sin(a) * Rt, g0 + 4, eu, ew, gl(eu, ew), 0.6f, log, true);
        }
        int nb = 5 + (int)(R(5) * 4);
        auto crown = [&](float u, float w, float y, float r) {
            int ri = (int)std::ceil(r);
            for (int dy = -ri / 2; dy <= ri / 2 + 1; dy++) for (int dw = -ri; dw <= ri; dw++) for (int du = -ri; du <= ri; du++) {
                float q = (du * du + dw * dw) / (r * r) + (dy * dy) / (r * r * 0.3f);
                if (q < 1 - 0.3f * rnd3(du + (int)u, dy + (int)y, dw + (int)w, S + 11)) W(u + du, w + dw, y + dy, leaf, false);
            }
        };
        for (int q = 0; q < nb; q++) {
            float a = q * 2.4f + R(30 + q), y = g0 + Ht * (0.55f + 0.4f * q / nb), L = 7 + R(40 + q) * 6;
            float eu = std::cos(a) * L, ew = std::sin(a) * L, ey = y + L * 0.5f;
            seg(0, 0, y, eu, ew, ey, 0.6f, log, true);
            crown(eu, ew, ey + 1, 4.5f + R(50 + q) * 2);
        }
        crown(0, 0, (float)(g0 + Ht + 1), 6.5f);
        break;
    }
    case Gen::SITE_LIGHTNING_TREE: {
        int H = 10 + (int)(R(2) * 7);
        for (int y = -1; y < H; y++) {
            put(gx, g0 + y, gz, B_CHARRED_LOG, true);
            if (y < H - 3) { put(gx + 1, g0 + y, gz, B_CHARRED_LOG, true); put(gx, g0 + y, gz + 1, B_CHARRED_LOG, true); put(gx + 1, g0 + y, gz + 1, B_CHARRED_LOG, true); }
        }
        // a shattered top and two bare limbs; a third limb torn off and lying on the ground
        seg(0, 0, (float)(g0 + H - 4), 3, 1, (float)(g0 + H), 0, B_CHARRED_LOG, true);
        seg(0, 0, (float)(g0 + H - 6), -3, -2, (float)(g0 + H - 3), 0, B_CHARRED_LOG, true);
        { float u = 4 + R(3) * 2, w = 2; seg(u, w, gl(u, w) + 1, u + 6, w + 1, gl(u + 6, w + 1) + 1, 0, B_CHARRED_LOG, true); }
        for (int dz = -4; dz <= 4; dz++) for (int dx = -4; dx <= 4; dx++) {  // scorched ground; grass gone
            if (dx * dx + dz * dz > 16 * (0.6f + 0.6f * rnd(gx + dx, gz + dz, S + 12))) continue;
            int gg = ground(gx + dx, gz + dz);
            put(gx + dx, gg, gz + dz, B_ASH, true);
            put(gx + dx, gg + 1, gz + dz, B_AIR, false);
        }
        int nf = 3 + (int)(R(4) * 4);
        for (int q = 0; q < nf; q++) {  // fulgurites: glassy tubes run off through the ground where the strike went down
            float a = R(10 + q) * 6.2832f, L = 4 + R(20 + q) * 4;
            seg(0, 0, (float)g0, std::cos(a) * L, std::sin(a) * L, g0 - 1 - L * 0.5f, 0, B_FULGURITE, true);
        }
        break;
    }
    case Gen::SITE_PETRIFIED: {
        int n = 3 + (int)(R(2) * 5);
        for (int q = 0; q < n; q++) {
            float a = ang + (R(10 + q) - 0.5f) * 0.9f, L = 8 + R(20 + q) * 12, r = 0.8f + R(30 + q) * 0.7f;  // (laid down together by one old flood)
            float cu = (R(40 + q) - 0.5f) * 36, cw = (R(50 + q) - 0.5f) * 36;
            float du = std::cos(a), dw = std::sin(a);
            int gap = 3 + (int)(R(60 + q) * 3);
            for (float t = -L / 2; t <= L / 2; t += 0.5f) {
                if (((int)std::floor(t + L) % (gap + 1)) == gap) continue;  // broken into rounds
                float u = cu + du * t, w = cw + dw * t;
                ball(u, w, gl(u, w) + 0.3f, r, B_PETRIFIED_WOOD, true);
            }
        }
        break;
    }
    case Gen::SITE_AMBER: {
        float rad = 4 + R(2) * 3;
        for (float u = -rad; u <= rad; u += 1) for (float w = -rad; w <= rad; w += 1) {
            if (u * u + w * w > rad * rad) continue;
            float y = gl(u, w);
            for (int d = 0; d < 3; d++) {
                float e = rnd3((int)u, d, (int)w, S + 13);
                W(u, w, y - d, e < 0.18f ? B_AMBER : B_SHALE, true);
            }
        }
        ball(0, 0, g0 + 0.6f, 1.3f, B_AMBER, true);
        break;
    }
    case Gen::SITE_ERRATIC: {
        BlockId rk = g.rockAt(gx, g0 - 5, gz) == B_GRANITE ? B_GNEISS : B_GRANITE;
        float rx = 4 + R(2) * 5, ry = rx * (0.6f + R(3) * 0.2f), rz = rx * (0.7f + R(4) * 0.3f);
        bool split = R(5) < 0.3f;
        int ri = (int)std::ceil(std::max(rx, rz));
        for (int dy = -1; dy <= (int)std::ceil(ry * 2); dy++) for (int dw = -ri; dw <= ri; dw++) for (int du = -ri; du <= ri; du++) {
            float yy = dy - ry + 0.5f;
            float q = du * du / (rx * rx) + dw * dw / (rz * rz) + yy * yy / (ry * ry);
            if (q >= 1 - 0.18f * rnd3(du, dy, dw, S + 14)) continue;
            if (split && du == 0) continue;
            W((float)du, (float)dw, (float)(g0 + dy), rk, true);
        }
        break;
    }
    default: break;
    }
}

void Gen::column(Chunk& c) const {
    int x0 = c.cx * CS, z0 = c.cz * CS;
    constexpr int P = 3;  // heights around the chunk too (slopes, and how far down the open side of a cliff goes)
    int hs[CS + 2 * P][CS + 2 * P];
    for (int z = -P; z < CS + P; z++)
        for (int x = -P; x < CS + P; x++) hs[z + P][x + P] = std::max(YFLOOR + 8, std::min(YMAX - 40, surface(x0 + x, z0 + z)));
    int ckx, cky, ckz;
    clayBank(ckx, cky, ckz);
    // hot ground over magma pockets: spring basins cut down, travertine rims and geyser mounds built up
    Magma mg[6];
    int nmg = magmaNear(*this, (float)(x0 - P), (float)(z0 - P), (float)(x0 + CS + P), (float)(z0 + CS + P), mg, 6);
    int16_t poolLvl[CS][CS];   // a hot spring's water level over this column (-1 none)
    uint8_t hotMark[CS][CS];   // 1 rim, 2 mound, 3 vent
    for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) { poolLvl[z][x] = -1; hotMark[z][x] = 0; }
    for (int i = 0; i < nmg; i++) {
        const Magma& m = mg[i];
        for (int z = -P; z < CS + P; z++)
            for (int x = -P; x < CS + P; x++) {
                int wx = x0 + x, wz = z0 + z;
                int& hh = hs[z + P][x + P];
                bool in = x >= 0 && z >= 0 && x < CS && z < CS;
                for (int j = 0; j < m.nPool; j++) {
                    const HotPool& q = m.pool[j];
                    float dx = wx + 0.5f - q.x, dz = wz + 0.5f - q.z;
                    if (std::fabs(dx) > q.r * 1.3f + 4 || std::fabs(dz) > q.r * 1.3f + 4) continue;
                    float d = std::sqrt(dx * dx + dz * dz) + (vnoise(wx / 3.5f, wz / 3.5f, seed + 1321) - 0.5f) * (1.2f + q.r * 0.45f);  // (lobed, not round)
                    if (d < q.r) {
                        hh = std::min(hh, q.level - 1 - (d < q.r * 0.55f ? 1 : 0) - (d < q.r * 0.25f ? 1 : 0));
                        if (in) poolLvl[z][x] = (int16_t)q.level;
                    } else if (d < q.r + 2) {
                        hh = std::max(hh, q.level);
                        if (in) hotMark[z][x] = 1;
                    }
                }
                for (int j = 0; j < m.nGey; j++) {
                    const Geyser& q = m.gey[j];
                    float dx = (float)(wx - q.x), dz = (float)(wz - q.z);
                    float d = std::sqrt(dx * dx + dz * dz);
                    if (d >= q.r) continue;
                    float t = std::pow(d / q.r, 0.8f);
                    hh = std::max(hh, (int)std::lround(q.top - t * std::max(0, q.top - hh)));
                    if (in) hotMark[z][x] = (wx == q.x && wz == q.z) ? 3 : 2;
                }
            }
    }
    // springs and tar seeps (basins cut into the ground, a lip raised on the low side) and rusty ground over ore
    Seep seeps[12]; int nsp = 0;
    for (int j = fdiv(z0 - 8, SEEP_CELL); j <= fdiv(z0 + CS + 8, SEEP_CELL); j++)
        for (int i = fdiv(x0 - 8, SEEP_CELL); i <= fdiv(x0 + CS + 8, SEEP_CELL); i++) {
            Seep e = seepIn(*this, i, j);
            if (e.ok && nsp < 12) seeps[nsp++] = e;
        }
    int16_t seepLvl[CS][CS]; uint8_t seepKind[CS][CS];  // seepKind: 1 spring pool, 2 tar, 3 lip / wet ring
    for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) { seepLvl[z][x] = -1; seepKind[z][x] = 0; }
    for (int i = 0; i < nsp; i++) {
        const Seep& e = seeps[i];
        for (int z = -P; z < CS + P; z++)
            for (int x = -P; x < CS + P; x++) {
                int wx = x0 + x, wz = z0 + z;
                float dx = wx + 0.5f - e.x, dz = wz + 0.5f - e.z;
                if (std::fabs(dx) > e.r * 1.4f + 6 || std::fabs(dz) > e.r * 1.4f + 6) continue;
                float d = std::sqrt(dx * dx + dz * dz) + (vnoise(wx / 3.0f, wz / 3.0f, seed + 1413) - 0.5f) * (0.8f + e.r * 0.4f);
                int& hh = hs[z + P][x + P];
                bool in = x >= 0 && z >= 0 && x < CS && z < CS;
                if (e.hole) {  // a pothole: a bowl, dry or holding a pond a step under its rim
                    if (d < e.r) {
                        float q = d / e.r;
                        hh = std::min(hh, e.level - std::max(1, (int)std::lround(e.depth * (1 - q * q))));
                        if (in) { seepLvl[z][x] = (int16_t)(e.level - 1); seepKind[z][x] = e.wet ? 6 : 7; }
                    } else if (e.wet && d < e.r + 3 && in && !seepKind[z][x]) seepKind[z][x] = 4;
                    continue;
                }
                if (d < e.r) {
                    hh = e.tar ? std::min(hh, e.level) : std::min(hh, e.level - 1);
                    if (in) { seepLvl[z][x] = (int16_t)e.level; seepKind[z][x] = e.tar ? 2 : 1; }
                } else if (d < e.r + 1.5f) {
                    hh = std::max(hh, e.level);
                    if (in) seepKind[z][x] = 3;
                } else if (d < e.r + 5 && in && !seepKind[z][x]) seepKind[z][x] = 4 + (e.tar ? 1 : 0);  // the wet (or tarry) ring
            }
    }
    // deposit bodies reaching up to the ground here: they crop out (and caps colour the ground)
    DepBody sdb[16], gasb[4];
    int nsdb, ngas = 0;
    {
        int gmin = YMAX, gmax = YMIN;
        for (int z = 0; z < CS + 2 * P; z++) for (int x = 0; x < CS + 2 * P; x++) { gmin = std::min(gmin, hs[z][x]); gmax = std::max(gmax, hs[z][x]); }
        nsdb = depNear(*this, (float)x0, (float)z0, (float)(x0 + CS), (float)(z0 + CS), gmin - 4, gmax + 1, sdb, 16);
        // gas pockets close under the ground: some gas seeps up through the cracks
        DepBody tmp[16];
        int nt = depNear(*this, (float)x0, (float)z0, (float)(x0 + CS), (float)(z0 + CS), gmin - 40, gmax, tmp, 16);
        ngas = 0;
        for (int i = 0; i < nt && ngas < 4; i++) if (tmp[i].kind >= DK_GAS_COAL && tmp[i].y > tmp[i].surf - 40) gasb[ngas++] = tmp[i];
    }
    // copper bodies near the surface show as rusty soil and green stains over their footprint
    CuBody cub[4];
    int ncub = cuNear(*this, (float)x0, (float)z0, (float)(x0 + CS), (float)(z0 + CS), cub, 4);
    // rockslides: the scar stripped to rock, the fan heaped with rubble
    EroSite es[12];
    int nes = eroNear(*this, (float)x0, (float)z0, (float)(x0 + CS), (float)(z0 + CS), es, 12);
    uint8_t slideAt[CS][CS]; float slideD[CS][CS];
    for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) slideAt[z][x] = 0;
    for (int i = 0; i < nes; i++) {
        if (!es[i].slide) continue;
        for (int z = -P; z < CS + P; z++)
            for (int x = -P; x < CS + P; x++) {
                float d;
                int m = slideMark(*this, es[i].s, x0 + x + 0.5f, z0 + z + 0.5f, d);
                if (!m) continue;
                int& hh = hs[z + P][x + P];
                if (m == 2) hh += (int)std::lround(2.4f * d * d);  // (the rubble heap)
                else if (d > 0.4f) hh -= 1;                         // (the scar's hollow)
                if (x >= 0 && z >= 0 && x < CS && z < CS && slideAt[z][x] == 0) { slideAt[z][x] = (uint8_t)m; slideD[z][x] = d; }
            }
    }
    // cave-ins: the ground sagged into a bowl around the shaft, cracked rubble at its lip
    CaveIn ci[4];
    int nci = caveInNear(*this, (float)(x0 - P), (float)(z0 - P), (float)(x0 + CS + P), (float)(z0 + CS + P), ci, 4);
    float ciD[CS][CS];
    for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) ciD[z][x] = 99;
    for (int i = 0; i < nci; i++)
        for (int z = -P; z < CS + P; z++)
            for (int x = -P; x < CS + P; x++) {
                float wx = x0 + x + 0.5f, wz = z0 + z + 0.5f;
                float d = std::hypot(wx - ci[i].x, wz - ci[i].z) + (vnoise(wx / 11.0f, wz / 11.0f, seed + 1715) - 0.5f) * 8;
                if (d >= ci[i].R) continue;
                float q = d / ci[i].R;
                hs[z + P][x + P] -= (int)std::lround(ci[i].sag * (1 - q * q) * (1 - q * q));  // (a soft bowl, no wall)
                if (x >= 0 && z >= 0 && x < CS && z < CS) ciD[z][x] = std::min(ciD[z][x], caveInD(*this, ci[i], wx, wz));
            }
    // a volcano near this chunk: its ash apron, a dormant one's crater lake, obsidian boulders
    Cone vc{}; float vcd = 0;
    bool vcNear = coneNear(*this, x0 + CS * 0.5f, z0 + CS * 0.5f, vc, vcd) && vcd < vc.r * 1.8f + CS;
    int craterLvl = -100000;
    if (vcNear && !vc.active && vcd < vc.r * vc.rcf + CS) {  // (the floor's level: the highest of a few points on it, so a creek cut doesn't lower it)
        float rf = vc.r * vc.rcf * 0.4f;
        for (int i = 0; i < 6; i++) craterLvl = std::max(craterLvl, surface((int)(vc.x + std::cos(i * 1.047f) * rf), (int)(vc.z + std::sin(i * 1.047f) * rf)) + (vc.type == 2 ? 45 : 9));
    }
    c.minGround = YMAX; c.maxTop = YMIN;
    int16_t fallTop[CS][CS]; bool anyFall = false;  // (a waterfall's lip level over the columns at its foot)
    for (int z = 0; z < CS; z++)
        for (int x = 0; x < CS; x++) {
            Chunk::Col& k = c.col[z * CS + x];
            int wx = x0 + x, wz = z0 + z, h = hs[z + P][x + P];
            int slope = 0;
            static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (auto& dd : D) slope = std::max(slope, std::abs(hs[z + P + dd[1]][x + P + dd[0]] - h));
            int lowN = h;
            for (int dz = -P; dz <= P; dz++)
                for (int dx = -P; dx <= P; dx++) lowN = std::min(lowN, hs[z + P + dz][x + P + dx]);
            int wt = waterTop(wx, wz, h);
            if (poolLvl[z][x] >= 0) wt = std::max(wt, (int)poolLvl[z][x]);
            if (seepKind[z][x] == 1 || (seepKind[z][x] == 6 && h < seepLvl[z][x])) wt = std::max(wt, (int)seepLvl[z][x]);
            if (h < craterLvl && std::hypot(wx - vc.x, wz - vc.z) < vc.r * vc.rcf) wt = std::max(wt, craterLvl);  // a crater lake
            River rv = river((float)wx, (float)wz);
            float d = rv.d, hw = rv.hw;
            fallTop[z][x] = -1;
            if (rv.fallH > 0 && d < hw && rv.fallD >= 0 && rv.fallD < 1.2f) { fallTop[z][x] = (int16_t)std::floor(rv.level + rv.fallH); anyFall = true; }
            bool damRubble = rv.damH > 0 && rv.fallD >= 0 && rv.fallD < 12 + hw * 2 && d < hw + 24 + 6 * rnd(wx, wz, seed + 3605);
            bool under = wt > h, shore = !under && (h <= SEA + 1 || (d < hw + 32 && h <= std::max((float)SEA, rv.level) + 1));
            BlockId top, sub;
            int soil;
            surfaceBlocks(wx, wz, h, slope, wt, top, sub, soil);
            BlockId vs = volcSurface(*this, wx, wz, h, under, shore);
            if (damRubble && !under && !vs) { float rr = rnd(wx, wz, seed + 3605); top = rr < 0.45f ? B_GRAVEL : rr < 0.8f ? B_COBBLE : rockAt(wx, h - 2, wz); sub = B_GRAVEL; soil = 4; }
            if (vs) { top = vs; sub = vs == B_LAVA ? B_BASALT : vs; soil = vs == B_BLACK_SAND ? 3 : vs == B_ASH ? 4 : 2; }
            else {
                // the landforms' own ground
                uint8_t fk = formKindAt(*this, wx, wz);
                float fr = rnd(wx, wz, seed + 3481);
                switch (fk) {
                case FK_ESKER: case FK_FAN: case FK_SEACANYON: top = B_GRAVEL; sub = B_GRAVEL; soil = 4; break;
                case FK_MORAINE: if (fr < 0.55f || slope > 2) top = B_GRAVEL; sub = B_GRAVEL; soil = 5; break;
                case FK_DUNE: top = B_SAND; sub = B_SAND; soil = 7; break;
                case FK_YARDANG: top = sub = vnoise(wx / 60.0f, wz / 60.0f, seed + 3482) > 0.5f ? B_RED_SANDSTONE : B_SANDSTONE; soil = 1; break;
                case FK_SLOT: top = B_SAND; sub = B_SAND; soil = 2; break;
                case FK_SPIT: case FK_TOMBOLO: top = fr < 0.08f ? B_GRAVEL : B_SAND; sub = B_SAND; soil = 6; break;
                case FK_CINDER: top = B_SCORIA; sub = B_SCORIA; soil = 4; break;
                case FK_TUFF: if (!under) { top = B_TUFF; sub = B_TUFF; soil = 3; } break;
                case FK_DOME: top = fr < 0.3f ? B_OBSIDIAN : fr < 0.55f ? B_PUMICE : B_TUFF; sub = B_OBSIDIAN; soil = 2; break;
                case FK_NECK: case FK_COLUMNS: top = B_COLUMN_BASALT; sub = B_COLUMN_BASALT; soil = 8; break;
                case FK_STACK: top = sub = rockAt(wx, h - 4, wz); soil = 1; break;
                case FK_RAISED: if (!under) { sub = B_SAND; soil = 3; if (fr < 0.25f) top = B_GRAVEL; } break;
                case FK_ABYSS:  // the deep floor: pale ooze, fields of manganese nodules, now and then a cold seep's crust
                    if (under) {
                        float nf = vnoise(wx / 70.0f, wz / 70.0f, seed + 3483);
                        top = nf > 0.62f ? B_NODULES : B_CLAY; sub = B_CLAY; soil = 4;
                        float sp = vnoise(wx / 9.0f, wz / 9.0f, seed + 3484) * smoothstepf(0.7f, 0.76f, vnoise(wx / 600.0f, wz / 600.0f, seed + 3485));
                        if (sp > 0.55f) { top = fr < 0.3f ? B_SULFUR : B_CALCITE; sub = B_CALCITE; }
                    }
                    break;
                default: break;
                }
                if (fk == FK_NONE && !under) {
                    FormNode fn = formAt(*this, (float)wx, (float)wz);
                    float dr = dryAt(fn);
                    // desert pavement: flat dry ground armoured with packed stones once the wind took the fines
                    if (dr > 0.4f && top == B_SAND && slope <= 1 && vnoise(wx / 160.0f, wz / 160.0f, seed + 3486) > 0.6f) top = fr < 0.7f ? B_GRAVEL : B_SANDSTONE;
                    // salt pans: the crust cracked into polygons
                    if (top == B_SALT) {
                        float px = wx / 7.0f, pz = wz / 7.0f;
                        int ix = (int)std::floor(px), iz = (int)std::floor(pz);
                        float d1 = 9, d2 = 9;
                        for (int j = -1; j <= 1; j++)
                            for (int i = -1; i <= 1; i++) {
                                float cx = ix + i + rnd(ix + i, iz + j, seed + 3487), cz = iz + j + rnd(ix + i, iz + j, seed + 3488);
                                float dd = (px - cx) * (px - cx) + (pz - cz) * (pz - cz);
                                if (dd < d1) { d2 = d1; d1 = dd; } else if (dd < d2) d2 = dd;
                            }
                        if (std::sqrt(d2) - std::sqrt(d1) < 0.12f) top = B_MUD;
                    }
                    // a maar's rim of tuff
                    Pond pd;
                    float pq = pondReach(*this, (float)wx, (float)wz, pd);
                    if (pq < 1.7f && pq > 0.95f && pd.kind == 2) { top = B_TUFF; sub = B_TUFF; }
                    // impact glass strewn around a crater
                    float cq; Crater ct = craterAt(*this, (float)wx, (float)wz, cq);
                    if (ct.on && cq > 1.1f && cq < 3.5f && fr < 0.04f * smoothstepf(3.5f, 1.2f, cq)) top = B_IMPACT_GLASS;
                }
            }
            if (vcNear && !vs && !under) {
                // the ash apron: on a live volcano bare grey ash near it and ash under the grass further out; on a
                // dormant one the ash has weathered into rich soil (lush grass over ash)
                float cd = std::hypot(wx - vc.x, wz - vc.z) + (fbm(wx / 90.0f, wz / 90.0f, seed + 651, 2) - 0.5f) * vc.r * 0.4f;
                float ash = smoothstepf(vc.r * 1.6f, vc.r * 0.55f, cd);
                float j = (vnoise(wx / 11.0f, wz / 11.0f, seed + 652) - 0.5f) * 0.5f + (rnd(wx, wz, seed + 653) - 0.5f) * 0.25f;
                bool soilTop = top == B_GRASS || top == B_LUSH_GRASS || top == B_SANDY_GRASS || top == B_DRY_GRASS || top == B_DIRT || top == B_PEAT;
                if (ash + j > 0.35f && soilTop) {
                    if (vc.active && ash + j > 0.85f) { top = B_ASH; sub = B_ASH; soil = std::max(soil, 4); }
                    else {
                        sub = B_ASH; soil = std::max(soil, 3);
                        if (!vc.active && (top == B_GRASS || top == B_SANDY_GRASS) && ash + j > 0.55f) top = B_LUSH_GRASS;
                    }
                }
            }
            int bi = biome((float)wx, (float)wz, (float)h);
            // the soils under the turf: loam in the meadows and broadleaf woods (the good farm soil), silt on the river
            // floodplains, clay-rich soil in the warm humid lands; scree on steep high slopes under the cliffs
            if (!under && sub == B_DIRT) {
                if (rv.hw >= 1.5f && rv.d < rv.hw + 30 + 20 * rv.hw && h <= rv.level + 4) sub = B_SILT;
                else if (biomeBase(bi) == BI_MEADOW || biomeBase(bi) == BI_FOREST) sub = B_LOAM;
                else if (biomeBase(bi) == BI_WARM_FOREST || biomeBase(bi) == BI_SAVANNA) sub = B_CLAY_SOIL;
            }
            if (!under && slope >= 3 && h > SEA + 50 && (top == B_STONE || top == B_GRAVEL || isRock(top)) &&
                vnoise(wx / 11.0f, wz / 11.0f, seed + 3621) > 0.45f) { top = B_SCREE; sub = B_SCREE; soil = std::max(soil, 2); }
            k.ground = (int16_t)h; k.water = (int16_t)wt; k.top = top; k.sub = sub;
            k.liq = B_WATER;
            if (under && wt > SEA) {  // a lake above the sea in hot country is lava
                Lake lk;
                if (lakeReach(*this, (float)wx, (float)wz, lk) < 1.2f && lk.lava) { k.liq = B_LAVA; k.top = B_BASALT; k.sub = B_BASALT; }
            }
            k.soil = (uint8_t)soil;
            k.lowN = (int16_t)lowN;
            k.clay = (uint8_t)clayDepthAt(*this, wx, wz, h, ckx, ckz);
            k.cover = B_AIR;
            if (!under && !vs) {
                float r = rnd(wx, wz, seed + 23);
                // how much grass grows, by biome
                float grassy = biomeDef(bi).grass;
                // (grass grows in clumps and thin patches, not evenly)
                grassy *= 0.3f + 1.4f * vnoise((0.8f * wx + 0.6f * wz) / 7.0f, (-0.6f * wx + 0.8f * wz) / 5.0f, seed + 1607);
                if ((top == B_GRASS || top == B_LUSH_GRASS || top == B_DRY_GRASS) && slope <= 2) {
                    // bare earth showing through here and there (worn spots, animal scrapes)
                    float pu = 0.6f * wx - 0.8f * wz + (vnoise(wx / 5.0f, wz / 5.0f, seed + 1609) - 0.5f) * 6;
                    float pv = 0.8f * wx + 0.6f * wz;
                    float ep = vnoise(pu / 6.0f, pv / 4.5f, seed + 1611) * 0.8f + vnoise(pu / 23.0f, pv / 17.0f, seed + 1617) * 0.2f + (rnd(wx, wz, seed + 1619) - 0.5f) * 0.1f;
                    if (ep > 0.79f - 0.03f * (1 - vegAt(*this, (float)wx, (float)wz, (float)h))) { top = ep > 0.82f ? B_DIRT : B_DRY_GRASS; k.top = top; }  // (ragged: dry grass at the edge)
                }
                // floor mushrooms: now and then in woods, everywhere in mushroom woods
                float mush = biomeDef(bi).mushrooms;
                float mr = rnd(wx, wz, seed + 24);
                bool grassTop = top == B_GRASS || top == B_LUSH_GRASS || top == B_SANDY_GRASS;
                if (mr < 0.07f && mush < 0.07f && grassTop && top != B_SANDY_GRASS)  // (the fungi layer: rich in damp old woods, none in the dry)
                    mush = std::max(mush * 0.3f, 0.07f * fungiAt(*this, (float)wx, (float)wz, (float)h));
                if (grassTop && top != B_SANDY_GRASS && mr < mush) k.cover = B_MUSHROOMS;
                else if (grassTop || top == B_DRY_GRASS || top == B_PEAT) {
                    if (top == B_SANDY_GRASS) grassy *= 0.5f;   // (thin grass on sand)
                    if (top == B_LUSH_GRASS) grassy = std::min(0.9f, grassy * 1.4f);
                    if ((d < hw + 6 || biomeBase(bi) == BI_MARSH || top == B_PEAT) && r < 0.3f) k.cover = B_REEDS;
                    else if (r < grassy) k.cover = B_TALLGRASS;
                    else if (r < grassy + 0.02f) k.cover = (d < hw + 16 && rnd(wx, wz, seed + 1623) < 0.5f) ? B_FLINT_PEBBLES : B_LOOSE_STONES;  // (creek-washed flint by the banks)
                    else if (r < grassy + 0.03f && biomeDef(bi).sticks) k.cover = B_FALLEN_STICKS;
                } else if (top == B_MUD) {
                    if (r < 0.35f) k.cover = B_REEDS;
                } else if (shore && k.clay == 0) {
                    if (r < 0.10f) k.cover = B_REEDS;
                    else if (r < 0.15f) k.cover = top == B_GRAVEL ? B_FLINT_PEBBLES : B_LOOSE_STONES;
                    else if (r < 0.17f) k.cover = B_FLINT_PEBBLES;
                    else if (r < 0.25f && top == B_SAND) k.cover = B_TALLGRASS;
                } else if ((isRock(top) || top == B_SNOW) && r < 0.05f) {
                    k.cover = B_LOOSE_STONES;
                } else if (top == B_SAND && r < 0.02f) {
                    k.cover = B_LOOSE_STONES;
                }
            }
            {
                float T, M;
                climateAt(*this, (float)wx, (float)wz, (float)std::max(h, (int)SEA), T, M);
                if (!vs) { plantCommunity(*this, wx, wz, h, wt, under, bi, T, M, k); biomeFlora(*this, wx, wz, under, bi, k); }
                if (int th = tallCoverH(k.cover, wx, wz, seed); th > 1 && !under) c.maxTop = std::max(c.maxTop, h + 1 + th);
                if (under && wt > SEA && wt - h <= 3 && k.liq == B_WATER) c.maxTop = std::max(c.maxTop, wt + 1);  // (room for lily pads)
                if (k.top == B_PACKED_ICE || k.sub == B_PACKED_ICE) k.cover = B_AIR;  // (a glacier: see surfaceBlocks)
                // what the water is: salt in the sea, brackish where a river meets it, muddy in the big lowland
                // rivers and the marshes (mud in the shallowest marsh pools), brine in the lakes of hot dry country
                if (under && k.liq == B_WATER) {
                    bool riv = rv.hw >= 1 && rv.d < rv.hw + 3;
                    if (wt <= SEA) k.liq = rv.hw >= 2 && rv.d < rv.hw + 30 && rv.level <= SEA + 4 ? B_BRACKISH_WATER : B_SALT_WATER;
                    else if (riv && rv.hw >= 2.5f && wt < SEA + 60 && (M > 0.35f || rv.hw >= 5) && vnoise(wx / 1500.0f, wz / 1500.0f, seed + 3611) > 0.3f && !nearSpawn(*this, wx, wz, 300)) k.liq = B_MUDDY_WATER;  // (the start's river runs clear)
                    else if (biomeBase(bi) == BI_MARSH) k.liq = wt - h <= 1 && vnoise(wx / 8.0f, wz / 8.0f, seed + 3612) > 0.6f ? B_MUD_POOL : B_MUDDY_WATER;
                    else if (!riv && M < 0.22f && T > 0.5f) k.liq = B_BRINE;
                }
                // quicksand: waterlogged sand in river bars, sandy shores and desert washes, in patches
                if (!under && !vs && k.top == B_SAND && slope <= 1 && vnoise(wx / 13.0f, wz / 13.0f, seed + 3613) > 0.74f &&
                    ((rv.hw >= 1 && rv.d < rv.hw + 6 && h <= rv.level + 2) || (h <= SEA + 1 && h >= SEA - 1) || (M < 0.25f && formKindAt(*this, wx, wz) == FK_FAN)))
                    { k.top = k.sub = B_QUICKSAND; k.soil = 3; k.cover = B_AIR; }
                iceAt(*this, wx, wz, h, wt, T, k);
                // slush: half-frozen water on cold lakes and rivers, and between the floes on a cold sea
                if (!k.ice && under && T < 0.17f && isWaterLike(k.liq) && (wt > SEA || (T < 0.12f && vnoise(wx / 25.0f, wz / 25.0f, seed + 3614) > 0.55f)))
                    { k.ice = B_SLUSH; k.iceLo = k.iceHi = (int16_t)wt; }
                if (k.ice) {
                    if (k.iceLo <= h + 1 && k.iceHi > h) k.cover = B_AIR;
                    c.maxTop = std::max(c.maxTop, (int)k.iceHi);
                }
            }
            if (uint8_t sk = seepKind[z][x]) {
                float rr = rnd(wx, wz, seed + 1415);
                if (sk == 1) { k.top = rr < 0.5f ? B_MUD : B_GRAVEL; k.sub = B_CLAY; k.cover = B_AIR; }
                else if (sk == 6 || sk == 7) {  // a scoured pothole: gravel and bare rock, silt in a pond
                    if (under) { k.top = rr < 0.5f ? B_GRAVEL : B_CLAY; k.sub = B_GRAVEL; }
                    else { k.top = rr < 0.45f ? B_GRAVEL : rr < 0.8f ? rockAt(wx, h - 1, wz) : B_COBBLE; k.sub = B_GRAVEL; k.cover = rr > 0.85f ? B_LOOSE_STONES : B_AIR; }
                }
                else if (sk == 2) { k.top = k.sub = B_TAR_POOL; k.soil = 3; k.cover = B_AIR; }  // (a tar pit: liquid tar a few deep)
                else if (!under) {
                    bool tarry = sk == 5;
                    if (sk == 3) { k.top = tarry ? B_TAR : B_MUD; k.sub = tarry ? B_DIRT : B_CLAY; k.cover = tarry ? B_AIR : rr < 0.5f ? B_REEDS : B_AIR; }
                    else if (tarry) { if (rr < 0.35f) { k.top = B_TAR; k.cover = B_AIR; } else if (k.top == B_GRASS || k.top == B_LUSH_GRASS) k.top = B_DRY_GRASS; }
                    else if (k.top == B_GRASS || k.top == B_DRY_GRASS || k.top == B_SANDY_GRASS) { k.top = rr < 0.3f ? B_PEAT : B_LUSH_GRASS; if (rr < 0.35f) k.cover = B_REEDS; }
                }
            }
            if (slideAt[z][x] && !under) {
                float rr = rnd(wx, wz, seed + 1471), d = slideD[z][x];
                if (slideAt[z][x] == 1) {
                    if (rr < 0.3f + 0.7f * d) { k.top = rr < 0.6f ? rockAt(wx, h - 1, wz) : B_GRAVEL; k.sub = B_GRAVEL; k.soil = 2; k.cover = rr > 0.9f ? B_LOOSE_STONES : B_AIR; }
                } else if (rr < 0.35f + 0.75f * d) {
                    k.top = rr < 0.5f ? B_GRAVEL : rr < 0.75f ? B_COBBLE : rockAt(wx, h - 1, wz); k.sub = B_GRAVEL; k.soil = 3;
                    k.cover = rnd(wx, wz, seed + 1473) < 0.3f ? B_LOOSE_STONES : B_AIR;
                }
            }
            if (ciD[z][x] < 2.2f && !under) {  // a cave-in's lip: cracked rubble, nothing growing on the brink
                float rr = rnd(wx, wz, seed + 1717);
                if (ciD[z][x] < 1.0f) k.cover = B_AIR;
                else if (rr < smoothstepf(2.2f, 1.1f, ciD[z][x]) * 1.1f) {
                    k.top = rr < 0.4f ? B_GRAVEL : rr < 0.7f ? B_COBBLE : rockAt(wx, h - 1, wz); k.sub = B_GRAVEL; k.soil = 2;
                    k.cover = rnd(wx, wz, seed + 1719) < 0.2f ? B_LOOSE_STONES : B_AIR;
                }
            }
            {
                // tin placer: dark heavy tin-bearing gravel caught in streaks in the beds and bars of streams
                // draining a tin district (granite country)
                // (any granite country sheds some: tin weathers out of its veins and pegmatites and the streams sort it)
                OreDist od = oreDist(*this, (float)wx, (float)wz);
                float tf = std::max(od.tin, d < hw + 8 || formKindAt(*this, wx, wz) == FK_FAN ? 0.7f * smoothstepf(0.46f, 0.38f, rockColumn(*this, wx, wz).p) : 0.0f);
                bool bed = d < hw + 3 && hw >= 0.6f && (under || k.top == B_GRAVEL || k.top == B_SAND);
                bool fan = formKindAt(*this, wx, wz) == FK_FAN && k.top == B_GRAVEL;
                if (tf > 0.15f && (bed || fan)) {
                    float st = vnoise(wx / 4.0f, wz / 9.0f, seed + 1891) * 0.6f + vnoise(wx / 50.0f, wz / 50.0f, seed + 1893) * 0.4f;
                    if (st > (fan ? 0.7f : 0.62f) - 0.14f * tf) { k.top = B_TIN_GRAVEL; k.sub = B_TIN_GRAVEL; k.soil = std::max<int>(k.soil, 2 + (int)(st * 3)); k.cover = B_AIR; }
                }
                // bog iron: nodular iron-rich patches in the soil of marsh margins, bogs and seeps
                bool boggy = k.top == B_PEAT || k.top == B_MUD || seepKind[z][x] == 3 || seepKind[z][x] == 4 || biomeBase(bi) == BI_MARSH;
                if (boggy && !under) {
                    float bn = vnoise(wx / 13.0f, wz / 10.0f, seed + 1895) * 0.75f + rnd(wx, wz, seed + 1897) * 0.25f;
                    float lim = 0.62f - 0.08f * od.fe;
                    if (bn > lim) { k.sub = B_BOG_IRON; k.soil = std::max<int>(k.soil, 3); if (bn > lim + 0.13f && k.top != B_PEAT) { k.top = B_BOG_IRON; k.cover = B_AIR; } }
                }
            }
            {
                OreDist od = oreDist(*this, (float)wx, (float)wz);
                // gold and diamond placers: heavy grains caught in the gravel of stream beds and bars
                if (d < hw + 3 && hw >= 0.6f && (under || k.top == B_GRAVEL || k.top == B_SAND) && (od.gold > 0.15f || od.kimb > 0.15f)) {
                    float st = vnoise(wx / 5.0f, wz / 11.0f, seed + 1961) * 0.6f + vnoise(wx / 60.0f, wz / 60.0f, seed + 1963) * 0.4f;
                    bool dia = od.kimb > od.gold;
                    if (st > (dia ? 0.8f : 0.74f) - 0.1f * std::max(od.gold, od.kimb)) { k.top = dia ? B_DIAMOND_GRAVEL : B_GOLD_GRAVEL; k.sub = B_GRAVEL; k.cover = B_AIR; }
                }
                // gem gravels: sapphire, ruby and garnet washed out of the old and volcanic rock into the stream bars
                else if (d < hw + 3 && hw >= 0.6f && (under || k.top == B_GRAVEL || k.top == B_SAND) && (od.mafic > 0.25f || od.volc > 0.25f)) {
                    float st = vnoise(wx / 6.0f, wz / 12.0f, seed + 1965) * 0.6f + vnoise(wx / 70.0f, wz / 70.0f, seed + 1967) * 0.4f;
                    if (st > 0.78f - 0.1f * std::max(od.mafic, od.volc)) { k.top = B_GEM_GRAVEL; k.sub = B_GRAVEL; k.cover = B_AIR; }
                }
                // heavy-mineral sands: dark streaks along beaches of the heavy-mineral coasts
                if (od.coast > 0.2f && k.top == B_SAND && h <= SEA + 4 && h >= SEA - 6) {
                    float st = vnoise(wx / 3.0f, wz / 14.0f, seed + 1965) * 0.6f + vnoise(wx / 40.0f, wz / 40.0f, seed + 1967) * 0.4f;
                    if (st > 0.7f - 0.1f * od.coast) {
                        float r2 = rnd(wx, wz, seed + 1969);
                        k.top = r2 < 0.7f ? B_ILMENITE_SAND : r2 < 0.88f ? B_MONAZITE_SAND : B_RUTILE;
                        k.sub = st > 0.8f ? k.top : B_SAND;
                    }
                }
            }
            for (int i = 0; i < ngas && !under; i++) {  // over a shallow gas pocket: a patch of dead, bare ground where it seeps
                const DepBody& gb = gasb[i];
                float dx = wx + 0.5f - gb.x, dz = wz + 0.5f - gb.z;
                float u = dx * gb.ca + dz * gb.sa, v = -dx * gb.sa + dz * gb.ca;
                float f = (u * u) / (0.25f * gb.L * gb.L) + (v * v) / (0.25f * gb.W * gb.W) + (vnoise(wx / 4.0f, wz / 4.0f, seed + 1975) - 0.5f) * 0.8f;
                if (f > 1.3f) continue;
                if (k.top == B_GRASS || k.top == B_LUSH_GRASS || k.top == B_SANDY_GRASS) k.top = f < 0.6f && rnd(wx, wz, seed + 1977) < 0.6f ? B_DIRT : B_DRY_GRASS;
                if (k.cover == B_TALLGRASS || k.cover == B_MUSHROOMS || k.cover == B_REEDS) k.cover = B_AIR;
                if (gb.kind == DK_GAS_SOUR && f < 0.5f && rnd(wx, wz, seed + 1979) < 0.15f) k.top = B_SULFUR;  // (sulfur crusting the vents)
                break;
            }
            for (int i = 0; i < nsdb && !under; i++) {  // a deposit cropping out: its own blocks on the ground, patchy
                const DepBody& db = sdb[i];
                bool cap = DEP[db.kind].shape == DS_CAP;
                float t = depZone(*this, db, wx, h - 1, wz, 1);
                if (t < 0) continue;
                if (!cap && rnd(wx, wz, seed + 1971) > 0.55f) continue;
                if (cap && vnoise(wx / 6.0f, wz / 6.0f, seed + 1973) < 0.45f) continue;  // (caps: soil and grass over much of it)
                BlockId f = depFill(*this, db, t, wx, h - 1, wz, k.top);
                if (!f || f == B_GAS_ROCK || f == B_OIL_SAND || f == B_BRINE_ROCK || f == B_HOT_ROCK || isGas(f)) continue;
                k.top = f;
                if (k.cover == B_TALLGRASS || k.cover == B_MUSHROOMS || k.cover == B_FALLEN_STICKS) k.cover = B_AIR;
                break;
            }
            for (int i = 0; i < ncub && !under; i++) {  // rusty gossan and malachite stains over a copper body
                float f = cuFoot(*this, cub[i], wx + 0.5f, wz + 0.5f);
                float top = cub[i].y + cub[i].ry;  // (the zone's top: the shallower, the more it shows)
                float show = smoothstepf(1.0f, 0.55f, f) * smoothstepf(h - 110.0f, h - 25.0f, top);
                if (show <= 0) continue;
                float pt = vnoise(wx / 9.0f, wz / 9.0f, seed + 1417) * 0.7f + rnd(wx, wz, seed + 1419) * 0.3f;
                if (pt < 0.85f - 0.35f * show) continue;
                bool soilTop = k.top == B_GRASS || k.top == B_DRY_GRASS || k.top == B_LUSH_GRASS || k.top == B_SANDY_GRASS || k.top == B_DIRT;
                if (soilTop) { k.top = rnd(wx, wz, seed + 1887) < 0.12f * show ? B_MALACHITE : B_GOSSAN; if (k.sub == B_DIRT || k.sub == B_SAND) k.sub = B_GOSSAN; }
                else if (isRock(k.top) && rnd(wx, wz, seed + 1889) < 0.5f) k.top = B_MALACHITE;
                if (k.cover == B_TALLGRASS || k.cover == B_MUSHROOMS) k.cover = rnd(wx, wz, seed + 1421) < 0.3f ? B_TALLGRASS : B_AIR;
                break;
            }
            if (nmg) {  // the hot ground over a magma pocket
                float heat = 0, apron = 0;
                for (int i = 0; i < nmg; i++) {
                    heat = std::max(heat, magmaHeatOf(*this, mg[i], (float)wx, (float)wz));
                    for (int j = 0; j < mg[i].nPool; j++) {
                        const HotPool& q = mg[i].pool[j];
                        float d = std::hypot(wx + 0.5f - q.x, wz + 0.5f - q.z);
                        apron = std::max(apron, smoothstepf(q.r + 7, q.r + 2, d));
                    }
                }
                uint8_t hm = hotMark[z][x];
                float rr = rnd(wx, wz, seed + 1323);
                if (poolLvl[z][x] >= 0) { k.top = k.sub = B_TRAVERTINE; k.soil = 2; k.cover = B_AIR; k.liq = B_HOT_WATER; }
                else if (hm) { k.top = hm == 3 ? B_GEYSER : B_TRAVERTINE; k.sub = B_TRAVERTINE; k.soil = 3; k.cover = B_AIR; }
                else if (!under && (heat > 0.25f || apron > 0)) {
                    float hot = heat + (vnoise(wx / 7.0f, wz / 7.0f, seed + 1325) - 0.5f) * 0.35f + (rr - 0.5f) * 0.2f;
                    // (patch noise on rotated, warped coordinates, so patches are blotches, not squares)
                    float pu = 0.8f * wx + 0.6f * wz + (vnoise(wx / 6.0f, wz / 6.0f, seed + 1337) - 0.5f) * 7;
                    float pv = -0.6f * wx + 0.8f * wz + (vnoise(wx / 6.0f + 9, wz / 6.0f, seed + 1339) - 0.5f) * 7;
                    auto patch = [&](float sc, uint32_t sd) { return vnoise(pu / sc, pv / sc, seed + sd); };
                    if (k.top == B_SNOW || k.top == B_PACKED_ICE) {  // (warm ground: no snow; green in the cold)
                        k.top = hot > 0.5f ? B_GRAVEL : B_GRASS; k.sub = B_DIRT; k.soil = 2; k.cover = B_AIR;
                    }
                    if (apron > 0 && rr < apron * 0.85f) { k.top = B_TRAVERTINE; k.sub = B_TRAVERTINE; k.cover = B_AIR; }
                    else if (hot > 0.85f && slope <= 1 && patch(3.5f, 1327) > 0.8f) { k.top = B_MUD_POOL; k.sub = B_MUD; k.soil = 2; k.cover = B_AIR; }  // mud pots: bubbling liquid mud
                    else if (hot > 0.8f && patch(5.0f, 1329) > 0.7f) { k.top = B_SULFUR; k.sub = B_TRAVERTINE; k.cover = B_AIR; }
                    else if (hot > 0.62f && patch(9.0f, 1331) > 0.58f) { k.top = B_TRAVERTINE; k.sub = B_TRAVERTINE; k.cover = B_AIR; }
                    else if (hot > 0.42f && (k.top == B_GRASS || k.top == B_LUSH_GRASS || k.top == B_SANDY_GRASS || k.top == B_PEAT)) {
                        k.top = B_DRY_GRASS;
                        if (k.cover == B_TALLGRASS && rr < 0.5f) k.cover = B_AIR;
                    }
                }
                if (heat > 0.3f || poolLvl[z][x] >= 0 || hm) { k.ice = 0; k.iceLo = 1; k.iceHi = 0; }
            }
            c.minGround = std::min(c.minGround, h);
            c.maxTop = std::max(c.maxTop, std::max(wt, h + 1));
            c.skyTop[z * CS + x] = k.ice ? std::max(h, (int)k.iceHi) : h;
        }
    // Trees from this chunk's and its neighbours' cells (canopies cross chunk borders).
    c.deco.clear();
    v3 sp = spawnPoint();
    float spawnX = sp.x, spawnZ = sp.z;
    auto put = [&](int wx, int wy, int wz, BlockId b, bool over) {
        int lx = wx - x0, lz = wz - z0;
        if (lx < 0 || lz < 0 || lx >= CS || lz >= CS || wy <= YFLOOR || wy > YMAX) return;
        c.deco.push_back({(uint8_t)lx, (uint8_t)lz, b, (uint8_t)over, (int16_t)wy});
        c.maxTop = std::max(c.maxTop, wy);
        if (opaqueBlock(b)) c.skyTop[lz * CS + lx] = std::max(c.skyTop[lz * CS + lx], wy);
    };
    for (int i = 0; i < nes; i++) {
        if (!es[i].slide) continue;
        const Slide& sd = es[i].s;
        if (sd.fx + sd.fr < x0 - 4 || sd.fx - sd.fr > x0 + CS + 4 || sd.fz + sd.fr < z0 - 4 || sd.fz - sd.fr > z0 + CS + 4) continue;
        int nb = 3 + (int)(sd.fr / 3);
        for (int j = 0; j < nb; j++) {  // boulders tumbled into the fan
            uint32_t hh = ghash((int)sd.x + j * 7, (int)sd.z, seed + 1475);
            float a = (hh & 1023) / 1023.0f * 6.2832f, rd = std::sqrt(((hh >> 10) & 1023) / 1023.0f) * sd.fr * 0.85f;
            int ox = (int)(sd.fx + std::cos(a) * rd), oz = (int)(sd.fz + std::sin(a) * rd);
            if (ox < x0 - 4 || ox >= x0 + CS + 4 || oz < z0 - 4 || oz >= z0 + CS + 4) continue;
            int lx = ox - x0, lz = oz - z0;
            int gy = (lx >= -P && lz >= -P && lx < CS + P && lz < CS + P) ? hs[lz + P][lx + P] : surface(ox, oz);
            BlockId rock = rockAt(ox, gy - 4, oz);
            float rx = 0.9f + 1.6f * (((hh >> 20) & 255) / 255.0f), ry = rx * 0.8f, rz = rx * (0.7f + 0.5f * rnd(j, (int)sd.x, seed + 1477));
            int R = (int)std::ceil(std::max(rx, rz));
            for (int dz = -R; dz <= R; dz++)
                for (int dx = -R; dx <= R; dx++)
                    for (int dy = 0; dy <= (int)std::ceil(ry * 1.6f); dy++) {
                        float q = dx * dx / (rx * rx) + dz * dz / (rz * rz) + (dy - 0.3f) * (dy - 0.3f) / (ry * ry);
                        if (q < 1 - 0.3f * rnd3(ox + dx, gy + dy, oz + dz, seed + 1479)) put(ox + dx, gy + dy, oz + dz, rock == B_STONE ? B_COBBLE : rock, true);
                    }
        }
    }
    if (vcNear) {
        // obsidian boulders strewn over a volcano's flanks and foot (more on a dormant one, the rest buried in ash)
        for (int bz = fdiv(z0 - 4, 11); bz <= fdiv(z0 + CS + 4, 11); bz++)
            for (int bx = fdiv(x0 - 4, 11); bx <= fdiv(x0 + CS + 4, 11); bx++) {
                uint32_t hh = ghash(bx, bz, seed + 655);
                int ox = bx * 11 + (int)(hh % 11), oz = bz * 11 + (int)((hh >> 8) % 11);
                float dd = std::hypot(ox - vc.x, oz - vc.z);
                float p = (vc.active ? 0.05f : 0.11f) * smoothstepf(vc.r * 1.3f, vc.r * 0.5f, dd) * smoothstepf(vc.r * vc.rcf, vc.r * vc.rcf + vc.r * 0.08f, dd);
                if (((hh >> 16) & 1023) / 1024.0f >= p) continue;
                int gy = surface(ox, oz);
                if (waterTop(ox, oz, gy) >= gy) continue;
                float rx = 1.2f + 1.8f * rnd(bx, bz, seed + 656), ry = rx * (0.6f + 0.5f * rnd(bx, bz, seed + 657)), rz = rx * (0.7f + 0.5f * rnd(bx, bz, seed + 658));
                int R = (int)std::ceil(std::max(rx, rz));
                for (int dz = -R; dz <= R; dz++)
                    for (int dx = -R; dx <= R; dx++)
                        for (int dy = -1; dy <= (int)std::ceil(ry); dy++) {
                            float q = dx * dx / (rx * rx) + dz * dz / (rz * rz) + (dy + 0.5f) * (dy + 0.5f) / (ry * ry);
                            if (q < 1 - 0.25f * rnd3(ox + dx, gy + dy, oz + dz, seed + 659)) put(ox + dx, gy + dy, oz + dz, B_OBSIDIAN, true);
                        }
            }
    }
    {
        // the landforms' loose pieces: erratic boulders the ice dropped, natural arches in desert rock and off rocky
        // coasts, petrified logs weathering out of old ash and desert beds, fulgurites in dune crests, whale falls
        FormNode cf = formAt(*this, x0 + CS * 0.5f, z0 + CS * 0.5f);
        float cgl = glacAt(*this, cf, x0 + CS * 0.5f, z0 + CS * 0.5f), cdr = dryAt(cf);
        auto gyAt = [&](int ox, int oz) {
            int lx = ox - x0, lz = oz - z0;
            return (lx >= -P && lz >= -P && lx < CS + P && lz < CS + P) ? hs[lz + P][lx + P] : surface(ox, oz);
        };
        auto blob = [&](int ox, int gy, int oz, float rx, float ry, float rz, BlockId b, uint32_t sd) {
            int R = (int)std::ceil(std::max(rx, rz));
            for (int dz = -R; dz <= R; dz++)
                for (int dx = -R; dx <= R; dx++)
                    for (int dy = -1; dy <= (int)std::ceil(ry * 1.6f); dy++) {
                        float q = dx * dx / (rx * rx) + dz * dz / (rz * rz) + (dy - 0.3f) * (dy - 0.3f) / (ry * ry);
                        if (q < 1 - 0.25f * rnd3(ox + dx, gy + dy, oz + dz, sd)) put(ox + dx, gy + dy, oz + dz, b, true);
                    }
        };
        if (cgl > 0.35f) {
            static const BlockId ERR[5] = {B_GRANITE, B_GNEISS, B_BASALT, B_MARBLE, B_SCHIST};
            for (int bz = fdiv(z0 - 6, 48); bz <= fdiv(z0 + CS + 6, 48); bz++)
                for (int bx = fdiv(x0 - 6, 48); bx <= fdiv(x0 + CS + 6, 48); bx++) {
                    if (rnd(bx, bz, seed + 3491) > 0.3f * cgl) continue;
                    int ox = bx * 48 + (int)(rnd(bx, bz, seed + 3492) * 48), oz = bz * 48 + (int)(rnd(bx, bz, seed + 3493) * 48);
                    if (ox < x0 - 5 || ox >= x0 + CS + 5 || oz < z0 - 5 || oz >= z0 + CS + 5) continue;
                    int gy = gyAt(ox, oz);
                    if (gy > SEA + 280 || waterTop(ox, oz, gy) >= gy) continue;
                    float r = 1.4f + 2.2f * rnd(bx, bz, seed + 3494);
                    blob(ox, gy, oz, r, r * 0.75f, r * (0.7f + 0.5f * rnd(bx, bz, seed + 3495)), ERR[ghash(bx, bz, seed + 3496) % 5], seed + 3497);
                }
        }
        // natural arches: a span of rock 12-28 across standing on two feet
        for (int az = fdiv(z0 - 20, 260); az <= fdiv(z0 + CS + 20, 260); az++)
            for (int ax = fdiv(x0 - 20, 260); ax <= fdiv(x0 + CS + 20, 260); ax++) {
                if (rnd(ax, az, seed + 3501) > 0.5f) continue;
                int ox = ax * 260 + 20 + (int)(rnd(ax, az, seed + 3502) * 220), oz = az * 260 + 20 + (int)(rnd(ax, az, seed + 3503) * 220);
                float A = 6 + 8 * rnd(ax, az, seed + 3504), H = 7 + 11 * rnd(ax, az, seed + 3505), W = 2.2f + 1.6f * rnd(ax, az, seed + 3506), T = 3 + 3 * rnd(ax, az, seed + 3507);
                if (ox + A + 4 < x0 || ox - A - 4 >= x0 + CS || oz + A + 4 < z0 || oz - A - 4 >= z0 + CS) continue;
                int gy = surface(ox, oz);
                FormNode af = formAt(*this, (float)ox, (float)oz);
                bool desert = dryAt(af) > 0.4f && gy > SEA + 4, sea = gy < SEA - 1 && gy > SEA - 12 && af.sea > 0.2f && af.sea < 0.8f;
                if (!desert && !sea) continue;
                if (sea) gy = SEA - 3;
                BlockId rock = desert ? (vnoise(ox / 300.0f, oz / 300.0f, seed + 3508) > 0.45f ? B_RED_SANDSTONE : B_SANDSTONE) : rockAt(ox, gy - 6, oz);
                float a = rnd(ax, az, seed + 3509) * 3.1416f, ca = std::cos(a), sa = std::sin(a);
                int R = (int)std::ceil(A + W + 1);
                for (int dz = -R; dz <= R; dz++)
                    for (int dx = -R; dx <= R; dx++) {
                        float u = dx * ca + dz * sa, v = -dx * sa + dz * ca;
                        if (std::fabs(v) > T * 0.5f + 0.3f * vnoise((ox + dx) / 3.0f, (oz + dz) / 3.0f, seed + 3510)) continue;
                        int lo = std::min(gy, gyAt(ox + dx, oz + dz)) - 1;
                        for (int y = lo; y <= gy + (int)(H + W) + 1; y++) {
                            float eu = u / A, ey = (y - gy) / H;
                            float e = std::sqrt(eu * eu + ey * ey);
                            bool rib = std::fabs(e - 1) * std::min(A, H) < W * 0.5f && y >= gy - 1;
                            bool leg = std::fabs(eu) > 0.75f && std::fabs(eu) < 1 + W / A && y < gy;
                            if (rib || leg) put(ox + dx, y, oz + dz, rock, true);
                        }
                    }
            }
        // petrified logs and stumps
        if ((cf.volc > 0.4f && cf.age > 0.4f) || cdr > 0.4f) {
            for (int bz = fdiv(z0 - 6, 11); bz <= fdiv(z0 + CS + 6, 11); bz++)
                for (int bx = fdiv(x0 - 6, 11); bx <= fdiv(x0 + CS + 6, 11); bx++) {
                    int ox = bx * 11 + (int)(rnd(bx, bz, seed + 3511) * 11), oz = bz * 11 + (int)(rnd(bx, bz, seed + 3512) * 11);
                    if (vnoise(ox / 500.0f, oz / 500.0f, seed + 3513) < 0.68f || rnd(bx, bz, seed + 3514) > 0.35f) continue;
                    int gy = gyAt(ox, oz);
                    if (waterTop(ox, oz, gy) >= gy) continue;
                    if (rnd(bx, bz, seed + 3515) < 0.4f) { int n = 1 + (int)(3 * rnd(bx, bz, seed + 3516)); for (int k = 1; k <= n; k++) put(ox, gy + k, oz, B_PETRIFIED_WOOD, true); }
                    else {
                        bool alx = rnd(bx, bz, seed + 3517) < 0.5f;
                        int n = 3 + (int)(4 * rnd(bx, bz, seed + 3518));
                        for (int k = 0; k < n; k++) { int px = ox + (alx ? k : 0), pz = oz + (alx ? 0 : k); put(px, gyAt(px, pz) + 1, pz, B_PETRIFIED_WOOD, true); }
                    }
                }
        }
        // waterfalls: a curtain of water from the lip down to the pool
        if (anyFall)
            for (int z = 0; z < CS; z++)
                for (int x = 0; x < CS; x++)
                    if (fallTop[z][x] >= 0) {
                        const Chunk::Col& k = c.col[z * CS + x];
                        for (int y = std::max((int)k.water, (int)k.ground) + 1; y <= fallTop[z][x]; y++) put(x0 + x, y, z0 + z, isWaterLike(k.liq) ? k.liq : B_WATER, false);
                    }
        // fulgurites: glassy tubes where lightning struck the dune crests, and whale falls on the deep floor
        for (int z = 0; z < CS; z++)
            for (int x = 0; x < CS; x++) {
                int wx = x0 + x, wz = z0 + z, h = hs[z + P][x + P];
                if (rnd(wx, wz, seed + 3521) > 0.004f) continue;
                uint8_t fk = formKindAt(*this, wx, wz);
                if (fk == FK_DUNE && h > SEA + 8) { int n = 2 + (int)(rnd(wx, wz, seed + 3522) * 4); for (int k = 0; k < n; k++) put(wx, h - k, wz, B_FULGURITE, true); }
            }
        for (int bz = fdiv(z0 - 14, 300); bz <= fdiv(z0 + CS + 14, 300); bz++)
            for (int bx = fdiv(x0 - 14, 300); bx <= fdiv(x0 + CS + 14, 300); bx++) {
                if (rnd(bx, bz, seed + 3523) > 0.15f) continue;
                int ox = bx * 300 + (int)(rnd(bx, bz, seed + 3524) * 280), oz = bz * 300 + (int)(rnd(bx, bz, seed + 3525) * 280);
                if (ox < x0 - 14 || ox >= x0 + CS + 14 || oz < z0 - 14 || oz >= z0 + CS + 14) continue;
                int gy = gyAt(ox, oz);
                if (gy > -120) continue;
                bool alx = rnd(bx, bz, seed + 3526) < 0.5f;
                int n = 9 + (int)(6 * rnd(bx, bz, seed + 3527));
                for (int k = 0; k < n; k++) {
                    int px = ox + (alx ? k : 0), pz = oz + (alx ? 0 : k);
                    put(px, gy + 1, pz, B_BONES, true);
                    if (k % 2 == 0 && k > 1 && k < n - 2)  // (ribs arching up on both sides)
                        for (int sd = -1; sd <= 1; sd += 2) { put(px + (alx ? 0 : sd * 2), gy + 2, pz + (alx ? sd * 2 : 0), B_BONES, true); put(px + (alx ? 0 : sd), gy + 3, pz + (alx ? sd : 0), B_BONES, true); }
                }
            }
    }
    for (int cz = fdiv(z0 - 7, 7); cz <= fdiv(z0 + CS + 7, 7); cz++)
        for (int cx = fdiv(x0 - 7, 7); cx <= fdiv(x0 + CS + 7, 7); cx++) {
            TreeSpot t = treeIn(*this, cx, cz, spawnX, spawnZ);
            if (!t.ok) continue;
            int base = t.base;
            if (t.kind != 3) {   // a sapling or two of its own kind nearby
                static const int D8s[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
                int sp = t.sp >= 0 ? t.sp : speciesOfLeaf(t.leaf);
                for (int q = 0; q < 2 && sp >= 0; q++) {
                    if (rnd(t.x + q, t.z, seed + 140) > 0.45f) continue;
                    const int* d = D8s[(int)(rnd(t.x, t.z + q, seed + 141) * 8) & 7];
                    int dist = 3 + (int)(rnd(t.x - q, t.z, seed + 142) * 3);
                    int sx = t.x + d[0] * dist, sz = t.z + d[1] * dist, lx2 = sx - x0, lz2 = sz - z0;
                    if (lx2 < 0 || lz2 < 0 || lx2 >= CS || lz2 >= CS) continue;
                    Chunk::Col& k = c.col[lz2 * CS + lx2];
                    if (k.water < k.ground && k.ground > SEA + 1 && (k.cover == B_AIR || k.cover == B_TALLGRASS || k.cover == B_SHORT_GRASS) && tallCoverH(k.cover, sx, sz, seed) == 1)
                        k.cover = SAPLING_OF[sp];
                }
            }
            if (t.kind == 3) {  // giant mushroom: a pale stem; a red dome cap, or a broad flat brown one
                int top = base + t.trunk;
                int R = 2 + (int)(rnd(t.x, t.z, seed + 81) * 2.5f);
                bool red = t.leaf == B_MUSH_CAP_RED;
                for (int y = top - (red ? 2 : 0); y <= top + 1; y++) {
                    int r = red ? (y == top + 1 ? R - 1 : R) : (y == top + 1 ? R + 1 : 0);
                    if (!red && y < top + 1) continue;
                    for (int dz = -r; dz <= r; dz++)
                        for (int dx = -r; dx <= r; dx++) {
                            int q = dx * dx + dz * dz;
                            if (q > r * r + r) continue;
                            if (red && y < top + 1 && q < (r - 1) * (r - 1) + 1) continue;  // the dome's skirt is a ring
                            put(t.x + dx, y, t.z + dz, t.leaf, false);
                        }
                }
                for (int y = base; y <= top; y++) put(t.x, y, t.z, B_MUSH_STEM, true);
                continue;
            }
            BlockId log = t.log;
            BlockId leaf = t.leaf;
            int top = base + t.trunk;
            // each tree its own: young and old ones, a little taller or shorter, some leaning, some with side
            // branches, now and then a dead snag; mangroves up on stilt roots, rainforest giants on buttresses
            const float age = rnd(t.x, t.z, seed + 110);
            const bool young = age < 0.14f && t.size == 0 && t.kind != 7, old = age > 0.9f && t.size < 2;
            if (young) top = base + std::max(2, t.trunk * 3 / 5);
            else top += (int)(rnd(t.x, t.z, seed + 111) * 3.0f) - 1 + (old && t.kind != 2 ? 1 : 0);
            static const int D8[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
            if (t.sp == SP_MANGROVE) {
                for (int q = 0; q < 8; q++) {
                    if (q >= 4 && rnd(t.x, t.z, seed + 113 + q) < 0.5f) continue;
                    const int* d = D8[q];
                    for (int y = base - 2; y <= base; y++) put(t.x + 2 * d[0], y, t.z + 2 * d[1], log, true);
                    put(t.x + d[0], base + 1, t.z + d[1], log, true);
                }
                base += 2; top += 2;
            }
            if ((t.sp == SP_RUBBER || t.sp == SP_KAPOK || t.sp == SP_MAHOGANY || (t.kind == 5 && t.size)) && t.size < 2)
                for (int q = 0; q < 4; q++) {
                    if (rnd(t.x, t.z, seed + 121 + q) < 0.3f) continue;
                    int H = 1 + (int)(rnd(t.x, t.z, seed + 125 + q) * 2.5f);
                    for (int y = 0; y < H; y++) put(t.x + D8[q][0], base + y, t.z + D8[q][1], log, true);
                    if (H >= 2) put(t.x + 2 * D8[q][0], base, t.z + 2 * D8[q][1], log, true);
                }
            if (!young && t.size == 0 && t.kind != 4 && t.kind != 5 && t.kind != 7 && t.sp != SP_MANGROVE && rnd(t.x, t.z, seed + 112) < 0.025f) {  // a dead snag
                int H = std::max(3, top - base - 1 - (int)(rnd(t.x, t.z, seed + 114) * 3));
                for (int y = 0; y < H; y++) put(t.x, base + y, t.z, log, true);
                const int* d = D8[(int)(rnd(t.x, t.z, seed + 115) * 4) & 3];
                put(t.x + d[0], base + H - 2, t.z + d[1], log, true);
                continue;
            }
            int leanY = 1 << 30, lx = 0, lz = 0;  // (a leaning trunk: from leanY up it stands off by lx, lz)
            if (t.kind == 4 || t.kind == 7) {  // acacia: a trunk that forks and leans, a flat spread crown; palm: a curving bare trunk, a head of drooping fronds
                static const int DIR[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                const int* d = DIR[(int)(rnd(t.x, t.z, seed + 98) * 4) & 3];
                int bend = t.kind == 7 ? top - 2 - (int)(rnd(t.x, t.z, seed + 99) * 2) : base + t.trunk / 2;
                for (int y = base; y < top; y++) {
                    int o = y >= bend ? 1 + (t.kind == 7 && y >= top - 1 ? 1 : 0) : 0;
                    put(t.x + d[0] * o, y, t.z + d[1] * o, log, true);
                }
                int ox = t.x + d[0] * (t.kind == 7 ? 2 : 1), oz = t.z + d[1] * (t.kind == 7 ? 2 : 1);
                if (t.kind == 4) {
                    for (int y = top; y <= top + 1; y++) {
                        int r = y == top ? 3 : 2;
                        for (int dz = -r; dz <= r; dz++)
                            for (int dx = -r; dx <= r; dx++) {
                                if (dx * dx + dz * dz > r * r + 1) continue;
                                if (rnd(ox + dx * 7, y * 13 + dz, seed + 101) < 0.1f) continue;
                                put(ox + dx, y, oz + dz, leaf, false);
                            }
                    }
                    put(ox, top - 1, oz, log, true);
                } else {
                    put(ox, top, oz, leaf, false); put(ox, top + 1, oz, leaf, false);
                    for (int q = 0; q < 8; q++) {  // fronds in eight directions, drooping at the tips
                        int fx = q < 4 ? DIR[q][0] : (q & 1 ? 1 : -1), fz = q < 4 ? DIR[q][1] : (q & 2 ? 1 : -1);
                        int L = q < 4 ? 3 : 2;
                        for (int i = 1; i <= L; i++) put(ox + fx * i, top + (i < L ? 1 : 0), oz + fz * i, leaf, false);
                    }
                }
                continue;
            }
            if (t.size == 2) {  // a giant: a 2x2 trunk, bare to high up, a broad flat crown in uneven tiers, buttress roots
                for (int y = top - 5; y <= top + 2; y++) {
                    int r = y >= top + 1 ? 3 : y >= top - 1 ? 5 : y >= top - 3 ? 4 : 2;
                    for (int dz = -r; dz <= r + 1; dz++)
                        for (int dx = -r; dx <= r + 1; dx++) {
                            float ex = dx - 0.5f, ez = dz - 0.5f;
                            if (ex * ex + ez * ez > r * r + 0.5f) continue;
                            if (rnd(t.x + dx * 7, y * 13 + dz, seed + 96) < 0.12f) continue;  // (ragged)
                            put(t.x + dx, y, t.z + dz, leaf, false);
                        }
                }
                for (int y = base - 1; y < top; y++)
                    for (int q = 0; q < 4; q++) put(t.x + (q & 1), y, t.z + (q >> 1), log, true);
                static const int BR[4][2] = {{-1, 0}, {2, 1}, {1, -1}, {0, 2}};
                for (int q = 0; q < 4; q++)
                    if (rnd(t.x, t.z, seed + 97 + q) < 0.7f) put(t.x + BR[q][0], base, t.z + BR[q][1], log, true);
                continue;
            }
            if (t.kind == 2) {  // pine: stacked rings narrowing upwards (a big spruce: wider, from higher up)
                for (int y = base + (t.size ? 4 : 2); y <= top + 1; y++) {
                    int r = std::max(0, (top + 1 - y) / (t.size ? 3 : 2) + ((y & 1) ? 0 : -1));
                    r = std::min(r, t.size ? 3 : 2);
                    for (int dz = -r; dz <= r; dz++)
                        for (int dx = -r; dx <= r; dx++)
                            if (std::abs(dx) + std::abs(dz) <= r + 1) put(t.x + dx, y, t.z + dz, leaf, false);
                }
                put(t.x, top + 2, t.z, leaf, false);
            } else {
                // birch: a taller, rounder crown (narrow at the bottom and the top); oak: broad; poplar: a tall column
                bool birch = t.kind == 1, column = t.sp == SP_POPLAR || (t.sp == SP_CYPRESS && rnd(t.x, t.z, seed + 116) < 0.3f);
                if (!column && (t.kind == 0 || t.kind == 1) && !young && rnd(t.x, t.z, seed + 117) < 0.22f) {  // leaning: the crown sits off the root
                    const int* d = D8[(int)(rnd(t.x, t.z, seed + 118) * 8) & 7];
                    leanY = base + (top - base) / 2; lx = d[0]; lz = d[1];
                }
                const int cxx = t.x + lx, czz = t.z + lz;
                int y0 = top - (t.size ? 3 : birch ? 3 : 2) - (column ? (top - base) / 2 : 0);
                for (int y = y0; y <= top + 1 + (column ? 1 : 0); y++) {
                    int r = y >= top ? (t.size ? 2 : 1) : (t.size ? 3 : 2);
                    if (birch && y == top - 3) r = 1;
                    if (column) r = y >= top ? 0 : 1;
                    if (young) r = std::max(1, r - 1);
                    if (old && !column && y < top) r++;
                    for (int dz = -r; dz <= r; dz++)
                        for (int dx = -r; dx <= r; dx++) {
                            if (std::abs(dx) == r && std::abs(dz) == r && (r == 1 || rnd(t.x + dx * 7, y * 13 + dz, seed) < 0.6f)) continue;
                            put(cxx + dx, y, czz + dz, leaf, false);
                        }
                }
                // side branches with their own tufts of leaves (more on old trees)
                int nb = young || column ? 0 : (int)(rnd(t.x, t.z, seed + 119) * (birch ? 2.0f : 3.2f)) + (old ? 2 : 0);
                for (int b = 0; b < nb; b++) {
                    const int* d = D8[(int)(rnd(t.x + b, t.z, seed + 130) * 8) & 7];
                    int by = base + (top - base) / 2 + (int)(rnd(t.x, t.z + b, seed + 131) * std::max(1, (top - base) / 2 - 1));
                    int L = 2 + (int)(rnd(t.x - b, t.z, seed + 132) * 2) + (old ? 1 : 0);
                    int px = by >= leanY ? cxx : t.x, pz = by >= leanY ? czz : t.z, py = by;
                    for (int i = 1; i <= L; i++) { px += d[0]; pz += d[1]; if (i & 1) py++; put(px, py, pz, log, true); }
                    for (int dy = -1; dy <= 1; dy++) for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++)
                        if (dx * dx + dz * dz + dy * dy * 2 <= 4 + (dy == 0)) put(px + dx, py + 1 + dy, pz + dz, leaf, false);
                    // a wild honeybee comb hanging under the branch's end, or a bird's nest on it
                    if (b == 0) {
                        float nr = rnd(t.x, t.z, seed + 141);
                        if (nr < 0.05f && foodWeb((float)t.x, (float)t.z).pollinators > 0.35f) put(px, py - 1, pz, B_HANGING_HIVE, true);
                        else if (nr > 0.9f) put(px, py + 1, pz, B_BIRD_NEST, true);
                    }
                    // beard lichen and Spanish moss: strands hanging under the branch tufts of damp-country conifers and swamp trees
                    if ((t.sp == SP_SPRUCE || t.sp == SP_FIR || t.sp == SP_CYPRESS || t.sp == SP_REDWOOD || t.sp == SP_OAK || t.sp == SP_WILLOW) &&
                        rnd(t.x + b, t.z, seed + 143) < 0.8f && wetAt(*this, (float)t.x, (float)t.z) > (t.sp == SP_OAK ? 0.75f : 0.55f))
                        for (int q = 0; q < 3; q++) {
                            int hx = px + (int)(rnd(t.x + q, t.z + b, seed + 144) * 5) - 2, hz = pz + (int)(rnd(t.x - q, t.z + b, seed + 145) * 5) - 2;
                            int L = 1 + (int)(rnd(hx, hz, seed + 146) * 3);
                            for (int k = 0; k < L; k++) put(hx, py - 1 - k, hz, B_HANGING_MOSS, false);
                        }
                }
            }
            for (int y = base; y < top; y++) put(y >= leanY ? t.x + lx : t.x, y, y >= leanY ? t.z + lz : t.z, log, true);
            // old trees go hollow, and bees move in: a nest in the trunk
            if (old && t.kind != 7 && rnd(t.x, t.z, seed + 140) < 0.3f && foodWeb((float)t.x, (float)t.z).pollinators > 0.3f)
                put(t.x, std::min(top - 1, base + 2 + (int)(rnd(t.x, t.z, seed + 142) * 3)), t.z, B_BEE_NEST, true);
            // now and then a shelf of bracket fungus low on the trunk
            if (t.kind != 2 && rnd(t.x, t.z, seed + 93) < 0.03f + 0.3f * fungiAt(*this, (float)t.x, (float)t.z, (float)t.base)) {
                static const int SD[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                const int* sd = SD[(int)(rnd(t.x, t.z, seed + 94) * 4) & 3];
                put(t.x + sd[0], base + 1 + (int)(rnd(t.x, t.z, seed + 95) * 2), t.z + sd[1], rnd(t.x, t.z, seed + 96) < 0.35f ? B_OYSTER_MUSHROOM : B_SHELF_FUNGUS, false);
            }
            if (t.kind == 6) {  // willow: curtains of leaves trailing from the crown's rim
                int r = t.size ? 3 : 2;
                for (int dz = -r - 1; dz <= r + 1; dz++)
                    for (int dx = -r - 1; dx <= r + 1; dx++) {
                        int q = dx * dx + dz * dz;
                        if (q < r * r || q > (r + 1) * (r + 1) + 1 || rnd(t.x + dx * 5, t.z + dz * 3, seed + 102) < 0.35f) continue;
                        int L = 2 + (int)(rnd(t.x + dx, t.z + dz, seed + 103) * 4);
                        for (int i = 0; i < L; i++) put(t.x + dx, top - 1 - i, t.z + dz, leaf, false);
                    }
            }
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
    // Trees clinging to cliffs: rooted in a crack in the face, the trunk leaning out over the drop and turning up,
    // a small crown (pines in the cold and up high, gnarled oaks elsewhere). And drowned trees: dead trunks standing
    // in the shallows of lakes and marshes, where the water rose over a wood.
    for (int cz = fdiv(z0 - 6, 9); cz <= fdiv(z0 + CS + 6, 9); cz++)
        for (int cx = fdiv(x0 - 6, 9); cx <= fdiv(x0 + CS + 6, 9); cx++) {
            uint32_t hh = ghash(cx, cz, seed + 1501);
            int tx = cx * 9 + (int)(hh % 9), tz = cz * 9 + (int)((hh >> 8) % 9);
            float roll = ((hh >> 16) & 1023) / 1024.0f;
            if (roll > 0.3f) continue;
            int h = surface(tx, tz);
            if (h <= SEA + 1 || h > 400) continue;
            static const int D4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            int best = -1, drop = 0;
            for (int i = 0; i < 4; i++) {
                int hn = surface(tx + D4[i][0], tz + D4[i][1]);
                if (h - hn > drop) { drop = h - hn; best = i; }
            }
            int wt = waterTop(tx, tz, h);
            if (std::fabs(tx - spawnX) < 8 && std::fabs(tz - spawnZ) < 8) continue;  // (the start spot stays clear)
            if (best >= 0 && drop >= 5 && wt < h) {  // a cliff face here
                float veg = vegAt(*this, (float)tx, (float)tz, (float)h), T, M;
                climateAt(*this, (float)tx, (float)tz, (float)h, T, M);
                int dx = D4[best][0], dz = D4[best][1];
                if (T > 0.3f && veg > 0.2f && roll > 0.24f) {  // wild bees' comb built into the cliff face, under an overhang
                    int y = h - 2 - (int)(rnd(cx, cz, seed + 1519) * std::min(drop - 2, 6));
                    put(tx, y, tz, B_CLIFF_HONEYCOMB, true);
                    if (rnd(cx, cz, seed + 1520) < 0.5f) put(tx, y - 1, tz, B_CLIFF_HONEYCOMB, true);
                    continue;
                }
                if (roll > 0.12f && roll < 0.14f) { put(tx, h + 1, tz, B_BIRD_NEST, false); continue; }  // a nest on the cliff's lip
                if (roll > 0.3f * smoothstepf(0.15f, 0.5f, veg) * smoothstepf(0.08f, 0.2f, T)) continue;
                int ry = h - 1 - (int)(rnd(cx, cz, seed + 1503) * std::min(drop - 3, 12));  // root a way down the face
                if (surface(tx + dx, tz + dz) >= ry) continue;
                bool pine = T < 0.35f || h > 260;
                BlockId log = pine ? B_PINE_LOG : B_LOG, lf = pine ? B_NEEDLES : B_LEAVES;
                int out = 1 + (int)(rnd(cx, cz, seed + 1505) * 2.5f), up = 2 + (int)(rnd(cx, cz, seed + 1507) * 3);
                int px = tx, py = ry, pz = tz;
                for (int i = 0; i < out; i++) { px += dx; pz += dz; if (i > 0) py++; put(px, py, pz, log, true); }  // (leaning out)
                for (int i = 0; i < up; i++) { py++; put(px, py, pz, log, true); }
                float cr = pine ? 1.6f : 2.1f;
                for (int ly = -1; ly <= 2; ly++)
                    for (int lz = -2; lz <= 2; lz++)
                        for (int lx = -2; lx <= 2; lx++) {
                            float rr = pine ? cr * (1 - ly * 0.3f) : cr * (ly == 2 ? 0.6f : 1);
                            if (lx * lx + lz * lz > rr * rr || (lx == 0 && lz == 0 && ly <= 0)) continue;
                            if (rnd3(px + lx, py + ly, pz + lz, seed + 1509) < 0.12f) continue;
                            put(px + lx, py + ly, pz + lz, lf, false);
                        }
                put(px, py + 1, pz, lf, false);
                continue;
            }
            // drowned trees: shallow fresh water, 1-4 deep, in wooded or wet country
            if (wt > h && wt > SEA && wt - h <= 4 && roll < 0.22f) {
                float veg = vegAt(*this, (float)tx, (float)tz, (float)wt);
                if (veg < 0.25f) continue;
                Gen::River rv = river((float)tx, (float)tz);
                if (rv.d < rv.hw - 1) continue;  // (not in a river's current)
                int top = wt + 2 + (int)(rnd(cx, cz, seed + 1511) * 6);
                for (int y = h + 1; y <= top; y++) put(tx, y, tz, B_LOG, true);
                // a few broken branch stubs, bare
                for (int i = 0; i < 2; i++) {
                    if (rnd(cx, cz, seed + 1513 + i) < 0.5f) continue;
                    int sy = wt + 1 + (int)(rnd(cx, cz, seed + 1515 + i) * (top - wt));
                    const int* d = D4[(int)(rnd(cx, cz, seed + 1517 + i) * 4) & 3];
                    put(tx + d[0], std::min(sy, top), tz + d[1], B_LOG, false);
                }
                if (rnd(cx, cz, seed + 1519) < 0.3f) put(tx + 1, wt + 1, tz, B_SHELF_FUNGUS, false);
            }
        }
    // Clutter, so the ground looks lived in rather than smoothed: boulders (more on rocky, eroded and cold ground,
    // in loose clusters), bushes and shrubs (most at the edges between grass and wood), fallen logs in the woods.
    for (int cz = fdiv(z0 - 4, 5); cz <= fdiv(z0 + CS + 4, 5); cz++)
        for (int cx = fdiv(x0 - 4, 5); cx <= fdiv(x0 + CS + 4, 5); cx++) {
            uint32_t hh = ghash(cx, cz, seed + 1621);
            float roll = ((hh >> 16) & 4095) / 4096.0f;
            if (roll > 0.2f) continue;  // (most cells hold nothing: cheap)
            int tx = cx * 5 + (int)(hh % 5), tz = cz * 5 + (int)((hh >> 8) % 5);
            if (std::fabs(tx - spawnX) < 6 && std::fabs(tz - spawnZ) < 6) continue;  // (the start spot stays clear)
            int lx = tx - x0, lz = tz - z0;
            int h = (lx >= -P && lz >= -P && lx < CS + P && lz < CS + P) ? hs[lz + P][lx + P] : surface(tx, tz);
            if (h <= SEA + 1 || waterTop(tx, tz, h) >= h) continue;
            Gen::River rv = river((float)tx, (float)tz);
            if (rv.d < rv.hw + 2) continue;
            { bool brink = false; for (int i = 0; i < nci; i++) brink |= caveInD(*this, ci[i], tx + 0.5f, tz + 0.5f) < 3.0f; if (brink) continue; }
            float veg = vegAt(*this, (float)tx, (float)tz, (float)h);
            float cl = vnoise(tx / 90.0f, tz / 90.0f, seed + 1623);  // (clusters: some stretches strewn, others clear)
            float rocky = 0.008f + 0.03f * smoothstepf(0.45f, 0.9f, cl) * (0.5f + erosionAt(*this, (float)tx, (float)tz)) + 0.03f * bareAt(*this, (float)tx, (float)tz, (float)h);
            float bush = 0.11f * smoothstepf(0.22f, 0.4f, veg) * smoothstepf(0.92f, 0.65f, veg) * (0.3f + 1.4f * vnoise(tx / 40.0f, tz / 40.0f, seed + 1647));
            float logp = 0.012f * smoothstepf(0.6f, 0.8f, veg);
            if (roll < rocky * 0.3f) {  // a pile of loose rocks, one block each
                BlockId rock = rockAt(tx, h - 3, tz);
                int n = 3 + (int)(rnd(cx, cz, seed + 1652) * 4);
                for (int i = 0; i < n; i++) {
                    int px = tx + (int)(rnd(cx + i, cz, seed + 1653) * 5) - 2, pz = tz + (int)(rnd(cx, cz + i, seed + 1654) * 5) - 2;
                    int qx = px - x0, qz = pz - z0;
                    int gy = (qx >= -P && qz >= -P && qx < CS + P && qz < CS + P) ? hs[qz + P][qx + P] : surface(px, pz);
                    if (std::abs(gy - h) > 2 || waterTop(px, pz, gy) >= gy) continue;
                    put(px, gy + 1, pz, i % 3 == 2 ? B_COBBLE : rock, false);
                    if (i == 0 && rnd(cx, cz, seed + 1655) < 0.4f) put(px, gy + 2, pz, rock, false);
                }
            } else if (roll < rocky) {
                BlockId rock = rockAt(tx, h - 3, tz);
                if (rock == B_STONE && rnd(cx, cz, seed + 1625) < 0.4f) rock = B_COBBLE;
                float rx = 0.7f + 1.5f * std::pow(rnd(cx, cz, seed + 1627), 2.0f), ry = rx * (0.6f + 0.4f * rnd(cx, cz, seed + 1629)), rz = rx * (0.7f + 0.5f * rnd(cx, cz, seed + 1631));
                int R = (int)std::ceil(std::max(rx, rz));
                for (int dz = -R; dz <= R; dz++)
                    for (int dx = -R; dx <= R; dx++)
                        for (int dy = 0; dy <= (int)std::ceil(ry * 1.5f); dy++) {
                            float q = dx * dx / (rx * rx) + dz * dz / (rz * rz) + (dy - 0.2f) * (dy - 0.2f) / (ry * ry);
                            if (q < 1 - 0.3f * rnd3(tx + dx, h + dy, tz + dz, seed + 1633)) put(tx + dx, h + dy, tz + dz, rock, true);
                        }
            } else if (roll < rocky + bush) {
                BlockId lf;
                treeChance((float)tx, (float)tz, (float)h, lf);
                if (lf == B_MUSH_CAP_RED || lf == B_MUSH_CAP_BROWN) lf = B_LEAVES;
                float r = 0.8f + 0.9f * rnd(cx, cz, seed + 1635);
                int H = r > 1.3f ? 2 : 1;
                for (int dy = 1; dy <= H; dy++)
                    for (int dz = -1; dz <= 1; dz++)
                        for (int dx = -1; dx <= 1; dx++) {
                            float rr = dy == H && H == 2 ? r * 0.6f : r;
                            if (dx * dx + dz * dz > rr * rr + 0.3f || rnd3(tx + dx, h + dy, tz + dz, seed + 1637) < 0.2f) continue;
                            put(tx + dx, h + dy, tz + dz, lf, false);
                        }
            } else if (roll < rocky + bush + logp) {
                // a fallen log along the ground, a bracket fungus on it now and then
                bool alongX = rnd(cx, cz, seed + 1639) < 0.5f;
                int len = 3 + (int)(rnd(cx, cz, seed + 1641) * 4);
                // (of the trees that grow here; mossy in the damp, now and then hollow at one end, mushrooms on top)
                BlockId lf2;
                treeChance((float)tx, (float)tz, (float)h, lf2);
                int sp = treeSpeciesFor(biome((float)tx, (float)tz, (float)h), rnd(cx, cz, seed + 1643));
                if (sp < 0) sp = speciesOfLeaf(lf2);
                BlockId log = sp >= 0 && TREE_SPECIES[sp].kind != 7 ? TREE_SPECIES[sp].log : B_LOG;
                len += rnd(cx, cz, seed + 1644) < 0.2f ? 3 : 0;
                const bool damp = veg > 0.72f || wetAt(*this, (float)tx, (float)tz) > 0.6f;
                int placed = 0;
                for (int i = 0; i < len; i++) {
                    int px = tx + (alongX ? i : 0), pz = tz + (alongX ? 0 : i);
                    int qx = px - x0, qz = pz - z0;
                    int gy = (qx >= -P && qz >= -P && qx < CS + P && qz < CS + P) ? hs[qz + P][qx + P] : surface(px, pz);
                    if (std::abs(gy - h) > 1) break;  // (it lies on the ground, not out over a drop)
                    BlockId b = log;
                    if (damp && rnd(px, pz, seed + 1646) < 0.5f) b = B_MOSSY_LOG;
                    if (i == 0 && rnd(cx, cz, seed + 1648) < 0.3f) b = B_HOLLOW_LOG;
                    put(px, gy + 1, pz, b, false);
                    placed++;
                    if (i % 2 == 1 && rnd(px, pz, seed + 1649) < (damp ? 0.4f : 0.15f)) {
                        float m = rnd(px, pz, seed + 1650);
                        put(px, gy + 2, pz, m < 0.35f ? B_OYSTER_MUSHROOM : m < 0.6f ? B_MUSHROOMS : m < 0.8f ? B_SHELF_FUNGUS : B_INKCAP, false);
                    }
                }
                (void)placed;
            }
        }
    // Small things over the land: driftwood and shells along the beaches, stumps in the woods, granite tors on the
    // hilltops of granite country, and puddles in flat wet ground.
    auto gyAt2 = [&](int px, int pz) { int qx = px - x0, qz = pz - z0; return (qx >= -P && qz >= -P && qx < CS + P && qz < CS + P) ? hs[qz + P][qx + P] : surface(px, pz); };
    for (int cz = fdiv(z0 - 5, 6); cz <= fdiv(z0 + CS + 5, 6); cz++)
        for (int cx = fdiv(x0 - 5, 6); cx <= fdiv(x0 + CS + 5, 6); cx++) {
            uint32_t hh = ghash(cx, cz, seed + 3701);
            float roll = ((hh >> 16) & 4095) / 4096.0f;
            if (roll > 0.3f) continue;
            int tx = cx * 6 + (int)(hh % 6), tz = cz * 6 + (int)((hh >> 8) % 6);
            if (std::fabs(tx - spawnX) < 6 && std::fabs(tz - spawnZ) < 6) continue;
            int h = gyAt2(tx, tz);
            if (waterTop(tx, tz, h) >= h) continue;
            Gen::River rv = river((float)tx, (float)tz);
            if (rv.d < rv.hw + 2) continue;
            if (h >= SEA && h <= SEA + 2) {  // the beach: driftwood logs and shells cast up along the tide line
                if (roll < 0.1f) {
                    bool alongX = (hh >> 3) & 1;
                    int len = 2 + (int)(rnd(cx, cz, seed + 3702) * 3);
                    for (int i = 0; i < len; i++) {
                        int px = tx + (alongX ? i : 0), pz = tz + (alongX ? 0 : i);
                        if (gyAt2(px, pz) != h) break;
                        put(px, h + 1, pz, B_DRIFTWOOD, false);
                    }
                } else if (roll < 0.25f) {
                    for (int k = 0; k < 4; k++) {
                        int px = tx + (int)(rnd(cx + k, cz, seed + 3703) * 5) - 2, pz = tz + (int)(rnd(cx, cz + k, seed + 3704) * 5) - 2;
                        int gy = gyAt2(px, pz);
                        if (gy >= SEA && gy <= SEA + 2 && waterTop(px, pz, gy) < gy) put(px, gy + 1, pz, B_SHELLS, false);
                    }
                }
                continue;
            }
            if (h <= SEA + 2) continue;
            float veg = vegAt(*this, (float)tx, (float)tz, (float)h);
            {   // the biomes' own small structures
                const int sbi = biome((float)tx, (float)tz, (float)h);
                auto blob = [&](int bx, int by, int bz, float r, BlockId b) {  // a rough rounded boulder
                    int R = (int)std::ceil(r);
                    for (int dz = -R; dz <= R; dz++)
                        for (int dx = -R; dx <= R; dx++)
                            for (int dy = 0; dy <= R; dy++)
                                if ((dx * dx + dz * dz + dy * dy * 1.6f) / (r * r) < 1 - 0.25f * rnd3(bx + dx, by + dy, bz + dz, seed + 3721)) put(bx + dx, by + 1 + dy, bz + dz, b, true);
                };
                auto spike = [&](float hgt, float r0, BlockId b) {  // a tapering spire
                    int H = (int)hgt;
                    for (int y = 0; y < H; y++) {
                        float rr = r0 * (1 - (float)y / H) + 0.45f;
                        int R = (int)std::ceil(rr);
                        for (int dz = -R; dz <= R; dz++)
                            for (int dx = -R; dx <= R; dx++)
                                if (dx * dx + dz * dz <= rr * rr) put(tx + dx, h + 1 + y, tz + dz, b, true);
                    }
                };
                auto sapNear = [&](BlockId sap) {  // a young one of the same kind a few steps off
                    if (rnd(cx, cz, seed + 3760) > 0.45f) return;
                    int sx = tx + 3 + (int)(rnd(cx, cz, seed + 3761) * 3), sz = tz - 2 + (int)(rnd(cx, cz, seed + 3762) * 5);
                    int gy = gyAt2(sx, sz);
                    if (waterTop(sx, sz, gy) < gy && std::abs(gy - h) <= 2) put(sx, gy + 1, sz, sap, false);
                };
                bool did = true;
                if (sbi == BI_TERMITE_PLAINS && roll < 0.07f) {  // termite mounds: clay chimneys on a low base
                    int H = 2 + (int)(rnd(cx, cz, seed + 3722) * 4);
                    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) if (gyAt2(tx + dx, tz + dz) == h) put(tx + dx, h + 1, tz + dz, B_CLAY_SOIL, false);
                    for (int y = 1; y <= H; y++) put(tx, h + y, tz, B_CLAY_SOIL, true);
                } else if (sbi == BI_BAOBAB_SAVANNA && roll < 0.018f) {  // baobabs: a fat bottle trunk and a small flat crown
                    int H = 6 + (int)(rnd(cx, cz, seed + 3741) * 4);
                    bool ok = true;
                    for (int dz = 0; dz <= 1 && ok; dz++) for (int dx = 0; dx <= 1; dx++) if (std::abs(gyAt2(tx + dx, tz + dz) - h) > 1) { ok = false; break; }
                    if (ok) {
                        for (int y = 0; y <= H; y++) {
                            int R = y < H - 2 ? 1 : 0;  // 4 wide (2x2 plus a ring at the belly), thinning at the top
                            for (int dz = -R; dz <= 1 + R; dz++)
                                for (int dx = -R; dx <= 1 + R; dx++) {
                                    bool core = dx >= 0 && dx <= 1 && dz >= 0 && dz <= 1;
                                    bool belly = y >= 1 && y <= H - 3 && (dx == -1 || dx == 2) != (dz == -1 || dz == 2);
                                    if (core || belly) put(tx + dx, h + 1 + y - (core ? 1 : 0), tz + dz, B_BAOBAB_LOG, true);
                                }
                        }
                        for (int b = 0; b < 5; b++) {  // stubby branches with flat leaf pads
                            float an = b * 1.2566f + rnd(cx + b, cz, seed + 3742);
                            int bx = tx + (int)std::lround(std::cos(an) * 3), bz = tz + (int)std::lround(std::sin(an) * 3), by = h + H + 1 + (b & 1);
                            for (int i = 1; i <= 2; i++) put(tx + (int)std::lround(std::cos(an) * i), by - 1 + (i == 2), tz + (int)std::lround(std::sin(an) * i), B_BAOBAB_LOG, true);
                            for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) if (dx * dx + dz * dz <= 5) put(bx + dx, by + 1, bz + dz, B_ACACIA_LEAVES, false);
                        }
                        sapNear(B_BAOBAB_SAPLING);
                    }
                } else if (sbi == BI_JOSHUA_SCRUB && roll < 0.03f) {  // Joshua trees: a shaggy trunk forking into a few arms, spiky tufts at the ends
                    int H = 2 + (int)(rnd(cx, cz, seed + 3751) * 3);
                    for (int y = 1; y <= H; y++) put(tx, h + y, tz, B_JOSHUA_LOG, true);
                    int arms = 2 + (int)(rnd(cx, cz, seed + 3752) * 3);
                    for (int a = 0; a < arms; a++) {
                        float an = a * 6.2832f / arms + rnd(cx + a, cz, seed + 3753);
                        int ax = tx, ay = h + H, az = tz, L = 2 + (int)(rnd(cx, cz + a, seed + 3754) * 3);
                        for (int i = 1; i <= L; i++) { ax = tx + (int)std::lround(std::cos(an) * i); az = tz + (int)std::lround(std::sin(an) * i); ay++; put(ax, ay, az, B_JOSHUA_LOG, true); }
                        for (int dy = 0; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++)
                            if (std::abs(dx) + std::abs(dz) + dy <= 2) put(ax + dx, ay + 1 + dy, az + dz, B_JOSHUA_LEAVES, false);
                    }
                    sapNear(B_JOSHUA_SAPLING);
                } else if ((sbi == BI_FOG_DESERT || sbi == BI_LAUREL_FOREST) && roll < (sbi == BI_FOG_DESERT ? 0.025f : 0.008f)) {  // dragon trees: a stout trunk, an umbrella of forked branches under a dense flat crown
                    int H = 3 + (int)(rnd(cx, cz, seed + 3755) * 3);
                    for (int y = 1; y <= H; y++) put(tx, h + y, tz, B_DRAGON_LOG, true);
                    for (int a = 0; a < 6; a++) {
                        float an = a * 1.0472f + rnd(cx, cz, seed + 3756);
                        for (int i = 1; i <= 2; i++) put(tx + (int)std::lround(std::cos(an) * i), h + H + i, tz + (int)std::lround(std::sin(an) * i), B_DRAGON_LOG, true);
                    }
                    for (int dz = -4; dz <= 4; dz++) for (int dx = -4; dx <= 4; dx++) {
                        int q = dx * dx + dz * dz;
                        if (q > 17) continue;
                        put(tx + dx, h + H + 3, tz + dz, B_DRAGON_LEAVES, false);
                        if (q <= 9) put(tx + dx, h + H + 4, tz + dz, B_DRAGON_LEAVES, false);
                    }
                    sapNear(B_DRAGON_SAPLING);
                } else if (sbi == BI_HEDGEROW && roll < 0.3f && (((cx & 7) == 0) || ((cz & 7) == 0))) {  // hedges along a field grid
                    bool alongX = (cz & 7) == 0;
                    for (int i = 0; i < 6; i++) {
                        int px = alongX ? cx * 6 + i : cx * 6, pz = alongX ? cz * 6 : cz * 6 + i;
                        int gy = gyAt2(px, pz);
                        if (waterTop(px, pz, gy) >= gy) continue;
                        put(px, gy + 1, pz, B_LEAVES, false);
                        if (rnd(px, pz, seed + 3743) < 0.6f) put(px, gy + 2, pz, B_LEAVES, false);
                    }
                } else if ((sbi == BI_ERRATIC_PLAIN || sbi == BI_DRUMLIN_FIELD || sbi == BI_GLACIER_FOREFIELD) && roll < 0.035f) {  // erratics
                    static const BlockId ROCK[4] = {B_GRANITE, B_GNEISS, B_BASALT, B_SCHIST};
                    blob(tx, h - 1, tz, 1.3f + 1.4f * rnd(cx, cz, seed + 3723), ROCK[hh % 4]);
                } else if (sbi == BI_ROCK_SPIKES && roll < 0.12f) {  // stone spikes
                    spike(5 + 12 * rnd(cx, cz, seed + 3724), 0.6f + 1.4f * rnd(cx, cz, seed + 3725), rockAt(tx, h - 2, tz));
                } else if (sbi == BI_ICE_SPIKES && roll < 0.1f) {  // ice spikes
                    spike(4 + 14 * rnd(cx, cz, seed + 3726), 0.5f + 1.3f * rnd(cx, cz, seed + 3727), B_PACKED_ICE);
                } else if (sbi == BI_PETRIFIED_FOREST && roll < 0.07f) {  // stone logs, fallen and standing
                    if (roll < 0.02f) { for (int y = 1; y <= 1 + (int)(hh >> 30); y++) put(tx, h + y, tz, B_PETRIFIED_WOOD, true); }
                    else {
                        bool alongX = (hh >> 3) & 1;
                        int len = 3 + (int)(rnd(cx, cz, seed + 3728) * 4);
                        for (int i = 0; i < len; i++) {
                            int px = tx + (alongX ? i : 0), pz = tz + (alongX ? 0 : i);
                            if (std::abs(gyAt2(px, pz) - h) > 1) break;
                            put(px, gyAt2(px, pz) + 1, pz, B_PETRIFIED_WOOD, true);
                        }
                    }
                } else if ((sbi == BI_CINDER_FIELD || sbi == BI_LAVA_FIELD || sbi == BI_ASH_PLAINS || sbi == BI_OBSIDIAN_FIELDS) && roll < 0.03f) {  // volcanic bombs
                    blob(tx, h - 1, tz, 1.0f + 1.2f * rnd(cx, cz, seed + 3729), sbi == BI_OBSIDIAN_FIELDS ? B_OBSIDIAN : B_SCORIA);
                } else if (sbi == BI_BURNED_TAIGA && roll < 0.12f) {  // burnt snags
                    int H = 2 + (int)(rnd(cx, cz, seed + 3730) * 5);
                    for (int y = 1; y <= H; y++) put(tx, h + y, tz, B_LOG, true);
                } else if (sbi == BI_GIANT_TREE_GROVE && roll < 0.04f) {  // a fallen giant
                    bool alongX = (hh >> 3) & 1;
                    int len = 7 + (int)(rnd(cx, cz, seed + 3731) * 6);
                    for (int i = 0; i < len; i++) {
                        int px = tx + (alongX ? i : 0), pz = tz + (alongX ? 0 : i);
                        int gy = gyAt2(px, pz);
                        if (std::abs(gy - h) > 2) break;
                        put(px, h + 1, pz, B_LOG, true);
                        put(px + (alongX ? 0 : 1), h + 1, pz + (alongX ? 1 : 0), B_LOG, true);
                        if (i % 4 == 2 && rnd(cx + i, cz, seed + 3732) < 0.5f) put(px, h + 2, pz, B_SHELF_FUNGUS, false);
                    }
                } else if ((sbi == BI_HAMADA || sbi == BI_SCREE_ALPINE || sbi == BI_SHATTERED_SUMMIT) && roll < 0.04f) {  // loose boulders
                    blob(tx, h - 1, tz, 0.9f + 0.9f * rnd(cx, cz, seed + 3733), rockAt(tx, h - 2, tz));
                } else did = false;
                if (did) continue;
            }
            {   // homes of the wild: bee nests in the ground, rabbit warrens, badger setts, fox dens, ant hills
                const Gen::FoodWeb fw = foodWeb((float)tx, (float)tz);
                const int fb = biomeBase(biome((float)tx, (float)tz, (float)h));
                const bool open = fb == BI_MEADOW || fb == BI_HEATH || fb == BI_SAVANNA || fb == BI_FOOTHILLS || fb == BI_HIGHLAND;
                const bool wood = fb == BI_FOREST || fb == BI_TAIGA || fb == BI_WARM_FOREST;
                const float q = rnd(cx, cz, seed + 3770);
                auto hole = [&](int px, int pz, bool wide) {  // a burrow mouth: dug down a block, dark at the bottom, spoil beside it
                    int gy = gyAt2(px, pz);
                    if (std::abs(gy - h) > 2 || waterTop(px, pz, gy) >= gy) return;
                    put(px, gy, pz, B_AIR, true); put(px, gy - 1, pz, B_BURROW, true);
                    if (wide) { put(px + 1, gy, pz, B_AIR, true); put(px + 1, gy - 1, pz, B_BURROW, true); }
                    if (rnd(px, pz, seed + 3771) < 0.6f) put(px - 1, gy + 1, pz, B_LOAM, false);
                };
                if (open && fw.pollinators > 0.45f && q < 0.012f) { put(tx, h, tz, B_BUMBLEBEE_NEST, true); continue; }
                if ((open || fb == BI_TUNDRA) && fw.grazers > 0.35f && q < 0.03f) {  // a rabbit warren: holes in a loose group
                    int n = 3 + (int)(rnd(cx, cz, seed + 3772) * 4);
                    for (int i = 0; i < n; i++) hole(tx + (int)(rnd(cx + i, cz, seed + 3773) * 9) - 4, tz + (int)(rnd(cx, cz + i, seed + 3774) * 9) - 4, false);
                    continue;
                }
                if (wood && veg < 0.85f && fw.predators > 0.2f && q < 0.04f) {  // a badger sett (wide holes) or a fox den (one hole, old bones)
                    if (rnd(cx, cz, seed + 3775) < 0.5f) { hole(tx, tz, true); hole(tx + 3, tz + 2, true); }
                    else { hole(tx, tz, false); if (rnd(cx, cz, seed + 3776) < 0.6f) put(tx + 1, h + 1, tz + 1, B_BONES, false); }
                    continue;
                }
                if ((fb == BI_TAIGA || fb == BI_FOREST) && q < 0.055f) {  // an ant hill: a heap of needles and earth
                    float r = 1.0f + rnd(cx, cz, seed + 3777) * 1.3f;
                    for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) for (int dy = 1; dy <= 2; dy++)
                        if ((dx * dx + dz * dz) / (r * r) + (dy - 0.5f) * (dy - 0.5f) / 1.4f < 1 && gyAt2(tx + dx, tz + dz) == h) put(tx + dx, h + dy, tz + dz, B_ANT_MOUND, false);
                    continue;
                }
            }
            if (veg > 0.6f && roll < 0.05f) {  // a stump, mossy now and then
                put(tx, h + 1, tz, B_LOG, false);
                if (rnd(cx, cz, seed + 3705) < 0.3f) put(tx, h + 2, tz, B_SHELF_FUNGUS, false);
                continue;
            }
            if (roll < 0.03f && h > SEA + 40 && rockColumn(*this, tx, tz).province == 0) {  // a granite tor on a hilltop
                int lo = std::min(std::min(gyAt2(tx + 7, tz), gyAt2(tx - 7, tz)), std::min(gyAt2(tx, tz + 7), gyAt2(tx, tz - 7)));
                int hi = std::max(std::max(gyAt2(tx + 7, tz), gyAt2(tx - 7, tz)), std::max(gyAt2(tx, tz + 7), gyAt2(tx, tz - 7)));
                if (hi > h || h - lo < 3) continue;  // (only on a crest)
                int n = 2 + (int)(rnd(cx, cz, seed + 3706) * 3), y = h;
                float r = 1.6f + 1.2f * rnd(cx, cz, seed + 3707);
                for (int k = 0; k < n; k++) {  // rounded blocks stacked, each smaller, slightly off-centre
                    int ox = tx + (int)((rnd(cx, cz + k, seed + 3708) - 0.5f) * 2), oz = tz + (int)((rnd(cx + k, cz, seed + 3709) - 0.5f) * 2);
                    float ry = 0.8f + 0.5f * r;
                    int R = (int)std::ceil(r);
                    for (int dz = -R; dz <= R; dz++)
                        for (int dx = -R; dx <= R; dx++)
                            for (int dy = 0; dy < (int)std::ceil(ry * 2); dy++) {
                                float q = (dx * dx + dz * dz) / (r * r) + (dy + 0.5f - ry) * (dy + 0.5f - ry) / (ry * ry);
                                if (q < 1 - 0.2f * rnd3(ox + dx, y + dy, oz + dz, seed + 3710)) put(ox + dx, y + 1 + dy, oz + dz, B_GRANITE, true);
                            }
                    y += (int)std::ceil(ry * 2) - 1;
                    r *= 0.75f;
                    if (r < 0.8f) break;
                }
                continue;
            }
            if (roll < 0.05f && veg > 0.25f && veg < 0.8f && vnoise(tx / 300.0f, tz / 300.0f, seed + 3711) > 0.5f) {  // puddles on flat wet ground
                for (int dz = -2; dz <= 2; dz++)
                    for (int dx = -2; dx <= 2; dx++) {
                        if (dx * dx + dz * dz > 4 + (int)(rnd3(tx + dx, h, tz + dz, seed + 3712) * 2)) continue;
                        bool flat = gyAt2(tx + dx, tz + dz) == h;
                        for (int k = 0; k < 4 && flat; k++) { static const int O[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}}; flat = gyAt2(tx + dx + O[k][0], tz + dz + O[k][1]) >= h; }
                        if (flat) { put(tx + dx, h, tz + dz, B_WATER, true); put(tx + dx, h + 1, tz + dz, B_AIR, true); }
                    }
            }
        }
    // Across small creeks: beaver dams of sticks and mud (with a lodge in the pool above) in the woods, and stepping
    // stones where the water runs shallow. One chance per 20-block cell.
    for (int cz = fdiv(z0 - 10, 20); cz <= fdiv(z0 + CS + 10, 20); cz++)
        for (int cx = fdiv(x0 - 10, 20); cx <= fdiv(x0 + CS + 10, 20); cx++) {
            uint32_t hh = ghash(cx, cz, seed + 3801);
            float roll = ((hh >> 16) & 1023) / 1024.0f;
            if (roll > 0.35f) continue;
            int tx = cx * 20 + (int)(hh % 20), tz = cz * 20 + (int)((hh >> 8) % 20);
            Gen::River rv = river((float)tx, (float)tz);
            if (rv.d > rv.hw || rv.hw > 4.5f || rv.hw < 1.0f || rv.fallH > 0 || rv.damH > 0 || rv.level < SEA + 3) continue;
            const int fb = biomeBase(biome((float)tx, (float)tz, rv.level));
            const bool wood = fb == BI_FOREST || fb == BI_TAIGA || fb == BI_MARSH || fb == BI_WARM_FOREST || fb == BI_MIXED_FOREST || fb == BI_BOREAL_FLOODPLAIN || fb == BI_BOREAL_LAKES || fb == BI_RIPARIAN_WOODLAND || fb == BI_TEMPERATE_SWAMP || fb == BI_SNOWY_TAIGA || fb == BI_ASPEN_PARKLAND;
            const float fx = -rv.nz, fz = rv.nx;  // (along the stream)
            const int W = (int)std::ceil(rv.hw) + 1;
            if (wood && roll < 0.12f) {
                for (int k = -W; k <= W; k++)
                    for (int t = 0; t < 2; t++) {
                        int px = (int)std::floor(rv.cx + rv.nx * k + fx * t * 0.7f), pz = (int)std::floor(rv.cz + rv.nz * k + fz * t * 0.7f);
                        int g = surface(px, pz), wt = std::max(waterTop(px, pz, g), g);
                        if (wt - g > 4) continue;
                        for (int y = g + 1; y <= wt + 1; y++) put(px, y, pz, B_BEAVER_DAM, true);
                    }
                // the lodge: a mound of sticks against the bank a little upstream, its top out of the water
                float lx = rv.cx + rv.nx * (rv.hw - 0.5f) - fx * 5, lz = rv.cz + rv.nz * (rv.hw - 0.5f) - fz * 5;
                int g0 = surface((int)lx, (int)lz), w0 = std::max(waterTop((int)lx, (int)lz, g0), g0);
                for (int dz = -2; dz <= 2; dz++)
                    for (int dx = -2; dx <= 2; dx++) {
                        int px = (int)lx + dx, pz = (int)lz + dz, r2 = dx * dx + dz * dz;
                        if (r2 > 5) continue;
                        int g = surface(px, pz), topY = w0 + (r2 <= 1 ? 2 : r2 <= 2 ? 1 : 0);
                        for (int y = g + 1; y <= topY; y++) put(px, y, pz, B_BEAVER_DAM, true);
                    }
                continue;
            }
            if (roll < 0.3f) {  // stepping stones, every other block across
                BlockId rock = rockAt(tx, (int)rv.level - 3, tz);
                if (rock == B_STONE || rnd(cx, cz, seed + 3802) < 0.5f) rock = B_COBBLE;
                for (int k = -W + 1; k <= W - 1; k += 2) {
                    int px = (int)std::floor(rv.cx + rv.nx * k), pz = (int)std::floor(rv.cz + rv.nz * k);
                    int g = surface(px, pz), wt = waterTop(px, pz, g);
                    if (wt <= g || wt - g > 2) continue;
                    for (int y = g + 1; y <= wt + 1; y++) put(px, y, pz, y == wt + 1 && rnd(px, pz, seed + 3803) < 0.4f ? B_COBBLE : rock, true);
                }
            }
        }
    // Biome details (biome_detail.h): the small and middling things each biome is known by, from a table.
    {
        static std::vector<std::vector<const DetailRow*>> byBiome;
        static std::once_flag once;
        std::call_once(once, [] {
            byBiome.resize(BI_COUNT);
            for (const DetailRow& r : DETAIL_ROWS) if (r.bi >= 0 && r.bi < BI_COUNT) byBiome[r.bi].push_back(&r);
        });
        auto groundAt = [&](int px, int pz) { return gyAt2(px, pz); };
        for (int cz = fdiv(z0 - 16, 8); cz <= fdiv(z0 + CS + 16, 8); cz++)
            for (int cx = fdiv(x0 - 16, 8); cx <= fdiv(x0 + CS + 16, 8); cx++) {
                int ccx = cx * 8 + 4, ccz = cz * 8 + 4;
                int h0 = groundAt(ccx, ccz);
                const int bi = biome((float)ccx, (float)ccz, (float)h0);
                if (bi < 0 || bi >= BI_COUNT || byBiome[bi].empty()) continue;
                if (std::abs(ccx - spawnX) < 12 && std::abs(ccz - spawnZ) < 12) continue;  // (the start spot stays clear)
                int ri = 0;
                for (const DetailRow* rp : byBiome[bi]) {
                    const DetailRow& r = *rp;
                    const uint32_t S = seed + 5101 + ri * 37 + bi * 7; ri++;
                    uint32_t hh = ghash(cx, cz, S);
                    if (((hh >> 16) & 4095) / 4096.0f >= r.p) continue;
                    const int tx = cx * 8 + (int)(hh % 8), tz = cz * 8 + (int)((hh >> 8) % 8);
                    int h = groundAt(tx, tz);
                    int wt = waterTop(tx, tz, h);
                    const bool wet = wt >= h;
                    if (r.where == DW_DRY && wet) continue;
                    if (r.where == DW_WET && !wet) continue;
                    if (r.where == DW_SURFACE) { if (!wet) continue; h = wt; }
                    auto R01 = [&](int k) { return rnd(tx + k * 13, tz - k * 7, S + 11 + k); };
                    BlockId b = r.b ? r.b : rockAt(tx, h - 3, tz);
                    // the ground under a point near the feature: on water for surface things
                    auto gnd = [&](int px, int pz) { int g = groundAt(px, pz); if (r.where == DW_SURFACE) { int w = waterTop(px, pz, g); return w > g ? w : g; } return g; };
                    auto okDry = [&](int px, int pz, int g) { return r.where != DW_DRY || waterTop(px, pz, g) < g; };
                    switch (r.kind) {
                    case DK_BOULDER: case DK_TOR: {
                        int n = r.kind == DK_TOR ? std::max(2, r.a / 2 + (int)(R01(1) * 2)) : 1;
                        int y = h;
                        for (int k = 0; k < n; k++) {
                            float rad = r.kind == DK_TOR ? 1.6f - k * 0.15f + R01(k + 2) * 0.5f : r.a + R01(1) * (std::max(r.a, r.c) - r.a + 0.99f) - 0.3f;
                            int ri2 = (int)std::ceil(rad);
                            float ry = rad * (r.kind == DK_TOR ? 0.7f : 0.8f);
                            float cy = y + ry * (k == 0 ? 0.5f : 0.9f);
                            for (int dy = -ri2; dy <= ri2; dy++) for (int dz = -ri2; dz <= ri2; dz++) for (int dx = -ri2; dx <= ri2; dx++) {
                                float q = (dx * dx + dz * dz) / (rad * rad) + (dy + 0.5f) * (dy + 0.5f) / (ry * ry + 0.01f);
                                int yy = (int)std::floor(cy) + dy;
                                if (q < 1 - 0.25f * rnd3(tx + dx, yy, tz + dz, S + 3) && yy > groundAt(tx + dx, tz + dz)) put(tx + dx, yy, tz + dz, b, true);
                            }
                            y = (int)std::floor(cy + ry);
                        }
                        break;
                    }
                    case DK_STONE: { int n = std::max(1, (int)r.a); for (int k = 1; k <= n; k++) put(tx, h + k, tz, b, false); break; }
                    case DK_CAIRN: {
                        int n = std::max(2, (int)r.a);
                        for (int k = 1; k <= n; k++) put(tx, h + k, tz, b, true);
                        for (int q = 0; q < 4; q++) { static const int O[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}}; if (R01(q + 3) < 0.6f && groundAt(tx + O[q][0], tz + O[q][1]) == h) put(tx + O[q][0], h + 1, tz + O[q][1], b, false); }
                        break;
                    }
                    case DK_PILE: for (int k = 0; k < r.a; k++) {
                        int px = tx + (int)(R01(k + 1) * 5) - 2, pz = tz + (int)(R01(k + 20) * 5) - 2, g = gnd(px, pz);
                        if (std::abs(g - h) <= 2 && okDry(px, pz, g)) put(px, g + 1, pz, b, false);
                    } break;
                    case DK_SPIRE: {
                        int H = r.a + (int)(std::pow(R01(1), 1.6f) * (r.c - r.a + 1));
                        int w = H >= 14 ? 2 : H >= 8 ? 1 : 0;  // half-width at the foot
                        for (int y = 0; y < H; y++) {
                            float rr = w * (1 - (float)y / H) + 0.45f;
                            int ri2 = (int)rr;
                            for (int dz = -ri2; dz <= ri2; dz++) for (int dx = -ri2; dx <= ri2; dx++)
                                if (dx * dx + dz * dz <= rr * rr) put(tx + dx, h + 1 + y, tz + dz, b, true);
                        }
                        if (r.b2) for (int dz = -w - 1; dz <= w + 1; dz++) for (int dx = -w - 1; dx <= w + 1; dx++) put(tx + dx, gnd(tx + dx, tz + dz) + 1, tz + dz, r.b2, false);
                        break;
                    }
                    case DK_MOUND: {
                        float rad = r.a * (0.7f + 0.5f * R01(1)), H = r.c * (0.7f + 0.5f * R01(2));
                        int ri2 = (int)std::ceil(rad);
                        for (int dz = -ri2; dz <= ri2; dz++) for (int dx = -ri2; dx <= ri2; dx++) {
                            float q = (dx * dx + dz * dz) / (rad * rad);
                            if (q >= 1) continue;
                            int px = tx + dx, pz = tz + dz, g = gnd(px, pz);
                            if (!okDry(px, pz, g) && r.where == DW_DRY) continue;
                            int top = h + (int)std::round(H * std::sqrt(1 - q) * (0.9f + 0.2f * rnd(px, pz, S + 5)));
                            for (int y = g + 1; y <= top; y++) put(px, y, pz, y == top && r.b2 ? r.b2 : b, true);
                        }
                        break;
                    }
                    case DK_PATCH: {
                        float rad = r.a * (0.6f + 0.6f * R01(1));
                        int ri2 = (int)std::ceil(rad);
                        for (int dz = -ri2; dz <= ri2; dz++) for (int dx = -ri2; dx <= ri2; dx++) {
                            int px = tx + dx, pz = tz + dz;
                            if (dx * dx + dz * dz > rad * rad * (0.7f + 0.5f * rnd(px, pz, S + 6))) continue;
                            int g = gnd(px, pz);
                            if (std::abs(g - h) > 3 || !okDry(px, pz, g)) continue;
                            put(px, g, pz, b, true);
                        }
                        break;
                    }
                    case DK_SCATTER: {
                        int sp = r.c ? r.c : 3;
                        for (int k = 0; k < r.a; k++) {
                            int px = tx + (int)(R01(k + 1) * (2 * sp + 1)) - sp, pz = tz + (int)(R01(k + 40) * (2 * sp + 1)) - sp;
                            int g = groundAt(px, pz), w = waterTop(px, pz, g);
                            if (r.where == DW_DRY && w >= g) continue;
                            if (r.where == DW_WET && w < g + 1) continue;
                            if (std::abs(g - h) > 3) continue;
                            put(px, g + 1, pz, b, false);
                            if (b == B_DOUBLE_GRASS) put(px, g + 2, pz, B_DOUBLE_GRASS_TOP, false);
                        }
                        break;
                    }
                    case DK_RING: {
                        float rad = r.a + R01(1) * 1.5f;
                        int n = (int)(rad * 6.3f);
                        for (int k = 0; k < n; k++) {
                            float an = k * 6.2832f / n;
                            int px = tx + (int)std::lround(std::cos(an) * rad), pz = tz + (int)std::lround(std::sin(an) * rad);
                            int g = gnd(px, pz);
                            if (std::abs(g - h) <= 2 && okDry(px, pz, g)) put(px, g + 1, pz, b, false);
                        }
                        break;
                    }
                    case DK_POOL: {
                        // only on near-flat ground: the water stands at the lowest rim point
                        float rad = r.a * (0.6f + 0.5f * R01(1));
                        int ri2 = (int)std::ceil(rad) + 1, lo = h;
                        bool flat = true;
                        for (int dz = -ri2; dz <= ri2 && flat; dz++) for (int dx = -ri2; dx <= ri2; dx++) {
                            if (dx * dx + dz * dz > (rad + 1) * (rad + 1)) continue;
                            int g = groundAt(tx + dx, tz + dz);
                            if (std::abs(g - h) > 2 || waterTop(tx + dx, tz + dz, g) >= g) { flat = false; break; }
                            lo = std::min(lo, g);
                        }
                        if (!flat) break;
                        BlockId floatB = 0;
                        if (b == B_WATER) switch (r.bi) {
                            case BI_BAYOU: case BI_TROPICAL_SWAMP: case BI_OASIS: case BI_FLOODED_FOREST: case BI_WARM_FLOODPLAIN: case BI_JUNGLE_RIVER: case BI_TERRACED_HILLS: case BI_MANGROVE: floatB = R01(11) < 0.6f ? B_LOTUS : B_LILY_PAD; break;
                            case BI_MARSH: case BI_TEMPERATE_SWAMP: case BI_CYPRESS_SWAMP: case BI_REED_BED: case BI_FEN: case BI_COOL_FEN: case BI_WET_MEADOW: case BI_RIVER_FLOODPLAIN: floatB = R01(11) < 0.6f ? B_DUCKWEED : B_LILY_PAD; break;
                            default: break;
                        }
                        for (int dz = -ri2; dz <= ri2; dz++) for (int dx = -ri2; dx <= ri2; dx++) {
                            int px = tx + dx, pz = tz + dz;
                            float d2 = (dx * dx + dz * dz) / (rad * rad) + (rnd(px, pz, S + 7) - 0.5f) * 0.3f;
                            int g = groundAt(px, pz);
                            if (d2 < 1) {
                                int dep = std::max(1, (int)std::round(r.c * (1 - d2)));
                                for (int y = lo - dep + 1; y <= lo; y++) put(px, y, pz, b, true);
                                for (int y = lo + 1; y <= g + 1; y++) put(px, y, pz, B_AIR, true);
                                if (floatB && d2 < 0.85f && vnoise(px / 4.0f, pz / 4.0f, S + 9) > 0.4f && rnd(px, pz, S + 10) < 0.7f) put(px, lo + 1, pz, floatB, true);  // (lotus or duckweed on wetland pools)
                            } else if (d2 < 1.5f && r.b2 && rnd(px, pz, S + 8) < 0.5f) put(px, g + 1, pz, r.b2, false);
                        }
                        break;
                    }
                    case DK_LOG: {
                        bool ax = R01(1) < 0.5f;
                        int len = r.a + (int)(R01(2) * 3);
                        BlockId lb = r.b ? r.b : B_LOG;
                        for (int k = 0; k < len; k++) {
                            int px = tx + (ax ? k : 0), pz = tz + (ax ? 0 : k), g = groundAt(px, pz);
                            if (std::abs(g - h) > 1 || waterTop(px, pz, g) >= g) break;
                            put(px, g + 1, pz, lb, false);
                        }
                        break;
                    }
                    case DK_SNAG: { int H = std::max(1, r.a - 1 + (int)(R01(1) * 3)); int base = r.where == DW_WET ? groundAt(tx, tz) : h; for (int y = 1; y <= H + (wet ? wt - base : 0); y++) put(tx, base + y, tz, r.b ? r.b : B_LOG, true); break; }
                    case DK_SLOT: {
                        float an = R01(1) * 3.1416f, ca = std::cos(an), sa = std::sin(an);
                        int len = r.c / 2 + (int)(R01(2) * r.c);
                        for (int k = -len / 2; k <= len / 2; k++) {
                            float t = 1 - std::fabs((float)k / (len / 2 + 1));
                            int dep = std::max(2, (int)(r.a * t * (0.6f + 0.4f * rnd(tx + k, tz, S + 9))));
                            int wd = t > 0.5f && R01(3) < 0.5f ? 2 : 1;
                            for (int q = 0; q < wd; q++) {
                                int px = tx + (int)std::lround(ca * k - sa * q), pz = tz + (int)std::lround(sa * k + ca * q);
                                int g = groundAt(px, pz);
                                if (waterTop(px, pz, g) >= g - dep) continue;
                                for (int y = g - dep + 1; y <= g + 1; y++) put(px, y, pz, B_AIR, true);
                                if (r.b) put(px, g - dep, pz, r.b, true);
                            }
                        }
                        break;
                    }
                    case DK_HOLES: {
                        int n = std::max(1, (int)r.a);
                        for (int k = 0; k < n; k++) {
                            int px = n == 1 ? tx : tx + (int)(R01(k + 1) * 7) - 3, pz = n == 1 ? tz : tz + (int)(R01(k + 30) * 7) - 3;
                            int g = gnd(px, pz);
                            if (r.where != DW_SURFACE && waterTop(px, pz, g) >= g) continue;
                            int dep = std::max(1, (int)r.c);
                            for (int y = g - dep + 1; y <= g; y++) put(px, y, pz, r.b2 == B_WATER && y < g ? B_WATER : (r.b2 == B_WATER && r.where == DW_SURFACE ? B_WATER : B_AIR), true);
                            if (r.b) put(px, g - dep, pz, r.b, true);
                        }
                        break;
                    }
                    case DK_BUMPS: {
                        int sp = r.c ? r.c : 3;
                        for (int k = 0; k < r.a; k++) {
                            int px = tx + (int)(R01(k + 1) * (2 * sp + 1)) - sp, pz = tz + (int)(R01(k + 40) * (2 * sp + 1)) - sp;
                            int g = gnd(px, pz);
                            if (std::abs(g - h) > 2 || !okDry(px, pz, g)) continue;
                            put(px, g + 1, pz, b, true);
                        }
                        break;
                    }
                    case DK_RIDGE: {
                        float an = R01(1) * 3.1416f, ca = std::cos(an), sa = std::sin(an);
                        int len = r.a / 2 + (int)(R01(2) * r.a);
                        for (int k = 0; k < len; k++) {
                            int px = tx + (int)std::lround(ca * k + (rnd(tx + k, tz, S + 10) - 0.5f)), pz = tz + (int)std::lround(sa * k);
                            int g = gnd(px, pz);
                            if (std::abs(g - h) > 3 || !okDry(px, pz, g)) continue;
                            int H = 1 + (int)(rnd(px, pz, S + 12) * r.c * std::sin(3.1416f * (k + 0.5f) / len));
                            for (int y = 1; y <= std::max(1, H); y++) put(px, g + y, pz, b, true);
                        }
                        break;
                    }
                    case DK_TABLE: {
                        int H = std::max(1, (int)r.a);
                        for (int y = 1; y <= H; y++) put(tx, h + y, tz, r.b2, true);
                        for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) if (std::abs(dx) + std::abs(dz) < 2 || R01(dx * 3 + dz + 5) < 0.5f) put(tx + dx, h + H + 1, tz + dz, b, true);
                        put(tx, h + H + 2, tz, b, true);
                        break;
                    }
                    case DK_COLUMNS: {
                        int rr = std::max(1, (int)r.c);
                        for (int dz = -rr; dz <= rr; dz++) for (int dx = -rr; dx <= rr; dx++) {
                            if (dx * dx + dz * dz > rr * rr) continue;
                            int px = tx + dx, pz = tz + dz, g = groundAt(px, pz);
                            if (waterTop(px, pz, g) >= g && r.where == DW_DRY) continue;
                            int H = 1 + (int)(rnd(px, pz, S + 13) * r.a * (1 - 0.5f * std::sqrt((float)(dx * dx + dz * dz)) / rr));
                            for (int y = 1; y <= H; y++) put(px, g + y, pz, b, true);
                        }
                        break;
                    }
                    case DK_BURROW: {
                        int n = std::max(1, (int)r.a);
                        for (int k = 0; k < n; k++) {
                            int px = tx + (k ? (int)(R01(k + 1) * 7) - 3 : 0), pz = tz + (k ? (int)(R01(k + 30) * 7) - 3 : 0), g = groundAt(px, pz);
                            if (std::abs(g - h) > 2 || waterTop(px, pz, g) >= g) continue;
                            put(px, g, pz, B_AIR, true); put(px, g - 1, pz, B_BURROW, true);
                            if (r.b) put(px + 1, g + 1, pz, r.b, false);
                        }
                        break;
                    }
                    case DK_CRATER: {
                        float rad = r.a * (0.7f + 0.6f * R01(1));
                        int ri2 = (int)std::ceil(rad * 1.4f);
                        for (int dz = -ri2; dz <= ri2; dz++) for (int dx = -ri2; dx <= ri2; dx++) {
                            int px = tx + dx, pz = tz + dz, g = groundAt(px, pz);
                            float d = std::sqrt((float)(dx * dx + dz * dz)) / rad;
                            if (waterTop(px, pz, g) >= g) continue;
                            if (d < 1) { int dep = (int)std::round(r.c * (1 - d * d)); for (int y = g - dep + 1; y <= g; y++) put(px, y, pz, B_AIR, true); if (dep > 0) put(px, g - dep, pz, b, true); }
                            else if (d < 1.4f) { int H = (int)std::round(std::max(0.0f, 1.5f * (1 - std::fabs(d - 1.15f) * 4))); for (int y = 1; y <= H; y++) put(px, g + y, pz, b, true); }
                        }
                        break;
                    }
                    case DK_HANG: {
                        // look for an overhang a little out from here: solid ground higher than air beside it (cliff faces)
                        for (int q = 0; q < 4; q++) {
                            static const int O[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                            int hn = groundAt(tx + O[q][0], tz + O[q][1]);
                            if (hn - h < 4) continue;
                            // the face of the higher column, hanging into this column's air just below its rim
                            int L = 1 + (int)(R01(q + 1) * 3);
                            for (int k = 0; k < L; k++) put(tx, hn - 1 - k, tz, b, false);
                            break;
                        }
                        break;
                    }
                    }
                }
            }
    }
    // Rare natural sights (rareIn / buildRare) whose reach overlaps this chunk.
    for (int kind = SITE_DINO; kind < SITE_COUNT; kind++) {
        const RareDef& d = RARE_DEF[kind - SITE_DINO];
        constexpr int REACH = 48;
        for (int j = (int)std::floor((z0 - REACH) / d.cell); j <= (int)std::floor((z0 + CS + REACH) / d.cell); j++)
            for (int i = (int)std::floor((x0 - REACH) / d.cell); i <= (int)std::floor((x0 + CS + REACH) / d.cell); i++)
                for (int k = 0; k < d.K; k++) {
                    // (where the spot falls, before anything slower)
                    uint32_t hh = ghash(i * 8 + k, j, seed + 7100 + kind * 31);
                    int sx = (int)std::floor((i + 0.08f + 0.84f * ((hh & 0xFFFF) / 65536.0f)) * d.cell), sz = (int)std::floor((j + 0.08f + 0.84f * (((hh >> 16) & 0xFFFF) / 65536.0f)) * d.cell);
                    if (sx < x0 - REACH || sx >= x0 + CS + REACH || sz < z0 - REACH || sz >= z0 + CS + REACH) continue;
                    RareSite s = rareIn(*this, kind, i, j, k);
                    if (s.ok) buildRare(*this, s, put, gyAt2);
                }
    }
}

// Caves: worm tunnels where two smooth 3D noise fields both cross their middle value, and occasional rooms
// where a third is high, sampled every 4 blocks and interpolated. Only in the top CAVE_DEPTH blocks under the
// ground, and kept well under rivers and the sea.
struct CaveField {
    static constexpr int NX = CS / 4 + 1, NY = SH / 4 + 1;
    float a[NX][NY][NX], b[NX][NY][NX], room[NX][NY][NX];
    void build(const Gen& g, int x0, int y0, int z0) {
        for (int i = 0; i < NX; i++)
            for (int j = 0; j < NY; j++)
                for (int k = 0; k < NX; k++) {
                    float x = (float)(x0 + i * 4), y = (float)(y0 + j * 4), z = (float)(z0 + k * 4);
                    a[i][j][k] = vnoise3(x / 34.0f, y / 20.0f, z / 34.0f, g.seed + 501);
                    b[i][j][k] = vnoise3(x / 34.0f + 17.3f, y / 20.0f, z / 34.0f - 4.1f, g.seed + 503);
                    room[i][j][k] = vnoise3(x / 52.0f, y / 26.0f, z / 52.0f, g.seed + 507);
                }
    }
    static float at(const float f[NX][NY][NX], int lx, int ly, int lz) {
        int i = lx >> 2, j = ly >> 2, k = lz >> 2;
        float fx = (lx & 3) / 4.0f, fy = (ly & 3) / 4.0f, fz = (lz & 3) / 4.0f;
        int i1 = std::min(i + 1, NX - 1), j1 = std::min(j + 1, NY - 1), k1 = std::min(k + 1, NX - 1);
        float c00 = lerpf(f[i][j][k], f[i1][j][k], fx), c10 = lerpf(f[i][j1][k], f[i1][j1][k], fx);
        float c01 = lerpf(f[i][j][k1], f[i1][j][k1], fx), c11 = lerpf(f[i][j1][k1], f[i1][j1][k1], fx);
        return lerpf(lerpf(c00, c10, fy), lerpf(c01, c11, fy), fz);
    }
    bool open(int lx, int ly, int lz, float depthFade) const {
        float u = at(a, lx, ly, lz) - 0.5f, v = at(b, lx, ly, lz) - 0.5f;
        float w = 0.033f * depthFade;
        if (u * u + v * v < w * w) return true;
        return at(room, lx, ly, lz) > 0.85f - 0.04f * depthFade;
    }
};

// Deep caverns: below the ordinary caves, wider tunnels and big chambers, rarer, down to near the bedrock.
// Deep caverns get rarer but larger the deeper they are: three sizes of the same tunnel-and-chamber field, the
// small one near the top, a twice-as-big one through the middle depths, and a huge sparse one toward the floor,
// cross-fading by depth under the ground.
struct DeepField {
    static constexpr int NX = CS / 4 + 1, NY = SH / 4 + 1;
    static constexpr float SC[3] = {1.0f, 2.0f, 3.6f};       // (size of each tier)
    static constexpr float WID[3] = {0.05f, 0.035f, 0.026f};  // (tunnel width, relative: wider in blocks, fewer)
    static constexpr float ROOM[3] = {0.76f, 0.8f, 0.83f};  // (chamber threshold: rarer)
    float a[3][NX][NY][NX], b[3][NX][NY][NX], room[3][NX][NY][NX];
    bool use[3];
    bool any;  // could anything be open in this section (with margin)?
    static void weights(float d, float w[3]) {
        w[0] = smoothstepf(1500, 700, d);
        w[1] = smoothstepf(500, 1000, d) * smoothstepf(2500, 1900, d);
        w[2] = smoothstepf(1600, 2300, d);
    }
    void build(const Gen& g, int x0, int y0, int z0, float dLo, float dHi) {
        any = false;
        for (int t = 0; t < 3; t++) {
            float wl[3], wh[3];
            weights(dLo, wl); weights(dHi, wh);
            float wm[3]; weights(0.5f * (dLo + dHi), wm);
            float wmax = std::max(wl[t], std::max(wh[t], wm[t]));  // (the most this tier can open here)
            use[t] = wmax > 0;
            if (!use[t]) continue;
            float s = SC[t];
            for (int i = 0; i < NX; i++)
                for (int j = 0; j < NY; j++)
                    for (int k = 0; k < NX; k++) {
                        float x = (float)(x0 + i * 4), y = (float)(y0 + j * 4), z = (float)(z0 + k * 4);
                        float &A = a[t][i][j][k], &B = b[t][i][j][k], &R = room[t][i][j][k];
                        A = vnoise3(x / (70.0f * s), y / (34.0f * s), z / (70.0f * s), g.seed + 521 + t * 11);
                        B = vnoise3(x / (70.0f * s) - 9.7f, y / (34.0f * s), z / (70.0f * s) + 3.3f, g.seed + 523 + t * 11);
                        R = vnoise3(x / (110.0f * s), y / (46.0f * s), z / (110.0f * s), g.seed + 527 + t * 11);
                        if (R > ROOM[t] + 0.07f - 0.07f * wmax) any = true;  // (trilinear: inside a cell the field stays within its corners)
                    }
            // tunnels: per grid cell, the nearest the (u, v) box comes to the centre line
            for (int i = 0; i + 1 < NX && !any; i++)
                for (int j = 0; j + 1 < NY && !any; j++)
                    for (int k = 0; k + 1 < NX && !any; k++) {
                        float ul = 1, uh = -1, vl = 1, vh = -1;
                        for (int c = 0; c < 8; c++) {
                            float u = a[t][i + (c & 1)][j + ((c >> 1) & 1)][k + (c >> 2)] - 0.5f, v = b[t][i + (c & 1)][j + ((c >> 1) & 1)][k + (c >> 2)] - 0.5f;
                            ul = std::min(ul, u); uh = std::max(uh, u); vl = std::min(vl, v); vh = std::max(vh, v);
                        }
                        float du = ul > 0 ? ul : uh < 0 ? -uh : 0, dv = vl > 0 ? vl : vh < 0 ? -vh : 0;
                        if (du * du + dv * dv < WID[t] * WID[t] * wmax * wmax) any = true;
                    }
        }
    }
    bool open(int lx, int ly, int lz, float fade, float depth) const {
        float w[3];
        weights(depth, w);
        for (int t = 0; t < 3; t++) {
            if (!use[t] || w[t] <= 0) continue;
            float f = fade * w[t];
            float u = CaveField::at(a[t], lx, ly, lz) - 0.5f, v = CaveField::at(b[t], lx, ly, lz) - 0.5f;
            float ww = WID[t] * f;
            if (u * u + v * v < ww * ww) return true;
            if (CaveField::at(room[t], lx, ly, lz) > ROOM[t] + 0.07f - 0.07f * f) return true;
        }
        return false;
    }
};

// Lava everywhere underground: the share of the rock that is molten grows by 5% for every 500 blocks down (30%
// near the floor), give or take 3% from place to place (on about a chunk's scale). It comes in every form: lakes
// and big bodies, thin sheets (sills, lying flat-ish) and dikes (steep, tilted), vertical shafts, and small
// floating blobs; which shapes dominate drifts across the land. The field is one value per block (higher: more
// molten); the cut is set from a table of its own spread, so the share comes out as asked.
static float lavaVal(const Gen& g, float x, float y, float z) {
    float mx = vnoise(x / 900.0f, z / 900.0f, g.seed + 931), my = vnoise(x / 900.0f + 5.3f, z / 900.0f, g.seed + 932);
    float lake = vnoise3(x / 38.0f, y / 20.0f, z / 38.0f, g.seed + 933);
    float sill = 1 - 2 * std::fabs(vnoise3((x + 0.3f * y) / 140.0f, y / 34.0f, (z - 0.2f * y) / 140.0f, g.seed + 934) - 0.5f);
    float dike = 1 - 2 * std::fabs(vnoise3((0.8f * x + 0.6f * z) / 24.0f + y / 90.0f, y / 160.0f, (-0.6f * x + 0.8f * z) / 120.0f, g.seed + 935) - 0.5f);
    // shafts: slanting (by a regional lean), wandering and kinked as they go down
    float sx = (vnoise(x / 700.0f, z / 700.0f, g.seed + 940) - 0.5f) * 1.6f, sz = (vnoise(x / 700.0f + 3.3f, z / 700.0f, g.seed + 941) - 0.5f) * 1.6f;
    float wx = x + sx * y + (vnoise(y / 70.0f, x / 300.0f, g.seed + 942) - 0.5f) * 60 + (vnoise(y / 17.0f, z / 90.0f, g.seed + 944) - 0.5f) * 10;
    float wz = z + sz * y + (vnoise(y / 70.0f, z / 300.0f, g.seed + 943) - 0.5f) * 60 + (vnoise(y / 17.0f, x / 90.0f, g.seed + 945) - 0.5f) * 10;
    float shaft = vnoise(wx / 26.0f, wz / 26.0f, g.seed + 936) * (0.75f + 0.25f * vnoise3(x / 80.0f, y / 200.0f, z / 80.0f, g.seed + 937));
    float blob = vnoise3(x / 15.0f, y / 13.0f, z / 15.0f, g.seed + 938);
    // big lakes and bulbs: magma chambers a hundred blocks and more across
    float big = vnoise3(x / 210.0f, y / 95.0f, z / 210.0f, g.seed + 946) * 0.7f + vnoise3(x / 40.0f, y / 30.0f, z / 40.0f, g.seed + 947) * 0.3f;
    return std::max(std::max(std::max(lake * (0.95f + 0.1f * mx), big * (1.16f + 0.08f * my)), sill * (0.74f + 0.12f * my)),
                    std::max(std::max(dike * (0.72f + 0.12f * (1 - my)), shaft * (0.84f + 0.1f * (1 - mx))), blob * 0.88f));
}
struct LavaField {  // (on the 4-block grid, like the caves)
    static constexpr int NX = CS / 4 + 1, NY = SH / 4 + 1;
    float f[NX][NY][NX];
    void build(const Gen& g, int x0, int y0, int z0) {
        for (int i = 0; i < NX; i++)
            for (int j = 0; j < NY; j++)
                for (int k = 0; k < NX; k++) f[i][j][k] = lavaVal(g, (float)(x0 + i * 4), (float)(y0 + j * 4), (float)(z0 + k * 4));
    }
    float maxv() const { float m = 0; for (auto& a : f) for (auto& b : a) for (float c : b) m = std::max(m, c); return m; }
};
struct LavaTable {
    float q[201];  // q[i]: the value with i/200 of the field below it (sampled as the blocks get it, interpolated)
    LavaTable(uint32_t seed) {
        Gen g; g.seed = seed;
        std::vector<float> v;
        uint32_t r = 12345;
        auto nx = [&]() { r = r * 1664525u + 1013904223u; return (int)(r >> 8) % 200000 - 100000; };
        LavaField lf;
        for (int n = 0; n < 160; n++) {
            int x0 = nx() / CS * CS, z0 = nx() / CS * CS, y0 = -(int)((uint32_t)nx() % 3000u) / SH * SH;
            lf.build(g, x0, y0, z0);
            for (int ly = 0; ly < SH; ly += 3)
                for (int z = 0; z < CS; z += 3)
                    for (int x = 0; x < CS; x += 3) v.push_back(CaveField::at(lf.f, x, ly, z));
        }
        std::sort(v.begin(), v.end());
        for (int i = 0; i <= 200; i++) q[i] = v[std::min((size_t)(i * (v.size() - 1) / 200), v.size() - 1)];
    }
    float cut(float share) const {  // the value above which this share of the field lies
        float t = clampf(1 - share, 0, 1) * 200;
        int i = std::min(199, (int)t);
        return lerpf(q[i], q[i + 1], t - i);
    }
};
static const LavaTable& lavaTable(const Gen& g) {
    static thread_local uint32_t s = 0; static thread_local std::unique_ptr<LavaTable> t;
    if (!t || s != g.seed) { t.reset(new LavaTable(g.seed)); s = g.seed; }
    return *t;
}
static constexpr float LAVA_CAL = 1.0f;  // (calibration: the field's cut against what comes out, per Y)
static float lavaShare(const Gen& g, int x, int z, int depth, int y) {  // (by blocks below Y 0, as the lava kinds)
    if (depth < 24 || y >= 0) return 0;
    float s = 0.05f * -y / 500.0f + 0.03f * (2 * vnoise(x / 40.0f, z / 40.0f, g.seed + 939) - 1);
    return clampf(s * LAVA_CAL, 0, 0.6f);
}

// Underground water: caves flood up to water tables in bands 96 blocks apart (each about 9 deep, tilting
// gently across the land), where the band is active, so cave floors hold lakes and some passages are drowned.
static bool inWaterTable(const Gen& g, int x, int y, int z, float off) {
    float t = y + off + 96.0f * 1000;
    float p = std::fmod(t, 96.0f);
    if (p >= 9) return false;
    int layer = (int)std::floor(t / 96.0f);
    return vnoise(x / 300.0f, z / 300.0f, g.seed + 703 + layer * 7) > 0.38f;
}

// ---------------- cave types ----------------
// Every cave, old and new, sits in a themed region about 96x64x96 blocks (edges warped and dithered). The theme
// is drawn by weight from what is around the region's middle: the climate and life above (shallow caves only),
// depth, the rock, volcanism and salt. Plain caves stay the most common; infested ones are rare near the top and
// grow more common with depth.
static const char* const CAVE_THEME_NAMES[Gen::CT_N] = {
    "plain", "moss grotto", "root cave", "vine cave", "glow-plant cave", "lichen cave", "giant mushroom forest", "mycelium cave",
    "glowing fungus cave", "spore cave", "rot cave", "glacier cave", "frost cave", "frozen lake cave", "sulfur cave", "dripstone cave",
    "salt cave", "fossil cave", "shard cave", "rich cave", "barren cave", "nest", "lair", "blight",
    "aquifer cave", "flooded karst", "coal gallery", "clay pit", "bone cave", "tar seep cave", "root labyrinth", "bat roost",
    "fungal forest", "glowcap hollow", "marble hall", "schist slot", "underground lake", "underground river", "vein gallery", "salt hall",
    "gas pocket", "warm spring cave", "crystal depths", "geode field", "selenite cavern", "gneiss canyon", "steam vent cave", "magma-lit chamber",
    "obsidian hall", "deep fungal forest", "pegmatite pocket", "ore cavern", "lava sea shore", "basalt column hall", "serpentine gallery", "chromite seam",
    "sulfur vent", "abyss chasm", "infested depths", "diamond pipe", "hot-rock tunnel", "buried petrified forest", "magma ocean", "bedrock shelf",
    "mantle window", "deep crystal cathedral", "pressure cave", "ancient void", "iron-nickel depths", "ember field", "glow-worm grotto", "frozen waterfall cave",
    "hollow-tree cave", "fallen-star cave", "ribcage cave", "upside-down cave", "mirror cave", "clockwork cave", "rainbow pool cave", "silent cave",
    "floating-boulder cave", "singing crystal cave", "bubble cave", "glass cave", "mud cave", "ochre cave", "wind cave", "pearl cave", "rimstone cave", "helictite cave", "gypsum flower cave", "mineral rainbow cave", "echo cave",
    "cathedral cave", "maze cave", "spiral shaft", "pit cave", "fissure cave", "sea cave", "talus cave", "tube network", "natural bridge cave",
    "collapse chamber", "skylight cave", "stepped pool cave", "guano cave", "hot-spring cave",
    "geode", "lava tube", "water tube", "oil tube",
    "gas tube"
};
const char* Gen::caveThemeName(int t) { return t >= 0 && t < CT_N ? CAVE_THEME_NAMES[t] : "?"; }
// The deep underground types (CT_AQUIFER .. CT_EMBER_FIELD, in order): their layer, the blocks of their floor, walls
// and ceiling (with the share of shell blocks taken), what lies on the floor and hangs from the roof, what their
// water becomes (0 stays water, B_AIR drained), gas (1 under the roof, 2 filling it), lava pools on the floor, giant
// mushrooms, how well each cave mob group fits, and the spawn-rate multiplier. ORE_B: an ore for the depth.
static constexpr BlockId ORE_B = 0xFFFF;
struct UGDef { const char* name; int layer; BlockId fl; float pf; BlockId wl; float pw; BlockId ce; float pc; BlockId fput; float pfp;
               BlockId cput; float pcp; int hang; BlockId liq; int gasMode; BlockId gas; float lava; bool giant; float fit[7]; float spawn; };
static const UGDef UG[] = {
    {"aquifer cave", 1, B_SAND, 0.6f, B_CLAY, 0.2f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.3f, 1.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.1f}, 1.0f},
    {"flooded karst", 1, B_GRAVEL, 0.3f, B_CALCITE, 0.25f, B_DRIPSTONE, 0.2f, 0, 0, B_STALACTITE, 0.1f, 0, 0, 0, 0, 0.0f, false, {0.5f, 1.0f, 0.1f, 0.0f, 0.0f, 0.1f, 0.1f}, 1.0f},
    {"coal gallery", 1, B_COAL_ORE, 0.25f, B_COAL_ORE, 0.45f, B_COAL_ORE, 0.3f, 0, 0, 0, 0, 0, 0, 1, B_METHANE, 0.0f, false, {0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f}, 0.6f},
    {"clay pit", 1, B_CLAY, 0.8f, B_CLAY, 0.5f, B_KAOLIN, 0.1f, 0, 0, 0, 0, 0, B_MUDDY_WATER, 0, 0, 0.0f, false, {0.3f, 0.5f, 0.2f, 0.0f, 0.0f, 0.0f, 0.2f}, 1.0f},
    {"bone cave", 1, B_GRAVEL, 0.3f, B_FOSSIL, 0.15f, 0, 0, B_BONES, 0.1f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.8f}, 1.0f},
    {"tar seep cave", 1, B_TAR, 0.3f, B_OIL_SAND, 0.4f, B_OIL_SAND, 0.2f, B_BONES, 0.01f, 0, 0, 0, B_TAR_POOL, 0, 0, 0.0f, false, {0.2f, 0.1f, 0.0f, 0.0f, 0.2f, 0.0f, 0.3f}, 0.8f},
    {"root labyrinth", 1, B_DIRT, 0.5f, B_DIRT, 0.3f, B_DIRT, 0.2f, B_FALLEN_STICKS, 0.1f, B_HANGING_ROOTS, 0.45f, 5, 0, 0, 0, 0.0f, false, {0.9f, 0.2f, 0.4f, 0.1f, 0.0f, 0.0f, 0.4f}, 1.5f},
    {"bat roost", 1, B_PHOSPHORITE, 0.5f, 0, 0, 0, 0, B_BONES, 0.01f, 0, 0, 0, 0, 0, 0, 0.0f, false, {1.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 0.2f}, 2.0f},
    {"fungal forest", 2, B_MYCELIUM, 0.95f, B_MYCELIUM, 0.3f, 0, 0, B_MUSHROOMS, 0.1f, 0, 0, 0, 0, 0, 0, 0.0f, true, {0.4f, 0.2f, 1.0f, 0.0f, 0.0f, 0.0f, 0.3f}, 1.3f},
    {"glowcap hollow", 2, B_MYCELIUM, 0.6f, B_GLOW_MOSS, 0.2f, B_GLOW_MOSS, 0.3f, B_GLOWCAP, 0.3f, B_GLOWCAP, 0.2f, 0, 0, 0, 0, 0.0f, false, {0.6f, 0.3f, 0.9f, 0.0f, 0.0f, 0.2f, 0.1f}, 1.3f},
    {"marble hall", 2, B_MARBLE, 0.9f, B_MARBLE, 0.9f, B_MARBLE, 0.9f, B_STALACTITE, 0.03f, B_STALACTITE, 0.05f, 0, 0, 0, 0, 0.0f, false, {0.3f, 0.2f, 0.0f, 0.0f, 0.0f, 0.3f, 0.1f}, 0.5f},
    {"schist slot", 2, B_GARNET, 0.03f, B_SCHIST, 0.7f, B_MICA, 0.1f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.2f, 0.0f, 0.0f, 0.0f, 0.1f, 0.6f, 0.2f}, 0.7f},
    {"underground lake", 2, B_SAND, 0.5f, B_GRAVEL, 0.15f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.3f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f}, 1.0f},
    {"underground river", 2, B_GRAVEL, 0.7f, B_COBBLE, 0.2f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.3f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f}, 1.0f},
    {"vein gallery", 2, B_GRAVEL, 0.2f, B_QUARTZ, 0.3f, ORE_B, 0.15f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.3f, 0.0f, 0.0f, 0.0f, 0.1f, 0.5f, 0.4f}, 1.0f},
    {"salt hall", 2, B_SALT, 0.5f, B_HALITE, 0.7f, B_POTASH, 0.1f, B_CRYSTAL_SHARD, 0.03f, 0, 0, 0, B_BRINE, 0, 0, 0.0f, false, {0.2f, 0.2f, 0.0f, 0.0f, 0.2f, 0.6f, 0.1f}, 0.7f},
    {"gas pocket", 2, 0, 0, B_GAS_ROCK, 0.3f, B_GAS_ROCK, 0.3f, 0, 0, 0, 0, 0, 0, 2, B_METHANE, 0.0f, false, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}, 0.02f},
    {"warm spring cave", 2, B_TRAVERTINE, 0.6f, B_TRAVERTINE, 0.3f, B_SULFUR, 0.05f, 0, 0, 0, 0, 0, B_HOT_WATER, 0, 0, 0.0f, false, {0.3f, 0.6f, 0.1f, 0.0f, 0.6f, 0.1f, 0.1f}, 1.0f},
    {"crystal depths", 3, B_CLEAR_QUARTZ, 0.3f, B_CLEAR_QUARTZ, 0.3f, B_AMETHYST, 0.15f, B_CRYSTAL_SHARD, 0.2f, B_CRYSTAL_SHARD, 0.2f, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.2f, 1.0f, 0.1f}, 0.8f},
    {"geode field", 3, B_CALCITE, 0.2f, B_AMETHYST, 0.2f, B_CALCITE, 0.2f, B_CRYSTAL_SHARD, 0.08f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.1f, 1.0f, 0.0f}, 0.6f},
    {"selenite cavern", 3, B_GYPSUM, 0.5f, B_SELENITE, 0.5f, B_SELENITE, 0.4f, B_CRYSTAL_SHARD, 0.05f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.6f, 0.8f, 0.1f}, 0.6f},
    {"gneiss canyon", 3, B_GRAVEL, 0.3f, B_GNEISS, 0.9f, B_GNEISS, 0.6f, B_LOOSE_STONES, 0.03f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.3f, 0.0f, 0.0f, 0.0f, 0.3f, 0.2f, 0.4f}, 0.8f},
    {"steam vent cave", 3, B_TRAVERTINE, 0.4f, B_SULFUR, 0.2f, 0, 0, B_SULFUR_CRYSTAL, 0.06f, 0, 0, 0, B_HOT_WATER, 0, 0, 0.0f, false, {0.1f, 0.3f, 0.0f, 0.0f, 1.0f, 0.1f, 0.1f}, 0.7f},
    {"magma-lit chamber", 3, B_BASALT, 0.5f, B_OBSIDIAN, 0.1f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.25f, false, {0.2f, 0.0f, 0.0f, 0.0f, 1.0f, 0.2f, 0.3f}, 1.0f},
    {"obsidian hall", 3, B_OBSIDIAN, 0.6f, B_OBSIDIAN, 0.8f, B_OBSIDIAN, 0.5f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.5f, 0.3f, 0.2f}, 0.6f},
    {"deep fungal forest", 3, B_MYCELIUM, 0.95f, B_GLOW_MOSS, 0.25f, B_GLOW_MOSS, 0.2f, B_GLOWCAP, 0.15f, B_GLOWCAP, 0.1f, 0, 0, 0, 0, 0.0f, true, {0.4f, 0.2f, 1.0f, 0.0f, 0.1f, 0.0f, 0.3f}, 1.3f},
    {"pegmatite pocket", 3, B_FELDSPAR, 0.4f, B_FELDSPAR, 0.4f, B_MICA, 0.15f, B_CRYSTAL_SHARD, 0.05f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.2f, 0.9f, 0.1f}, 0.6f},
    {"ore cavern", 3, ORE_B, 0.2f, ORE_B, 0.45f, ORE_B, 0.3f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.3f, 0.0f, 0.0f, 0.0f, 0.3f, 0.6f, 0.6f}, 1.5f},
    {"lava sea shore", 4, B_BLACK_SAND, 0.6f, B_BASALT, 0.5f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.3f, false, {0.1f, 0.0f, 0.0f, 0.0f, 1.0f, 0.1f, 0.3f}, 1.0f},
    {"basalt column hall", 4, B_BLACK_SAND, 0.5f, B_COLUMN_BASALT, 0.9f, B_COLUMN_BASALT, 0.6f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.2f, 0.0f, 0.0f, 0.0f, 0.6f, 0.1f, 0.3f}, 0.8f},
    {"serpentine gallery", 4, B_SERPENTINITE, 0.6f, B_SERPENTINITE, 0.85f, B_MAGNESITE, 0.05f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.4f, 0.4f, 0.3f}, 0.7f},
    {"chromite seam", 4, B_SERPENTINITE, 0.4f, B_CHROMITE, 0.3f, B_SERPENTINITE, 0.5f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.4f, 0.5f, 0.3f}, 0.7f},
    {"sulfur vent", 4, B_SULFUR, 0.5f, B_SULFUR, 0.5f, 0, 0, B_SULFUR_CRYSTAL, 0.12f, 0, 0, 0, B_ACID, 1, B_SOUR_GAS, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 1.0f, 0.3f, 0.1f}, 0.6f},
    {"abyss chasm", 4, B_GRAVEL, 0.4f, B_GABBRO, 0.6f, B_GABBRO, 0.4f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.5f, 0.0f, 0.0f, 0.0f, 0.3f, 0.0f, 0.5f}, 0.5f},
    {"infested depths", 4, B_BLIGHT, 0.3f, B_RESIN, 0.2f, B_BLIGHT, 0.3f, B_EGGS, 0.1f, B_WEB, 0.2f, 0, 0, 0, 0, 0.0f, false, {0.8f, 0.0f, 0.6f, 0.0f, 0.3f, 0.0f, 1.0f}, 8.0f},
    {"diamond pipe", 4, B_KIMBERLITE, 0.8f, B_KIMBERLITE, 0.8f, B_GARNET, 0.05f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.3f, 0.8f, 0.2f}, 0.6f},
    {"hot-rock tunnel", 4, B_HOT_ROCK, 0.5f, B_HOT_ROCK, 0.7f, B_HOT_ROCK, 0.5f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 1.0f, 0.1f, 0.2f}, 0.6f},
    {"buried petrified forest", 4, B_ASH, 0.5f, B_TUFF, 0.4f, B_PETRIFIED_WOOD, 0.1f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.2f, 0.0f, 0.1f, 0.0f, 0.4f, 0.1f, 0.3f}, 0.6f},
    {"magma ocean", 5, B_BASALT, 0.6f, B_BASALT, 0.5f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.5f, false, {0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.2f}, 0.8f},
    {"bedrock shelf", 5, B_GABBRO, 0.7f, B_GABBRO, 0.7f, B_HOT_ROCK, 0.2f, 0, 0, 0, 0, 0, 0, 0, 0, 0.08f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.8f, 0.1f, 0.3f}, 0.6f},
    {"mantle window", 5, B_SERPENTINITE, 0.6f, B_SERPENTINITE, 0.6f, B_HOT_ROCK, 0.2f, B_CRYSTAL_SHARD, 0.02f, 0, 0, 0, 0, 0, 0, 0.05f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.8f, 0.5f, 0.2f}, 0.6f},
    {"deep crystal cathedral", 5, B_CLEAR_QUARTZ, 0.5f, B_CLEAR_QUARTZ, 0.5f, B_AMETHYST, 0.3f, B_CRYSTAL_SHARD, 0.3f, B_CRYSTAL_SHARD, 0.3f, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.3f, 1.0f, 0.1f}, 0.8f},
    {"pressure cave", 5, B_COBBLE, 0.5f, B_COBBLE, 0.3f, B_GNEISS, 0.3f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.6f, 0.3f, 0.4f}, 0.6f},
    {"ancient void", 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}, 0.02f},
    {"iron-nickel depths", 5, B_MAGNETITE, 0.3f, B_MAGNETITE, 0.4f, B_PENTLANDITE, 0.2f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.7f, 0.4f, 0.3f}, 0.7f},
    {"ember field", 5, B_SCORIA, 0.5f, B_HOT_ROCK, 0.3f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.05f, false, {0.1f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.3f}, 0.8f},
    // the rare and strange ones
    {"glow-worm grotto", 1, B_MOSS, 0.3f, B_GLOW_MOSS, 0.15f, B_GLOW_MOSS, 0.3f, 0, 0, B_WEB, 0.15f, 3, 0, 0, 0, 0.0f, false, {0.7f, 0.4f, 0.3f, 0.0f, 0.0f, 0.1f, 0.1f}, 1.0f},
    {"frozen waterfall cave", 1, B_ICE, 0.5f, B_BLUE_ICE, 0.4f, B_BLUE_ICE, 0.3f, B_FROST_CRYSTAL, 0.1f, B_ICICLE, 0.2f, 3, B_ICE, 0, 0, 0.0f, false, {0.1f, 0.3f, 0.0f, 1.0f, 0.0f, 0.3f, 0.2f}, 0.8f},
    {"hollow-tree cave", 1, B_PETRIFIED_WOOD, 0.6f, B_PETRIFIED_WOOD, 0.9f, B_PETRIFIED_WOOD, 0.9f, B_MUSHROOMS, 0.05f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.6f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.2f}, 1.0f},
    {"fallen-star cave", 1, B_IMPACT_GLASS, 0.5f, B_PENTLANDITE, 0.15f, B_GLOW_MOSS, 0.1f, B_CRYSTAL_SHARD, 0.05f, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.2f, 0.0f, 0.0f, 0.0f, 0.3f, 0.6f, 0.2f}, 0.6f},
    {"ribcage cave", 2, B_GRAVEL, 0.3f, B_FOSSIL, 0.5f, B_FOSSIL, 0.4f, B_BONES, 0.2f, B_BONES, 0.05f, 0, 0, 0, 0, 0.0f, false, {0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.9f}, 1.0f},
    {"upside-down cave", 2, B_DRIPSTONE, 0.6f, B_MOSS, 0.3f, B_LUSH_GRASS, 0.7f, B_STALACTITE, 0.15f, B_TALLGRASS, 0.4f, 0, 0, 0, 0, 0.0f, false, {0.6f, 0.0f, 0.4f, 0.0f, 0.0f, 0.1f, 0.2f}, 1.0f},
    {"mirror cave", 2, B_CALCITE, 0.4f, B_CALCITE, 0.3f, B_CALCITE, 0.2f, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.2f, 1.0f, 0.0f, 0.0f, 0.0f, 0.2f, 0.0f}, 0.5f},
    {"clockwork cave", 2, B_SLATE, 0.95f, B_SLATE, 0.95f, B_SLATE, 0.95f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f, 0.1f}, 0.3f},
    {"rainbow pool cave", 2, B_TRAVERTINE, 0.5f, B_MALACHITE, 0.2f, B_SULFUR, 0.2f, 0, 0, 0, 0, 0, B_HOT_WATER, 0, 0, 0.0f, false, {0.2f, 0.6f, 0.2f, 0.0f, 0.6f, 0.2f, 0.0f}, 0.8f},
    {"silent cave", 2, B_ASH, 0.5f, B_TUFF, 0.8f, B_TUFF, 0.8f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}, 0.02f},
    {"floating-boulder cave", 3, B_GRAVEL, 0.3f, B_AMETHYST, 0.12f, B_AMETHYST, 0.1f, B_CRYSTAL_SHARD, 0.1f, B_CRYSTAL_SHARD, 0.1f, 0, 0, 0, 0, 0.0f, false, {0.2f, 0.0f, 0.0f, 0.0f, 0.1f, 1.0f, 0.1f}, 0.6f},
    {"singing crystal cave", 3, B_CLEAR_QUARTZ, 0.6f, B_CLEAR_QUARTZ, 0.6f, B_CLEAR_QUARTZ, 0.5f, B_CRYSTAL_SHARD, 0.25f, B_CRYSTAL_SHARD, 0.25f, 0, 0, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.1f, 1.0f, 0.0f}, 0.6f},
    {"bubble cave", 3, B_OBSIDIAN, 0.3f, B_BASALT, 0.7f, B_PUMICE, 0.5f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.2f, 0.0f, 0.0f, 0.0f, 0.5f, 0.1f, 0.2f}, 0.6f},
    {"glass cave", 3, B_IMPACT_GLASS, 0.7f, B_IMPACT_GLASS, 0.8f, B_OBSIDIAN, 0.5f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.1f, 0.0f, 0.0f, 0.0f, 0.4f, 0.5f, 0.1f}, 0.5f},
    {"mud cave", 1, B_MUD, 0.9f, B_CLAY, 0.5f, B_CLAY, 0.3f, B_MUD, 0.05f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.5f, 0.6f, 0.2f, 0.0f, 0.0f, 0.0f, 0.3f}, 1.0f},
    {"ochre cave", 1, B_TERRA_ROSSA, 0.6f, B_LATERITE, 0.7f, B_LATERITE, 0.5f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.4f, 0.0f, 0.0f, 0.0f, 0.1f, 0.1f, 0.3f}, 0.8f},
    {"wind cave", 1, B_SAND, 0.7f, B_SANDSTONE, 0.6f, B_SANDSTONE, 0.4f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.2f}, 0.6f},
    {"pearl cave", 1, B_TRAVERTINE, 0.6f, B_CALCITE, 0.4f, B_DRIPSTONE, 0.3f, B_CALCITE, 0.06f, B_STALACTITE, 0.12f, 0, 0, 0, 0, 0.0f, false, {0.3f, 1.0f, 0.0f, 0.0f, 0.0f, 0.2f, 0.0f}, 0.8f},
    {"rimstone cave", 1, B_TRAVERTINE, 0.9f, B_LIMESTONE, 0.5f, B_DRIPSTONE, 0.4f, 0, 0, B_STALACTITE, 0.15f, 0, 0, 0, 0, 0.0f, false, {0.3f, 0.8f, 0.0f, 0.0f, 0.0f, 0.1f, 0.1f}, 0.8f},
    {"helictite cave", 2, B_CALCITE, 0.5f, B_DRIPSTONE, 0.6f, B_DRIPSTONE, 0.7f, B_STALACTITE, 0.05f, B_STALACTITE, 0.35f, 2, B_AIR, 0, 0, 0.0f, false, {0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f, 0.1f}, 0.6f},
    {"gypsum flower cave", 2, B_GYPSUM, 0.7f, B_GYPSUM, 0.6f, B_GYPSUM, 0.5f, B_SELENITE, 0.06f, B_SELENITE, 0.08f, 0, B_AIR, 0, 0, 0.0f, false, {0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f, 0.1f}, 0.6f},
    {"mineral rainbow cave", 2, B_JASPER, 0.4f, B_MALACHITE, 0.3f, B_SULFUR, 0.25f, B_MALACHITE, 0.03f, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.2f, 0.0f, 0.0f, 0.0f, 0.3f, 0.6f, 0.1f}, 0.6f},
    {"echo cave", 2, B_GRAVEL, 0.4f, B_LIMESTONE, 0.3f, B_LIMESTONE, 0.3f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f}, 0.3f},
    // the shapes (no weight in the theme regions: each is carved as a site of its own, see ShapeSite)
    {"cathedral cave", 2, B_GRAVEL, 0.3f, B_LIMESTONE, 0.2f, B_DRIPSTONE, 0.35f, B_STALACTITE, 0.04f, B_STALACTITE, 0.12f, 4, 0, 0, 0, 0.0f, false, {1.0f, 0.2f, 0.0f, 0.0f, 0.0f, 0.2f, 0.3f}, 1.0f},
    {"maze cave", 1, B_GRAVEL, 0.2f, B_LIMESTONE, 0.15f, 0, 0, B_LOOSE_STONES, 0.02f, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.4f, 0.1f, 0.1f, 0.0f, 0.0f, 0.1f, 0.5f}, 0.8f},
    {"spiral shaft", 1, B_GRAVEL, 0.25f, B_COBBLE, 0.1f, 0, 0, B_LOOSE_STONES, 0.03f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.2f}, 0.6f},
    {"pit cave", 1, B_GRAVEL, 0.3f, 0, 0, 0, 0, B_LOOSE_STONES, 0.05f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.9f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.2f}, 0.7f},
    {"fissure cave", 2, B_GRAVEL, 0.3f, B_QUARTZ, 0.05f, 0, 0, B_LOOSE_STONES, 0.03f, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f, 0.3f}, 0.6f},
    {"sea cave", 1, B_SAND, 0.6f, B_GRAVEL, 0.1f, 0, 0, B_SHELLS, 0.03f, 0, 0, 0, 0, 0, 0, 0.0f, false, {0.6f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.2f}, 1.0f},
    {"talus cave", 1, B_GRAVEL, 0.5f, B_COBBLE, 0.2f, B_COBBLE, 0.1f, B_LOOSE_STONES, 0.06f, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.8f}, 1.0f},
    {"tube network", 2, B_TUFF, 0.3f, B_PUMICE, 0.2f, B_TUFF, 0.2f, 0, 0, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.7f, 0.0f, 0.2f, 0.0f, 0.2f, 0.0f, 0.2f}, 0.8f},
    {"natural bridge cave", 2, B_GRAVEL, 0.5f, B_COBBLE, 0.05f, 0, 0, B_LOOSE_STONES, 0.03f, 0, 0, 0, 0, 0, 0, 0.0f, false, {1.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f}, 0.7f},
    {"collapse chamber", 2, B_COBBLE, 0.5f, B_GRAVEL, 0.1f, B_COBBLE, 0.1f, B_LOOSE_STONES, 0.08f, 0, 0, 0, B_AIR, 0, 0, 0.0f, false, {0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f, 0.6f}, 0.9f},
    {"skylight cave", 1, B_MOSS, 0.75f, B_MOSS, 0.3f, B_MOSS, 0.1f, B_TALLGRASS, 0.3f, B_CAVE_VINES, 0.12f, 4, 0, 0, 0, 0.0f, false, {1.0f, 0.4f, 0.3f, 0.0f, 0.0f, 0.0f, 0.4f}, 1.3f},
    {"stepped pool cave", 1, B_TRAVERTINE, 0.9f, B_LIMESTONE, 0.3f, B_DRIPSTONE, 0.3f, 0, 0, B_STALACTITE, 0.1f, 2, 0, 0, 0, 0.0f, false, {0.3f, 0.9f, 0.0f, 0.0f, 0.0f, 0.1f, 0.1f}, 0.8f},
    // the last two linings (weighted in the theme regions like the others)
    {"guano cave", 1, B_PHOSPHORITE, 0.9f, B_PHOSPHORITE, 0.2f, 0, 0, B_BONES, 0.02f, 0, 0, 0, B_MUDDY_WATER, 0, 0, 0.0f, false, {1.0f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.5f}, 2.5f},
    {"hot-spring cave", 1, B_TRAVERTINE, 0.85f, B_TRAVERTINE, 0.4f, B_SULFUR, 0.05f, B_SULFUR_CRYSTAL, 0.02f, 0, 0, 0, B_HOT_WATER, 0, 0, 0.0f, false, {0.2f, 0.6f, 0.1f, 0.0f, 0.6f, 0.1f, 0.1f}, 1.0f},
};
static constexpr int UG0 = Gen::CT_AQUIFER, UGN = sizeof(UG) / sizeof(UG[0]);
static_assert(UG0 + UGN == Gen::CT_GEODE, "the deep cave table must match the CaveTheme ids");
static const UGDef* ugDef(int t) { return t >= UG0 && t < UG0 + UGN ? &UG[t - UG0] : nullptr; }
int Gen::caveLayer(int t) { const UGDef* u = ugDef(t); return u ? u->layer : 0; }

static constexpr int CTH_X = 96, CTH_Y = 64;
static int caveThemeCell(const Gen& g, int cx, int cy, int cz) {
    struct Slot { int x, y, z; uint32_t key; int t; bool used; };
    static thread_local Slot cache[512];
    Slot& sl = cache[ghash3(cx, cy, cz, 77) & 511];
    if (sl.used && sl.x == cx && sl.y == cy && sl.z == cz && sl.key == g.key()) return sl.t;
    float px = (cx + 0.5f) * CTH_X, py = (cy + 0.5f) * CTH_Y, pz = (cz + 0.5f) * CTH_X;
    float h = g.height(px, pz), depth = std::max(0.0f, h - py);
    float T, M;
    climateAt(g, px, pz, std::max(h, (float)SEA), T, M);
    float veg = vegAt(g, px, pz, h), fun = fungiAt(g, px, pz, h), volc = volcAt(g, px, pz), salt = saltAt(g, px, pz, h);
    BlockId rock = g.rockAt((int)px, (int)py, (int)pz);
    bool carb = rock == B_LIMESTONE || rock == B_DOLOSTONE || rock == B_MARBLE, sed = carb || rock == B_SANDSTONE || rock == B_SLATE || rock == B_SHALE || rock == B_CONGLOMERATE;
    bool crys = rock == B_GRANITE || rock == B_GNEISS || rock == B_SCHIST;
    float wet = smoothstepf(0.4f, 0.75f, M), dry = smoothstepf(0.4f, 0.2f, M), mild = smoothstepf(0.15f, 0.3f, T);
    float shallow = smoothstepf(420, 150, depth), deepish = smoothstepf(300, 1500, depth);
    float cold = smoothstepf(0.3f, 0.12f, T) * smoothstepf(380, 120, depth);  // (permafrost reaches a few hundred down)
    float inf = 0.035f + 0.22f * smoothstepf(150, 2600, depth);
    float w[Gen::CT_GEODE] = {};
    w[Gen::CT_PLAIN] = 1.5f;
    w[Gen::CT_MOSS] = 0.9f * wet * shallow * mild;
    w[Gen::CT_ROOT] = 1.2f * smoothstepf(0.5f, 0.85f, veg) * smoothstepf(150, 60, depth) * mild;
    w[Gen::CT_VINE] = 1.1f * smoothstepf(0.62f, 0.8f, T) * wet * shallow;
    w[Gen::CT_GLOWPLANT] = 0.7f * smoothstepf(0.35f, 0.7f, M) * smoothstepf(150, 400, depth) * smoothstepf(1400, 900, depth);
    w[Gen::CT_LICHEN] = 0.6f * std::min(1.0f, dry + smoothstepf(0.35f, 0.2f, T)) * smoothstepf(650, 250, depth);
    w[Gen::CT_GIANT_MUSH] = 1.0f * fun * smoothstepf(200, 500, depth) * smoothstepf(2300, 1500, depth);
    w[Gen::CT_MYCELIUM] = 0.8f * fun * smoothstepf(1300, 600, depth) + 0.08f;
    w[Gen::CT_GLOWFUNGUS] = 0.7f * smoothstepf(0.15f, 0.6f, fun) * smoothstepf(250, 700, depth) + 0.05f;
    w[Gen::CT_SPORE] = 0.6f * fun * smoothstepf(0.55f, 0.3f, M) + 0.04f;
    w[Gen::CT_ROT] = 0.8f * smoothstepf(0.55f, 0.9f, veg) * wet * smoothstepf(260, 100, depth);
    w[Gen::CT_GLACIER] = 1.6f * smoothstepf(0.2f, 0.06f, T) * smoothstepf(260, 80, depth);
    w[Gen::CT_FROST] = 1.2f * cold;
    w[Gen::CT_FROZEN] = 1.0f * cold * smoothstepf(0.3f, 0.6f, M);
    w[Gen::CT_SULFUR] = 1.2f * smoothstepf(0.35f, 0.75f, volc) + 0.25f * deepish;
    w[Gen::CT_DRIP] = 1.3f * (carb ? 1.0f : 0.12f) * smoothstepf(1600, 800, depth);
    w[Gen::CT_SALT] = 1.4f * smoothstepf(0.35f, 0.7f, salt) + 0.06f;
    w[Gen::CT_FOSSIL] = 0.8f * (sed ? 1.0f : 0.1f) * smoothstepf(1300, 600, depth);
    w[Gen::CT_SHARD] = 0.2f + 0.6f * deepish + (crys ? 0.35f : 0);
    w[Gen::CT_RICH] = 0.2f + 0.35f * deepish;
    w[Gen::CT_BARREN] = 0.3f + 0.9f * dry * smoothstepf(0.4f, 0.6f, T) + 0.3f * deepish;
    w[Gen::CT_NEST] = inf * (1.0f + smoothstepf(0.5f, 0.8f, T));
    w[Gen::CT_LAIR] = inf * 0.8f;
    w[Gen::CT_BLIGHT] = inf * 0.7f * (1 + 0.6f * deepish);
    // the deep layers' own types: each in its layer (by height, ragged a little, as the hardness layers), on the
    // rock and ground around it
    {
        float age = ageAt(g, px, pz);
        bool sedr = rock == B_SANDSTONE || rock == B_RED_SANDSTONE, marble = rock == B_MARBLE, schist = rock == B_SCHIST;
        bool ultra = rock == B_GABBRO || rock == B_SERPENTINITE || rock == B_BASALT, craton = rockColumn(g, (int)px, (int)pz).setting == 3;
        float dl = -py + (vnoise(px / 900.0f, pz / 900.0f, g.seed + 2121) - 0.5f) * 140;
        auto UGW = [&](int L) {
            float lo = (L - 1) * 680.0f, hi = L == 5 ? 1e9f : L * 680.0f;
            float m = smoothstepf(lo - 60, lo + 60, dl) * (L == 5 ? 1.0f : smoothstepf(hi + 60, hi - 60, dl));
            if (L == 1) m = smoothstepf(20, 60, depth) * smoothstepf(740, 620, dl);
            return 0.55f * m;
        };
        w[Gen::CT_AQUIFER] = UGW(1) * (wet*(sedr?1.f:0.3f));
        w[Gen::CT_FLOODED_KARST] = UGW(1) * (wet*(carb?1.f:0.08f));
        w[Gen::CT_COAL_GALLERY] = UGW(1) * ((sed?1.f:0.1f)*smoothstepf(0.3f,0.6f,age));
        w[Gen::CT_CLAY_PIT] = UGW(1) * (wet*(sed?1.f:0.2f)*smoothstepf(400,150,depth));
        w[Gen::CT_BONE_CAVE] = UGW(1) * ((sed?1.f:0.2f)*smoothstepf(0.4f,0.7f,age));
        w[Gen::CT_TAR_SEEP] = UGW(1) * ((sed?1.f:0.1f)*smoothstepf(0.45f,0.75f,age));
        w[Gen::CT_ROOT_LABYRINTH] = UGW(1) * (smoothstepf(0.55f,0.8f,veg)*smoothstepf(160,60,depth));
        w[Gen::CT_BAT_ROOST] = UGW(1) * (smoothstepf(300,80,depth)*(0.4f+mild));
        w[Gen::CT_FUNGAL_FOREST] = UGW(2) * ((0.3f+fun)*(0.4f+wet));
        w[Gen::CT_GLOWCAP_HOLLOW] = UGW(2) * (0.5f+wet);
        w[Gen::CT_MARBLE_HALL] = UGW(2) * ((marble?2.f:carb?0.8f:0.1f));
        w[Gen::CT_SCHIST_SLOT] = UGW(2) * ((schist?2.f:crys?0.6f:0.15f));
        w[Gen::CT_UNDER_LAKE] = UGW(2) * (0.3f+wet);
        w[Gen::CT_UNDER_RIVER] = UGW(2) * ((carb?1.f:0.4f)*(0.3f+wet));
        w[Gen::CT_VEIN_GALLERY] = UGW(2) * (0.5f+(crys?0.4f:0));
        w[Gen::CT_SALT_HALL] = UGW(2) * (smoothstepf(0.2f,0.6f,salt)+(sed?0.15f:0));
        w[Gen::CT_GAS_POCKET] = UGW(2) * ((sed?0.6f:0.15f)*smoothstepf(0.3f,0.7f,age));
        w[Gen::CT_WARM_SPRING] = UGW(2) * (smoothstepf(0.2f,0.6f,volc)+0.06f);
        w[Gen::CT_CRYSTAL_DEPTHS] = UGW(3) * (crys?1.5f:0.3f);
        w[Gen::CT_GEODE_FIELD] = UGW(3) * (0.3f+volc);
        w[Gen::CT_SELENITE] = UGW(3) * ((sed?1.f:0.25f));
        w[Gen::CT_GNEISS_CANYON] = UGW(3) * (crys?1.f:0.4f);
        w[Gen::CT_STEAM_VENTS] = UGW(3) * (0.15f+volc);
        w[Gen::CT_MAGMA_LIT] = UGW(3) * (0.6f+volc);
        w[Gen::CT_OBSIDIAN_HALL] = UGW(3) * (0.3f+volc);
        w[Gen::CT_DEEP_FUNGAL] = UGW(3) * ((0.3f+fun)*(0.3f+wet));
        w[Gen::CT_PEGMATITE_POCKET] = UGW(3) * (crys?1.2f:0.2f);
        w[Gen::CT_ORE_CAVERN] = UGW(3) * (0.6f);
        w[Gen::CT_LAVA_SHORE] = UGW(4) * (0.8f+volc);
        w[Gen::CT_BASALT_HALL] = UGW(4) * (0.6f+volc);
        w[Gen::CT_SERPENTINE] = UGW(4) * (ultra?1.5f:0.5f);
        w[Gen::CT_CHROMITE_SEAM] = UGW(4) * (ultra?1.2f:0.3f);
        w[Gen::CT_SULFUR_VENT] = UGW(4) * (0.4f+volc);
        w[Gen::CT_ABYSS] = UGW(4) * (0.5f);
        w[Gen::CT_INFESTED_DEPTHS] = UGW(4) * (0.5f);
        w[Gen::CT_DIAMOND_PIPE] = UGW(4) * (craton?1.5f:0.15f);
        w[Gen::CT_HOT_ROCK_TUNNEL] = UGW(4) * (0.5f+volc);
        w[Gen::CT_BURIED_FOREST] = UGW(4) * (0.25f+0.5f*volc);
        w[Gen::CT_MAGMA_OCEAN] = UGW(5) * (1.f);
        w[Gen::CT_BEDROCK_SHELF] = UGW(5) * (0.8f);
        w[Gen::CT_MANTLE_WINDOW] = UGW(5) * (0.25f);
        w[Gen::CT_CRYSTAL_CATHEDRAL] = UGW(5) * (0.12f);
        w[Gen::CT_PRESSURE_CAVE] = UGW(5) * (0.8f);
        w[Gen::CT_ANCIENT_VOID] = UGW(5) * (0.12f);
        w[Gen::CT_IRON_NICKEL] = UGW(5) * (0.6f);
        w[Gen::CT_EMBER_FIELD] = UGW(5) * (0.8f);
        w[Gen::CT_GLOW_WORM] = UGW(1) * (0.06f+0.1f*wet);
        w[Gen::CT_ICE_RIBBON] = UGW(1) * (0.02f+cold*0.6f);
        w[Gen::CT_HOLLOW_TREE] = UGW(1) * (0.025f);
        w[Gen::CT_FALLEN_STAR] = UGW(1) * (0.02f);
        w[Gen::CT_RIBCAGE] = UGW(2) * (0.025f);
        w[Gen::CT_UPSIDE_DOWN] = UGW(2) * (0.025f);
        w[Gen::CT_MIRROR_LAKE] = UGW(2) * (0.025f);
        w[Gen::CT_CLOCKWORK] = UGW(2) * (0.025f);
        w[Gen::CT_RAINBOW_POOL] = UGW(2) * (0.02f+0.05f*volc);
        w[Gen::CT_SILENT] = UGW(2) * (0.025f);
        w[Gen::CT_FLOATING_BOULDERS] = UGW(3) * (0.025f);
        w[Gen::CT_SINGING_CRYSTAL] = UGW(3) * (0.025f);
        w[Gen::CT_BUBBLE] = UGW(3) * (0.02f+0.04f*volc);
        w[Gen::CT_GLASS] = UGW(3) * (0.025f);
        w[Gen::CT_MUD] = UGW(1) * (0.03f+0.08f*wet*(sed?1.f:0.3f));
        w[Gen::CT_OCHRE] = UGW(1) * (0.03f+0.05f*smoothstepf(0.5f,0.75f,T));
        w[Gen::CT_WIND] = UGW(1) * (0.03f+0.06f*dry);
        w[Gen::CT_PEARL] = UGW(1) * (carb?0.08f:0.01f);
        w[Gen::CT_RIMSTONE] = UGW(1) * (carb?0.08f:0.01f);
        w[Gen::CT_HELICTITE] = UGW(2) * (carb?0.06f:0.01f);
        w[Gen::CT_GYPSUM_FLOWER] = UGW(2) * (0.02f+(sed?0.05f:0));
        w[Gen::CT_MINERAL_RAINBOW] = UGW(2) * (0.02f+0.04f*volc);
        w[Gen::CT_ECHO] = UGW(2) * (0.025f);
        w[Gen::CT_GUANO] = UGW(1) * (smoothstepf(300,80,depth)*(0.03f+0.06f*mild));
        w[Gen::CT_HOT_SPRING] = UGW(1) * (0.015f+0.12f*smoothstepf(0.2f,0.6f,volc));
    }
    float tot = 0;
    for (float& v : w) tot += (v = std::max(0.0f, v));
    float r = rnd3(cx, cy, cz, g.seed + 2101) * tot;
    int t = 0;
    for (; t < Gen::CT_GEODE - 1; t++) if ((r -= w[t]) < 0) break;
    if (w[t] <= 0) t = Gen::CT_PLAIN;  // (rounding ran off the end)
    sl = {cx, cy, cz, g.key(), t, true};
    return t;
}
// ---------------- cave shapes ----------------
// The cave shapes of docs/underground_biomes.md (cathedral, maze, spiral shaft, pit, fissure, talus, tube network,
// natural bridge, collapse chamber, skylight, stepped rimstone pools): each a site of its own, one at most in each
// 256-block cell (about two in five have one), at a depth that suits its kind, carved into the rock after the
// ordinary caves (so it cuts through them and they lead into it). The cells around a site take its theme, for the
// linings, the creatures and the field guide. Sea caves are the waterline bores of the erosion sites (eroIn).
struct ShapeSite {
    int kind;                 // Gen::CT_CATHEDRAL .. CT_STEPPED
    float x, y, z;            // middle across, floor (or bottom) height
    float R, H, L, r, ux, uz; // across, height, half-length, small radius, direction
    float pitch, ph;          // (spiral) / (skylight: hole count) / (bridge: arch count)
    float pa, pb, py0;        // the two side passages: directions, and the height they leave at
    float hx[3], hz[3];       // (skylight holes; bridge arches: hx = place along, hz = height)
    int bx0, bx1, by0, by1, bz0, bz1;
    bool on;
};
static constexpr int SHAPE_CELL = 256;
static ShapeSite shapeCell(const Gen& g, int cx, int cz) {
    struct Slot { int cx = INT32_MIN, cz = 0; uint32_t key = 0; ShapeSite s; };
    static thread_local Slot cache[32];
    Slot& sl = cache[(ghash(cx, cz, 151) >> 8) & 31];
    if (sl.cx == cx && sl.cz == cz && sl.key == g.key()) return sl.s;
    ShapeSite s{};
    const uint32_t S = g.seed + 4101;
    auto R = [&](int k) { return rnd(cx, cz, S + k); };
    if (R(0) < 0.42f) {
        static const int KINDS[] = {Gen::CT_CATHEDRAL, Gen::CT_MAZE, Gen::CT_SPIRAL, Gen::CT_PIT, Gen::CT_FISSURE, Gen::CT_TALUS,
                                    Gen::CT_TUBE_NET, Gen::CT_BRIDGE, Gen::CT_COLLAPSE, Gen::CT_SKYLIGHT, Gen::CT_STEPPED};
        s.kind = KINDS[std::min(10, (int)(R(1) * 11))];
        s.x = cx * (float)SHAPE_CELL + 72 + R(2) * (SHAPE_CELL - 144);
        s.z = cz * (float)SHAPE_CELL + 72 + R(3) * (SHAPE_CELL - 144);
        float h = g.height(s.x, s.z), a = R(4) * 6.2831853f;
        s.ux = std::cos(a); s.uz = std::sin(a);
        float d = 0;  // depth of the top under the ground
        float ext = 0, top = 0;
        switch (s.kind) {
            case Gen::CT_CATHEDRAL: s.R = 18 + 14 * R(5); s.H = 26 + 20 * R(6); d = 60 + 900 * R(7) * R(7); s.y = h - d - s.H; ext = s.R * 1.25f; top = s.y + s.H + 3; break;
            case Gen::CT_MAZE: s.R = 26 + 14 * R(5); s.H = 3; d = 25 + 260 * R(7); s.y = h - d - 4; ext = s.R * 1.1f + 2; top = s.y + s.R * 0.06f + 8; s.y -= s.R * 0.06f; break;
            case Gen::CT_SPIRAL: s.R = 6 + 5 * R(5); s.r = 2.2f + 1.0f * R(6); s.pitch = 11 + 6 * R(8); s.ph = R(9) * 6.2831853f; s.H = 80 + 120 * R(10);
                                 d = 30 + 300 * R(7); s.y = h - d - s.H; ext = s.R + s.r * 2 + 4; top = s.y + s.H + 6; break;
            case Gen::CT_PIT: s.r = 3 + 3 * R(5); s.H = 40 + 80 * R(6); s.ph = R(9) * 6.2831853f;
                              d = R(8) < 0.35f ? -2 : 10 + 160 * R(7);  // (some open to the sky)
                              s.y = h - std::max(0.0f, d) - s.H; ext = s.r * 2.4f + 6; top = d < 0 ? h + 1 : s.y + s.H + 5; break;
            case Gen::CT_FISSURE: s.L = 50 + 18 * R(5); s.H = 25 + 30 * R(6); s.r = 1.5f + 1.3f * R(8); d = 30 + 600 * R(7) * R(7); s.y = h - d - s.H;
                                  ext = s.L + 8; top = s.y + s.H + 2; break;
            case Gen::CT_TALUS: s.R = 14 + 10 * R(5); s.H = 11 + 6 * R(6); d = 30 + 420 * R(7); s.y = h - d - s.H; ext = s.R * 1.2f + 2; top = s.y + s.H * 1.25f + 2; break;
            case Gen::CT_TUBE_NET: s.R = 20 + 12 * R(5); s.H = 14 + 8 * R(6); d = 40 + 1400 * R(7) * R(7); s.y = h - d - s.H; ext = s.R + 2; top = s.y + s.H + 2; break;
            case Gen::CT_BRIDGE: {
                s.L = 45 + 20 * R(5); s.R = 5 + 4 * R(6); s.H = 35 + 25 * R(8); d = 60 + 800 * R(7) * R(7); s.y = h - d - s.H;
                s.ph = (float)(2 + (int)(R(9) * 2.99f));  // arches
                for (int i = 0; i < (int)s.ph; i++) {
                    s.hx[i] = -s.L * 0.6f + i * (1.2f * s.L / (s.ph - 1)) + (R(20 + i) - 0.5f) * 8;
                    s.hz[i] = s.H * (0.3f + 0.45f * R(30 + i));
                }
                ext = s.L + s.R * 3 + 10; top = s.y + s.H + 2; break;
            }
            case Gen::CT_COLLAPSE: s.R = 18 + 12 * R(5); s.H = 16 + 10 * R(6); d = 60 + 900 * R(7) * R(7); s.y = h - d - s.H; ext = s.R * 1.3f; top = s.y + s.H * 1.3f + 2; break;
            case Gen::CT_SKYLIGHT: {
                s.R = 12 + 8 * R(5); s.H = 9 + 5 * R(6); d = 6 + 6 * R(7); s.y = h - d - s.H;
                s.ph = (float)(1 + (int)(R(9) * 2.99f));
                for (int i = 0; i < (int)s.ph; i++) {
                    float ha = R(40 + i) * 6.2831853f, hd = s.R * 0.55f * std::sqrt(R(50 + i));
                    s.hx[i] = s.x + std::cos(ha) * hd; s.hz[i] = s.z + std::sin(ha) * hd;
                }
                s.r = 1.6f + 1.6f * R(8);
                ext = s.R * 1.25f + 2; top = h + 2; break;
            }
            default: /* stepped */ s.L = 30 + 15 * R(5); s.R = 4 + 2.5f * R(6); s.r = 5 + 2 * R(8); s.H = 6; d = 30 + 420 * R(7);
                s.y = h - d - (2 * s.L / s.r) * 2 - 8; ext = s.L + s.R * 2 + 8; top = h - d + 2; break;
        }
        // two side passages out of it (winding, rising a little), so the ordinary caves and tunnels around reach it
        s.pa = R(60) * 6.2831853f; s.pb = s.pa + 3.1415927f + (R(61) - 0.5f) * 1.6f;
        s.py0 = s.kind == Gen::CT_STEPPED ? top - 7 : s.y + 1;  // (the stepped cave's from its top terrace, over the pools)
        ext = std::max(ext, 76.0f); top = std::max(top, s.py0 + 76 * 0.25f + 6);
        s.bx0 = (int)std::floor(s.x - ext); s.bx1 = (int)std::ceil(s.x + ext);
        s.bz0 = (int)std::floor(s.z - ext); s.bz1 = (int)std::ceil(s.z + ext);
        s.by0 = (int)std::floor(s.y) - 4; s.by1 = (int)std::ceil(top);
        s.on = s.by0 > YFLOOR + 40;
        if (s.on && (s.kind == Gen::CT_SKYLIGHT || (s.kind == Gen::CT_PIT && d < 0))) {  // (open to the sky: dry land only, off rivers, cones, and the start)
            Gen::River rv = g.river(s.x, s.z);
            v3 sp = g.spawnPoint();
            if (h < SEA + 4 || g.waterTop((int)s.x, (int)s.z, (int)h) >= (int)h || rv.d < rv.hw + ext + 6 || coneAt(g, s.x, s.z) > 0 ||
                std::hypot(s.x - sp.x, s.z - sp.z) < 120) s.on = false;
        }
    }
    sl.cx = cx; sl.cz = cz; sl.key = g.key(); sl.s = s;
    return s;
}
static int shapeNear(const Gen& g, int x0, int y0, int z0, int x1, int y1, int z1, ShapeSite* out, int cap) {
    int n = 0;
    for (int cz = fdiv(z0, SHAPE_CELL); cz <= fdiv(z1, SHAPE_CELL); cz++)
        for (int cx = fdiv(x0, SHAPE_CELL); cx <= fdiv(x1, SHAPE_CELL); cx++) {
            ShapeSite s = shapeCell(g, cx, cz);
            if (!s.on || s.bx1 < x0 || s.bx0 > x1 || s.bz1 < z0 || s.bz0 > z1 || s.by1 < y0 || s.by0 > y1) continue;
            if (n < cap) out[n++] = s;
        }
    return n;
}
// What a site does to a block: 0 nothing, 1 open (air), 2 water, 3 rubble, 4 a travertine rim, 5 rock kept solid
// (a boulder, an arch). h: the ground over the column.
static int shapeBody(const Gen& g, const ShapeSite& s, int x, int y, int z, int h) {
    if (x < s.bx0 || x > s.bx1 || z < s.bz0 || z > s.bz1 || y < s.by0 || y > s.by1) return 0;
    const uint32_t S = g.seed + 4201;
    float px = x + 0.5f - s.x, pz = z + 0.5f - s.z, py = y + 0.5f - s.y;
    switch (s.kind) {
        case Gen::CT_CATHEDRAL: case Gen::CT_COLLAPSE: {
            float w = 1 + (s.kind == Gen::CT_COLLAPSE ? 0.3f : 0.16f) * (vnoise3(x / 18.0f, y / 14.0f, z / 18.0f, S) - 0.5f) * 2;
            float q = (px * px + pz * pz) / (s.R * s.R * w * w);
            if (q >= 1) return 0;
            float fl = 2 * (vnoise(x / 9.0f, z / 9.0f, S + 1) - 0.5f);
            float roof = s.H * std::sqrt(1 - q) * (s.kind == Gen::CT_CATHEDRAL ? 1.0f : 0.9f + 0.2f * vnoise(x / 6.0f, z / 6.0f, S + 2));
            if (py < fl || py > roof) return 0;
            if (s.kind == Gen::CT_COLLAPSE) {  // the fallen roof: a rubble mountain in the middle
                float rr = std::sqrt(px * px + pz * pz) / (s.R * 0.72f);
                float mound = s.H * 0.62f * std::max(0.0f, 1 - rr * rr) + 2.5f * (vnoise(x / 5.0f, z / 5.0f, S + 3) - 0.5f) * 2;
                if (py < mound) return 3;
            } else if (py < fl + 1.2f && std::sqrt(q) < 0.25f && vnoise(x / 7.0f, z / 7.0f, S + 4) > 0.55f) return 2;  // (a still pool in the middle)
            return 1;
        }
        case Gen::CT_MAZE: {
            float u = px * s.ux + pz * s.uz, v = -px * s.uz + pz * s.ux;
            float e = s.R * (0.85f + 0.3f * vnoise(std::atan2(v, u) * 2, 1.7f, S + 5));
            if (std::fabs(u) > e || std::fabs(v) > e) return 0;
            float fy = 0.06f * u + 2.0f * (vnoise(u / 30.0f, v / 30.0f, S + 6) - 0.5f) * 2;  // (along a gently dipping bed)
            const float J = 7;
            int iu = (int)std::floor(u / J), iv = (int)std::floor(v / J);
            float fu = u - iu * J, fv = v - iv * J;
            float W = 2.0f + 1.0f * vnoise(u / 11.0f, v / 11.0f, S + 7);
            bool node = fu < W && fv < W;
            bool alongU = fv < W && rnd(iu, iv, S + 8) > 0.28f;   // (passages along the joints, some blocked)
            bool alongV = fu < W && rnd(iu, iv, S + 9) > 0.28f;
            if (!(node || alongU || alongV)) return 0;
            float top = (node ? 3.6f : 2.8f) + 0.6f * vnoise(u / 4.0f, v / 4.0f, S + 10);
            return py >= fy && py < fy + top ? 1 : 0;
        }
        case Gen::CT_SPIRAL: {
            float top = s.y + s.H;
            if (y > top + 5) return 0;
            float hd = std::sqrt(px * px + pz * pz);
            if (y > top) return hd < s.R + s.r + 1 && y < top + 5 ? 1 : 0;   // (a room at the top)
            if (py < 7) return hd < s.R + s.r + 1 && py >= 0 ? (py < 1 && hd < s.R * 0.5f ? 2 : 1) : 0;  // (and one at the bottom)
            float a = (top - y) / s.pitch * 6.2831853f + s.ph;
            float ex = px - s.R * std::cos(a), ez = pz - s.R * std::sin(a);
            return ex * ex + ez * ez < s.r * s.r * 1.6f ? 1 : 0;
        }
        case Gen::CT_PIT: {
            float top = s.y + s.H;
            float ax = 2.0f * (vnoise(y / 23.0f, 0.3f, S + 11) - 0.5f) * 2, az = 2.0f * (vnoise(y / 23.0f, 5.1f, S + 12) - 0.5f) * 2;
            float dx = px - ax, dz = pz - az, hd = std::sqrt(dx * dx + dz * dz);
            if (py < 0) return 0;
            if (py < 6) return hd < s.r * 2.2f ? (py < 1.5f ? 2 : 1) : 0;  // (a chamber at the foot with a pool)
            if ((float)y > top && !(top >= h)) return 0;
            if (y > h) return 0;
            float rad = s.r * (0.8f + 0.4f * vnoise(y / 12.0f, 2.2f, S + 13));
            int lvl = (int)std::floor(py / 13.0f);
            float inL = py - lvl * 13.0f;
            if (inL < 1.6f && lvl > 0) {  // a ledge round part of the wall
                float la = rnd(lvl, 7, S + 14) * 6.2831853f;
                if (dx * std::cos(la) + dz * std::sin(la) > rad * 0.25f) return 0;
            }
            return hd < rad ? 1 : 0;
        }
        case Gen::CT_FISSURE: {
            float t = px * s.ux + pz * s.uz, n = -px * s.uz + pz * s.ux;
            if (std::fabs(t) > s.L) return 0;
            n += 6.0f * (vnoise(t / 40.0f, 0.5f, S + 15) - 0.5f) * 2;
            float dy = (py - s.H * 0.5f) / (s.H * 0.5f);
            if (std::fabs(dy) >= 1) return 0;
            float w = s.r * (1 - dy * dy) * (1 - smoothstepf(s.L * 0.7f, s.L, std::fabs(t))) * (0.7f + 0.6f * vnoise3(t / 9.0f, y / 7.0f, 0.4f, S + 16));
            return std::fabs(n) < w + 0.35f ? 1 : 0;
        }
        case Gen::CT_TALUS: {
            float q = (px * px + pz * pz) / (s.R * s.R);
            float roof = s.H * (1 + 0.25f * (vnoise(x / 8.0f, z / 8.0f, S + 17) - 0.5f) * 2) * std::sqrt(std::max(0.0f, 1 - q));
            if (q >= 1 || py < 0 || py > roof) return 0;
            const float C = 7;  // boulders on a jittered grid: big near the floor, fewer higher up
            int ci = (int)std::floor((x + 0.5f) / C), cj = (int)std::floor(py / C), ck = (int)std::floor((z + 0.5f) / C);
            for (int k = ck - 1; k <= ck + 1; k++)
                for (int j = cj - 1; j <= cj + 1; j++)
                    for (int i = ci - 1; i <= ci + 1; i++) {
                        if (j < 0) continue;
                        float occ = j == 0 ? 0.9f : j == 1 ? 0.55f : 0.2f;
                        if (rnd3(i, j, k, S + 18) > occ) continue;
                        float bx = (i + 0.2f + 0.6f * rnd3(i, j, k, S + 19)) * C, bz = (k + 0.2f + 0.6f * rnd3(i, j, k, S + 20)) * C;
                        float by = s.y + (j + 0.3f + 0.4f * rnd3(i, j, k, S + 21)) * C, br = 2.6f + 1.7f * rnd3(i, j, k, S + 22);
                        float ddx = x + 0.5f - bx, ddy = y + 0.5f - by, ddz = z + 0.5f - bz;
                        if (ddx * ddx + ddy * ddy * 1.3f + ddz * ddz < br * br) return 5;
                    }
            return 1;
        }
        case Gen::CT_TUBE_NET: {
            float cy = s.H * 0.5f;
            float q = (px * px + pz * pz) / (s.R * s.R) + (py - cy) * (py - cy) / (cy * cy);
            if (q >= 1) return 0;
            const float K = 6.2831853f / 13.0f;
            float wx = x + 2.5f * (vnoise3(x / 15.0f, y / 15.0f, z / 15.0f, S + 23) - 0.5f) * 2, wy = y + 2.5f * (vnoise3(x / 15.0f, y / 15.0f, z / 15.0f, S + 24) - 0.5f) * 2;
            float X = wx * K, Y = wy * K, Z = z * K;
            float G = std::sin(X) * std::cos(Y) + std::sin(Y) * std::cos(Z) + std::sin(Z) * std::cos(X);
            return G > 0.3f + 0.9f * q * q ? 1 : 0;
        }
        case Gen::CT_BRIDGE: {
            float t = px * s.ux + pz * s.uz, n = -px * s.uz + pz * s.ux;
            if (std::fabs(t) > s.L || py < 0 || py > s.H) return 0;
            n += 5.0f * (vnoise(t / 35.0f, 1.5f, S + 25) - 0.5f) * 2;
            float w = s.R * (1 - smoothstepf(s.L * 0.75f, s.L, std::fabs(t))) * std::min(1.0f, (s.H - py) / 7.0f) * (0.85f + 0.3f * vnoise3(t / 10.0f, y / 8.0f, 2.5f, S + 26));
            if (std::fabs(n) >= w + 0.3f) return 0;
            for (int i = 0; i < (int)s.ph; i++) {  // the arches: a span of rock across, its underside curving down into the walls
                float at = t - s.hx[i];
                if (std::fabs(at) > 2.2f) continue;
                float nn = w > 0 ? n / w : 0, under = s.hz[i] - 4.5f * nn * nn;
                if (py >= under && py < s.hz[i] + 3) return 5;
            }
            return py < 1 ? 2 : 1;  // (a stream along the floor)
        }
        case Gen::CT_SKYLIGHT: {
            float q = (px * px + pz * pz) / (s.R * s.R);
            float roof = s.H * std::sqrt(std::max(0.0f, 1 - q)) * (0.85f + 0.3f * vnoise(x / 7.0f, z / 7.0f, S + 27));
            if (q < 1 && py >= 0 && py < roof) return 1;
            if (py < s.H * 0.3f) return 0;
            for (int i = 0; i < (int)s.ph; i++) {  // the holes up to the sky
                float hx = x + 0.5f - s.hx[i], hz = z + 0.5f - s.hz[i];
                float hr = s.r * (0.85f + 0.3f * vnoise3(x / 3.0f, y / 3.0f, z / 3.0f, S + 28 + i)) + 0.6f * std::max(0.0f, y - (h - 2.0f));  // (a flared lip)
                if (hx * hx + hz * hz < hr * hr && y <= h + 1) return 1;
            }
            return 0;
        }
        case Gen::CT_STEPPED: {
            float t = px * s.ux + pz * s.uz, n = -px * s.uz + pz * s.ux;
            if (t < -s.L || t > s.L) return 0;
            n += 3.0f * (vnoise(t / 25.0f, 3.5f, S + 29) - 0.5f) * 2;
            if (std::fabs(n) > s.R) return 0;
            int k = (int)std::floor((t + s.L) / s.r), nSteps = (int)(2 * s.L / s.r);
            float fl = std::floor(s.y + (nSteps - k) * 2.0f);
            float in = (t + s.L) - k * s.r;
            if (y < fl) return 0;
            if (y == (int)fl) {
                if (in > s.r - 1.2f || std::fabs(n) > s.R - 1.2f) return 4;  // the rim dam (and the pool's sides)
                return 2;
            }
            float ceil = fl + s.H + 1.5f * vnoise(t / 6.0f, n / 6.0f, S + 30);
            return y < ceil ? 1 : 0;
        }
    }
    return 0;
}
static int shapeAt(const Gen& g, const ShapeSite& s, int x, int y, int z, int h) {
    if (int c = shapeBody(g, s, x, y, z, h)) return c;
    if (x < s.bx0 || x > s.bx1 || z < s.bz0 || z > s.bz1 || y < s.by0 || y > s.by1) return 0;
    const uint32_t S = g.seed + 4201;
    float px = x + 0.5f - s.x, pz = z + 0.5f - s.z;
    for (int k = 0; k < 2; k++) {  // the side passages: from the middle out to 74, a tube ~4 across
        float a = k ? s.pb : s.pa, ux = std::cos(a), uz = std::sin(a);
        float t = px * ux + pz * uz;
        if (t < 0 || t > 74) continue;
        float n = -px * uz + pz * ux + 6.0f * (vnoise(t / 22.0f, k * 3.1f, S + 40) - 0.5f) * 2;
        float cy = s.py0 + 1.6f + t * 0.25f * smoothstepf(10, 74, t) + 2.0f * (vnoise(t / 17.0f, k * 3.1f + 1.3f, S + 41) - 0.5f) * 2;
        float dy = y + 0.5f - cy, rr = 1.9f + 0.5f * vnoise(t / 7.0f, k * 2.3f, S + 42);
        if (n * n + dy * dy * 1.3f < rr * rr && y <= h - 6) return 1;
    }
    return 0;
}
// The theme a site (or a sea cave) gives the rock around a point, or -1.
static int shapeThemeAt(const Gen& g, int x, int y, int z) {
    ShapeSite s = shapeCell(g, fdiv(x, SHAPE_CELL), fdiv(z, SHAPE_CELL));
    if (s.on && x >= s.bx0 - 4 && x <= s.bx1 + 4 && z >= s.bz0 - 4 && z <= s.bz1 + 4 && y >= s.by0 - 4 && y <= s.by1 + 4) return s.kind;
    if (y >= SEA - 12 && y <= SEA + 20) {
        EroSite e = eroIn(g, fdiv(x, ERO_CELL), fdiv(z, ERO_CELL));
        if (e.bore && e.b.sea && std::hypot(x + 0.5f - e.b.x, z + 0.5f - e.b.z) < e.b.len + 6) return Gen::CT_SEA_CAVE;
    }
    return -1;
}
static int caveThemeAt(const Gen& g, int x, int y, int z) {
    { int st = shapeThemeAt(g, x, y, z); if (st >= 0) return st; }
    float wx = (vnoise3(x / 150.0f, y / 90.0f, z / 150.0f, g.seed + 2111) - 0.5f) * 80 + (rnd3(x, y, z, g.seed + 2114) - 0.5f) * 8;
    float wy = (vnoise3(x / 150.0f + 7.1f, y / 90.0f, z / 150.0f, g.seed + 2112) - 0.5f) * 50 + (rnd3(x, y, z, g.seed + 2115) - 0.5f) * 6;
    float wz = (vnoise3(x / 150.0f, y / 90.0f, z / 150.0f - 3.7f, g.seed + 2113) - 0.5f) * 80 + (rnd3(x, y, z, g.seed + 2116) - 0.5f) * 8;
    return caveThemeCell(g, (int)std::floor((x + wx) / CTH_X), (int)std::floor((y + wy) / CTH_Y), (int)std::floor((z + wz) / CTH_X));
}

// Tubes: long winding pipes 4-8 blocks across, in some regions of the deep, each stretch one kind: lava tubes
// (volcanic country and the depths; empty with a lava river, or still full in stretches), water tubes (flooded),
// oil tubes (full of tar) and gas tubes (firedamp, CO2 by volcanoes, sour gas deep).
static constexpr float TUBE_W = 0.045f;
static void tubeNoise(const Gen& g, float x, float y, float z, float& a, float& b, float& r) {
    a = vnoise3(x / 120.0f, y / 80.0f, z / 120.0f, g.seed + 2201);
    b = vnoise3(x / 120.0f + 5.7f, y / 80.0f, z / 120.0f - 2.9f, g.seed + 2203);
    r = smoothstepf(0.5f, 0.6f, vnoise3(x / 420.0f, y / 260.0f, z / 420.0f, g.seed + 2205));
}
struct TubeField {
    static constexpr int NX = CS / 4 + 1, NY = SH / 4 + 1;
    float a[NX][NY][NX], b[NX][NY][NX], r[NX][NY][NX];
    bool any;
    void build(const Gen& g, int x0, int y0, int z0) {
        any = false;
        bool reg = false;
        for (int i = 0; i < NX; i++)
            for (int j = 0; j < NY; j++)
                for (int k = 0; k < NX; k++) {
                    tubeNoise(g, (float)(x0 + i * 4), (float)(y0 + j * 4), (float)(z0 + k * 4), a[i][j][k], b[i][j][k], r[i][j][k]);
                    reg |= r[i][j][k] > 0;
                }
        if (!reg) return;
        for (int i = 0; i + 1 < NX && !any; i++)
            for (int j = 0; j + 1 < NY && !any; j++)
                for (int k = 0; k + 1 < NX && !any; k++) {
                    float ul = 1, uh = -1, vl = 1, vh = -1, rm = 0;
                    for (int c = 0; c < 8; c++) {
                        int I = i + (c & 1), J = j + ((c >> 1) & 1), K = k + (c >> 2);
                        float u = a[I][J][K] - 0.5f, v = b[I][J][K] - 0.5f;
                        ul = std::min(ul, u); uh = std::max(uh, u); vl = std::min(vl, v); vh = std::max(vh, v); rm = std::max(rm, r[I][J][K]);
                    }
                    float du = ul > 0 ? ul : uh < 0 ? -uh : 0, dv = vl > 0 ? vl : vh < 0 ? -vh : 0;
                    if (du * du + dv * dv < TUBE_W * TUBE_W * rm * rm) any = true;
                }
    }
    bool open(int lx, int ly, int lz) const {
        float rr = CaveField::at(r, lx, ly, lz);
        if (rr <= 0) return false;
        float u = CaveField::at(a, lx, ly, lz) - 0.5f, v = CaveField::at(b, lx, ly, lz) - 0.5f, w = TUBE_W * rr;
        return u * u + v * v < w * w;
    }
};
// which kind of tube a stretch is (Gen::CT_LAVA_TUBE ..)
static int tubeKind(const Gen& g, int x, int y, int z, float depth, float volc) {
    float wx = (vnoise3(x / 200.0f, y / 120.0f, z / 200.0f, g.seed + 2211) - 0.5f) * 140;
    int cx = (int)std::floor((x + wx) / 320.0f), cy = (int)std::floor(y / 200.0f), cz = (int)std::floor((z - wx) / 320.0f);
    float wl = 0.1f + 0.7f * smoothstepf(0.4f, 0.8f, volc) + 0.6f * smoothstepf(1200, 2200, depth);
    float ww = 0.15f + 0.6f * smoothstepf(1500, 500, depth), wo = 0.3f + 0.15f * smoothstepf(300, 1200, depth), wg = 0.3f;
    float r = rnd3(cx, cy, cz, g.seed + 2213) * (wl + ww + wo + wg);
    return r < wl ? Gen::CT_LAVA_TUBE : r < wl + ww ? Gen::CT_WATER_TUBE : r < wl + ww + wo ? Gen::CT_OIL_TUBE : Gen::CT_GAS_TUBE;
}
static BlockId tubeFill(const Gen& g, int kind, int x, int y, int z, float depth, float volc) {
    switch (kind) {
        case Gen::CT_LAVA_TUBE:  // still full in stretches, elsewhere drained to a river along the floor
            if (vnoise3(x / 60.0f, y / 50.0f, z / 60.0f, g.seed + 2215) > 0.6f) return lavaAt(g.seed, x, y, z);
            return B_AIR;
        case Gen::CT_WATER_TUBE: return B_WATER;
        case Gen::CT_OIL_TUBE: return B_TAR;
        default: return volc > 0.45f ? B_CO2 : depth > 1400 ? B_SOUR_GAS : B_METHANE;
    }
}

// Geodes: hollow stones in cells of 48, more often and bigger the deeper (a few blocks across near the top, up to
// ~24 across deep down): a calcite rind, an amethyst lining (with clear quartz), crystal points inside, air within.
struct Geode { float x, y, z, r; bool on; };
static constexpr int GEO_C = 48;
static Geode geodeCell(const Gen& g, int i, int j, int k) {
    struct Slot { int i, j, k; uint32_t key; Geode d; bool used; };
    static thread_local Slot cache[128];
    Slot& sl = cache[ghash3(i, j, k, 91) & 127];
    if (sl.used && sl.i == i && sl.j == j && sl.k == k && sl.key == g.key()) return sl.d;
    Geode d{};
    float cx = (i + 0.5f) * GEO_C, cy = (j + 0.5f) * GEO_C, cz = (k + 0.5f) * GEO_C;
    float depth = g.height(cx, cz) - cy;
    float p = 0.03f + 0.12f * smoothstepf(0, 2500, depth);
    if (depth > 40 && cy > YFLOOR + 30 && rnd3(i, j, k, g.seed + 2301) < p) {
        d.r = 2.5f + 5 * smoothstepf(0, 3000, depth) + 4.5f * rnd3(i, j, k, g.seed + 2302);
        float m = GEO_C * 0.5f - d.r * 1.25f - 1;
        d.x = cx + (rnd3(i, j, k, g.seed + 2303) - 0.5f) * 2 * m;
        d.y = cy + (rnd3(i, j, k, g.seed + 2304) - 0.5f) * 2 * m;
        d.z = cz + (rnd3(i, j, k, g.seed + 2305) - 0.5f) * 2 * m;
        d.on = true;
    }
    sl = {i, j, k, g.key(), d, true};
    return d;
}
static BlockId geodeAt(const Gen& g, int x, int y, int z) {
    auto fl = [](int v) { return v >= 0 ? v / GEO_C : -((-v + GEO_C - 1) / GEO_C); };
    Geode d = geodeCell(g, fl(x), fl(y), fl(z));
    if (!d.on) return 0;
    float dx = x + 0.5f - d.x, dy = y + 0.5f - d.y, dz = z + 0.5f - d.z;
    float rr = d.r * 1.25f;
    if (std::fabs(dx) > rr || std::fabs(dy) > rr || std::fabs(dz) > rr) return 0;
    float q = std::sqrt(dx * dx + dy * dy * 1.3f + dz * dz) / d.r * (0.9f + 0.25f * vnoise3(x / 5.0f, y / 5.0f, z / 5.0f, g.seed + 2307));
    if (q >= 1) return 0;
    if (q >= 0.8f) return B_CALCITE;
    if (q >= 0.62f) return rnd3(x, y, z, g.seed + 2308) < 0.15f ? B_CLEAR_QUARTZ : B_AMETHYST;
    if (q >= 0.5f && rnd3(x, y, z, g.seed + 2309) < 0.3f) return B_CRYSTAL_SHARD;
    return B_AIR;
}
static bool geodesIn(const Gen& g, int x0, int y0, int z0) {
    auto fl = [](int v) { return v >= 0 ? v / GEO_C : -((-v + GEO_C - 1) / GEO_C); };
    for (int i = fl(x0); i <= fl(x0 + CS - 1); i++)
        for (int j = fl(y0); j <= fl(y0 + SH - 1); j++)
            for (int k = fl(z0); k <= fl(z0 + CS - 1); k++) {
                Geode d = geodeCell(g, i, j, k);
                if (!d.on) continue;
                float rr = d.r * 1.25f + 1;
                if (d.x + rr >= x0 && d.x - rr <= x0 + CS && d.y + rr >= y0 && d.y - rr <= y0 + SH && d.z + rr >= z0 && d.z - rr <= z0 + CS) return true;
            }
    return false;
}

int Gen::caveTheme(int x, int y, int z) const {  // (geodes and tubes first, as the habitat sees them)
    float h = height((float)x, (float)z), depth = h - y;
    if (depth >= 30 && geodeAt(*this, x, y, z)) return CT_GEODE;
    if (depth >= 20 && y > YFLOOR + 16) {
        float a, b, r;
        tubeNoise(*this, (float)x, (float)y, (float)z, a, b, r);
        float u = a - 0.5f, v = b - 0.5f, w = TUBE_W * r;
        if (r > 0 && u * u + v * v < w * w) return tubeKind(*this, x, y, z, depth, volcAt(*this, (float)x, (float)z));
    }
    return caveThemeAt(*this, x, y, z);
}

Gen::CaveHab Gen::caveHabitat(int x, int y, int z) const {
    static const float FIT[CT_N - UGN][CMOB_N] = {  // (the older types and tubes; the deep types: UG)
        //flyer aqua fungal cold heat crystal beast
        {0.6f, 0.3f, 0.2f, 0.1f, 0.1f, 0.1f, 0.3f},   // plain
        {0.8f, 0.5f, 0.3f, 0.1f, 0.1f, 0.0f, 0.3f},   // moss
        {0.9f, 0.2f, 0.4f, 0.1f, 0.0f, 0.0f, 0.4f},   // root
        {1.0f, 0.5f, 0.3f, 0.0f, 0.2f, 0.0f, 0.4f},   // vine
        {0.9f, 0.4f, 0.4f, 0.0f, 0.1f, 0.2f, 0.2f},   // glow plant
        {0.5f, 0.2f, 0.3f, 0.4f, 0.0f, 0.1f, 0.3f},   // lichen
        {0.5f, 0.2f, 1.0f, 0.0f, 0.0f, 0.0f, 0.3f},   // giant mushroom
        {0.4f, 0.2f, 1.0f, 0.0f, 0.0f, 0.0f, 0.2f},   // mycelium
        {0.6f, 0.3f, 0.9f, 0.0f, 0.0f, 0.2f, 0.1f},   // glowing fungus
        {0.3f, 0.1f, 0.9f, 0.0f, 0.1f, 0.0f, 0.1f},   // spore
        {0.9f, 0.4f, 0.8f, 0.0f, 0.0f, 0.0f, 0.4f},   // rot
        {0.1f, 0.5f, 0.0f, 1.0f, 0.0f, 0.3f, 0.3f},   // glacier
        {0.2f, 0.1f, 0.0f, 1.0f, 0.0f, 0.4f, 0.3f},   // frost
        {0.1f, 0.6f, 0.0f, 0.9f, 0.0f, 0.1f, 0.2f},   // frozen lake
        {0.2f, 0.0f, 0.1f, 0.0f, 0.9f, 0.3f, 0.1f},   // sulfur
        {0.8f, 0.5f, 0.2f, 0.1f, 0.1f, 0.3f, 0.2f},   // dripstone
        {0.3f, 0.2f, 0.0f, 0.1f, 0.3f, 0.6f, 0.2f},   // salt
        {0.5f, 0.1f, 0.1f, 0.1f, 0.1f, 0.2f, 0.6f},   // fossil
        {0.2f, 0.0f, 0.0f, 0.2f, 0.2f, 1.0f, 0.1f},   // shard
        {0.4f, 0.2f, 0.1f, 0.1f, 0.2f, 0.6f, 0.4f},   // rich
        {0.05f, 0.0f, 0.0f, 0.0f, 0.05f, 0.05f, 0.05f},  // barren
        {1.0f, 0.0f, 0.2f, 0.0f, 0.2f, 0.0f, 0.5f},   // nest
        {0.3f, 0.0f, 0.0f, 0.1f, 0.1f, 0.0f, 1.0f},   // lair
        {0.6f, 0.1f, 0.8f, 0.0f, 0.2f, 0.0f, 0.8f},   // blight
        {0.1f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f},   // geode
        {0.2f, 0.0f, 0.0f, 0.0f, 1.0f, 0.2f, 0.2f},   // lava tube
        {0.0f, 1.0f, 0.0f, 0.1f, 0.0f, 0.0f, 0.0f},   // water tube
        {0.0f, 0.1f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f},   // oil tube
        {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}};  // gas tube
    static const float SPAWN[CT_N - UGN] = {1, 1.5f, 1.5f, 1.6f, 1.5f, 1.2f, 1.3f, 1.3f, 1.3f, 1.1f, 1.4f, 0.8f, 0.8f, 0.8f, 0.6f, 1, 0.7f, 1,
                                      0.8f, 1.2f, 0.08f, 6, 4, 7, 0.4f, 0.5f, 0.7f, 0.15f, 0.02f};
    CaveHab o{};
    float h = height((float)x, (float)z);
    o.depth = std::max(0.0f, h - y);
    int t = -1;
    if (o.depth >= 30 && geodeAt(*this, x, y, z)) t = CT_GEODE;
    if (t < 0 && o.depth >= 20 && y > YFLOOR + 16) {
        float a, b, r;
        tubeNoise(*this, (float)x, (float)y, (float)z, a, b, r);
        float u = a - 0.5f, v = b - 0.5f, w = TUBE_W * r;
        if (r > 0 && u * u + v * v < w * w) t = tubeKind(*this, x, y, z, o.depth, volcAt(*this, (float)x, (float)z));
    }
    if (t < 0) t = caveThemeAt(*this, x, y, z);
    o.theme = (uint8_t)t;
    bool inf = t == CT_NEST || t == CT_LAIR || t == CT_BLIGHT || t == CT_INFESTED_DEPTHS;
    const UGDef* ug = ugDef(t);
    int ot = t < UG0 ? t : t - UGN;  // (index into the older types' tables)
    o.danger = clampf(0.1f + 0.8f * smoothstepf(0, 3000, o.depth) + (inf ? 0.5f : 0) + (t == CT_LAVA_TUBE || t == CT_SULFUR ? 0.15f : 0), 0, 1.5f);
    o.spawn = (ug ? ug->spawn : SPAWN[ot]) * (inf ? 1 + smoothstepf(300, 2500, o.depth) : 1);  // (infested deep down: still more)
    o.alpha = t == CT_LAIR ? 0.2f + 0.2f * smoothstepf(0, 2500, o.depth) : t == CT_NEST ? 0.08f : t == CT_BLIGHT ? 0.12f : 0.01f * o.danger;
    for (int i = 0; i < CMOB_N; i++) o.fit[i] = ug ? ug->fit[i] : FIT[ot][i];
    if (ug) o.danger = std::min(1.5f, o.danger + 0.1f * (ug->layer - 1));  // (each layer down more dangerous)
    o.fit[CMOB_COLD] *= smoothstepf(900, 300, o.depth);  // (the deep is warm)
    o.fit[CMOB_HEAT] = std::min(1.0f, o.fit[CMOB_HEAT] + 0.6f * smoothstepf(800, 2600, o.depth) * (t == CT_GAS_TUBE || t == CT_BARREN ? 0.1f : 1));
    return o;
}

// The themed decoration of a section's caves, after the rock is cut: floors, walls and ceilings take the cave
// type's blocks, and its plants, fungi, crystals and debris go in the open cells. mk: per cell, 0 not cave, else
// 1 + theme (tubes and geodes already set; plain cave cells get their theme here).
static void caveDecor(const Gen& g, int x0, int y0, int z0, const int* colH, BlockId* out, uint8_t* mk) {
    auto I = [](int x, int ly, int z) { return (ly * CS + z) * CS + x; };
    auto host = [](BlockId b) { return isHostRock(b) || b == B_DIRT || b == B_GRAVEL || b == B_CLAY || b == B_SAND || b == B_COBBLE || b == B_MUD; };
    const uint32_t S = g.seed;
    for (int ly = 0; ly < SH; ly++)
        for (int z = 0; z < CS; z++)
            for (int x = 0; x < CS; x++) {
                uint8_t& m = mk[I(x, ly, z)];
                if (m == 1) m = (uint8_t)(1 + caveThemeAt(g, x0 + x, y0 + ly, z0 + z));
            }
    auto oreFor = [&](int depth, float r) -> BlockId {
        static const BlockId T0[] = {B_COAL_ORE, B_COAL_ORE, B_IRON_ORE, B_COPPER_ORE}, T1[] = {B_IRON_ORE, B_COPPER_ORE, B_TIN_ORE, B_GALENA, B_SILVER_ORE},
                             T2[] = {B_GOLD_ORE, B_SILVER_ORE, B_MAGNETITE, B_GALENA, B_GARNET}, T3[] = {B_GOLD_ORE, B_URANINITE, B_GARNET, B_MAGNETITE, B_GOLD_ORE};
        if (depth < 300) return T0[(int)(r * 4) & 3];
        const BlockId* t = depth < 900 ? T1 : depth < 1800 ? T2 : T3;
        return t[std::min(4, (int)(r * 5))];
    };
    for (int ly = 0; ly < SH; ly++)
        for (int z = 0; z < CS; z++)
            for (int x = 0; x < CS; x++) {
                int i = I(x, ly, z);
                if (!mk[i]) continue;
                int t = mk[i] - 1, wx = x0 + x, y = y0 + ly, wz = z0 + z, depth = colH[z * CS + x] - y;
                BlockId& c = out[i];
                auto R = [&](int px, int py, int pz, uint32_t k) { return rnd3(px, py, pz, S + k); };
                // the cave's water first
                if (c == B_WATER) {
                    bool airUp = ly + 1 < SH && out[I(x, ly + 1, z)] == B_AIR;
                    if (t == Gen::CT_FROZEN && airUp) c = B_ICE;
                    else if (t == Gen::CT_GLACIER && airUp && vnoise3(wx / 14.0f, y / 10.0f, wz / 14.0f, S + 2401) > 0.35f) c = B_ICE;  // (meltwater runs open in channels)
                    else if (t == Gen::CT_FROST && airUp && rnd3(wx, y, wz, S + 2402) < 0.7f) c = B_ICE;
                    else if (t == Gen::CT_SULFUR) c = B_ACID;
                    else if (t == Gen::CT_BARREN) c = B_AIR;
                    else if (const UGDef* u = ugDef(t)) { if (u->liq) c = u->liq; }
                    if (c != B_AIR) continue;
                }
                if (c != B_AIR) continue;
                // the shell: floor, ceiling and walls
                auto shell = [&](int sx, int sly, int sz, int role) {  // role 0 floor, 1 ceiling, 2 wall
                    if (sx < 0 || sx >= CS || sz < 0 || sz >= CS || sly < 0 || sly >= SH) return;
                    BlockId& b = out[I(sx, sly, sz)];
                    if (!host(b)) return;
                    int py = y0 + sly, px = x0 + sx, pz = z0 + sz;
                    float r = R(px, py, pz, 2410 + role);
                    switch (t) {
                        case Gen::CT_MOSS: if (r < (role == 0 ? 0.92f : role == 2 ? 0.45f : 0.25f)) b = B_MOSS; break;
                        case Gen::CT_ROOT: if (role == 0) b = r < 0.5f ? B_DIRT : r < 0.75f ? B_MOSS : b; else if (r < 0.25f) b = B_DIRT; break;
                        case Gen::CT_VINE: if (r < (role == 0 ? 0.6f : 0.5f)) b = B_MOSS; else if (role == 0 && r < 0.85f) b = B_LUSH_GRASS; break;
                        case Gen::CT_GLOWPLANT: if (r < (role == 1 ? 0.3f : 0.5f)) b = B_GLOW_MOSS; else if (r < 0.7f) b = B_MOSS; break;
                        case Gen::CT_LICHEN: if (r < (role == 2 ? 0.6f : 0.3f)) b = B_LICHEN; else if (role == 0 && r < 0.45f) b = B_GRAVEL; break;
                        case Gen::CT_GIANT_MUSH: case Gen::CT_MYCELIUM: if (r < (role == 0 ? 0.93f : role == 2 ? 0.3f : 0.1f)) b = B_MYCELIUM; break;
                        case Gen::CT_GLOWFUNGUS: if (role == 0 && r < 0.65f) b = B_MYCELIUM; else if (r < 0.12f) b = B_GLOW_MOSS; break;
                        case Gen::CT_SPORE: if (role == 0) b = r < 0.5f ? B_MYCELIUM : r < 0.7f ? B_DIRT : b; break;
                        case Gen::CT_ROT: if (role == 0) b = r < 0.35f ? B_MUD : r < 0.6f ? B_PEAT : r < 0.85f ? B_MYCELIUM : r < 0.88f ? B_LOG : b;
                                          else if (r < 0.2f) b = B_MUD; break;
                        case Gen::CT_GLACIER: b = role == 0 ? (r < 0.6f ? B_PACKED_ICE : B_ICE) : r < 0.75f ? B_BLUE_ICE : B_PACKED_ICE; break;
                        case Gen::CT_FROST: if (role == 0 && r < 0.4f) b = B_SNOW; else if (r < 0.25f) b = B_ICE; break;
                        case Gen::CT_FROZEN: if (r < (role == 0 ? 0.8f : 0.5f)) b = B_PERMAFROST; break;
                        case Gen::CT_SULFUR: if (r < 0.5f) b = B_SULFUR; break;
                        case Gen::CT_DRIP: if (r < (role == 0 ? 0.45f : 0.25f)) b = B_DRIPSTONE; else if (r < 0.55f) b = B_CALCITE; break;
                        case Gen::CT_SALT: if (r < 0.5f) b = B_HALITE; else if (r < 0.75f && role == 0) b = B_SALT; break;
                        case Gen::CT_FOSSIL: if (r < (role == 2 ? 0.14f : 0.06f)) b = B_FOSSIL; break;
                        case Gen::CT_SHARD: if (r < 0.14f) b = B_CLEAR_QUARTZ; else if (r < 0.19f) b = B_AMETHYST; break;
                        case Gen::CT_RICH: if (r < (role == 2 ? 0.3f : 0.15f)) b = oreFor(colH[sz * CS + sx] - py, R(px, py, pz, 2420)); break;
                        case Gen::CT_BARREN: if (role == 0 && r < 0.3f) b = B_GRAVEL; break;
                        case Gen::CT_NEST: if (r < (role == 0 ? 0.2f : 0.3f)) b = B_RESIN; break;
                        case Gen::CT_LAIR: if (role == 0 && r < 0.4f) b = r < 0.2f ? B_DIRT : B_GRAVEL; break;
                        case Gen::CT_BLIGHT: if (r < 0.6f) b = B_BLIGHT; break;
                        case Gen::CT_LAVA_TUBE: b = r < 0.8f ? B_BASALT : B_OBSIDIAN; break;
                        case Gen::CT_OIL_TUBE: if (r < 0.6f) b = B_OIL_SAND; break;
                        default:
                            if (const UGDef* u = ugDef(t)) {
                                BlockId nb = role == 0 ? u->fl : role == 1 ? u->ce : u->wl;
                                float p = role == 0 ? u->pf : role == 1 ? u->pc : u->pw;
                                if (nb && r < p) b = nb == ORE_B ? oreFor(colH[sz * CS + sx] - py, R(px, py, pz, 2420)) : nb;
                            }
                            break;
                    }
                };
                shell(x, ly - 1, z, 0);
                shell(x, ly + 1, z, 1);
                shell(x - 1, ly, z, 2); shell(x + 1, ly, z, 2); shell(x, ly, z - 1, 2); shell(x, ly, z + 1, 2);
                (void)depth;
            }
    // what grows and lies in the open cells (after the shell, so it stands on the new floors)
    for (int ly = 0; ly < SH; ly++)
        for (int z = 0; z < CS; z++)
            for (int x = 0; x < CS; x++) {
                int i = I(x, ly, z);
                if (!mk[i] || out[i] != B_AIR) continue;
                int t = mk[i] - 1, wx = x0 + x, y = y0 + ly, wz = z0 + z;
                BlockId below = ly > 0 ? out[I(x, ly - 1, z)] : B_AIR, above = ly + 1 < SH ? out[I(x, ly + 1, z)] : B_AIR;
                bool floor = solidBlock(below), ceil = solidBlock(above);
                bool wall = false;
                if (x > 0 && solidBlock(out[I(x - 1, ly, z)])) wall = true;
                if (x + 1 < CS && solidBlock(out[I(x + 1, ly, z)])) wall = true;
                if (z > 0 && solidBlock(out[I(x, ly, z - 1)])) wall = true;
                if (z + 1 < CS && solidBlock(out[I(x, ly, z + 1)])) wall = true;
                float r = rnd3(wx, y, wz, S + 2430);
                BlockId put = 0;
                int hang = 0;  // (a hanging plant: how far down it trails)
                switch (t) {
                    case Gen::CT_MOSS: if (ceil && r < 0.04f) { put = B_CAVE_VINES; hang = 2; } else if (floor && r < 0.1f) put = B_BLIND_FERN; break;
                    case Gen::CT_ROOT: if (ceil && r < 0.3f) { put = B_HANGING_ROOTS; hang = 3; } else if (floor && r < 0.36f) put = B_FALLEN_STICKS; else if (floor && r < 0.4f) put = B_ROOT_NODULES; break;
                    case Gen::CT_VINE: if (ceil && r < 0.32f) { put = B_CAVE_VINES; hang = 6; } else if (floor && r < 0.5f) put = r < 0.42f ? B_TALLGRASS : B_BLIND_FERN; break;
                    case Gen::CT_GLOWPLANT: if (ceil && r < 0.14f) { put = B_CAVE_VINES; hang = 4; } else if (floor && r < 0.22f) put = r < 0.17f ? B_GLOWCAP : B_GLOW_FERN; else if (floor && r < 0.3f) put = B_GLOW_LICHEN; break;
                    case Gen::CT_LICHEN: if (floor && r < 0.05f) put = B_LOOSE_STONES; else if (floor && r < 0.12f) put = B_GLOW_LICHEN; break;
                    case Gen::CT_MYCELIUM: if (floor && r < 0.12f) put = B_MUSHROOMS; break;
                    case Gen::CT_GIANT_MUSH: if (floor && r < 0.08f) put = B_MUSHROOMS; break;
                    case Gen::CT_GLOWFUNGUS: if (floor && r < 0.2f) put = B_GLOWCAP; else if (ceil && r < 0.24f) put = B_GLOWCAP; break;
                    case Gen::CT_SPORE: if (floor && r < 0.16f) put = B_PUFFBALL; else if (floor && r < 0.2f) put = B_MUSHROOMS; break;
                    case Gen::CT_ROT: if (floor && r < 0.14f) put = B_MUSHROOMS; else if (wall && r < 0.2f) put = B_MUSHROOMS; break;
                    case Gen::CT_GLACIER: if (ceil && r < 0.08f) put = B_ICICLE; break;
                    case Gen::CT_FROST: if (ceil && r < 0.22f) put = B_ICICLE; else if ((floor || wall) && r < 0.3f) put = B_FROST_CRYSTAL; break;
                    case Gen::CT_FROZEN: if (ceil && r < 0.05f) put = B_ICICLE; break;
                    case Gen::CT_SULFUR: if (floor && r < 0.08f) put = B_SULFUR_CRYSTAL; break;
                    case Gen::CT_DRIP: if ((ceil || floor) && r < 0.15f) put = B_STALACTITE; break;
                    case Gen::CT_SALT: if (floor && r < 0.04f) put = B_CRYSTAL_SHARD; break;
                    case Gen::CT_FOSSIL: if (floor && r < 0.02f) put = B_BONES; break;
                    case Gen::CT_SHARD: if ((floor || ceil) && r < 0.14f) put = B_CRYSTAL_SHARD; else if (floor && r < 0.19f) put = B_CRYSTAL_FLOWER; break;
                    case Gen::CT_NEST: if ((wall || ceil) && r < 0.18f) put = B_WEB; else if (floor && r < 0.26f) put = B_EGGS; break;
                    case Gen::CT_LAIR: if (floor && r < 0.12f) put = B_BONES; else if (wall && r < 0.14f) put = B_WEB; break;
                    case Gen::CT_BLIGHT: if (floor && r < 0.05f) put = B_BONES; else if ((wall || ceil) && r < 0.09f) put = B_WEB; else if (floor && r < 0.13f) put = B_GLOWCAP; break;
                    case Gen::CT_LAVA_TUBE: if (floor && vnoise3(wx / 30.0f, y / 30.0f, wz / 30.0f, S + 2440) > 0.45f) put = lavaAt(S, wx, y, wz); break;  // (a lava river along the floor)
                    default:
                        if (const UGDef* u = ugDef(t)) {
                            if (floor && u->lava > 0 && vnoise3(wx / 22.0f, y / 22.0f, wz / 22.0f, S + 2441) > 0.72f - 0.5f * u->lava) put = lavaAt(S, wx, y, wz);  // (lava pools: the light down there)
                            else if (floor && u->fput && r < u->pfp) put = u->fput;
                            else if (ceil && u->cput && r < u->pcp) { put = u->cput; hang = u->hang; }
                        }
                        break;
                }
                if (!put) continue;
                {   // the cave mushrooms by kind: deeper down, the glowing and the strange
                    const int depth = -y;
                    if (put == B_MUSHROOMS) {
                        float v = vnoise3(wx / 9.0f, y / 9.0f, wz / 9.0f, S + 2460);
                        put = depth > 1300 ? (v < 0.5f ? B_DEEP_PURPLECAP : B_BLUE_GLOWCAP) : v < 0.22f ? B_INKCAP : v < 0.4f ? B_GHOST_FUNGUS : v < 0.55f ? B_BUTTON_MUSHROOM : v < 0.7f ? B_OYSTER_MUSHROOM : B_MUSHROOMS;
                    } else if (put == B_GLOWCAP && depth > 600 && rnd3(wx, y, wz, S + 2461) < 0.4f) put = B_BLUE_GLOWCAP;
                    else if (put == B_PUFFBALL && rnd3(wx, y, wz, S + 2462) < 0.3f) put = B_MOREL;
                }
                out[i] = put;
                for (int k = 1; k <= hang && ly - k >= 0; k++) {  // trailing down, uneven lengths
                    if (rnd3(wx, y - k, wz, S + 2431) < 0.25f) break;
                    BlockId& d = out[I(x, ly - k, z)];
                    if (d != B_AIR || !mk[I(x, ly - k, z)]) break;
                    if (ly - k > 0 && solidBlock(out[I(x, ly - k - 1, z)])) break;  // (not to the floor)
                    d = put;
                }
            }
    // giant mushrooms: stems from the floor with a broad cap, where the cave is tall enough (inside the section)
    for (int ly = 1; ly < SH - 8; ly++)
        for (int z = 3; z < CS - 3; z++)
            for (int x = 3; x < CS - 3; x++) {
                int i = I(x, ly, z);
                if ((mk[i] != 1 + Gen::CT_GIANT_MUSH && !(ugDef(mk[i] - 1) && ugDef(mk[i] - 1)->giant)) || (out[i] != B_AIR && out[i] != B_MUSHROOMS) || !solidBlock(out[I(x, ly - 1, z)])) continue;
                int wx = x0 + x, y = y0 + ly, wz = z0 + z;
                if (rnd3(wx, y, wz, S + 2450) > 0.035f) continue;
                int H = 4 + (int)(rnd3(wx, y, wz, S + 2451) * 6);
                if (ly + H + 1 >= SH) continue;
                bool room = true;
                for (int k = 0; k <= H + 1 && room; k++) { BlockId b = out[I(x, ly + k, z)]; room = b == B_AIR || b == B_MUSHROOMS || b == B_GLOWCAP; }
                if (!room) continue;
                for (int k = 0; k < H; k++) out[I(x, ly + k, z)] = B_MUSH_STEM;
                float cr = rnd3(wx, y, wz, S + 2452);
                BlockId cap = y < -900 ? (cr < 0.4f ? B_MUSH_CAP_BLUE : cr < 0.75f ? B_MUSH_CAP_PURPLE : B_MUSH_CAP_RED) : cr < 0.42f ? B_MUSH_CAP_RED : cr < 0.84f ? B_MUSH_CAP_BROWN : B_MUSH_CAP_WHITE;
                int Rc = 2 + (rnd3(wx, y, wz, S + 2453) < 0.5f);
                for (int dz = -Rc; dz <= Rc; dz++)
                    for (int dx = -Rc; dx <= Rc; dx++) {
                        int d2 = dx * dx + dz * dz;
                        if (d2 > Rc * Rc + 1) continue;
                        BlockId& top = out[I(x + dx, ly + H, z + dz)];
                        if (top == B_AIR || top == B_MUSHROOMS) top = cap;
                        if (d2 >= Rc * Rc - 1) { BlockId& rim = out[I(x + dx, ly + H - 1, z + dz)]; if (rim == B_AIR) rim = cap; }  // (the drooping rim)
                    }
            }
    // gas: sour gas under the roof of sulfur caves and vents, firedamp in coal galleries, gas pockets full
    for (int ly = 0; ly < SH - 1; ly++)
        for (int z = 0; z < CS; z++)
            for (int x = 0; x < CS; x++) {
                int i = I(x, ly, z);
                if (!mk[i] || out[i] != B_AIR) continue;
                const UGDef* u = ugDef(mk[i] - 1);
                if (mk[i] != 1 + Gen::CT_SULFUR && !(u && u->gasMode)) continue;
                if (u && u->gasMode == 2) { out[i] = u->gas; continue; }  // (a sealed pocket full of it)
                bool near = false;  // (within three of the roof)
                for (int k = 1; k <= 3 && ly + k < SH && !near; k++) near = solidBlock(out[I(x, ly + k, z)]);
                if (near && rnd3(x0 + x, y0 + ly, z0 + z, S + 2460) < 0.85f) out[i] = u ? u->gas : B_SOUR_GAS;
            }
}

// What fill works out per column (the same for every section of a chunk), kept for the last few chunks so the
// next sections down the same columns don't redo it.
struct FillCol {
    RockColumn rc; RockBands rbs; ColFaults cfl; OreCol oc; Crater crt;
    float crq, wtOff, vv, vTilt; int coneBase, lavaY, wthick; uint8_t wk; bool clim; uint8_t stripes;  // stripes: 1 rainbow hills, 2 banded badlands
};
struct FillPre { int cx, cz; uint32_t key; bool used; FillCol col[CS * CS]; };
void Gen::fill(const Chunk& c, int s, Section& out) const {
    int y0 = secY0(s), y1 = y0 + SH - 1;
    bool decoHere = false;
    for (auto& d : c.deco) if (d.y >= y0 && d.y <= y1) { decoHere = true; break; }
    out.b.clear();
    if (!decoHere) {
        if (y0 > c.maxTop) { out.uniform = B_AIR; return; }
    }
    int x0 = c.cx * CS, z0 = c.cz * CS;
    int maxG = c.minGround;
    for (auto& k : c.col) maxG = std::max(maxG, (int)k.ground);
    // deep caverns reach this section? (from 120 under the ground to near the bedrock)
    static thread_local DeepField df;
    bool deep = y0 <= maxG - 120 && y1 > YFLOOR + 16;
    if (deep) { df.build(*this, x0, y0, z0, (float)(c.minGround - y1), (float)(maxG - y0)); deep = df.any; }
    // lava: molten rock through everything under the top few dozen blocks
    static thread_local LavaField lf;
    bool lava = y0 <= maxG - 24 && y1 > YFLOOR;
    const LavaTable& ltab = lavaTable(*this);
    if (lava) {
        lf.build(*this, x0, y0, z0);
        float smax = (0.05f * std::max(0, -y0) / 500.0f + 0.031f) * LAVA_CAL;  // (the most share anywhere in this section)
        lava = lf.maxv() > ltab.cut(std::min(0.6f, smax));
    }
    // magma pockets (and geyser pipes) reaching this section
    Magma mg[6];
    int nmg = magmaNear(*this, (float)x0, (float)z0, (float)(x0 + CS), (float)(z0 + CS), mg, 6), nm = 0;
    for (int i = 0; i < nmg; i++)
        if (mg[i].cy - mg[i].ry * 1.5f - 6 <= y1 && mg[i].surf + 8 >= y0) mg[nm++] = mg[i];
    // cave-in shafts reaching this section: per column, how far from the axis (in shaft radii) and how deep it goes
    CaveIn cis[4];
    int ncis = 0;
    float ciDist[CS][CS]; int ciBot[CS][CS]; uint8_t ciIdx[CS][CS];
    {
        CaveIn tmp[4];
        int n = caveInNear(*this, (float)x0, (float)z0, (float)(x0 + CS), (float)(z0 + CS), tmp, 4);
        for (int i = 0; i < n; i++)
            if (tmp[i].yb <= y1 && tmp[i].surf + 40 >= y0) cis[ncis++] = tmp[i];
        if (ncis) for (int z = 0; z < CS; z++) for (int x = 0; x < CS; x++) {
            ciDist[z][x] = 99; ciBot[z][x] = 0;
            for (int i = 0; i < ncis; i++) {
                float d = caveInD(*this, cis[i], x0 + x + 0.5f, z0 + z + 0.5f);
                if (d < ciDist[z][x]) { ciDist[z][x] = d; ciBot[z][x] = cis[i].yb; ciIdx[z][x] = (uint8_t)i; }
            }
        }
    }
    // deposit bodies reaching this section
    DepBody dbs[32];
    int ndbs = depNear(*this, (float)x0, (float)z0, (float)(x0 + CS), (float)(z0 + CS), y0, y1, dbs, 32);
    // tubes and geodes reaching this section
    static thread_local TubeField tf;
    bool tubes = y0 <= maxG - 20 && y1 > YFLOOR + 16;
    if (tubes) { tf.build(*this, x0, y0, z0); tubes = tf.any; }
    bool geo = y0 <= maxG - 30 && geodesIn(*this, x0, y0, z0);
    ShapeSite shs[4];  // cave shapes reaching this section
    int nshs = y0 <= maxG + 2 ? shapeNear(*this, x0, y0, z0, x0 + CS - 1, y1, z0 + CS - 1, shs, 4) : 0;
    bool urv = false;  // underground rivers on this section's level?
    if (y0 <= maxG - 30) {
        for (int gz = fdiv(z0, 64); gz <= fdiv(z0 + CS, 64) + 1 && !urv; gz++)
            for (int gx = fdiv(x0, 64); gx <= fdiv(x0 + CS, 64) + 1 && !urv; gx++) {
                float l = riverNode(*this, gx, gz).lvl;
                if (l + 8 >= y0 && l - 5 <= y1) urv = true;
            }
    }
    Mega mgc[2];
    int nmgc = y0 <= maxG - 300 ? megaNear(*this, x0, y0, z0, x0 + CS, y1, z0 + CS, mgc) : 0;
    KPipe kp[6];
    int nkp = y0 <= maxG - 6 ? kimbNear(*this, x0, z0, x0 + CS, z0 + CS, kp, 6) : 0;
    Pluton plu[4];
    int nplu = y0 <= maxG - 40 ? plutonsNear(*this, x0, y0, z0, x0 + CS, y1, z0 + CS, plu, 4) : 0;
    // salt domes, crystal caves and natural reactors reaching this section
    SaltDome sdm[2]; int nsdm = 0;
    if (y0 <= maxG) for (int j = fdiv(z0, 2400) - 1; j <= fdiv(z0 + CS, 2400) + 1; j++) for (int i = fdiv(x0, 2400) - 1; i <= fdiv(x0 + CS, 2400) + 1; i++) {
        SaltDome d = saltDomeCell(*this, i, j);
        if (!d.on || nsdm >= 2) continue;
        float m = d.R * 1.6f + 12;
        if (d.x + m * 1.6f < x0 || d.x - m * 1.6f > x0 + CS || d.z + m * 1.6f < z0 || d.z - m * 1.6f > z0 + CS || y0 > d.top + 14 || y1 < d.top - 1400) continue;
        sdm[nsdm++] = d;
    }
    const CrystalCave* xcv = nullptr;
    {
        const CrystalCave& c = crystalCell(*this, fdiv(x0 + 8, 3000), fdiv(z0 + 8, 3000));
        if (c.on && std::fabs(x0 + 8 - c.x) < c.R * 1.2f + 12 && std::fabs(z0 + 8 - c.z) < c.R * 1.2f + 12 && y1 > c.y - c.Ry * 1.2f && y0 < c.y + c.Ry * 1.2f) xcv = &c;
    }
    Reactor rx = reactorCell(*this, fdiv(x0 + 8, 9000), fdiv(z0 + 8, 9000));
    bool rxh = rx.on && std::fabs(x0 + 8 - rx.x) < 24 && std::fabs(z0 + 8 - rx.z) < 24 && y1 > rx.y - 8 && y0 < rx.y + 8;
    if (!decoHere && !deep && !lava && !tubes && !geo && !nshs && !nplu && !nkp && !nmgc && !urv && !nm && !ncis && !ndbs && !nsdm && !xcv && !rxh && y1 < c.minGround - CAVE_DEPTH - 72 && y0 > YFLOOR && !podsIn(*this, x0, y0, z0, c.minGround, maxG) && !lumpsIn(*this, x0, y0, z0)) {
        BlockId u = uniformBand(*this, c, x0, z0, y0, y1);  // the deep basement: one rock all through
        if (u) { out.uniform = u; return; }
    }
    out.b.resize(CS * SH * CS);
    static thread_local uint8_t mk[CS * SH * CS];  // (cave cells, for the themed decoration)
    std::memset(mk, 0, sizeof mk);
    bool anyMark = false;
    int colH[CS * CS];
    for (int i = 0; i < CS * CS; i++) colH[i] = c.col[i].ground;
    // caves reach this section at all?
    bool caves = y1 >= c.minGround - CAVE_DEPTH && y0 <= maxG - 6;
    static thread_local CaveField cf;
    if (caves) cf.build(*this, x0, y0, z0);
    // caves dug in by erosion (mountainsides, sea caves and crevices) reaching this section
    EroSite eb[12]; int neb = 0;
    {
        EroSite tmp[12];
        int n = eroNear(*this, (float)x0, (float)z0, (float)(x0 + CS), (float)(z0 + CS), tmp, 12);
        for (int i = 0; i < n; i++) {
            const Bore& b = tmp[i].b;
            if (!tmp[i].bore || b.y - 4 > y1 || b.y + b.rh + b.len * 0.06f + 4 < y0) continue;
            float ex = b.x + b.ux * b.len, ez = b.z + b.uz * b.len, m = b.rw * 2.5f + 8;
            if (std::max(b.x, ex) + m < x0 || std::min(b.x, ex) - m > x0 + CS || std::max(b.z, ez) + m < z0 || std::min(b.z, ez) - m > z0 + CS) continue;
            eb[neb++] = tmp[i];
        }
    }
    // copper stockworks under this section
    CuBody cub[4];
    int ncub = cuNear(*this, (float)x0, (float)z0, (float)(x0 + CS), (float)(z0 + CS), cub, 4);
    // a volcano here: its cone is built of lava and ash beds, with obsidian masses in and under it
    Cone vc{}; float vcd = 0;
    bool vcNear = coneNear(*this, x0 + CS * 0.5f, z0 + CS * 0.5f, vc, vcd) && vcd < vc.r * 1.2f + CS;
    static thread_local std::unique_ptr<FillPre[]> pres;
    static thread_local int preNext = 0;
    if (!pres) pres.reset(new FillPre[4]());
    FillPre* pre = nullptr;
    for (int i = 0; i < 4; i++) if (pres[i].used && pres[i].cx == c.cx && pres[i].cz == c.cz && pres[i].key == key()) pre = &pres[i];
    if (!pre) {
        pre = &pres[preNext]; preNext = (preNext + 1) & 3;
        pre->cx = c.cx; pre->cz = c.cz; pre->key = key(); pre->used = true;
        for (int z = 0; z < CS; z++)
            for (int x = 0; x < CS; x++) {
                FillCol& P = pre->col[z * CS + x];
                int h = c.col[z * CS + x].ground, wx = x0 + x, wz = z0 + z;
                P.rc = rockColumn(*this, wx, wz);
                rockBands(*this, wx, wz, h, P.rbs);
                colFaults(*this, wx, wz, P.cfl);
                P.oc = oreCol(*this, wx, wz, cub, ncub);
                P.crq = 9; P.crt = craterAt(*this, (float)wx, (float)wz, P.crq);
                P.wtOff = (fbm(wx / 500.0f, wz / 500.0f, seed + 701, 2) - 0.5f) * 80;
                float vv = P.vv = volcAt(*this, (float)wx, (float)wz);
                P.coneBase = vcNear ? h - (int)coneAt(*this, (float)wx, (float)wz) : YMAX;
                P.vTilt = vcNear ? (fbm(wx / 60.0f, wz / 60.0f, seed + 661, 2) - 0.5f) * 30 : 0;
                int lavaY = vv < 0.3f ? YFLOOR : YFLOOR + 40 + (int)(smoothstepf(0.3f, 0.85f, vv) * 1400) / 8 * 8;  // (volcanic country: lava pools much higher)
                if (vv > 0.6f) lavaY = std::max(lavaY, (int)lerpf((float)lavaY, (float)(h - CAVE_DEPTH + (int)(std::max(0.0f, vv - 0.7f) / 0.3f * 110)), smoothstepf(0.6f, 0.85f, vv)) / 8 * 8);  // (rising smoothly toward the surface, no step)
                P.lavaY = lavaY;
                P.clim = false; P.wk = 0; P.wthick = 0;
                { int bb = biome((float)wx, (float)wz, (float)h); P.stripes = bb == BI_RAINBOW_HILLS ? 1 : (bb == BI_DESERT_BADLANDS || bb == BI_BADLANDS) ? 2 : 0; }
            }
    }
    for (int z = 0; z < CS; z++)
        for (int x = 0; x < CS; x++) {
            const Chunk::Col& k = c.col[z * CS + x];
            int h = k.ground;
            int wx = x0 + x, wz = z0 + z;
            FillCol& P = pre->col[z * CS + x];
            const RockColumn& rc = P.rc;
            const RockBands& rbs = P.rbs;
            const ColFaults& cfl = P.cfl;
            // the weathered zone under the soil (by climate and age): laterite and kaolin in the old wet tropics,
            // a caliche hardpan in hot dry country, permafrost in the cold, broken regolith elsewhere
            int wthick = 0; uint8_t wk = 0;
            if (y1 >= h - 40 && y0 <= h && k.water < h && P.clim) { wk = P.wk; wthick = P.wthick; }
            else if (y1 >= h - 40 && y0 <= h && k.water < h) {
                float T, M;
                climateAt(*this, (float)wx, (float)wz, (float)std::max(h, (int)SEA), T, M);
                float age = ageAt(*this, (float)wx, (float)wz);
                if (T > 0.68f && M > 0.55f) { wk = 1; wthick = 3 + (int)(12 * age); }
                else if (T > 0.6f && M < 0.3f) { wk = 2; wthick = 2; }
                else if (T < 0.14f) { wk = 3; wthick = 6 + (int)(10 * (0.14f - T) / 0.14f); }
                else if (T > 0.5f && M > 0.4f && age > 0.6f) { wk = 5; wthick = 4 + (int)(12 * (age - 0.6f) / 0.4f); }  // (old warm land: rock rotted soft in place)
                else { wk = 4; wthick = 1 + (int)(4 * age); }
                P.clim = true; P.wk = wk; P.wthick = wthick;
            }
            URiver urc = urv ? uriverAt(*this, wx, wz, h) : URiver{0, 1, false};
            float crq = P.crq; const Crater& crt = P.crt;
            BlockId smk = 0; int smH = k.water - h > 25 && y1 > h ? smokerAt(*this, wx, wz, smk) : 0;
            const OreCol& oc = P.oc;
            DepBody cdb[8]; int ncdb = 0;  // (the bodies whose reach covers this column)
            for (int i = 0; i < ndbs && ncdb < 8; i++) {
                float m = depReach(dbs[i]);
                if (std::fabs(wx + 0.5f - dbs[i].x) < m && std::fabs(wz + 0.5f - dbs[i].z) < m) cdb[ncdb++] = dbs[i];
            }
            bool wet = k.water >= h;
            bool cliff = h - k.lowN >= 4 && !wet;  // a steep side: undercuts and overhangs
            // (only into the face itself: below the lowest side neighbour's ground, so a pocket always has rock behind and
            // above it; pockets spreading under whole ledges cut slabs loose, floating, on karst towers and mesa walls)
            int sideLow = h;
            if (cliff) {
                if (x == 0 || z == 0 || x == CS - 1 || z == CS - 1) cliff = false;
                else sideLow = std::min(std::min(c.col[z * CS + x - 1].ground, c.col[z * CS + x + 1].ground), std::min(c.col[(z - 1) * CS + x].ground, c.col[(z + 1) * CS + x].ground));
            }
            float wtOff = P.wtOff;
            bool floorWet = true;  // (the block under this one holds water up: rock or water)
            // underground lava: cave floors below this level hold lava; it lies deep in quiet country and
            // rises toward the surface where volcanism is high
            float vv = P.vv;
            int coneBase = P.coneBase;
            float vTilt = P.vTilt;
            int lavaY = P.lavaY;
            float sdBot[2];  // (each salt dome's ragged root, here)
            for (int i = 0; i < nsdm; i++) sdBot[i] = sdm[i].top - 900 - 300 * vnoise(wx / 40.0f, wz / 40.0f, seed + 3586);
            for (int ly = 0; ly < SH; ly++) {
                int y = y0 + ly;
                BlockId b;
                if (y <= YFLOOR) b = B_BEDROCK;
                else if (y <= h) {
                    int depth = h - y;
                    if (depth == 0) b = k.top;
                    else if (depth < k.soil) b = k.sub;
                    else {
                        // (the named rock of the provinces is the skin over the deep bands)
                        float fnear;
                        int ys = y + faultShift(cfl, y, fnear);  // (the bands as faulting moved them)
                        int bj = bandAt(*this, rbs, wx, ys, wz);
                        bool deepRock = bj > 0;
                        b = deepRock ? bandRock(*this, rbs, bj, rc, wx, ys, wz) : rockIn(rc, ys);
                        BlockId lb = lumpAt(*this, wx, y, wz, depth, bj, b);
                        b = lb != b ? lb : oreAt(*this, rc, oc, wx, y, wz, depth, b);
                        if (nplu) b = plutonAt(*this, plu, nplu, wx, y, wz, b);
                        if (nkp) b = kimbAt(*this, kp, nkp, wx, y, wz, depth, b);
                        if (cfl.n && depth > 8) if (BlockId ob = ophioliteAt(cfl, y, wx, wz, seed + 3581)) b = ob;
                        if (depth > 3) b = gemAt(*this, wx, y, wz, depth, b);
                        for (int i = 0; i < nsdm; i++) {  // a salt dome: rock salt, its cap rock, oil on its flanks
                            const SaltDome& d = sdm[i];
                            if (y > d.top + 12 || y < sdBot[i]) continue;  // (rooted in the mother salt bed 1400 down)
                            float rr = d.R * (1 + std::max(0.0f, d.top - y) * 0.0008f) * (0.9f + 0.2f * vnoise3(wx / 20.0f, y / 30.0f, wz / 20.0f, seed + 3582));
                            float dd = std::hypot(wx + 0.5f - d.x, wz + 0.5f - d.z);
                            if (dd < rr) {
                                if (y > d.top) { float c = rnd3(wx, y, wz, seed + 3583); b = c < 0.55f ? B_GYPSUM : c < 0.85f ? B_CALCITE : B_SULFUR; }
                                else b = rnd3(wx, y, wz, seed + 3584) < 0.06f ? B_POTASH : B_HALITE;
                            } else if (dd < rr + 10 && y < d.top - 10 && y > d.top - 300 && isHostRock(b) && vnoise3(wx / 9.0f, y / 7.0f, wz / 9.0f, seed + 3585) > 0.6f) b = B_OIL_SAND;
                        }
                        if (rxh && (b == B_SANDSTONE || b == B_RED_SANDSTONE || isHostRock(b))) {
                            float q = ((wx + 0.5f - rx.x) * (wx + 0.5f - rx.x) + (wz + 0.5f - rx.z) * (wz + 0.5f - rx.z)) / 196.0f + (y + 0.5f - rx.y) * (y + 0.5f - rx.y) / 25.0f;
                            if (q < 1) b = q < 0.45f ? B_REACTOR_ORE : B_URANINITE;
                        }
                        if (crt.on && crq < 1.15f && depth < crt.D * (0.9f - 0.5f * crq)) {  // the shattered ground under a crater
                            float rr = rnd3(wx, y, wz, seed + 2911);
                            if (crq < 0.13f && depth < 26 && depth > 3) b = rr < 0.55f ? B_MAGNETITE : rr < 0.85f ? B_PENTLANDITE : B_NATIVE_COPPER;  // the impactor's iron-nickel
                            else b = rr < 0.35f ? B_GRAVEL : rr < 0.6f ? B_COBBLE : rr < 0.66f ? B_OBSIDIAN : b;
                        }
                        if (fnear < 4 && depth > 6 && fnear < 1.2f + 2.6f * vnoise3(wx / 9.0f, y / 9.0f, wz / 9.0f, seed + 2512)) b = faultGouge(*this, wx, y, wz, depth);
                        if (vcNear && !deepRock) {
                            if (y > coneBase) {  // the cone's own beds: thick lava flows between ash and cinder layers
                                float yy = y + vTilt + (vnoise3(wx / 23.0f, y / 9.0f, wz / 23.0f, seed + 664) - 0.5f) * 5;
                                int L = (int)std::floor(yy / 11.0f);
                                float cut = 0.2f + 0.6f * ((ghash(L, 12, seed + 662) & 255) / 255.0f);  // (beds of uneven thickness)
                                int bed = L * 2 + (yy / 11.0f - L > cut);
                                float t = ((ghash(bed, 11, seed + 662) & 255) / 255.0f);
                                b = t < 0.58f ? B_BASALT : t < 0.84f ? B_TUFF : B_SCORIA;
                            }
                            if (depth > 3 && std::hypot(wx - vc.x, wz - vc.z) < vc.r * 1.1f &&
                                vnoise3(wx / 9.0f, y / 6.0f, wz / 9.0f, seed + 663) > 0.84f) b = B_OBSIDIAN;  // obsidian masses
                        }
                    }
                    if (wthick && depth >= k.soil && depth < k.soil + wthick && isHostRock(b)) {
                        float r = rnd3(wx, y, wz, seed + 3201);
                        b = wk == 1 ? (depth > k.soil + wthick / 2 ? (r < 0.85f ? B_SAPROLITE : b) : r < 0.6f ? B_LATERITE : r < 0.85f ? B_KAOLIN : b) : wk == 5 ? (r < 0.85f ? B_SAPROLITE : B_KAOLIN) : wk == 2 ? B_CALCITE : wk == 3 ? (depth < k.soil + 2 || r < 0.7f ? B_PERMAFROST : b) : (r < 0.45f ? B_REGOLITH : r < 0.55f ? B_GRAVEL : b);
                    } else if (wk == 3 && depth < k.soil && (b == B_DIRT || b == B_GRAVEL || b == B_SAND)) b = B_PERMAFROST;  // (frozen subsoil)
                    // aquifers: in the strata, sandstone beds at a water table are porous and soaked (sand and water)
                    if (b == B_SANDSTONE && depth > 12 && depth < 400 && inWaterTable(*this, wx, y, wz, wtOff) && rnd3(wx, y, wz, seed + 3202) < 0.55f)
                        b = rnd3(wx, y, wz, seed + 3203) < 0.4f ? B_WATER : B_SAND;
                    if (k.clay && depth < k.clay % 10) {
                        int kind = k.clay / 10;
                        b = kind == 1 ? B_FIRECLAY : kind == 2 ? B_TIN_GRAVEL : kind == 3 ? B_MALACHITE : B_CLAY;
                    }
                    // lake beds: varves, thin yearly couplets of pale silt and dark clay laid down on still lake floors
                    if (wet && k.water > SEA + 1 && depth >= 1 && k.water - h >= 3 && depth < 7 && (isHostRock(b) || b == B_DIRT || b == B_MUD))
                        b = (y & 1) ? B_CLAY : B_SILT;
                    // the deep sea floor: turbidites, stacked graded beds (sand at the base fining up to mud) from undersea flows
                    else if (wet && k.water - h > 60 && depth >= 2 && depth < 28 && isHostRock(b)) {
                        int yy = y + (int)(3 * vnoise(wx / 40.0f, wz / 40.0f, seed + 3221)), bed = fdiv(yy, 4), in = yy - bed * 4;
                        b = (ghash(bed, 5, seed + 3222) & 3) == 0 ? B_SHALE : in == 0 ? B_SANDSTONE : in == 1 ? B_SILT : B_SHALE;
                    }
                    if (ncdb) b = depositAt(*this, cdb, ncdb, wx, y, wz, depth, b);
                    bool cave = false;
                    // overhangs: on a steep side, the rock above the open ground next to it is undercut in places
                    if (cliff && depth >= 2 && y > sideLow && vnoise3(wx / 10.0f, y / 5.0f, wz / 10.0f, seed + 601) > 0.64f) b = B_AIR;
                    // caves: from 6 under the ground (14 under water) down to CAVE_DEPTH, thinning with depth
                    if (caves && depth >= (wet ? 14 : 6) && depth <= CAVE_DEPTH) {
                        float fade = std::min(1.0f, (depth - 5) / 12.0f) * std::min(1.0f, (CAVE_DEPTH - depth) / 30.0f);
                        if (cf.open(x, ly, z, fade * (rc.province == 2 ? 1.35f : 1.0f))) cave = true;  // (karst: limestone strata are riddled)
                    }
                    // deep caverns
                    if (deep && !cave && depth >= 120) {
                        float fade = smoothstepf(120, 220, (float)depth) * smoothstepf((float)YFLOOR + 16, (float)YFLOOR + 70, (float)y);
                        if (fade > 0 && df.open(x, ly, z, fade, (float)depth)) cave = true;
                    }
                    if (urc.on && !cave && b != B_BEDROCK) {
                        int rc2 = uriverCut(urc, y);
                        if (rc2) { b = rc2 == 2 ? B_WATER : B_AIR; cave = rc2 == 1; if (rc2 == 2) { mk[(ly * CS + z) * CS + x] = 1; anyMark = true; } }
                    }
                    bool inMega = false;
                    for (int i = 0; i < nmgc && b != B_BEDROCK; i++)
                        if (int mc = megaAt(*this, mgc[i], wx, y, wz)) {
                            b = mc == 2 ? B_WATER : B_AIR; cave = false; inMega = true;
                            mk[(ly * CS + z) * CS + x] = (uint8_t)(1 + mgc[i].theme); anyMark = true;
                        }
                    uint8_t mark = cave ? 1 : 0;
                    // tubes, then geodes, in the solid rock
                    if (!cave && tubes && depth >= 20 && y > YFLOOR + 16 && tf.open(x, ly, z)) {
                        int tk = tubeKind(*this, wx, y, wz, (float)depth, vv);
                        b = tubeFill(*this, tk, wx, y, wz, (float)depth, vv);
                        mark = (uint8_t)(1 + tk);
                    }
                    if (!mark && geo && depth >= 30)
                        if (BlockId gb = geodeAt(*this, wx, y, wz)) { b = gb; if (gb == B_AIR || gb == B_CRYSTAL_SHARD) mark = 1 + CT_GEODE; }
                    bool inXtal = false;
                    if (xcv && depth > 20) if (BlockId cb = crystalAt(*xcv, wx, y, wz)) { b = cb; cave = false; mark = 0; inXtal = true; }
                    if (lava && !inMega && !inXtal && b != B_BEDROCK && !isLiquid(b) && depth >= 24 && CaveField::at(lf.f, x, ly, z) > ltab.cut(lavaShare(*this, wx, wz, depth, y))) { b = lavaAt(seed, wx, y, wz); cave = false; mark = 0; }
                    for (int i = 0; i < nshs && b != B_BEDROCK; i++)
                        if (int sc = shapeAt(*this, shs[i], wx, y, wz, h)) {
                            cave = false;
                            if (sc == 1 || sc == 2) { b = sc == 1 ? B_AIR : B_WATER; mark = (uint8_t)(1 + shs[i].kind); }
                            else { mark = 0; b = sc == 3 ? (rnd3(wx, y, wz, seed + 4301) < 0.6f ? B_COBBLE : B_GRAVEL) : sc == 4 ? B_TRAVERTINE : (solidBlock(b) && !isLiquid(b) ? b : B_COBBLE); }
                            break;
                        }
                    if (cave) {
                        if (y < lavaY && floorWet) { b = lavaAt(seed, wx, y, wz); mark = 0; }
                        else b = depth > 20 && floorWet && inWaterTable(*this, wx, y, wz, wtOff) ? B_WATER : B_AIR;
                    }
                    const BlockId markedB = b;
                    if (ncis && ciDist[z][x] < 5.0f && y >= ciBot[z][x]) {  // a cave-in shaft: wandering, widening like a bell on the way down
                        const CaveIn& q = cis[ciIdx[z][x]];
                        float t = smoothstepf((float)h, (float)ciBot[z][x], (float)y);
                        float sw = q.r * 1.6f * smoothstepf(0.0f, 0.4f, t);  // (the axis drifts once below the lip)
                        float ox = (vnoise(y / 37.0f, q.x * 0.01f, seed + 1723) - 0.5f) * 2 * sw, oz = (vnoise(y / 41.0f, q.z * 0.01f, seed + 1725) - 0.5f) * 2 * sw;
                        float d = ox == 0 && oz == 0 ? ciDist[z][x] : caveInD(*this, q, wx + 0.5f - ox, wz + 0.5f - oz);
                        float wob = (vnoise3(wx / 6.0f, y / 5.0f, wz / 6.0f, seed + 1721) - 0.5f) * 0.5f;
                        float flare = 1.0f + 2.0f * t * t * (0.6f + 0.8f * vnoise(y / 19.0f, q.x * 0.02f, seed + 1727));  // (ledges and bulges)
                        if (d < flare + wob) b = B_AIR;
                    }
                    for (int i = 0; i < neb; i++)
                        if (int bo = boreAt(*this, eb[i].b, wx, y, wz)) {
                            b = bo == 2 ? B_WATER : B_AIR;
                            if (eb[i].b.sea) { mk[(ly * CS + z) * CS + x] = (uint8_t)(1 + CT_SEA_CAVE); anyMark = true; }
                        }
                    if (caves && !wet && depth >= 1 && b != B_BEDROCK && !isLiquid(b) && spiralAt(*this, wx, y, wz)) b = B_AIR;
                    for (int i = 0; i < nm; i++) {
                        const Magma& m = mg[i];
                        float dx = wx + 0.5f - m.x, dz = wz + 0.5f - m.z, dy = (float)(y - m.cy);
                        for (int j = 0; j < m.nGey; j++)  // a geyser's pipe: water down to a basalt plug over the magma
                            if (wx == m.gey[j].x && wz == m.gey[j].z && depth >= 1) {
                                if (y > m.gey[j].pipeLo) b = B_WATER;
                                else if (y > m.gey[j].pipeLo - 3) b = B_BASALT;
                            }
                        // the hydrothermal column over the chamber: hot water rising has laced the rock with veins
                        // (gold, silver, lead-zinc low; fluorite, quartz, sulfur near the top) in a narrowing plume
                        if (dy > 0 && y < m.surf - 3 && isHostRock(b)) {
                            float t = dy / std::max(1.0f, (float)(m.surf - m.cy));
                            float pr = m.r * (1.5f - 0.8f * t) + 3;
                            if (dx * dx + dz * dz < pr * pr && vnoise3(wx / 6.0f, y / 16.0f, wz / 6.0f, seed + 2801) > 0.78f - 0.05f * (1 - t)) {
                                float r = rnd3(wx, y, wz, seed + 2802);
                                b = t < 0.45f ? (r < 0.45f ? B_QUARTZ : r < 0.6f ? B_GALENA : r < 0.74f ? B_SPHALERITE : r < 0.88f ? B_SILVER_ORE : B_GOLD_ORE)
                                              : (r < 0.4f ? B_QUARTZ : r < 0.65f ? B_FLUORITE : r < 0.85f ? B_SULFUR : B_GOLD_ORE);
                            }
                        }
                        float rh = m.r * 1.6f + 4, rv = m.ry * 1.6f + 4;
                        {   // the hot rind round the chamber
                            float q2 = (dx * dx + dz * dz) / (m.r * m.r) + dy * dy / (m.ry * m.ry);
                            if (q2 > 2.25f && q2 < 4.8f && isHostRock(b) && rnd3(wx, y, wz, seed + 2803) < 0.35f + 0.3f * vnoise3(wx / 7.0f, y / 7.0f, wz / 7.0f, seed + 2804)) b = B_HOT_ROCK;
                        }
                        if (std::fabs(dx) > rh || std::fabs(dz) > rh || std::fabs(dy) > rv) continue;
                        float w = 0.78f + 0.44f * vnoise3(wx / 16.0f, y / 10.0f, wz / 16.0f, seed + 1333);
                        float q = (dx * dx + dz * dz) / (m.r * m.r * w * w) + dy * dy / (m.ry * m.ry * w);
                        if (q < 1) b = y <= m.lava ? lavaAt(seed, wx, y, wz) : B_AIR;  // the chamber: a lava lake under a dome
                        else if (q < 1.5f && (y <= m.lava + 1 || b != B_AIR))
                            b = std::abs(y - m.lava) <= 2 || rnd3(wx, y, wz, seed + 1335) < 0.12f ? B_OBSIDIAN : B_BASALT;  // its chilled shell
                    }
                    // coloured bands in the rock of rainbow hills and badlands: level stripes 1-4 thick, the same on every hill
                    if (P.stripes && h - y <= 60 && (y < h || h - k.lowN >= 2) && (isRock(b) || b == B_DIRT || b == B_SAND || b == B_GRAVEL || b == B_CLAY)) {
                        static const BlockId RB[] = {B_RED_SANDSTONE, B_KAOLIN, B_LATERITE, B_SANDSTONE, B_SHALE, B_CLAY, B_RED_SANDSTONE, B_CALCITE, B_BAUXITE, B_SANDSTONE, B_SLATE, B_LATERITE};
                        static const BlockId BB[] = {B_RED_SANDSTONE, B_CLAY, B_SANDSTONE, B_RED_SANDSTONE, B_SHALE, B_KAOLIN, B_CLAY, B_SANDSTONE};
                        int yy = y + (int)((vnoise(wx / 300.0f, wz / 300.0f, seed + 3591) - 0.5f) * 6);  // (a gentle dip)
                        int band = (int)std::floor(yy / 2.5f), i = (int)(ghash3(band, 17, 3, seed + 3592) % 997);
                        b = P.stripes == 1 ? RB[i % 12] : BB[i % 8];
                    }
                    if (mark && b == markedB) { mk[(ly * CS + z) * CS + x] = mark; anyMark = true; }
                    floorWet = b != B_AIR;
                } else if (y <= k.water) {
                    b = y - h <= smH ? smk : k.liq;
                    if (y > h && y < k.water && underCover(k.cover) && y <= h + tallCoverH(k.cover, wx, wz, seed)) b = k.cover;  // (plants under water: below the top)
                }
                else if (y == h + 1) {
                    b = k.cover;
                    for (int i = 0; i < nshs && b != B_AIR; i++) if (shs[i].kind == CT_SKYLIGHT && shapeAt(*this, shs[i], wx, h, wz, h) == 1) b = B_AIR;  // (no grass over a skylight)
                    for (int i = 0; i < neb && b != B_AIR; i++) if (boreAt(*this, eb[i].b, wx, h, wz)) b = B_AIR;  // (no grass left hanging over a cave mouth)
                }
                else {
                    b = B_AIR;
                    if (k.cover != B_AIR && k.water < h && y <= h + tallCoverH(k.cover, wx, wz, seed)) b = k.cover == B_DOUBLE_GRASS ? B_DOUBLE_GRASS_TOP : k.cover;  // (tall plants)
                    else if (y == k.water + 1 && k.water > h && k.water - h <= 3 && k.water >= SEA && (k.liq == B_WATER || k.liq == B_MUDDY_WATER) &&
                             vnoise(wx / 6.0f, wz / 6.0f, seed + 1636) > (k.floatP ? 0.4f : 0.55f) && rnd(wx, wz, seed + 1637) < (k.floatP == B_DUCKWEED ? 0.8f : 0.45f)) b = k.floatP ? k.floatP : B_LILY_PAD;
                }
                if (k.ice && y >= k.iceLo && y <= k.iceHi && y > h) b = k.ice;
                out.b[(ly * CS + z) * CS + x] = b;
            }
        }
    // where lava met water as the world formed, it chilled to obsidian
    if (lava || nm || tubes) {
        BlockId* B = out.b.data();
        auto I = [](int x, int ly, int z) { return (ly * CS + z) * CS + x; };
        for (int ly = 0; ly < SH; ly++)
            for (int z = 0; z < CS; z++)
                for (int x = 0; x < CS; x++) {
                    BlockId& c0 = B[I(x, ly, z)];
                    if (!isLava(c0)) continue;
                    bool w = (ly + 1 < SH && isWaterLike(B[I(x, ly + 1, z)])) || (ly > 0 && isWaterLike(B[I(x, ly - 1, z)])) ||
                             (x > 0 && isWaterLike(B[I(x - 1, ly, z)])) || (x + 1 < CS && isWaterLike(B[I(x + 1, ly, z)])) ||
                             (z > 0 && isWaterLike(B[I(x, ly, z - 1)])) || (z + 1 < CS && isWaterLike(B[I(x, ly, z + 1)]));
                    if (w) c0 = B_OBSIDIAN;
                }
    }
    if (anyMark) caveDecor(*this, x0, y0, z0, colH, out.b.data(), mk);
    // settle the liquids underground, so none is left hanging when the player arrives: water over air or open to a
    // cave at its side drains away (and the water next to it then gets the same test, so a pool sinks to the level of
    // its lowest opening, flat-topped); lava open to air chills to a basalt crust where it stands, keeping its body.
    // (Within the section: what lies past its edges is taken as solid. Surface water above the ground is left alone.)
    {
        BlockId* B = out.b.data();
        auto I = [](int x, int ly, int z) { return (ly * CS + z) * CS + x; };
        static thread_local int q[CS * SH * CS];
        static thread_local uint8_t inq[CS * SH * CS];
        std::memset(inq, 0, sizeof inq);
        int qh = 0, qt = 0, qn = 0;  // (a ring; each cell in it at most once)
        const int QN = CS * SH * CS;
        for (int ly = 0; ly < SH; ly++)
            for (int z = 0; z < CS; z++)
                for (int x = 0; x < CS; x++) {
                    BlockId b = B[I(x, ly, z)];
                    if (((isLiquid(b) && liquidDef(b).flow) || isLava(b)) && y0 + ly <= colH[z * CS + x]) { q[qt] = I(x, ly, z); qt = (qt + 1) % QN; qn++; inq[I(x, ly, z)] = 1; }
                }
        while (qn > 0) {
            int i = q[qh]; qh = (qh + 1) % QN; qn--; inq[i] = 0;
            BlockId b = B[i];
            int x = i % CS, z = (i / CS) % CS, ly = i / (CS * CS);
            if (!((isLiquid(b) && liquidDef(b).flow) || isLava(b)) || y0 + ly > colH[z * CS + x]) continue;
            bool open = (ly > 0 && B[i - CS * CS] == B_AIR) || (x > 0 && B[i - 1] == B_AIR) || (x + 1 < CS && B[i + 1] == B_AIR) ||
                        (z > 0 && B[i - CS] == B_AIR) || (z + 1 < CS && B[i + CS] == B_AIR);
            if (!open) continue;
            if (isLava(b)) { B[i] = B_BASALT; continue; }
            B[i] = B_AIR;
            const int nb[5] = {ly + 1 < SH ? i + CS * CS : -1, x > 0 ? i - 1 : -1, x + 1 < CS ? i + 1 : -1, z > 0 ? i - CS : -1, z + 1 < CS ? i + CS : -1};
            for (int j : nb) if (j >= 0 && isLiquid(B[j]) && liquidDef(B[j]).flow && !inq[j]) { q[qt] = j; qt = (qt + 1) % QN; qn++; inq[j] = 1; }
        }
    }
    for (auto& d : c.deco) {
        if (d.y < y0 || d.y > y1) continue;
        BlockId& cur = out.b[((d.y - y0) * CS + d.lz) * CS + d.lx];
        if (d.over || cur == B_AIR || isCover(cur)) cur = d.b;
    }
    BlockId first = out.b[0];
    for (BlockId v : out.b) if (v != first) return;
    out.uniform = first;  // all one block after all (a section of sea, say)
    out.b.clear();
}

// ---------------- knobs ----------------
#include <cstring>
#include <cstdlib>
bool GenKnobs::load(const char* path, char* err, int errLen) {
    FILE* f = fopen(path, "r");
    if (!f) return false;
    *this = GenKnobs{};  // (a line left out means its default)
    if (err && errLen) err[0] = 0;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char* h = strchr(line, '#');
        if (h) *h = 0;
        char name[64];
        float v;
        if (sscanf(line, " %63[A-Za-z0-9_] = %f", name, &v) != 2) continue;
        bool known = false;
#define GK_SET(n, d, lo, hi) if (!strcmp(name, #n)) { n = v; known = true; }
        GEN_KNOBS(GK_SET)
#undef GK_SET
        if (!known && err && (int)strlen(err) + 70 < errLen) {
            strcat(err, err[0] ? ", " : "unknown knobs: ");
            strcat(err, name);
        }
    }
    fclose(f);
    return true;
}
bool GenKnobs::save(const char* path, const char* header) const {
    FILE* f = fopen(path, "w");
    if (!f) return false;
    fprintf(f, "# Bryce world generation knobs (name = value). Save this file while the game runs and the world\n"
               "# regenerates around you. Delete a line to use its default. Ranges are what random variations use.\n");
    if (header) fprintf(f, "# %s\n", header);
    GenKnobs d;
#define GK_PUT(n, def, lo, hi) fprintf(f, "%-20s = %-10g # default %g, range %g..%g\n", #n, n, d.n, lo, hi);
    GEN_KNOBS(GK_PUT)
#undef GK_PUT
    fclose(f);
    return true;
}
void GenKnobs::vary(unsigned rngSeed, float amount) {
    uint32_t s = rngSeed * 2654435761u + 12345;
    auto next = [&]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xFFFFFF) / 16777216.0f; };
#define GK_VARY(n, d, lo, hi) { float t = lo + (hi - lo) * next(); n = n + (t - n) * amount; }
    GEN_KNOBS(GK_VARY)
#undef GK_VARY
}
bool GenKnobs::operator==(const GenKnobs& o) const {
#define GK_EQ(n, d, lo, hi) if (n != o.n) return false;
    GEN_KNOBS(GK_EQ)
#undef GK_EQ
    return true;
}

// Fungi (0..1, the mycological layer): mushrooms follow damp shade, dead wood and sour, deep soil; old forest
// on wet ground is richest; with a patchy noise of its own (fairy rings and mushroom glades, bare stretches).
static float fungiAt(const Gen& g, float x, float z, float h) {
    float T, M;
    climateAt(g, x, z, h, T, M);
    float veg = vegAt(g, x, z, h);
    float v = 0.55f * smoothstepf(0.35f, 0.8f, M) + 0.45f * smoothstepf(0.5f, 0.9f, veg)
            + 0.25f * smoothstepf(0.5f, 0.25f, phAt(g, x, z, h)) + 0.1f * smoothstepf(0.4f, 0.9f, ageAt(g, x, z))
            - 0.4f * smoothstepf(0.25f, 0.05f, T)                                    // (frozen ground: little)
            + (fbm(x / 700.0f, z / 700.0f, g.seed + 398, 3) - 0.5f) * 0.6f;
    return clampf(v - 0.25f, 0, 1);
}
// ---------------- wildlife habitat ----------------
// Where each kind of animal would thrive, read from the layers: grazers on open grass with water in reach
// (and salt licks), forest animals in the woods, waterfowl, frogs and in the warm hippos in wetlands, goats and
// eagles on steep high ground, elephants and big cats in warm savanna and rainforest, lizards and camels in
// warm dry country, caribou and wolves in the cold. Richness rises with vegetation, water and the variety of
// habitats close together (edges between wood and grass are richest).
static void habitatAt(const Gen& g, float x, float z, float h, float out[Gen::WILD_N], float* rich) {
    float T, M, sea;
    climateAt(g, x, z, std::max(h, (float)SEA), T, M);
    float veg = vegAt(g, x, z, h), wet = wetAt(g, x, z, &sea), salt = saltAt(g, x, z, h);
    float hx = g.height(x + 6, z) - g.height(x - 6, z), hz = g.height(x, z + 6) - g.height(x, z - 6);
    float slope = std::sqrt(hx * hx + hz * hz) / 12.0f;
    float land = h > SEA ? 1.0f : 0.0f;
    float open = smoothstepf(0.25f, 0.4f, veg) * smoothstepf(0.72f, 0.55f, veg);
    float water = smoothstepf(0.1f, 0.5f, wet);
    out[Gen::WILD_GRAZE] = land * open * smoothstepf(0.6f, 0.2f, slope) * (0.6f + 0.4f * water + 0.3f * smoothstepf(0.3f, 0.6f, salt)) * smoothstepf(0.1f, 0.25f, T);
    out[Gen::WILD_FOREST] = land * smoothstepf(0.55f, 0.75f, veg) * (0.8f + 0.2f * fungiAt(g, x, z, h)) * smoothstepf(0.08f, 0.2f, T);
    out[Gen::WILD_WET] = clampf(smoothstepf(0.45f, 0.85f, wet) * (1 - smoothstepf(0.5f, 0.9f, sea)) * (0.5f + 0.5f * smoothstepf(0.2f, 0.6f, M)), 0, 1);
    out[Gen::WILD_MOUNTAIN] = land * smoothstepf(0.5f, 1.2f, slope) * smoothstepf(120, 320, h);
    out[Gen::WILD_TROPIC] = land * smoothstepf(0.6f, 0.75f, T) * smoothstepf(0.3f, 0.5f, veg) * smoothstepf(0.6f, 0.3f, slope);
    out[Gen::WILD_DESERT] = land * smoothstepf(0.45f, 0.6f, T) * smoothstepf(0.3f, 0.12f, veg) * smoothstepf(0.4f, 0.15f, M);
    out[Gen::WILD_COLD] = land * smoothstepf(0.22f, 0.08f, T);
    for (int i = 0; i < Gen::WILD_N; i++) out[i] = clampf(out[i], 0, 1);
    if (rich) {
        // variety close by: habitat at a few points around (an edge between wood and grass, a shore)
        float s = 0, mx = 0;
        for (int i = 0; i < Gen::WILD_N; i++) { s += out[i]; mx = std::max(mx, out[i]); }
        float vegN = 0;
        for (int k = 0; k < 4; k++) vegN += std::fabs(vegAt(g, x + 60 * (k == 0) - 60 * (k == 1), z + 60 * (k == 2) - 60 * (k == 3), h) - veg);
        *rich = land * clampf(0.15f + 0.45f * veg + 0.2f * water + 0.25f * (s - mx) + 0.6f * vegN / 4 - 0.4f * smoothstepf(0.6f, 0.9f, salt), 0, 1);
    }
}
void Gen::habitat(float x, float z, float out[WILD_N], float* rich) const { habitatAt(*this, x, z, height(x, z), out, rich); }
float Gen::fungi(float x, float z) const { return fungiAt(*this, x, z, height(x, z)); }

// Rain (0..1, yearly rainfall): the climate's moisture, more on slopes facing the wind (air rising over high
// ground), and fed back by the forests themselves (trees breathe out water, so lush land rains more: the
// rainforests make their own rain). Wind (0..1): exposed coasts and open sea, high ground, and the gusty storms
// over big wet forests; a noise of its own for gusty districts. For the weather to read where the player is.
float Gen::rainfall(float x, float z) const {
    float h = height(x, z), T, M;
    climateAt(*this, x, z, h, T, M);
    float wa = (vnoise(x / 40000.0f, z / 40000.0f, seed + 251) - 0.5f) * 1.6f;  // (the same wind as the rain shadow)
    float wx = -std::cos(wa), wz = -std::sin(wa);
    float upwind = landBase(x + wx * 600, z + wz * 600) + tect(x + wx * 600, z + wz * 600).uplift * k.mount_height;
    float here = std::max(0.0f, landBase(x, z)) + tect(x, z).uplift * k.mount_height;
    float rise = smoothstepf(20, 220, here - upwind);
    float v = 0.12f + 0.75f * M + 0.3f * (vegAt(*this, x, z, h) - 0.45f) + 0.25f * rise
            + (fbm(x / 5000.0f, z / 5000.0f, seed + 396, 2) - 0.5f) * 0.2f;
    return clampf(v, 0, 1);
}
float Gen::windiness(float x, float z) const {
    float h = height(x, z), sea;
    wetAt(*this, x, z, &sea);
    float v = 0.2f + 0.35f * smoothstepf(0.25f, 0.85f, sea) + 0.4f * smoothstepf(120, 600, std::max(h, (float)SEA))
            + 0.15f * smoothstepf(0.65f, 0.95f, vegAt(*this, x, z, h))
            + (fbm(x / 3000.0f, z / 3000.0f, seed + 397, 2) - 0.5f) * 0.3f;
    return clampf(v, 0, 1);
}

Gen::Fields Gen::fields(float x, float z) const {
    Fields f;
    f.cont = landBase(x, z);
    f.uplift = upliftAt(*this, x, z);
    f.plains = plainsAt(*this, x, z);
    f.t = tect(x, z);
    f.erosion = erosionAt(*this, x, z);
    f.volcanism = volcAt(*this, x, z);
    f.weirdKind = weirdKind(*this, x, z);
    f.age = ageAt(*this, x, z);
    f.weird = weirdAt(*this, x, z) * (1 + f.weirdKind);  // (0 none; up to 1 mesas, 2 hoodoos, 3 karst)
    f.height = height(x, z);
    climateAt(*this, x, z, f.height, f.temp, f.moist);
    int g = (int)std::floor(f.height);
    f.water = waterTop((int)std::floor(x), (int)std::floor(z), g);
    f.biome = biome(x, z, f.height);
    f.veg = vegAt(*this, x, z, f.height);
    f.salt = saltAt(*this, x, z, f.height);
    f.ph = phAt(*this, x, z, f.height);
    f.soil = soilAt(*this, x, z, f.height);
    f.rain = rainfall(x, z);
    f.fungi = fungiAt(*this, x, z, f.height);
    { SoilTex st = soilTexAt(*this, x, z, f.height); f.sand = st.sand; f.clay = st.clay; f.org = st.org; }
    habitatAt(*this, x, z, f.height, f.wild, &f.rich);
    f.wind = windiness(x, z);
    return f;
}

Gen::FoodWeb Gen::foodWeb(float x, float z) const {
    FoodWeb f{};
    float h = height(x, z);
    float w[WILD_N], rich = 0;
    habitatAt(*this, x, z, h, w, &rich);
    float veg = vegAt(*this, x, z, h), fun = fungiAt(*this, x, z, h);
    float T, M;
    climateAt(*this, x, z, std::max(h, (float)SEA), T, M);
    float land = h > SEA ? 1.0f : 0.0f;
    f.producers = land * clampf(veg * (0.4f + 0.6f * smoothstepf(0.1f, 0.6f, T)) * (0.5f + 0.5f * smoothstepf(0.15f, 0.5f, M)), 0, 1);
    f.grazers = clampf(w[WILD_GRAZE] + 0.4f * w[WILD_TROPIC] + 0.3f * w[WILD_COLD], 0, 1);
    f.browsers = clampf(w[WILD_FOREST] * 0.8f + 0.3f * w[WILD_WET] + 0.2f * w[WILD_MOUNTAIN], 0, 1);
    f.pollinators = land * clampf(smoothstepf(0.25f, 0.65f, veg) * smoothstepf(0.2f, 0.55f, T) * (0.5f + 0.5f * rich), 0, 1);
    f.predators = clampf(0.75f * std::max(f.grazers, f.browsers) * (0.6f + 0.4f * rich), 0, 1);
    f.scavengers = clampf(0.8f * f.predators + 0.2f * w[WILD_DESERT], 0, 1);
    f.decomposers = clampf(0.6f * fun + 0.4f * veg * smoothstepf(0.3f, 0.7f, M), 0, 1);
    // endemism: how cut off this place is (sea all round at a few km; a deep valley ringed by high ground)
    int seaN = 0, highN = 0;
    for (int i = 0; i < 8; i++) {
        float a = i * 0.7854f;
        float hh = height(x + std::cos(a) * 1500, z + std::sin(a) * 1500);
        if (hh <= SEA) seaN++;
        if (hh > h + 250) highN++;
    }
    f.endemism = land * clampf(std::max(smoothstepf(4, 8, (float)seaN), smoothstepf(5, 8, (float)highN) * 0.8f), 0, 1);
    int cx = (int)std::floor(x / 2500.0f), cz = (int)std::floor(z / 2500.0f);
    f.variant = f.endemism > 0.3f ? ghash(cx, cz, seed + 3401) : 0;
    float sz = rnd(cx, cz, seed + 3402);
    f.sizeMul = 1 + f.endemism * (sz < 0.5f ? -0.45f * (1 - sz * 2) : 0.6f * (sz * 2 - 1));  // (island dwarfs, island giants)
    return f;
}

void Gen::regionName(float x, float z, char* buf, int len) const {
    int cx = (int)std::floor(x / 2200.0f), cz = (int)std::floor(z / 2200.0f);
    float px = (cx + 0.5f) * 2200, pz = (cz + 0.5f) * 2200;
    // (named from the region's middle so the whole region shares one name; the nearest middle wins)
    float h = height(px, pz);
    RockColumn rc = rockColumn(*this, (int)px, (int)pz);
    Tect t = tect(px, pz);
    float T, M;
    climateAt(*this, px, pz, std::max(h, (float)SEA), T, M);
    int bi = biome(px, pz, h);
    float volc = volcAt(*this, px, pz), age = ageAt(*this, px, pz), veg = vegAt(*this, px, pz, h);
    const char* feat;
    if (h <= SEA - 40) feat = t.rift > 0.4f ? "Deep" : "Sea";
    else if (h <= SEA + 2) feat = "Coast";
    else if (t.rift > 0.45f) feat = "Rift";
    else if (volc > 0.6f) feat = "Fire Hills";
    else if (rc.province == 2 && age > 0.5f) feat = "Karst";
    else if (h > 600) feat = t.great > 0.3f ? "Spires" : "Peaks";
    else if (h > 250) feat = "Highlands";
    else if (biomeBase(bi) == BI_MARSH) feat = "Fens";
    else if (biomeBase(bi) == BI_DESERT) feat = "Waste";
    else if (veg > 0.7f) feat = T > 0.65f ? "Jungle" : "Weald";
    else if (age > 0.75f) feat = "Shield";
    else feat = "Plains";
    const char* rock = rc.setting == 1 ? "Ash" : rc.setting == 2 ? "Basalt" : rc.setting == 3 ? "Iron" :
                       rc.province == 0 ? "Granite" : rc.province == 3 ? "Basalt" : rc.province == 2 ? "Limestone" : "Stone";
    static const char* COLD[] = {"White", "Frost", "Grey"}, *HOT[] = {"Red", "Amber", "Sun"}, *WET[] = {"Green", "Misty", "Mossy"}, *DRY[] = {"Dust", "Bone", "Pale"}, *MID[] = {"Blue", "Old", "High"};
    uint32_t hh = ghash(cx, cz, seed + 3411);
    const char* adj = T < 0.25f ? COLD[hh % 3] : M < 0.3f && T > 0.5f ? DRY[hh % 3] : T > 0.68f ? HOT[hh % 3] : M > 0.62f ? WET[hh % 3] : MID[hh % 3];
    // what's under it can name it instead (the most telling feature beneath)
    int th = caveThemeCell(*this, cx * 23, -3, cz * 23);
    bool sea = h <= SEA + 2;
    if (sea) { std::snprintf(buf, len, "%s %s", adj, feat); return; }
    if ((hh >> 8) % 3 == 0 && th >= CT_MOSS && th <= CT_ROT) {
        static const char* UNDER[] = {"", "Mossgrot", "Rootdeep", "Vinehollow", "Glowmoss", "Lichen", "Mushroom", "Mycel", "Glowcap", "Sporefall", "Rotwood"};
        std::snprintf(buf, len, "%s %s", UNDER[th], feat);
        return;
    }
    if ((hh >> 12) % 2) std::snprintf(buf, len, "%s %s %s", adj, rock, feat);
    else std::snprintf(buf, len, "%s %s", adj, feat);
}

// The standout feature of a region (its landmark): the most striking thing found on a 24x24 survey of the region's
// 2200 blocks: a crater, a volcano, a giant sinkhole, a blue hole, a volcanic neck, a dune sea, the highest peak.
// Its name ("Mount ..", "The .. Crater") and where it is. Slow (hundreds of height samples): call it rarely.
// ---------------- finding rare sites (for checks and tools) ----------------
const char* Gen::siteName(int kind) {
    static const char* N[SITE_COUNT] = {"hot spring", "geyser", "tar pit", "natural reactor", "kimberlite pipe", "spodumene pegmatite", "borax playa",
        "dinosaur skeleton", "whale skeleton", "mammoth bones", "ammonite bed", "meteorite", "giant crystals", "natural arch", "giant tree", "lightning-struck tree", "petrified logs", "amber bank", "erratic boulder"};
    return kind >= 0 && kind < SITE_COUNT ? N[kind] : "?";
}
bool Gen::findSite(int kind, float x, float z, float maxDist, int& ox, int& oy, int& oz) const {
    float best = maxDist;
    bool found = false;
    auto take = [&](float px, float py, float pz) {
        float d = std::hypot(px - x, pz - z);
        if (d < best) { best = d; found = true; ox = (int)std::floor(px); oy = (int)std::floor(py); oz = (int)std::floor(pz); }
    };
    // ring by ring of cells outward, stopping once a ring lies beyond the best found
    auto rings = [&](float C, auto&& visit) {
        int ci = (int)std::floor(x / C), cj = (int)std::floor(z / C), R = (int)(maxDist / C) + 1;
        for (int r = 0; r <= R; r++) {
            if (found && (r - 1) * C > best) break;
            for (int j = cj - r; j <= cj + r; j++)
                for (int i = ci - r; i <= ci + r; i++)
                    if (std::max(std::abs(i - ci), std::abs(j - cj)) == r) visit(i, j);
        }
    };
    switch (kind) {
        case SITE_HOT_SPRING: case SITE_GEYSER:
            rings(MAGMA_CELL, [&](int i, int j) {
                Magma m = magmaIn(*this, i, j);
                if (!m.ok) return;
                if (kind == SITE_HOT_SPRING) for (int k = 0; k < m.nPool; k++) take(m.pool[k].x, (float)m.pool[k].level, m.pool[k].z);
                else for (int k = 0; k < m.nGey; k++) take((float)m.gey[k].x, (float)m.gey[k].top, (float)m.gey[k].z);
            });
            break;
        case SITE_TAR_PIT:
            rings((float)SEEP_CELL, [&](int i, int j) { Seep e = seepIn(*this, i, j); if (e.ok && e.tar) take(e.x, (float)e.level, e.z); });
            break;
        case SITE_REACTOR:
            rings(9000.0f, [&](int i, int j) { Reactor r = reactorCell(*this, i, j); if (r.on) take(r.x, r.y, r.z); });
            break;
        case SITE_KIMBERLITE:
            rings(2500.0f, [&](int i, int j) {
                KPipe f[8];
                int n = kimbField(*this, i, j, f);
                for (int k = 0; k < n; k++) take(f[k].x, (float)surface((int)f[k].x, (int)f[k].z), f[k].z);
            });
            break;
        case SITE_SPODUMENE: case SITE_BORAX: {
            int dk = kind == SITE_SPODUMENE ? DK_PEGMATITE : DK_PLAYA;
            rings(DEP[dk].cell, [&](int i, int j) {
                DepBody b = depIn(*this, dk, i, j);
                if (!b.ok) return;
                if (kind == SITE_SPODUMENE ? (b.var & 3) != 0 : (b.var & 1) == 0) return;
                take(b.x, b.y, b.z);
            });
            break;
        }
        default:
            if (kind >= SITE_DINO && kind < SITE_COUNT) {
                const RareDef& d = RARE_DEF[kind - SITE_DINO];
                rings(d.cell, [&](int i, int j) {
                    for (int k = 0; k < d.K; k++) { RareSite s = rareIn(*this, kind, i, j, k); if (rareShows(s)) take((float)s.x, (float)s.g, (float)s.z); }
                });
            }
            break;
    }
    return found;
}

Gen::Landmark Gen::landmark(float x, float z) const {
    int cx = (int)std::floor(x / 2200.0f), cz = (int)std::floor(z / 2200.0f);
    Landmark lm{};
    int bestRank = -1; float bestH = -1e9f;
    // (only what can be seen: above the sea, with real relief round it)
    auto relief = [&](float px, float pz, float R, float& lo, float& hi) {
        lo = 1e9f; hi = -1e9f;
        for (int a = 0; a < 8; a++) { float hv = height(px + R * std::cos(a * 0.785f), pz + R * std::sin(a * 0.785f)); lo = std::min(lo, hv); hi = std::max(hi, hv); }
    };
    for (int j = 0; j < 24; j++)
        for (int i = 0; i < 24; i++) {
            float px = cx * 2200 + (i + 0.5f) * (2200 / 24.0f), pz = cz * 2200 + (j + 0.5f) * (2200 / 24.0f);
            float h = height(px, pz);
            uint8_t fk = formKindAt(*this, (int)px, (int)pz);
            int rank = 0;
            float cq; Crater cr = craterAt(*this, px, pz, cq);
            Cone cn{}; float cd = 0;
            float lo, hi;
            if (cr.on && cq < 0.3f && h > SEA + 2) { relief(cr.x, cr.z, cr.R, lo, hi); if (lo > SEA + 4 && hi - h > 15) { rank = 9; px = cr.x; pz = cr.z; h = height(px, pz); } }
            if (!rank && coneNear(*this, px, pz, cn, cd) && cd < cn.r * 0.3f) {
                float top = height(cn.x, cn.z);
                relief(cn.x, cn.z, cn.r * 0.8f, lo, hi);
                if (top > SEA + 40 && top - lo > 40) { rank = 8; px = cn.x; pz = cn.z; h = top; }  // (the summit)
            }
            if (!rank && fk == FK_TIANKENG && h > SEA) {
                // (find the bottom of the pit nearby)
                for (int dz = -40; dz <= 40; dz += 4) for (int dx = -40; dx <= 40; dx += 4) {
                    float hv = height(px + dx, pz + dz);
                    if (hv < h && formKindAt(*this, (int)(px + dx), (int)(pz + dz)) == FK_TIANKENG) { h = hv; px += dx; pz += dz; dx = dz = -44; }
                }
                relief(px, pz, 40, lo, hi);
                if (lo - h > 25 && h > SEA - 40) rank = 7;
            }
            if (!rank && fk == FK_BLUEHOLE) rank = 6;
            if (!rank && fk == FK_NECK && h > SEA + 10) {
                for (int dz = -24; dz <= 24; dz += 3) for (int dx = -24; dx <= 24; dx += 3) {
                    float hv = height(px + dx, pz + dz);
                    if (hv > h) { h = hv; px += dx; pz += dz; dx = dz = -27; }
                }
                relief(px, pz, 30, lo, hi);
                if (h - hi > 30) rank = 5;
            }
            if (!rank && (fk == FK_CIRQUE || fk == FK_SLOT) && h > SEA + 5) rank = 4;
            if (!rank && fk == FK_DUNE && h > SEA + 20) {
                float l1, h1; relief(px, pz, 25, l1, h1);
                if (std::max(h1, h) - l1 >= 8) rank = 3;  // (dunes you can see)
            }
            if (!rank && h > SEA + 40) rank = 1;
            if (rank > bestRank || (rank == bestRank && h > bestH)) {
                bestRank = rank; bestH = h;
                lm.x = (int)px; lm.z = (int)pz; lm.y = (int)std::floor(h); lm.kind = rank;
            }
        }
    static const char* KIND[] = {"Deep", "Peak", "", "Dune Sea", "Gorge", "Needle", "Blue Hole", "Great Sinkhole", "Volcano", "Crater"};
    static const char* NAME[] = {"Arden", "Vosk", "Merrow", "Tallis", "Quill", "Embra", "Harth", "Olun", "Seren", "Durn", "Kael", "Ysolde", "Brack", "Ivel", "Pell", "Corran"};
    uint32_t hh = ghash(cx, cz, seed + 3591);
    const char* nm = NAME[hh % 16];
    if (lm.kind == 1) { std::snprintf(lm.name, sizeof lm.name, "Mount %s", nm); }
    else if (lm.kind == 0) { std::snprintf(lm.name, sizeof lm.name, "%s %s", nm, KIND[0]); }
    else std::snprintf(lm.name, sizeof lm.name, "%s %s", nm, KIND[lm.kind]);
    return lm;
}

// ---------------- seasons ----------------
// The year turns the climate: each place's temperature swings around its yearly mean, most in continental
// interiors, little on coasts and in the tropics (which get a wet and a dry season instead). The season lags the
// sun a little (midsummer heat comes after the longest day). Snow lies and still water freezes where it is cold
// enough; deciduous trees turn, drop and bud by the local temperature, not the calendar.
float Gen::yearAt(double worldSeconds, float dayLen) const {
    double days = worldSeconds / std::max(1.0f, dayLen);
    double y = k.year_start + days / std::max(1.0f, k.year_days);
    return (float)(y - std::floor(y));
}
const char* Gen::seasonName(int s) {
    static const char* N[4] = {TRN("winter"), TRN("spring"), TRN("summer"), TRN("autumn")};  // (translated where shown)
    return N[s & 3];
}
Gen::Season Gen::seasonAt(float x, float z, float h, float yt) const {
    Season o{};
    float T, M, sea = 0.5f;
    climateAt(*this, x, z, std::max(h, (float)SEA), T, M);
    wetAt(*this, x, z, &sea);
    const float TWO_PI = 6.2831853f;
    float inland = 1 - smoothstepf(0.05f, 0.55f, sea);
    float tropic = smoothstepf(0.62f, 0.8f, T + std::max(0.0f, h - 80) / k.temp_lapse);
    o.tempBase = T;
    o.swing = k.season_amp * (0.12f + 0.16f * inland) * (1 - 0.85f * tropic);
    float c = -std::cos(TWO_PI * (yt - 0.04f));  // -1 midwinter .. +1 midsummer (lagged)
    bool rising = std::sin(TWO_PI * (yt - 0.04f)) > 0;
    o.temp = T + o.swing * c;
    o.season = (int)std::floor(std::fmod(yt + 0.125f, 1.0f) * 4) & 3;
    o.snow = h > SEA && o.temp < 0.2f;  // (v124 winter: the cooler half of the temperate belt gets a snowy midwinter)
    o.frozen = o.temp < 0.16f;
    // the tropics: a wet season and a dry one (wetter lands keep more rain through the dry season)
    float wd = std::sin(TWO_PI * (yt - 0.1f));
    o.rain = clampf(1 + 0.7f * tropic * wd * (1 - 0.6f * smoothstepf(0.7f, 1.0f, M)) + 0.15f * (1 - tropic) * wd, 0.1f, 2);
    o.growth = smoothstepf(0.15f, 0.4f, o.temp) * lerpf(1.0f, smoothstepf(0.15f, 0.55f, M * o.rain), tropic);
    o.daylight = 0.5f + 0.18f * c * (1 - tropic);
    if (T >= 0.66f) o.leaf = tropic > 0.5f && o.rain < 0.5f && M < 0.45f ? LEAF_TURNING : LEAF_GREEN;  // (dry-season browning)
    else if (o.temp < 0.3f) o.leaf = rising && o.temp > 0.26f ? LEAF_BUDDING : LEAF_BARE;
    else if (!rising && o.temp < 0.45f) o.leaf = LEAF_TURNING;
    else if (rising && o.temp < 0.36f) o.leaf = LEAF_BUDDING;
    else o.leaf = LEAF_GREEN;
    // the temperate belt always has a real autumn and winter, even on mild coasts: the trees go by the shortening
    // days as much as by the cold (colour as the days shorten, bare through midwinter, budding as spring comes)
    if (T < 0.62f && o.leaf == LEAF_GREEN) {
        if (!rising && c < 0.15f) o.leaf = c < -0.7f ? LEAF_BARE : LEAF_TURNING;
        else if (rising && c < -0.75f) o.leaf = LEAF_BARE;
        else if (rising && c < -0.35f) o.leaf = LEAF_BUDDING;
    }
    return o;
}
BlockId Gen::seasonalLeaf(BlockId leaf, int st, uint32_t h) {
    // the summer green of each kind (maple and larch are generated in their autumn colours)
    BlockId green = leaf == B_AUTUMN_LEAVES ? B_LEAVES : leaf == B_GOLD_LEAVES ? B_NEEDLES : leaf;
    bool decid = leaf == B_LEAVES || leaf == B_BIRCH_LEAVES || leaf == B_AUTUMN_LEAVES || leaf == B_GOLD_LEAVES || leaf == B_WILLOW_LEAVES ||
                 leaf == B_MAPLE_LEAVES || leaf == B_BEECH_LEAVES || leaf == B_ASPEN_LEAVES || leaf == B_CHERRY_BLOSSOM || leaf == B_LARCH_NEEDLES ||
                 leaf == B_HAZEL_LEAVES || leaf == B_POPLAR_LEAVES || leaf == B_ALDER_LEAVES || leaf == B_APPLE_LEAVES ||
                 leaf == B_ASH_LEAVES || leaf == B_ELM_LEAVES || leaf == B_LINDEN_LEAVES || leaf == B_CHESTNUT_LEAVES || leaf == B_WALNUT_LEAVES || leaf == B_GINKGO_LEAVES;
    if (!decid) return leaf;  // (needles, jungle, palm, acacia, mushroom caps)
    switch (st) {
        case LEAF_TURNING:
            if (leaf == B_AUTUMN_LEAVES || leaf == B_GOLD_LEAVES) return leaf;
            if (leaf == B_LEAVES) return (h & 3) == 0 ? B_GOLD_LEAVES : B_AUTUMN_LEAVES;
            if (leaf == B_MAPLE_LEAVES || leaf == B_CHERRY_BLOSSOM || leaf == B_CHESTNUT_LEAVES || leaf == B_APPLE_LEAVES) return B_AUTUMN_LEAVES;
            if (leaf == B_ELM_LEAVES || leaf == B_WALNUT_LEAVES || leaf == B_ALDER_LEAVES) return (h & 1) ? B_GOLD_LEAVES : B_AUTUMN_LEAVES;
            return B_GOLD_LEAVES;  // (birch, willow)
        case LEAF_BARE: return 0;
        case LEAF_BUDDING: return h % 3 == 0 ? 0 : green;
        default: return green;
    }
}

// ---------------- surface mob spawning rules ----------------
const Gen::MobDef& Gen::mobDef(int m) {
    // name, budget (0 ambient, 1 resident, 2 predator), active (1 day, 2 night, 4 dawn/dusk), aquatic, hostile,
    // group lo..hi, seasons (bit per season: 1 winter, 2 spring, 4 summer, 8 autumn)
    static const MobDef D[MOB_N] = {
        {"chicken", 1, 1 | 4, false, false, 3, 6, 15},
        {"rabbit", 0, 4 | 2, false, false, 1, 4, 15},
        {"deer", 1, 4 | 1, false, false, 2, 5, 15},
        {"boar", 1, 4 | 2, false, false, 2, 6, 15},
        {"wolf", 2, 2 | 4, false, true, 3, 6, 15},
        {"fox", 1, 2 | 4, false, false, 1, 2, 15},
        {"rat", 0, 2 | 4, false, false, 2, 5, 15},
        {"bear", 2, 1 | 4, false, true, 1, 2, 2 | 4 | 8},
        {"beaver", 1, 4 | 2, true, false, 2, 4, 15},
        {"herd", 1, 1 | 4, false, false, 8, 20, 15},
        {"mountain goat", 1, 1 | 4, false, false, 2, 6, 15},
        {"eagle", 1, 1, false, false, 1, 1, 15},
        {"snow leopard", 2, 2 | 4, false, true, 1, 1, 15},
        {"crocodile", 2, 7, true, true, 1, 3, 15},
        {"crab", 0, 2 | 4, false, false, 2, 6, 15},
        {"fish", 0, 7, true, false, 3, 8, 15},
        {"camel", 1, 1 | 4, false, false, 2, 6, 15},
        {"lizard", 0, 1, false, false, 1, 2, 2 | 4 | 8},
        {"frog", 0, 2 | 4, false, false, 2, 6, 2 | 4},
        {"bat", 0, 2 | 4, false, false, 3, 10, 15},
        {"centipede", 2, 7, false, true, 1, 1, 15},
        {"cave salamander", 0, 7, true, false, 1, 3, 15},
        {"cave spider", 2, 7, false, true, 2, 5, 15},
        {"fungal crawler", 1, 7, false, true, 1, 3, 15},
        {"ice beetle", 1, 7, false, true, 2, 4, 15},
        {"magma slug", 1, 7, false, true, 1, 3, 15},
        {"crystal mite", 0, 7, false, true, 3, 8, 15},
        {"cave stalker", 2, 7, false, true, 1, 1, 15},
    };
    return D[m >= 0 && m < MOB_N ? m : 0];
}
int Gen::spawnSpecies(int x, int y, int z, float yt, float tod, SpawnOption* out, int cap) const {
    static std::vector<std::vector<const BiomeMob*>> byBiome;
    static std::once_flag once;
    std::call_once(once, [] {
        byBiome.resize(BI_COUNT);
        for (const BiomeMob& m : BIOME_MOBS) if (m.biome >= 0 && m.biome < BI_COUNT && m.species < SPECIES_N) byBiome[m.biome].push_back(&m);
    });
    int h = surface(x, z);
    if (y < h - 6) return 0;
    int bi = biome((float)x, (float)z, (float)h);
    if (bi < 0 || bi >= BI_COUNT) return 0;
    const bool water = waterTop(x, z, h) >= h + 1;
    Season se = seasonAt((float)x, (float)z, (float)h, yt);
    const bool day = tod > 0.27f && tod < 0.73f, dusk = !day && (tod > 0.21f && tod < 0.79f);
    v3 sp = spawnPoint();
    const bool nearStart = std::hypot(x - sp.x, z - sp.z) < 250;
    uint32_t hs = ghash3(x, y, z, seed + 3907);
    float w[SPECIES_N] = {};
    for (const BiomeMob* m : byBiome[bi]) {
        const Species& s = SPECIES[m->species];
        bool aqua = s.temper == MT_SWIMMING || ((s.flags & MF_AQUATIC) && (s.plan == MP_FISH || s.plan == MP_SHARK || s.plan == MP_RAY || s.plan == MP_EEL ||
                    s.plan == MP_OCTOPUS || s.plan == MP_JELLY || s.plan == MP_DOLPHIN || s.plan == MP_WHALE));
        bool flier = s.temper == MT_FLYING;
        if (aqua && !water) continue;
        if (!aqua && !flier && water && s.plan != MP_SEAL && s.plan != MP_CROC && s.plan != MP_TURTLE && s.way != MW_SWIM) continue;  // (land kinds on land; swimmers of both)
        float v = m->weight / 3.0f;
        if (s.flags & MF_RARE) v *= 0.3f;
        if (s.flags & MF_NIGHT) v *= day ? 0.1f : 1.0f;
        else if (s.flags & MF_DUSK) v *= day ? 0.6f : dusk ? 1.0f : 0.3f;
        else if (!day && !dusk && s.plan != MP_FISH) v *= 0.25f;  // (day kinds asleep at night)
        if ((s.flags & MF_SUMMER) && (se.snow || se.frozen || se.temp < 0.3f)) v = 0;
        if (nearStart && (s.temper == MT_HOSTILE || s.way == MW_HUNT)) v = 0;
        w[m->species] = std::max(w[m->species], v);
    }
    if (!water && !se.snow && se.temp > 0.25f) {  // insects by the climate, wherever the land suits them, out of the cold
        float T, M;
        climateAt(*this, (float)x, (float)z, (float)h, T, M);
        for (const SurfaceBug& sb : SURFACE_BUGS) {
            const Species& s = SPECIES[sb.species];
            float v = 0.22f * smoothstepf(sb.tLo - 0.05f, sb.tLo + 0.05f, T) * smoothstepf(sb.tHi + 0.05f, sb.tHi - 0.05f, T)
                            * smoothstepf(sb.mLo - 0.05f, sb.mLo + 0.05f, M) * smoothstepf(sb.mHi + 0.05f, sb.mHi - 0.05f, M);
            if (v <= 0) continue;
            if (s.flags & MF_RARE) v *= 0.3f;
            if (s.flags & MF_NIGHT) v *= day ? 0.15f : 1.0f;
            else if (s.flags & MF_DUSK) v *= day ? 0.6f : dusk ? 1.0f : 0.3f;
            else if (!day && !dusk) v *= 0.3f;
            if ((s.flags & MF_SUMMER) && se.temp < 0.4f) v *= 0.3f;
            if (nearStart && s.temper == MT_HOSTILE) v = 0;
            w[sb.species] = std::max(w[sb.species], v);
        }
    }
    int n = 0;
    while (n < cap) {
        // drawn by weight, not just the heaviest few, so the rarer kinds of a crowded biome still turn up
        float tot = 0;
        for (int i = 0; i < SPECIES_N; i++) if (w[i] > 0.005f) tot += w[i];
        if (tot <= 0) break;
        float r = (float)(ghash3(x + n * 7919, y, z, seed + 3911) & 0xffffff) / 16777216.0f * tot;
        int best = -1;
        for (int i = 0; i < SPECIES_N; i++) if (w[i] > 0.005f) { best = i; if ((r -= w[i]) < 0) break; }
        if (best < 0) break;
        const Species& s = SPECIES[best];
        int g = s.groupLo + (int)((hs >> ((n * 5) & 31)) % (uint32_t)(s.groupHi - s.groupLo + 1));
        out[n++] = {(uint16_t)best, std::min(1.0f, w[best]), (uint8_t)g};
        w[best] = 0;
    }
    return n;
}
// Underground creatures (CAVE_MOBS in mob_data.h): by depth under the ground (fading in and out over 80 blocks at the
// ends of each kind's range), the cave type's habitat fits, nests and infested caves for the swarming kinds, and the
// danger for the hunters. Night and day do not matter down here.
int Gen::spawnCave(int x, int y, int z, float yt, float tod, SpawnOption* out, int cap) const {
    (void)yt; (void)tod;
    int h = surface(x, z);
    if (y >= h - 6) return 0;
    CaveHab ch = caveHabitat(x, y, z);
    if (ch.spawn <= 0) return 0;
    const bool nest = ch.theme == CT_NEST || ch.theme == CT_INFESTED_DEPTHS;
    const float depth = (float)(h - y);
    float fitMax = 0;
    for (int g = 0; g < CMOB_N; g++) fitMax = std::max(fitMax, ch.fit[g]);
    v3 sp = spawnPoint();
    const bool nearStart = std::hypot(x - sp.x, z - sp.z) < 250 && depth < 60;
    uint32_t hs = ghash3(x, y, z, seed + 3909);
    float w[CAVE_MOBS_N] = {};
    for (int i = 0; i < CAVE_MOBS_N; i++) {
        const CaveMob& m = CAVE_MOBS[i];
        const Species& s = SPECIES[m.species];
        float v = smoothstepf(m.depthLo - 40.0f, m.depthLo + 40.0f, depth) * smoothstepf(m.depthHi + 40.0f, m.depthHi - 40.0f, depth);
        if (m.depthLo == 0) v = smoothstepf(m.depthHi + 40.0f, m.depthHi - 40.0f, depth);
        if (v <= 0) continue;
        float f = 0;
        for (int g = 0; g < CMOB_N; g++) if (m.habitat & (1 << g)) f = std::max(f, ch.fit[g]);
        if (m.habitat & 128) f = std::max(f, 0.35f + 0.4f * fitMax);
        if (m.habitat & 256) { if (nest) f = std::max(f, 1.0f) * 3; }
        v *= f;
        if (s.flags & MF_RARE) v *= 0.25f;
        if (s.temper == MT_HOSTILE) { v *= 0.3f + 0.7f * std::min(1.0f, ch.danger); if (nearStart) v = 0; }
        w[i] = v * std::min(1.0f, ch.spawn);
    }
    int n = 0;
    while (n < cap) {
        float tot = 0;
        for (int i = 0; i < CAVE_MOBS_N; i++) if (w[i] > 0.005f) tot += w[i];
        if (tot <= 0) break;
        float r = (float)(ghash3(x + n * 7919, y, z, seed + 3913) & 0xffffff) / 16777216.0f * tot;
        int best = -1;
        for (int i = 0; i < CAVE_MOBS_N; i++) if (w[i] > 0.005f) { best = i; if ((r -= w[i]) < 0) break; }
        if (best < 0) break;
        const Species& s = SPECIES[CAVE_MOBS[best].species];
        int g = s.groupLo + (int)((hs >> ((n * 5) & 31)) % (uint32_t)(s.groupHi - s.groupLo + 1));
        if (nest && (CAVE_MOBS[best].habitat & 256)) g = std::min(40, g * 2);  // (the nest's swarm)
        out[n++] = {CAVE_MOBS[best].species, std::min(1.0f, w[best]), (uint8_t)g};
        w[best] = 0;
    }
    return n;
}
int Gen::spawnRules(int x, int y, int z, float yt, float tod, SpawnOption* out, int cap) const {
    float w[MOB_N] = {};
    int h = surface(x, z);
    uint32_t hs = ghash3(x, y, z, seed + 3901);
    if (y < h - 6) {  // underground: the cave habitat
        CaveHab ch = caveHabitat(x, y, z);
        if (ch.spawn <= 0) return 0;
        bool nest = ch.theme == CT_NEST || ch.theme == CT_INFESTED_DEPTHS;
        w[MOB_BAT] = ch.fit[CMOB_FLYER] * smoothstepf(900, 300, ch.depth);
        w[MOB_SALAMANDER] = ch.fit[CMOB_AQUATIC];
        w[MOB_FISH] = ch.fit[CMOB_AQUATIC] * 0.5f;
        w[MOB_FUNGAL_CRAWLER] = ch.fit[CMOB_FUNGAL];
        w[MOB_ICE_BEETLE] = ch.fit[CMOB_COLD];
        w[MOB_MAGMA_SLUG] = ch.fit[CMOB_HEAT];
        w[MOB_CRYSTAL_MITE] = ch.fit[CMOB_CRYSTAL];
        w[MOB_CAVE_STALKER] = ch.fit[CMOB_BEAST] * (0.3f + 0.7f * ch.danger);
        w[MOB_CENTIPEDE] = ch.fit[CMOB_BEAST] * smoothstepf(200, 900, ch.depth) * 0.7f;
        w[MOB_CAVE_SPIDER] = (nest ? 1.0f : 0.15f) * ch.fit[CMOB_BEAST];
        for (float& v : w) v *= std::min(1.0f, ch.spawn);
    } else {
        Season se = seasonAt((float)x, (float)z, (float)h, yt);
        float hab[WILD_N], rich = 0;
        habitat((float)x, (float)z, hab, &rich);
        int bb = biomeBase(biome((float)x, (float)z, (float)h));
        float T = se.temp, sea = 0;
        wetAt(*this, (float)x, (float)z, &sea);
        bool water = waterTop(x, z, h) >= h + 1, shore = !water && h <= SEA + 3 && sea > 0.4f;
        River rv = river((float)x, (float)z);
        bool river = rv.d < rv.hw + 1;
        if (water) {
            w[MOB_FISH] = se.frozen ? 0.2f : 1.0f;
            w[MOB_BEAVER] = river && T > 0.15f && T < 0.5f && h > SEA ? 0.4f : 0;
            w[MOB_CROCODILE] = (river || hab[WILD_WET] > 0.5f) && T > 0.66f ? 0.5f : 0;
            w[MOB_FROG] = hab[WILD_WET] * smoothstepf(0.3f, 0.45f, T) * 0.4f;
        } else {
            float graze = hab[WILD_GRAZE], forest = hab[WILD_FOREST], wet = hab[WILD_WET], mtn = hab[WILD_MOUNTAIN];
            float edge = std::min(graze, forest) * 2 + 0.3f * rich;
            float snowCut = se.snow ? 0.5f : 1.0f;  // (grazers thin out under snow)
            auto band = [&](float lo, float hi) { return smoothstepf(lo - 0.05f, lo + 0.05f, T) * smoothstepf(hi + 0.05f, hi - 0.05f, T); };
            w[MOB_CHICKEN] = (0.6f * graze + 0.8f * edge) * band(0.3f, 0.75f) * 0.7f;
            w[MOB_RABBIT] = (graze + 0.5f * edge + 0.3f * hab[WILD_DESERT]) * band(0.1f, 0.8f) * snowCut;
            w[MOB_DEER] = (forest * 0.8f + edge) * band(0.12f, 0.68f) * snowCut;
            w[MOB_BOAR] = forest * band(0.3f, 0.85f);
            w[MOB_WOLF] = (0.6f * forest + 0.4f * graze + 0.6f * hab[WILD_COLD]) * band(-0.2f, 0.6f) * 0.5f;
            w[MOB_FOX] = (edge + 0.3f * hab[WILD_COLD]) * band(0.0f, 0.7f) * 0.5f;
            w[MOB_RAT] = (0.3f + 0.5f * wet) * band(0.2f, 0.95f) * 0.4f;
            w[MOB_BEAR] = forest * band(0.1f, 0.55f) * 0.35f;
            // herds move with the year: summer pasture in the cold lands, winter or wet-season pasture in the warm
            float herdSeason = T < 0.4f ? smoothstepf(0.0f, 0.5f, se.growth) : se.tempBase > 0.62f ? smoothstepf(0.6f, 1.2f, se.rain) : 1.0f;
            w[MOB_HERD] = graze * (bb == BI_SAVANNA || bb == BI_MEADOW || bb == BI_TUNDRA ? 1.0f : 0.4f) * herdSeason * 0.6f;
            w[MOB_GOAT] = mtn * band(0.0f, 0.6f);
            w[MOB_EAGLE] = mtn * 0.3f;
            w[MOB_SNOW_LEOPARD] = mtn * hab[WILD_COLD] * 0.5f + mtn * smoothstepf(0.3f, 0.1f, T) * 0.2f;
            w[MOB_CAMEL] = hab[WILD_DESERT] * 0.5f;
            w[MOB_LIZARD] = (hab[WILD_DESERT] + 0.5f * hab[WILD_TROPIC]) * smoothstepf(0.45f, 0.6f, T);
            w[MOB_FROG] = wet * smoothstepf(0.3f, 0.45f, T) * (river ? 1.0f : 0.6f);
            w[MOB_CRAB] = shore ? smoothstepf(0.3f, 0.55f, T) : 0;
            if (hab[WILD_TROPIC] > 0.3f) { w[MOB_BOAR] += 0.4f * hab[WILD_TROPIC]; w[MOB_HERD] += 0.5f * hab[WILD_TROPIC] * herdSeason; }
        }
        // the time of day and the year: kinds out of their hours are seldom met; out of season, not at all
        int now = tod > 0.27f && tod < 0.73f ? 1 : (tod < 0.21f || tod > 0.79f) ? 2 : 4;
        for (int m = 0; m < MOB_N; m++) {
            const MobDef& d = mobDef(m);
            if (!(d.active & now)) w[m] *= 0.15f;
            if (!(d.seasons & (1 << se.season))) w[m] = 0;
        }
        // the start is safe: no predators within 250 blocks of the spawn point
        v3 sp = spawnPoint();
        float ds = std::hypot(x - sp.x, z - sp.z);
        if (ds < 250) for (int m = 0; m < MOB_N; m++) if (mobDef(m).budget == 2) w[m] = 0;
    }
    // the best few, each with its group size
    int n = 0;
    while (n < cap) {
        int best = -1;
        for (int m = 0; m < MOB_N; m++) if (w[m] > 0.03f && (best < 0 || w[m] > w[best])) best = m;
        if (best < 0) break;
        const MobDef& d = mobDef(best);
        int g = d.groupLo + (int)((hs >> (n * 3)) % (uint32_t)(d.groupHi - d.groupLo + 1));
        out[n++] = {(uint8_t)best, std::min(1.0f, w[best]), (uint8_t)g};
        w[best] = 0;
    }
    return n;
}

// For the tools (cave shots): the nearest cave-shape site of a kind to (x, z), searching out ring by ring: its middle
// and floor in xyz. false if none within maxCells cells.
bool shapeSiteFind(const Gen& g, int kind, int x, int z, int maxCells, int* xyz) {
    int cx0 = fdiv(x, SHAPE_CELL), cz0 = fdiv(z, SHAPE_CELL);
    for (int r = 0; r <= maxCells; r++)
        for (int j = -r; j <= r; j++)
            for (int i = -r; i <= r; i++) {
                if (std::max(std::abs(i), std::abs(j)) != r) continue;
                ShapeSite s = shapeCell(g, cx0 + i, cz0 + j);
                if (!s.on || s.kind != kind) continue;
                xyz[0] = (int)s.x; xyz[1] = (int)s.y; xyz[2] = (int)s.z;
                if (kind == Gen::CT_TUBE_NET || kind == Gen::CT_TALUS || kind == Gen::CT_FISSURE) xyz[1] += (int)(s.H * 0.4f);
                else if (kind == Gen::CT_CATHEDRAL || kind == Gen::CT_COLLAPSE || kind == Gen::CT_SKYLIGHT || kind == Gen::CT_BRIDGE) xyz[1] += (int)(s.H * 0.3f);
                else if (kind == Gen::CT_STEPPED) xyz[1] = (int)(s.y + (2 * s.L / s.r));
                else if (kind == Gen::CT_MAZE) xyz[1] += 1;
                else if (kind == Gen::CT_PIT || kind == Gen::CT_SPIRAL) xyz[1] += 3;
                return true;
            }
    return false;
}

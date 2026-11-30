// Procedural terrain, rivers, biomes, resources, decorations, set pieces and chunk streaming.
#include "world.h"
#include "vkr.h"
#include <algorithm>

const char* BIOME_NAMES[BIOME_COUNT] = {"Meadows", "Forest", "Red Desert", "Highlands", "Snowcaps"};
const char* ITEM_NAMES[IT_COUNT] = {"Wood", "Stone", "Copper", "Iron", "Gold", "Crystal", "Ruby", "Gel", "Berry"};
const v3 ITEM_COLORS[IT_COUNT] = {{0.55f, 0.36f, 0.2f}, {0.6f, 0.6f, 0.62f}, {0.9f, 0.48f, 0.25f}, {0.75f, 0.78f, 0.85f},
                                  {1.0f, 0.8f, 0.2f},   {0.35f, 0.9f, 1.0f},  {1.0f, 0.15f, 0.3f},  {0.5f, 1.0f, 0.4f}, {0.85f, 0.2f, 0.55f}};
//                                   name              hp  rad   hitH  hard item       yield tier tree
const ResDef RES_DEFS[RES_COUNT] = {{"Pine tree", 30, 1.3f, 2.5f, 1.0f, IT_WOOD, 3, 5, 0, true},
                                    {"Oak tree", 30, 1.6f, 2.8f, 1.0f, IT_WOOD, 4, 6, 0, true},
                                    {"Birch tree", 24, 1.2f, 2.5f, 1.0f, IT_WOOD, 3, 4, 0, true},
                                    {"Redwood", 70, 2.0f, 3.5f, 1.2f, IT_WOOD, 8, 12, 0, true},
                                    {"Palm tree", 26, 1.2f, 2.5f, 1.0f, IT_WOOD, 3, 4, 0, true},
                                    {"Cactus", 18, 1.0f, 1.5f, 0.8f, IT_WOOD, 1, 3, 0, true},
                                    {"Snowy pine", 34, 1.3f, 2.5f, 1.0f, IT_WOOD, 3, 5, 0, true},
                                    {"Berry bush", 10, 1.0f, 0.6f, 0.5f, IT_BERRY, 2, 4, 0, false},
                                    {"Boulder", 40, 1.1f, 0.6f, 1.5f, IT_STONE, 3, 5, 0, false},
                                    {"Copper vein", 36, 1.1f, 0.6f, 2.0f, IT_COPPER, 2, 4, 1, false},
                                    {"Iron vein", 40, 1.1f, 0.6f, 3.0f, IT_IRON, 2, 4, 2, false},
                                    {"Gold vein", 40, 1.1f, 0.6f, 3.0f, IT_GOLD, 2, 3, 3, false},
                                    {"Crystal cluster", 45, 1.0f, 0.9f, 4.0f, IT_CRYSTAL, 2, 3, 3, false},
                                    {"Ruby cluster", 45, 1.0f, 0.9f, 4.0f, IT_RUBY, 1, 3, 4, false}};
const char* ARENA_NAMES[ARENA_COUNT] = {"Grove Warden", "Dune Colossus", "Prism Tyrant"};
Arena g_arenas[ARENA_COUNT];
std::unordered_map<int64_t, float> g_edits;

// ---------- noise ----------
static inline float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }
static inline float grad(int x, int y, uint32_t s, float dx, float dy) {
    uint32_t h = hash3(x, y, s);
    float a = (h & 0xffff) * (2 * PI / 65536.0f);
    return std::cos(a) * dx + std::sin(a) * dy;
}
static float perlin(float x, float y, uint32_t s) {
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float xf = x - xi, yf = y - yi;
    float u = fade(xf), v = fade(yf);
    float a = grad(xi, yi, s, xf, yf), b = grad(xi + 1, yi, s, xf - 1, yf);
    float c = grad(xi, yi + 1, s, xf, yf - 1), d = grad(xi + 1, yi + 1, s, xf - 1, yf - 1);
    return lerpf(lerpf(a, b, u), lerpf(c, d, u), v) * 1.41f;
}
static float fbm(float x, float y, int oct, uint32_t s) {
    float sum = 0, amp = 0.5f, f = 1;
    for (int i = 0; i < oct; i++) {
        sum += amp * perlin(x * f, y * f, s + i * 31);
        f *= 2.02f;
        amp *= 0.5f;
    }
    return sum;
}
static float ridged(float x, float y, int oct, uint32_t s) {
    float sum = 0, amp = 0.55f, f = 1, prev = 1;
    for (int i = 0; i < oct; i++) {
        float n = 1.0f - std::fabs(perlin(x * f, y * f, s + i * 17));
        n *= n;
        sum += n * amp * prev;
        prev = clampf(n * 1.4f, 0, 1);
        f *= 2.1f;
        amp *= 0.5f;
    }
    return sum;
}

float terrainBase(float x, float z) {
    float c = fbm(x * 0.0009f, z * 0.0009f, 4, 11);           // continents
    float hills = fbm(x * 0.0045f, z * 0.0045f, 4, 23) * 16;  // rolling hills
    float dunes = 0;
    float mmask = smoothstepf(0.02f, 0.42f, c);
    float r = ridged(x * 0.0026f, z * 0.0026f, 5, 37);
    float mount = r * r * 210 * mmask;
    float h = c * 50 + 10 + hills + mount;
    // Mesa terraces in some regions (classic Bryce look).
    float mesa = smoothstepf(0.18f, 0.42f, fbm(x * 0.0011f + 50, z * 0.0011f, 3, 41));
    if (mesa > 0 && h > 4) {
        float step = 13.0f, q = h / step, fl = std::floor(q), fr = q - fl;
        float terr = (fl + smoothstepf(0.3f, 0.7f, fr)) * step;
        h = lerpf(h, terr, mesa * 0.85f);
    }
    (void)dunes;
    // Rivers: thin winding valleys carved below sea level.
    float wx = x + perlin(x * 0.004f, z * 0.004f, 71) * 60, wz = z + perlin(x * 0.004f + 9, z * 0.004f, 73) * 60;
    float rv = 1.0f - std::fabs(perlin(wx * 0.0013f, wz * 0.0013f, 67));
    float bank = smoothstepf(0.94f, 0.975f, rv) * (1.0f - smoothstepf(110, 170, h));
    if (bank > 0) {
        float bed = lerpf(-3.0f, h * 0.5f, smoothstepf(0.995f, 0.96f, rv));
        h = lerpf(h, std::min(h, bed), bank);
    }
    // Lookout plateau around spawn for the player's first base.
    float d = std::sqrt(x * x + z * z);
    float sp = smoothstepf(140, 50, d);
    h = lerpf(h, 32 + hills * 0.25f, sp);
    return h;
}

static float editAt(float x, float z) {
    if (g_edits.empty()) return 0;
    float gx = x / GRID, gz = z / GRID;
    int ix = (int)std::floor(gx), iz = (int)std::floor(gz);
    float fx = gx - ix, fz = gz - iz;
    auto get = [](int a, int b) { auto it = g_edits.find(gridKey(a, b)); return it == g_edits.end() ? 0.0f : it->second; };
    float a = get(ix, iz), b = get(ix + 1, iz), c = get(ix, iz + 1), d = get(ix + 1, iz + 1);
    if (a == 0 && b == 0 && c == 0 && d == 0) return 0;
    // Match the mesh triangulation (a,c,b / b,c,d split along the b-c diagonal).
    if (fx + fz <= 1) return a + (b - a) * fx + (c - a) * fz;
    return d + (c - d) * (1 - fx) + (b - d) * (1 - fz);
}

float terrainHeight(float x, float z) {
    float h = terrainBase(x, z);
    for (auto& a : g_arenas) {
        if (!a.found) continue;
        float dx = x - a.pos.x, dz = z - a.pos.z, d2 = dx * dx + dz * dz, R = a.radius + 30;
        if (d2 < R * R) h = lerpf(h, a.pos.y, smoothstepf(R, a.radius + 4, std::sqrt(d2)));
    }
    return h + editAt(x, z);
}

v3 terrainNormal(float x, float z) {
    float e = 1.0f;
    float hx = terrainHeight(x + e, z) - terrainHeight(x - e, z);
    float hz = terrainHeight(x, z + e) - terrainHeight(x, z - e);
    return norm({-hx, 2 * e, -hz});
}

static float biomeNoise(float x, float z) { return fbm(x * 0.0016f + 300, z * 0.0016f, 2, 53); }

Biome biomeAt(float x, float z, float h) {
    if (h > 150) return BIOME_SNOW;
    if (h > 80) return BIOME_MOUNTAIN;
    float b = biomeNoise(x, z);
    if (b > 0.22f) return BIOME_DESERT;
    if (b < -0.12f) return BIOME_FOREST;
    return BIOME_PLAINS;
}

static v3 terrainColor(float x, float z, float h, v3 n) {
    float t = biomeNoise(x, z);
    Biome b = biomeAt(x, z, h);
    float steep = 1.0f - n.y;
    float var = fbm(x * 0.02f, z * 0.02f, 2, 91);
    v3 grass = lerp3(v3{0.30f, 0.46f, 0.15f}, v3{0.42f, 0.5f, 0.17f}, clampf(var + 0.5f, 0, 1));
    v3 forest{0.17f, 0.32f, 0.11f}, sand{0.82f, 0.72f, 0.5f}, red{0.72f, 0.36f, 0.2f};
    v3 rock{0.48f, 0.44f, 0.40f}, snow{0.92f, 0.93f, 0.96f}, beach{0.86f, 0.8f, 0.6f}, mud{0.36f, 0.3f, 0.22f};
    v3 ground = lerp3(grass, forest, smoothstepf(-0.02f, -0.18f, t));
    ground = lerp3(ground, lerp3(sand, red, smoothstepf(0.0f, 1.0f, std::fabs(std::sin(h * 0.12f)))), smoothstepf(0.14f, 0.28f, t));
    if (h < 2.5f) ground = lerp3(beach, ground, smoothstepf(1.0f, 2.5f, h));
    if (h < 0) ground = lerp3(mud, v3{0.45f, 0.42f, 0.33f}, clampf(var + 0.5f, 0, 1));
    v3 c = lerp3(ground, b == BIOME_DESERT ? red * 0.85f : rock, smoothstepf(0.22f, 0.42f, steep));
    c = lerp3(c, rock, smoothstepf(70, 110, h) * 0.7f);
    float snowLine = 135 + fbm(x * 0.01f, z * 0.01f, 2, 61) * 20;
    c = lerp3(c, snow, smoothstepf(snowLine, snowLine + 15, h) * smoothstepf(0.55f, 0.25f, steep));
    return c;
}

float raycastTerrain(v3 o, v3 d, float maxDist) {
    float t = 0, step = 0.4f, prevT = 0;
    while (t < maxDist) {
        v3 p = o + d * t;
        if (p.y < terrainHeight(p.x, p.z)) {
            float lo = prevT, hi = t;
            for (int i = 0; i < 8; i++) {
                float m = (lo + hi) * 0.5f;
                v3 q = o + d * m;
                if (q.y < terrainHeight(q.x, q.z)) hi = m; else lo = m;
            }
            return hi;
        }
        prevT = t;
        t += step;
        step = std::min(step * 1.05f, 4.0f);
    }
    return -1;
}

// ---------- set pieces ----------
void findArenas() {
    struct Want { Biome b; float rmin, rmax; float radius; } want[ARENA_COUNT] = {
        {BIOME_FOREST, 280, 1200, 26}, {BIOME_DESERT, 600, 2200, 32}, {BIOME_SNOW, 800, 3500, 34}};
    for (int k = 0; k < ARENA_COUNT; k++) {
        g_arenas[k].found = false;
        for (float r = want[k].rmin; r < want[k].rmax && !g_arenas[k].found; r += 40) {
            int steps = (int)(r * 2 * PI / 60);
            for (int i = 0; i < steps; i++) {
                float a = i * 2 * PI / steps + k * 1.3f;
                float x = std::cos(a) * r, z = std::sin(a) * r;
                float h = terrainBase(x, z);
                if (h < 4) continue;
                Biome b = biomeAt(x, z, h);
                bool ok = b == want[k].b || (k == 2 && b == BIOME_MOUNTAIN && h > 120);
                if (!ok) continue;
                float sl = std::fabs(terrainBase(x + 12, z) - terrainBase(x - 12, z)) + std::fabs(terrainBase(x, z + 12) - terrainBase(x, z - 12));
                if (sl > (k == 2 ? 30.0f : 12.0f)) continue;
                g_arenas[k] = {{x, h, z}, want[k].radius, true};
                break;
            }
        }
        if (!g_arenas[k].found) {  // fallback: place it anyway
            float a = 1.0f + k * 2.1f, r = want[k].rmin;
            float x = std::cos(a) * r, z = std::sin(a) * r;
            g_arenas[k] = {{x, std::max(terrainBase(x, z), 6.0f), z}, want[k].radius, true};
        }
        logf("arena %s at %.0f %.0f %.0f\n", ARENA_NAMES[k], g_arenas[k].pos.x, g_arenas[k].pos.y, g_arenas[k].pos.z);
    }
}

void arenaBoxes(int kind, std::vector<Box>& out) {
    const Arena& a = g_arenas[kind];
    int n = 12;
    for (int i = 0; i < n; i++) {
        if (i == 0) continue;  // entrance gap
        float ang = i * 2 * PI / n;
        v3 p = a.pos + v3{std::cos(ang) * a.radius, 0, std::sin(ang) * a.radius};
        out.push_back({p + v3{-1.2f, -4, -1.2f}, p + v3{1.2f, 12, 1.2f}});
    }
}

void ruinBoxes(const Ruin& r, std::vector<Box>& out) {
    // 16x16 square enclosure, wall thickness 1, height 4, gap in the south wall.
    float s = 8, t = 0.6f, h = 4.0f, b = -3.0f;
    v3 c = r.c;
    out.push_back({c + v3{-s, b, -s - t}, c + v3{s, h, -s + t}});           // north
    out.push_back({c + v3{-s - t, b, -s}, c + v3{-s + t, h, s}});           // west
    out.push_back({c + v3{s - t, b, -s}, c + v3{s + t, h, s}});             // east
    out.push_back({c + v3{-s, b, s - t}, c + v3{-2.5f, h, s + t}});         // south left
    out.push_back({c + v3{2.5f, b, s - t}, c + v3{s, h, s + t}});           // south right
    out.push_back({c + v3{-1.2f, b, -1.2f}, c + v3{1.2f, 0.8f, 1.2f}});     // altar under chest
}
v3 ruinChest(const Ruin& r) { return r.c + v3{0, 0.8f, 0}; }

// ---------- chunks ----------
void World::init() {
    for (int i = TERRAIN_SLOTS - 1; i >= 0; i--) freeSlots.push_back(i);
}

Chunk* World::chunkAt(float x, float z) {
    auto it = chunks.find(key((int)std::floor(x / CHUNK_SIZE), (int)std::floor(z / CHUNK_SIZE)));
    return it == chunks.end() ? nullptr : &it->second;
}

void World::genMesh(Chunk& c, Renderer& r) {
    const int N = TERRAIN_N;
    const float sp = CHUNK_SIZE / (N - 1);
    float ox = c.cx * CHUNK_SIZE, oz = c.cz * CHUNK_SIZE;
    static float H[(TERRAIN_N + 2) * (TERRAIN_N + 2)];
    const int W = N + 2;
    for (int j = 0; j < W; j++)
        for (int i = 0; i < W; i++) H[j * W + i] = terrainHeight(ox + (i - 1) * sp, oz + (j - 1) * sp);
    Vertex* dst = r.terrainSlot(c.slot);
    c.minH = 1e9f;
    c.maxH = -1e9f;
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            float h = H[(j + 1) * W + i + 1];
            float hx = H[(j + 1) * W + i + 2] - H[(j + 1) * W + i];
            float hz = H[(j + 2) * W + i + 1] - H[j * W + i + 1];
            v3 n = norm({-hx, 2 * sp, -hz});
            float x = ox + i * sp, z = oz + j * sp;
            v3 col = terrainColor(x, z, h, n);
            // darken freshly dug ground
            auto it = g_edits.empty() ? g_edits.end() : g_edits.find(gridKey((int)std::lround(x / GRID), (int)std::lround(z / GRID)));
            if (it != g_edits.end() && it->second < -0.3f) col = lerp3(col, v3{0.38f, 0.29f, 0.2f}, clampf(-it->second * 0.5f, 0, 0.8f));
            dst[j * N + i] = {x, h, z, n.x, n.y, n.z, col.x, col.y, col.z};
            c.minH = std::min(c.minH, h);
            c.maxH = std::max(c.maxH, h);
        }
}

static bool nearArena(float x, float z, float extra) {
    for (auto& a : g_arenas) {
        if (!a.found) continue;
        float dx = x - a.pos.x, dz = z - a.pos.z, R = a.radius + extra;
        if (dx * dx + dz * dz < R * R) return true;
    }
    return false;
}

void World::genContent(Chunk& c, double time) {
    float ox = c.cx * CHUNK_SIZE, oz = c.cz * CHUNK_SIZE;
    c.res.clear();
    c.decor.clear();
    c.ruins.clear();
    // Ruin?
    {
        float x = ox + CHUNK_SIZE * 0.5f, z = oz + CHUNK_SIZE * 0.5f;
        float h = terrainHeight(x, z);
        float dist = std::sqrt(x * x + z * z);
        if (hash3(c.cx, c.cz, 555) % 100 < 4 && h > 3 && dist > 180 && !nearArena(x, z, 40)) {
            float sl = std::fabs(terrainHeight(x + 8, z) - terrainHeight(x - 8, z)) + std::fabs(terrainHeight(x, z + 8) - terrainHeight(x, z - 8));
            if (sl < 6) {
                Ruin r{};
                r.c = {x, h, z};
                r.id = hash3(c.cx, c.cz, 556);
                r.tier = dist < 700 ? 0 : (dist < 1400 ? 1 : 2);
                c.ruins.push_back(r);
            }
        }
    }
    auto blocked = [&](float x, float z) {
        if (nearArena(x, z, 6)) return true;
        for (auto& r : c.ruins)
            if (std::fabs(x - r.c.x) < 11 && std::fabs(z - r.c.z) < 11) return true;
        return std::sqrt(x * x + z * z) < 30;  // keep spawn clearing open
    };
    Rng rng(hash3(c.cx, c.cz, 777));
    for (int k = 0; k < 40; k++) {
        float x = ox + rng.range(1, CHUNK_SIZE - 1), z = oz + rng.range(1, CHUNK_SIZE - 1);
        float roll = rng.f(), roll2 = rng.f();
        float h = terrainHeight(x, z);
        if (h < 1.2f || blocked(x, z)) continue;
        v3 n = terrainNormal(x, z);
        Biome b = biomeAt(x, z, h);
        int type = -1;
        bool steep = n.y < 0.8f;
        switch (b) {
        case BIOME_FOREST:
            if (!steep && roll < 0.62f) type = roll2 < 0.4f ? RES_PINE : (roll2 < 0.62f ? RES_OAK : (roll2 < 0.8f ? RES_REDWOOD : RES_BIRCH));
            else if (roll < 0.7f) type = RES_BERRY;
            else if (roll < 0.8f) type = RES_ROCK;
            else if (roll < 0.85f) type = RES_COPPER;
            break;
        case BIOME_PLAINS:
            if (!steep && roll < 0.2f) type = roll2 < 0.5f ? RES_OAK : RES_BIRCH;
            else if (roll < 0.27f) type = RES_BERRY;
            else if (roll < 0.38f) type = RES_ROCK;
            else if (roll < 0.46f) type = RES_COPPER;
            else if (roll < 0.48f) type = RES_IRON;
            break;
        case BIOME_DESERT:
            if (roll < 0.13f) type = RES_ROCK;
            else if (roll < 0.22f) type = RES_COPPER;
            else if (roll < 0.29f) type = RES_GOLD;
            else if (roll < 0.32f) type = RES_RUBY;
            else if (!steep && roll < 0.42f) type = h < 8 ? RES_PALM : RES_CACTUS;
            break;
        case BIOME_MOUNTAIN:
            if (roll < 0.2f) type = RES_ROCK;
            else if (roll < 0.32f) type = RES_IRON;
            else if (roll < 0.37f) type = RES_GOLD;
            else if (roll < 0.41f) type = RES_CRYSTAL;
            else if (!steep && roll < 0.52f) type = roll2 < 0.7f ? RES_PINE : RES_BIRCH;
            break;
        case BIOME_SNOW:
            if (roll < 0.12f) type = RES_ROCK;
            else if (roll < 0.2f) type = RES_CRYSTAL;
            else if (roll < 0.23f) type = RES_RUBY;
            else if (roll < 0.28f) type = RES_IRON;
            else if (!steep && roll < 0.4f) type = RES_SNOWPINE;
            break;
        default: break;
        }
        if (type < 0) continue;
        Resource res{};
        res.type = (uint8_t)type;
        res.scale = RES_DEFS[type].tree ? rng.range(0.8f, 1.35f) : rng.range(0.7f, 1.3f);
        if (type == RES_REDWOOD) res.scale = rng.range(1.0f, 1.4f);
        res.pos = {x, h - 0.15f * res.scale, z};
        res.yaw = rng.range(0, 2 * PI);
        res.hp = RES_DEFS[type].hp;
        res.id = hash3(c.cx * 131 + k, c.cz, 999);
        res.alive = true;
        auto it = depleted.find(res.id);
        if (it != depleted.end()) {
            if (it->second > time) res.alive = false;
            else depleted.erase(it);
        }
        c.res.push_back(res);
    }
    // Extra tree pass: dense groves and scattered trees (ores stay as rare as before).
    Rng tr(hash3(c.cx, c.cz, 2468));
    for (int k = 0; k < 70; k++) {
        float x = ox + tr.range(1, CHUNK_SIZE - 1), z = oz + tr.range(1, CHUNK_SIZE - 1);
        float roll = tr.f(), roll2 = tr.f(), sc = tr.f(), yaw = tr.range(0, 2 * PI);
        float h = terrainHeight(x, z);
        if (h < 1.2f || blocked(x, z)) continue;
        if (terrainNormal(x, z).y < 0.8f) continue;
        Biome b = biomeAt(x, z, h);
        float grove = clampf(perlin(x * 0.012f, z * 0.012f, 919) * 1.5f + 0.5f, 0, 1);  // clumps
        float density = b == BIOME_FOREST ? 0.55f + 0.45f * grove : b == BIOME_PLAINS ? 0.08f + 0.4f * grove * grove
                      : b == BIOME_MOUNTAIN ? 0.25f * grove : b == BIOME_SNOW ? 0.2f * grove : 0.05f;
        if (roll > density) continue;
        int type;
        switch (b) {
        case BIOME_FOREST: type = roll2 < 0.4f ? RES_PINE : roll2 < 0.62f ? RES_OAK : roll2 < 0.78f ? RES_REDWOOD : RES_BIRCH; break;
        case BIOME_PLAINS: type = roll2 < 0.5f ? RES_OAK : roll2 < 0.85f ? RES_BIRCH : RES_PINE; break;
        case BIOME_MOUNTAIN: type = roll2 < 0.75f ? RES_PINE : RES_BIRCH; break;
        case BIOME_SNOW: type = RES_SNOWPINE; break;
        default: type = h < 8 ? RES_PALM : RES_CACTUS; break;
        }
        Resource res{};
        res.type = (uint8_t)type;
        res.scale = 0.8f + 0.55f * sc;
        if (type == RES_REDWOOD) res.scale = 1.0f + 0.4f * sc;
        res.pos = {x, h - 0.15f * res.scale, z};
        res.yaw = yaw;
        res.hp = RES_DEFS[type].hp;
        res.id = hash3(c.cx * 977 + k, c.cz, 1999);
        res.alive = true;
        auto it = depleted.find(res.id);
        if (it != depleted.end()) {
            if (it->second > time) res.alive = false;
            else depleted.erase(it);
        }
        c.res.push_back(res);
    }
    // Decorations: grass, flowers, shrubs, pebbles, reeds.
    Rng dr(hash3(c.cx, c.cz, 4321));
    static const v3 FLOWERS[6] = {{1.0f, 0.95f, 0.3f}, {0.95f, 0.3f, 0.35f}, {0.7f, 0.45f, 1.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 0.55f, 0.15f}, {0.4f, 0.6f, 1.0f}};
    for (int k = 0; k < 520; k++) {
        float x = ox + dr.range(0, CHUNK_SIZE), z = oz + dr.range(0, CHUNK_SIZE);
        float roll = dr.f();
        float h = terrainHeight(x, z);
        if (nearArena(x, z, 0)) { dr.f(); continue; }
        Biome b = biomeAt(x, z, h);
        Decor d{};
        d.pos = {x, h, z};
        d.yaw = dr.range(0, 2 * PI);
        d.scale = dr.range(0.7f, 1.3f);
        float patch = perlin(x * 0.05f, z * 0.05f, 811);
        if (h < 0.3f) {
            if (h > -1.2f && roll < 0.25f) { d.type = DEC_REED; d.col = {0.35f, 0.45f, 0.18f}; c.decor.push_back(d); }
            continue;
        }
        v3 n = terrainNormal(x, z);
        if (n.y < 0.75f) { if (roll < 0.04f) { d.type = DEC_PEBBLE; d.col = {0.5f, 0.48f, 0.45f}; c.decor.push_back(d); } continue; }
        switch (b) {
        case BIOME_PLAINS:
        case BIOME_FOREST:
            if (roll < 0.78f) { d.type = DEC_GRASS; d.col = lerp3(v3{0.25f, 0.45f, 0.12f}, v3{0.45f, 0.55f, 0.18f}, dr.f()); }
            else if (roll < 0.78f + 0.2f * clampf(patch + 0.4f, 0, 1)) { d.type = DEC_FLOWER; d.col = FLOWERS[(hash3((int)(x / 9), (int)(z / 9), 3) + dr.irange(0, 1)) % 6]; }
            else if (roll < 0.985f) { d.type = DEC_SHRUB; d.col = {0.2f, 0.38f, 0.14f}; }
            else { d.type = DEC_PEBBLE; d.col = {0.55f, 0.53f, 0.5f}; }
            break;
        case BIOME_DESERT:
            if (roll < 0.06f) { d.type = DEC_SHRUB; d.col = {0.5f, 0.45f, 0.25f}; }
            else if (roll < 0.1f) { d.type = DEC_PEBBLE; d.col = {0.6f, 0.38f, 0.25f}; }
            else continue;
            break;
        case BIOME_MOUNTAIN:
            if (roll < 0.35f) { d.type = DEC_GRASS; d.col = {0.4f, 0.45f, 0.25f}; }
            else if (roll < 0.4f) { d.type = DEC_FLOWER; d.col = FLOWERS[2 + (k & 1)]; }
            else if (roll < 0.48f) { d.type = DEC_PEBBLE; d.col = {0.5f, 0.48f, 0.45f}; }
            else continue;
            break;
        case BIOME_SNOW:
            if (roll < 0.04f) { d.type = DEC_PEBBLE; d.col = {0.6f, 0.62f, 0.66f}; }
            else continue;
            break;
        default: continue;
        }
        c.decor.push_back(d);
    }
}

void World::remesh(Renderer& r, Chunk& c) {
    if (freeSlots.empty()) return;
    int old = c.slot;
    c.slot = freeSlots.back();
    freeSlots.pop_back();
    genMesh(c, r);
    if (old >= 0) pendingFree.push_back({old, r.frameNo});
    for (auto& res : c.res) res.pos.y = terrainHeight(res.pos.x, res.pos.z) - 0.15f * res.scale;
    for (auto& d : c.decor) d.pos.y = terrainHeight(d.pos.x, d.pos.z);
}

void World::dig(Renderer& r, v3 p, float radius, float amount) {
    int x0 = (int)std::floor((p.x - radius) / GRID), x1 = (int)std::ceil((p.x + radius) / GRID);
    int z0 = (int)std::floor((p.z - radius) / GRID), z1 = (int)std::ceil((p.z + radius) / GRID);
    for (int z = z0; z <= z1; z++)
        for (int x = x0; x <= x1; x++) {
            float dx = x * GRID - p.x, dz = z * GRID - p.z;
            float d = std::sqrt(dx * dx + dz * dz);
            if (d > radius) continue;
            float k = 1.0f - d / radius;
            float& e = g_edits[gridKey(x, z)];
            e = clampf(e - amount * k, -24.0f, 24.0f);
        }
    // Rebuild chunks overlapping the edit (including shared border vertices).
    int c0 = (int)std::floor((p.x - radius - GRID * 2) / CHUNK_SIZE), c1 = (int)std::floor((p.x + radius + GRID * 2) / CHUNK_SIZE);
    int d0 = (int)std::floor((p.z - radius - GRID * 2) / CHUNK_SIZE), d1 = (int)std::floor((p.z + radius + GRID * 2) / CHUNK_SIZE);
    for (int cz = d0; cz <= d1; cz++)
        for (int cx = c0; cx <= c1; cx++) {
            auto it = chunks.find(key(cx, cz));
            if (it != chunks.end()) remesh(r, it->second);
        }
}

void World::update(Renderer& r, v3 center, double time, int budget) {
    int ccx = (int)std::floor(center.x / CHUNK_SIZE), ccz = (int)std::floor(center.z / CHUNK_SIZE);
    for (size_t i = 0; i < pendingFree.size();) {
        if (r.frameNo > pendingFree[i].second + FRAMES + 1) {
            freeSlots.push_back(pendingFree[i].first);
            pendingFree[i] = pendingFree.back();
            pendingFree.pop_back();
        } else i++;
    }
    for (auto it = chunks.begin(); it != chunks.end();) {
        int dx = it->second.cx - ccx, dz = it->second.cz - ccz;
        if (dx * dx + dz * dz > (VIEW_CHUNKS + 2) * (VIEW_CHUNKS + 2)) {
            if (it->second.slot >= 0) pendingFree.push_back({it->second.slot, r.frameNo});
            it = chunks.erase(it);
        } else ++it;
    }
    struct Want { int cx, cz, d; };
    std::vector<Want> want;
    for (int dz = -VIEW_CHUNKS; dz <= VIEW_CHUNKS; dz++)
        for (int dx = -VIEW_CHUNKS; dx <= VIEW_CHUNKS; dx++) {
            int d = dx * dx + dz * dz;
            if (d > VIEW_CHUNKS * VIEW_CHUNKS) continue;
            if (chunks.count(key(ccx + dx, ccz + dz))) continue;
            want.push_back({ccx + dx, ccz + dz, d});
        }
    std::sort(want.begin(), want.end(), [](const Want& a, const Want& b) { return a.d < b.d; });
    for (auto& w : want) {
        if (budget-- <= 0 || freeSlots.empty()) break;
        Chunk c;
        c.cx = w.cx;
        c.cz = w.cz;
        c.slot = freeSlots.back();
        freeSlots.pop_back();
        genMesh(c, r);
        genContent(c, time);
        chunks.emplace(key(w.cx, w.cz), std::move(c));
    }
}

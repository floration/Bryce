// Procedural terrain, biomes, resources and chunk streaming.
#include "world.h"
#include "vkr.h"
#include <algorithm>

const char* BIOME_NAMES[BIOME_COUNT] = {"Meadows", "Forest", "Red Desert", "Highlands", "Snowcaps"};
const char* ITEM_NAMES[IT_COUNT] = {"Wood", "Stone", "Copper", "Iron", "Gold", "Crystal", "Ruby", "Gel"};
const v3 ITEM_COLORS[IT_COUNT] = {{0.55f, 0.36f, 0.2f}, {0.6f, 0.6f, 0.62f}, {0.9f, 0.48f, 0.25f}, {0.75f, 0.78f, 0.85f},
                                  {1.0f, 0.8f, 0.2f}, {0.35f, 0.9f, 1.0f}, {1.0f, 0.15f, 0.3f}, {0.5f, 1.0f, 0.4f}};
//                                  name        hp  rad  hitH hard  item        yield
const ResDef RES_DEFS[RES_COUNT] = {{"Pine tree", 30, 1.3f, 2.5f, 1.0f, IT_WOOD, 3, 5},
                                    {"Oak tree", 30, 1.6f, 2.8f, 1.0f, IT_WOOD, 4, 6},
                                    {"Boulder", 40, 1.1f, 0.6f, 1.5f, IT_STONE, 3, 5},
                                    {"Copper vein", 36, 1.1f, 0.6f, 2.0f, IT_COPPER, 2, 4},
                                    {"Iron vein", 40, 1.1f, 0.6f, 3.0f, IT_IRON, 2, 4},
                                    {"Gold vein", 40, 1.1f, 0.6f, 3.0f, IT_GOLD, 1, 3},
                                    {"Crystal cluster", 45, 1.0f, 0.9f, 4.0f, IT_CRYSTAL, 1, 3},
                                    {"Ruby cluster", 45, 1.0f, 0.9f, 4.0f, IT_RUBY, 1, 2}};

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

float terrainHeight(float x, float z) {
    float c = fbm(x * 0.0009f, z * 0.0009f, 4, 11);           // continents
    float hills = fbm(x * 0.0045f, z * 0.0045f, 4, 23) * 16;  // rolling hills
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
    // Gentle plateau around spawn for the player's first base.
    float d = std::sqrt(x * x + z * z);
    float sp = smoothstepf(140, 50, d);
    h = lerpf(h, 32 + hills * 0.25f, sp);  // raised lookout plateau with a view
    return h;
}

v3 terrainNormal(float x, float z) {
    float e = 1.0f;
    float hx = terrainHeight(x + e, z) - terrainHeight(x - e, z);
    float hz = terrainHeight(x, z + e) - terrainHeight(x, z - e);
    return norm({-hx, 2 * e, -hz});
}

Biome biomeAt(float x, float z, float h) {
    if (h > 150) return BIOME_SNOW;
    if (h > 80) return BIOME_MOUNTAIN;
    float b = fbm(x * 0.0016f + 300, z * 0.0016f, 2, 53);
    if (b > 0.22f) return BIOME_DESERT;
    if (b < -0.12f) return BIOME_FOREST;
    return BIOME_PLAINS;
}

static v3 terrainColor(float x, float z, float h, v3 n) {
    Biome b = biomeAt(x, z, h);
    float steep = 1.0f - n.y;
    v3 grass{0.30f, 0.45f, 0.16f}, forest{0.18f, 0.34f, 0.12f}, sand{0.82f, 0.72f, 0.5f}, red{0.72f, 0.36f, 0.2f};
    v3 rock{0.48f, 0.44f, 0.40f}, snow{0.92f, 0.93f, 0.96f}, beach{0.86f, 0.8f, 0.6f};
    float t = fbm(x * 0.0016f + 300, z * 0.0016f, 2, 53);
    v3 ground = lerp3(grass, forest, smoothstepf(-0.02f, -0.18f, t));
    ground = lerp3(ground, lerp3(sand, red, smoothstepf(0.0f, 1.0f, std::fabs(std::sin(h * 0.12f)))), smoothstepf(0.14f, 0.28f, t));
    if (h < 2.5f) ground = lerp3(beach, ground, smoothstepf(1.0f, 2.5f, h));
    if (h < 0) ground = v3{0.5f, 0.45f, 0.35f};
    v3 c = lerp3(ground, b == BIOME_DESERT ? red * 0.85f : rock, smoothstepf(0.22f, 0.42f, steep));
    c = lerp3(c, rock, smoothstepf(70, 110, h) * 0.7f);
    float snowLine = 135 + fbm(x * 0.01f, z * 0.01f, 2, 61) * 20;
    c = lerp3(c, snow, smoothstepf(snowLine, snowLine + 15, h) * smoothstepf(0.55f, 0.25f, steep));
    return c;
}

float raycastTerrain(v3 o, v3 d, float maxDist) {
    float t = 0, step = 0.5f;
    float prevT = 0;
    while (t < maxDist) {
        v3 p = o + d * t;
        if (p.y < terrainHeight(p.x, p.z)) {
            float lo = prevT, hi = t;  // refine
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

// ---------- chunks ----------
void World::init() {
    for (int i = TERRAIN_SLOTS - 1; i >= 0; i--) freeSlots.push_back(i);
}

Chunk* World::chunkAt(float x, float z) {
    auto it = chunks.find(key((int)std::floor(x / CHUNK_SIZE), (int)std::floor(z / CHUNK_SIZE)));
    return it == chunks.end() ? nullptr : &it->second;
}

void World::generate(Chunk& c, Renderer& r, double time) {
    const int N = TERRAIN_N;
    const float sp = CHUNK_SIZE / (N - 1);
    float ox = c.cx * CHUNK_SIZE, oz = c.cz * CHUNK_SIZE;
    // Heights with a 1-vertex border for normals.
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
            dst[j * N + i] = {x, h, z, n.x, n.y, n.z, col.x, col.y, col.z};
            c.minH = std::min(c.minH, h);
            c.maxH = std::max(c.maxH, h);
        }
    // Resources
    c.res.clear();
    Rng rng(hash3(c.cx, c.cz, 777));
    int attempts = 34;
    for (int k = 0; k < attempts; k++) {
        float x = ox + rng.range(1, CHUNK_SIZE - 1), z = oz + rng.range(1, CHUNK_SIZE - 1);
        float roll = rng.f(), roll2 = rng.f();
        float h = terrainHeight(x, z);
        if (h < 1.2f) continue;
        v3 n = terrainNormal(x, z);
        Biome b = biomeAt(x, z, h);
        int type = -1;
        bool steep = n.y < 0.8f;
        if (std::sqrt(x * x + z * z) < 30) continue;  // keep spawn clearing open
        switch (b) {
        case BIOME_FOREST:
            if (!steep && roll < 0.7f) type = roll2 < 0.5f ? RES_PINE : RES_OAK;
            else if (roll < 0.82f) type = RES_ROCK;
            else if (roll < 0.86f) type = RES_COPPER;
            break;
        case BIOME_PLAINS:
            if (!steep && roll < 0.22f) type = roll2 < 0.3f ? RES_PINE : RES_OAK;
            else if (roll < 0.36f) type = RES_ROCK;
            else if (roll < 0.43f) type = RES_COPPER;
            else if (roll < 0.45f) type = RES_IRON;
            break;
        case BIOME_DESERT:
            if (roll < 0.14f) type = RES_ROCK;
            else if (roll < 0.24f) type = RES_COPPER;
            else if (roll < 0.30f) type = RES_GOLD;
            else if (roll < 0.32f) type = RES_RUBY;
            else if (!steep && roll < 0.35f) type = RES_PINE;
            break;
        case BIOME_MOUNTAIN:
            if (roll < 0.2f) type = RES_ROCK;
            else if (roll < 0.32f) type = RES_IRON;
            else if (roll < 0.36f) type = RES_GOLD;
            else if (roll < 0.40f) type = RES_CRYSTAL;
            else if (!steep && roll < 0.5f) type = RES_PINE;
            break;
        case BIOME_SNOW:
            if (roll < 0.12f) type = RES_ROCK;
            else if (roll < 0.2f) type = RES_CRYSTAL;
            else if (roll < 0.25f) type = RES_IRON;
            break;
        default: break;
        }
        if (type < 0) continue;
        Resource res{};
        res.type = (uint8_t)type;
        res.scale = type <= RES_OAK ? rng.range(0.8f, 1.35f) : rng.range(0.7f, 1.3f);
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
}

void World::update(Renderer& r, v3 center, double time, int budget) {
    int ccx = (int)std::floor(center.x / CHUNK_SIZE), ccz = (int)std::floor(center.z / CHUNK_SIZE);
    // Recycle slots freed long enough ago that the GPU is done with them.
    for (size_t i = 0; i < pendingFree.size();) {
        if (r.frameNo > pendingFree[i].second + FRAMES + 1) {
            freeSlots.push_back(pendingFree[i].first);
            pendingFree[i] = pendingFree.back();
            pendingFree.pop_back();
        } else i++;
    }
    // Evict far chunks.
    for (auto it = chunks.begin(); it != chunks.end();) {
        int dx = it->second.cx - ccx, dz = it->second.cz - ccz;
        if (dx * dx + dz * dz > (VIEW_CHUNKS + 2) * (VIEW_CHUNKS + 2)) {
            if (it->second.slot >= 0) pendingFree.push_back({it->second.slot, r.frameNo});
            it = chunks.erase(it);
        } else ++it;
    }
    // Generate missing chunks nearest first.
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
        generate(c, r, time);
        chunks.emplace(key(w.cx, w.cz), std::move(c));
    }
}

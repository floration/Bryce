// Weather by place, made visible and audible, and the sound of the world around the player.
//   - The place: every few seconds the land under the player (rain, wind, sand, temperature, the season, the
//     biome) sets how the weather leans (sky.cpp picks it): fog in cloud forests, rainforests and on cool coasts,
//     downpours in the tropics' wet season, sandstorms over dry sandy wind-swept ground, thunderstorms mostly in
//     warm weather. Where it is freezing, rain falls as snow, and snow in a storm or hard wind is a blizzard.
//   - Seen: rain streaks slanted by the wind, drifting snowflakes, blowing sand, thick fog and dust (grey or tan),
//     lightning bolts with a flash; nothing falls under a roof or in a cave.
//   - Heard: thunder after the flash (later the farther the bolt), and the Ambience for the mixer (audio.cpp):
//     wind (stronger high up and in storms), rain (duller under a roof), the sea, running water, caves and lava,
//     birdsong by day in leafy places, crickets and frogs at night, cicadas on hot days, owls in night woods;
//     the player's footsteps by ground, splashes, and the hurt grunt.
#include "bryce.h"
#include "biomes.h"
#include <algorithm>
#include <cmath>
#include <cstring>

extern float g_storm, g_fogW, g_dust, g_localWind;
extern float g_yearT;  // (mesh.cpp: the year as drawn)
extern float g_wxFoggy, g_wxTropicWet, g_wxSandy, g_wxSeasonRain, g_wxTemp;
extern const char* g_weatherName;

namespace {
// the place, sampled now and then
float g_veg = 0.5f, g_moist = 0.5f;
bool g_seasonSnow = false;
int g_biome = 0;
// the player's shelter: under a roof (rain falls elsewhere), and how deep underground
bool g_roofed = false;
float g_depth = 0;
// lightning
float g_flash = 0, g_boltT = 0, g_nextStrike = 8;
dv3 g_bolt;
uint32_t g_boltSeed = 1;
// the ambience counts (smoothed)
float g_water = 0, g_sea = 0, g_lava = 0, g_leaves = 0;
uint32_t g_rng = 0xC0FFEE11u;
float frand() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (g_rng & 0xFFFFFF) / 16777216.0f; }
float hashf(uint32_t a, uint32_t b) { uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u; h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; return (h & 0xFFFFFF) / 16777216.0f; }

bool snowing() { return g_wxTemp < 0.21f; }  // (snow lies below 0.2: gen.cpp seasonAt)
// hail: in some thunderstorms in mild weather, a few minutes of it (the stones hurt out in the open)
float hailNow() {
    if (g_storm < 0.5f || g_wxTemp < 0.25f || g_wxTemp > 0.72f) return 0;
    double slot = std::floor(g_time / 300.0), f = g_time / 300.0 - slot;
    if (hashf((uint32_t)(int64_t)slot, 99) > 0.45f || f < 0.25 || f > 0.6) return 0;
    return std::min(1.0f, (g_storm - 0.5f) * 3) * (float)std::min(1.0, std::min(f - 0.25, 0.6 - f) * 30);
}
bool blizzard() { return snowing() && g_rain > 0.35f && (g_storm > 0.3f || g_localWind > 0.6f); }
// the wind's direction (it veers slowly) and strength in blocks a second, for falling things
v3 windVec() {
    float a = (float)(g_time * 0.004) + 1.3f;
    float s = 1.5f + 6 * g_localWind + 10 * g_storm + (blizzard() ? 9 : 0) + 12 * g_dust;
    return {std::cos(a) * s, 0, std::sin(a) * s};
}
bool loadedCol(int x, int z) { return W.chunk(fdiv(x, CS), fdiv(z, CS), false) != nullptr; }
bool openSky(int x, int y, int z) { return loadedCol(x, z) && y > W.skyTop(x, z); }

void samplePlace() {
    float x = (float)PL.pos.x, z = (float)PL.pos.z;
    Gen::Fields F = W.gen.fields(x, z);
    Gen::Season S = W.gen.seasonAt(x, z, std::max((float)PL.pos.y, F.height), g_yearT);  // (g_yearT: the year as drawn, so -year T gives its weather and cold too)
    g_veg = F.veg; g_moist = F.moist; g_biome = F.biome; g_seasonSnow = S.snow;
    g_wxTemp = S.temp;
    g_wxSeasonRain = S.rain;
    const char* bn = biomeDef(F.biome).name;
    auto has = [&](const char* w) { return strstr(bn, w) != nullptr; };
    float foggy = 0;
    if (has("cloud forest")) foggy = 1.0f;
    else if (has("rainforest") || has("fern gully") || has("fjord") || has("moor") || has("bog") || has("fen") || has("muskeg")) foggy = 0.55f;
    else if (has("coast") || has("cliffs") || has("machair") || has("lagoon") || has("marsh") || has("swamp") || has("bayou") || has("floodplain")) foggy = 0.35f;
    foggy = std::max(foggy, 0.25f * smoothstepf(0.55f, 0.9f, F.moist) * (1 - smoothstepf(0.6f, 0.75f, S.temp)));
    if (has("desert") && !has("polar")) foggy *= 0.2f;
    if (has("skeleton coast")) foggy = 0.8f;  // (the fog desert)
    g_wxFoggy = foggy;
    float tropic = smoothstepf(0.62f, 0.8f, S.tempBase);
    g_wxTropicWet = tropic * smoothstepf(0.95f, 1.5f, S.rain) * smoothstepf(0.3f, 0.7f, F.rain);
    g_wxSandy = smoothstepf(0.35f, 0.75f, F.sand) * (1 - smoothstepf(0.15f, 0.4f, F.rain)) * (S.temp > 0.3f ? 1.0f : 0.3f);
}

// the ground under a foot: its sound
int stepSound(BlockId b) {
    if (b == B_AIR || b >= B_COUNT) return SND_STEP_GRASS;
    const char* n = BLOCKS[b].name;
    if (isLiquid(b) || isWaterPlant(b)) return SND_STEP_WATER;
    if (isLog(b) || b == B_PLANKS || strstr(n, "plank") || strstr(n, "wood")) return SND_STEP_WOOD;
    if (b == B_SNOW || strstr(n, "snow") || strstr(n, "ice") || strstr(n, "Ice") || strstr(n, "Snow")) return SND_STEP_SNOW;
    if (strstr(n, "sand") || strstr(n, "Sand") || strstr(n, "gravel") || strstr(n, "Gravel") || strstr(n, "ash")) return SND_STEP_SAND;
    if (isRock(b) || isHostRock(b) || b == B_COBBLE || b == B_STONE || strstr(n, "stone") || strstr(n, "Stone") || strstr(n, "brick") || strstr(n, "ore")) return SND_STEP_STONE;
    if ((b == B_GRASS || b == B_DIRT) && g_seasonSnow) return SND_STEP_SNOW;
    return SND_STEP_GRASS;
}

void footsteps(float dt) {
    static dv3 last = PL.pos;
    static float walked = 0, lastHp = 100;
    static bool wasGround = true, wasWater = false;
    dv3 d = PL.pos - last;
    last = PL.pos;
    if (g_spectator || PL.hp <= 0) { walked = 0; lastHp = PL.hp; wasGround = true; return; }
    // the hurt grunt (any harm: bites, falls, drowning ...)
    if (PL.hp < lastHp - 2.5f) sndPlay(SND_HURT, 0.8f, 0.9f + 0.2f * frand());
    lastHp = PL.hp;
    // into water: a splash by how hard you went in
    if (PL.inWater && !wasWater && std::fabs(PL.vel.y) > 2) sndPlay(SND_SPLASH, std::min(1.0f, std::fabs(PL.vel.y) / 12), 0.9f + 0.2f * frand());
    wasWater = PL.inWater;
    int fx = (int)std::floor(PL.pos.x), fz = (int)std::floor(PL.pos.z), fy = (int)std::floor(PL.pos.y - 0.05);
    // landing
    if (PL.onGround && !wasGround) sndPlay(stepSound(W.get(fx, fy, fz)), 0.7f, 0.8f);
    wasGround = PL.onGround;
    if (!PL.onGround && !PL.inWater) return;
    walked += (float)std::sqrt(d.x * d.x + d.z * d.z);
    float stride = PL.inWater ? 1.8f : 1.9f;
    if (walked > stride) {
        walked = 0;
        int s = PL.inWater ? SND_STEP_WATER : stepSound(W.get(fx, fy, fz));
        if (s == SND_STEP_GRASS && isCover(W.get(fx, fy + 1, fz))) s = SND_STEP_GRASS;
        sndPlay(s, PL.inWater ? 0.5f : 0.45f, 0.85f + 0.3f * frand(), (frand() - 0.5f) * 0.2f);
    }
    (void)dt;
}

// The world around the player for the mixer: counted from blocks near the eye, a few dozen a frame.
void ambience(float dt) {
    int ex = (int)std::floor(g_eye.x), ey = (int)std::floor(g_eye.y), ez = (int)std::floor(g_eye.z);
    if (!loadedCol(ex, ez)) return;
    int sky = W.skyTop(ex, ez);
    g_roofed = ey < sky || W.roofOver(ex, ey, ez);  // (a slab or stair roof counts)
    int top = W.topSolid(ex, ez);
    g_depth = std::max(0.0f, (float)(top - ey));
    // sample: water (sea level water counts as sea), lava, leaves, open sky around
    int water = 0, sea = 0, lava = 0, leaves = 0, n = 48;
    for (int i = 0; i < n; i++) {
        float a = frand() * 6.2831853f, r = 2 + frand() * 26;
        int x = ex + (int)(std::cos(a) * r), z = ez + (int)(std::sin(a) * r), y = ey + (int)((frand() - 0.6f) * 16);
        if (!loadedCol(x, z)) continue;
        BlockId b = W.get(x, y, z);
        if (isWaterLike(b) || b == B_WATER) { water++; if (y <= SEA + 1 && y >= SEA - 3 && !g_roofed) sea++; }
        else if (isLava(b)) lava++;
        else if (isLeaves(b)) leaves++;
    }
    float k = std::min(1.0f, dt * 2);
    g_water += (water / (float)n - g_water) * k;
    g_sea += (sea / (float)n - g_sea) * k;
    g_lava += (lava / (float)n - g_lava) * k;
    g_leaves += (leaves / (float)n - g_leaves) * k;

    Ambience A;
    float t = g_sunT;
    bool dayB = t > 0.22f && t < 0.78f;
    float dawn = std::max(0.0f, 1 - std::fabs(t - 0.27f) / 0.06f);  // the dawn chorus
    float dusk = std::max(0.0f, 1 - std::fabs(t - 0.77f) / 0.06f);
    float under = std::min(1.0f, g_depth / 10.0f);   // 0 on the surface .. 1 well underground
    float out = 1 - under;
    bool headWet = PL.headInWater;
    float temp = g_wxTemp;
    float wet = g_rain * (snowing() ? 0 : 1);
    float life = out * (1 - 0.7f * wet) * (1 - 0.8f * g_dust) * (blizzard() ? 0.1f : 1.0f);
    // wind: the place's windiness, height, the storm; a draft in caves
    float alt = smoothstepf(40, 600, (float)g_eye.y);
    A.wind = out * (0.12f + 0.3f * g_localWind + 0.35f * alt + 0.45f * g_storm + (blizzard() ? 0.6f : 0) + 0.7f * g_dust) * (g_roofed && !under ? 0.5f : 1) + under * 0.03f;
    A.gust = std::min(1.0f, g_storm + (blizzard() ? 1 : 0) + g_dust);
    A.rain = g_roofed ? 0 : wet * out;
    A.roof = g_roofed ? wet * out * (1 - std::min(1.0f, g_depth / 4)) : 0;
    A.surf = std::min(1.0f, g_sea * 3.5f) * out;
    A.stream = std::min(1.0f, std::max(0.0f, g_water - g_sea) * 2.5f) * (out * 0.8f + 0.4f);
    A.cave = under * (g_roofed ? 1.0f : 0.3f);
    A.lava = std::min(1.0f, g_lava * 6);
    float leafy = std::min(1.0f, g_leaves * 4 + g_veg * 0.6f);
    A.birds = (dayB ? 0.35f + 1.2f * dawn + 0.4f * dusk : 0) * leafy * smoothstepf(0.12f, 0.3f, temp) * life;
    A.crickets = (!dayB ? 0.9f : 0.15f * dusk * 4) * smoothstepf(0.3f, 0.45f, temp) * std::min(1.0f, g_veg + 0.3f) * life;
    A.cicadas = (dayB && t > 0.35f && t < 0.7f ? 1.0f : 0) * smoothstepf(0.55f, 0.72f, temp) * std::min(1.0f, g_leaves * 4 + 0.2f) * life;
    A.frogs = (!dayB || dusk > 0 ? 1.0f : 0.1f) * std::min(1.0f, g_water * 4 + g_moist * 0.3f) * smoothstepf(0.25f, 0.4f, temp) * life;
    A.owls = (!dayB ? 1.0f : 0) * leafy * life;
    A.under = headWet ? 1.0f : 0.0f;
    sndAmbience(A);
}

// Lightning in a storm: a bolt somewhere around, a flash, and thunder after it (the sound's travel time).
void lightning(float dt) {
    g_flash = std::max(0.0f, g_flash - dt * 4);
    g_boltT = std::max(0.0f, g_boltT - dt);
    if (g_storm < 0.35f || snowing() || g_depth > 30) { g_nextStrike = std::max(g_nextStrike, 4.0f); return; }
    g_nextStrike -= dt * g_storm;
    if (g_nextStrike > 0) return;
    g_nextStrike = 3 + frand() * 12;
    float a = frand() * 6.2831853f, r = 30 + frand() * 260;
    double x = PL.pos.x + std::cos(a) * r, z = PL.pos.z + std::sin(a) * r;
    int ix = (int)std::floor(x), iz = (int)std::floor(z);
    double gy = loadedCol(ix, iz) ? W.topSolid(ix, iz) + 1 : PL.pos.y;
    g_bolt = {x, gy, z};
    g_boltSeed = (uint32_t)(frand() * 4e9f);
    g_boltT = 0.35f;
    g_flash = r < 120 ? 1.0f : 0.6f;
    float delay = r / 343.0f;  // (blocks are metres; sound goes 343 m a second)
    sndAt(r < 70 ? SND_THUNDER_NEAR : SND_THUNDER, g_bolt + dv3{0, 20, 0}, 2.5f + r * 0.02f, 1, delay);
}

Instance mk(const m4& M, v3 col, float a, float glow) {
    Instance i;
    memcpy(i.m, M.m, sizeof i.m);
    i.col[0] = col.x; i.col[1] = col.y; i.col[2] = col.z; i.col[3] = a;
    i.mat[0] = 0; i.mat[1] = (float)(15 << 4); i.mat[2] = glow; i.mat[3] = 0;
    return i;
}
// a world-anchored particle field that wraps around the eye: the copy of a repeating point nearest the eye
double wrapNear(double base, double eye, double span) { return base + span * std::floor((eye - base) / span + 0.5); }
}  // namespace
v3 weatherWind() { return windVec(); }  // (v121: the weather vane)

// Hail: under the open sky it hurts (a point or two every second or so); it rattles on the ground around you.
void hail(float dt) {
    float h = hailNow();
    if (h <= 0 || g_spectator || PL.hp <= 0) return;
    int ex = (int)std::floor(g_eye.x), ey = (int)std::floor(g_eye.y), ez = (int)std::floor(g_eye.z);
    static float hitT = 0, warnT = 0, tickT = 0;
    warnT -= dt; tickT -= dt;
    if (tickT <= 0) { tickT = 0.04f + frand() * 0.15f / h; sndPlay(SND_STEP_STONE, 0.25f * h * (g_roofed ? 0.4f : 1), 1.6f + frand() * 0.8f, (frand() - 0.5f) * 1.6f); }
    if (!openSky(ex, ey, ez) || W.roofOver(ex, ey, ez) || PL.headInWater) return;
    hitT -= dt * h;
    if (hitT > 0) return;
    hitT = 0.8f + frand() * 0.8f;
    if (warnT <= 0) { say("Hail! Get under a roof or a tree.", false); warnT = 20; }
    hurtPlayer(armored(1.5f + frand() * 1.5f), "You were battered to death by hail.");
}
// Rain fills the seas and lakes back up: where the world made water (the sea, lakes, ponds, rivers) and a hole has
// been dug or drained in it, open to the sky, rain puts the water back a block at a time, from the bottom up. Only
// edited chunks near the player can be missing any; the rate follows the rain.
void refill(float dt) {
    static float acc = 0;
    if (g_rain < 0.2f || snowing()) return;
    acc += dt * g_rain;
    if (acc < 0.25f) return;
    acc = 0;
    int pcx = fdiv((int)std::floor(PL.pos.x), CS), pcz = fdiv((int)std::floor(PL.pos.z), CS);
    for (int dz = -4; dz <= 4; dz++)
        for (int dx = -4; dx <= 4; dx++) {
            Chunk* c = W.chunk(pcx + dx, pcz + dz, false);
            if (!c || !c->edited) continue;
            for (int k = 0; k < 6; k++) {
                int i = (int)(frand() * CS * CS) % (CS * CS);
                const Chunk::Col& col = c->col[i];
                if (col.water <= col.ground) continue;  // (no water made here)
                int x = c->cx * CS + i % CS, z = c->cz * CS + i / CS;
                if (W.topSolid(x, z) > col.water) continue;  // (roofed over or built up: rain can't reach)
                for (int y = std::max((int)col.ground + 1, W.topSolid(x, z) + 1); y <= col.water; y++) {
                    BlockId b = W.get(x, y, z);
                    if (b == B_AIR) { W.set(x, y, z, col.liq ? col.liq : B_WATER); break; }
                    if (!isLiquid(b) && !isWaterPlant(b) && !isCover(b)) break;
                }
            }
        }
}

void updateWeather(float dt) {
    hail(dt);
    refill(dt);
    static float placeT = 0;
    placeT -= dt;
    if (placeT <= 0) { placeT = 6; samplePlace(); }
    footsteps(dt);
    ambience(dt);
    lightning(dt);
}

const char* weatherLabel() {
    if (hailNow() > 0.1f) return TRN("  hail");
    if (g_dust > 0.4f) return TRN("  sandstorm");
    if (g_rain > 0.3f) {
        if (snowing()) return blizzard() ? TRN("  blizzard") : TRN("  snow");
        if (g_storm > 0.5f) return TRN("  thunderstorm");
        return g_rain > 0.9f ? TRN("  downpour") : TRN("  rain");
    }
    if (g_fogW > 0.45f) return TRN("  fog");
    return "";
}

void weatherFrame(FrameUBO& U, float& fogDensity, float& daylight) {
    bool caveDeep = g_roofed && g_depth > 4;
    if (!caveDeep) {
        // fog, dust and blizzard thicken the haze (visibility ~100-150 blocks in thick fog, ~60 in a sandstorm)
        float fog = g_fogW * (g_eye.y < 400 ? 1.0f : 0.4f);
        float bl = blizzard() ? g_rain : 0;
        float want = std::max({fogDensity, 0.024f * fog, 0.04f * g_dust, 0.03f * bl, snowing() ? 0.006f * g_rain : 0.004f * g_rain});
        fogDensity = want;
        // their colour: grey-white fog and snow, tan dust (lit by the day)
        float lum = (U.fogCol.x + U.fogCol.y + U.fogCol.z) / 3;
        v3 grey{lum * 1.05f, lum * 1.07f, lum * 1.1f}, tan{lum * 1.35f, lum * 1.05f, lum * 0.7f};
        float kg = std::min(1.0f, fog * 0.8f + bl * 0.8f), kt = std::min(1.0f, g_dust * 0.9f);
        auto tint = [&](v4& c) {
            v3 x{c.x, c.y, c.z};
            x = lerp3(x, grey, kg);
            x = lerp3(x, tan, kt);
            c = {x.x, x.y, x.z, c.w};
        };
        for (auto& h : U.horizon) tint(h);
        tint(U.fogCol);
        tint(U.skyTop);
        if (g_dust > 0.05f) daylight *= 1 - 0.35f * g_dust;
        if (bl > 0) daylight *= 1 - 0.2f * bl;
    }
    // the lightning flash lights the world and the sky for a moment
    if (g_flash > 0 && !caveDeep) {
        float f = g_flash * g_flash;
        daylight += f * 0.9f;
        auto lift = [&](v4& c) { c = {c.x + f * 0.5f, c.y + f * 0.52f, c.z + f * 0.6f, c.w}; };
        for (auto& h : U.horizon) lift(h);
        lift(U.fogCol);
        lift(U.skyTop);
    }
}

void drawWeather() {
    const double t = g_time;
    const dv3 E = g_eye;
    v3 wind = windVec();
    // the lightning bolt: a jagged glowing line from the cloud to the ground
    if (g_boltT > 0) {
        dv3 p = g_bolt + dv3{0, 150, 0};
        for (int i = 0; i < 12; i++) {
            float u = (i + 1) / 12.0f;
            dv3 q = i == 11 ? g_bolt : g_bolt + dv3{(hashf(g_boltSeed, i) - 0.5) * 14, 150 * (1 - u), (hashf(g_boltSeed, i + 50) - 0.5) * 14};
            v3 a = rel(p), b = rel(q);
            v3 mid = (a + b) * 0.5f;
            DL.opaque[MESH_CUBE].push_back(mk(segment(mid, b, 0.35f), {0.85f, 0.9f, 1.0f}, 1, 6));
            p = q;
        }
    }
    if (g_roofed && g_depth > 4) return;
    // what falls or blows: rain, snow (a blizzard drives it sideways), sand
    float precip = g_rain;
    bool snow = snowing(), bliz = blizzard();
    auto field = [&](int count, float R, float H, float fall, float sizeW, float sizeL, v3 col, float alpha, float jitter, float drift, uint32_t salt) {
        const double span = 2 * R;
        for (int i = 0; i < count; i++) {
            float hx = hashf(i, salt), hz = hashf(i, salt + 1), hy = hashf(i, salt + 2), hs = hashf(i, salt + 3);
            float sp = fall * (0.8f + 0.4f * hs);
            double bx = hx * span + wind.x * drift * t, bz = hz * span + wind.z * drift * t;
            double by = hy * H - sp * t;
            double x = wrapNear(bx, E.x, span), z = wrapNear(bz, E.z, span), y = wrapNear(by, E.y + H * 0.2, H);
            if (jitter > 0) { x += std::sin(t * 1.3 + hs * 40) * jitter; z += std::cos(t * 1.1 + hx * 40) * jitter; }
            int ix = (int)std::floor(x), iz = (int)std::floor(z), iy = (int)std::floor(y);
            if (!openSky(ix, iy, iz)) continue;  // (under a roof, a tree, or in the ground: nothing)
            if (std::fabs(x - E.x) < 8 && std::fabs(z - E.z) < 8 && W.roofOver(ix, iy, iz)) continue;  // (a slab or stair roof, close by)
            v3 c = rel({x, y, z});
            if (sizeL > sizeW) {  // a streak along its fall
                v3 dir = norm(v3{wind.x * drift, -sp, wind.z * drift});
                DL.blend[MESH_CUBE].push_back(mk(segment(c, c + dir * sizeL, sizeW), col, alpha, 0));
            } else {
                DL.blend[MESH_CUBE].push_back(mk(translate(c) * scale({sizeW, sizeW, sizeW}), col, alpha, 0));
            }
        }
    };
    if (precip > 0.05f && !snow) field((int)(1100 * std::min(1.2f, precip)), 20, 24, 20, 0.012f, 0.5f, {0.62f, 0.68f, 0.78f}, 0.3f, 0, 0.12f, 11);
    if (precip > 0.05f && snow) {
        if (bliz) field((int)(2400 * precip), 16, 16, 3.0f, 0.04f, 0, {0.95f, 0.96f, 1.0f}, 0.85f, 0.2f, 1.0f, 23);
        else field((int)(1500 * precip), 18, 20, 1.6f, 0.035f, 0, {0.95f, 0.96f, 1.0f}, 0.85f, 0.45f, 0.15f, 23);
    }
    if (float h = hailNow(); h > 0.05f) field((int)(500 * h), 18, 22, 16, 0.05f, 0, {0.9f, 0.93f, 0.97f}, 0.95f, 0, 0.1f, 51);
    if (g_dust > 0.05f) field((int)(1800 * g_dust), 14, 10, 0.4f, 0.03f, 0, {0.78f, 0.64f, 0.45f}, 0.55f, 0.3f, 1.0f, 37);
}

// For the survival needs (needs.cpp): a roof over the player, how deep underground, falling snow.
bool wxRoofed() { return g_roofed; }
float wxDepth() { return g_depth; }
bool wxSnowing() { return snowing(); }

// Where the player is, for the music's mood (soundscape.cpp): how deep underground, under a roof, lava near.
void weatherSoundPlace(float& depth, bool& roofed, float& lava) { depth = g_depth; roofed = g_roofed; lava = g_lava; }

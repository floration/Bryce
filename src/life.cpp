// Ambient life: wind, wildlife, drifting particles, hit feedback, safe zones.
#include "game.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

float g_wind = 0.4f, shakeAmt = 0, hitMarkT = 0;
bool killMark = false;
std::vector<DmgNum> dmgNums;

void dmgNumber(v3 p, float v, v3 col) {
    DmgNum d{};
    d.p = p + v3{rng.range(-0.3f, 0.3f), 0.3f, rng.range(-0.3f, 0.3f)};
    d.t = 0.9f;
    d.col = col;
    snprintf(d.txt, sizeof d.txt, "%d", (int)(v + 0.5f));
    dmgNums.push_back(d);
    if (dmgNums.size() > 40) dmgNums.erase(dmgNums.begin());
}
void dmgText(v3 p, const char* s, v3 col) {
    DmgNum d{};
    d.p = p;
    d.t = 1.0f;
    d.col = col;
    snprintf(d.txt, sizeof d.txt, "%s", s);
    dmgNums.push_back(d);
}

void mobVoice(const Mob& m, float vol, float pitchMul) {
    static const Sfx voice[MOB_COUNT] = {SFX_GLOOP, SFX_CHITTER, SFX_RUMBLE, SFX_CROAK, SFX_CRITTER, SFX_CHITTER, SFX_CROAK, SFX_RUMBLE};
    static const float pitch[MOB_COUNT] = {1.0f, 1.0f, 1.0f, 1.0f, 0.55f, 0.7f, 1.6f, 1.5f};
    playAt(voice[m.type], m.center, vol, pitch[m.type] * pitchMul * rng.range(0.9f, 1.1f));
}

// Light keeps monsters from spawning: within about 70% of a light's reach (torch, lamp, campfire, crystal lamp...).
bool litArea(v3 p) {
    for (auto& pc : pieces) {
        PieceShape s = PIECES[pc.def].shape;
        float r;
        if (s == SH_TORCH || s == SH_LAMP || s == SH_CAMPFIRE) r = 21.0f;
        else if (s == SH_FORGE) r = 12.0f;
        else if (s == SH_ELAMP) {
            auto it = powerLevel.find(chestKey(pc));
            if (it == powerLevel.end() || it->second <= 0.01f) continue;
            r = 63.0f;
        } else continue;
        if (len(pieceCenter(pc) - p) < r) return true;
    }
    if (hasTrinket(TR_TORCH) && len(P.pos - p) < 17.0f) return true;
    return false;
}
bool safeZone(v3 p, float extra, v3* centre) {
    for (auto& pc : pieces) {
        PieceShape s = PIECES[pc.def].shape;
        float r;
        if (s == SH_CAMPFIRE) r = 26;
        else if (s == SH_BED) r = 16;
        else if (s == SH_LAMP) r = 14;
        else continue;
        r += extra;
        v3 c = pieceCenter(pc);
        float dx = p.x - c.x, dz = p.z - c.z;
        if (std::fabs(p.y - c.y) > 12.0f) continue;  // a campfire on the surface doesn't protect the cave below (or a tower above)
        if (dx * dx + dz * dz < r * r) {
            if (centre) *centre = c;
            return true;
        }
    }
    return false;
}

// ---------------- drawing helpers ----------------
static Instance mk(const m4& M, v3 c, float a, float gloss, float refl, float emis) {
    Instance i;
    memcpy(i.m, M.m, sizeof i.m);
    i.col[0] = c.x; i.col[1] = c.y; i.col[2] = c.z; i.col[3] = a;
    i.mat[0] = gloss; i.mat[1] = refl; i.mat[2] = emis; i.mat[3] = 0;
    return i;
}
static void O(MeshId m, const m4& M, v3 c, float gloss = 0.3f, float refl = 0, float emis = 0) { DL.opaque[m].push_back(mk(M, c, 1, gloss, refl, emis)); }
static void B(MeshId m, const m4& M, v3 c, float a, float emis) { DL.blend[m].push_back(mk(M, c, a, 0.3f, 0, emis)); }

// ---------------- critters ----------------
enum CritterType { CR_BIRD, CR_BUTTERFLY, CR_FIREFLY, CR_FISH, CR_HOPPER, CR_DEER, CR_COUNT };
struct Critter {
    int type;
    v3 p, v, c;  // position, velocity, orbit/home centre
    v3 col;
    float t, phase, yaw, r, speed, fleeT, jumpT;
};
static std::vector<Critter> critters;

static bool landOk(float x, float z) {
    float h = terrainHeight(x, z);
    return h > 1.0f && terrainNormal(x, z).y > 0.7f;
}

static bool spawnCritter(int type, float night) {
    Critter c{};
    c.type = type;
    c.phase = rng.range(0, 2 * PI);
    c.t = 0;
    float a = rng.range(0, 2 * PI);
    switch (type) {
    case CR_BIRD: {
        float d = rng.range(30, 110);
        c.c = P.pos + v3{std::cos(a) * d, 0, std::sin(a) * d};
        c.c.y = std::max(terrainHeight(c.c.x, c.c.z), SEA_LEVEL) + rng.range(25, 55);
        c.r = rng.range(12, 30);
        c.speed = rng.range(0.25f, 0.5f) * (rng.f() < 0.5f ? -1 : 1);
        float g = rng.f();
        c.col = g < 0.5f ? v3{0.12f, 0.12f, 0.14f} : (g < 0.8f ? v3{0.9f, 0.9f, 0.92f} : v3{0.55f, 0.35f, 0.2f});
        c.p = c.c;
        return (critters.push_back(c), true);
    }
    case CR_BUTTERFLY:
    case CR_FIREFLY: {
        float d = rng.range(4, 28);
        float x = P.pos.x + std::cos(a) * d, z = P.pos.z + std::sin(a) * d;
        if (!landOk(x, z)) return false;
        Biome b = biomeAt(x, z, terrainHeight(x, z));
        bool green = b == BIOME_PLAINS || b == BIOME_FOREST || b == BIOME_JUNGLE || b == BIOME_SAVANNA || b == BIOME_SWAMP;
        if (!green && !(type == CR_FIREFLY && b == BIOME_MOUNTAIN)) return false;
        c.c = {x, terrainHeight(x, z), z};
        c.p = c.c + v3{0, rng.range(0.4f, 2.0f), 0};
        static const v3 wings[5] = {{1.0f, 0.6f, 0.1f}, {0.3f, 0.55f, 1.0f}, {1.0f, 1.0f, 0.95f}, {0.95f, 0.3f, 0.6f}, {1.0f, 0.9f, 0.2f}};
        c.col = type == CR_BUTTERFLY ? wings[rng.irange(0, 4)] : v3{0.75f, 1.0f, 0.3f};
        return (critters.push_back(c), true);
    }
    case CR_FISH: {
        float d = rng.range(6, 45);
        float x = P.pos.x + std::cos(a) * d, z = P.pos.z + std::sin(a) * d;
        if (terrainHeight(x, z) > -2.0f) return false;
        c.p = {x, SEA_LEVEL - rng.range(0.6f, 1.4f), z};
        c.c = c.p;
        c.yaw = rng.range(0, 2 * PI);
        c.speed = rng.range(1.2f, 2.5f);
        c.jumpT = rng.range(5, 25);
        c.col = rng.f() < 0.5f ? v3{0.75f, 0.78f, 0.85f} : v3{0.95f, 0.55f, 0.3f};
        return (critters.push_back(c), true);
    }
    case CR_HOPPER:
    case CR_DEER: {
        float d = rng.range(25, 70);
        float x = P.pos.x + std::cos(a) * d, z = P.pos.z + std::sin(a) * d;
        if (!landOk(x, z) || safeZone({x, terrainHeight(x, z), z}, 0, nullptr)) return false;
        Biome b = biomeAt(x, z, terrainHeight(x, z));
        if (b == BIOME_DESERT || b == BIOME_SNOW) return false;
        c.p = {x, terrainHeight(x, z), z};
        c.yaw = rng.range(0, 2 * PI);
        c.col = type == CR_HOPPER ? (rng.f() < 0.5f ? v3{0.85f, 0.82f, 0.78f} : v3{0.55f, 0.42f, 0.3f}) : v3{0.6f, 0.4f, 0.24f};
        return (critters.push_back(c), true);
    }
    }
    return false;
}

// ---------------- motes ----------------
enum MoteType { MO_POLLEN, MO_LEAF, MO_SNOW, MO_DUST, MO_RAIN };
extern float g_rain;
struct Mote { v3 p, v, col; float life, size, spin; int type; };
static std::vector<Mote> motes;

static void spawnMote(float night) {
    Mote m{};
    float a = rng.range(0, 2 * PI), d = rng.range(5, 26);
    m.p = eye + v3{std::cos(a) * d, rng.range(-3, 9), std::sin(a) * d};
    Biome b = biomeAt(m.p.x, m.p.z, P.pos.y);
    m.life = rng.range(4, 10);
    if (b == BIOME_SNOW || P.pos.y > 135) {
        m.type = MO_SNOW; m.col = {0.95f, 0.97f, 1.0f}; m.size = 0.05f; m.v = {0, -1.2f, 0}; m.p.y += 6;
    } else if (b == BIOME_DESERT) {
        m.type = MO_DUST; m.col = {0.85f, 0.7f, 0.5f}; m.size = 0.03f; m.v = {0, 0.05f, 0};
    } else if (b == BIOME_FOREST && rng.f() < 0.6f) {
        m.type = MO_LEAF; m.size = 0.09f; m.v = {0, -0.7f, 0}; m.p.y += 5;
        m.col = rng.f() < 0.6f ? v3{0.35f, 0.55f, 0.15f} : v3{0.85f, 0.5f, 0.15f};
    } else {
        if (night > 0.6f) return;  // fireflies take over at night
        m.type = MO_POLLEN; m.col = {0.95f, 0.9f, 0.6f}; m.size = 0.02f; m.v = {0, 0.1f, 0};
        m.p = eye + v3{std::cos(a) * d * 0.6f, rng.range(-1.5f, 1.0f), std::sin(a) * d * 0.6f};
        m.size = 0.012f;
    }
    m.spin = rng.range(0, 6.28f);
    motes.push_back(m);
}

// ---------------- update ----------------
void updateLife(float dt, float night) {
    // Wind: slow swells with faster gusts, stronger up high.
    float t = (float)gtime;
    float w = 0.35f + 0.25f * std::sin(t * 0.13f) + 0.2f * std::sin(t * 0.41f + 1.3f) * std::sin(t * 0.07f);
    w += clampf(P.pos.y / 200.0f, 0, 0.3f);
    g_wind = clampf(w, 0.05f, 1.0f);
    v3 windDir = norm(v3{std::cos(t * 0.02f), 0, std::sin(t * 0.02f)});

    shakeAmt = std::max(0.0f, shakeAmt - dt * 2.5f);
    hitMarkT = std::max(0.0f, hitMarkT - dt);
    for (auto& d : dmgNums) { d.t -= dt; d.p.y += dt * 1.4f; }
    dmgNums.erase(std::remove_if(dmgNums.begin(), dmgNums.end(), [](const DmgNum& d) { return d.t <= 0; }), dmgNums.end());

    // Campfires crackle and spit embers.
    for (auto& pc : pieces) {
        if (PIECES[pc.def].shape != SH_CAMPFIRE) continue;
        v3 c = pieceOrigin(pc) + v3{1.0f, 0.3f, 1.0f};
        if (len(c - P.pos) > 40) continue;
        if (rng.f() < dt * 6) parts.push_back({c + v3{rng.range(-0.2f, 0.2f), 0.3f, rng.range(-0.2f, 0.2f)}, v3{rng.range(-0.3f, 0.3f), rng.range(1.5f, 3.0f), rng.range(-0.3f, 0.3f)}, {1.0f, 0.6f, 0.2f}, 1.2f, 1.2f, 0.035f, false, 3.0f});
        if (rng.f() < dt * 4) playAt(SFX_HARVEST_WOOD, c, 0.25f, rng.range(1.6f, 2.4f));
    }
    // Population targets.
    Biome here = biomeAt(P.pos.x, P.pos.z, P.pos.y);
    bool green = here == BIOME_PLAINS || here == BIOME_FOREST || here == BIOME_JUNGLE || here == BIOME_SWAMP || here == BIOME_SAVANNA;
    int want[CR_COUNT] = {};
    want[CR_BIRD] = night > 0.5f ? 0 : (here == BIOME_SNOW ? 4 : 14);
    want[CR_BUTTERFLY] = night > 0.4f || !green ? 0 : 12;
    want[CR_FIREFLY] = night > 0.5f && (green || here == BIOME_MOUNTAIN) ? 60 : 0;
    want[CR_FISH] = 12;
    want[CR_HOPPER] = 6;
    want[CR_DEER] = green ? 3 : 0;
    int have[CR_COUNT] = {};
    for (auto& c : critters) have[c.type]++;
    for (int k = 0; k < CR_COUNT; k++)
        for (int i = have[k]; i < want[k]; i++)
            if (!spawnCritter(k, night)) break;  // try again next frame

    for (auto& c : critters) {
        c.t += dt;
        switch (c.type) {
        case CR_BIRD: {
            c.phase += c.speed * dt;
            c.c += windDir * (dt * 2.0f);
            v3 np = c.c + v3{std::cos(c.phase) * c.r, std::sin(c.phase * 2.3f) * 2.0f, std::sin(c.phase) * c.r};
            c.v = (np - c.p) * (1.0f / std::max(dt, 1e-4f));
            c.p = np;
            break;
        }
        case CR_BUTTERFLY: {
            c.phase += dt;
            v3 tgt = c.c + v3{std::sin(c.phase * 0.7f) * 3, 1.2f + std::sin(c.phase * 1.9f) * 0.8f, std::cos(c.phase * 0.53f) * 3};
            c.p += (tgt - c.p) * std::min(1.0f, dt * 1.5f) + windDir * (g_wind * dt * 0.5f);
            if (rng.f() < dt * 0.1f) c.c += v3{rng.range(-4, 4), 0, rng.range(-4, 4)};
            c.c.y = terrainHeight(c.c.x, c.c.z);
            break;
        }
        case CR_FIREFLY: {
            c.phase += dt * 0.5f;
            v3 tgt = c.c + v3{std::sin(c.phase * 1.3f + c.yaw) * 2.5f, 1.0f + std::sin(c.phase * 0.9f) * 0.8f, std::cos(c.phase * 1.1f) * 2.5f};
            c.p += (tgt - c.p) * std::min(1.0f, dt * 0.8f);
            break;
        }
        case CR_FISH: {
            if (c.jumpT > 0) {
                c.jumpT -= dt;
                if (rng.f() < dt * 0.4f) c.yaw += rng.range(-1, 1);
                v3 dir{std::sin(c.yaw), 0, -std::cos(c.yaw)};
                v3 np = c.p + dir * (c.speed * dt);
                if (terrainHeight(np.x, np.z) < np.y - 0.5f) c.p = np;
                else c.yaw += PI * 0.7f;
                if (c.jumpT <= 0) {  // leap
                    c.v = dir * 3.0f + v3{0, 5.5f, 0};
                    if (len(c.p - P.pos) < 60) playAt(SFX_SPLASH, c.p, 0.35f, 1.6f);
                    burst(v3{c.p.x, SEA_LEVEL, c.p.z}, {0.8f, 0.9f, 1.0f}, 8, 2.5f, 0.06f, 0.6f, true, 0.2f);
                }
            } else {
                c.v.y -= 14.0f * dt;
                c.p += c.v * dt;
                if (c.p.y < SEA_LEVEL - 0.6f && c.v.y < 0) {
                    c.p.y = SEA_LEVEL - 0.8f;
                    c.v = {0, 0, 0};
                    c.jumpT = rng.range(6, 25);
                    burst(v3{c.p.x, SEA_LEVEL, c.p.z}, {0.8f, 0.9f, 1.0f}, 10, 3, 0.06f, 0.6f, true, 0.2f);
                    if (len(c.p - P.pos) < 60) playAt(SFX_SPLASH, c.p, 0.4f, 1.3f);
                }
            }
            break;
        }
        case CR_HOPPER:
        case CR_DEER: {
            bool deer = c.type == CR_DEER;
            v3 away = c.p - P.pos;
            away.y = 0;
            float d = len(away);
            if (d < (deer ? 18.0f : 9.0f) && !dead) {
                if (c.fleeT <= 0 && d < 30) playAt(SFX_CRITTER, c.p, 0.5f, deer ? 0.6f : 1.3f);
                c.fleeT = 2.5f;
                c.yaw = std::atan2(away.x, -away.z) + rng.range(-0.4f, 0.4f);
            }
            c.fleeT -= dt;
            float spd = c.fleeT > 0 ? (deer ? 11.0f : 8.0f) : 0;
            if (c.fleeT <= 0) {
                c.phase -= dt;
                if (c.phase <= 0) {
                    c.phase = rng.range(2, 6);
                    c.yaw += rng.range(-1.5f, 1.5f);
                    c.speed = rng.f() < 0.5f ? (deer ? 1.4f : 2.0f) : 0;
                }
                spd = c.speed;
            }
            v3 dir{std::sin(c.yaw), 0, -std::cos(c.yaw)};
            v3 np = c.p + dir * (spd * dt);
            if (landOk(np.x, np.z)) { c.p.x = np.x; c.p.z = np.z; }
            else c.yaw += PI * 0.6f;
            c.r = spd;  // remember speed for animation
            c.jumpT += dt * (spd > 0 ? (deer ? 2.2f : 3.5f) : 0);
            c.p.y = terrainHeight(c.p.x, c.p.z);
            break;
        }
        }
    }
    // Recycle far-away critters.
    critters.erase(std::remove_if(critters.begin(), critters.end(), [&](const Critter& c) {
                       float lim = c.type == CR_BIRD ? 180.0f : (c.type == CR_FIREFLY || c.type == CR_BUTTERFLY ? 40.0f : 110.0f);
                       float dx = c.p.x - P.pos.x, dz = c.p.z - P.pos.z;
                       bool gone = dx * dx + dz * dz > lim * lim;
                       if (c.type == CR_FIREFLY && night < 0.4f) gone = true;
                       if (c.type == CR_BUTTERFLY && night > 0.5f) gone = true;
                       if (c.type == CR_BIRD && night > 0.6f && rng.f() < 0.01f) gone = true;
                       return gone;
                   }),
                   critters.end());

    // Motes
    int wantMotes = 140;
    for (int i = (int)motes.size(); i < wantMotes; i++) spawnMote(night);
    // Rain streaks around the camera.
    int rainWant = (int)(g_rain * 500);
    int rainHave = 0;
    for (auto& m : motes) rainHave += m.type == MO_RAIN;
    for (int i = rainHave; i < rainWant; i++) {
        Mote m{};
        float a = rng.range(0, 2 * PI), d = rng.range(3.0f, 18.0f);
        m.p = eye + v3{std::cos(a) * d, rng.range(4.0f, 14.0f), std::sin(a) * d};
        m.v = {g_wind * 3.0f, -22.0f, g_wind * 1.0f};
        m.type = MO_RAIN;
        m.col = {0.7f, 0.75f, 0.85f};
        m.size = 0.006f;
        m.life = 2.0f;
        motes.push_back(m);
    }
    for (auto& m : motes) {
        m.life -= dt;
        m.spin += dt * 3.0f;
        v3 drift = m.type == MO_RAIN ? v3{0, 0, 0} : windDir * (g_wind * (m.type == MO_DUST ? 4.0f : (m.type == MO_LEAF ? 2.0f : 0.8f)));
        float flutter = m.type == MO_LEAF ? std::sin(m.spin * 1.7f) * 0.8f : (m.type == MO_POLLEN ? std::sin(m.spin) * 0.15f : 0);
        m.p += (m.v + drift + v3{flutter, 0, std::cos(m.spin) * flutter}) * dt;
        if (m.p.y < terrainHeight(m.p.x, m.p.z)) m.life = 0;
        v3 rel = m.p - eye;
        float r2 = rel.x * rel.x + rel.z * rel.z + rel.y * rel.y;
        if (m.type != MO_RAIN && (r2 > 30 * 30 || r2 < 3.0f * 3.0f)) m.life = 0;  // never drift right in front of the camera
        if (m.type == MO_RAIN && (r2 > 30 * 30 || m.p.y < terrainHeight(m.p.x, m.p.z) + 0.05f)) m.life = 0;
    }
    motes.erase(std::remove_if(motes.begin(), motes.end(), [](const Mote& m) { return m.life <= 0; }), motes.end());
}

// ---------------- draw ----------------
// Test (-critters): one of each critter in a row in front of the camera, frozen in place for a screenshot.
void testCritters() {
    v3 f = norm(v3{camF.x, 0, camF.z}), rt = norm(v3{-f.z, 0, f.x});
    for (int k = 0; k < CR_COUNT; k++) {
        if (!spawnCritter(k, k == CR_FIREFLY ? 1.0f : 0.0f) && critters.empty()) continue;
        Critter& c = critters.back();
        c.type = k;
        c.p = P.pos + f * 4.5f + rt * ((k - (CR_COUNT - 1) * 0.5f) * 1.4f);
        c.p.y = terrainHeight(c.p.x, c.p.z) + (k == CR_BIRD || k == CR_BUTTERFLY || k == CR_FIREFLY ? 1.6f : k == CR_FISH ? 0.6f : 0.0f);
        c.v = {0, 0, 0.001f};
        c.yaw = std::atan2(f.x, -f.z) + PI * 0.5f;
        c.r = 0;
        c.c = c.p;
        c.speed = 0;
    }
}
void drawLife() {
    float t = (float)gtime;
    for (auto& c : critters) {
        if (!FR.sphere(c.p, 2.5f)) continue;
        // Critters are little block creatures, like the monsters (Hearth & Wild): boxes, square eyes, simple swings.
        auto box = [&](const m4& Bm, v3 at, v3 half, v3 col, float gloss = 0.3f, float em = 0) { O(MESH_CUBE, Bm * translate(at) * scale(half), col, gloss, 0, em); };
        const v3 eye{0.06f, 0.05f, 0.04f};
        switch (c.type) {
        case CR_BIRD: {  // a plump little bird: body, head, ochre beak, flapping wings, a tail
            float yaw = std::atan2(c.v.x, -c.v.z);
            float flap = std::sin(t * 9.0f + c.r) * 0.7f;
            m4 B0 = translate(c.p) * rotY(yaw);
            box(B0, {0, 0, 0}, {0.1f, 0.09f, 0.18f}, c.col);
            box(B0, {0, 0.09f, -0.18f}, {0.08f, 0.08f, 0.08f}, c.col * 1.1f);
            box(B0, {0, 0.07f, -0.29f}, {0.025f, 0.02f, 0.04f}, {0.85f, 0.62f, 0.25f});
            for (int s2 = -1; s2 <= 1; s2 += 2) {
                box(B0 * rotZ(s2 * flap), {s2 * 0.26f, 0.02f, 0.02f}, {0.17f, 0.012f, 0.1f}, c.col * 0.8f);
                box(B0, {s2 * 0.05f, 0.12f, -0.25f}, {0.015f, 0.015f, 0.01f}, eye, 0.9f);
            }
            box(B0, {0, 0.03f, 0.24f}, {0.06f, 0.012f, 0.08f}, c.col * 0.7f);
            break;
        }
        case CR_BUTTERFLY: {  // two pairs of flat painted wings around a dark body
            float flap = std::sin(t * 22.0f + c.phase) * 1.1f;
            m4 B0 = translate(c.p) * rotY(c.phase * 0.7f);
            box(B0, {0, 0, 0}, {0.012f, 0.012f, 0.05f}, {0.1f, 0.08f, 0.05f});
            for (int s2 = -1; s2 <= 1; s2 += 2) {
                box(B0 * rotZ(s2 * flap), {s2 * 0.055f, 0, -0.015f}, {0.05f, 0.004f, 0.04f}, c.col, 0.5f, 0.15f);
                box(B0 * rotZ(s2 * flap), {s2 * 0.045f, 0, 0.035f}, {0.035f, 0.004f, 0.025f}, c.col * 0.75f, 0.5f, 0.1f);
            }
            break;
        }
        case CR_FIREFLY: {  // a tiny glowing cube with a soft halo
            float blink = 0.5f + 0.5f * std::sin(t * 2.5f + c.yaw * 7.0f + c.phase * 3.0f);
            blink = blink * blink * blink;
            B(MESH_CUBE, translate(c.p) * rotY(t + c.phase) * scale({0.035f, 0.035f, 0.035f}), c.col, 0.5f + 0.5f * blink, 3.0f * blink + 0.3f);
            B(MESH_SPHERE, translate(c.p) * scale({0.16f, 0.16f, 0.16f}), c.col, 0.06f * blink, 0.8f);
            break;
        }
        case CR_FISH: {  // a slab-sided fish: body, a narrower tail section, a wagging fin, eyes
            v3 dir = c.jumpT > 0 ? v3{std::sin(c.yaw), 0, -std::cos(c.yaw)} : norm(c.v);
            float yaw = std::atan2(dir.x, -dir.z), pitch = c.jumpT > 0 ? 0.0f : std::asin(clampf(dir.y, -1, 1));
            float wig = std::sin(t * 10.0f + c.phase) * 0.35f;
            m4 B0 = translate(c.p) * rotY(yaw) * rotX(pitch);
            box(B0, {0, 0, -0.06f}, {0.07f, 0.13f, 0.2f}, c.col, 0.8f);
            box(B0, {0, 0.02f, 0.18f}, {0.05f, 0.08f, 0.08f}, c.col * 0.85f, 0.8f);
            box(B0 * translate({0, 0, 0.26f}) * rotY(wig), {0, 0, 0.07f}, {0.012f, 0.13f, 0.07f}, c.col * 0.7f, 0.7f);
            box(B0, {0, 0.15f, -0.04f}, {0.012f, 0.04f, 0.1f}, c.col * 0.7f, 0.7f);  // dorsal fin
            for (int s2 = -1; s2 <= 1; s2 += 2) box(B0, {s2 * 0.072f, 0.04f, -0.18f}, {0.005f, 0.02f, 0.02f}, eye, 0.9f);
            break;
        }
        case CR_HOPPER: {  // a rabbit: body, head, tall ears, a white tuft of a tail
            float hop = c.r > 0 ? std::fabs(std::sin(c.jumpT * PI)) * 0.35f : 0;
            m4 B0 = translate(c.p + v3{0, hop, 0}) * rotY(c.yaw);
            box(B0, {0, 0.17f, 0.03f}, {0.15f, 0.14f, 0.22f}, c.col);
            box(B0, {0, 0.3f, -0.22f}, {0.1f, 0.1f, 0.1f}, c.col * 1.05f);
            for (int s2 = -1; s2 <= 1; s2 += 2) {
                box(B0 * translate({s2 * 0.05f, 0.4f, -0.2f}) * rotZ(s2 * 0.15f), {0, 0.1f, 0}, {0.025f, 0.1f, 0.015f}, c.col);
                box(B0 * translate({s2 * 0.05f, 0.4f, -0.2f}) * rotZ(s2 * 0.15f), {0, 0.1f, -0.012f}, {0.014f, 0.08f, 0.005f}, {0.82f, 0.62f, 0.58f});
                box(B0, {s2 * 0.06f, 0.33f, -0.32f}, {0.015f, 0.015f, 0.005f}, eye, 0.9f);
                box(B0, {s2 * 0.08f, 0.03f, -0.1f}, {0.04f, 0.03f, 0.05f}, c.col * 0.85f);  // front paws
                box(B0, {s2 * 0.1f, 0.05f, 0.15f}, {0.05f, 0.05f, 0.1f}, c.col * 0.85f);   // haunches
            }
            box(B0, {0, 0.22f, 0.27f}, {0.05f, 0.05f, 0.04f}, {0.93f, 0.91f, 0.86f});
            break;
        }
        case CR_DEER: {  // a deer: barrel body, neck, head and snout, branching antlers, four swinging legs, white tail
            float run = c.r > 0 ? std::sin(c.jumpT * PI * 2) : 0;
            float bound = c.r > 6 ? std::fabs(std::sin(c.jumpT * PI)) * 0.3f : 0;
            m4 B0 = translate(c.p + v3{0, bound, 0}) * rotY(c.yaw);
            v3 tan = c.col;
            box(B0, {0, 1.0f, 0}, {0.26f, 0.28f, 0.6f}, tan);
            box(B0, {0, 0.88f, 0}, {0.2f, 0.12f, 0.5f}, tan * 1.15f);  // paler belly
            box(B0 * translate({0, 1.2f, -0.5f}) * rotX(-0.55f), {0, 0.25f, 0}, {0.1f, 0.28f, 0.1f}, tan);
            m4 H = B0 * translate({0, 1.62f, -0.76f});
            box(H, {0, 0, 0}, {0.13f, 0.13f, 0.16f}, tan);
            box(H, {0, -0.04f, -0.2f}, {0.08f, 0.07f, 0.07f}, tan * 0.85f);
            box(H, {0, -0.02f, -0.275f}, {0.03f, 0.025f, 0.01f}, eye, 0.9f);  // nose
            for (int s2 = -1; s2 <= 1; s2 += 2) {
                box(H, {s2 * 0.135f, 0.03f, -0.06f}, {0.005f, 0.025f, 0.025f}, eye, 0.9f);
                box(H, {s2 * 0.16f, 0.12f, 0.04f}, {0.06f, 0.035f, 0.015f}, tan * 0.9f);  // ears
                v3 ant{0.62f, 0.5f, 0.36f};
                box(H * translate({s2 * 0.07f, 0.13f, 0.02f}) * rotZ(s2 * 0.35f), {0, 0.18f, 0}, {0.018f, 0.18f, 0.018f}, ant);
                box(H * translate({s2 * 0.07f, 0.13f, 0.02f}) * rotZ(s2 * 0.35f) * translate({0, 0.22f, 0}) * rotZ(s2 * 0.7f), {0, 0.08f, 0}, {0.015f, 0.08f, 0.015f}, ant);
                box(H * translate({s2 * 0.07f, 0.13f, 0.02f}) * rotZ(s2 * 0.35f) * translate({0, 0.1f, 0}) * rotX(-0.8f), {0, 0.07f, 0}, {0.015f, 0.07f, 0.015f}, ant);
            }
            for (int i = 0; i < 4; i++) {
                float x = (i & 1) ? 0.15f : -0.15f, z = (i & 2) ? 0.42f : -0.42f;
                float swing = run * 0.6f * ((i == 0 || i == 3) ? 1 : -1);
                box(B0 * translate({x, 0.82f, z}) * rotX(swing), {0, -0.41f, 0}, {0.05f, 0.41f, 0.05f}, tan * 0.8f);
                box(B0 * translate({x, 0.82f, z}) * rotX(swing), {0, -0.8f, 0}, {0.055f, 0.03f, 0.06f}, {0.2f, 0.15f, 0.1f});  // hooves
            }
            box(B0, {0, 1.12f, 0.62f}, {0.07f, 0.09f, 0.04f}, {0.93f, 0.91f, 0.86f});
            break;
        }
        }
    }
    for (auto& m : motes) {
        float a = clampf(m.life, 0, 1);
        if (m.type == MO_RAIN)
            DL.blend[MESH_CYL].push_back(mk(segment(m.p, m.p + m.v * 0.022f, m.size), m.col, 0.18f, 0.3f, 0, 0.0f));
        else if (m.type == MO_LEAF)
            DL.blend[MESH_CUBE].push_back(mk(translate(m.p) * rotY(m.spin) * rotX(m.spin * 0.7f) * scale({m.size, 0.008f, m.size * 0.6f}), m.col, a, 0.3f, 0, 0.1f));
        else
            B(MESH_SPHERE, translate(m.p) * scale({m.size, m.size, m.size}), m.col, a * (m.type == MO_POLLEN ? 0.45f : 0.8f), 0.0f);
    }
}

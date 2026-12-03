// Mobs: the creatures of the world. Which kinds may live at a spot (and when) comes from the generator's spawn
// rules (Gen::spawnSpecies for the roster on the surface and in its waters, Gen::spawnRules for cave creatures); this file spawns them
// around the player, moves them (walking with step-ups, swimming, flying), runs their behaviour (grazing, herding,
// fleeing, hunting, fighting back), lets the player hit them and them hit the player, and builds their blocky models
// (a body, a head and legs, animated as they walk) for the renderer.
// Mobs are not saved: they despawn when far away and the world fills again as you move.
#include "bryce.h"
#include "biomes.h"
#include "mob_data.h"
#include "unique_data.h"
#include "atlas_data.h"
#include <algorithm>
#include <cmath>
#include <cstring>

// ---------------- what each kind looks like and how it acts ----------------
enum Behave : uint8_t { BH_PASSIVE, BH_SKITTISH, BH_NEUTRAL, BH_HOSTILE };
struct Body {
    const char* name;
    uint8_t plan, behave;
    float len, hgt, wid;  // blocks
    v3 c1, c2;            // body, head/legs
    float speed, hp, dmg;
    bool aquatic = false;
    uint8_t budget = 0;   // 0 ambient, 1 resident, 2 predator (spawn caps)
};
// Mob kinds: surface animals are species of the roster (src/mob_data.h, 0..SPECIES_N-1); cave creatures are the
// generator's cave kinds (Gen::Mob) at CAVE_BASE and up.
constexpr int CAVE_BASE = 1000;
static const Body BODIES[] = {
    // name                plan      behave       len   hgt   wid   body colour              head/legs colour        speed hp   dmg
    {"chicken", PN_BIRD, BH_SKITTISH, 0.5f, 0.6f, 0.35f, {0.95f, 0.93f, 0.88f}, {0.85f, 0.25f, 0.15f}, 2.0f, 4, 0},
    {"rabbit", PN_QUAD, BH_SKITTISH, 0.5f, 0.45f, 0.3f, {0.62f, 0.52f, 0.40f}, {0.80f, 0.74f, 0.66f}, 4.5f, 3, 0},
    {"deer", PN_QUAD, BH_SKITTISH, 1.5f, 1.5f, 0.5f, {0.58f, 0.40f, 0.24f}, {0.45f, 0.32f, 0.20f}, 6.0f, 20, 0},
    {"boar", PN_QUAD, BH_NEUTRAL, 1.2f, 0.9f, 0.6f, {0.32f, 0.25f, 0.20f}, {0.25f, 0.20f, 0.16f}, 4.5f, 25, 6},
    {"wolf", PN_QUAD, BH_HOSTILE, 1.3f, 0.9f, 0.45f, {0.50f, 0.50f, 0.52f}, {0.38f, 0.38f, 0.40f}, 6.5f, 22, 8},
    {"fox", PN_QUAD, BH_SKITTISH, 0.9f, 0.6f, 0.35f, {0.85f, 0.42f, 0.15f}, {0.95f, 0.92f, 0.88f}, 6.0f, 10, 3},
    {"rat", PN_QUAD, BH_SKITTISH, 0.35f, 0.2f, 0.18f, {0.40f, 0.36f, 0.33f}, {0.70f, 0.55f, 0.55f}, 4.0f, 2, 1},
    {"bear", PN_BIG, BH_NEUTRAL, 2.0f, 1.5f, 1.0f, {0.36f, 0.25f, 0.16f}, {0.30f, 0.21f, 0.14f}, 5.0f, 60, 16},
    {"beaver", PN_QUAD, BH_SKITTISH, 0.8f, 0.45f, 0.4f, {0.42f, 0.28f, 0.16f}, {0.22f, 0.16f, 0.12f}, 2.5f, 8, 2},
    {"herd", PN_QUAD, BH_SKITTISH, 1.8f, 1.5f, 0.7f, {0.55f, 0.45f, 0.32f}, {0.30f, 0.25f, 0.20f}, 5.5f, 30, 0},
    {"mountain goat", PN_QUAD, BH_SKITTISH, 1.2f, 1.1f, 0.45f, {0.92f, 0.90f, 0.85f}, {0.40f, 0.38f, 0.35f}, 5.0f, 18, 4},
    {"eagle", PN_FLYER, BH_PASSIVE, 0.8f, 0.6f, 1.8f, {0.35f, 0.25f, 0.15f}, {0.95f, 0.95f, 0.92f}, 9.0f, 8, 3},
    {"snow leopard", PN_QUAD, BH_HOSTILE, 1.4f, 0.8f, 0.45f, {0.88f, 0.87f, 0.84f}, {0.40f, 0.40f, 0.42f}, 7.0f, 26, 10},
    {"crocodile", PN_LOW, BH_HOSTILE, 3.0f, 0.5f, 0.8f, {0.30f, 0.38f, 0.22f}, {0.25f, 0.30f, 0.18f}, 4.0f, 45, 14},
    {"crab", PN_CRAB, BH_SKITTISH, 0.4f, 0.25f, 0.45f, {0.85f, 0.30f, 0.20f}, {0.95f, 0.45f, 0.30f}, 2.0f, 3, 1},
    {"fish", PN_FISH, BH_SKITTISH, 0.6f, 0.3f, 0.15f, {0.55f, 0.62f, 0.70f}, {0.85f, 0.80f, 0.55f}, 3.0f, 3, 0},
    {"camel", PN_BIG, BH_PASSIVE, 2.2f, 2.2f, 0.7f, {0.80f, 0.66f, 0.45f}, {0.72f, 0.58f, 0.40f}, 4.0f, 35, 0},
    {"lizard", PN_LOW, BH_SKITTISH, 0.5f, 0.15f, 0.15f, {0.55f, 0.60f, 0.30f}, {0.45f, 0.50f, 0.25f}, 5.0f, 3, 0},
    {"frog", PN_FROG, BH_SKITTISH, 0.3f, 0.2f, 0.25f, {0.30f, 0.60f, 0.25f}, {0.85f, 0.80f, 0.45f}, 3.0f, 2, 0},
    {"bat", PN_FLYER, BH_PASSIVE, 0.3f, 0.25f, 0.6f, {0.20f, 0.17f, 0.15f}, {0.30f, 0.25f, 0.22f}, 6.0f, 3, 0},
    {"centipede", PN_BUG, BH_HOSTILE, 1.6f, 0.3f, 0.3f, {0.55f, 0.20f, 0.10f}, {0.75f, 0.55f, 0.20f}, 4.5f, 20, 9},
    {"cave salamander", PN_LOW, BH_SKITTISH, 0.5f, 0.15f, 0.15f, {0.90f, 0.75f, 0.75f}, {0.95f, 0.60f, 0.60f}, 2.5f, 3, 0},
    {"cave spider", PN_BUG, BH_HOSTILE, 0.9f, 0.5f, 0.9f, {0.18f, 0.16f, 0.16f}, {0.55f, 0.10f, 0.10f}, 5.5f, 14, 7},
    {"fungal crawler", PN_BUG, BH_HOSTILE, 1.0f, 0.5f, 0.6f, {0.55f, 0.40f, 0.60f}, {0.40f, 0.90f, 0.70f}, 3.0f, 16, 6},
    {"ice beetle", PN_BUG, BH_HOSTILE, 0.8f, 0.45f, 0.6f, {0.60f, 0.80f, 0.95f}, {0.30f, 0.45f, 0.60f}, 3.5f, 18, 6},
    {"magma slug", PN_SLUG, BH_HOSTILE, 1.0f, 0.4f, 0.5f, {0.20f, 0.12f, 0.10f}, {1.00f, 0.45f, 0.10f}, 1.5f, 20, 10},
    {"crystal mite", PN_BUG, BH_HOSTILE, 0.35f, 0.25f, 0.3f, {0.75f, 0.55f, 0.95f}, {0.90f, 0.85f, 1.00f}, 5.0f, 4, 3},
    {"cave stalker", PN_BIG, BH_HOSTILE, 1.8f, 1.6f, 0.7f, {0.15f, 0.15f, 0.18f}, {0.70f, 0.85f, 0.95f}, 6.5f, 50, 15},
    // kinds the roster may add (matched by name): big animals, the sea, birds, insects
    {"elephant", PN_BIG, BH_NEUTRAL, 4.0f, 3.2f, 1.8f, {0.50f, 0.48f, 0.46f}, {0.42f, 0.40f, 0.38f}, 4.0f, 120, 25},
    {"hippo", PN_BIG, BH_HOSTILE, 3.2f, 1.6f, 1.5f, {0.50f, 0.42f, 0.45f}, {0.75f, 0.55f, 0.55f}, 4.0f, 90, 22},
    {"giraffe", PN_BIG, BH_SKITTISH, 2.0f, 4.5f, 0.8f, {0.90f, 0.72f, 0.40f}, {0.55f, 0.35f, 0.18f}, 6.0f, 50, 0},
    {"rhino", PN_BIG, BH_NEUTRAL, 3.2f, 1.8f, 1.3f, {0.55f, 0.55f, 0.52f}, {0.45f, 0.45f, 0.42f}, 5.0f, 100, 24},
    {"bison", PN_BIG, BH_NEUTRAL, 2.8f, 1.9f, 1.1f, {0.30f, 0.22f, 0.15f}, {0.22f, 0.16f, 0.12f}, 5.0f, 70, 14},
    {"moose", PN_BIG, BH_NEUTRAL, 2.6f, 2.2f, 0.9f, {0.30f, 0.22f, 0.16f}, {0.55f, 0.45f, 0.32f}, 5.0f, 60, 12},
    {"mammoth", PN_BIG, BH_NEUTRAL, 4.2f, 3.4f, 2.0f, {0.42f, 0.28f, 0.18f}, {0.90f, 0.88f, 0.80f}, 4.0f, 140, 28},
    {"horse", PN_QUAD, BH_SKITTISH, 2.0f, 1.7f, 0.6f, {0.50f, 0.34f, 0.22f}, {0.20f, 0.15f, 0.12f}, 8.0f, 30, 0},
    {"zebra", PN_QUAD, BH_SKITTISH, 2.0f, 1.6f, 0.6f, {0.92f, 0.92f, 0.90f}, {0.12f, 0.12f, 0.12f}, 8.0f, 30, 0},
    {"antelope", PN_QUAD, BH_SKITTISH, 1.4f, 1.3f, 0.45f, {0.78f, 0.58f, 0.35f}, {0.95f, 0.92f, 0.86f}, 8.0f, 18, 0},
    {"lion", PN_QUAD, BH_HOSTILE, 2.0f, 1.2f, 0.6f, {0.80f, 0.62f, 0.35f}, {0.55f, 0.38f, 0.20f}, 7.5f, 45, 16},
    {"tiger", PN_QUAD, BH_HOSTILE, 2.2f, 1.1f, 0.6f, {0.90f, 0.50f, 0.15f}, {0.10f, 0.10f, 0.10f}, 7.5f, 50, 18},
    {"monkey", PN_QUAD, BH_SKITTISH, 0.6f, 0.6f, 0.3f, {0.50f, 0.38f, 0.25f}, {0.80f, 0.65f, 0.50f}, 5.0f, 8, 2},
    {"turtle", PN_LOW, BH_PASSIVE, 1.0f, 0.4f, 0.8f, {0.35f, 0.45f, 0.30f}, {0.55f, 0.60f, 0.40f}, 1.5f, 20, 0},
    {"tortoise", PN_LOW, BH_PASSIVE, 0.9f, 0.5f, 0.7f, {0.45f, 0.38f, 0.25f}, {0.55f, 0.50f, 0.38f}, 0.8f, 25, 0},
    {"snake", PN_SNAKE, BH_NEUTRAL, 1.5f, 0.15f, 0.15f, {0.40f, 0.45f, 0.25f}, {0.25f, 0.30f, 0.15f}, 3.0f, 6, 5},
    {"seal", PN_FISH, BH_PASSIVE, 1.6f, 0.6f, 0.6f, {0.45f, 0.45f, 0.48f}, {0.35f, 0.35f, 0.38f}, 4.0f, 25, 0},
    {"walrus", PN_FISH, BH_NEUTRAL, 2.6f, 1.0f, 1.0f, {0.55f, 0.38f, 0.30f}, {0.95f, 0.92f, 0.85f}, 3.0f, 60, 12},
    {"polar bear", PN_BIG, BH_HOSTILE, 2.4f, 1.6f, 1.0f, {0.95f, 0.94f, 0.90f}, {0.20f, 0.20f, 0.20f}, 5.5f, 70, 18},
    {"penguin", PN_BIRD, BH_PASSIVE, 0.5f, 0.8f, 0.35f, {0.10f, 0.10f, 0.12f}, {0.95f, 0.95f, 0.95f}, 1.5f, 6, 0},
    {"dolphin", PN_FISH, BH_PASSIVE, 2.2f, 0.6f, 0.6f, {0.50f, 0.58f, 0.66f}, {0.80f, 0.85f, 0.90f}, 8.0f, 25, 0},
    {"shark", PN_FISH, BH_HOSTILE, 3.0f, 0.9f, 0.8f, {0.42f, 0.46f, 0.52f}, {0.85f, 0.88f, 0.90f}, 6.0f, 60, 18},
    {"whale", PN_FISH, BH_PASSIVE, 12.0f, 3.0f, 3.0f, {0.25f, 0.30f, 0.38f}, {0.70f, 0.72f, 0.75f}, 3.0f, 400, 0},
    {"jellyfish", PN_SLUG, BH_HOSTILE, 0.6f, 0.6f, 0.6f, {0.85f, 0.70f, 0.95f}, {0.95f, 0.85f, 1.00f}, 0.8f, 2, 3},
    {"octopus", PN_SLUG, BH_SKITTISH, 0.8f, 0.6f, 0.8f, {0.80f, 0.35f, 0.30f}, {0.90f, 0.55f, 0.45f}, 2.5f, 10, 2},
    {"owl", PN_FLYER, BH_PASSIVE, 0.5f, 0.5f, 1.0f, {0.55f, 0.45f, 0.35f}, {0.85f, 0.80f, 0.70f}, 6.0f, 5, 0},
    {"duck", PN_BIRD, BH_SKITTISH, 0.5f, 0.45f, 0.3f, {0.45f, 0.35f, 0.25f}, {0.15f, 0.45f, 0.25f}, 2.5f, 4, 0},
    {"bee", PN_FLYER, BH_NEUTRAL, 0.2f, 0.15f, 0.25f, {0.95f, 0.80f, 0.15f}, {0.10f, 0.10f, 0.10f}, 4.0f, 1, 2},
    {"butterfly", PN_FLYER, BH_PASSIVE, 0.15f, 0.1f, 0.3f, {0.95f, 0.55f, 0.15f}, {0.15f, 0.15f, 0.15f}, 2.0f, 1, 0},
};
static const int NBODIES = sizeof(BODIES) / sizeof(BODIES[0]);

// A roster species' body, from its plan, size, colours and temper.
static Body speciesBody(int s) {
    const Species& S = SPECIES[s];
    Body b{};
    const MobLook lk = speciesLook(s);
    b.name = lk.name; b.plan = lk.plan; b.len = lk.len; b.hgt = lk.hgt; b.wid = lk.wid; b.c1 = lk.c1; b.c2 = lk.c2;
    b.speed = S.speed * 0.6f;  // (the roster's speed is a flat-out run; wandering and chasing use less)
    b.hp = S.hp;
    b.dmg = S.damage;
    b.aquatic = (S.flags & MF_AQUATIC) != 0;
    switch (S.temper) {
    case MT_HOSTILE: b.behave = BH_HOSTILE; break;
    case MT_NEUTRAL: b.behave = BH_NEUTRAL; break;
    case MT_PASSIVE: case MT_FLYING: case MT_SWIMMING: b.behave = BH_PASSIVE; break;
    default: b.behave = BH_SKITTISH; break;
    }
    if (S.flags & MF_HOSTILE) b.behave = BH_HOSTILE;
    else if ((S.flags & MF_PROVOKED) && b.behave != BH_HOSTILE) b.behave = BH_NEUTRAL;
    b.budget = b.behave == BH_HOSTILE || (b.dmg >= 10 && b.behave == BH_NEUTRAL) ? 2 : S.hp >= 30 ? 1 : 0;
    return b;
}
// A cave creature's body: by name from the table, or a fallback guessed from its name and the roster's flags.
static Body bodyFor(int kind) {
    if (kind < CAVE_BASE) return speciesBody(kind >= 0 && kind < SPECIES_N ? kind : 0);
    kind -= CAVE_BASE;
    const Gen::MobDef& d = Gen::mobDef(kind);
    auto withFlags = [&](Body b) { b.aquatic = d.aquatic; b.budget = d.budget; return b; };
    for (int i = 0; i < NBODIES; i++)
        if (!strcmp(BODIES[i].name, d.name)) return withFlags(BODIES[i]);
    for (int i = 0; i < NBODIES; i++)
        if (strstr(d.name, BODIES[i].name)) { Body b = BODIES[i]; b.name = d.name; return withFlags(b); }
    Body b{d.name, PN_QUAD, BH_SKITTISH, 1.0f, 0.8f, 0.45f, {0.55f, 0.45f, 0.35f}, {0.40f, 0.32f, 0.25f}, 4.0f, 12, 3};
    auto has = [&](const char* s) { return strstr(d.name, s) != nullptr; };
    uint32_t h = 2166136261u;
    for (const char* c = d.name; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    b.c1 = {0.3f + (h & 255) / 512.0f, 0.3f + ((h >> 8) & 255) / 640.0f, 0.25f + ((h >> 16) & 255) / 768.0f};
    if (d.aquatic) { b.plan = PN_FISH; b.speed = 3; }
    else if (has("bird") || has("hawk") || has("gull") || has("crow") || has("vulture") || has("parrot")) { b.plan = PN_FLYER; b.len = 0.5f; b.wid = 1.0f; b.speed = 7; }
    else if (has("beetle") || has("ant") || has("spider") || has("scorpion") || has("mite") || has("worm")) { b.plan = PN_BUG; b.len = 0.6f; b.hgt = 0.35f; }
    if (d.hostile) { b.behave = BH_HOSTILE; b.dmg = 6; }
    return withFlags(b);
}
static std::vector<Body> g_species, g_cave;
static const Body& body(int kind) {
    if (g_species.empty()) {
        for (int k = 0; k < SPECIES_N; k++) g_species.push_back(bodyFor(k));
        for (int k = 0; k < Gen::MOB_N; k++) g_cave.push_back(bodyFor(CAVE_BASE + k));
    }
    if (kind >= CAVE_BASE) return g_cave[std::min(kind - CAVE_BASE, (int)g_cave.size() - 1)];
    return g_species[kind >= 0 && kind < SPECIES_N ? kind : 0];
}
// The field guide's list of creatures: roster species, then cave kinds (kind ids as above).
int mobKindCount() { return SPECIES_N; }  // (the underground kinds are the roster's last CAVE_MOBS_N species)
int mobKindByIndex(int i) { return i; }
const char* mobKindName(int kind) { return body(kind).name; }

// ---------------- the live mobs ----------------
struct MobE {
    int kind;
    dv3 p;           // feet centre (swimmers and flyers: body centre)
    v3 v{0, 0, 0};
    float yaw = 0, hp = 1, t = 0, anim = 0, hurt = 0, atkCd = 0, alarm = 0, think = 0;
    float wantYaw = 0, wantSpeed = 0, flyY = 0;
    bool onGround = false, inLiq = false, angry = false;
    uint32_t id = 0, group = 0;
};
static std::vector<MobE> g_mobs;
bool g_mobsInShots = false;
static uint32_t g_nextId = 1;
static float g_spawnT = 0;
static uint32_t g_rng = 0x9E3779B9u;
static float frand() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (g_rng & 0xFFFFFF) / 16777216.0f; }

static bool loadedAt(int x, int z) { return W.chunk(fdiv(x, CS), fdiv(z, CS), false) != nullptr; }
static bool mobBoxHits(const MobE& m, dv3 p) {
    const Body& b = body(m.kind);
    float r = std::max(0.15f, std::min(b.wid, b.len) * 0.45f), h = std::max(0.2f, b.hgt);
    return W.boxHits({p.x - r, p.y, p.z - r}, {p.x + r, p.y + h, p.z + r});
}
static bool liquidAt(dv3 p) { return isLiquid(W.get((int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z))); }

int mobCount() { return (int)g_mobs.size(); }
void mobsClear() { g_mobs.clear(); }

// ---------------- spawning ----------------
static int budgetCount(int budget, bool aquatic) {
    int n = 0;
    for (auto& m : g_mobs) { const Body& b = body(m.kind); n += b.budget == budget && b.aquatic == aquatic; }
    return n;
}
static void trySpawn() {
    int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
    int surf = W.topSolid(px, pz);
    bool underground = py < surf - 8;
    float a = frand() * 6.2831853f, r = underground ? 12 + frand() * 28 : 24 + frand() * 48;
    int x = px + (int)(std::cos(a) * r), z = pz + (int)(std::sin(a) * r);
    if (!loadedAt(x, z)) return;
    int y;
    bool water = false;
    if (underground) {  // an open spot with a floor, near the player's depth
        int y0 = py + (int)((frand() - 0.5f) * 30), found = -99999;
        for (int yy = y0 + 12; yy > y0 - 20; yy--)
            if (!W.solid(x, yy, z) && !W.solid(x, yy + 1, z) && W.solid(x, yy - 1, z)) { found = yy; break; }
        if (found == -99999) return;
        y = found;
        water = isLiquid(W.get(x, y, z));
    } else {
        int top = W.topSolid(x, z);
        y = top + 1;
        BlockId above = W.get(x, y, z);
        if (isLiquid(above)) { water = true; int t = y; while (t < y + 40 && isLiquid(W.get(x, t + 1, z))) t++; y = (y + t) / 2; }
        else if (W.solid(x, y, z) || W.solid(x, y + 1, z)) return;
    }
    if (std::abs(y - py) > 48) return;
    Gen::SpawnOption opt[6];
    float yt = W.gen.yearAt(g_time);
    // caves: the roster's underground kinds (CAVE_MOBS); the surface and its waters: the roster's species by biome
    int n = underground ? W.gen.spawnCave(x, y, z, yt, g_tod, opt, 6) : W.gen.spawnSpecies(x, y, z, yt, g_tod, opt, 6);
    if (!n) return;
    float tot = 0;
    for (int i = 0; i < n; i++) tot += opt[i].weight;
    float pick = frand() * tot;
    int k = 0;
    while (k < n - 1 && pick > opt[k].weight) { pick -= opt[k].weight; k++; }
    int kind = opt[k].mob;
    const Body& b = body(kind);
    bool flyer = b.plan == PN_FLYER;
    if (b.aquatic != water && !flyer && !(b.aquatic && b.plan != PN_FISH)) return;  // (amphibious kinds may start on land)
    if (water && !b.aquatic && !flyer) return;
    // budgets: few predators, a fair number of residents, more small ambient creatures
    static const int CAP[3] = {24, 18, 5};
    if (budgetCount(b.budget, b.aquatic) >= CAP[std::min<int>(b.budget, 2)]) return;
    if (g_mobs.size() >= 70) return;
    int group = std::max(1, (int)opt[k].group);
    uint32_t gid = g_nextId;
    for (int i = 0; i < group; i++) {
        MobE m;
        m.kind = kind;
        m.id = g_nextId++;
        m.group = gid;
        m.p = {x + 0.5 + (frand() - 0.5) * 4, (double)y, z + 0.5 + (frand() - 0.5) * 4};
        if (flyer) { m.p.y += 4 + frand() * 10; m.flyY = (float)m.p.y; }
        if (mobBoxHits(m, m.p)) { m.p = {x + 0.5, (double)y, z + 0.5}; if (mobBoxHits(m, m.p) && !flyer && !water) continue; }
        m.hp = b.hp;
        m.yaw = m.wantYaw = frand() * 6.2831853f;
        m.t = frand() * 10;
        g_mobs.push_back(m);
    }
}

// ---------------- behaviour and movement ----------------
static void hurtPlayer(float dmg, const char* who) {
    if (g_spectator || PL.hp <= 0) return;
    PL.hp -= dmg;
    say(std::string("A ") + who + " attacks you!", false);
    if (PL.hp <= 0) { static char why[96]; snprintf(why, sizeof why, "You were killed by a %s.", who); killPlayer(why); }
}

static void think(MobE& m, const Body& b, float distP, v3 toP) {
    // pick what to do next: graze/wander, follow the group, flee the player, or hunt them
    m.think = 1.0f + frand() * 2.5f;
    bool hunting = (b.behave == BH_HOSTILE || m.angry) && !g_spectator && PL.hp > 0 && distP < (m.angry ? 24 : 16);
    bool fleeing = !hunting && (b.behave == BH_SKITTISH || (b.behave != BH_HOSTILE && m.hurt > 0)) && distP < 8 + 6 * m.alarm && !g_spectator;
    if (hunting) { m.wantYaw = std::atan2(toP.x, -toP.z); m.wantSpeed = b.speed; m.think = 0.3f; return; }
    if (fleeing) { m.wantYaw = std::atan2(-toP.x, toP.z) + (frand() - 0.5f); m.wantSpeed = b.speed * 1.2f; m.alarm = 1; m.think = 0.5f; return; }
    m.alarm = std::max(0.0f, m.alarm - 0.3f);
    // stay with the group: head toward the others when straying
    if (m.group) {
        double sx = 0, sz = 0; int n = 0;
        for (auto& o : g_mobs) if (o.group == m.group && o.id != m.id) { sx += o.p.x; sz += o.p.z; n++; }
        if (n) {
            double cx = sx / n - m.p.x, cz = sz / n - m.p.z;
            if (cx * cx + cz * cz > 64) { m.wantYaw = (float)std::atan2(cx, -cz); m.wantSpeed = b.speed * 0.5f; return; }
        }
    }
    if (frand() < 0.45f) { m.wantSpeed = 0; return; }  // graze / rest
    m.wantYaw = m.yaw + (frand() - 0.5f) * 2.5f;
    m.wantSpeed = b.speed * (0.25f + 0.25f * frand());
}

static void moveMob(MobE& m, const Body& b, float dt) {
    float dy = std::remainder(m.wantYaw - m.yaw, 6.2831853f);
    m.yaw += std::max(-dt * 4, std::min(dt * 4, dy));
    v3 fwd{std::sin(m.yaw), 0, -std::cos(m.yaw)};
    m.inLiq = liquidAt(m.p + dv3{0, 0.2, 0});
    if (b.plan == PN_FLYER) {  // glide around a cruising height, with a slow bob
        m.flyY += (frand() - 0.5f) * dt * 2;
        int ground = W.topSolid((int)std::floor(m.p.x), (int)std::floor(m.p.z));
        if (m.flyY < ground + 3) m.flyY = (float)ground + 3;
        float sp = std::max(m.wantSpeed, b.speed * 0.6f);
        m.v = fwd * sp;
        m.v.y = ((m.flyY + std::sin(m.t * 1.3f)) - (float)m.p.y) * 1.5f;
    } else if (b.aquatic && b.plan == PN_FISH) {  // swim: stay in the water, turn back at its edge
        m.v = m.v * (1 - std::min(1.0f, dt * 2)) + fwd * (m.wantSpeed * dt * 2);
        m.v.y += (frand() - 0.5f) * dt;
        dv3 ahead = m.p + dv3{fwd.x * 1.2, m.v.y * 0.5, fwd.z * 1.2};
        if (!liquidAt(ahead)) { m.wantYaw = m.yaw + 3.1416f; m.v = m.v * 0.2f; }
        if (!m.inLiq) { m.v.y -= 20 * dt; }  // (stranded: flop back down)
        else if (!liquidAt(m.p + dv3{0, 0.6, 0})) m.v.y = std::min(m.v.y, 0.0f);
    } else {  // walk: gravity, step up one block, swim slowly in liquid
        float sp = m.wantSpeed;
        m.v.x = fwd.x * sp; m.v.z = fwd.z * sp;
        if (m.inLiq) { m.v.y = std::min(m.v.y + 14 * dt, 2.0f); m.v.x *= 0.5f; m.v.z *= 0.5f; }
        else m.v.y -= 24 * dt;
    }
    // move axis by axis against the blocks
    dv3 p = m.p;
    dv3 nx = p + dv3{m.v.x * dt, 0, 0};
    bool blocked = false;
    if (!mobBoxHits(m, nx)) p = nx; else blocked = true;
    dv3 nz = p + dv3{0, 0, m.v.z * dt};
    if (!mobBoxHits(m, nz)) p = nz; else blocked = true;
    dv3 ny = p + dv3{0, m.v.y * dt, 0};
    m.onGround = false;
    if (!mobBoxHits(m, ny)) p = ny;
    else { if (m.v.y < 0) m.onGround = true; m.v.y = 0; }
    if (blocked && b.plan != PN_FLYER && !(b.aquatic && b.plan == PN_FISH)) {
        if (m.onGround && !mobBoxHits(m, p + dv3{0, 1.05, 0})) m.v.y = 7.5f;  // hop up a block
        else if (m.onGround) m.wantYaw = m.yaw + 1.5f + frand();          // a wall: turn away
    }
    if (blocked && b.plan == PN_FLYER) { m.flyY += 2; m.wantYaw = m.yaw + 1.0f; }
    // don't walk off cliffs or into deep water when calm
    if (b.plan != PN_FLYER && !b.aquatic && m.onGround && m.alarm < 0.5f && !m.angry && m.wantSpeed > 0) {
        int fx = (int)std::floor(p.x + fwd.x), fz = (int)std::floor(p.z + fwd.z), fy = (int)std::floor(p.y);
        bool drop = !W.solid(fx, fy - 1, fz) && !W.solid(fx, fy - 2, fz) && !W.solid(fx, fy - 3, fz);
        bool wet = isLiquid(W.get(fx, fy - 1, fz)) || isLiquid(W.get(fx, fy, fz));
        if (drop || wet) { m.wantYaw = m.yaw + 3.1416f; m.wantSpeed *= 0.5f; }
    }
    float moved = (float)std::hypot(p.x - m.p.x, p.z - m.p.z);
    m.anim += moved * 2.2f;
    m.p = p;
}

void updateMobs(float dt) {
    if (g_smoke && !g_mobsInShots) return;
    // spawn a little at a time around the player
    g_spawnT -= dt;
    if (g_spawnT <= 0) { g_spawnT = 0.35f; for (int i = 0; i < 3; i++) trySpawn(); }
    for (size_t i = 0; i < g_mobs.size(); i++) {
        MobE& m = g_mobs[i];
        const Body& b = body(m.kind);
        m.t += dt;
        m.hurt = std::max(0.0f, m.hurt - dt);
        m.atkCd = std::max(0.0f, m.atkCd - dt);
        v3 toP{(float)(PL.pos.x - m.p.x), (float)(PL.pos.y - m.p.y), (float)(PL.pos.z - m.p.z)};
        float distP = std::sqrt(toP.x * toP.x + toP.z * toP.z);
        // despawn far away (and anything that fell out of the loaded world)
        if (distP > 110 || !loadedAt((int)std::floor(m.p.x), (int)std::floor(m.p.z)) || m.p.y < YMIN) { g_mobs[i] = g_mobs.back(); g_mobs.pop_back(); i--; continue; }
        m.think -= dt;
        if (m.think <= 0) think(m, b, distP, toP);
        moveMob(m, b, dt);
        // biting: hunters close enough hit the player
        if ((b.behave == BH_HOSTILE || m.angry) && b.dmg > 0 && m.atkCd <= 0) {
            float reach = 0.9f + b.len * 0.5f;
            if (distP < reach && std::fabs(toP.y) < 1.8f + b.hgt) { hurtPlayer(b.dmg, b.name); m.atkCd = 1.2f; }
        }
        // stinging jellies: touching one stings, whatever its mood (box jellies worst)
        if (m.kind >= 0 && m.kind < SPECIES_N && SPECIES[m.kind].plan == MP_JELLY && (SPECIES[m.kind].flags & MF_VENOM) && m.atkCd <= 0 && !g_spectator && PL.hp > 0
            && distP < 0.7f + b.len * 0.5f && std::fabs(toP.y) < 1.5f + b.hgt) {
            float d = strstr(b.name, "box") ? 18.0f : strstr(b.name, "war") ? 10.0f : 3.0f;
            PL.hp -= d;
            say(std::string("A ") + b.name + " stings you!", false);
            if (PL.hp <= 0) { static char why[96]; snprintf(why, sizeof why, "You were stung to death by a %s.", b.name); killPlayer(why); }
            m.atkCd = 2.0f;
        }
    }
}

// ---------------- the player hitting them ----------------
// The mob the player is looking at within reach (nearer than t), or -1.
int mobAimed(dv3 eye, v3 dir, float maxT, float* tHit) {
    int best = -1;
    float bt = maxT;
    for (size_t i = 0; i < g_mobs.size(); i++) {
        const MobE& m = g_mobs[i];
        const Body& b = body(m.kind);
        float r = std::max(0.25f, std::max(b.wid, b.len) * 0.5f), h = std::max(0.3f, b.hgt);
        double mn[3] = {m.p.x - r, m.p.y, m.p.z - r}, mx[3] = {m.p.x + r, m.p.y + h, m.p.z + r};
        double o[3] = {eye.x, eye.y, eye.z}, d[3] = {dir.x, dir.y, dir.z};
        double t0 = 0, t1 = bt;
        bool ok = true;
        for (int a = 0; a < 3 && ok; a++) {
            if (std::fabs(d[a]) < 1e-9) { if (o[a] < mn[a] || o[a] > mx[a]) ok = false; continue; }
            double ta = (mn[a] - o[a]) / d[a], tb = (mx[a] - o[a]) / d[a];
            if (ta > tb) std::swap(ta, tb);
            t0 = std::max(t0, ta); t1 = std::min(t1, tb);
            if (t0 > t1) ok = false;
        }
        if (ok && t0 < bt) { bt = (float)t0; best = (int)i; }
    }
    if (tHit) *tHit = bt;
    return best;
}
const char* mobName(int i) { return i >= 0 && i < (int)g_mobs.size() ? body(g_mobs[i].kind).name : ""; }
// What a creature leaves when killed: meat, hide and bone from mammals and reptiles (more from bigger ones), meat and
// feathers from birds, fish from fish, chitin from insects, spiders and crabs.
static void mobDrops(int kind, dv3 at, bool knife) {
    if (kind < 0 || kind >= SPECIES_N) return;
    const Species& s = SPECIES[kind];
    const float mass = s.len * std::max(s.height, 0.1f) * std::max(std::min(s.len, s.height), 0.1f);
    auto drop = [&](int item, int n) { if (item >= 0 && n > 0) g_drops.push_back({at + dv3{(frand() - 0.5) * 0.6, 0.3, (frand() - 0.5) * 0.6}, item, n, 0}); };
    const int big = std::min(12, 1 + (int)std::round(std::sqrt(mass) * 3));  // (1 for a hare, ~4 for a deer, 12 for a whale)
    // its own signature drop (unique_data.h): always from the big, rare and underground ones, half the time from small common ones
    { const UniqueDrop& u = UNIQUE_DROPS[UNIQUE_OF[kind]]; if (frand() < u.chance) drop(ID_UNIQUE + UNIQUE_OF[kind], 1); }
    switch (s.plan) {
    case MP_BIRD: case MP_WADER: case MP_SOAR:
        drop(IT_WHITE_MEAT, s.len >= 1.0f ? 2 : 1); drop(IT_DARK_MEAT, 1); drop(IT_ORGAN_MEAT, s.len >= 0.6f ? 1 : 0); drop(IT_FEATHER, 1 + (int)(frand() * 3)); drop(IT_BONE, s.len >= 0.5f ? 1 : 0); drop(IT_GUTS, s.len >= 0.8f ? 1 : 0); drop(IT_FAT, s.len >= 1.0f ? 1 : 0); break;
    case MP_BAT: drop(IT_DARK_MEAT, s.len >= 0.3f ? 1 : 0); break;
    case MP_FISH: case MP_EEL: case MP_RAY: drop(IT_RAW_FISH, std::max(1, big / 2) + (knife ? 1 : 0)); drop(IT_FISH_OIL, s.len >= 1.0f ? 1 : 0); drop(IT_SCALES, s.plan == MP_FISH ? 1 : 0); drop(IT_GUTS, s.len >= 0.8f ? 1 : 0); break;
    case MP_SHARK: case MP_DOLPHIN: case MP_WHALE: drop(IT_RAW_FISH, big); drop(IT_FAT, s.plan == MP_SHARK ? 1 : big / 2); drop(IT_BONE, big / 4); drop(IT_LARGE_BONE, s.plan == MP_WHALE ? big / 3 : 0); drop(IT_GUTS, 1); drop(IT_WHALE_OIL, s.plan == MP_WHALE ? 2 + big / 3 : 0); drop(IT_BLUBBER, s.plan == MP_SHARK ? 0 : 1 + big / 3); drop(IT_FISH_OIL, s.plan == MP_SHARK ? 1 : 0); break;
    case MP_OCTOPUS: drop(IT_RAW_FISH, 1); break;
    case MP_SEAL: drop(IT_RAW_MEAT, big); drop(IT_ORGAN_MEAT, 1 + big / 6); drop(IT_BLUBBER, 1 + big / 2); drop(blockItem(B_IVORY), strstr(s.name, "walrus") ? 1 : 0); drop(IT_HIDE, 1 + big / 4); drop(IT_BONE, 1 + big / 4); drop(IT_LARGE_BONE, s.len >= 2.5f ? 1 : 0); drop(IT_GUTS, 1); break;
    case MP_BUG: case MP_CRAB: case MP_MOTH: {  // insects, spiders, crabs: chitin, and by kind silk, wax and honey, venom, light, jaws, stings, wings, acid, grubs, dye, lac
        auto has = [&](const char* w) { return strstr(s.name, w) != nullptr; };
        if (s.plan != MP_MOTH) drop(IT_CHITIN, s.len >= 0.25f ? 1 + (int)(s.len * 1.5f) : 0);
        if (has("spider") || has("tarantula") || has("silkworm")) drop(IT_SILK, 1 + (int)(frand() * 2) + (int)s.len);
        if (has("bee") && !has("beetle")) { drop(IT_HONEYCOMB, frand() < 0.5f ? 1 : 0); drop(IT_BEESWAX, frand() < 0.5f ? 1 : 0); }
        if (s.flags & MF_VENOM) drop(IT_VENOM, 1);
        if (s.flags & MF_GLOW) drop(IT_GLOW_SAC, 1);
        if (s.len >= 0.9f && (has("ant") || has("beetle") || has("termite") || has("mantis") || has("centipede"))) drop(IT_MANDIBLE, 1 + (s.len >= 1.5f ? 1 : 0));  // (big jaws: blades)
        if (has("scorpion") || has("wasp") || has("hornet") || (has("bee") && !has("beetle"))) drop(IT_STINGER, s.len >= 0.5f ? 1 : frand() < 0.5f ? 1 : 0);
        if (s.plan == MP_MOTH && s.len >= 0.4f) drop(IT_WING, s.len >= 1.0f ? 2 : 1);
        if (has("ant") && !has("mantis")) drop(IT_FORMIC_ACID, 1);
        if (has("beetle") || has("termite") || has("cricket") || has("grasshopper") || has("locust") || has("silkworm")) drop(IT_GRUB, frand() < 0.4f ? 1 : 0);
        if (has("cochineal")) drop(IT_RED_DYE, 1 + (int)(frand() * 2));
        if (has("lac bug")) drop(IT_SHELLAC, 1);
        break;
    }
    case MP_JELLY: if (s.flags & MF_GLOW) drop(IT_GLOW_SAC, 1); break;
    case MP_SLUG: if (s.flags & MF_GLOW) drop(IT_GLOW_SAC, 1); else if (strstr(s.name, "snail")) drop(IT_CHITIN, 1); break;
    case MP_FROG: if (s.flags & MF_VENOM) drop(IT_VENOM, 1); else drop(IT_WHITE_MEAT, 1); break;
    case MP_SNAKE: drop(s.len >= 1 ? IT_WHITE_MEAT : -1, 1 + (int)(s.len / 3)); drop(IT_SCALES, s.len >= 0.8f && !strstr(s.name, "worm") && !strstr(s.name, "wyrm") ? 1 + (int)(s.len / 2) : 0); drop(IT_BONE, s.len >= 1.5f && !strstr(s.name, "worm") ? 1 : 0); if (strstr(s.name, "wyrm")) { drop(IT_SCALES, 4); drop(IT_GLOW_SAC, 2); } else if (strstr(s.name, "worm")) drop(IT_GRUB, 1 + (int)(s.len / 1.5f)); if (s.flags & MF_VENOM) drop(IT_VENOM, 1); break;
    default: {  // the four-legged, primates, reptiles: muscle (raw meat), fat, guts, sinew, small and large bones, and hide or scales
        const bool scaly = s.plan == MP_LIZARD || s.plan == MP_CROC || s.plan == MP_TURTLE;
        // (red meat from mammals; white and dark from reptiles and small game such as hares and rabbits)
        const bool white = scaly || s.plan == MP_FROG || strstr(s.name, "hare") || strstr(s.name, "rabbit") || strstr(s.name, "squirrel");
        const int meat = knife ? big + (big + 1) / 2 : big;  // (butchered with a knife: half as much again)
        if (white) { drop(IT_WHITE_MEAT, (meat + 1) / 2); drop(IT_DARK_MEAT, meat / 2); } else drop(IT_RAW_MEAT, meat);
        drop(IT_ORGAN_MEAT, s.len >= 0.4f ? 1 + big / 6 : 0);
        drop(IT_FAT, s.len >= 0.6f ? (big + 1) / 3 : 0);
        drop(IT_GUTS, s.len >= 0.5f ? 1 : 0);
        drop(IT_SINEW, s.len >= 1.2f ? 1 + big / 6 : 0);
        drop(IT_BONE, s.len >= 0.4f ? 1 + big / 4 : 0);
        drop(IT_LARGE_BONE, s.len >= 1.4f ? 1 + big / 5 : 0);
        auto has = [&](const char* w) { return strstr(s.name, w) != nullptr; };
        // the skin: scales, a turtle's shell, a fur pelt from the furred, a hide from the rest (a knife gets more)
        const bool furred = !scaly && (has("bear") || has("wolf") || has("fox") || has("lynx") || has("leopard") || has("tiger") || has("lion") || has("jaguar") || has("cougar") || has("cat") || has("beaver") || has("otter") || has("mink") || has("marten") || has("sable") || has("ermine") || has("weasel") || has("rabbit") || has("hare") || has("squirrel") || has("raccoon") || has("badger") || has("wolverine") || has("mole") || has("monkey") || has("musk ox") || has("yak") || has("coyote") || has("jackal") || has("hyena") || has("panda"));
        const int skins = s.len >= 0.3f ? (knife ? 2 + big / 3 : 1 + big / 4) : 0;
        if (s.plan == MP_TURTLE) drop(IT_TURTLE_SHELL, 1);
        else if (scaly) drop(IT_SCALES, 1 + big / 3);
        else drop(furred ? IT_FUR_PELT : IT_HIDE, skins);
        if (has("deer") || has("elk") || has("moose") || has("caribou") || has("reindeer") || has("wapiti")) drop(IT_ANTLER, frand() < 0.6f ? 1 : 0);
        if (has("bison") || has("buffalo") || has("cattle") || has("ox") || has("yak") || has("goat") || has("ibex") || has("sheep") || has("mouflon") || has("antelope") || has("gazelle") || has("oryx") || has("rhino") || has("wildebeest") || has("saiga") || has("kudu") || has("eland")) drop(IT_HORN, has("rhino") ? 1 : 2);
        if (has("sheep") || has("mouflon") || has("goat") || has("yak") || has("musk ox") || has("alpaca") || has("llama") || has("vicu")) drop(IT_WOOL, 1 + big / 3 + (knife ? 1 : 0));
        if (has("elephant") || has("mammoth") || has("walrus") || has("narwhal") || has("hippo")) drop(blockItem(B_IVORY), 1);
        break;
    }
    }
}
int mobKindAt(int i) { return i >= 0 && i < (int)g_mobs.size() ? g_mobs[i].kind : -1; }
void hitMob(int i, float dmg, v3 dir) {
    if (i < 0 || i >= (int)g_mobs.size()) return;
    MobE& m = g_mobs[i];
    const Body& b = body(m.kind);
    m.hp -= dmg;
    m.hurt = 0.5f;
    m.v.x += dir.x * 6; m.v.z += dir.z * 6; m.v.y = 4;
    if (b.behave == BH_NEUTRAL || b.behave == BH_HOSTILE) {  // fight back; the group joins in
        for (auto& o : g_mobs) if (o.group == m.group && body(o.kind).behave == BH_NEUTRAL) o.angry = true;
        m.angry = true;
    }
    m.alarm = 1; m.think = 0;
    if (m.hp <= 0) {
        say(std::string("You killed the ") + b.name + ".");
        mobDrops(m.kind, m.p, toolKind(heldItem()) == TOOL_KNIFE);
        g_mobs[i] = g_mobs.back();
        g_mobs.pop_back();
    }
}

// ---------------- what's nearby (the field guide) ----------------
void mobsNear(float r, std::vector<int>& kinds) {
    kinds.clear();
    for (auto& m : g_mobs) {
        double dx = m.p.x - PL.pos.x, dy = m.p.y - PL.pos.y, dz = m.p.z - PL.pos.z;
        if (dx * dx + dy * dy + dz * dz < r * r) kinds.push_back(m.kind);
    }
}

// ---------------- models ----------------
// Boxes for the renderer: a world-space centre, half sizes, a yaw, and a colour.
// (a model shown on its own, for model pictures: -shotlist lines with a creature kind; it isn't simulated)
static MobE g_disp;
static bool g_dispOn = false;
void mobsDisplay(int kind, dv3 p, float yaw) {
    if (kind < 0) { g_dispOn = false; return; }
    g_disp = MobE{};
    g_disp.kind = kind; g_disp.p = p; g_disp.yaw = g_disp.wantYaw = yaw; g_disp.anim = 0.8f; g_disp.t = 0.3f;
    g_dispOn = true;
}
bool mobKindSize(int kind, float& len, float& hgt) { const Body& b = body(kind); len = b.len; hgt = b.hgt; return true; }

void mobBoxes(std::vector<MobBox>& out) {
    out.clear();
    static std::vector<const MobE*> list;
    list.clear();
    for (auto& m : g_mobs) list.push_back(&m);
    if (g_dispOn) list.push_back(&g_disp);
    for (const MobE* mp : list) {
        const MobE& m = *mp;
        const Body& b = body(m.kind);
        double dx = m.p.x - g_eye.x, dz = m.p.z - g_eye.z;
        if (dx * dx + dz * dz > 100.0 * 100) continue;
        MobLook look{b.name, b.plan, b.len, b.hgt, b.wid, b.c1, b.c2};
        if (m.kind >= 0 && m.kind < SPECIES_N && m.kind < CAVE_BASE) { look.species = m.kind; look.mp = SPECIES[m.kind].plan; look.way = SPECIES[m.kind].way; }
        MobPose pose{m.p, m.yaw, m.t, m.anim, m.hurt > 0, m.wantSpeed < 0.05f && m.alarm <= 0 && !m.angry && m.onGround};
        mobModel(look, pose, out);
    }
}

// (screenshots with -mobs: the position and name of the i-th nearest mob to a point, for framing a picture)
bool mobNearest(dv3 from, int nth, dv3& at, const char*& name) {  // (nth: 0 the nearest, 1 the next ...)
    std::vector<std::pair<double, int>> d;
    for (size_t i = 0; i < g_mobs.size(); i++) {
        const Body& b = body(g_mobs[i].kind);
        if (b.len < 0.8f || b.plan == PN_FLYER) continue;  // (something big enough to see, on the ground)
        double dx = g_mobs[i].p.x - from.x, dz = g_mobs[i].p.z - from.z;
        d.push_back({dx * dx + dz * dz, (int)i});
    }
    if (nth >= (int)d.size()) return false;
    std::nth_element(d.begin(), d.begin() + nth, d.end());
    std::sort(d.begin(), d.begin() + nth + 1);
    const MobE& m = g_mobs[d[nth].second];
    at = m.p;
    name = body(m.kind).name;
    return true;
}

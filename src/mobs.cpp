// Mobs: the creatures of the world. Which kinds may live at a spot (and when) comes from the generator's spawn
// rules (Gen::spawnSpecies for the roster on the surface and in its waters, Gen::spawnRules for cave creatures); this file spawns them
// around the player, moves them (walking with step-ups, swimming, flying), runs their behaviour (grazing, herding,
// fleeing, hunting, fighting back), lets the player hit them and them hit the player, and builds their blocky models
// (a body, a head and legs, animated as they walk) for the renderer.
// The creatures near the player are saved with the world (mobsSave/mobsLoad); farther ones despawn and the world
// fills again as you move. Walkers find their way with short A* paths; predators hunt prey; groups move together;
// each kind keeps its hours (day, night, dusk) and sleeps outside them; flyers keep under cave roofs.
#include "bryce.h"
#include "biomes.h"
#include "mob_data.h"
#include "unique_data.h"
#include "atlas_data.h"
#include "build.h"
#include "content.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>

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
constexpr int GUARDIAN_KIND = 5000;  // (v112) the crystal guardian of a deep ruin: not in the roster
static const Body GUARDIAN_BODY{"crystal guardian", PN_BIG, BH_HOSTILE, 2.4f, 3.2f, 1.4f, {0.55f, 0.85f, 0.75f}, {0.75f, 0.55f, 0.95f}, 3.8f, 420, 22};
static const Body& body(int kind) {
    if (kind == GUARDIAN_KIND) return GUARDIAN_BODY;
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
// How a kind moves and lives, worked out once from its body and the roster (see kindInfo).
enum Move : uint8_t { MV_WALK, MV_FLY, MV_SWIM };
struct KindInfo {
    uint8_t move;     // walking (with swimming at the surface), flying, or water-only swimming
    bool amphib;      // at home in water and on land (otters, beavers, seals, crocodiles, turtles, frogs ...)
    bool fowl;        // a walking bird: floats when it is on water
    bool hunter;      // stalks prey of its own (wolves, big cats, raptors, sharks ...)
    bool bat;         // hangs from a cave roof to sleep
    uint8_t active;   // 1 day, 2 night, 3 dawn and dusk (and night), 7 any time
    uint8_t call;     // its voice (SND_*: the sound it makes now and then), 255 silent
    float callPitch;
    bool flock;       // moves as one with its group (flocks, schools, swarms, herds)
};
static std::vector<KindInfo> g_info;
static int voiceOf(const Body& b, int kind, float& pitch);
static const KindInfo& kindInfo(int kind) {
    if (g_info.empty()) {
        g_info.resize(SPECIES_N);
        for (int k = 0; k < SPECIES_N; k++) {
            const Body& b = body(k);
            const Species& S = SPECIES[k];
            KindInfo& I = g_info[k];
            bool water = S.plan == MP_FISH || S.plan == MP_SHARK || S.plan == MP_RAY || S.plan == MP_EEL || S.plan == MP_OCTOPUS || S.plan == MP_JELLY || S.plan == MP_DOLPHIN || S.plan == MP_WHALE;
            I.move = b.plan == PN_FLYER ? MV_FLY : (b.aquatic && water) ? MV_SWIM : MV_WALK;
            I.amphib = I.move == MV_WALK && (b.aquatic || S.way == MW_SWIM || S.plan == MP_SEAL || S.plan == MP_CROC || S.plan == MP_TURTLE || S.plan == MP_FROG);
            I.fowl = b.plan == PN_BIRD;
            I.hunter = (S.way == MW_HUNT || (b.behave == BH_HOSTILE && b.dmg >= 5)) && S.plan != MP_JELLY && b.dmg > 0;
            I.bat = S.plan == MP_BAT;
            I.active = (S.flags & MF_NIGHT) ? 2 : (S.flags & MF_DUSK) ? 3 : 1;
            if (k >= SURFACE_SPECIES_N || I.move == MV_SWIM) I.active = 7;  // (underground and under water: no day)
            I.flock = S.way == MW_FLOCK || S.way == MW_SCHOOL || S.way == MW_SWARM || S.way == MW_GRAZE || S.temper == MT_HERDING;
            I.call = (uint8_t)voiceOf(b, k, I.callPitch);
        }
    }
    if (kind == GUARDIAN_KIND) {
        static KindInfo G{MV_WALK, false, false, true, false, 7, (uint8_t)SND_CALL_ROAR, 0.45f, false};
        return G;
    }
    return g_info[kind >= 0 && kind < SPECIES_N ? kind : 0];
}
static bool activeNow(const KindInfo& I) {
    float t = g_sunT;
    bool day = t > 0.22f && t < 0.79f, dusk = (t > 0.19f && t < 0.33f) || (t > 0.7f && t < 0.84f);
    switch (I.active) {
    case 1: return day;
    case 2: return !day || dusk;
    case 3: return dusk || !day;
    default: return true;
    }
}

struct WP { int x, y, z; };
constexpr int MOB_PATH_N = 24;
struct MobE {
    int kind;
    dv3 p;           // feet centre (swimmers and flyers: body centre)
    v3 v{0, 0, 0};
    float yaw = 0, hp = 1, t = 0, anim = 0, hurt = 0, atkCd = 0, alarm = 0, think = 0;
    float wantYaw = 0, wantSpeed = 0, flyY = 0;
    bool onGround = false, inLiq = false, angry = false;
    uint32_t id = 0, group = 0;
    // behaviour
    uint32_t prey = 0;         // the creature it is hunting (id), 0 none
    uint32_t fleeFrom = 0;     // a predator it is running from (id)
    float hunger = 0;          // predators: 0 fed .. 1 hungry (they hunt from 0.6)
    float rest = 0;            // seconds of rest left (eating a kill, giving up a chase)
    float chase = 0;           // seconds into the current chase
    float air = 12, stuck = 0, callT = 0, depth = 0.5f;
    bool asleep = false, dead = false;
    // the world around a flyer or swimmer (refreshed now and then): floor and roof, or water bottom and surface
    float scanT = 0, floorY = 0, ceilY = 1e9f;
    float alt = 6;             // flyers: cruising height over the floor
    // a path (walkers): waypoints to a goal
    WP path[MOB_PATH_N];
    uint8_t pathN = 0, pathI = 0;
    dv3 goal{0, 0, 0};
    bool hasGoal = false;
    float repath = 0, goalSpeed = 0;
    dv3 lastP{0, 0, 0};
    // handled by the player (v91): on a lead, tied to a post, or driven with the crook for a while
    bool led = false, tied = false;
    dv3 tie{0, 0, 0};
    float herdT = 0;
    // livestock (v105): yours once fed; age in seconds (babies grow up in two days); fed, breeding and product timers
    bool owned = false;
    float age = 1e9f, fed = 0, breedT = 0, prodT = 0, woolT = 0;
    // a home (v107): settled at a habitat post, it stays near it and doesn't wander off or despawn
    bool homed = false;
    dv3 home{0, 0, 0};
};
static std::vector<MobE> g_mobs;
static uint32_t g_rideId = 0;  // (v106) the animal you sit on, 0 none
bool g_mobsInShots = false;
static uint32_t g_nextId = 1;
static float g_spawnT = 0;
static uint32_t g_rng = 0x9E3779B9u;
static float frand() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (g_rng & 0xFFFFFF) / 16777216.0f; }

static bool loadedAt(int x, int z) { return W.chunk(fdiv(x, CS), fdiv(z, CS), false) != nullptr; }
static bool mobBoxHits(const MobE& m, dv3 p) {
    const Body& b = body(m.kind);
    float r = std::max(0.15f, std::min(b.wid, b.len) * 0.45f), h = std::max(0.2f, b.hgt);
    if (kindInfo(m.kind).move == MV_FLY) r = std::min(r, 0.35f);  // (wings don't hit walls)
    return W.boxHits({p.x - r, p.y, p.z - r}, {p.x + r, p.y + h, p.z + r});
}
static bool liquidAt(dv3 p) { return isLiquid(W.get((int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z))); }
static bool waterish(BlockId b) { return isLiquid(b) || isWaterPlant(b); }

int mobCount() { return (int)g_mobs.size(); }
void mobsClear() { g_mobs.clear(); }

// sounds from a creature (audio.cpp): its call, a hit, its death
static void mobSound(const MobE& m, int snd, float vol, float pitch) { sndAt(snd, m.p + dv3{0, body(m.kind).hgt * 0.6, 0}, vol, pitch); }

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
        if (waterish(above)) { water = true; int t = y; while (t < y + 40 && waterish(W.get(x, t + 1, z))) t++; y = (y + t) / 2; }
        else if (W.solid(x, y, z) || W.solid(x, y + 1, z)) return;
    }
    if (std::abs(y - py) > 48) return;
    Gen::SpawnOption opt[6];
    float yt = W.gen.yearAt(g_time);
    // caves: the roster's underground kinds (CAVE_MOBS); the surface and its waters: the roster's species by biome
    int n = underground ? W.gen.spawnCave(x, y, z, yt, g_sunT, opt, 6) : W.gen.spawnSpecies(x, y, z, yt, g_sunT, opt, 6);
    if (!n) return;
    float tot = 0;
    for (int i = 0; i < n; i++) tot += opt[i].weight;
    float pick = frand() * tot;
    int k = 0;
    while (k < n - 1 && pick > opt[k].weight) { pick -= opt[k].weight; k++; }
    int kind = opt[k].mob;
    const Body& b = body(kind);
    const KindInfo& I = kindInfo(kind);
    bool flyer = I.move == MV_FLY;
    if (I.move == MV_SWIM && !water) return;                       // fish only in water
    if (water && I.move == MV_WALK && !I.amphib && !I.fowl) return;  // land animals not in it
    // budgets: few predators, a fair number of residents, more small ambient creatures
    const int CAP[3] = {24, 18, surv::diffRules(g_surv.diff).predators};  // (predators by difficulty: Easy 3 .. Master 8)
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
        if (flyer) { m.alt = underground ? 2 + frand() * 3 : 4 + frand() * 10; m.p.y += underground ? 1.5 : m.alt; m.flyY = (float)m.p.y; }
        if (mobBoxHits(m, m.p)) { m.p = {x + 0.5, (double)y, z + 0.5}; if (mobBoxHits(m, m.p) && !flyer && !water) continue; }
        m.hp = b.hp;
        m.yaw = m.wantYaw = frand() * 6.2831853f;
        m.t = frand() * 10;
        m.hunger = frand();
        m.depth = 0.2f + 0.6f * frand();
        m.callT = 4 + frand() * 30;
        m.lastP = m.p;
        g_mobs.push_back(m);
    }
}

// ---------------- paths (walkers) ----------------
// A* over the columns around the mob: a step is to a neighbouring column one block up, level, or up to three down,
// with room for the body; water costs extra (land animals wade and swim only when they must), lava and fire never.
// The search covers a 64 x 64 window and gives up after a budget of nodes, keeping the path to the node that got
// closest to the goal (a goal it can't reach still gets it as near as it can).
static int g_pathBudget = 0;
static bool standAt(int x, int y, int z, int h, bool& wet) {
    for (int i = 0; i < h; i++) {
        BlockId b = W.get(x, y + i, z);
        if (solidBlock(b) || isLava(b) || (isLiquid(b) && liquidDef(b).heat > 0)) return false;
    }
    BlockId f = W.get(x, y - 1, z);
    if (isLava(f) || (isLiquid(f) && liquidDef(f).heat > 0)) return false;
    BlockId here = W.get(x, y, z);
    wet = waterish(here) || waterish(f);
    return solidBlock(f) || wet;
}
static bool findPath(MobE& m, const Body& b, dv3 goal, int maxNodes, bool swimOk) {
    constexpr int N = 64, H = N / 2;
    struct Node { float g; int y; int16_t parent; uint8_t state; };  // state 0 new, 1 open, 2 closed
    static Node nodes[N * N];
    static uint32_t stamp[N * N], curStamp = 0;
    curStamp++;
    int sx = (int)std::floor(m.p.x), sz = (int)std::floor(m.p.z), sy = (int)std::floor(m.p.y + 0.01);
    int gx = (int)std::floor(goal.x), gz = (int)std::floor(goal.z);
    int h = std::max(1, std::min(3, (int)std::ceil(b.hgt - 0.05f)));
    auto idx = [&](int x, int z) { return (z - sz + H) * N + (x - sx + H); };
    auto inWin = [&](int x, int z) { return std::abs(x - sx) < H - 1 && std::abs(z - sz) < H - 1; };
    auto heur = [&](int x, int z) { float dx = (float)std::abs(x - gx), dz = (float)std::abs(z - gz); return std::max(dx, dz) + 0.41f * std::min(dx, dz); };
    struct QE { float f; int i; bool operator<(const QE& o) const { return f > o.f; } };
    static std::vector<QE> heap;
    heap.clear();
    int s = idx(sx, sz);
    stamp[s] = curStamp; nodes[s] = {0, sy, -1, 1};
    heap.push_back({heur(sx, sz), s});
    int best = s, expanded = 0;
    float bestH = heur(sx, sz);
    static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DZ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    while (!heap.empty() && expanded < maxNodes) {
        std::pop_heap(heap.begin(), heap.end());
        QE q = heap.back(); heap.pop_back();
        Node& c = nodes[q.i];
        if (c.state == 2) continue;
        c.state = 2;
        expanded++;
        int cx = q.i % N - H + sx, cz = q.i / N - H + sz;
        float hh = heur(cx, cz);
        if (hh < bestH) { bestH = hh; best = q.i; }
        if (hh < 1.2f) { best = q.i; break; }
        bool open[4] = {false, false, false, false};
        int oy[4] = {0, 0, 0, 0};
        for (int d = 0; d < 8; d++) {
            int nx = cx + DX[d], nz = cz + DZ[d];
            if (!inWin(nx, nz) || !loadedAt(nx, nz)) continue;
            if (d >= 4) {  // diagonals only past two open sides at the same height (no corner cutting)
                int a = DX[d] > 0 ? 0 : 1, bb = DZ[d] > 0 ? 2 : 3;
                if (!open[a] || !open[bb] || oy[a] != c.y || oy[bb] != c.y) continue;
            }
            // the height it stands at in that column: a step up (with headroom here), level, or down to three
            int ny = INT32_MIN;
            bool wet = false;
            static const int DY[5] = {0, 1, -1, -2, -3};
            for (int k = 0; k < 5; k++) {
                int y = c.y + DY[k];
                if (DY[k] == 1 && solidBlock(W.get(cx, c.y + h, cz))) continue;
                if (standAt(nx, y, nz, h, wet)) { ny = y; break; }
            }
            if (ny == INT32_MIN) continue;
            if (d < 4) { open[d] = true; oy[d] = ny; }
            if (wet && !swimOk) continue;
            int ni = idx(nx, nz);
            float cost = (d >= 4 ? 1.41f : 1.0f) + (ny > c.y ? 0.6f : 0) + (ny < c.y - 1 ? 0.8f : 0) + (wet ? 4.0f : 0);
            float g = c.g + cost;
            if (stamp[ni] != curStamp) { stamp[ni] = curStamp; nodes[ni] = {1e9f, ny, -1, 0}; }
            Node& n = nodes[ni];
            if (n.state == 2 || g >= n.g) continue;
            n.g = g; n.y = ny; n.parent = (int16_t)q.i; n.state = 1;
            heap.push_back({g + heur(nx, nz), ni});
            std::push_heap(heap.begin(), heap.end());
        }
    }
    if (best == s) { m.pathN = 0; return false; }
    // walk back from the best node, then keep the first MOB_PATH_N turns (straight runs on one level merge)
    static std::vector<int> rev;
    rev.clear();
    for (int i = best; i != s && i >= 0; i = nodes[i].parent) rev.push_back(i);
    m.pathN = 0; m.pathI = 0;
    int pdx = 99, pdz = 99, py = INT32_MIN;
    for (int k = (int)rev.size() - 1; k >= 0 && m.pathN < MOB_PATH_N; k--) {
        int i = rev[k], x = i % N - H + sx, z = i / N - H + sz, y = nodes[i].y;
        int prev = k + 1 < (int)rev.size() ? rev[k + 1] : s;
        int dx = x - (prev % N - H + sx), dz = z - (prev / N - H + sz);
        if (m.pathN > 0 && dx == pdx && dz == pdz && y == py) m.path[m.pathN - 1] = {x, y, z};  // (same direction: extend)
        else m.path[m.pathN++] = {x, y, z};
        pdx = dx; pdz = dz; py = y;
    }
    return m.pathN > 0;
}
// Sets a goal for a walker: the next think steers along a path to it (searched when the budget allows).
static void goTo(MobE& m, dv3 goal, float speed) {
    m.goal = goal; m.hasGoal = true; m.goalSpeed = speed;
    m.pathN = 0; m.repath = 0;
}

// ---------------- behaviour ----------------
// Does this creature go for the player? Peaceful: nothing does. Expert and Master: the neutral ones too.
static bool attacksPlayer(const Body& b, const MobE& m) {
    if (g_surv.diff == surv::PEACEFUL || m.owned) return false;
    return b.behave == BH_HOSTILE || m.angry || (b.behave == BH_NEUTRAL && surv::diffRules(g_surv.diff).neutralsAttack);
}
static void mobBites(float dmg, const Body& b, int kind) {
    if (g_spectator || PL.hp <= 0 || g_surv.diff == surv::PEACEFUL) return;
    say(TRF("A %s attacks you!", TR(b.name)), false);
    bool venom = kind >= 0 && kind < SPECIES_N && (SPECIES[kind].flags & MF_VENOM);
    bool scav = strstr(b.name, "hyena") || strstr(b.name, "vulture") || strstr(b.name, "rat") || strstr(b.name, "jackal");
    bitten(dmg, venom, b.len, scav);
    static char why[96];
    snprintf(why, sizeof why, "You were killed by a %s.", b.name);
    hurtPlayer(armored(dmg), why);  // (armour cuts it)
}
// Any hostile creature (to the player, at this difficulty) awake within r blocks: no sleeping.
bool hostileNear(float r) {
    if (g_surv.diff == surv::PEACEFUL) return false;
    for (auto& m : g_mobs) {
        if (m.dead || m.asleep) continue;
        double dx = m.p.x - PL.pos.x, dy = m.p.y - PL.pos.y, dz = m.p.z - PL.pos.z;
        if (dx * dx + dy * dy + dz * dz > r * r) continue;
        if (attacksPlayer(body(m.kind), m)) return true;
    }
    return false;
}
bool hostileNearAt(dv3 at, float r) {  // (v121: bells and tripwires)
    if (g_surv.diff == surv::PEACEFUL) return false;
    for (auto& m : g_mobs) {
        if (m.dead || m.asleep) continue;
        double dx = m.p.x - at.x, dy = m.p.y - at.y, dz = m.p.z - at.z;
        if (dx * dx + dy * dy + dz * dz > r * r) continue;
        if (attacksPlayer(body(m.kind), m)) return true;
    }
    return false;
}
static std::unordered_map<uint32_t, int> g_byId;
static MobE* mobById(uint32_t id) { if (!id) return nullptr; auto it = g_byId.find(id); return it == g_byId.end() || g_mobs[it->second].dead ? nullptr : &g_mobs[it->second]; }
static float dist2(const dv3& a, const dv3& b) { double dx = a.x - b.x, dz = a.z - b.z; return (float)(dx * dx + dz * dz); }
static float yawTo(const dv3& from, const dv3& to) { return (float)std::atan2(to.x - from.x, -(to.z - from.z)); }
// The leader of a group: its first member still alive (followers keep near it and move with it).
static std::unordered_map<uint32_t, int> g_leader;

// Can predator P take creature Q? Smaller or about its size, not its own kind, not another hunter its size, on its
// ground (land hunters on land, swimmers in water, raptors on small things in the open).
static bool canPrey(const MobE& P, const Body& pb, const KindInfo& pi, const MobE& Q) {
    if (Q.dead || Q.kind == P.kind || Q.hp <= 0) return false;
    if (P.owned || Q.owned) return false;  // (tame ones don't hunt for themselves; yours aren't hunted... by each other, at least)
    const Body& qb = body(Q.kind);
    const KindInfo& qi = kindInfo(Q.kind);
    if (qi.hunter && qb.hp >= pb.hp * 0.5f) return false;
    if (qb.hp > pb.hp * 1.3f || qb.len > pb.len * 1.6f) return false;
    if (pi.move == MV_SWIM) return qi.move == MV_SWIM || Q.inLiq;
    if (pi.move == MV_FLY) return qb.len <= std::max(0.6f, pb.len * 0.8f) && qi.move != MV_SWIM;
    if (qi.move != MV_WALK || (Q.inLiq && !pi.amphib)) return false;
    return std::fabs((float)(Q.p.y - P.p.y)) < 6;
}

// ---------------- livestock (v105) ----------------
// About twenty kinds can be owned: fed by hand they're yours, they follow food, breed, and give eggs, milk or fleece.
enum { LV_NONE, LV_GRAZER, LV_FOWL, LV_PIG, LV_SMALL, LV_DOG, LV_CAT };
static int livestockOf(int kind) {
    if (kind < 0 || kind >= SPECIES_N) return LV_NONE;
    static int cache[SPECIES_N];
    static bool init = false;
    if (!init) {
        init = true;
        static const char* G[] = {"cattle", "sheep", "mountain goat", "goat", "yak", "water buffalo", "llama", "alpaca", "camel", "reindeer", "wild horse", "horse", "donkey"};
        static const char* F[] = {"chicken", "duck", "goose", "turkey"};
        for (int k = 0; k < SPECIES_N; k++) {
            const char* n = SPECIES[k].name;
            int v = LV_NONE;
            for (const char* g : G) if (!strcmp(n, g)) v = LV_GRAZER;
            for (const char* f : F) if (!strcmp(n, f)) v = LV_FOWL;
            if (!strcmp(n, "pig") || !strcmp(n, "wild boar")) v = LV_PIG;
            if (!strcmp(n, "rabbit")) v = LV_SMALL;
            if (!strcmp(n, "wolf") || !strcmp(n, "coyote") || !strcmp(n, "dingo")) v = LV_DOG;
            if (!strcmp(n, "fox") || !strcmp(n, "arctic fox") || !strcmp(n, "lynx")) v = LV_CAT;
            cache[k] = v;
        }
    }
    return cache[kind];
}
static bool isMilker(int kind) {
    static const char* M[] = {"cattle", "mountain goat", "goat", "sheep", "yak", "water buffalo", "camel", "llama", "reindeer", "donkey"};
    if (kind < 0 || kind >= SPECIES_N) return false;
    for (const char* n : M) if (!strcmp(SPECIES[kind].name, n)) return true;
    return false;
}
static bool isFleecy(int kind) {
    if (kind < 0 || kind >= SPECIES_N) return false;
    const char* n = SPECIES[kind].name;
    return !strcmp(n, "sheep") || !strcmp(n, "mountain goat") || !strcmp(n, "goat") || !strcmp(n, "llama") || !strcmp(n, "alpaca") || !strcmp(n, "yak");
}
static const float ADULT_AGE = 2 * surv::DAY_LEN;
static bool isFruitItem(int it) { return it >= IT_APPLE && it <= IT_BANANA; }
static int contentId(const char* tree) { int id = contentResolve(CRef(tree)); return id >= 0 ? id : -1; }
// Does this kind eat what you hold: grazers grain, straw and fodder; fowl any seed; pigs nearly anything grown; rabbits greens
bool mobLikes(int kind, int item) {
    int lv = livestockOf(kind);
    if (!lv || item < 0) return false;
    int crop = cropOfSeed(item);
    static int straw = -2;
    if (straw == -2) straw = contentId("straw");
    switch (lv) {
    case LV_GRAZER: return crop == 0 || crop == 1 || crop == 7 || crop == 8 || (straw >= 0 && item == straw) || item == IT_APPLE;
    case LV_FOWL: return crop >= 0;
    case LV_PIG: return crop >= 0 || isFruitItem(item) || item == IT_NUTS;
    case LV_SMALL: return crop >= 0 || item == IT_APPLE;
    case LV_DOG: return item == IT_RAW_MEAT || item == IT_DARK_MEAT || item == IT_WHITE_MEAT;
    case LV_CAT: return item == IT_RAW_FISH || item == IT_WHITE_MEAT;
    }
    return false;
}
static bool mobBaby(const MobE& m) { return m.age < ADULT_AGE; }
static const char* babyWord(int kind) {
    const char* n = kind >= 0 && kind < SPECIES_N ? SPECIES[kind].name : "";
    if (!strcmp(n, "sheep")) return TRN("lamb");
    if (!strcmp(n, "cattle") || !strcmp(n, "yak") || !strcmp(n, "water buffalo") || !strcmp(n, "camel") || !strcmp(n, "reindeer")) return TRN("calf");
    if (!strcmp(n, "mountain goat") || !strcmp(n, "goat")) return TRN("kid");
    if (!strcmp(n, "wild horse") || !strcmp(n, "horse") || !strcmp(n, "donkey")) return TRN("foal");
    if (!strcmp(n, "pig") || !strcmp(n, "wild boar")) return TRN("piglet");
    if (!strcmp(n, "rabbit") || !strcmp(n, "fox") || !strcmp(n, "arctic fox") || !strcmp(n, "lynx")) return TRN("kit");
    if (!strcmp(n, "wolf") || !strcmp(n, "coyote") || !strcmp(n, "dingo")) return TRN("pup");
    if (!strcmp(n, "duck")) return TRN("duckling");
    if (!strcmp(n, "goose")) return TRN("gosling");
    if (!strcmp(n, "chicken") || !strcmp(n, "turkey")) return TRN("chick");
    return TRN("young one");
}

static void think(MobE& m, const Body& b, const KindInfo& I, float distP, v3 toP) {
    m.think = 0.8f + frand() * 1.6f;
    const bool awake = activeNow(I) || m.alarm > 0 || m.angry || m.hurt > 0;
    m.asleep = !awake && m.rest <= 0;
    // 1. the player: hostile kinds hunt them (awake), the wary run, the provoked fight
    bool canSee = !g_spectator && PL.hp > 0 && std::fabs(toP.y) < 12;
    bool playerInReach = I.move == MV_SWIM ? PL.inWater : !PL.inWater || I.amphib || I.move == MV_FLY;
    bool hunting = canSee && playerInReach && g_surv.diff != surv::PEACEFUL && (((attacksPlayer(b, m) && awake) && distP < 16) || (m.angry && distP < 28));
    if (m.angry && distP >= 28) m.angry = false;
    if (hunting) {
        m.prey = 0;
        m.wantSpeed = b.speed * 1.15f;
        m.think = 0.3f;
        if (I.move == MV_WALK && distP > 2.5f) {
            if (!m.hasGoal || dist2(m.goal, PL.pos) > 4 || m.pathN == 0) goTo(m, PL.pos, m.wantSpeed);
        } else { m.hasGoal = false; m.wantYaw = std::atan2(toP.x, -toP.z); }
        return;
    }
    // 1b. handled: on a lead it follows you, tied it stays by its post, under the crook it goes with you
    if (m.led || m.tied || m.herdT > 0) {
        m.asleep = false; m.alarm = 0; m.fleeFrom = 0; m.prey = 0;
        m.think = 0.4f;
        dv3 at = m.tied && !m.led ? m.tie : PL.pos;
        float keep = m.led ? 2.5f : m.tied ? 2.0f : 5.0f + (m.id % 5);
        float d = std::sqrt(dist2(at, m.p));
        if (d > keep) {
            float sp = b.speed * (d > 8 ? 1.2f : 0.7f);
            if (!m.hasGoal || dist2(m.goal, at) > 4 || m.pathN == 0) goTo(m, at, sp);
            m.wantSpeed = sp;
        } else { m.hasGoal = false; m.wantSpeed = 0; m.think = 1.0f + frand(); }
        return;
    }
    // 1b2. a tame dog or fox: at your heel (or staying put); dogs go for anything hostile near you and growl first
    if (m.owned && (livestockOf(m.kind) == LV_DOG || livestockOf(m.kind) == LV_CAT)) {
        m.asleep = false; m.alarm = 0; m.fleeFrom = 0;
        m.think = 0.35f;
        if (livestockOf(m.kind) == LV_DOG) {
            MobE* foe = mobById(m.prey);
            if (foe && (foe->dead || dist2(foe->p, PL.pos) > 20 * 20)) { foe = nullptr; m.prey = 0; }
            if (!foe) {
                double best = 14 * 14;
                for (auto& q : g_mobs) {
                    if (q.dead || q.owned || &q == &m) continue;
                    if (!attacksPlayer(body(q.kind), q)) continue;
                    double d = dist2(q.p, PL.pos);
                    if (d < best) { best = d; foe = &q; }
                }
                if (foe) {
                    m.prey = foe->id;
                    static float lastGrowl = -100;
                    if (g_time - lastGrowl > 30) { lastGrowl = (float)g_time; say(TRF("Your %s growls: a %s is near!", TR(b.name), TR(body(foe->kind).name)), false); }
                }
            }
            if (foe) {
                float sp = b.speed * 1.2f;
                if (!m.hasGoal || dist2(m.goal, foe->p) > 4 || m.pathN == 0) goTo(m, foe->p, sp);
                m.wantSpeed = sp;
                m.angry = false;
                return;
            }
        }
        m.prey = 0;
        if (m.tied) return;  // (told to stay)
        float d = distP;
        if (d > 3.5f) {
            float sp = b.speed * (d > 10 ? 1.2f : 0.7f);
            if (!m.hasGoal || dist2(m.goal, PL.pos) > 4 || m.pathN == 0) goTo(m, PL.pos, sp);
            m.wantSpeed = sp;
        } else { m.hasGoal = false; m.wantSpeed = 0; m.think = 1.0f + frand(); }
        return;
    }
    // 1c. livestock: they come to food in your hand (from 12 blocks), and yours don't run from you
    if (livestockOf(m.kind) && canSee && distP < 12 && mobLikes(m.kind, heldItem())) {
        m.asleep = false; m.alarm = 0; m.fleeFrom = 0;
        m.think = 0.4f;
        if (distP > 2.2f) {
            float sp = b.speed * 0.6f;
            if (!m.hasGoal || dist2(m.goal, PL.pos) > 4 || m.pathN == 0) goTo(m, PL.pos, sp);
            m.wantSpeed = sp;
        } else { m.hasGoal = false; m.wantSpeed = 0; m.wantYaw = std::atan2(toP.x, -toP.z); }
        return;
    }
    // 1d. settled at a habitat: it keeps within 8 blocks of home (unless it's running from something)
    if (m.homed && !m.owned && dist2(m.p, m.home) > 9 * 9 && m.alarm <= 0) {
        float sp = b.speed * 0.6f;
        if (!m.hasGoal || dist2(m.goal, m.home) > 4 || m.pathN == 0) goTo(m, m.home, sp);
        m.wantSpeed = sp;
        return;
    }
    // 2. running: from the player (the skittish, or anything hurt), or from a predator that is after it
    MobE* threat = mobById(m.fleeFrom);
    if (threat && (threat->prey != m.id && dist2(threat->p, m.p) > 18 * 18)) { threat = nullptr; m.fleeFrom = 0; }
    bool fromPlayer = canSee && !(m.owned && m.hurt <= 0) && (b.behave == BH_SKITTISH || (b.behave != BH_HOSTILE && m.hurt > 0)) && distP < (m.asleep ? 5.0f : 8 + 6 * m.alarm);
    if (fromPlayer || threat) {
        dv3 from = threat ? threat->p : PL.pos;
        float away = yawTo(from, m.p) + (frand() - 0.5f) * 0.8f;
        m.wantSpeed = b.speed * 1.3f;
        m.alarm = 1; m.asleep = false; m.rest = 0;
        m.think = 0.6f;
        if (I.move == MV_WALK) goTo(m, m.p + dv3{std::sin(away) * 14, 0, -std::cos(away) * 14}, m.wantSpeed);
        else { m.hasGoal = false; m.wantYaw = away; }
        // the herd hears it: the group nearby runs too
        if (m.group) for (auto& o : g_mobs) if (o.group == m.group && o.id != m.id && !o.dead && dist2(o.p, m.p) < 20 * 20 && o.alarm < 0.5f) { o.alarm = 1; o.think = 0; if (threat) o.fleeFrom = threat->id; }
        return;
    }
    m.alarm = std::max(0.0f, m.alarm - 0.35f);
    // 3. resting: eating a kill, after a chase, or out of its hours (asleep: still, birds down, bats on the roof)
    if (m.rest > 0 || m.asleep) { m.wantSpeed = 0; m.hasGoal = false; m.prey = 0; m.think = 1.5f + frand() * 2; return; }
    // 4. predators: a hungry one picks a prey animal nearby and chases it down
    if (I.hunter && m.hunger > 0.6f) {
        MobE* q = mobById(m.prey);
        if (q && (!canPrey(m, b, I, *q) || dist2(q->p, m.p) > 36 * 36 || m.chase > 25)) { m.prey = 0; q = nullptr; m.rest = 8; m.chase = 0; m.wantSpeed = 0; return; }
        if (!q) {
            float bd = 22 * 22;
            for (auto& o : g_mobs) {
                if (!canPrey(m, b, I, o)) continue;
                float d = dist2(o.p, m.p);
                if (d < bd) { bd = d; q = &o; }
            }
            if (q) { m.prey = q->id; m.chase = 0; }
        }
        if (q) {
            m.wantSpeed = b.speed * (m.chase < 1.5f ? 0.6f : 1.25f);  // (a stalk, then the rush)
            m.think = 0.3f;
            if (dist2(q->p, m.p) < 36 * 36) { q->fleeFrom = m.id; if (q->think > 0.3f) q->think = 0.05f; }
            if (I.move == MV_WALK && dist2(q->p, m.p) > 6) { if (!m.hasGoal || dist2(m.goal, q->p) > 4 || m.pathN == 0) goTo(m, q->p, m.wantSpeed); }
            else { m.hasGoal = false; m.wantYaw = yawTo(m.p, q->p); }
            return;
        }
    }
    // 5. with the group: followers keep near the leader and go where it goes (flocks, schools, herds)
    auto L = g_leader.find(m.group);
    if (m.group && L != g_leader.end() && g_mobs[L->second].id != m.id) {
        const MobE& ld = g_mobs[L->second];
        uint32_t hsh = m.id * 2654435761u;
        float spread = I.flock ? 1.2f + std::min(4.0f, b.len * 1.5f) : 4 + b.len * 2;
        float oa = (hsh & 1023) / 1023.0f * 6.2831853f, orr = spread * (0.5f + ((hsh >> 10) & 255) / 255.0f);
        dv3 spot = ld.p + dv3{std::cos(oa) * orr, 0, std::sin(oa) * orr};
        float d = std::sqrt(dist2(spot, m.p));
        if (I.move == MV_FLY) m.alt = ld.alt + (((hsh >> 18) & 7) - 3.5f) * 0.4f;
        if (I.move == MV_SWIM) m.depth = ld.depth;
        if (d > 2.5f) {
            float sp = std::min(b.speed * 1.1f, std::max(ld.wantSpeed, b.speed * 0.45f) * (d > 8 ? 1.4f : 1.0f));
            m.think = 0.5f;
            if (I.move == MV_WALK && d > 6) { if (!m.hasGoal || dist2(m.goal, spot) > 9 || m.pathN == 0) goTo(m, spot, sp); }
            else { m.hasGoal = false; m.wantYaw = yawTo(m.p, spot); m.wantSpeed = sp; }
            return;
        }
        if (I.flock) { m.hasGoal = false; m.wantYaw = ld.yaw + (frand() - 0.5f) * 0.4f; m.wantSpeed = ld.wantSpeed; m.think = 0.4f; return; }
    }
    // 6. wander: graze or rest a while, or set off somewhere (a herd's leader now and then to a new pasture)
    if (I.move != MV_FLY && frand() < 0.4f) { m.wantSpeed = 0; m.hasGoal = false; return; }
    float a = m.yaw + (frand() - 0.5f) * 3.0f;
    bool longWalk = I.flock && m.group && frand() < 0.2f;
    float r = longWalk ? 20 + frand() * 25 : 4 + frand() * 10;
    float sp = b.speed * (longWalk ? 0.45f : 0.25f + 0.25f * frand());
    if (I.move == MV_WALK) goTo(m, m.p + dv3{std::sin(a) * r, 0, -std::cos(a) * r}, sp);
    else { m.hasGoal = false; m.wantYaw = a; m.wantSpeed = sp; }
    m.think = longWalk ? 6 + frand() * 6 : m.think;
}

// The open water around a swimmer, or the floor and roof around a flyer: scanned up and down from it.
static void scanColumn(MobE& m, const KindInfo& I) {
    int x = (int)std::floor(m.p.x), z = (int)std::floor(m.p.z), y = (int)std::floor(m.p.y);
    if (I.move == MV_SWIM) {  // the water's bottom and surface
        int lo = y, hi = y;
        while (lo > y - 40 && waterish(W.get(x, lo - 1, z))) lo--;
        while (hi < y + 40 && waterish(W.get(x, hi + 1, z))) hi++;
        m.floorY = (float)lo; m.ceilY = (float)hi + 1;
        return;
    }
    int lo = y;
    while (lo > y - 48 && !W.solid(x, lo - 1, z) && !waterish(W.get(x, lo - 1, z))) lo--;
    int hi = y + 1;
    while (hi < y + 32 && !W.solid(x, hi, z)) hi++;
    m.floorY = (float)lo;
    m.ceilY = hi < y + 32 ? (float)hi : 1e9f;  // (no roof within 32: the open sky)
}
// The nearest dry bank for a land animal in the water: a column within 12 blocks with a solid top at or a block
// above the water's surface and room over it.
static bool findShore(const MobE& m, dv3& out) {
    int x0 = (int)std::floor(m.p.x), z0 = (int)std::floor(m.p.z), y0 = (int)std::floor(m.p.y);
    int surf = y0;
    while (surf < y0 + 6 && waterish(W.get(x0, surf + 1, z0))) surf++;
    for (int r = 2; r <= 12; r += 2)
        for (int k = 0; k < 16; k++) {
            float a = k / 16.0f * 6.2831853f + r;
            int x = x0 + (int)std::lround(std::cos(a) * r), z = z0 + (int)std::lround(std::sin(a) * r);
            if (!loadedAt(x, z)) continue;
            for (int y = surf + 2; y >= surf - 1; y--) {
                if (W.solid(x, y, z) && !W.solid(x, y + 1, z) && !W.solid(x, y + 2, z) && !waterish(W.get(x, y + 1, z))) { out = {x + 0.5, (double)y + 1, z + 0.5}; return true; }
            }
        }
    return false;
}

static void moveMob(MobE& m, const Body& b, const KindInfo& I, float dt) {
    // steering along the path: the next waypoint's centre, a hop when it is a block up
    bool wantHop = false;
    if (I.move == MV_WALK && m.hasGoal) {
        if (m.pathN == 0 && m.repath <= 0 && g_pathBudget > 0) {
            g_pathBudget--;
            bool distant = dist2(m.p, PL.pos) > 64 * 64;
            findPath(m, b, m.goal, distant ? 120 : 420, I.amphib || m.inLiq);
            m.repath = m.pathN ? 1.5f + frand() : 0.6f;
        }
        if (m.pathN > 0 && m.pathI < m.pathN) {
            const WP& w = m.path[m.pathI];
            double dx = w.x + 0.5 - m.p.x, dz = w.z + 0.5 - m.p.z;
            if (dx * dx + dz * dz < 0.45 * 0.45 + b.len * 0.05) { m.pathI++; }
            else {
                m.wantYaw = (float)std::atan2(dx, -dz);
                if (w.y > (int)std::floor(m.p.y + 0.05) && dx * dx + dz * dz < 2.5) wantHop = true;
            }
            m.wantSpeed = m.goalSpeed;
            if (m.pathI >= m.pathN) { m.pathN = 0; if (dist2(m.p, m.goal) < 4) { m.hasGoal = false; m.wantSpeed = 0; } else m.repath = 0; }
        } else if (m.pathN == 0) {  // no path yet: head straight for it
            m.wantYaw = yawTo(m.p, m.goal);
            m.wantSpeed = m.goalSpeed;
            if (dist2(m.p, m.goal) < 2) { m.hasGoal = false; m.wantSpeed = 0; }
        }
    }
    float dy = std::remainder(m.wantYaw - m.yaw, 6.2831853f);
    float turn = I.move == MV_FLY ? 2.5f : 5.0f;
    m.yaw += std::max(-dt * turn, std::min(dt * turn, dy));
    v3 fwd{std::sin(m.yaw), 0, -std::cos(m.yaw)};
    m.inLiq = waterish(W.get((int)std::floor(m.p.x), (int)std::floor(m.p.y + std::min(0.4f, b.hgt * 0.5f)), (int)std::floor(m.p.z)));
    m.scanT -= dt;
    if (I.move == MV_FLY) {
        // flying: a height over the floor below it, kept under any roof (caves, overhangs, the canopy of a hollow)
        if (m.scanT <= 0) { scanColumn(m, I); m.scanT = 0.4f + frand() * 0.3f; }
        bool roofed = m.ceilY < 1e8f;
        float lo = m.floorY + 0.6f, hi = roofed ? m.ceilY - std::max(0.4f, b.hgt) - 0.3f : m.floorY + 60;
        float target;
        float sp = std::max(m.wantSpeed, b.speed * 0.6f);
        if (m.asleep || m.rest > 0) {
            // asleep: bats hang from the roof, birds and insects settle on the ground
            target = I.bat && roofed ? hi + 0.2f : m.floorY;
            sp = 0;
        } else {
            target = m.floorY + m.alt + std::sin(m.t * 1.3f) * 0.6f;
            if (MobE* q = mobById(m.prey)) target = (float)q->p.y + 0.3f;  // (a raptor's stoop)
            if (roofed) target = std::min(target, (lo + hi) * 0.5f + (m.alt - 5) * 0.2f);
        }
        if (hi < lo) target = (lo + hi) * 0.5f;
        else target = std::max(lo, std::min(hi + (m.asleep ? 0.3f : 0.0f), target));
        m.flyY = target;
        // a wall ahead: climb over it in the open, turn in a cave
        if (sp > 0) {
            dv3 ahead = m.p + dv3{fwd.x * 2.0, 0.3, fwd.z * 2.0};
            if (W.solid((int)std::floor(ahead.x), (int)std::floor(ahead.y), (int)std::floor(ahead.z))) {
                if (!roofed) m.alt += 3 * dt * 4;
                else m.wantYaw = m.yaw + (frand() < 0.5f ? 1.6f : -1.6f);
            }
        }
        if (!roofed) m.alt = std::max(2.0f, std::min(30.0f, m.alt + (frand() - 0.5f) * dt * 1.5f));
        m.v.x = fwd.x * sp; m.v.z = fwd.z * sp;
        m.v.y = std::max(-6.0f, std::min(6.0f, (m.flyY - (float)m.p.y) * 2.0f));
    } else if (I.move == MV_SWIM) {  // swim: in the water between its bottom and surface, turning at its edges
        if (m.scanT <= 0) { scanColumn(m, I); m.scanT = 0.5f + frand() * 0.3f; }
        m.v.x += (fwd.x * m.wantSpeed - m.v.x) * std::min(1.0f, dt * 2);
        m.v.z += (fwd.z * m.wantSpeed - m.v.z) * std::min(1.0f, dt * 2);
        dv3 ahead = m.p + dv3{fwd.x * (0.6 + b.len * 0.6), 0, fwd.z * (0.6 + b.len * 0.6)};
        if (!liquidAt(ahead) && !waterish(W.get((int)std::floor(ahead.x), (int)std::floor(ahead.y), (int)std::floor(ahead.z)))) { m.wantYaw = m.yaw + 2.5f + frand(); m.v.x *= 0.3f; m.v.z *= 0.3f; m.hasGoal = false; }
        if (!m.inLiq) m.v.y -= 20 * dt;  // (stranded: it flops)
        else {
            float top = m.ceilY - std::max(0.3f, b.hgt) - 0.1f, bot = m.floorY + 0.2f;
            float want = top < bot ? (top + bot) * 0.5f : bot + (top - bot) * m.depth;
            if (MobE* q = mobById(m.prey)) want = (float)q->p.y;
            else if (!g_spectator && m.angry && PL.inWater) want = (float)PL.pos.y;
            m.v.y += ((want - (float)m.p.y) * 1.2f - m.v.y) * std::min(1.0f, dt * 2);
        }
    } else {  // walk: gravity, a hop up a block, and in water a swim at the surface (head above it)
        float sp = m.wantSpeed;
        if (m.inLiq) {
            int x = (int)std::floor(m.p.x), z = (int)std::floor(m.p.z), y = (int)std::floor(m.p.y);
            int surf = y;
            while (surf < y + 8 && waterish(W.get(x, surf, z))) surf++;  // (the first block above the water)
            // floating height: waterfowl ride high, swimmers (otters, crocodiles) low, the rest with the head out
            float sink = I.fowl ? 0.25f : I.amphib ? 0.75f : 0.6f;
            float want = (float)surf - b.hgt * sink;
            if (I.amphib && (m.angry || m.alarm > 0.5f)) want -= 0.8f;  // (a croc or otter goes under)
            m.v.y += ((want - (float)m.p.y) * 3.0f - m.v.y) * std::min(1.0f, dt * 4);
            sp *= I.amphib ? 0.85f : I.fowl ? 0.5f : 0.45f;
            if (!I.amphib && !I.fowl && m.prey == 0 && !m.angry) {  // land animals make for the bank
                if ((!m.hasGoal || m.repath < -3) && m.scanT <= 0) {
                    dv3 shore;
                    if (findShore(m, shore)) goTo(m, shore, std::max(b.speed * 0.5f, m.wantSpeed));
                    m.scanT = 2.0f;
                }
            }
            // breath: under for long (a roof over the water), it drowns
            if (waterish(W.get(x, (int)std::floor(m.p.y + b.hgt + 0.05), z)) && !I.amphib) {
                m.air -= dt;
                if (m.air < 0) m.hp -= 3 * dt;
            } else m.air = std::min(12.0f, m.air + dt * 3);
        } else {
            m.v.y -= 24 * dt;
            m.air = std::min(12.0f, m.air + dt * 3);
        }
        m.v.x = fwd.x * sp; m.v.z = fwd.z * sp;
        if (wantHop && (m.onGround || m.inLiq)) m.v.y = std::max(m.v.y, 7.5f);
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
    if (blocked && I.move == MV_WALK) {
        if ((m.onGround || m.inLiq) && !mobBoxHits(m, p + dv3{0, 1.05, 0})) m.v.y = m.inLiq ? 6.5f : 7.5f;  // hop up a block (out of the water onto a bank)
        else if (m.onGround && m.pathN == 0) m.wantYaw = m.yaw + 1.5f + frand();  // a wall and no path: turn away
    }
    // don't walk off cliffs or into deep water when calm (a path already chose its steps)
    if (I.move == MV_WALK && !I.amphib && !I.fowl && m.onGround && m.alarm < 0.5f && !m.angry && m.prey == 0 && m.wantSpeed > 0 && m.pathN == 0) {
        int fx = (int)std::floor(p.x + fwd.x), fz = (int)std::floor(p.z + fwd.z), fy = (int)std::floor(p.y);
        bool drop = !W.solid(fx, fy - 1, fz) && !W.solid(fx, fy - 2, fz) && !W.solid(fx, fy - 3, fz);
        bool wet = isLiquid(W.get(fx, fy - 1, fz)) || isLiquid(W.get(fx, fy, fz));
        if (drop || wet) { m.wantYaw = m.yaw + 3.1416f; m.wantSpeed *= 0.5f; m.hasGoal = false; }
    }
    float moved = (float)std::hypot(p.x - m.p.x, p.z - m.p.z);
    m.anim += moved * 2.2f + (m.inLiq && I.move == MV_WALK ? dt * 3 : 0);  // (legs paddle in water)
    m.p = p;
    // stuck: trying to move but going nowhere for a while; drop the path and look again
    if (m.wantSpeed > 0.3f && moved < m.wantSpeed * dt * 0.15f) m.stuck += dt; else m.stuck = std::max(0.0f, m.stuck - dt);
    if (m.stuck > 1.2f) { m.stuck = 0; m.pathN = 0; m.repath = 0.3f; m.wantYaw = m.yaw + 2 + frand() * 2; if (!m.hasGoal) m.think = 0; }
}

// a predator's bite on its prey; the kill feeds it (and leaves bones and scraps where it happened)
static void bitePrey(MobE& m, const Body& b, MobE& q) {
    const Body& qb = body(q.kind);
    q.hp -= std::max(4.0f, b.dmg);
    q.hurt = 0.4f;
    q.alarm = 1;
    v3 d{(float)(q.p.x - m.p.x), 0, (float)(q.p.z - m.p.z)};
    float l = std::max(0.01f, std::sqrt(d.x * d.x + d.z * d.z));
    q.v.x += d.x / l * 3; q.v.z += d.z / l * 3;
    m.atkCd = 1.0f;
    if (q.hp <= 0) {
        q.dead = true;
        mobSound(q, SND_MOB_DIE, 0.8f, 1.6f - std::min(0.8f, qb.len * 0.3f));
        if (dist2(q.p, PL.pos) < 64 * 64 && qb.len >= 0.5f && kindInfo(q.kind).move != MV_SWIM) {
            g_drops.push_back({q.p + dv3{0, 0.3, 0}, IT_BONE, 1, 0});
            if (qb.len >= 1.0f) g_drops.push_back({q.p + dv3{0.3, 0.3, 0}, IT_RAW_MEAT, 1, 0});
        }
        m.hunger = 0; m.prey = 0; m.chase = 0;
        m.rest = 12 + frand() * 12;  // eating
        m.wantSpeed = 0; m.hasGoal = false;
    }
}

// Every two seconds: hens lay, and two fed adults of a kind near each other have young (not when crowded).
static void livestockTick(float dt) {
    static float t = 0;
    t += dt;
    if (t < 2) return;
    t = 0;
    static int egg = -2;
    if (egg == -2) egg = contentId("eggs");
    size_t n0 = g_mobs.size();
    for (size_t i = 0; i < n0; i++) {
        MobE& a = g_mobs[i];
        if (a.dead || !a.owned || mobBaby(a) || a.fed <= 0) continue;
        if (!loadedAt((int)std::floor(a.p.x), (int)std::floor(a.p.z))) continue;
        int lv = livestockOf(a.kind);
        if (lv == LV_FOWL && a.prodT <= 0 && egg >= 0) {
            a.prodT = surv::DAY_LEN * (0.8f + 0.4f * frand());
            g_drops.push_back({a.p + dv3{0, 0.2, 0}, egg, 1, 0});
        }
        if (a.breedT > 0) continue;
        int crowd = 0, mate = -1;
        for (size_t j = 0; j < n0; j++) {
            if (j == i) continue;
            const MobE& b = g_mobs[j];
            if (b.dead || b.kind != a.kind) continue;
            double d = dist2(a.p, b.p);
            if (d < 10 * 10) crowd++;
            if (mate < 0 && d < 5 * 5 && b.owned && !mobBaby(b) && b.fed > 0 && b.breedT <= 0) mate = (int)j;
        }
        if (mate < 0) continue;
        MobE& b = g_mobs[mate];
        if (crowd >= 10) {  // too many in one place: no young, and they say so now and then
            a.breedT = b.breedT = surv::DAY_LEN * 0.25f;
            if (dist2(a.p, PL.pos) < 24 * 24) say(TRF("Your %s are too crowded to breed. Give them more room.", TR(body(a.kind).name)), false);
            continue;
        }
        MobE c = a;
        c.id = g_nextId++;
        c.age = 0;
        c.fed = 0; c.breedT = 0; c.prodT = 0; c.woolT = 0;
        c.led = c.tied = false; c.herdT = 0; c.angry = false;
        c.hp = body(a.kind).hp * 0.5f;
        c.p = a.p + dv3{(frand() - 0.5) * 0.8, 0.1, (frand() - 0.5) * 0.8};
        c.lastP = c.p; c.hasGoal = false; c.pathN = 0;
        a.breedT = b.breedT = surv::DAY_LEN;
        a.fed *= 0.5f; b.fed *= 0.5f;
        if (dist2(a.p, PL.pos) < 32 * 32) say(TRF("A %s is born to your %s!", TR(babyWord(a.kind)), TR(body(a.kind).name)));
        g_mobs.push_back(c);
        return;  // (one a tick; the vector may have moved)
    }
}

void updateMobs(float dt) {
    if (g_smoke && !g_mobsInShots) return;
    // spawn a little at a time around the player
    g_spawnT -= dt;
    if (g_spawnT <= 0) { g_spawnT = 0.35f; for (int i = 0; i < 3; i++) trySpawn(); }
    g_pathBudget = 3;
    g_byId.clear();
    g_leader.clear();
    for (size_t i = 0; i < g_mobs.size(); i++) {
        g_byId[g_mobs[i].id] = (int)i;
        auto it = g_leader.find(g_mobs[i].group);
        if (it == g_leader.end() || g_mobs[it->second].id > g_mobs[i].id) g_leader[g_mobs[i].group] = (int)i;
    }
    for (size_t i = 0; i < g_mobs.size(); i++) {
        MobE& m = g_mobs[i];
        if (m.dead) continue;
        const Body& b = body(m.kind);
        const KindInfo& I = kindInfo(m.kind);
        v3 toP{(float)(PL.pos.x - m.p.x), (float)(PL.pos.y - m.p.y), (float)(PL.pos.z - m.p.z)};
        float distP = std::sqrt(toP.x * toP.x + toP.z * toP.z);
        // despawn far away (and anything that fell out of the world); wait (frozen) where the world isn't loaded yet
        if ((distP > 110 && !m.tied && !m.led && !m.owned && !m.homed) || m.p.y < YMIN) { m.dead = true; continue; }
        if (m.herdT > 0) m.herdT -= dt;
        if (m.led && distP > 20) { m.led = false; say(TRF("The lead slips off the %s.", TR(body(m.kind).name)), false); giveOrDrop(IT_LEAD, 1, PL.pos); }
        if (!loadedAt((int)std::floor(m.p.x), (int)std::floor(m.p.z))) continue;
        m.t += dt;
        if (m.age < ADULT_AGE) m.age += dt;
        if (m.owned) {
            m.fed = std::max(0.0f, m.fed - dt);
            m.breedT = std::max(0.0f, m.breedT - dt);
            m.prodT = std::max(0.0f, m.prodT - dt);
            m.woolT = std::max(0.0f, m.woolT - dt);
        }
        if (g_rideId && m.id == g_rideId) {  // ridden: it goes where you go
            double mv = std::sqrt((PL.pos.x - m.p.x) * (PL.pos.x - m.p.x) + (PL.pos.z - m.p.z) * (PL.pos.z - m.p.z));
            m.anim += (float)mv * 2.2f / std::max(0.6f, b.len * 0.5f);
            m.p = PL.pos; m.lastP = m.p;
            m.yaw = m.wantYaw = PL.yaw;
            m.wantSpeed = (float)(mv / std::max(dt, 1e-3f));
            m.onGround = PL.onGround; m.alarm = 0; m.asleep = false; m.hasGoal = false; m.herdT = 0;
            m.hurt = std::max(0.0f, m.hurt - dt);
            continue;
        }
        m.hurt = std::max(0.0f, m.hurt - dt);
        m.atkCd = std::max(0.0f, m.atkCd - dt);
        m.rest = std::max(0.0f, m.rest - dt);
        m.repath -= dt;
        if (I.hunter) m.hunger = std::min(1.0f, m.hunger + dt / (100 + 60 * (m.id % 7) / 6.0f));
        if (m.prey) m.chase += dt;
        m.think -= dt;
        if (m.think <= 0) think(m, b, I, distP, toP);
        moveMob(m, b, I, dt);
        if (m.hp <= 0) { m.dead = true; continue; }  // (drowned)
        // biting: hunters close enough hit the player, or their prey
        if (b.dmg > 0 && m.atkCd <= 0) {
            float reach = 0.9f + b.len * 0.5f;
            if (attacksPlayer(b, m) && !m.asleep && distP < reach && std::fabs(toP.y) < 1.8f + b.hgt) { mobBites(b.dmg, b, m.kind); m.atkCd = 1.2f; mobSound(m, I.call, 0.9f, I.callPitch * 1.1f); }
            else if (MobE* q = mobById(m.prey)) {
                double dx = q->p.x - m.p.x, dz = q->p.z - m.p.z;
                if (dx * dx + dz * dz < (reach + 0.3) * (reach + 0.3) && std::fabs(q->p.y - m.p.y) < 1.5 + b.hgt) bitePrey(m, b, *q);
            }
        }
        // stinging jellies: touching one stings, whatever its mood (box jellies worst)
        if (m.kind >= 0 && m.kind < SPECIES_N && SPECIES[m.kind].plan == MP_JELLY && (SPECIES[m.kind].flags & MF_VENOM) && m.atkCd <= 0 && !g_spectator && PL.hp > 0 && g_surv.diff != surv::PEACEFUL
            && distP < 0.7f + b.len * 0.5f && std::fabs(toP.y) < 1.5f + b.hgt) {
            float d = strstr(b.name, "box") ? 18.0f : strstr(b.name, "war") ? 10.0f : 3.0f;
            say(TRF("A %s stings you!", TR(b.name)), false);
            bitten(d, true, b.len, false);
            static char why[96];
            snprintf(why, sizeof why, "You were stung to death by a %s.", b.name);
            hurtPlayer(armored(d), why);
            m.atkCd = 2.0f;
        }
        // its voice now and then (more often when alarmed or angry; night kinds at night ...)
        m.callT -= dt * (m.alarm > 0.5f || m.angry || m.prey ? 4.0f : m.asleep ? 0.15f : 1.0f);
        if (m.callT <= 0) {
            m.callT = 10 + frand() * 35;
            if (I.call != 255 && distP < 48) mobSound(m, I.call, 1.0f, I.callPitch * (0.92f + 0.16f * frand()));
        }
    }
    livestockTick(dt);
    if (g_rideId) {
        bool alive = false;
        for (auto& m : g_mobs) if (m.id == g_rideId && !m.dead) alive = true;
        if (!alive || PL.hp <= 0 || g_spectator) g_rideId = 0;
    }
    g_mobs.erase(std::remove_if(g_mobs.begin(), g_mobs.end(), [](const MobE& m) { return m.dead; }), g_mobs.end());
}

// A kind's voice and its pitch (smaller animals higher), by its body plan and name.
static int voiceOf(const Body& b, int kind, float& pitch) {
    const Species& S = SPECIES[kind];
    auto has = [&](const char* w) { return strstr(b.name, w) != nullptr; };
    pitch = std::max(0.55f, std::min(1.8f, 1.25f - 0.28f * std::log2(std::max(0.2f, b.len))));
    if (S.plan == MP_WHALE || S.plan == MP_DOLPHIN) { pitch = S.plan == MP_DOLPHIN ? 2.2f : 0.8f; return SND_CALL_WHALE; }
    if (S.plan == MP_FISH || S.plan == MP_SHARK || S.plan == MP_RAY || S.plan == MP_EEL || S.plan == MP_OCTOPUS || S.plan == MP_JELLY || S.plan == MP_CRAB || S.plan == MP_SLUG) return 255;
    if (S.plan == MP_FROG) return has("salamander") || has("newt") || has("axolotl") ? 255 : SND_CALL_CROAK;
    if (S.plan == MP_SNAKE || S.plan == MP_LIZARD || S.plan == MP_CROC || S.plan == MP_TURTLE) return S.plan == MP_TURTLE ? 255 : SND_CALL_HISS;
    if (S.plan == MP_BUG || S.plan == MP_MOTH) {
        if (has("cricket") || has("grasshopper") || has("cicada") || has("katydid") || has("locust")) { pitch = 1.0f; return SND_CALL_CHIRP; }
        if (has("bee") || has("wasp") || has("hornet") || has("fly") || has("mosquito") || has("beetle")) { pitch = 1.0f; return SND_CALL_BUZZ; }
        return 255;
    }
    if (S.plan == MP_BAT) { pitch = 1.4f; return SND_CALL_SQUEAK; }
    if (S.plan == MP_BIRD || S.plan == MP_WADER || S.plan == MP_SOAR) {
        if (has("owl")) return SND_CALL_HOOT;
        if (has("crow") || has("raven") || has("gull") || has("magpie") || has("jay") || has("duck") || has("goose") || has("heron") || has("crane") || has("parrot") || has("macaw") || has("vulture") || has("albatross") || has("pelican") || has("penguin") || has("swan") || has("chicken") || has("turkey") || has("pheasant") || has("grouse") || has("emu") || has("ostrich") || has("cassowary")) return SND_CALL_CAW;
        return SND_CALL_BIRD;
    }
    if (has("wolf") || has("coyote") || has("dingo") || has("jackal") || has("wild dog") || has("fox")) return SND_CALL_HOWL;
    if (has("lion") || has("tiger") || has("leopard") || has("jaguar") || has("cougar") || has("puma") || has("bear") || has("lynx") || has("hyena") || has("stalker") || has("wolverine") || has("panther")) return SND_CALL_ROAR;
    if (has("sheep") || has("goat") || has("ibex") || has("llama") || has("alpaca") || has("deer") || has("antelope") || has("gazelle") || has("saiga") || has("chamois") || has("mouflon") || has("reindeer") || has("caribou") || has("impala")) return SND_CALL_BLEAT;
    if (has("boar") || has("pig") || has("hog") || has("peccary") || has("rhino") || has("tapir") || has("hippo") || has("walrus") || has("seal") || has("gorilla") || has("badger") || has("wombat")) return SND_CALL_GRUNT;
    if (b.len >= 1.5f || has("cattle") || has("bison") || has("buffalo") || has("yak") || has("elk") || has("moose") || has("camel") || has("elephant") || has("mammoth") || has("ox") || has("horse") || has("zebra") || has("donkey")) return SND_CALL_LOW;
    if (b.len < 0.9f) return SND_CALL_SQUEAK;
    if (has("monkey") || has("chimp") || has("baboon") || has("lemur") || has("orangutan")) { pitch *= 1.3f; return SND_CALL_SQUEAK; }
    return SND_CALL_GRUNT;
}

// ---------------- saving ----------------
// The creatures around the player are kept with the world: each by its kind's name (the roster may grow and
// reorder), where it is, its health, its group and mood.
void mobsSave(FILE* f) {
    uint32_t n = (uint32_t)g_mobs.size();
    fwrite(&n, 4, 1, f);
    for (auto& m : g_mobs) {
        const char* nm = body(m.kind).name;
        uint8_t l = (uint8_t)std::min<size_t>(255, strlen(nm));
        fwrite(&l, 1, 1, f); fwrite(nm, 1, l, f);
        fwrite(&m.p, sizeof m.p, 1, f);
        float fl[5] = {m.yaw, m.hp, m.hunger, m.alt, m.depth};
        fwrite(fl, sizeof fl, 1, f);
        uint32_t ids[2] = {m.id, m.group};
        fwrite(ids, sizeof ids, 1, f);
        bool lv = m.owned || m.age < ADULT_AGE || m.homed;
        uint8_t mood = (m.angry ? 1 : 0) | (m.tied ? 2 : 0) | (m.led ? 4 : 0) | (lv ? 8 : 0);
        fwrite(&mood, 1, 1, f);
        if (m.tied) fwrite(&m.tie, sizeof m.tie, 1, f);  // (v91)
        if (lv) { float L[6] = {(m.owned ? 1.0f : 0.0f) + 2.0f, m.age, m.fed, m.breedT, m.prodT, m.woolT}; fwrite(L, sizeof L, 1, f); }  // (v105)
        uint8_t ext = m.homed ? 1 : 0;  // (v107: a home)
        if (lv) { fwrite(&ext, 1, 1, f); if (m.homed) fwrite(&m.home, sizeof m.home, 1, f); }
    }
}
bool mobsLoad(FILE* f) {
    g_mobs.clear();
    g_rideId = 0;
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 4096) return false;
    std::unordered_map<std::string, int> byName;
    for (int k = 0; k < SPECIES_N; k++) byName.emplace(body(k).name, k);
    byName.emplace(GUARDIAN_BODY.name, GUARDIAN_KIND);
    for (uint32_t i = 0; i < n; i++) {
        uint8_t l = 0;
        char nm[256] = {};
        MobE m{};
        float fl[5];
        uint32_t ids[2];
        uint8_t mood;
        if (fread(&l, 1, 1, f) != 1 || fread(nm, 1, l, f) != l || fread(&m.p, sizeof m.p, 1, f) != 1 || fread(fl, sizeof fl, 1, f) != 1 || fread(ids, sizeof ids, 1, f) != 1 || fread(&mood, 1, 1, f) != 1) return false;
        auto it = byName.find(nm);
        if (it == byName.end()) continue;  // (a kind no longer in the roster)
        m.kind = it->second;
        m.yaw = m.wantYaw = fl[0]; m.hp = fl[1]; m.hunger = fl[2]; m.alt = fl[3]; m.depth = fl[4];
        m.id = ids[0]; m.group = ids[1];
        m.angry = mood & 1;
        m.tied = mood & 2; m.led = mood & 4;
        if (m.tied && fread(&m.tie, sizeof m.tie, 1, f) != 1) return false;
        if (mood & 8) {
            float L[6];
            if (fread(L, sizeof L, 1, f) != 1) return false;
            m.owned = std::fmod(L[0], 2.0f) > 0.5f; m.age = L[1]; m.fed = L[2]; m.breedT = L[3]; m.prodT = L[4]; m.woolT = L[5];
            if (L[0] > 1.5f) {  // (v107 and on: the home byte follows)
                uint8_t ext = 0;
                if (fread(&ext, 1, 1, f) != 1) return false;
                if (ext & 1) { if (fread(&m.home, sizeof m.home, 1, f) != 1) return false; m.homed = true; }
            }
        }
        m.flyY = (float)m.p.y; m.lastP = m.p;
        m.callT = 4 + frand() * 30;
        g_nextId = std::max(g_nextId, std::max(m.id, m.group) + 1);
        if (m.hp > 0) g_mobs.push_back(m);
    }
    return true;
}

// ---------------- the player hitting them ----------------
// The mob the player is looking at within reach (nearer than t), or -1.
int mobAimed(dv3 eye, v3 dir, float maxT, float* tHit) {
    int best = -1;
    float bt = maxT;
    for (size_t i = 0; i < g_mobs.size(); i++) {
        const MobE& m = g_mobs[i];
        if (g_rideId && m.id == g_rideId) continue;  // (not the one you're on)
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
// ---------------- handling animals (v91: the lead and the crook) ----------------
// Can the player handle this one: a walking animal that isn't a predator or hostile.
static bool handleable(const MobE& m) {
    const Body& b = body(m.kind);
    const KindInfo& I = kindInfo(m.kind);
    return I.move == MV_WALK && !I.hunter && b.behave != BH_HOSTILE && !m.angry;
}
int mobLeadUse(int i, bool put) {  // 1 put on, 2 taken off (give the lead back), 0 can't (or nothing to do), 3 untied from a post (still led)
    if (i < 0 || i >= (int)g_mobs.size()) return 0;
    MobE& m = g_mobs[i];
    if (m.tied) { m.tied = false; m.led = true; m.think = 0; return 3; }
    if (m.led) { m.led = false; m.think = 0; return 2; }
    if (!put || !handleable(m)) return 0;
    m.led = true; m.herdT = 0; m.think = 0;
    return 1;
}
int mobsTie(int x, int y, int z) {
    int n = 0;
    for (auto& m : g_mobs)
        if (m.led && !m.dead) { m.led = false; m.tied = true; m.tie = dv3{x + 0.5, (double)y, z + 0.5}; m.think = 0; n++; }
    return n;
}
int mobsLed() { int n = 0; for (auto& m : g_mobs) n += m.led && !m.dead; return n; }
int mobCrook(int i) {  // drive it and the rest of its group near it along with you for a while
    if (i < 0 || i >= (int)g_mobs.size() || !handleable(g_mobs[i])) return 0;
    MobE& m0 = g_mobs[i];
    int n = 0;
    for (auto& m : g_mobs)
        if (!m.dead && !m.led && !m.tied && (&m == &m0 || (m0.group && m.group == m0.group)) && dist2(m.p, m0.p) < 16 * 16 && handleable(m)) {
            m.herdT = 45; m.think = 0; n++;
        }
    return n;
}
// ---------------- livestock: the player's side ----------------
// Feed it what it likes: it's yours from then on (it stays, comes to food, and won't run from you).
int mobFeed(int i, int item) {  // 1 fed, 2 not hungry, 0 doesn't eat that (or isn't livestock)
    if (i < 0 || i >= (int)g_mobs.size()) return 0;
    MobE& m = g_mobs[i];
    int lv = livestockOf(m.kind);
    bool pet = lv == LV_DOG || lv == LV_CAT;
    if (!mobLikes(m.kind, item) || (m.angry && !pet)) return 0;
    if (m.owned && m.fed > surv::DAY_LEN * 0.75f) return 2;
    if (pet && !m.owned && frand() < 0.6f) { m.angry = false; m.alarm = 0; m.fleeFrom = 0; m.think = 2; return 3; }  // (it takes a few)
    if (pet) { m.angry = false; m.prey = 0; }
    m.owned = true;
    m.fed = surv::DAY_LEN;
    m.alarm = 0; m.fleeFrom = 0; m.think = 0;
    if (m.age < ADULT_AGE) m.age = std::min(ADULT_AGE, m.age + ADULT_AGE * 0.1f);  // (fed young grow a little faster)
    return 1;
}
// Milk into an empty pot, or fleece with the shears. 1 done, 0 not this one, -1 not ready (why in `why`).
int mobProduce(int i, int held, int& out, int& outN, std::string& why) {
    if (i < 0 || i >= (int)g_mobs.size()) return 0;
    MobE& m = g_mobs[i];
    const char* nm = body(m.kind).name;
    bool milk = held == IT_POT && isMilker(m.kind), shear = held == IT_SHEARS && isFleecy(m.kind);
    if (!milk && !shear) return 0;
    if (!m.owned) { why = std::string("The ") + nm + " won't stand for it. Feed it first."; return -1; }
    if (mobBaby(m)) { why = std::string("This ") + nm + " is too young."; return -1; }
    if (milk) {
        if (m.fed <= 0) { why = std::string("The ") + nm + " is hungry and gives no milk. Feed it."; return -1; }
        if (m.prodT > 0) { why = std::string("The ") + nm + " has no more milk yet (about " + std::to_string((int)std::ceil(m.prodT / (surv::DAY_LEN / 24.0f))) + " h)."; return -1; }
        out = contentId("milk"); outN = 1;
        if (out < 0) return 0;
        m.prodT = surv::DAY_LEN;
        return 1;
    }
    if (m.woolT > 0) { why = std::string("The ") + nm + "'s fleece hasn't grown back yet."; return -1; }
    out = contentId("fleece"); outN = 1 + (int)(frand() * 3);
    if (out < 0) { out = IT_WOOL; outN = 1 + (int)(frand() * 2); }
    m.woolT = 3 * surv::DAY_LEN;
    return 1;
}
// One line about an animal of yours: age, hunger, and what it gives next.
std::string mobStatus(int i) {
    if (i < 0 || i >= (int)g_mobs.size()) return "";
    const MobE& m = g_mobs[i];
    if (!m.owned && !livestockOf(m.kind)) return "";
    std::string who = mobBaby(m) ? TRF("%s (%s)", TR(babyWord(m.kind)), TR(body(m.kind).name)) : std::string(TR(body(m.kind).name));
    std::string s = m.owned ? TRF("Your %s: ", who.c_str()) : TRF("A wild %s: ", who.c_str());
    if (!m.owned) return s + TR("feed it to make it yours.");
    s += TR(m.fed > 0 ? "fed" : "hungry");
    float hr = surv::DAY_LEN / 24.0f;
    if (mobBaby(m)) s += TRF(", grown in about %d h", (int)std::ceil((ADULT_AGE - m.age) / hr));
    else {
        if (m.breedT > 0) s += TRF(", ready to breed in %d h", (int)std::ceil(m.breedT / hr));
        else s += TR(m.fed > 0 ? ", ready to breed (another fed one nearby)" : ", will breed when fed");
        if (isMilker(m.kind)) s += m.prodT > 0 ? TRF(", milk in %d h", (int)std::ceil(m.prodT / hr)) : std::string(TR(", milk ready (empty pot)"));
        if (isFleecy(m.kind)) s += m.woolT > 0 ? TRF(", fleece in %d h", (int)std::ceil(m.woolT / hr)) : std::string(TR(", fleece ready (shears)"));
        if (livestockOf(m.kind) == LV_FOWL) s += TR(m.fed > 0 ? ", laying" : ", not laying");
    }
    return s + ".";
}
bool mobHandled(int i) { return i >= 0 && i < (int)g_mobs.size() && (g_mobs[i].led || g_mobs[i].tied); }
// For the field guide: what a kind of livestock eats and gives (null: not livestock)
const char* livestockText(int kind) {
    switch (livestockOf(kind)) {
    case LV_GRAZER: return isFleecy(kind) ? "Livestock. Feed it grain, straw or apples to make it yours. Gives milk (an empty pot) and fleece (shears)."
                         : isMilker(kind) ? "Livestock. Feed it grain, straw or apples to make it yours. Gives milk (an empty pot)."
                                          : "Livestock. Feed it grain, straw or apples to make it yours.";
    case LV_FOWL: return "Livestock. Feed it any seed or grain to make it yours. Lays an egg a day while fed.";
    case LV_PIG: return "Livestock. Feed it seeds, roots, fruit or nuts to make it yours.";
    case LV_SMALL: return "Livestock. Feed it greens, roots or an apple to make it yours.";
    case LV_DOG: return "Can be tamed: feed it raw meat a few times. A tame one follows you, growls when danger is near and fights it. Right click it to make it stay or follow.";
    case LV_CAT: return "Can be tamed: feed it raw fish or fowl a few times. A tame one keeps birds off your crops (within 12 blocks). Right click it to make it stay or follow.";
    }
    return nullptr;
}
// A tame dog or fox: right click with an empty hand to make it stay or follow again. Returns 1 stay, 2 follow, 0 not a pet.
int mobPetToggle(int i) {
    if (i < 0 || i >= (int)g_mobs.size()) return 0;
    MobE& m = g_mobs[i];
    int lv = livestockOf(m.kind);
    if (!m.owned || (lv != LV_DOG && lv != LV_CAT)) return 0;
    if (m.tied) { m.tied = false; m.think = 0; return 2; }
    m.tied = true; m.tie = m.p; m.wantSpeed = 0; m.hasGoal = false;
    return 1;
}
bool mobsMouserNear(dv3 at, float r) {
    for (auto& m : g_mobs)
        if (m.owned && !m.dead && livestockOf(m.kind) == LV_CAT && dist2(m.p, at) < r * r) return true;
    return false;
}

// ---------------- habitats (v107): a wild one that settles at a habitat post ----------------
bool mobSettle(int kind, dv3 at, dv3 home) {
    if (kind < 0 || kind >= SPECIES_N || g_mobs.size() >= 90) return false;
    const Body& b = body(kind);
    const KindInfo& I = kindInfo(kind);
    MobE m;
    m.kind = kind;
    m.id = g_nextId++;
    m.group = m.id;
    m.p = at;
    if (I.move == MV_FLY) { m.alt = 3 + frand() * 4; m.p.y += m.alt; m.flyY = (float)m.p.y; }
    m.hp = b.hp;
    m.yaw = m.wantYaw = frand() * 6.2831853f;
    m.t = frand() * 10;
    m.hunger = frand();
    m.depth = 0.2f + 0.6f * frand();
    m.callT = 4 + frand() * 30;
    m.lastP = m.p;
    m.homed = true; m.home = home;
    g_mobs.push_back(m);
    return true;
}
int mobsHomedNear(dv3 home, float r, int kind) {
    int n = 0;
    for (auto& m : g_mobs)
        if (!m.dead && (kind < 0 || m.kind == kind) && (m.homed || m.owned) && dist2(m.p, home) < r * r) n++;
    return n;
}
bool mobSwims(int kind) { return kindInfo(kind).move == MV_SWIM; }
bool mobFlies(int kind) { return kindInfo(kind).move == MV_FLY; }

// (v112) a crystal guardian wakes at a deep ruin and keeps to it
bool mobSpawnGuardian(dv3 at, dv3 home) {
    MobE m;
    m.kind = GUARDIAN_KIND;
    m.id = g_nextId++;
    m.group = m.id;
    m.p = at;
    m.hp = GUARDIAN_BODY.hp;
    m.yaw = m.wantYaw = frand() * 6.2831853f;
    m.lastP = m.p;
    m.homed = true; m.home = home;
    m.callT = 3;
    m.angry = true;
    g_mobs.push_back(m);
    return true;
}
int mobsGuardiansNear(dv3 at, float r) {
    int n = 0;
    for (auto& m : g_mobs) if (!m.dead && m.kind == GUARDIAN_KIND && dist2(m.p, at) < r * r) n++;
    return n;
}

int mobsOwned() { int n = 0; for (auto& m : g_mobs) n += m.owned && !m.dead; return n; }

// ---------------- riding (v106): horses, donkeys, camels, reindeer, llamas and yak of your own ----------------
static float rideMulOf(int kind) {
    if (kind < 0 || kind >= SPECIES_N) return 0;
    const char* n = SPECIES[kind].name;
    if (!strcmp(n, "wild horse") || !strcmp(n, "horse")) return 2.1f;
    if (!strcmp(n, "camel")) return 1.7f;
    if (!strcmp(n, "reindeer")) return 1.8f;
    if (!strcmp(n, "donkey")) return 1.5f;
    if (!strcmp(n, "llama") || !strcmp(n, "yak") || !strcmp(n, "water buffalo") || !strcmp(n, "cattle")) return 1.3f;
    return 0;
}
static MobE* ridden() {
    if (!g_rideId) return nullptr;
    for (auto& m : g_mobs) if (m.id == g_rideId && !m.dead) return &m;
    return nullptr;
}
bool mobRideable(int i) { return i >= 0 && i < (int)g_mobs.size() && rideMulOf(g_mobs[i].kind) > 0; }
// 1 on, -1 wild (feed it first), -2 too young, 0 can't be ridden
int mobMount(int i) {
    if (!mobRideable(i)) return 0;
    MobE& m = g_mobs[i];
    if (!m.owned) return -1;
    if (mobBaby(m)) return -2;
    m.led = m.tied = false;
    g_rideId = m.id;
    return 1;
}
void mobDismount() { g_rideId = 0; }
bool mobRiding() { return ridden() != nullptr; }
float mobRideMul() { MobE* m = ridden(); return m ? rideMulOf(m->kind) : 0; }
float mobRideHeight() { MobE* m = ridden(); return m ? std::min(1.0f, body(m->kind).hgt * 0.6f) : 0; }
const char* mobRiddenName() { MobE* m = ridden(); return m ? body(m->kind).name : ""; }

const char* mobName(int i) { return i >= 0 && i < (int)g_mobs.size() ? body(g_mobs[i].kind).name : ""; }
// What a creature leaves when killed: meat, hide and bone from mammals and reptiles (more from bigger ones), meat and
// feathers from birds, fish from fish, chitin from insects, spiders and crabs.
static void mobDrops(int kind, dv3 at, bool knife) {
    if (kind == GUARDIAN_KIND) {  // crystal cores (the tech tree's), and the ruin is quiet
        int core = contentResolve(CRef("core"));
        if (core >= 0) g_drops.push_back({at + dv3{0, 0.5, 0}, core, 2 + (int)(frand() * 2), 0});
        g_drops.push_back({at + dv3{0.3, 0.5, 0}, (int)B_CRYSTAL_SHARD, 4, 0});
        ruinGuardianFell(at);
        return;
    }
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
bool mobPosAt(int i, dv3& p) { if (i < 0 || i >= (int)g_mobs.size()) return false; p = g_mobs[i].p; return true; }  // (content hooks: animals by a coop)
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
    m.alarm = 1; m.think = 0; m.rest = 0; m.asleep = false; m.prey = 0;
    const KindInfo& I = kindInfo(m.kind);
    mobSound(m, SND_HIT, 0.8f, 1.3f - std::min(0.6f, b.len * 0.15f));
    if (m.hp > 0 && I.call != 255) mobSound(m, I.call, 0.9f, I.callPitch * 1.15f);
    if (m.hp <= 0) {
        mobSound(m, SND_MOB_DIE, 1.0f, 1.6f - std::min(0.8f, b.len * 0.3f));
        say(TRF("You killed the %s.", TR(b.name)));
        codexHunted(m.kind);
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
        float sc = m.age < ADULT_AGE ? 0.45f + 0.55f * m.age / ADULT_AGE : 1.0f;
        MobLook look{b.name, b.plan, b.len * sc, b.hgt * sc, b.wid * sc, b.c1, b.c2};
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

#ifdef BRYCE_SELFTEST
// (the self-test's catalog: what a creature can leave, over many tries; the drops are taken back out of the world)
void mobDropsSample(int kind, std::vector<int>& items) {
    if (kind == GUARDIAN_KIND) return;
    for (int t = 0; t < 24; t++) {
        size_t n0 = g_drops.size();
        mobDrops(kind, dv3{0, 0, 0}, t & 1);
        for (size_t i = n0; i < g_drops.size(); i++) items.push_back(g_drops[i].item);
        g_drops.resize(n0);
    }
}
#endif

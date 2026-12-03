#pragma once
// The biome table: where each biome lives and what it is made of. Gen::biome walks the table in order and takes
// the first row whose ranges hold the point, so put narrow or high-priority biomes (peaks, rare districts) first.
// Adding a biome is adding a row here (and its id to the enum, in the same order).
//   t, m: climate temperature and moisture (temperature already cooled by height, see climateAt)
//   h:    ground height band (jittered a little per place so the bands don't follow exact contours)
//   gate: an extra rule (GATE_RARE: only in rare noise districts, like the mushroom woods)
// Ground: top and sub blocks (0 = the bedrock shows), soil depth (-1 = default 3-4), trees (density multiplier,
// leaf block or 0 = mixed oak/birch), grass cover, floor mushrooms, sticks.
#include "blocks.h"
#include <cstdint>

enum Biome : uint8_t {
    BI_MEADOW, BI_FOREST, BI_TAIGA, BI_HEATH, BI_MARSH, BI_SAVANNA, BI_DESERT, BI_TUNDRA, BI_WARM_FOREST, BI_MUSHROOM,
    BI_FOOTHILLS, BI_HIGHLAND, BI_ALPINE, BI_ROCKY_PEAKS, BI_SNOWY_PEAKS,
    BI_COUNT
};

enum BiomeGate : uint8_t { GATE_NONE, GATE_RARE };

struct BiomeDef {
    uint8_t id;
    const char* name;
    uint8_t r, g, b;  // map colour
    float tLo, tHi, mLo, mHi, hLo, hHi;
    uint8_t gate;
    uint8_t top, sub;
    int8_t soil;
    float trees;
    uint8_t leaf;
    float grass, mushrooms;
    bool sticks;
    bool spawnOk;  // the start may be here
};

constexpr float BI_ANY_LO = -1e9f, BI_ANY_HI = 1e9f;

// Selection order (first match wins).
inline const BiomeDef BIOME_RULES[] = {
    // high ground first: by height band
    {BI_SNOWY_PEAKS, "snowy peaks", 245, 248, 255, BI_ANY_LO, 0.22f, BI_ANY_LO, BI_ANY_HI, 470, BI_ANY_HI, GATE_NONE, B_SNOW, B_SNOW, 1, 0, 0, 0, 0, false, false},
    {BI_ROCKY_PEAKS, "rocky peaks", 150, 145, 140, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, 470, BI_ANY_HI, GATE_NONE, 0, 0, 0, 0, 0, 0, 0, false, false},
    {BI_ALPINE, "alpine meadow", 170, 210, 140, BI_ANY_LO, BI_ANY_HI, 0.35f, BI_ANY_HI, 350, 470, GATE_NONE, B_GRASS, B_DIRT, 1, 0.05f, B_NEEDLES, 0.5f, 0, false, false},
    {BI_ROCKY_PEAKS, "rocky peaks", 150, 145, 140, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, 350, 470, GATE_NONE, 0, 0, 0, 0, 0, 0, 0, false, false},
    {BI_HIGHLAND, "highland", 120, 140, 95, BI_ANY_LO, 0.62f, 0.3f, BI_ANY_HI, 220, 350, GATE_NONE, B_GRASS, B_DIRT, 2, 0.3f, B_NEEDLES, 0.35f, 0, true, false},
    {BI_FOOTHILLS, "foothills", 160, 185, 100, 0.31f, 0.66f, 0.3f, 0.46f, 120, 220, GATE_NONE, B_GRASS, B_DIRT, -1, 0.4f, 0, 0.4f, 0, true, true},
    // climate biomes
    {BI_MUSHROOM, "mushroom", 200, 60, 170, 0.38f, 0.66f, 0.62f, BI_ANY_HI, BI_ANY_LO, 220, GATE_RARE, B_GRASS, B_DIRT, -1, 0.75f, B_MUSH_CAP_RED, 0.26f, 0.16f, true, false},
    {BI_MARSH, "marsh", 90, 110, 70, 0.31f, 0.66f, 0.68f, BI_ANY_HI, BI_ANY_LO, 70, GATE_NONE, B_GRASS, B_MUD, -1, 0.35f, B_BIRCH_LEAVES, 0.2f, 0, true, false},
    {BI_TUNDRA, "tundra", 235, 240, 245, BI_ANY_LO, 0.13f, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, GATE_NONE, B_SNOW, B_DIRT, 2, 0, 0, 0.26f, 0, true, false},
    {BI_TAIGA, "taiga", 40, 90, 70, BI_ANY_LO, 0.31f, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, GATE_NONE, B_GRASS, B_DIRT, -1, 1.05f, B_NEEDLES, 0.1f, 0.012f, true, false},
    {BI_FOREST, "forest", 50, 130, 50, BI_ANY_LO, 0.66f, 0.46f, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, GATE_NONE, B_GRASS, B_DIRT, -1, 1.0f, 0, 0.26f, 0.012f, true, true},
    {BI_MEADOW, "meadow", 140, 200, 90, BI_ANY_LO, 0.66f, 0.33f, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, GATE_NONE, B_GRASS, B_DIRT, -1, 0.3f, 0, 0.45f, 0, true, true},
    {BI_HEATH, "heath", 150, 120, 150, BI_ANY_LO, 0.66f, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, GATE_NONE, B_GRASS, B_SAND, -1, 0.5f, B_NEEDLES, 0.14f, 0, true, true},
    {BI_DESERT, "desert", 230, 210, 140, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, 0.3f, BI_ANY_LO, BI_ANY_HI, GATE_NONE, B_SAND, B_SAND, 5, 0, 0, 0.26f, 0, true, false},
    {BI_SAVANNA, "savanna", 200, 180, 90, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, 0.48f, BI_ANY_LO, BI_ANY_HI, GATE_NONE, B_DRY_GRASS, B_DIRT, -1, 0.2f, B_ACACIA_LEAVES, 0.32f, 0, false, false},
    {BI_WARM_FOREST, "warm forest", 30, 150, 60, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, GATE_NONE, B_GRASS, B_DIRT, -1, 1.2f, B_LEAVES, 0.26f, 0.012f, true, false},
};
constexpr int BIOME_RULE_COUNT = sizeof(BIOME_RULES) / sizeof(BIOME_RULES[0]);

// One definition per biome id (the first rule naming it), for lookups by id.
inline const BiomeDef& biomeDef(int id) {
    struct Tab { const BiomeDef* by[BI_COUNT] = {}; };
    static const Tab tab = [] {
        Tab t;
        for (int i = BIOME_RULE_COUNT - 1; i >= 0; i--) t.by[BIOME_RULES[i].id] = &BIOME_RULES[i];
        return t;
    }();
    if (id < 0 || id >= BI_COUNT || !tab.by[id]) id = BI_MEADOW;
    return *tab.by[id];
}

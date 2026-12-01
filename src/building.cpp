// Building pieces, collision boxes, crafting recipes, save/load.
#include "game.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

//                                   W  S  Cu Fe Au Cr Ru Gel Berry
#define COST(w, s, cu, fe, au, cr, ru, gel) {w, s, cu, fe, au, cr, ru, gel, 0}
// Placeable items that are not full cubes. Indices are stored in saves (v9+).
enum PieceIdx { P_PLANK_SLAB, P_PLANK_STAIRS, P_BRICK_SLAB, P_BRICK_STAIRS, P_STONE_SLAB, P_STONE_STAIRS, P_WOOD_DOOR, P_STONE_DOOR,
                P_CHEST, P_CAMPFIRE, P_BED, P_LAMP, P_WORKBENCH, P_FORGE, P_ANVIL, P_TABLE, P_FURNACE, P_TORCH, P_LADDER,
                P_SAPLING, P_WIRE, P_GENERATOR, P_SOLAR, P_MINER, P_PLACER, P_HOPPER, P_FRAME, P_CANVAS, P_FENCE, P_STONEWALL, P_QUARRY, P_PIPE, P_SORTER, P_CRAFTER, P_TURRET, P_BATTERY, P_ELAMP, P_CRATE, P_TERMINAL, P_EXPORTER, P_CROP, P_HARVESTER, P_FISHER, P_BPCORNER, P_BUILDER, P_CONSTRUCTOR, P_COLLECTOR, P_CLEARER,
                P_STUDY, P_POTBENCH, P_RACK, P_KILN, P_PILE };
const PieceDef PIECES[] = {
    {"Plank slab", SH_SLAB, {0.66f, 0.48f, 0.29f}, TL_PLANKS, 0},
    {"Plank stairs", SH_STAIRS, {0.66f, 0.48f, 0.29f}, TL_PLANKS, 0},
    {"Brick slab", SH_SLAB, {0.5f, 0.5f, 0.52f}, TL_BRICKS, 0},
    {"Brick stairs", SH_STAIRS, {0.5f, 0.5f, 0.52f}, TL_BRICKS, 0},
    {"Cobblestone slab", SH_SLAB, {0.5f, 0.49f, 0.47f}, TL_COBBLE, 0},
    {"Cobblestone stairs", SH_STAIRS, {0.5f, 0.49f, 0.47f}, TL_COBBLE, 0},
    {"Wood door", SH_DOOR, {0.55f, 0.38f, 0.22f}, -1, 0},
    {"Stone door", SH_DOOR, {0.55f, 0.55f, 0.58f}, -1, 0},
    {"Chest", SH_CHEST, {0.62f, 0.42f, 0.24f}, TL_CHEST_SIDE, 0},
    {"Campfire", SH_CAMPFIRE, {0.5f, 0.35f, 0.2f}, -1, 0},
    {"Bed", SH_BED, {0.75f, 0.25f, 0.25f}, -1, 0},
    {"Lamp", SH_LAMP, {1.0f, 0.85f, 0.5f}, -1, 0},
    {"Crafting bench", SH_WORKBENCH, {0.6f, 0.42f, 0.26f}, -1, 0},
    {"Forge", SH_FORGE, {0.45f, 0.42f, 0.4f}, -1, 0},
    {"Arcane Anvil", SH_ANVIL, {0.25f, 0.22f, 0.3f}, -1, 2},
    {"Crafting table", SH_TABLE, {0.66f, 0.48f, 0.29f}, TL_PLANKS, 0},
    {"Furnace", SH_FURNACE, {0.5f, 0.48f, 0.46f}, TL_FURNACE_SIDE, 0},
    {"Torch", SH_TORCH, {1.0f, 0.75f, 0.35f}, -1, 0},
    {"Ladder", SH_LADDER, {0.62f, 0.44f, 0.26f}, TL_LADDER, 0},
    {"Sapling", SH_SAPLING, {0.35f, 0.6f, 0.2f}, TL_SAPLING, 0},
    {"Wire", SH_WIRE, {0.9f, 0.5f, 0.25f}, -1, 0},
    {"Generator", SH_GENERATOR, {0.62f, 0.62f, 0.66f}, TL_GEN_SIDE, 0},
    {"Solar panel", SH_SOLAR, {0.62f, 0.62f, 0.66f}, TL_SOLAR_SIDE, 0},
    {"Miner", SH_MINER, {0.62f, 0.62f, 0.66f}, TL_MINER_SIDE, 0},
    {"Placer", SH_PLACER, {0.62f, 0.62f, 0.66f}, TL_PLACER_SIDE, 0},
    {"Hopper", SH_HOPPER, {0.5f, 0.5f, 0.54f}, TL_HOPPER, 0},
    {"Item frame", SH_FRAME, {0.62f, 0.44f, 0.26f}, -1, 0},
    {"Painting canvas", SH_CANVAS, {0.9f, 0.86f, 0.75f}, -1, 0},
    {"Wood fence", SH_FENCE, {0.66f, 0.48f, 0.29f}, TL_PLANKS, 0},
    {"Cobblestone wall", SH_STONEWALL, {0.5f, 0.49f, 0.47f}, TL_COBBLE, 0},
    {"Quarry", SH_QUARRY, {0.62f, 0.62f, 0.66f}, TL_QUARRY_SIDE, 0},
    {"Item pipe", SH_PIPE, {0.75f, 0.8f, 0.85f}, -1, 0},
    {"Sorter", SH_SORTER, {0.65f, 0.5f, 0.85f}, TL_IRON_BLOCK, 0},
    {"Auto crafter", SH_CRAFTER, {0.7f, 0.7f, 0.74f}, TL_IRON_BLOCK, 0},
    {"Laser turret", SH_TURRET, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Battery", SH_BATTERY, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Crystal lamp", SH_ELAMP, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Storage crate", SH_CRATE, {0.62f, 0.44f, 0.26f}, -1, 0},
    {"Storage terminal", SH_TERMINAL, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Exporter", SH_EXPORTER, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Wheat", SH_CROP, {0.55f, 0.6f, 0.3f}, -1, 0},
    {"Harvester", SH_HARVESTER, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Fishing machine", SH_FISHER, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Blueprint corner", SH_BPCORNER, {0.35f, 0.55f, 0.75f}, -1, 0},
    {"Blueprint builder", SH_BUILDER, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Constructor", SH_CONSTRUCTOR, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Collector", SH_COLLECTOR, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Clearing machine", SH_CLEARER, {0.62f, 0.62f, 0.66f}, -1, 0},
    {"Study table", SH_STUDY, {0.66f, 0.48f, 0.29f}, -1, 0},
    {"Potter's bench", SH_POTBENCH, {0.6f, 0.44f, 0.27f}, -1, 0},
    {"Drying rack", SH_RACK, {0.62f, 0.46f, 0.28f}, -1, 0},
    {"Rough kiln", SH_KILN, {0.55f, 0.52f, 0.48f}, -1, 0},
    {"Dropped belongings", SH_PILE, {0.5f, 0.38f, 0.26f}, -1, 0},
};
const int PIECE_COUNT = sizeof(PIECES) / sizeof(PIECES[0]);

//                                                kind       dmg  range  cd    power tier ranged pierce color
const ToolDef TOOLS[TOOL_COUNT] = {
    {"Stick", TK_STICK, 8, 2.6f, 0.5f, 0.6f, 0, false, false, {0.5f, 0.33f, 0.18f}},
    {"Stone Axe", TK_AXE, 15, 2.8f, 0.55f, 1.1f, 1, false, false, {0.55f, 0.55f, 0.55f}},
    {"Stone Pick", TK_PICK, 9, 2.6f, 0.55f, 1.3f, 1, false, false, {0.55f, 0.55f, 0.55f}},
    {"Copper Sword", TK_SWORD, 28, 3.0f, 0.45f, 0.8f, 2, false, false, {0.95f, 0.55f, 0.3f}},
    {"Copper Pick", TK_PICK, 12, 2.7f, 0.5f, 1.8f, 2, false, false, {0.9f, 0.48f, 0.25f}},
    {"Iron Blade", TK_SWORD, 44, 3.3f, 0.4f, 1.0f, 3, false, false, {0.85f, 0.88f, 0.95f}},
    {"Iron Drill", TK_DRILL, 14, 2.8f, 0.4f, 2.6f, 3, false, false, {0.8f, 0.82f, 0.88f}},
    {"Spark Blaster", TK_BLASTER, 18, 0, 0.22f, 0.6f, 3, true, false, {0.4f, 0.95f, 1.0f}},
    {"Crystal Drill", TK_DRILL, 18, 3.0f, 0.4f, 3.8f, 4, false, false, {0.5f, 0.9f, 1.0f}},
    {"Prism Lance", TK_LANCE, 46, 0, 0.32f, 0.9f, 4, true, true, {1.0f, 0.4f, 0.8f}},
    {"Wooden Axe", TK_AXE, 11, 2.7f, 0.55f, 0.85f, 0, false, false, {0.66f, 0.48f, 0.29f}},
    {"Wooden Pick", TK_PICK, 7, 2.6f, 0.55f, 1.0f, 0, false, false, {0.66f, 0.48f, 0.29f}},
    {"Wooden Sword", TK_SWORD, 16, 2.9f, 0.45f, 0.5f, 0, false, false, {0.66f, 0.48f, 0.29f}},
    {"Shears", TK_SHEARS, 3, 2.4f, 0.4f, 0.4f, 0, false, false, {0.8f, 0.82f, 0.88f}},
    {"Fishing rod", TK_ROD, 2, 2.4f, 0.4f, 0.3f, 0, false, false, {0.6f, 0.45f, 0.28f}},
    {"Flint and steel", TK_FLINT, 2, 2.4f, 0.4f, 0.3f, 0, false, false, {0.45f, 0.45f, 0.48f}},
    {"Hand", TK_HAND, 4, 2.4f, 0.4f, 0.5f, 0, false, false, {0.85f, 0.68f, 0.55f}},
};
const ArmorDef ARMOR[5] = {{"No armor", 0}, {"Gel Armor", 20}, {"Copper Armor", 45}, {"Iron Armor", 80}, {"Crystal Armor", 130}};

// (recipes: see the crafting section below)

std::vector<Piece> pieces;
bool hasBedSpawn = false;
bool ghostValid = false, ghostShow = false, ghostVoxel = false;
Piece ghost{};
float mineFrac = 0;
v3 mineCell{0, 0, 0};

const char* itemName(int id) {
    if (id >= 0 && id < IT_COUNT) return ITEM_NAMES[id];
    if (isDocItem(id)) return docItemName(id);
    if (isToolItem(id)) return TOOLS[id - ID_TOOL].name;
    if (isBlueprintItem(id)) {
        static std::string nm;
        int k = id - ID_BLUEPRINT;
        int sx = 0, sy = 0, sz = 0;
        if (k < (int)g_blueprints.size()) sscanf(g_blueprints[k].c_str(), "BP1|%d,%d,%d|", &sx, &sy, &sz);
        char b[64];
        snprintf(b, sizeof b, "Blueprint #%d (%dx%dx%d)", k + 1, sx, sy, sz);
        nm = b;
        return nm.c_str();
    }
    if (isPieceItem(id) && id - ID_PIECE < PIECE_COUNT) return PIECES[id - ID_PIECE].name;
    if (isArmorItem(id)) {
        static std::string names[20];
        int k = id - ID_ARMOR;
        if (names[k].empty()) {
            static const char* T[5] = {"Gel", "Copper", "Iron", "Crystal", "Leather"};
            static const char* PN[4] = {"helmet", "chestplate", "leggings", "boots"};
            names[k] = std::string(T[k / 4]) + " " + PN[k % 4];
        }
        return names[k].c_str();
    }
    if (isTrinketItem(id)) {
        static const char* N[TR_COUNT] = {"Torch belt", "Sprint Boots", "Jump Boots", "Dash Boots", "Magnet charm", "Regen charm"};
        return N[id - ID_TRINKET];
    }
    if (isSaplingItem(id)) {
        static const char* N[SAPLING_KINDS] = {"Oak sapling", "Birch sapling", "Pine sapling", "Palm sapling"};
        return N[id - ID_SAPLING];
    }
    if (isPlantItem(id)) {
        static const char* N[PLANT_KINDS] = {"Tall grass", "Yellow flower", "Red flower", "Purple flower", "White flower", "Orange flower", "Blue flower", "Bush", "Reeds"};
        return N[id - ID_PLANT];
    }
    return "?";
}
v3 itemColor(int id) {
    if (id >= 0 && id < IT_COUNT) return itemBlock(id) != B_AIR ? blockBaseColor(itemBlock(id)) : ITEM_COLORS[id];
    if (isToolItem(id)) return TOOLS[id - ID_TOOL].color;
    if (isBlueprintItem(id)) return {0.35f, 0.55f, 0.75f};
    if (isDocItem(id)) { int k = docKindOf(id); return k == pot::NOTEBOOK ? v3{0.5f, 0.34f, 0.2f} : k == pot::BOOK ? v3{0.42f, 0.24f, 0.18f} : v3{0.92f, 0.89f, 0.8f}; }
    if (isPieceItem(id) && id - ID_PIECE < PIECE_COUNT) return PIECES[id - ID_PIECE].color;
    if (isArmorItem(id)) {
        static const v3 C[5] = {{0.5f, 1.0f, 0.4f}, {0.95f, 0.55f, 0.3f}, {0.8f, 0.83f, 0.9f}, {0.45f, 0.9f, 1.0f}, {0.62f, 0.4f, 0.24f}};
        return C[(id - ID_ARMOR) / 4];
    }
    if (isTrinketItem(id)) {
        static const v3 C[TR_COUNT] = {{1.0f, 0.7f, 0.3f}, {0.4f, 0.9f, 1.0f}, {0.6f, 1.0f, 0.5f}, {0.9f, 0.5f, 1.0f}, {0.85f, 0.25f, 0.25f}, {1.0f, 0.45f, 0.6f}};
        return C[id - ID_TRINKET];
    }
    if (isSaplingItem(id)) { static const v3 C[SAPLING_KINDS] = {{0.3f, 0.55f, 0.18f}, {0.55f, 0.7f, 0.25f}, {0.16f, 0.4f, 0.2f}, {0.3f, 0.62f, 0.22f}}; return C[id - ID_SAPLING]; }
    if (isPlantItem(id)) { int k = id - ID_PLANT; return k == 0 ? v3{0.42f, 0.62f, 0.2f} : k == 7 ? v3{0.26f, 0.48f, 0.18f} : v3{1, 1, 1}; }
    return {1, 0, 1};
}
int itemTile(int id) {
    if (id >= 0 && id < IT_COUNT) { uint8_t b = itemBlock(id); return b != B_AIR ? blockTile(b, 0) : -1; }
    if (isPieceItem(id) && id - ID_PIECE < PIECE_COUNT) return PIECES[id - ID_PIECE].tile;
    if (isPlantItem(id)) return TL_TALLGRASS + (id - ID_PLANT);
    if (isSaplingItem(id)) return TL_SAPLING;
    return -1;
}

float Player::maxHp() const { return 100.0f + armorHp() + G.vitality * 10.0f; }

// ---------------- collision geometry ----------------
bool isFurniture(int def) {
    PieceShape s = PIECES[def].shape;
    return s >= SH_WORKBENCH && s != SH_DOOR && s != SH_VOXEL && s != SH_SLAB;
}
v3 pieceOrigin(const Piece& p) { return {p.x * CELL, p.y * CELL, p.z * CELL}; }
v3 pieceCenter(const Piece& p) {
    float h = isFurniture(p.def) ? 1.0f : CELL * 0.5f;
    v3 c = pieceOrigin(p) + v3{h, h, h};
    if (PIECES[p.def].shape == SH_BED) { int hx, hz; bedHead(p.rot, hx, hz); c += v3{(float)hx, 0, (float)hz}; }
    return c;
}

// Structural shapes are authored in a 2x2x2 design space and scaled to one cell.
static Box cellBox(v3 o, v3 mn, v3 mx) {
    const float k = CELL * 0.5f;
    return {o + mn * k, o + mx * k};
}

void pieceBoxes(const Piece& p, std::vector<Box>& out) {
    v3 o = pieceOrigin(p);
    switch (PIECES[p.def].shape) {
    case SH_FLOOR: out.push_back(cellBox(o, {0, 0, 0}, {2, 0.3f, 2})); break;
    case SH_SLAB:
        if (p.rot & 4) out.push_back(cellBox(o, {0, 1, 0}, {2, 2, 2}));
        else out.push_back(cellBox(o, {0, 0, 0}, {2, 1, 2}));
        break;
    case SH_WALL: {
        static const v3 mn[4] = {{0, 0, 0}, {1.7f, 0, 0}, {0, 0, 1.7f}, {0, 0, 0}};
        static const v3 mx[4] = {{2, 2, 0.3f}, {2, 2, 2}, {2, 2, 2}, {0.3f, 2, 2}};
        out.push_back(cellBox(o, mn[p.rot & 3], mx[p.rot & 3]));
        break;
    }
    case SH_BLOCK: out.push_back(cellBox(o, {0, 0, 0}, {2, 2, 2})); break;
    case SH_DOOR: {
        if (p.open) break;  // open doors don't block
        // Two cells tall.
        static const v3 mn[4] = {{0, 0, 0}, {1.75f, 0, 0}, {0, 0, 1.75f}, {0, 0, 0}};
        static const v3 mx[4] = {{2, 4, 0.25f}, {2, 4, 2}, {2, 4, 2}, {0.25f, 4, 2}};
        out.push_back(cellBox(o, mn[p.rot & 3], mx[p.rot & 3]));
        break;
    }
    case SH_STAIRS:
        for (int i = 0; i < 2; i++) {
            float a = i * 1.0f, b = a + 1.0f, h = (i + 1) * 1.0f;
            // rot 0: rises toward -z
            v3 mn, mx;
            if (i == 0) h = 1.0f;
            else { a = 1.0f; b = 2.0f; h = 2.0f; }
            switch (p.rot & 3) {
            case 0: mn = {0, 0, 2 - b}; mx = {2, h, 2 - a}; break;
            case 1: mn = {a, 0, 0}; mx = {b, h, 2}; break;
            case 2: mn = {0, 0, a}; mx = {2, h, b}; break;
            default: mn = {2 - b, 0, 0}; mx = {2 - a, h, 2}; break;
            }
            out.push_back(cellBox(o, mn, mx));
        }
        break;
    case SH_WORKBENCH: out.push_back({o + v3{0.2f, 0, 0.5f}, o + v3{1.8f, 1.0f, 1.5f}}); break;
    case SH_FORGE: out.push_back({o + v3{0.2f, 0, 0.2f}, o + v3{1.8f, 1.4f, 1.8f}}); break;
    case SH_ANVIL: out.push_back({o + v3{0.4f, 0, 0.4f}, o + v3{1.6f, 1.1f, 1.6f}}); break;
    case SH_LAMP: out.push_back({o + v3{0.85f, 0, 0.85f}, o + v3{1.15f, 2.2f, 1.15f}}); break;
    case SH_CAMPFIRE: break;  // walk-through
    case SH_BED: out.push_back(bedBox(p, 0.1f, 3.9f, 0, 1.1f, 0.9f)); break;
    case SH_VOXEL: out.push_back(cellBox(o, {0, 0, 0}, {2, 2, 2})); break;  // ghost only
    case SH_CHEST: out.push_back({o + v3{0.12f, 0, 0.12f}, o + v3{1.88f, 1.76f, 1.88f}}); break;
    case SH_TABLE: out.push_back({o, o + v3{2, 2, 2}}); break;
    case SH_FURNACE: out.push_back({o, o + v3{2, 2, 2}}); break;
    case SH_TORCH:
        if (p.rot >= 4) out.push_back({o + v3{0.82f, 0, 0.82f}, o + v3{1.18f, 1.3f, 1.18f}});
        else {
            v3 n = wallNormal(p.rot), c = o + v3{1, 0.95f, 1} - n * 0.72f;
            out.push_back({c - v3{0.2f, 0.5f, 0.2f}, c + v3{0.2f, 0.5f, 0.2f}});
        }
        break;
    case SH_SAPLING: out.push_back({o + v3{0.5f, 0, 0.5f}, o + v3{1.5f, 1.4f, 1.5f}}); break;
    case SH_CROP: out.push_back({o + v3{0.1f, 0, 0.1f}, o + v3{1.9f, 0.4f + 0.35f * (p.rot & 3), 1.9f}}); break;
    case SH_WIRE: out.push_back({o + v3{0.6f, 0, 0.6f}, o + v3{1.4f, 0.16f, 1.4f}}); break;
    case SH_GENERATOR: case SH_SOLAR: case SH_MINER: case SH_PLACER: case SH_HOPPER: case SH_QUARRY: case SH_SORTER: case SH_CRAFTER: case SH_BATTERY: case SH_ELAMP: case SH_CRATE: case SH_TERMINAL: case SH_EXPORTER: case SH_HARVESTER: case SH_FISHER: case SH_BUILDER: case SH_CONSTRUCTOR: case SH_COLLECTOR: case SH_CLEARER: out.push_back({o, o + v3{2, 2, 2}}); break;
    case SH_BPCORNER: out.push_back({o + v3{0.5f, 0, 0.5f}, o + v3{1.5f, 1.0f, 1.5f}}); break;
    case SH_STUDY: out.push_back({o + v3{0.1f, 0, 0.25f}, o + v3{1.9f, 1.5f, 1.75f}}); break;
    case SH_POTBENCH: out.push_back({o + v3{0.15f, 0, 0.15f}, o + v3{1.85f, 1.2f, 1.85f}}); break;
    case SH_RACK: out.push_back({o + v3{0.1f, 0, 0.35f}, o + v3{1.9f, 2.0f, 1.65f}}); break;
    case SH_KILN: out.push_back({o, o + v3{2, 2, 2}}); break;
    case SH_PILE: out.push_back({o + v3{0.35f, 0, 0.35f}, o + v3{1.65f, 0.7f, 1.65f}}); break;
    case SH_TURRET: out.push_back({o + v3{0.15f, 0, 0.15f}, o + v3{1.85f, 2, 1.85f}}); break;
    case SH_PIPE: out.push_back({o + v3{0.6f, 0.6f, 0.6f}, o + v3{1.4f, 1.4f, 1.4f}}); break;
    case SH_FENCE: case SH_STONEWALL: {  // a post plus an arm toward each joined neighbour
        bool wall = PIECES[p.def].shape == SH_STONEWALL;
        float pw = wall ? 0.5f : 0.25f, aw = wall ? 0.38f : 0.12f, ph = wall ? 2.1f : 2.0f, ah = wall ? 1.75f : 1.7f;
        out.push_back({o + v3{1 - pw, 0, 1 - pw}, o + v3{1 + pw, ph, 1 + pw}});
        static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& d : D) {
            if (!fenceConnects(p, d[0], d[1])) continue;
            v3 a = o + v3{1, 0, 1}, b2 = a + v3{(float)d[0], ah, (float)d[1]};
            float sx = d[0] ? 0 : aw, sz = d[1] ? 0 : aw;
            out.push_back({v3{std::min(a.x, b2.x) - sx, a.y + (wall ? 0 : 0.5f), std::min(a.z, b2.z) - sz}, v3{std::max(a.x, b2.x) + sx, b2.y, std::max(a.z, b2.z) + sz}});
        }
        break;
    }
    case SH_FRAME: case SH_CANVAS: {
        v3 n = wallNormal(p.rot);
        float in = PIECES[p.def].shape == SH_FRAME ? 0.2f : 0.25f, m = PIECES[p.def].shape == SH_FRAME ? 0.35f : 0.1f;
        v3 mn{m, m, m}, mx{2 - m, 2 - m, 2 - m};
        if (n.x > 0.5f) { mn.x = 0; mx.x = in; } else if (n.x < -0.5f) { mn.x = 2 - in; mx.x = 2; }
        else if (n.z > 0.5f) { mn.z = 0; mx.z = in; } else { mn.z = 2 - in; mx.z = 2; }
        out.push_back({o + mn, o + mx});
        break;
    }
    case SH_LADDER: {
        v3 n = wallNormal(p.rot);
        v3 mn{0, 0, 0}, mx{2, 2, 2};
        if (n.x > 0.5f) mx.x = 0.2f; else if (n.x < -0.5f) mn.x = 1.8f;
        else if (n.z > 0.5f) mx.z = 0.2f; else mn.z = 1.8f;
        out.push_back({o + mn, o + mx});
        break;
    }
    default: break;
    }
}

void gatherBoxes(v3 p, float rad, std::vector<Box>& out) {
    for (auto& pc : pieces) {
        v3 c = pieceCenter(pc);
        PieceShape sh = PIECES[pc.def].shape;
        if (sh == SH_TORCH || sh == SH_LADDER || sh == SH_SAPLING || sh == SH_CROP || sh == SH_WIRE || sh == SH_FRAME || sh == SH_CANVAS || sh == SH_PILE) continue;  // no collision: walk through torches, wires and saplings, climb ladders
        if (std::fabs(c.x - p.x) >= rad + 2 || std::fabs(c.z - p.z) >= rad + 2) continue;
        size_t first = out.size();
        pieceBoxes(pc, out);
        if (sh == SH_FENCE || sh == SH_STONEWALL)
            for (size_t k = first; k < out.size(); k++) { out[k].mn.y = pc.y * CELL; out[k].mx.y = pc.y * CELL + 3.0f; }  // 1.5 blocks: no jumping over
    }
    W.forNearbyRuins(p, rad + 12, [&](Ruin& r) { ruinBoxes(r, out); });
    for (int k = 0; k < ARENA_COUNT; k++) {
        const Arena& a = g_arenas[k];
        float dx = a.pos.x - p.x, dz = a.pos.z - p.z, R = a.radius + rad + 3;
        if (dx * dx + dz * dz < R * R) arenaBoxes(k, out);
    }
}

static bool rayBox(v3 o, v3 d, const Box& b, float& t, v3& n) {
    float tmin = -1e9f, tmax = 1e9f;
    v3 nn{0, 0, 0};
    float oo[3] = {o.x, o.y, o.z}, dd[3] = {d.x, d.y, d.z}, mn[3] = {b.mn.x, b.mn.y, b.mn.z}, mx[3] = {b.mx.x, b.mx.y, b.mx.z};
    for (int i = 0; i < 3; i++) {
        if (std::fabs(dd[i]) < 1e-8f) {
            if (oo[i] < mn[i] || oo[i] > mx[i]) return false;
            continue;
        }
        float t1 = (mn[i] - oo[i]) / dd[i], t2 = (mx[i] - oo[i]) / dd[i];
        float s = -1;
        if (t1 > t2) { std::swap(t1, t2); s = 1; }
        if (t1 > tmin) {
            tmin = t1;
            nn = {0, 0, 0};
            (&nn.x)[i] = s;
        }
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return false;
    }
    if (tmax < 0) return false;
    t = tmin < 0 ? 0 : tmin;
    n = nn;
    return true;
}

bool rayBoxes(v3 o, v3 d, float maxT, float& tOut, v3& nOut, int* pieceIdx) {
    bool hit = false;
    tOut = maxT;
    std::vector<Box> bx;
    for (size_t i = 0; i < pieces.size(); i++) {
        const Piece& pc = pieces[i];
        v3 c = pieceCenter(pc);
        if (std::fabs(c.x - o.x) > maxT + 3 || std::fabs(c.z - o.z) > maxT + 3) continue;
        bx.clear();
        pieceBoxes(pc, bx);
        for (auto& b : bx) {
            float t;
            v3 n;
            if (rayBox(o, d, b, t, n) && t < tOut) {
                tOut = t;
                nOut = n;
                hit = true;
                if (pieceIdx) *pieceIdx = (int)i;
            }
        }
    }
    bx.clear();
    W.forNearbyRuins(o, maxT + 12, [&](Ruin& r) { ruinBoxes(r, bx); });
    for (int k = 0; k < ARENA_COUNT; k++) {
        const Arena& a = g_arenas[k];
        if (len(v3{a.pos.x - o.x, 0, a.pos.z - o.z}) < a.radius + maxT + 3) arenaBoxes(k, bx);
    }
    for (auto& b : bx) {
        float t;
        v3 n;
        if (rayBox(o, d, b, t, n) && t < tOut) {
            tOut = t;
            nOut = n;
            hit = true;
            if (pieceIdx) *pieceIdx = -1;
        }
    }
    return hit;
}

static void giveOrDrop(int item, int n, v3 at) {
    int left = packAdd(item, n);
    if (left > 0) dropItem(at, item, left);
}

// ---------------- crafting ----------------
bool canAfford(const int* cost) {
    for (int i = 0; i < IT_COUNT; i++)
        if (inv[i] < cost[i]) return false;
    return true;
}
void pay(const int* cost) {
    for (int i = 0; i < IT_COUNT; i++) if (cost[i]) packRemove(i, cost[i]);
}
int nearStation(int station) {
    if (station == ST_HAND) return 1;
    PieceShape want = station == ST_WORKBENCH ? SH_WORKBENCH : station == ST_FORGE ? SH_FORGE : SH_ANVIL;
    for (auto& pc : pieces) {
        if (PIECES[pc.def].shape != want) continue;
        if (len(pieceCenter(pc) - P.pos) < 7) return 1;
    }
    return 0;
}
bool recipeOwned(int i) {
    const Recipe& r = RECIPES[i];
    switch (r.kind) {
    case RK_TOOL: return hasToolOrBetter(r.value);
    case RK_ARMOR: return G.armor >= r.value;
    case RK_SPRINT: return G.sprintBoots;
    case RK_JUMP: return G.jumpBoots;
    case RK_DASH: return G.dashBoots;
    case RK_PACK: return packSize >= r.value;
    case RK_ITEM: return false;  // always craftable again
    default: return false;
    }
}
bool recipeUnlocked(int i) {
    int req = RECIPES[i].req;
    return req == 0 || (req == 1 && G.wardenCore) || (req == 2 && G.colossusHeart);
}
// Shaped recipes. Pattern rows are separated by '/', '.' is an empty cell. The pattern's size decides the grid
// it needs: up to 2x2 by hand in the inventory, 3x3 at a Crafting table. Mirrored shapes also match.
// Letters: L log  P planks  K stick  S cobblestone  T stone  B stone bricks  C copper  I iron  G gold  X crystal  R ruby  E gel  Y berry  D dirt  A sand
#define PI_(i) (ID_PIECE + (i))
Recipe RECIPES[] = {
    {"Planks x4", "Any log", ST_HAND, "L", RK_ITEM, IT_PLANKS, 0, 4},
    {"Crafting table", "Place it and RMB: 3x3 crafting", ST_HAND, "PP/PP", RK_ITEM, PI_(P_TABLE), 0, 1},
    {"Sticks x4", "Handles for tools, torches and ladders", ST_HAND, "P/P", RK_ITEM, IT_STICK, 0, 4},
    {"Torch x4", "Light. Goes on floors and walls", ST_HAND, "L/K", RK_ITEM, PI_(P_TORCH), 0, 4},
    {"Lamp x2", "Light that keeps monsters away", ST_HAND, "E/L", RK_ITEM, PI_(P_LAMP), 0, 2},
    {"Campfire", "Repels mobs", ST_HAND, "LL/SS", RK_ITEM, PI_(P_CAMPFIRE), 0, 1},
    {"Stone bricks x4", "From smelted stone", ST_HAND, "TT/TT", RK_ITEM, IT_BRICKS, 0, 4},
    {"Ladder x3", "Climb with W / Space", ST_HAND, "K.K/KKK/K.K", RK_ITEM, PI_(P_LADDER), 0, 3},
    {"Wire x8", "Carries power between generators and machines", ST_HAND, "CCC", RK_ITEM, PI_(P_WIRE), 0, 8},
    {"Generator", "Burns fuel for power (RMB to add fuel)", ST_HAND, "SSS/CIC/SSS", RK_ITEM, PI_(P_GENERATOR), 0, 1},
    {"Solar panel", "A little power in sunlight, less under clouds (a quarry needs 8 in clear sky)", ST_HAND, "WWW/CIC", RK_ITEM, PI_(P_SOLAR), 0, 1},
    {"Miner", "Powered: breaks the block in front, items go behind", ST_HAND, "III/ICI/SCS", RK_ITEM, PI_(P_MINER), 0, 1},
    {"Placer", "Powered: places blocks from its inventory or the container behind", ST_HAND, "SSS/SHS/SCS", RK_ITEM, PI_(P_PLACER), 0, 1},
    {"Item pipe x8", "Carries items pushed in by hoppers, miners and quarries to containers", ST_HAND, "IWI", RK_ITEM, PI_(P_PIPE), 0, 8},
    {"Sorter", "Put in a pipe line: items matching its filter take its route first", ST_HAND, "IWI/WHW/IWI", RK_ITEM, PI_(P_SORTER), 0, 1},
    {"Auto crafter", "Powered: crafts from a template you lay out (keeps one of each)", ST_HAND, "III/IZI/ICI", RK_ITEM, PI_(P_CRAFTER), 0, 1},
    {"Laser turret", "Powered (0.5): shoots monsters within 10 blocks", ST_FORGE, ".X./ICI/III", RK_ITEM, PI_(P_TURRET), 0, 1},
    {"Blueprint corner x2", "Place two, RMB one: records everything between them as a blueprint", ST_HAND, "WPW", RK_ITEM, PI_(P_BPCORNER), 0, 2},
    {"Blueprint builder", "Powered (1): builds its blueprint in front, using items from the container or storage behind", ST_FORGE, "XWX/ICI/IHI", RK_ITEM, PI_(P_BUILDER), 0, 1},
    {"Constructor", "Powered (0.5): places any block or object from the container behind into the space in front", ST_FORGE, "ICI/IOI/IHI", RK_ITEM, PI_(P_CONSTRUCTOR), 0, 1},
    {"Collector", "Powered (0.5): pulls dropped items within 8 blocks into the container or pipe behind", ST_FORGE, "ICI/CXC/IHI", RK_ITEM, PI_(P_COLLECTOR), 0, 1},
    {"Clearing machine", "Powered (1): clears blocks, plants and water from a 5x5x8 space in front; drops go behind", ST_FORGE, "IKI/ICI/IHI", RK_ITEM, PI_(P_CLEARER), 0, 1},
    {"Fishing machine", "Powered (0.5): fishes the water in front of it; catches go behind (more water, more fish)", ST_FORGE, "IFI/ICI/III", RK_ITEM, PI_(P_FISHER), 0, 1},
    {"Harvester", "Powered (1): reaps ripe wheat in a 5x5 patch in front and replants it; output goes behind", ST_FORGE, "IKI/ICI/IQI", RK_ITEM, PI_(P_HARVESTER), 0, 1},
    {"Fishing rod", "RMB: cast into water; RMB again when the bobber dips", ST_HAND, "..K/.KU/K.U", RK_ITEM, ID_TOOL + T_ROD, 0, 1},
    {"Flint and steel", "RMB: set fire to the block face you aim at, or light TNT", ST_HAND, "If", RK_ITEM, ID_TOOL + T_FLINT, 0, 1},
    {"TNT", "Light it with a torch or flint and steel, then run", ST_HAND, "VA/MK", RK_ITEM, IT_TNT, 0, 1},
    {"Bread", "Three wheat in a row. Restores 30 HP", ST_HAND, "QQQ", RK_ITEM, IT_BREAD, 0, 1},
    {"Storage crate", "50 slots. Crates that touch each other or a terminal pool their storage", ST_HAND, "PIP/IHI/PIP", RK_ITEM, PI_(P_CRATE), 0, 1},
    {"Storage terminal", "Powered (1): see, take from and craft with everything in its connected crates", ST_FORGE, "WXW/ICI/IHI", RK_ITEM, PI_(P_TERMINAL), 0, 1},
    {"Exporter", "Touching the storage: sends items matching its filter out of its front", ST_HAND, "ICI/IHI", RK_ITEM, PI_(P_EXPORTER), 0, 1},
    {"Crystal lamp", "Powered (0.25): torch-bright light that reaches 3x as far; keeps monsters away", ST_FORGE, ".X./WOW/ICI", RK_ITEM, PI_(P_ELAMP), 0, 1},
    {"Battery", "Stores 64 solar-panel minutes; charges from spare power", ST_HAND, "ICI/CEC/ICI", RK_ITEM, PI_(P_BATTERY), 0, 1},
    {"Quarry", "Powered: digs a 5x5 pit in front of it, down 40 blocks; items go into the container above it", ST_FORGE, "IGI/ICI/IGI", RK_ITEM, PI_(P_QUARRY), 0, 1},
    {"Hopper", "Pulls items from above, pushes them forward", ST_HAND, "I.I/IHI/.I.", RK_ITEM, PI_(P_HOPPER), 0, 1},
    {"Bonemeal x3", "RMB a sapling to grow it, or grass to sprout flowers", ST_HAND, "N", RK_ITEM, IT_BONEMEAL, 0, 3},
    {"Bonemeal x9", "From a bone block", ST_HAND, "J", RK_ITEM, IT_BONEMEAL, 0, 9},
    {"Bone block", "Building block", ST_HAND, "NNN/NNN/NNN", RK_ITEM, IT_BONE_BLOCK, 0, 1},
    {"Wood fence x3", "Too tall to jump over; joins neighbours", ST_HAND, "PKP/PKP", RK_ITEM, PI_(P_FENCE), 0, 3},
    {"Cobblestone wall x6", "Too tall to jump over; joins neighbours", ST_HAND, "SSS/SSS", RK_ITEM, PI_(P_STONEWALL), 0, 6},
    {"Copper block", "9 copper ingots", ST_HAND, "CCC/CCC/CCC", RK_ITEM, IT_COPPER_BLOCK, 0, 1},
    {"Iron block", "9 iron ingots", ST_HAND, "III/III/III", RK_ITEM, IT_IRON_BLOCK, 0, 1},
    {"Gold block", "9 gold ingots", ST_HAND, "GGG/GGG/GGG", RK_ITEM, IT_GOLD_BLOCK, 0, 1},
    {"Crystal block", "9 crystals", ST_HAND, "XXX/XXX/XXX", RK_ITEM, IT_CRYSTAL_BLOCK, 0, 1},
    {"Ruby block", "9 rubies", ST_HAND, "RRR/RRR/RRR", RK_ITEM, IT_RUBY_BLOCK, 0, 1},
    {"Copper ingots x9", "Back out of a copper block", ST_HAND, "c", RK_ITEM, IT_COPPER, 0, 9},
    {"Iron ingots x9", "Back out of an iron block", ST_HAND, "i", RK_ITEM, IT_IRON, 0, 9},
    {"Gold ingots x9", "Back out of a gold block", ST_HAND, "g", RK_ITEM, IT_GOLD, 0, 9},
    {"Crystals x9", "Back out of a crystal block", ST_HAND, "x", RK_ITEM, IT_CRYSTAL, 0, 9},
    {"Rubies x9", "Back out of a ruby block", ST_HAND, "r", RK_ITEM, IT_RUBY, 0, 9},
    {"Item frame", "Hang on a wall, RMB to show an item", ST_HAND, "KKK/KUK/KKK", RK_ITEM, PI_(P_FRAME), 0, 1},
    {"Item frame (plank back)", "Hang on a wall: show an item, or pin up a page or a book", ST_HAND, "KKK/KPK/KKK", RK_ITEM, PI_(P_FRAME), 0, 1},
    {"Painting canvas", "Hang on a wall: a random painting", ST_HAND, "UU/UU", RK_ITEM, PI_(P_CANVAS), 0, 1},
    {"Leather helmet", "+6 max HP (wear it)", ST_HAND, "UUU/U.U", RK_ITEM, ARMOR_ITEM(5, 0), 0, 1},
    {"Leather chestplate", "+12 max HP (wear it)", ST_HAND, "U.U/UUU/UUU", RK_ITEM, ARMOR_ITEM(5, 1), 0, 1},
    {"Leather leggings", "+8 max HP (wear it)", ST_HAND, "UUU/U.U/U.U", RK_ITEM, ARMOR_ITEM(5, 2), 0, 1},
    {"Leather boots", "+4 max HP (wear it)", ST_HAND, "U.U/U.U", RK_ITEM, ARMOR_ITEM(5, 3), 0, 1},
    {"Bucket", "Scoop up water (RMB)", ST_HAND, "I.I/.I.", RK_ITEM, IT_BUCKET, 0, 1},
    {"Chest", "Stores 50 stacks", ST_HAND, "PPP/P.P/PPP", RK_ITEM, PI_(P_CHEST), 0, 1},
    {"Plank slab x6", "Half block", ST_HAND, "PPP", RK_ITEM, PI_(P_PLANK_SLAB), 0, 6},
    {"Plank stairs x4", "", ST_HAND, "P../PP./PPP", RK_ITEM, PI_(P_PLANK_STAIRS), 0, 4},
    {"Cobblestone slab x6", "Half block", ST_HAND, "SSS", RK_ITEM, PI_(P_STONE_SLAB), 0, 6},
    {"Cobblestone stairs x4", "", ST_HAND, "S../SS./SSS", RK_ITEM, PI_(P_STONE_STAIRS), 0, 4},
    {"Brick slab x6", "Half block", ST_HAND, "BBB", RK_ITEM, PI_(P_BRICK_SLAB), 0, 6},
    {"Brick stairs x4", "", ST_HAND, "B../BB./BBB", RK_ITEM, PI_(P_BRICK_STAIRS), 0, 4},
    {"Wood door", "Two blocks tall, RMB / F", ST_HAND, "PP/PP/PP", RK_ITEM, PI_(P_WOOD_DOOR), 0, 1},
    {"Stone door", "Two blocks tall", ST_HAND, "BB/BB/BB", RK_ITEM, PI_(P_STONE_DOOR), 0, 1},
    {"Bed", "Sets your respawn point", ST_HAND, "EEE/PPP", RK_ITEM, PI_(P_BED), 0, 1},
    {"Furnace", "Smelts raw ore into ingots (RMB it)", ST_HAND, "SSS/S.S/SSS", RK_ITEM, PI_(P_FURNACE), 0, 1},
    {"Study table", "Lay your notebook and a sample on it and study; copy notes onto pages, bind books", ST_HAND, "PP/KK", RK_ITEM, PI_(P_STUDY), 0, 1},
    {"Potter's bench", "Shape a pot from one clay (RMB it)", ST_HAND, "KS/PP", RK_ITEM, PI_(P_POTBENCH), 0, 1},
    {"Drying rack", "Holds three pots while they dry (keep it out of the rain)", ST_HAND, "KKK/K.K", RK_ITEM, PI_(P_RACK), 0, 1},
    {"Rough kiln", "Stone daubed with clay: fires pots with one log", ST_HAND, "aSa/S.S/SSS", RK_ITEM, PI_(P_KILN), 0, 1},
    {"Pot former", "A wooden form: shape three pots at once, once you know the method", ST_HAND, "P/K", RK_ITEM, IT_FORMER, 0, 1},
    {"Paper x3 (birch bark)", "Thin sheets peeled from birch logs", ST_HAND, "b/b", RK_ITEM, IT_PAPER, 0, 3},
    {"Paper x3 (reeds)", "Reeds pressed flat and dried", ST_HAND, "eee", RK_ITEM, IT_PAPER, 0, 3},
    {"Field notebook", "A blank notebook for your observations", ST_HAND, "pp/pK", RK_ITEM, ID_NEW_NOTEBOOK, 0, 1},
    {"Shears", "Collect grass, flowers, bushes and reeds", ST_HAND, "I./.I", RK_TOOL, T_SHEARS, 0},
    {"Forge", "Copper and iron gear are made next to it", ST_HAND, "SSS/C.C/SSS", RK_ITEM, PI_(P_FORGE), 0, 1},
    {"Arcane Anvil", "Crystal gear is made next to it", ST_FORGE, "III/.X./GGG", RK_ITEM, PI_(P_ANVIL), 2, 1},
    {"Wooden Axe", "11 dmg, chops faster", ST_HAND, "PP/PK/.K", RK_TOOL, T_WOOD_AXE, 0},
    {"Wooden Pick", "Digs stone faster (no ores)", ST_HAND, "PPP/.K./.K.", RK_TOOL, T_WOOD_PICK, 0},
    {"Wooden Sword", "16 dmg", ST_HAND, "P/P/K", RK_TOOL, T_WOOD_SWORD, 0},
    {"Stone Axe", "16 dmg, fast on wood", ST_HAND, "SS/SK/.K", RK_TOOL, T_STONE_AXE, 0},
    {"Stone Pick", "Mines copper ore", ST_HAND, "SSS/.K./.K.", RK_TOOL, T_STONE_PICK, 0},
    {"Gel helmet", "+4 max HP (wear it)", ST_HAND, "EEE/E.E", RK_ITEM, ARMOR_ITEM(1, 0), 0, 1},
    {"Gel chestplate", "+8 max HP (wear it)", ST_HAND, "E.E/EEE/EEE", RK_ITEM, ARMOR_ITEM(1, 1), 0, 1},
    {"Gel leggings", "+5 max HP (wear it)", ST_HAND, "EEE/E.E/E.E", RK_ITEM, ARMOR_ITEM(1, 2), 0, 1},
    {"Gel boots", "+3 max HP (wear it)", ST_HAND, "E.E/E.E", RK_ITEM, ARMOR_ITEM(1, 3), 0, 1},
    {"Torch belt", "Trinket: lights the area around you", ST_HAND, "UUU/O.O", RK_ITEM, ID_TRINKET + TR_TORCH, 0, 1},
    {"Leather Satchel", "Backpack 24 -> 32 slots", ST_HAND, "UUU/U.U/UUU", RK_PACK, HOTBAR + 32, 0},
    {"Copper Sword", "28 dmg", ST_FORGE, "C/C/K", RK_TOOL, T_COPPER_SWORD, 0},
    {"Copper Pick", "Mines iron ore", ST_FORGE, "CCC/.K./.K.", RK_TOOL, T_COPPER_PICK, 0},
    {"Copper helmet", "+9 max HP (wear it)", ST_FORGE, "CCC/C.C", RK_ITEM, ARMOR_ITEM(2, 0), 0, 1},
    {"Copper chestplate", "+18 max HP (wear it)", ST_FORGE, "C.C/CCC/CCC", RK_ITEM, ARMOR_ITEM(2, 1), 0, 1},
    {"Copper leggings", "+11 max HP (wear it)", ST_FORGE, "CCC/C.C/C.C", RK_ITEM, ARMOR_ITEM(2, 2), 0, 1},
    {"Copper boots", "+7 max HP (wear it)", ST_FORGE, "C.C/C.C", RK_ITEM, ARMOR_ITEM(2, 3), 0, 1},
    {"Sprint Boots", "Trinket: +25% move speed", ST_FORGE, "C.C/U.U", RK_ITEM, ID_TRINKET + TR_SPRINT, 0, 1},
    {"Iron Blade", "44 dmg", ST_FORGE, "I/I/K", RK_TOOL, T_IRON_BLADE, 1},
    {"Iron Drill", "Mines gold and crystal ore", ST_FORGE, "III/.I./.C.", RK_TOOL, T_IRON_DRILL, 1},
    {"Spark Blaster", "Ranged 18 dmg", ST_FORGE, "III/CE./C..", RK_TOOL, T_SPARK_BLASTER, 1},
    {"Iron helmet", "+16 max HP (wear it)", ST_FORGE, "III/I.I", RK_ITEM, ARMOR_ITEM(3, 0), 1, 1},
    {"Iron chestplate", "+32 max HP (wear it)", ST_FORGE, "I.I/III/III", RK_ITEM, ARMOR_ITEM(3, 1), 1, 1},
    {"Iron leggings", "+20 max HP (wear it)", ST_FORGE, "III/I.I/I.I", RK_ITEM, ARMOR_ITEM(3, 2), 1, 1},
    {"Iron boots", "+12 max HP (wear it)", ST_FORGE, "I.I/I.I", RK_ITEM, ARMOR_ITEM(3, 3), 1, 1},
    {"Magnet charm", "Trinket: pulls items from far away", ST_FORGE, "I.I/I.I/.G.", RK_ITEM, ID_TRINKET + TR_MAGNET, 1, 1},
    {"Regen charm", "Trinket: heal faster and sooner", ST_FORGE, "YYY/YGY/YYY", RK_ITEM, ID_TRINKET + TR_REGEN, 1, 1},
    {"Jump Boots", "Trinket: double jump", ST_FORGE, "I.I/U.U", RK_ITEM, ID_TRINKET + TR_JUMP, 1, 1},
    {"Explorer's Pack", "Backpack 32 -> 40 slots", ST_FORGE, "ICI/U.U/ICI", RK_PACK, HOTBAR + 40, 1},
    {"Crystal Drill", "Mines ruby ore", ST_ANVIL, "XXX/.K./.K.", RK_TOOL, T_CRYSTAL_DRILL, 2},
    {"Prism Lance", "Ranged 46 dmg, pierces", ST_ANVIL, ".R./XRX/.G.", RK_TOOL, T_PRISM_LANCE, 2},
    {"Crystal helmet", "+26 max HP (wear it)", ST_ANVIL, "XXX/X.X", RK_ITEM, ARMOR_ITEM(4, 0), 2, 1},
    {"Crystal chestplate", "+52 max HP (wear it)", ST_ANVIL, "X.X/XXX/XXX", RK_ITEM, ARMOR_ITEM(4, 1), 2, 1},
    {"Crystal leggings", "+32 max HP (wear it)", ST_ANVIL, "XXX/X.X/X.X", RK_ITEM, ARMOR_ITEM(4, 2), 2, 1},
    {"Crystal boots", "+20 max HP (wear it)", ST_ANVIL, "X.X/X.X", RK_ITEM, ARMOR_ITEM(4, 3), 2, 1},
    {"Dash Boots", "Trinket: Q to dash", ST_ANVIL, "X.X/U.U", RK_ITEM, ID_TRINKET + TR_DASH, 2, 1},
};
const int RECIPE_COUNT = sizeof(RECIPES) / sizeof(RECIPES[0]);

static int letterItem(char c) {
    switch (c) {
    case 'L': return IT_WOOD; case 'P': return IT_PLANKS; case 'S': return IT_COBBLE; case 'T': return IT_STONE; case 'B': return IT_BRICKS; case 'K': return IT_STICK; case 'O': return ID_PIECE + P_TORCH; case 'W': return IT_GLASS; case 'N': return IT_BONE; case 'J': return IT_BONE_BLOCK; case 'U': return IT_LEATHER; case 'Z': return ID_PIECE + P_TABLE; case 'Q': return IT_WHEAT; case 'F': return ID_TOOL + T_ROD; case 'V': return IT_SULFUR; case 'M': return IT_GRAVEL; case 'f': return IT_FLINT;
    case 'c': return IT_COPPER_BLOCK; case 'i': return IT_IRON_BLOCK; case 'g': return IT_GOLD_BLOCK; case 'x': return IT_CRYSTAL_BLOCK; case 'r': return IT_RUBY_BLOCK; case 'H': return ID_PIECE + P_CHEST;
    case 'a': return IT_CLAY; case 'b': return IT_BIRCH_LOG; case 'e': return ID_PLANT + 8; case 'p': return IT_PAPER;
    case 'C': return IT_COPPER; case 'I': return IT_IRON; case 'G': return IT_GOLD; case 'X': return IT_CRYSTAL;
    case 'R': return IT_RUBY; case 'E': return IT_GEL; case 'Y': return IT_BERRY; case 'D': return IT_DIRT; case 'A': return IT_SAND;
    default: return -1;
    }
}
// Parse every pattern into cells and an ingredient total once at start-up.
static struct RecipeInit {
    RecipeInit() {
        for (auto& r : RECIPES) {
            r.pw = r.ph = 0;
            int row = 0, col = 0;
            for (int i = 0; i < 9; i++) r.cells[i] = -1;
            for (const char* p = r.pat; *p; p++) {
                if (*p == '/') { row++; col = 0; continue; }
                if (row < 3 && col < 3) {
                    r.cells[row * 3 + col] = letterItem(*p);
                    int it = letterItem(*p);
                    if (it >= 0 && it < IT_COUNT) r.cost[it]++;
                }
                col++;
                r.pw = std::max(r.pw, col);
            }
            r.ph = row + 1;
        }
    }
} g_recipeInit;

// Recipe whose shape matches the items in an n x n grid (-1 none).
int matchRecipe(const std::vector<Slot>& grid, int n) {
    int x0 = 9, y0 = 9, x1 = -1, y1 = -1;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
            if (grid[y * n + x].item >= 0) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); }
    if (x1 < 0) return -1;
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    for (int i = 0; i < RECIPE_COUNT; i++) {
        const Recipe& r = RECIPES[i];
        if (r.pw != w || r.ph != h) continue;
        for (int mirror = 0; mirror < 2; mirror++) {
            bool ok = true;
            for (int y = 0; y < h && ok; y++)
                for (int x = 0; x < w && ok; x++) {
                    int want = r.cells[y * 3 + (mirror ? w - 1 - x : x)], have = grid[(y0 + y) * n + x0 + x].item;
                    ok = have == want || (want == IT_WOOD && isLogItem(have));  // any kind of log counts as a log
                }
            if (ok) return i;
        }
    }
    return -1;
}
// Why a matched recipe can't be taken right now ("" when it can).
const char* recipeBlocked(int i) {
    const Recipe& r = RECIPES[i];
    if (!recipeUnlocked(i)) return r.req == 1 ? "Requires the Warden Core" : "Requires the Colossus Heart";
    if (recipeOwned(i)) return "Already have this (or better)";
    if (!nearStation(r.station)) return r.station == ST_FORGE ? "Stand next to a Forge" : "Stand next to an Arcane Anvil";
    return "";
}
// Take one craft out of the grid. toCursor: stackable items go onto the mouse cursor stack.
bool craftFromGrid(std::vector<Slot>& grid, int n, bool toCursor) {
    int i = matchRecipe(grid, n);
    if (i < 0 || *recipeBlocked(i)) return false;
    const Recipe& r = RECIPES[i];
    if (r.kind == RK_ITEM) {
        int out = r.value;
        if (out == ID_NEW_NOTEBOOK) {  // every notebook is its own document
            if (toCursor && cursorSlot.item >= 0) return false;
            out = newNotebookItem();
        }
        if (toCursor) {
            if (cursorSlot.item >= 0 && (cursorSlot.item != out || cursorSlot.count + r.count > stackMax(out))) return false;
            cursorSlot.item = (int16_t)out;
            cursorSlot.count = (int16_t)(cursorSlot.count + r.count);
        } else {
            int left = packAdd(out, r.count);
            if (left > 0) { dropItem(P.pos, out, left); }
        }
    }
    for (int k = 0; k < n * n; k++)
        if (grid[k].item >= 0 && --grid[k].count <= 0) grid[k] = Slot{};
    switch (r.kind) {
    case RK_TOOL: giveTool(r.value); break;
    case RK_ARMOR: G.armor = r.value; P.hp = P.maxHp(); break;
    case RK_SPRINT: G.sprintBoots = true; break;
    case RK_JUMP: G.jumpBoots = true; break;
    case RK_DASH: G.dashBoots = true; break;
    case RK_PACK: setPackSize(r.value); break;
    default: break;
    }
    if (r.kind != RK_ITEM) msg(std::string("Crafted ") + r.name + "!", {1, 0.9f, 0.5f});
    syncInv();
    audio::play(SFX_PICKUP, 0.8f, 0.85f);
    return true;
}

void craft(int i) {
    const Recipe& r = RECIPES[i];
    if (recipeOwned(i)) { msg("Already have that."); return; }
    if (!recipeUnlocked(i)) { msg(r.req == 1 ? "Requires the Warden Core." : "Requires the Colossus Heart.", {1, 0.6f, 0.4f}); return; }
    if (!nearStation(r.station)) { msg(r.station == ST_WORKBENCH ? "Stand near a Workbench." : r.station == ST_FORGE ? "Stand near a Forge." : "Stand near an Arcane Anvil.", {1, 0.6f, 0.4f}); return; }
    if (!canAfford(r.cost)) { msg("Not enough materials.", {1, 0.6f, 0.4f}); audio::play(SFX_UI, 0.5f, 0.6f); return; }
    pay(r.cost);
    switch (r.kind) {
    case RK_TOOL: giveTool(r.value); break;
    case RK_ARMOR: G.armor = r.value; P.hp = P.maxHp(); break;
    case RK_SPRINT: G.sprintBoots = true; break;
    case RK_JUMP: G.jumpBoots = true; break;
    case RK_DASH: G.dashBoots = true; break;
    case RK_PACK: setPackSize(r.value); break;
    case RK_ITEM: giveOrDrop(r.value, r.count, P.pos); break;
    default: break;
    }
    msg(std::string("Crafted ") + r.name + "!", {1, 0.9f, 0.5f});
    audio::play(SFX_PICKUP, 0.9f, 0.8f);
    audio::play(SFX_HARVEST_ORE, 0.6f, 0.7f);
}

// ---------------- placing and mining ----------------
// Index of the piece occupying a block cell (doors fill two cells), or -1.
// Cell -> piece index, rebuilt once per frame (or as soon as pieces are added/removed), so neighbour lookups
// (fences, wires, pipes, placement checks) don't scan every piece in the base.
static std::unordered_map<int64_t, int> g_cellIndex;
static size_t g_cellIndexSize = (size_t)-1;
static const Piece* g_cellIndexData = nullptr;
static double g_cellIndexTime = -1;
static int64_t cellKey3(int x, int y, int z) { return ((int64_t)(x & 0xfffff) << 40) ^ ((int64_t)(y & 0xfffff) << 20) ^ (int64_t)(z & 0xfffff); }
static void ensureCellIndex() {
    if (pieces.size() == g_cellIndexSize && pieces.data() == g_cellIndexData && gtime == g_cellIndexTime) return;
    g_cellIndex.clear();
    for (size_t i = 0; i < pieces.size(); i++) {
        const Piece& p = pieces[i];
        PieceShape sh = PIECES[p.def].shape;
        g_cellIndex[cellKey3(p.x, p.y, p.z)] = (int)i;
        if (sh == SH_DOOR) g_cellIndex[cellKey3(p.x, p.y + 1, p.z)] = (int)i;  // doors are two tall
        if (sh == SH_BED) { int hx, hz; bedHead(p.rot, hx, hz); g_cellIndex[cellKey3(p.x + hx, p.y, p.z + hz)] = (int)i; }  // beds two long
    }
    g_cellIndexSize = pieces.size();
    g_cellIndexData = pieces.data();
    g_cellIndexTime = gtime;
}
static int pieceAt(int x, int y, int z) {
    ensureCellIndex();
    auto it = g_cellIndex.find(cellKey3(x, y, z));
    return it == g_cellIndex.end() ? -1 : it->second;
}
int pieceAtCell(int x, int y, int z) { return pieceAt(x, y, z); }
bool fenceConnects(const Piece& p, int dx, int dz) {
    int x = p.x + dx, z = p.z + dz;
    if (solidAt(x, p.y, z)) return true;
    int j = pieceAt(x, p.y, z);
    return j >= 0 && PIECES[pieces[j].def].shape == PIECES[p.def].shape;
}
static int layerOf(const Piece& p) { (void)p; return 5; }  // legacy saves: one piece per cell

struct Aim {
    bool hit = false, piece = false;
    int pidx = -1;         // piece index (piece hits), -1 for ruin/arena geometry
    int cell[3] = {0, 0, 0}, n[3] = {0, 1, 0};
    v3 p{0, 0, 0}, nrm{0, 1, 0};
    float t = 0;
};
static Aim aimAt(float maxT) {
    Aim a;
    float tb;
    v3 nb{0, 1, 0};
    int pidx = -1;
    bool hitBox = rayBoxes(eye, camF, maxT, tb, nb, &pidx);
    int hb[3], hn[3] = {0, 1, 0};
    float tt = raycastBlocks(eye, camF, maxT, hb, hn);
    if (hitBox && (tt < 0 || tb <= tt)) {
        a.hit = true;
        a.piece = true;
        a.pidx = pidx;
        a.t = tb;
        a.p = eye + camF * tb;
        a.nrm = nb;
        v3 in = a.p - nb * 0.05f;
        a.cell[0] = vfloor(in.x); a.cell[1] = vfloor(in.y); a.cell[2] = vfloor(in.z);
        a.n[0] = (int)std::lround(nb.x); a.n[1] = (int)std::lround(nb.y); a.n[2] = (int)std::lround(nb.z);
    } else if (tt >= 0) {
        a.hit = true;
        a.t = tt;
        a.p = eye + camF * tt;
        for (int k = 0; k < 3; k++) { a.cell[k] = hb[k]; a.n[k] = hn[k]; }
        a.nrm = {(float)hn[0], (float)hn[1], (float)hn[2]};
    }
    return a;
}

// Plant (grass, flower, bush, reed, pebble) under the crosshair, nearer than maxT.
static Decor* aimDecor(float maxT, float& tOut, Box* boxOut) {
    Decor* best = nullptr;
    tOut = maxT;
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            Chunk* c = W.chunkAt(eye.x + dx * CHUNK_SIZE, eye.z + dz * CHUNK_SIZE);
            if (!c) continue;
            for (auto& d : c->decor) {
                if (std::fabs(d.pos.x - eye.x) > maxT + 2 || std::fabs(d.pos.z - eye.z) > maxT + 2) continue;
                float hgt = d.type == DEC_PEBBLE ? 0.4f : d.type == DEC_REED ? 2.0f : 1.4f;
                Box b{d.pos + v3{-0.55f, 0, -0.55f}, d.pos + v3{0.55f, hgt, 0.55f}};
                float t;
                v3 n;
                if (rayBox(eye, camF, b, t, n) && t < tOut) { tOut = t; best = &d; if (boxOut) *boxOut = b; }
            }
        }
    return best;
}
static void removeDecor(Decor* d) {
    W.removedDecor.insert(gridKey(vfloor(d->pos.x), vfloor(d->pos.z)));
    W.placedDecor.erase(gridKey(vfloor(d->pos.x), vfloor(d->pos.z)));
    Chunk* c = W.chunkAt(d->pos.x, d->pos.z);
    if (!c) return;
    for (size_t i = 0; i < c->decor.size(); i++)
        if (&c->decor[i] == d) { c->decor.erase(c->decor.begin() + i); return; }
}
// Water and pieces. Full-cube pieces keep water out; partial ones (slabs, stairs, doors, ladders, fences,
// chests, beds...) can sit in water; thin ones (torches, saplings, wire) and plants are washed away by it.
static bool fullCubeShape(PieceShape s) {
    switch (s) {
    case SH_BLOCK: case SH_VOXEL: case SH_TABLE: case SH_FURNACE: case SH_GENERATOR: case SH_SOLAR: case SH_MINER:
    case SH_PLACER: case SH_HOPPER: case SH_QUARRY: case SH_SORTER: case SH_CRAFTER: case SH_BATTERY: case SH_ELAMP: case SH_CRATE: case SH_TERMINAL: case SH_EXPORTER: case SH_HARVESTER: case SH_FISHER: case SH_BUILDER: case SH_CONSTRUCTOR: case SH_COLLECTOR: case SH_CLEARER: case SH_KILN: return true;
    default: return false;
    }
}
static bool washableShape(PieceShape s) { return s == SH_TORCH || s == SH_SAPLING || s == SH_WIRE || s == SH_CROP; }
bool pieceBlocksWater(int x, int y, int z) {
    int i = pieceAt(x, y, z);
    return i >= 0 && fullCubeShape(PIECES[pieces[i].def].shape);
}
bool washablePieceItem(int item) { return isPieceItem(item) && washableShape(PIECES[item - ID_PIECE].shape); }
// Water just entered this cell: plants and thin pieces in it break and drop.
void waterWashes(int x, int y, int z) {
    Chunk* c = W.chunkAt((x + 0.5f) * VOX, (z + 0.5f) * VOX);
    if (c)
        for (size_t i = 0; i < c->decor.size(); i++) {
            Decor& d = c->decor[i];
            if (vfloor(d.pos.x) != x || vfloor(d.pos.z) != z || vfloor(d.pos.y + 0.1f) != y) continue;
            if (d.type != DEC_GRASS && d.type != DEC_PEBBLE) dropItem(d.pos + v3{0, 0.5f, 0}, ID_PLANT + decorTile(d) - TL_TALLGRASS, 1);
            removeDecor(&d);
            break;
        }
    int pi = pieceAt(x, y, z);
    if (pi >= 0 && washableShape(PIECES[pieces[pi].def].shape)) {
        Piece pc = pieces[pi];
        if (PIECES[pc.def].shape == SH_SAPLING) saplingAge.erase(chestKey(pc));
        pieces.erase(pieces.begin() + pi);
        if (PIECES[pc.def].shape == SH_CROP) { saplingAge.erase(chestKey(pc)); dropItem(pieceCenter(pc), IT_WHEAT_SEEDS, 1); }
        else dropItem(pieceCenter(pc), PIECES[pc.def].shape == SH_SAPLING ? ID_SAPLING + (pc.rot & 3) : ID_PIECE + pc.def, 1);
    }
}
// The clearing machine takes a plant off a cell; returns the plant's item (grass and pebbles: -1, nothing kept).
int clearDecorAt(int x, int y, int z) {
    Chunk* c = W.chunkAt((x + 0.5f) * VOX, (z + 0.5f) * VOX);
    if (!c) return -2;
    for (size_t i = 0; i < c->decor.size(); i++) {
        Decor& d = c->decor[i];
        if (vfloor(d.pos.x) != x || vfloor(d.pos.z) != z || vfloor(d.pos.y + 0.1f) != y) continue;
        int item = d.type != DEC_GRASS && d.type != DEC_PEBBLE ? ID_PLANT + decorTile(d) - TL_TALLGRASS : -1;
        removeDecor(&d);
        return item;
    }
    return -2;  // nothing there
}
// A block changed: a plant standing on it (when it's gone) pops off and drops, instead of sinking to the new ground.
void decorSupportChanged(int bx, int by, int bz) {
    if (solidAt(bx, by, bz)) return;
    Chunk* c = W.chunkAt((bx + 0.5f) * VOX, (bz + 0.5f) * VOX);
    if (!c) return;
    for (size_t i = 0; i < c->decor.size(); i++) {
        Decor& d = c->decor[i];
        if (vfloor(d.pos.x) != bx || vfloor(d.pos.z) != bz || vfloor(d.pos.y + 0.1f) != by + 1) continue;
        if (d.type != DEC_GRASS && d.type != DEC_PEBBLE) dropItem(d.pos + v3{0, 0.5f, 0}, ID_PLANT + decorTile(d) - TL_TALLGRASS, 1);  // grass just breaks
        burst(d.pos + v3{0, 0.4f, 0}, d.col, 6, 2, 0.06f, 0.5f, true, 0.0f);
        removeDecor(&d);
        return;
    }
}
static void removeDecorAt(int bx, int by, int bz) {
    Chunk* c = W.chunkAt((bx + 0.5f) * VOX, (bz + 0.5f) * VOX);
    if (!c) return;
    for (size_t i = 0; i < c->decor.size(); i++)
        if (vfloor(c->decor[i].pos.x) == bx && vfloor(c->decor[i].pos.z) == bz && vfloor(c->decor[i].pos.y + 0.1f) == by) { removeDecor(&c->decor[i]); return; }
}
// Boxes of the block or piece under the crosshair (for the selection outline).
bool aimedOutline(std::vector<Box>& out) {
    Aim a = aimAt(REACH);
    float td;
    Box db;
    if (aimDecor(a.hit ? a.t : REACH, td, &db)) { out.push_back(db); return true; }
    if (!a.hit) return false;
    if (a.piece) {
        if (a.pidx < 0) return false;
        pieceBoxes(pieces[a.pidx], out);
        return !out.empty();
    }
    v3 o{a.cell[0] * VOX, a.cell[1] * VOX, a.cell[2] * VOX};
    out.push_back({o, o + v3{VOX, VOX, VOX}});
    return true;
}
std::vector<FallingTree> fallingTrees;
m4 rotAxis(v3 k, float a) {
    float c = std::cos(a), s = std::sin(a), t = 1 - c;
    m4 r = m4::identity();
    // column-major rotation matrix about unit axis k
    r.m[0] = t * k.x * k.x + c;       r.m[1] = t * k.x * k.y + s * k.z; r.m[2] = t * k.x * k.z - s * k.y;
    r.m[4] = t * k.x * k.y - s * k.z; r.m[5] = t * k.y * k.y + c;       r.m[6] = t * k.y * k.z + s * k.x;
    r.m[8] = t * k.x * k.z + s * k.y; r.m[9] = t * k.y * k.z - s * k.x; r.m[10] = t * k.z * k.z + c;
    return r;
}
void updateFallingTrees(float dt) {
    for (auto& ft : fallingTrees) {
        ft.angV += dt * (1.2f + 6.0f * std::sin(ft.ang));  // slow start, then gravity takes over
        ft.ang += ft.angV * dt;
        if (ft.ang < PI * 0.5f) continue;
        // Hit the ground: every log becomes a Wood drop, leaves scatter (and sometimes leave a berry).
        m4 Rm = rotAxis(ft.axis, PI * 0.5f);
        for (auto& b : ft.blocks) {
            const float* m = Rm.m;
            v3 r = b.rel;
            v3 p = ft.pivot + v3{m[0] * r.x + m[4] * r.y + m[8] * r.z, m[1] * r.x + m[5] * r.y + m[9] * r.z, m[2] * r.x + m[6] * r.y + m[10] * r.z};
            p.y = std::max(p.y, terrainHeight(p.x, p.z) + 0.5f);
            if (isLogBlock(b.t)) dropItem(p - v3{0, 0.8f, 0}, blockItem(b.t), 1);  // keeps the tree's wood type
            else {
                if (rng.f() < 0.35f) burst(p, blockDustColor(b.t), 3, 3, 0.1f, 0.8f, true, 0.0f);
                if (rng.f() < 0.03f) dropItem(p - v3{0, 0.8f, 0}, IT_BERRY, 1);
                int sap = b.t == B_LEAVES ? 0 : b.t == B_BIRCH_LEAVES ? 1 : b.t == B_NEEDLES ? 2 : -1;
                if (sap >= 0 && rng.f() < 0.05f) dropItem(p - v3{0, 0.8f, 0}, ID_SAPLING + sap, 1);
            }
        }
        playAt(SFX_LAND, ft.pivot, 1.0f, 0.5f);
        playAt(SFX_BREAK, ft.pivot, 0.9f, 0.5f);
        shakeAmt = std::max(shakeAmt, 0.6f);
        ft.angV = -1;  // mark done
    }
    fallingTrees.erase(std::remove_if(fallingTrees.begin(), fallingTrees.end(), [](const FallingTree& f) { return f.angV < 0; }), fallingTrees.end());
}
bool fellTreeAt(int bx, int by, int bz) {
    std::vector<World::FelledBlock> fb;
    if (!W.fellTree(R, bx, by, bz, fb)) return false;
    FallingTree ft;
    ft.pivot = {(bx + 0.5f) * VOX, by * VOX, (bz + 0.5f) * VOX};
    v3 away{ft.pivot.x - P.pos.x, 0, ft.pivot.z - P.pos.z};
    away = len(away) > 0.01f ? norm(away) : v3{1, 0, 0};
    ft.axis = norm(cross(v3{0, 1, 0}, away));  // tips away from the player
    ft.angV = 0.15f;
    for (auto& b : fb) ft.blocks.push_back({v3{(b.x + 0.5f) * VOX, (b.y + 0.5f) * VOX, (b.z + 0.5f) * VOX} - ft.pivot, b.t});
    fallingTrees.push_back(ft);
    audio::play(SFX_HARVEST_WOOD, 0.9f, 0.55f);
    msg("Timber!", ITEM_COLORS[IT_WOOD]);
    return true;
}
static void spillChest(const Piece& pc) {
    auto it = chests.find(chestKey(pc));
    if (it == chests.end()) return;
    for (auto& sl : it->second) if (sl.item >= 0) dropItem(pieceCenter(pc), sl.item, sl.count);
    chests.erase(it);
}

// A piece destroyed by fire or a blast: containers spill; burnt ones leave ash, blasted ones sometimes drop.
void burnPiece(int idx, bool ash) {
    if (idx < 0 || idx >= (int)pieces.size()) return;
    const Piece pc = pieces[idx];
    PieceShape sh = PIECES[pc.def].shape;
    if (sh == SH_CHEST || sh == SH_FRAME || sh == SH_STUDY || sh == SH_PILE || machineSlots(sh)) spillChest(pc);
    potteryPieceGone(pc);
    if (sh == SH_SAPLING || sh == SH_CROP) saplingAge.erase(chestKey(pc));
    pieces.erase(pieces.begin() + idx);
    if (ash) dropItem(pieceCenter(pc), IT_ASH, 1);
    else if (rng.f() < 0.5f) dropItem(pieceCenter(pc), sh == SH_SAPLING ? ID_SAPLING + (pc.rot & 3) : sh == SH_CROP ? IT_WHEAT_SEEDS : ID_PIECE + pc.def, 1);
}
void updateBuild(float dt, bool place) {
    static float placeCd = 0;
    placeCd -= dt;
    ghostValid = ghostShow = ghostVoxel = false;
    int held = heldItem();
    uint8_t vox = held >= 0 && held < IT_COUNT ? itemBlock(held) : (uint8_t)B_AIR;
    bool isPiece = isPieceItem(held) && held - ID_PIECE < PIECE_COUNT;
    bool plant = isPlantItem(held) || isSaplingItem(held) || held == IT_WHEAT_SEEDS;
    if (vox == B_AIR && !isPiece && !plant) return;
    Aim a = aimAt(REACH);
    if (!a.hit) return;
    if (plant) {  // plants go on top of a grass, dirt or sand block
        if (a.piece || a.n[1] != 1) return;
        int x = a.cell[0], y = a.cell[1] + 1, z = a.cell[2];
        uint8_t below = blockAt(x, y - 1, z);
        bool ok = (below == B_GRASS || below == B_DIRT || below == B_SAND || below == B_REDSAND) && !solidAt(x, y, z) && pieceAt(x, y, z) < 0;
        Chunk* ch = W.chunkAt((x + 0.5f) * VOX, (z + 0.5f) * VOX);
        if (ch) for (auto& d : ch->decor) if (vfloor(d.pos.x) == x && vfloor(d.pos.z) == z) ok = false;
        ghost.x = x; ghost.y = y; ghost.z = z;
        ghostShow = ghostVoxel = true;
        ghostValid = ok && ch;
        if (!place || placeCd > 0 || !ghostValid) return;
        placeCd = 0.22f;
        static const int TYPES[PLANT_KINDS] = {DEC_GRASS, DEC_FLOWER, DEC_FLOWER, DEC_FLOWER, DEC_FLOWER, DEC_FLOWER, DEC_FLOWER, DEC_SHRUB, DEC_REED};
        static const v3 COLS[PLANT_KINDS] = {{0.35f, 0.5f, 0.15f}, {1.0f, 0.95f, 0.3f}, {0.95f, 0.3f, 0.35f}, {0.7f, 0.45f, 1.0f}, {1.0f, 1.0f, 1.0f},
                                             {1.0f, 0.55f, 0.15f}, {0.4f, 0.6f, 1.0f}, {0.2f, 0.38f, 0.14f}, {0.35f, 0.45f, 0.18f}};
        if (held == IT_WHEAT_SEEDS) {  // seeds: till the block (grass turns to dirt) and plant a growing crop
            if (below != B_GRASS && below != B_DIRT) return;
            if (below == B_GRASS) W.setBlock(R, x, y - 1, z, B_DIRT);
            Piece cp{};
            cp.x = x; cp.y = y; cp.z = z;
            cp.def = P_CROP;
            cp.rot = 0;
            pieces.push_back(cp);
            saplingAge[chestKey(cp)] = 0;
            takeHeld(1);
            audio::play(SFX_STEP, 0.5f, 1.4f);
            return;
        }
        if (isSaplingItem(held)) {  // a sapling becomes a growing piece
            Piece sp{};
            sp.x = x; sp.y = y; sp.z = z;
            sp.def = P_SAPLING;
            sp.rot = (uint8_t)(held - ID_SAPLING);
            pieces.push_back(sp);
            saplingAge[chestKey(sp)] = 0;
            takeHeld(1);
            audio::play(SFX_STEP, 0.5f, 1.3f);
            return;
        }
        int k = held - ID_PLANT;
        Decor d{};
        d.pos = {(x + 0.5f) * VOX, y * VOX, (z + 0.5f) * VOX};
        d.col = COLS[k];
        d.scale = 1;
        d.type = (uint8_t)TYPES[k];
        ch->decor.push_back(d);
        W.removedDecor.erase(gridKey(x, z));
        W.placedDecor[gridKey(x, z)] = d;
        takeHeld(1);
        audio::play(SFX_STEP, 0.5f, 1.4f);
        return;
    }
    // The cell in front of the face we hit.
    int c[3];
    if (a.piece) {
        v3 q = a.p + a.nrm * 0.3f;
        c[0] = vfloor(q.x); c[1] = vfloor(q.y); c[2] = vfloor(q.z);
    } else
        for (int k = 0; k < 3; k++) c[k] = a.cell[k] + a.n[k];
    Piece g{};
    g.x = c[0]; g.y = c[1]; g.z = c[2];
    float yaw = std::atan2(camF.x, -camF.z);
    int q = ((int)std::floor((yaw + PI / 4) / (PI / 2)) % 4 + 4) % 4;  // 0 north(-z),1 east,2 south,3 west
    g.rot = (uint8_t)q;
    const PieceDef* def = isPiece ? &PIECES[held - ID_PIECE] : nullptr;
    if (def) {
        g.def = (uint8_t)(held - ID_PIECE);
        if (def->shape == SH_SLAB) {
            // Upper slab when placed against a ceiling or the top half of a side face.
            float fy = a.p.y / CELL - std::floor(a.p.y / CELL);
            bool upper = a.nrm.y < -0.5f || (std::fabs(a.nrm.y) < 0.5f && fy > 0.5f);
            g.rot = upper ? 4 : 0;
        }
        if (def->shape == SH_CHEST || def->shape == SH_FURNACE || isFurniture(g.def)) g.rot = (uint8_t)((q + 2) & 3);  // face the player
        if (def->shape == SH_MINER || def->shape == SH_PLACER || def->shape == SH_HOPPER || def->shape == SH_CRAFTER) g.rot = (uint8_t)q;  // work side points where you look
    }
    bool mountOk = true;
    if (def && (def->shape == SH_TORCH || def->shape == SH_LADDER || def->shape == SH_FRAME || def->shape == SH_CANVAS)) {
        int ni = -1;
        for (int k = 0; k < 4; k++) { v3 w = wallNormal(k); if ((int)w.x == a.n[0] && (int)w.z == a.n[2] && a.n[1] == 0) ni = k; }
        if (ni >= 0) g.rot = (uint8_t)ni;                                  // on the wall we aimed at
        else if (def->shape == SH_TORCH && a.n[1] == 1) g.rot = 4;        // standing on a floor (frames and canvases need a wall)
        else mountOk = false;                                              // ladders need a wall; torches can't hang from ceilings
        if (a.piece) mountOk = false;                                      // only on real blocks
    }
    ghost = g;
    ghostShow = true;
    ghostVoxel = vox != B_AIR;
    bool occupied = solidAt(c[0], c[1], c[2]) || pieceAt(c[0], c[1], c[2]) >= 0;
    if (isPieceItem(heldItem()) && washablePieceItem(heldItem()) && liquidAt(c[0], c[1], c[2]) > 0) occupied = true;  // torches etc. can't go in water
    if (def && def->shape == SH_DOOR) occupied = occupied || solidAt(c[0], c[1] + 1, c[2]) || pieceAt(c[0], c[1] + 1, c[2]) >= 0;
    if (def && def->shape == SH_BED) {  // the head cell must be free and have floor under it
        int hx, hz;
        bedHead(g.rot, hx, hz);
        occupied = occupied || solidAt(c[0] + hx, c[1], c[2] + hz) || pieceAt(c[0] + hx, c[1], c[2] + hz) >= 0 || !solidAt(c[0] + hx, c[1] - 1, c[2] + hz);
    }
    std::vector<Box> bx;
    if (ghostVoxel) bx.push_back({v3{c[0] * VOX, c[1] * VOX, c[2] * VOX}, v3{(c[0] + 1) * VOX, (c[1] + 1) * VOX, (c[2] + 1) * VOX}});
    else pieceBoxes(g, bx);
    bool blocksPlayer = false;
    Box pb{P.pos + v3{-PLAYER_R, 0.05f, -PLAYER_R}, P.pos + v3{PLAYER_R, PLAYER_H, PLAYER_R}};
    for (auto& b : bx)
        if (b.mn.x < pb.mx.x && b.mx.x > pb.mn.x && b.mn.y < pb.mx.y && b.mx.y > pb.mn.y && b.mn.z < pb.mx.z && b.mx.z > pb.mn.z) blocksPlayer = true;
    bool reqOk = !def || def->req == 0 || (def->req == 2 && G.colossusHeart);
    if (def && (def->shape == SH_TORCH || def->shape == SH_LADDER || def->shape == SH_FRAME || def->shape == SH_CANVAS)) blocksPlayer = false;
    ghostValid = !occupied && !blocksPlayer && reqOk && mountOk;
    if (!place || placeCd > 0) return;
    placeCd = 0.22f;
    if (!reqOk) { msg("Requires the Colossus Heart.", {1, 0.6f, 0.4f}); return; }
    if (!ghostValid) return;
    takeHeld(1);
    removeDecorAt(c[0], c[1], c[2]);  // placing replaces grass/flowers in that cell
    if (def && def->shape == SH_BED) { int hx, hz; bedHead(g.rot, hx, hz); removeDecorAt(c[0] + hx, c[1], c[2] + hz); }
    if (ghostVoxel) {
        W.setBlock(R, c[0], c[1], c[2], vox);
        bool hardB = vox == B_STONE || vox == B_BRICKS || vox == B_COBBLE || vox == B_SMOOTH_STONE || vox == B_RED_BRICKS || isOre(vox) || (vox >= B_COPPER_BLOCK && vox <= B_RUBY_BLOCK) || vox == B_BONE;
        bool woodB = isLogBlock(vox) || vox == B_PLANKS || vox == B_CACTUS;
        float pitch = vox == B_GLASS ? 1.6f : hardB ? 1.15f : woodB ? 0.9f : 0.7f;  // soft blocks (dirt, sand, leaves) knock low
        audio::play(SFX_PLACE, 0.9f, pitch * rng.range(0.95f, 1.05f));
        return;
    }
    pieces.push_back(g);
    if (def->shape == SH_BED) {
        spawnPoint = pieceOrigin(g) + v3{1.0f, 0.6f, 1.0f};
        hasBedSpawn = true;
        msg("Respawn point set at your bed.", {0.7f, 0.9f, 1});
    }
    if (def->shape == SH_CHEST) chests[chestKey(g)] = std::vector<Slot>(CHEST_SLOTS);
    if (def->shape == SH_FURNACE) furnaces[chestKey(g)] = FurnaceState{};
    if (machineSlots(def->shape)) chests[chestKey(g)] = std::vector<Slot>(machineSlots(def->shape));

    if (def->shape == SH_CAMPFIRE) msg("The fire keeps wild creatures away.", {1, 0.75f, 0.4f});
    audio::play(SFX_PLACE, 0.9f, (def->tile == TL_STONE || def->tile == TL_BRICKS ? 1.15f : 0.9f) * rng.range(0.95f, 1.05f));
}

// Middle click (pick block): find the item for what you're looking at. If it's on the hotbar, select that slot;
// if it's in the backpack, swap it onto the hotbar (an empty slot first, else one not holding a tool) and select it.
void pickAimed() {
    Aim a = aimAt(REACH);
    int item = -1;
    float td;
    Decor* d = aimDecor(REACH, td, nullptr);
    if (d && (!a.hit || td < a.t) && d->type != DEC_PEBBLE) item = ID_PLANT + decorTile(*d) - TL_TALLGRASS;
    else if (a.hit && a.piece && a.pidx >= 0) {
        const Piece& pc = pieces[a.pidx];
        item = PIECES[pc.def].shape == SH_SAPLING ? ID_SAPLING + (pc.rot & 3) : PIECES[pc.def].shape == SH_CROP ? IT_WHEAT_SEEDS : ID_PIECE + pc.def;
    } else if (a.hit && !a.piece) item = blockItem(blockAt(a.cell[0], a.cell[1], a.cell[2]));
    if (item < 0) return;
    for (int i = 0; i < HOTBAR && i < (int)pack.size(); i++)
        if (pack[i].item == item) { if (slot != i) audio::play(SFX_UI, 0.4f, 1.2f); slot = i; return; }
    int from = -1;
    for (int i = HOTBAR; i < (int)pack.size(); i++)
        if (pack[i].item == item) { from = i; break; }
    if (from < 0) return;  // you don't have one
    int to = -1;
    for (int i = 0; i < HOTBAR && to < 0; i++) if (pack[i].item < 0) to = i;
    if (to < 0 && !isToolItem(pack[slot].item)) to = slot;
    for (int i = 0; i < HOTBAR && to < 0; i++) if (!isToolItem(pack[i].item)) to = i;
    if (to < 0) to = slot;
    std::swap(pack[from], pack[to]);
    slot = to;
    syncInv();
    audio::play(SFX_UI, 0.4f, 1.2f);
}

// Hold LMB on a block or placed piece to break it; it drops as an item.
bool mineAimed(float dt) {
    static int cur[4] = {0, -99999, 0, -1};
    static float prog = 0, tick = 0;
    static double lastT = -1;
    if (gtime - lastT > 0.25) prog = 0;  // let go: progress resets
    lastT = gtime;
    mineFrac = 0;
    Aim a = aimAt(REACH);
    {
        float td;
        if (Decor* d = aimDecor(a.hit ? a.t : REACH, td, nullptr)) {  // plants break instantly, like Minecraft
            v3 col = d->type == DEC_FLOWER ? d->col : d->col * 1.2f;
            burst(d->pos + v3{0, 0.6f, 0}, col, 10, 3, 0.08f, 0.5f, true, 0.0f);
            audio::play(SFX_STEP, 0.5f, 1.5f);
            if (curTool() == T_SHEARS && d->type != DEC_PEBBLE) dropItem(d->pos - v3{0, 0.6f, 0}, ID_PLANT + decorTile(*d) - TL_TALLGRASS, 1);  // shears keep the plant
            else if (d->type == DEC_GRASS && rng.f() < 0.15f) dropItem(d->pos - v3{0, 0.6f, 0}, IT_WHEAT_SEEDS, 1);  // wild grass hides a few seeds
            else if (d->type == DEC_SHRUB && rng.f() < 0.25f) dropItem(d->pos - v3{0, 0.6f, 0}, IT_BERRY, 1);
            removeDecor(d);
            prog = 0;
            return true;
        }
    }
    if (!a.hit || (a.piece && a.pidx < 0)) return false;  // ruins and arenas can't be mined
    int key[4] = {a.cell[0], a.cell[1], a.cell[2], a.piece ? a.pidx : -1};
    if (memcmp(key, cur, sizeof key)) { memcpy(cur, key, sizeof key); prog = 0; }
    const ToolDef& t = TOOLS[curTool()];
    uint8_t type = B_AIR;
    const PieceDef* pd = nullptr;
    float hard;
    bool stony;
    const char* name;
    if (a.piece) {
        pd = &PIECES[pieces[a.pidx].def];
        stony = pd->tile == TL_STONE || pd->tile == TL_BRICKS || pd->shape == SH_FORGE || pd->shape == SH_ANVIL || pd->shape == SH_KILN || pd == &PIECES[P_STONE_DOOR];
        hard = stony ? 1.4f : (pd->shape == SH_TORCH || pd->shape == SH_CROP || pd->shape == SH_SAPLING ? 0.05f : (pd->shape == SH_LADDER || pd->shape == SH_FRAME || pd->shape == SH_CANVAS) ? 0.3f : 0.8f);
        name = pd->name;
    } else {
        type = blockAt(a.cell[0], a.cell[1], a.cell[2]);
        stony = type == B_STONE || type == B_BRICKS || isOre(type) || type == B_COBBLE || type == B_SMOOTH_STONE || type == B_RED_BRICKS;
        if (isOre(type) && (oreTier(type) > t.tier || (t.kind != TK_PICK && t.kind != TK_DRILL))) {
            static const char* need[5] = {"", "Needs a stone pickaxe", "Needs a copper pickaxe", "Needs an iron drill", "Needs a crystal drill"};
            hudHint = std::string(BLOCK_NAMES[type]) + ": " + need[oreTier(type)];
            prog = 0;
            return true;
        }
        bool log = type == B_LOG || type == B_BIRCH_LOG || type == B_REDWOOD_LOG || type == B_PALM_LOG;
        bool leafy = type == B_LEAVES || type == B_BIRCH_LEAVES || type == B_NEEDLES;
        if (type >= B_COPPER_BLOCK && type <= B_RUBY_BLOCK) stony = true;
        hard = isOre(type) ? 2.0f : stony ? 1.6f : type == B_SNOW ? 0.35f : leafy ? 0.12f : type == B_CACTUS ? 0.4f : type == B_GLASS ? 0.3f : (log || type == B_PLANKS) ? 1.0f : 0.6f;
        name = BLOCK_NAMES[type];
    }
    bool woody = !stony && (a.piece || type == B_LOG || type == B_BIRCH_LOG || type == B_REDWOOD_LOG || type == B_PALM_LOG || type == B_PLANKS);
    float fit = (stony && (t.kind == TK_PICK || t.kind == TK_DRILL)) || (woody && t.kind == TK_AXE) || (!stony && !woody && (t.kind == TK_PICK || t.kind == TK_DRILL)) ? 1.3f : 0.7f;
    prog += dt * t.power * fit / hard;
    mineFrac = std::min(1.0f, prog);
    mineCell = a.piece ? pieceCenter(pieces[a.pidx]) : v3{(a.cell[0] + 0.5f) * VOX, (a.cell[1] + 0.5f) * VOX, (a.cell[2] + 0.5f) * VOX};
    extern float swingT;
    if (swingT <= 0.05f) swingT = 1.0f;
    char b[64];
    snprintf(b, sizeof b, "%s  %d%%", name, (int)std::min(99.0f, prog * 100));
    hudHint = b;
    v3 dust = a.piece ? pd->color : blockDustColor(type);
    tick -= dt;
    if (tick <= 0) {
        tick = 0.25f;
        audio::play(stony ? SFX_HARVEST_STONE : woody ? SFX_HARVEST_WOOD : SFX_STEP, 0.6f, rng.range(0.8f, 1.0f));
        burst(a.p, dust, 4, 3, 0.08f, 0.5f, true, 0.0f);
    }
    if (prog < 1.0f) return true;
    prog = 0;
    mineFrac = 0;
    burst(mineCell, dust, 16, 5, 0.14f, 0.8f, true, 0.0f);
    audio::play(SFX_BREAK, 0.6f, stony ? 1.1f : 0.8f);
    if (a.piece) {
        const Piece pc = pieces[a.pidx];
        if (PIECES[pc.def].shape == SH_CHEST || PIECES[pc.def].shape == SH_FRAME || PIECES[pc.def].shape == SH_STUDY || PIECES[pc.def].shape == SH_PILE || machineSlots(PIECES[pc.def].shape)) spillChest(pc);
        potteryPieceGone(pc);
        if (PIECES[pc.def].shape == SH_SAPLING) saplingAge.erase(chestKey(pc));
        if (PIECES[pc.def].shape == SH_FURNACE) {
            auto it = furnaces.find(chestKey(pc));
            if (it != furnaces.end()) {
                for (Slot* sl : {&it->second.in, &it->second.fuel, &it->second.out}) if (sl->item >= 0) dropItem(pieceCenter(pc), sl->item, sl->count);
                furnaces.erase(it);
            }
        }
        pieces.erase(pieces.begin() + a.pidx);
        if (PIECES[pc.def].shape == SH_PILE) return true;  // the pile itself is nothing to pick up
        if (PIECES[pc.def].shape == SH_CROP) {  // ripe wheat gives grain and seeds back; green wheat just its seed
            saplingAge.erase(chestKey(pc));
            v3 at = pieceCenter(pc) - v3{0, 0.4f, 0};
            if ((pc.rot & 3) == 3) { dropItem(at, IT_WHEAT, 1); dropItem(at, IT_WHEAT_SEEDS, 1 + rng.irange(0, 2)); }
            else dropItem(at, IT_WHEAT_SEEDS, 1);
            return true;
        }
        dropItem(pieceCenter(pc) - v3{0, 0.8f, 0}, PIECES[pc.def].shape == SH_SAPLING ? ID_SAPLING + (pc.rot & 3) : ID_PIECE + pc.def, 1);
        if (PIECES[pc.def].shape == SH_BED) {
            hasBedSpawn = false;
            for (auto& q : pieces)
                if (PIECES[q.def].shape == SH_BED) { spawnPoint = pieceOrigin(q) + v3{1.0f, 0.6f, 1.0f}; hasBedSpawn = true; }
            if (!hasBedSpawn) { spawnPoint = {0, terrainHeight(0, 0), 0}; msg("Respawn point reset to the start."); }
        }
    } else {
        if (isLogBlock(type) && fellTreeAt(a.cell[0], a.cell[1], a.cell[2])) return true;  // cut at the base: the whole tree topples
        W.setBlock(R, a.cell[0], a.cell[1], a.cell[2], B_AIR);
        int it = blockItem(type);
        if (isLeafBlock(type) && t.kind != TK_SHEARS) it = -1;  // only shears collect leaves
        if (type == B_GRAVEL && rng.f() < 0.15f) it = IT_FLINT;  // gravel sometimes gives up a flint
        if (it >= 0) dropItem(mineCell - v3{0, 0.8f, 0}, it, 1);
        int sap = type == B_LEAVES ? 0 : type == B_BIRCH_LEAVES ? 1 : type == B_NEEDLES ? 2 : -1;
        if (sap >= 0 && rng.f() < 0.12f) dropItem(mineCell - v3{0, 0.8f, 0}, ID_SAPLING + sap, 1);  // leaves sometimes drop a sapling
    }
    return true;
}

// ---------------- save / load ----------------
static std::string savePath() { return exeDir() + "save.dat"; }

template <class T> static void W1(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool R1(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }

void saveGame() {
    std::string tmp = savePath() + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return;
    uint32_t magic = 0x32595242, ver = 26;  // "BRY2"
    W1(f, magic);
    W1(f, ver);
    W1(f, P.pos); W1(f, P.yaw); W1(f, P.pitch); W1(f, P.hp);
    W1(f, spawnPoint); W1(f, hasBedSpawn);
    W1(f, gtime); W1(f, tod);
    W1(f, G);
    for (int i = 0; i < IT_COUNT; i++) W1(f, inv[i]);
    W1(f, bossesBeaten);
    uint32_t n = (uint32_t)pieces.size();
    W1(f, n);
    for (auto& p : pieces) W1(f, p);
    n = 0;
    for (auto& c : g_vox) n += (uint32_t)c.second.size();
    W1(f, n);
    for (auto& c : g_vox)
        for (auto& e : c.second) {
            int32_t bx = (int32_t)(c.first >> 32), bz = (int32_t)(uint32_t)(c.first & 0xffffffff);
            W1(f, bx); W1(f, bz); W1(f, e.first); W1(f, e.second);
        }
    n = (uint32_t)W.depleted.size();
    W1(f, n);
    for (auto& e : W.depleted) { W1(f, e.first); W1(f, e.second); }
    n = (uint32_t)W.openedChests.size();
    W1(f, n);
    for (auto id : W.openedChests) W1(f, id);
    W1(f, packSize);
    n = (uint32_t)pack.size();
    W1(f, n);
    for (auto& sl : pack) W1(f, sl);
    n = (uint32_t)chests.size();
    W1(f, n);
    for (auto& c : chests) {
        W1(f, c.first);
        uint32_t m = (uint32_t)c.second.size();
        W1(f, m);
        for (auto& sl : c.second) W1(f, sl);
    }
    n = (uint32_t)W.removedDecor.size();
    W1(f, n);
    for (auto k : W.removedDecor) W1(f, k);
    n = (uint32_t)W.placedDecor.size();
    W1(f, n);
    for (auto& kv : W.placedDecor) { W1(f, kv.first); W1(f, kv.second); }
    n = (uint32_t)furnaces.size();
    W1(f, n);
    for (auto& kv : furnaces) { W1(f, kv.first); W1(f, kv.second); }
    n = (uint32_t)equip.size();
    W1(f, n);
    for (auto& sl : equip) W1(f, sl);
    n = (uint32_t)saplingAge.size();
    W1(f, n);
    for (auto& kv : saplingAge) { W1(f, kv.first); W1(f, kv.second); }
    n = (uint32_t)W.grownTrees.size();
    W1(f, n);
    for (auto& g : W.grownTrees) W1(f, g);
    n = (uint32_t)g_liquid.size();
    W1(f, n);
    for (auto& kv : g_liquid) { W1(f, kv.first); W1(f, kv.second); }
    n = (uint32_t)g_battery.size();
    W1(f, n);
    for (auto& kv : g_battery) { W1(f, kv.first); W1(f, kv.second); }
    n = (uint32_t)g_blueprints.size();
    W1(f, n);
    for (auto& bp : g_blueprints) { uint32_t len = (uint32_t)bp.size(); W1(f, len); fwrite(bp.data(), 1, len, f); }
    // v26: items lying on the ground, then pottery (racks, kilns, trials, written documents)
    n = (uint32_t)drops.size();
    W1(f, n);
    for (auto& d : drops) W1(f, d);
    potterySave(f);
    fclose(f);
    MoveFileExA(tmp.c_str(), savePath().c_str(), MOVEFILE_REPLACE_EXISTING);
}

bool loadGame() {
    FILE* f = fopen(savePath().c_str(), "rb");
    if (!f) return false;
    uint32_t magic = 0, ver = 0;
    bool ok = R1(f, magic) && R1(f, ver) && magic == 0x32595242 && ver >= 2 && ver <= 26;  // (was <= 20: saves v21-v25 were silently not loaded)
    ok = ok && R1(f, P.pos) && R1(f, P.yaw) && R1(f, P.pitch) && R1(f, P.hp);
    if (ok && ver >= 3) ok = R1(f, spawnPoint) && R1(f, hasBedSpawn);
    ok = ok && R1(f, gtime) && R1(f, tod);
    if (ver >= 12) ok = ok && R1(f, G);
    else if (ver >= 10) {  // v10-v11: 14 tool slots
        struct GearV11 {
            bool owned[14];
            int legacyHotbar[9];
            int armor;
            bool sprintBoots, jumpBoots, dashBoots;
            int vitality;
            bool wardenCore, colossusHeart, prismCrown;
        } o{};
        ok = ok && R1(f, o);
        G = Gear{};
        for (int i = 0; i < 13; i++) G.owned[i] = o.owned[i];
        memcpy(G.legacyHotbar, o.legacyHotbar, sizeof o.legacyHotbar);
        G.armor = o.armor; G.sprintBoots = o.sprintBoots; G.jumpBoots = o.jumpBoots; G.dashBoots = o.dashBoots;
        G.vitality = o.vitality; G.wardenCore = o.wardenCore; G.colossusHeart = o.colossusHeart; G.prismCrown = o.prismCrown;
    } else {  // v9 and older: 11 tool slots (no wooden tools)
        struct GearV9 {
            bool owned[11];
            int legacyHotbar[9];
            int armor;
            bool sprintBoots, jumpBoots, dashBoots;
            int vitality;
            bool wardenCore, colossusHeart, prismCrown;
        } o{};
        ok = ok && R1(f, o);
        G = Gear{};
        for (int i = 0; i < 10; i++) G.owned[i] = o.owned[i];
        memcpy(G.legacyHotbar, o.legacyHotbar, sizeof o.legacyHotbar);
        for (int& t : G.legacyHotbar) if (t == 10) t = -1;  // the old hammer
        G.armor = o.armor; G.sprintBoots = o.sprintBoots; G.jumpBoots = o.jumpBoots; G.dashBoots = o.dashBoots;
        G.vitality = o.vitality; G.wardenCore = o.wardenCore; G.colossusHeart = o.colossusHeart; G.prismCrown = o.prismCrown;
    }
    for (int i = 0; ok && i < (ver >= 26 ? (int)IT_COUNT : ver >= 25 ? (int)IT_COUNT_V25 : ver >= 23 ? (int)IT_LAVA_BUCKET : ver >= 22 ? (int)IT_RAW_FISH : ver >= 19 ? (int)IT_WHEAT_SEEDS : ver >= 18 ? 36 : ver >= 17 ? 31 : ver >= 13 ? 25 : ver >= 12 ? 16 : ver >= 9 ? 13 : ver >= 7 ? 10 : 9); i++) ok = R1(f, inv[i]);
    ok = ok && R1(f, bossesBeaten);
    uint32_t n = 0;
    if (ok && R1(f, n)) {
        pieces.resize(n);
        for (auto& p : pieces) ok = ok && R1(f, p);
        if (ver < 4) for (auto& p : pieces) p.open = 0;  // byte was padding before doors existed
        if (ver == 5) {
            // Build 2.4 used 1-unit cells: fold them back into 2-unit blocks (one piece per cell and layer).
            std::vector<Piece> old;
            old.swap(pieces);
            for (Piece p : old) {
                auto fdiv = [](int v) { return v >= 0 ? v / 2 : -((-v + 1) / 2); };
                p.x = fdiv(p.x); p.y = fdiv(p.y); p.z = fdiv(p.z);
                bool dup = false;
                for (auto& q : pieces)
                    if (q.x == p.x && q.y == p.y && q.z == p.z && layerOf(q) == layerOf(p)) { dup = true; break; }
                if (!dup) pieces.push_back(p);
            }
        }
        if (false) {
            // (pre-2.4 saves are already in 2-unit cells)
            std::vector<Piece> old;
            old.swap(pieces);
            for (const Piece& p : old) {
                Piece b = p;
                b.x *= 2; b.y *= 2; b.z *= 2;
                PieceShape sh = PIECES[p.def].shape;
                if (isFurniture(p.def)) { pieces.push_back(b); continue; }
                int r = p.rot & 3;
                for (int i = 0; i < 2; i++)
                    for (int j = 0; j < 2; j++)
                        for (int k = 0; k < 2; k++) {
                            Piece q = b;
                            q.x += i; q.y += j; q.z += k;
                            if (sh == SH_FLOOR && j) continue;
                            if (sh == SH_WALL || sh == SH_DOOR) {
                                // keep only cells along the wall's edge
                                if ((r == 0 && k) || (r == 2 && !k) || (r == 1 && !i) || (r == 3 && i)) continue;
                                if (sh == SH_DOOR && j) continue;
                            }
                            if (sh == SH_STAIRS) {
                                // front half: stairs at the bottom, back half: stairs on top of a block
                                bool back = (r == 0 && !k) || (r == 2 && k) || (r == 1 && i) || (r == 3 && !i);
                                if (j == 1 && !back) continue;
                                if (j == 0 && back) { Piece blk = q; blk.def = (uint8_t)(p.def - 1); pieces.push_back(blk); continue; }
                            }
                            pieces.push_back(q);
                        }
            }
        }
    }
    if (ok && R1(f, n)) {
        if (ver >= 7)
            for (uint32_t i = 0; ok && i < n; i++) {
                int32_t bx, bz; int by; uint8_t t;
                ok = R1(f, bx) && R1(f, bz) && R1(f, by) && R1(f, t);
                if (ok) g_vox[gridKey(bx, bz)].push_back({by, t});
            }
        else
            for (uint32_t i = 0; ok && i < n; i++) { int64_t k; float v; ok = R1(f, k) && R1(f, v); }  // old height edits don't apply to blocks
    }
    if (ok && R1(f, n)) for (uint32_t i = 0; ok && i < n; i++) { uint32_t k; double v; ok = R1(f, k) && R1(f, v); W.depleted[k] = v; }
    if (ok && R1(f, n)) for (uint32_t i = 0; ok && i < n; i++) { uint32_t k; ok = R1(f, k); W.openedChests.insert(k); }
    if (ok && ver >= 8) {
        int ps = 24;
        ok = R1(f, ps);
        uint32_t m = 0;
        if (ok && R1(f, m)) {
            pack.assign(m, Slot{});
            for (auto& sl : pack) ok = ok && R1(f, sl);
            setPackSize(std::max(ps, (int)m));
        }
        uint32_t nc = 0;
        if (ok && R1(f, nc))
            for (uint32_t i = 0; ok && i < nc; i++) {
                int64_t k; uint32_t cnt;
                ok = R1(f, k) && R1(f, cnt);
                std::vector<Slot> v(cnt);
                for (auto& sl : v) ok = ok && R1(f, sl);
                if (ok) chests[k] = v;
            }
    } else {
        // Older saves kept unlimited totals: pack them into slots, growing the backpack if needed.
        int totals[IT_COUNT];
        memcpy(totals, inv, sizeof totals);
        pack.clear();
        for (int i = 0; i < IT_COUNT; i++)
            for (int left = totals[i]; left > 0;) {
                int k = std::min(left, stackMax(i));
                Slot sl; sl.item = (int16_t)i; sl.count = (int16_t)k;
                pack.push_back(sl);
                left -= k;
            }
        setPackSize(std::max(24, (int)pack.size()));
    }
    if (ok && ver >= 11) {
        uint32_t nd = 0;
        if (R1(f, nd)) for (uint32_t i = 0; ok && i < nd; i++) { int64_t k; ok = R1(f, k); if (ok) W.removedDecor.insert(k); }
    }
    if (ok && ver >= 12) {
        uint32_t np = 0;
        if (R1(f, np)) for (uint32_t i = 0; ok && i < np; i++) { int64_t k; Decor d; ok = R1(f, k) && R1(f, d); if (ok) W.placedDecor[k] = d; }
        uint32_t nf = 0;
        if (ok && R1(f, nf)) for (uint32_t i = 0; ok && i < nf; i++) { int64_t k; FurnaceState fs; ok = R1(f, k) && R1(f, fs); if (ok) furnaces[k] = fs; }
    }
    equip.assign(EQUIP_ARMOR + EQUIP_BELT, Slot{});
    saplingAge.clear();
    W.grownTrees.clear();
    g_liquid.clear();
    g_battery.clear();
    g_blueprints.clear();
    g_pot.clear();
    potteryClose();
    if (ok && ver >= 14) {
        uint32_t ne = 0;
        if (R1(f, ne)) for (uint32_t i = 0; ok && i < ne; i++) { Slot sl; ok = R1(f, sl); if (ok && i < equip.size()) equip[i] = sl; }
        uint32_t ns = 0;
        if (ok && ver >= 15 && R1(f, ns)) for (uint32_t i = 0; ok && i < ns; i++) { int64_t k; float a; ok = R1(f, k) && R1(f, a); if (ok) saplingAge[k] = a; }
        uint32_t ng = 0;
        if (ok && ver >= 16 && R1(f, ng)) for (uint32_t i = 0; ok && i < ng; i++) { World::GrownTree g; ok = R1(f, g); if (ok) W.grownTrees.push_back(g); }
        uint32_t nl = 0;
        if (ok && ver >= 20 && R1(f, nl)) for (uint32_t i = 0; ok && i < nl; i++) { int64_t k; uint8_t l; ok = R1(f, k) && R1(f, l); if (ok) g_liquid[k] = l; }
        uint32_t nb = 0;
        if (ok && ver >= 21 && R1(f, nb)) for (uint32_t i = 0; ok && i < nb; i++) { int64_t k; float c; ok = R1(f, k) && R1(f, c); if (ok) g_battery[k] = c; }
        uint32_t nbp = 0;
        if (ok && ver >= 24 && R1(f, nbp)) for (uint32_t i = 0; ok && i < nbp; i++) { uint32_t len = 0; ok = R1(f, len) && len < (1u << 24); if (!ok) break; std::string bp(len, ' '); ok = fread(&bp[0], 1, len, f) == len; if (ok) g_blueprints.push_back(bp); }
        uint32_t nd = 0;
        if (ok && ver >= 26 && R1(f, nd) && nd < 100000) {
            drops.clear();
            for (uint32_t i = 0; ok && i < nd; i++) { Drop d; ok = R1(f, d); if (ok) drops.push_back(d); }
            ok = ok && potteryLoad(f);
        }
    } else {
        // v13 and older: armor was a tier and boots were flags. Wear the matching pieces and trinkets instead.
        if (G.armor > 0 && G.armor <= 4)
            for (int k = 0; k < 4; k++) { equip[k].item = (int16_t)ARMOR_ITEM(G.armor, k); equip[k].count = 1; }
        int b = EQUIP_ARMOR;
        if (G.sprintBoots) { equip[b].item = ID_TRINKET + TR_SPRINT; equip[b++].count = 1; }
        if (G.jumpBoots) { equip[b].item = ID_TRINKET + TR_JUMP; equip[b++].count = 1; }
        if (G.dashBoots) { equip[b].item = ID_TRINKET + TR_DASH; equip[b++].count = 1; }
        G.armor = 0;
    }
    if (ver < 9) {
        // v9: floors/walls are gone. Old pieces become slabs, stairs and full blocks; the hotbar becomes the first 10 slots.
        static const int OLD_TO_NEW[18] = {-1, P_PLANK_SLAB, -2, -2, P_PLANK_STAIRS, P_BRICK_SLAB, -3, -3, P_BRICK_STAIRS,
                                           P_WOOD_DOOR, P_STONE_DOOR, P_CHEST, P_CAMPFIRE, P_BED, P_LAMP, P_WORKBENCH, P_FORGE, P_ANVIL};
        std::vector<Piece> old;
        old.swap(pieces);
        std::vector<Piece> walls;
        for (Piece p : old) {
            int m = p.def < 18 ? OLD_TO_NEW[p.def] : -1;
            if (m == -1) continue;
            if (m <= -2) { p.def = (uint8_t)(m == -2 ? B_PLANKS : B_BRICKS); walls.push_back(p); continue; }
            p.def = (uint8_t)m;
            if (PIECES[m].shape == SH_SLAB) p.rot = 0;
            bool dup = false;
            for (auto& q : pieces) if (q.x == p.x && q.y == p.y && q.z == p.z) dup = true;
            if (!dup) pieces.push_back(p);
        }
        for (auto& w : walls)
            if (pieceAt(w.x, w.y, w.z) < 0 && !solidAt(w.x, w.y, w.z)) g_vox[gridKey(w.x, w.z)].push_back({w.y, (uint8_t)w.def});
        std::vector<Slot> back = pack;
        pack.assign(HOTBAR, Slot{});
        int k = 0;
        for (int i = 0; i < 9; i++) {
            int t = G.legacyHotbar[i];
            if (t >= 0 && t < T_HAND && !toolSuperseded(t)) { pack[k].item = (int16_t)(ID_TOOL + t); pack[k].count = 1; k++; }
        }
        pack.insert(pack.end(), back.begin(), back.end());
        setPackSize(HOTBAR + std::max(24, (int)back.size()));
    }
    for (auto& pc : pieces)  // only real chests are 50 slots; machines keep their own sizes
        if (PIECES[pc.def].shape == SH_CHEST) {
            auto it = chests.find(chestKey(pc));
            if (it != chests.end() && it->second.size() < (size_t)CHEST_SLOTS) it->second.resize(CHEST_SLOTS);
        } else if (machineSlots(PIECES[pc.def].shape)) {
            auto it = chests.find(chestKey(pc));
            int want = machineSlots(PIECES[pc.def].shape);
            if (it != chests.end() && (int)it->second.size() > want) {  // undo earlier padding, spilling anything that no longer fits
                for (size_t k = want; k < it->second.size(); k++)
                    if (it->second[k].item >= 0) dropItem(pieceCenter(pc), it->second[k].item, it->second[k].count);
                it->second.resize(want);
            }
        }
    // The crafting bench is gone: old benches (placed or carried) become crafting tables.
    for (auto& pc : pieces)
        if (pc.def == P_WORKBENCH) pc.def = P_TABLE;
    auto benchToTable = [](std::vector<Slot>& v) { for (auto& sl : v) if (sl.item == ID_PIECE + P_WORKBENCH) sl.item = ID_PIECE + P_TABLE; };
    benchToTable(pack);
    for (auto& kv : chests) benchToTable(kv.second);
    if (ok && ver < 26) potteryStarterKit();  // older worlds: a notebook and paper to start the pottery loop
    syncInv();
    fclose(f);
    if (!ok) logf("save file damaged, partially loaded\n");
    victory = (bossesBeaten & 4) != 0;
    return true;
}

void newGame() {
    DeleteFileA(savePath().c_str());
    pieces.clear();
    g_vox.clear();
    W.depleted.clear();
    W.openedChests.clear();
    W.removedDecor.clear();
    W.placedDecor.clear();
    furnaces.clear();
    g_liquid.clear();
    g_battery.clear();
    g_blueprints.clear();
    W.grownTrees.clear();
    saplingAge.clear();
    powerLevel.clear();
    equip.assign(EQUIP_ARMOR + EQUIP_BELT, Slot{});
    for (auto& kv : W.chunks) {
        (void)kv;
    }
    W.releaseAll(R);
    pack.assign(HOTBAR + 24, Slot{});
    setPackSize(HOTBAR + 24);
    chests.clear();
    drops.clear();
    syncInv();
    G = Gear{};
    hasBedSpawn = false;
    spawnPoint = {0, terrainHeight(0, 0), 0};
    bossesBeaten = 0;
    victory = false;
    mobs.clear();
    projs.clear();
    boss = Boss{};
    P = Player{};
    P.pos = spawnPoint;
    P.hp = P.maxHp();
    gtime = 0;
    tod = 0.34f;
    slot = 0;
    potteryNewWorld(spawnPoint);
    msg("A new world begins.", {1, 0.9f, 0.6f});
}

// Tools in the same family upgrade in place (tool ids rise with quality within a family).
int toolFamily(int t) {
    switch (TOOLS[t].kind) {
    case TK_STICK: case TK_AXE: return 0;
    case TK_PICK: case TK_DRILL: return 1;
    case TK_SWORD: return 2;
    case TK_BLASTER: case TK_LANCE: return 3;
    case TK_SHEARS: return 5;
    default: return 4;
    }
}
void giveTool(int t) {
    if (t < 0 || t >= T_HAND) return;
    G.owned[t] = true;
    // Upgrade: replace a weaker tool of the same family where it sits.
    for (int i = 0; i < (int)pack.size(); i++) {
        int id = pack[i].item;
        if (!isToolItem(id)) continue;
        int h = id - ID_TOOL;
        if (toolFamily(h) != toolFamily(t)) continue;
        if (toolRank(h) >= toolRank(t)) return;  // already have this or better
        pack[i].item = (int16_t)(ID_TOOL + t);
        if (i < HOTBAR) slot = i;
        msg(std::string(TOOLS[h].name) + " upgraded to " + TOOLS[t].name, {0.6f, 1, 0.6f});
        syncInv();
        return;
    }
    int left = packAdd(ID_TOOL + t, 1);
    if (left) dropItem(P.pos, ID_TOOL + t, 1);
}
int toolRank(int t) { return TOOLS[t].tier * 1000 + (int)(TOOLS[t].dmg * 10) + (int)(TOOLS[t].power * 10); }
bool toolSuperseded(int t) {
    for (int u = 0; u < T_HAND; u++)
        if (u != t && G.owned[u] && toolFamily(u) == toolFamily(t) && toolRank(u) > toolRank(t)) return true;
    return false;
}
bool hasToolOrBetter(int t) {
    auto scan = [&](const std::vector<Slot>& v) {
        for (auto& s : v)
            if (isToolItem(s.item)) {
                int u = s.item - ID_TOOL;
                if (toolFamily(u) == toolFamily(t) && toolRank(u) >= toolRank(t)) return true;
            }
        return false;
    };
    if (scan(pack)) return true;
    for (auto& c : chests) if (scan(c.second)) return true;
    return false;
}
int heldItem() { return slot >= 0 && slot < HOTBAR && slot < (int)pack.size() ? pack[slot].item : -1; }
int curTool() {
    int id = heldItem();
    return isToolItem(id) ? id - ID_TOOL : T_HAND;
}

bool losBlocked(v3 a, v3 b) {
    v3 d = b - a;
    float L = len(d);
    if (L < 0.01f) return false;
    d = d * (1.0f / L);
    float t;
    v3 n;
    if (rayBoxes(a, d, L, t, n, nullptr)) return true;
    float tb = raycastBlocks(a, d, L - 0.05f);  // placed (and natural) blocks stop attacks too
    return tb >= 0 && tb < L - 0.05f;
}

// Door under the crosshair (or, failing that, the nearest door within arm's reach).
int aimedDoor(bool fallback) {
    float best = 7.0f;
    int hit = -1;
    std::vector<Box> bx;
    for (size_t i = 0; i < pieces.size(); i++) {
        Piece& p = pieces[i];
        if (PIECES[p.def].shape != SH_DOOR) continue;
        if (len(pieceCenter(p) - eye) > 6) continue;
        Piece q = p;
        q.open = 0;  // test against the closed slab so open doors can be clicked too
        bx.clear();
        pieceBoxes(q, bx);
        for (auto& b : bx) {
            Box e{b.mn - v3{0.35f, 0, 0.35f}, b.mx + v3{0.35f, 0, 0.35f}};
            float t;
            v3 n;
            if (rayBox(eye, camF, e, t, n) && t < best) { best = t; hit = (int)i; }
        }
    }
    if (hit >= 0 || !fallback) return hit;
    float nd = 3.2f;
    for (size_t i = 0; i < pieces.size(); i++) {
        if (PIECES[pieces[i].def].shape != SH_DOOR) continue;
        v3 c = pieceCenter(pieces[i]);
        float d = len(v3{c.x - P.pos.x, 0, c.z - P.pos.z});
        if (d < nd && std::fabs(c.y - (P.pos.y + PLAYER_MID)) < 2.5f) { nd = d; hit = (int)i; }
    }
    return hit;
}

bool toggleDoorAimed(bool fallback) {
    int hit = aimedDoor(fallback);
    if (hit < 0) return false;
    Piece& p = pieces[hit];
    p.open = !p.open;
    audio::play(SFX_HARVEST_WOOD, 0.8f, p.open ? 0.7f : 0.55f);
    msg(p.open ? "Door opened" : "Door closed", {0.9f, 0.85f, 0.7f});
    return true;
}

int aimedShape(int shape) {
    float best = 7.0f;
    int hit = -1;
    std::vector<Box> bx;
    for (size_t i = 0; i < pieces.size(); i++) {
        if (PIECES[pieces[i].def].shape != shape) continue;
        if (len(pieceCenter(pieces[i]) - eye) > 8) continue;
        bx.clear();
        pieceBoxes(pieces[i], bx);
        for (auto& b : bx) {
            float t;
            v3 n;
            if (rayBox(eye, camF, b, t, n) && t < best) { best = t; hit = (int)i; }
        }
    }
    return hit;
}
int aimedChest() {
    float best = 7.0f;
    int hit = -1;
    std::vector<Box> bx;
    for (size_t i = 0; i < pieces.size(); i++) {
        if (PIECES[pieces[i].def].shape != SH_CHEST) continue;
        if (len(pieceCenter(pieces[i]) - eye) > 8) continue;
        bx.clear();
        pieceBoxes(pieces[i], bx);
        for (auto& b : bx) {
            Box e{b.mn - v3{0.3f, 0, 0.3f}, b.mx + v3{0.3f, 0.3f, 0.3f}};
            float t;
            v3 n;
            if (rayBox(eye, camF, e, t, n) && t < best) { best = t; hit = (int)i; }
        }
    }
    return hit;
}

// Classic lighting: the block-light sources whose cell lies in [x0..x1] x [z0..z1] (block coords), as x, y, z, level.
// Levels above 15 reach farther at full brightness (stored light is capped at 15): the crystal lamp shines
// three times as far as a torch.
void lightSourcesIn(int x0, int z0, int x1, int z1, std::vector<int>& out) {
    for (auto& pc : pieces) {
        if (pc.x < x0 || pc.x > x1 || pc.z < z0 || pc.z > z1) continue;
        PieceShape sh = PIECES[pc.def].shape;
        int lv = 0;
        if (sh == SH_TORCH) lv = 14;
        else if (sh == SH_LAMP || sh == SH_CAMPFIRE) lv = 15;
        else if (sh == SH_FORGE) lv = 12;
        else if (sh == SH_ANVIL) lv = 7;
        else if (sh == SH_ELAMP) {
            auto it = powerLevel.find(chestKey(pc));
            if (it == powerLevel.end() || it->second <= 0.01f) continue;
            lv = 42;
        } else if (sh == SH_FURNACE) {
            auto it = furnaces.find(chestKey(pc));
            if (it == furnaces.end() || it->second.burn <= 0) continue;
            lv = 13;
        }
        if (lv) out.insert(out.end(), {pc.x, pc.y, pc.z, lv});
    }
}

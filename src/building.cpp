// Building pieces, collision boxes, crafting recipes, save/load.
#include "game.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

//                                   W  S  Cu Fe Au Cr Ru Gel Berry
#define COST(w, s, cu, fe, au, cr, ru, gel) {w, s, cu, fe, au, cr, ru, gel, 0}
const PieceDef PIECES[] = {
    {"Dirt block", SH_VOXEL, {0, 0, 0, 0, 0, 0, 0, 0, 0, 1}, {0.45f, 0.33f, 0.22f}, 0},
    {"Wood floor", SH_FLOOR, COST(1, 0, 0, 0, 0, 0, 0, 0), {0.62f, 0.44f, 0.27f}, 0},
    {"Wood wall", SH_WALL, COST(1, 0, 0, 0, 0, 0, 0, 0), {0.6f, 0.42f, 0.26f}, 0},
    {"Wood block", SH_BLOCK, COST(1, 0, 0, 0, 0, 0, 0, 0), {0.58f, 0.4f, 0.24f}, 0},
    {"Wood stairs", SH_STAIRS, COST(1, 0, 0, 0, 0, 0, 0, 0), {0.62f, 0.44f, 0.27f}, 0},
    {"Stone floor", SH_FLOOR, COST(0, 1, 0, 0, 0, 0, 0, 0), {0.62f, 0.62f, 0.64f}, 0},
    {"Stone wall", SH_WALL, COST(0, 1, 0, 0, 0, 0, 0, 0), {0.6f, 0.6f, 0.62f}, 0},
    {"Stone block", SH_BLOCK, COST(0, 1, 0, 0, 0, 0, 0, 0), {0.58f, 0.58f, 0.6f}, 0},
    {"Stone stairs", SH_STAIRS, COST(0, 1, 0, 0, 0, 0, 0, 0), {0.62f, 0.62f, 0.64f}, 0},
    {"Wood door", SH_DOOR, COST(2, 0, 0, 0, 0, 0, 0, 0), {0.55f, 0.38f, 0.22f}, 0},
    {"Stone door", SH_DOOR, COST(1, 2, 0, 0, 0, 0, 0, 0), {0.55f, 0.55f, 0.58f}, 0},
    {"Storage chest", SH_CHEST, COST(8, 0, 0, 0, 0, 0, 0, 0), {0.55f, 0.36f, 0.2f}, 0},
    {"Campfire", SH_CAMPFIRE, COST(5, 4, 0, 0, 0, 0, 0, 0), {0.5f, 0.35f, 0.2f}, 0},
    {"Bed", SH_BED, COST(10, 0, 0, 0, 0, 0, 0, 4), {0.75f, 0.25f, 0.25f}, 0},
    {"Lamp", SH_LAMP, COST(1, 0, 0, 0, 0, 0, 0, 1), {1.0f, 0.85f, 0.5f}, 0},
    {"Workbench", SH_WORKBENCH, COST(12, 4, 0, 0, 0, 0, 0, 0), {0.6f, 0.42f, 0.26f}, 0},
    {"Forge", SH_FORGE, COST(0, 20, 6, 0, 0, 0, 0, 0), {0.45f, 0.42f, 0.4f}, 0},
    {"Arcane Anvil", SH_ANVIL, COST(0, 0, 0, 10, 6, 4, 0, 0), {0.25f, 0.22f, 0.3f}, 2},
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
    {"Build Hammer", TK_HAMMER, 5, 2.4f, 0.5f, 0.3f, 0, false, false, {0.4f, 0.4f, 0.45f}},
};
const ArmorDef ARMOR[5] = {{"No armor", 0}, {"Gel Armor", 20}, {"Copper Armor", 45}, {"Iron Armor", 80}, {"Crystal Armor", 130}};

const Recipe RECIPES[] = {
    {"Stone Axe", "16 dmg, fast on wood", ST_WORKBENCH, COST(8, 6, 0, 0, 0, 0, 0, 0), RK_TOOL, T_STONE_AXE, 0},
    {"Stone Pick", "Mines copper", ST_WORKBENCH, COST(6, 8, 0, 0, 0, 0, 0, 0), RK_TOOL, T_STONE_PICK, 0},
    {"Gel Armor", "+20 max HP", ST_WORKBENCH, COST(8, 0, 0, 0, 0, 0, 0, 12), RK_ARMOR, 1, 0},
    {"Copper Sword", "28 dmg, mines iron slowly", ST_FORGE, COST(4, 0, 10, 0, 0, 0, 0, 0), RK_TOOL, T_COPPER_SWORD, 0},
    {"Copper Pick", "Mines iron", ST_FORGE, COST(4, 0, 12, 0, 0, 0, 0, 0), RK_TOOL, T_COPPER_PICK, 0},
    {"Copper Armor", "+45 max HP", ST_FORGE, COST(0, 0, 18, 0, 0, 0, 0, 6), RK_ARMOR, 2, 0},
    {"Sprint Boots", "+25% move speed", ST_FORGE, COST(0, 0, 8, 0, 0, 0, 0, 10), RK_SPRINT, 1, 0},
    {"Iron Blade", "44 dmg", ST_FORGE, COST(4, 0, 0, 14, 0, 0, 0, 0), RK_TOOL, T_IRON_BLADE, 1},
    {"Iron Drill", "Mines gold and crystal", ST_FORGE, COST(0, 0, 6, 12, 0, 0, 0, 0), RK_TOOL, T_IRON_DRILL, 1},
    {"Spark Blaster", "Ranged 18 dmg", ST_FORGE, COST(0, 0, 8, 10, 0, 0, 0, 6), RK_TOOL, T_SPARK_BLASTER, 1},
    {"Iron Armor", "+80 max HP", ST_FORGE, COST(0, 0, 6, 20, 0, 0, 0, 0), RK_ARMOR, 3, 1},
    {"Jump Boots", "Double jump", ST_FORGE, COST(0, 0, 0, 10, 0, 0, 0, 14), RK_JUMP, 1, 1},
    {"Crystal Drill", "Mines ruby", ST_ANVIL, COST(0, 0, 0, 6, 6, 10, 0, 0), RK_TOOL, T_CRYSTAL_DRILL, 2},
    {"Prism Lance", "Ranged 46 dmg, pierces", ST_ANVIL, COST(0, 0, 0, 0, 8, 12, 6, 0), RK_TOOL, T_PRISM_LANCE, 2},
    {"Crystal Armor", "+130 max HP", ST_ANVIL, COST(0, 0, 0, 0, 6, 14, 4, 0), RK_ARMOR, 4, 2},
    {"Dash Boots", "Q to dash", ST_ANVIL, COST(0, 0, 0, 0, 0, 8, 0, 12), RK_DASH, 1, 2},
    {"Gel Satchel", "Backpack 24 -> 32 slots", ST_WORKBENCH, COST(6, 0, 0, 0, 0, 0, 0, 10), RK_PACK, 32, 0},
    {"Explorer's Pack", "Backpack 32 -> 40 slots", ST_FORGE, COST(0, 0, 8, 6, 0, 0, 0, 12), RK_PACK, 40, 1},
};
const int RECIPE_COUNT = sizeof(RECIPES) / sizeof(RECIPES[0]);

std::vector<Piece> pieces;
bool hasBedSpawn = false;
int buildPiece = 0, buildRot = 0;
bool ghostValid = false;
Piece ghost{};

float Player::maxHp() const { return 100.0f + ARMOR[G.armor].hp + G.vitality * 10.0f; }

// ---------------- collision geometry ----------------
bool isFurniture(int def) {
    PieceShape s = PIECES[def].shape;
    return s >= SH_WORKBENCH && s != SH_DOOR && s != SH_VOXEL;
}
v3 pieceOrigin(const Piece& p) { return {p.x * CELL, p.y * CELL, p.z * CELL}; }
v3 pieceCenter(const Piece& p) {
    float h = isFurniture(p.def) ? 1.0f : CELL * 0.5f;
    return pieceOrigin(p) + v3{h, h, h};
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
    case SH_BED: out.push_back({o + v3{0.2f, 0, 0.2f}, o + v3{1.8f, 0.55f, 1.8f}}); break;
    case SH_VOXEL: out.push_back(cellBox(o, {0, 0, 0}, {2, 2, 2})); break;  // ghost only
    case SH_CHEST: out.push_back({o + v3{0.3f, 0, 0.5f}, o + v3{1.7f, 1.1f, 1.5f}}); break;
    default: break;
    }
}

void gatherBoxes(v3 p, float rad, std::vector<Box>& out) {
    for (auto& pc : pieces) {
        v3 c = pieceCenter(pc);
        if (std::fabs(c.x - p.x) < rad + 2 && std::fabs(c.z - p.z) < rad + 2) pieceBoxes(pc, out);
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
    case RK_TOOL: return G.owned[r.value] || toolSuperseded(r.value);
    case RK_ARMOR: return G.armor >= r.value;
    case RK_SPRINT: return G.sprintBoots;
    case RK_JUMP: return G.jumpBoots;
    case RK_DASH: return G.dashBoots;
    case RK_PACK: return packSize >= r.value;
    default: return false;
    }
}
bool recipeUnlocked(int i) {
    int req = RECIPES[i].req;
    return req == 0 || (req == 1 && G.wardenCore) || (req == 2 && G.colossusHeart);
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
    default: break;
    }
    msg(std::string("Crafted ") + r.name + "!", {1, 0.9f, 0.5f});
    audio::play(SFX_PICKUP, 0.9f, 0.8f);
    audio::play(SFX_HARVEST_ORE, 0.6f, 0.7f);
}

// ---------------- build mode ----------------
static int layerOf(const Piece& p) {
    PieceShape s = PIECES[p.def].shape;
    if (s == SH_FLOOR) return 0;
    if (s == SH_WALL || s == SH_DOOR) return 1 + (p.rot & 3);
    return 5;
}
static int findPiece(int x, int y, int z, int layer) {
    for (size_t i = 0; i < pieces.size(); i++) {
        const Piece& p = pieces[i];
        if (p.x == x && p.y == y && p.z == z && layerOf(p) == layer) return (int)i;
    }
    return -1;
}

void updateBuild(float dt, bool lmb, bool rmb) {
    (void)dt;
    static float placeCd = 0;
    placeCd -= dt;
    ghostValid = false;
    v3 o = eye, d = camF;
    float maxT = 12;
    float tb;
    v3 nb{0, 1, 0};
    int pidx = -1;
    bool hitBox = rayBoxes(o, d, maxT, tb, nb, &pidx);
    int thb[3], thn[3] = {0, 1, 0};
    float tt = raycastBlocks(o, d, maxT, thb, thn);
    bool hitT = tt > 0;
    if (!hitBox && !hitT) return;
    if (rmb && placeCd <= 0 && hitBox && pidx >= 0 && (!hitT || tb <= tt)) {
        const Piece pc = pieces[pidx];
        for (int i = 0; i < IT_COUNT; i++) if (PIECES[pc.def].cost[i]) addItem((Item)i, PIECES[pc.def].cost[i], true);
        if (PIECES[pc.def].shape == SH_CHEST) {  // a removed chest spills its contents
            auto it = chests.find(chestKey(pc));
            if (it != chests.end()) {
                for (auto& sl : it->second) if (sl.item >= 0) dropItem(pieceCenter(pc), sl.item, sl.count);
                chests.erase(it);
            }
        }
        pieces.erase(pieces.begin() + pidx);
        if (PIECES[pc.def].shape == SH_BED) {
            hasBedSpawn = false;
            for (auto& q : pieces)
                if (PIECES[q.def].shape == SH_BED) { spawnPoint = pieceOrigin(q) + v3{1.0f, 0.6f, 1.0f}; hasBedSpawn = true; }
            if (!hasBedSpawn) { spawnPoint = {0, terrainHeight(0, 0), 0}; msg("Respawn point reset to the start."); }
        }
        audio::play(SFX_HARVEST_WOOD, 0.8f, 0.8f);
        burst(pieceCenter(pc), PIECES[pc.def].color, 14, 4, 0.12f, 0.6f, true, 0.1f);
        placeCd = 0.2f;
        return;
    }
    v3 p;
    if (hitBox && (!hitT || tb <= tt)) p = o + d * tb + nb * 0.3f;
    else {
        p = o + d * tt + v3{(float)thn[0], (float)thn[1], (float)thn[2]} * 0.3f;  // the cell in front of the face we hit
    }
    const PieceDef& def = PIECES[buildPiece];
    Piece g{};
    g.def = (uint8_t)buildPiece;
    // Furniture (2x2 footprint) centres on the aim point; blocks snap to the cell under it.
    float fo = isFurniture(buildPiece) && CELL < 1.5f ? 1.0f : 0.0f;
    g.x = (int)std::floor((p.x - fo) / CELL);
    g.y = (int)std::floor(p.y / CELL);
    g.z = (int)std::floor((p.z - fo) / CELL);
    // Orientation follows view direction; R rotates by 90°.
    float yaw = std::atan2(camF.x, -camF.z);
    int q = ((int)std::floor((yaw + PI / 4) / (PI / 2)) % 4 + 4) % 4;  // 0 north(-z),1 east,2 south,3 west
    g.rot = (uint8_t)((q + buildRot) & 3);
    if ((def.shape == SH_WALL || def.shape == SH_DOOR) && hitBox && pidx >= 0 && PIECES[pieces[pidx].def].shape == SH_FLOOR && nb.y > 0.5f) {
        // Walls on a floor: snap to the edge nearest the aim point.
        float fx = p.x - g.x * CELL, fz = p.z - g.z * CELL;
        float dN = fz, dS = CELL - fz, dW = fx, dE = CELL - fx, m = std::min(std::min(dN, dS), std::min(dW, dE));
        g.rot = (uint8_t)(m == dN ? 0 : m == dE ? 1 : m == dS ? 2 : 3);
    }
    ghost = g;
    bool occupied = findPiece(g.x, g.y, g.z, layerOf(g)) >= 0;
    if (def.shape == SH_VOXEL && solidAt(g.x, g.y, g.z)) occupied = true;
    // Doors are two cells tall: keep the edge above (and below for walls) free.
    if (def.shape == SH_DOOR && findPiece(g.x, g.y + 1, g.z, layerOf(g)) >= 0) occupied = true;
    if (def.shape == SH_WALL || def.shape == SH_DOOR) {
        int below = findPiece(g.x, g.y - 1, g.z, layerOf(g));
        if (below >= 0 && PIECES[pieces[below].def].shape == SH_DOOR) occupied = true;
    }
    if (def.shape != SH_FLOOR && def.shape != SH_WALL && def.shape != SH_DOOR && findPiece(g.x, g.y, g.z, 5) >= 0) occupied = true;
    std::vector<Box> bx;
    pieceBoxes(g, bx);
    bool blocksPlayer = false;
    Box pb{P.pos + v3{-PLAYER_R, 0.05f, -PLAYER_R}, P.pos + v3{PLAYER_R, PLAYER_H, PLAYER_R}};
    for (auto& b : bx)
        if (b.mn.x < pb.mx.x && b.mx.x > pb.mn.x && b.mn.y < pb.mx.y && b.mx.y > pb.mn.y && b.mn.z < pb.mx.z && b.mx.z > pb.mn.z) blocksPlayer = true;
    bool reqOk = def.req == 0 || (def.req == 2 && G.colossusHeart);
    ghostValid = !occupied && !blocksPlayer && reqOk;
    bool afford = canAfford(def.cost);
    if (lmb && placeCd <= 0) {
        placeCd = 0.18f;
        if (!reqOk) msg("Requires the Colossus Heart.", {1, 0.6f, 0.4f});
        else if (!afford) { msg("Not enough materials.", {1, 0.6f, 0.4f}); audio::play(SFX_UI, 0.5f, 0.6f); }
        else if (ghostValid) {
            pay(def.cost);
            if (def.shape == SH_VOXEL) {
                W.setBlock(R, g.x, g.y, g.z, B_DIRT);
                audio::play(SFX_STEP, 0.9f, 0.7f);
                return;
            }
            pieces.push_back(g);
            if (def.shape == SH_BED) {
                spawnPoint = pieceOrigin(g) + v3{1.0f, 0.6f, 1.0f};
                hasBedSpawn = true;
                msg("Respawn point set at your bed.", {0.7f, 0.9f, 1});
            }
            if (def.shape == SH_CAMPFIRE) msg("The fire keeps wild creatures away.", {1, 0.75f, 0.4f});
            audio::play(def.cost[IT_STONE] > 0 ? SFX_HARVEST_STONE : SFX_HARVEST_WOOD, 0.9f, 1.1f);
        }
    }
    if (!afford) ghostValid = false;
}

// ---------------- save / load ----------------
static std::string savePath() { return exeDir() + "save.dat"; }

template <class T> static void W1(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool R1(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }

void saveGame() {
    std::string tmp = savePath() + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return;
    uint32_t magic = 0x32595242, ver = 8;  // "BRY2"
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
    fclose(f);
    MoveFileExA(tmp.c_str(), savePath().c_str(), MOVEFILE_REPLACE_EXISTING);
}

bool loadGame() {
    FILE* f = fopen(savePath().c_str(), "rb");
    if (!f) return false;
    uint32_t magic = 0, ver = 0;
    bool ok = R1(f, magic) && R1(f, ver) && magic == 0x32595242 && ver >= 2 && ver <= 8;
    ok = ok && R1(f, P.pos) && R1(f, P.yaw) && R1(f, P.pitch) && R1(f, P.hp);
    if (ok && ver >= 3) ok = R1(f, spawnPoint) && R1(f, hasBedSpawn);
    ok = ok && R1(f, gtime) && R1(f, tod) && R1(f, G);
    for (int i = 0; ok && i < (ver >= 7 ? (int)IT_COUNT : 9); i++) ok = R1(f, inv[i]);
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
    for (auto& kv : W.chunks) {
        (void)kv;
    }
    W.releaseAll(R);
    pack.assign(24, Slot{});
    setPackSize(24);
    chests.clear();
    drops.clear();
    syncInv();
    G = Gear{};
    hasBedSpawn = false;
    spawnPoint = {0, terrainHeight(0, 0), 0};
    giveTool(T_STICK);
    giveTool(T_HAMMER);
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
    msg("A new world begins.", {1, 0.9f, 0.6f});
}

// Tools in the same family upgrade in place (tool ids rise with quality within a family).
static int toolFamily(int t) {
    switch (TOOLS[t].kind) {
    case TK_STICK: case TK_AXE: return 0;
    case TK_PICK: case TK_DRILL: return 1;
    case TK_SWORD: return 2;
    case TK_BLASTER: case TK_LANCE: return 3;
    default: return 4;
    }
}
void giveTool(int t) {
    if (G.owned[t]) return;
    G.owned[t] = true;
    // Upgrade: replace a weaker tool of the same family where it sits on the hotbar.
    for (int i = 0; i < HOTBAR_MAX; i++) {
        int h = G.hotbar[i];
        if (h >= 0 && toolFamily(h) == toolFamily(t)) {
            if (h < t) {
                G.hotbar[i] = t;
                slot = i;
                msg(std::string(TOOLS[h].name) + " upgraded to " + TOOLS[t].name, {0.6f, 1, 0.6f});
            }
            return;
        }
    }
    for (int i = 0; i < HOTBAR_MAX; i++)
        if (G.hotbar[i] < 0) {
            // keep the hammer in the last used slot: insert new tools before it
            if (t != T_HAMMER) {
                for (int j = 0; j < i; j++)
                    if (G.hotbar[j] == T_HAMMER) {
                        G.hotbar[i] = T_HAMMER;
                        G.hotbar[j] = t;
                        slot = j;
                        return;
                    }
            }
            G.hotbar[i] = t;
            if (t != T_HAMMER) slot = i;
            return;
        }
}
bool toolSuperseded(int t) {
    for (int u = t + 1; u < TOOL_COUNT; u++)
        if (G.owned[u] && toolFamily(u) == toolFamily(t)) return true;
    return false;
}
int curTool() {
    int t = slot >= 0 && slot < HOTBAR_MAX ? G.hotbar[slot] : -1;
    return t < 0 ? T_STICK : t;
}

bool losBlocked(v3 a, v3 b) {
    v3 d = b - a;
    float L = len(d);
    if (L < 0.01f) return false;
    d = d * (1.0f / L);
    float t;
    v3 n;
    return rayBoxes(a, d, L, t, n, nullptr);
}

// Door under the crosshair (or, failing that, the nearest door within arm's reach).
int aimedDoor() {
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
    if (hit >= 0) return hit;
    float nd = 3.2f;
    for (size_t i = 0; i < pieces.size(); i++) {
        if (PIECES[pieces[i].def].shape != SH_DOOR) continue;
        v3 c = pieceCenter(pieces[i]);
        float d = len(v3{c.x - P.pos.x, 0, c.z - P.pos.z});
        if (d < nd && std::fabs(c.y - (P.pos.y + PLAYER_MID)) < 2.5f) { nd = d; hit = (int)i; }
    }
    return hit;
}

bool toggleDoorAimed() {
    int hit = aimedDoor();
    if (hit < 0) return false;
    Piece& p = pieces[hit];
    p.open = !p.open;
    audio::play(SFX_HARVEST_WOOD, 0.8f, p.open ? 0.7f : 0.55f);
    msg(p.open ? "Door opened" : "Door closed", {0.9f, 0.85f, 0.7f});
    return true;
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

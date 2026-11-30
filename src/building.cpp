// Building pieces, collision boxes, crafting recipes, save/load.
#include "game.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

//                                   W  S  Cu Fe Au Cr Ru Gel Berry
#define COST(w, s, cu, fe, au, cr, ru, gel) {w, s, cu, fe, au, cr, ru, gel, 0}
const PieceDef PIECES[] = {
    {"Wood floor", SH_FLOOR, COST(2, 0, 0, 0, 0, 0, 0, 0), {0.62f, 0.44f, 0.27f}, 0},
    {"Wood wall", SH_WALL, COST(3, 0, 0, 0, 0, 0, 0, 0), {0.6f, 0.42f, 0.26f}, 0},
    {"Wood block", SH_BLOCK, COST(4, 0, 0, 0, 0, 0, 0, 0), {0.58f, 0.4f, 0.24f}, 0},
    {"Wood stairs", SH_STAIRS, COST(4, 0, 0, 0, 0, 0, 0, 0), {0.62f, 0.44f, 0.27f}, 0},
    {"Stone floor", SH_FLOOR, COST(0, 2, 0, 0, 0, 0, 0, 0), {0.62f, 0.62f, 0.64f}, 0},
    {"Stone wall", SH_WALL, COST(0, 3, 0, 0, 0, 0, 0, 0), {0.6f, 0.6f, 0.62f}, 0},
    {"Stone block", SH_BLOCK, COST(0, 4, 0, 0, 0, 0, 0, 0), {0.58f, 0.58f, 0.6f}, 0},
    {"Stone stairs", SH_STAIRS, COST(0, 4, 0, 0, 0, 0, 0, 0), {0.62f, 0.62f, 0.64f}, 0},
    {"Wood door", SH_DOOR, COST(4, 0, 0, 0, 0, 0, 0, 0), {0.55f, 0.38f, 0.22f}, 0},
    {"Stone door", SH_DOOR, COST(1, 4, 0, 0, 0, 0, 0, 0), {0.55f, 0.55f, 0.58f}, 0},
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
};
const int RECIPE_COUNT = sizeof(RECIPES) / sizeof(RECIPES[0]);

std::vector<Piece> pieces;
bool hasBedSpawn = false;
int buildPiece = 0, buildRot = 0;
bool ghostValid = false;
Piece ghost{};

float Player::maxHp() const { return 100.0f + ARMOR[G.armor].hp + G.vitality * 10.0f; }

// ---------------- collision geometry ----------------
void pieceBoxes(const Piece& p, std::vector<Box>& out) {
    v3 o{p.x * 2.0f, p.y * 2.0f, p.z * 2.0f};
    switch (PIECES[p.def].shape) {
    case SH_FLOOR: out.push_back({o, o + v3{2, 0.3f, 2}}); break;
    case SH_WALL: {
        static const v3 mn[4] = {{0, 0, 0}, {1.7f, 0, 0}, {0, 0, 1.7f}, {0, 0, 0}};
        static const v3 mx[4] = {{2, 2, 0.3f}, {2, 2, 2}, {2, 2, 2}, {0.3f, 2, 2}};
        out.push_back({o + mn[p.rot & 3], o + mx[p.rot & 3]});
        break;
    }
    case SH_BLOCK: out.push_back({o, o + v3{2, 2, 2}}); break;
    case SH_DOOR: {
        if (p.open) break;  // open doors don't block
        static const v3 mn[4] = {{0, 0, 0}, {1.75f, 0, 0}, {0, 0, 1.75f}, {0, 0, 0}};
        static const v3 mx[4] = {{2, 2, 0.25f}, {2, 2, 2}, {2, 2, 2}, {0.25f, 2, 2}};
        out.push_back({o + mn[p.rot & 3], o + mx[p.rot & 3]});
        break;
    }
    case SH_STAIRS:
        for (int i = 0; i < 4; i++) {
            float a = i * 0.5f, b = a + 0.5f, h = (i + 1) * 0.5f;
            // rot 0: rises toward -z
            v3 mn, mx;
            switch (p.rot & 3) {
            case 0: mn = {0, 0, 2 - b}; mx = {2, h, 2 - a}; break;
            case 1: mn = {a, 0, 0}; mx = {b, h, 2}; break;
            case 2: mn = {0, 0, a}; mx = {2, h, b}; break;
            default: mn = {2 - b, 0, 0}; mx = {2 - a, h, 2}; break;
            }
            out.push_back({o + mn, o + mx});
        }
        break;
    case SH_WORKBENCH: out.push_back({o + v3{0.2f, 0, 0.5f}, o + v3{1.8f, 1.0f, 1.5f}}); break;
    case SH_FORGE: out.push_back({o + v3{0.2f, 0, 0.2f}, o + v3{1.8f, 1.4f, 1.8f}}); break;
    case SH_ANVIL: out.push_back({o + v3{0.4f, 0, 0.4f}, o + v3{1.6f, 1.1f, 1.6f}}); break;
    case SH_LAMP: out.push_back({o + v3{0.85f, 0, 0.85f}, o + v3{1.15f, 2.2f, 1.15f}}); break;
    case SH_CAMPFIRE: break;  // walk-through
    case SH_BED: out.push_back({o + v3{0.2f, 0, 0.2f}, o + v3{1.8f, 0.55f, 1.8f}}); break;
    }
}

void gatherBoxes(v3 p, float rad, std::vector<Box>& out) {
    for (auto& pc : pieces) {
        float cx = pc.x * 2 + 1, cz = pc.z * 2 + 1;
        if (std::fabs(cx - p.x) < rad + 2 && std::fabs(cz - p.z) < rad + 2) pieceBoxes(pc, out);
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
        float cx = pc.x * 2 + 1, cz = pc.z * 2 + 1;
        if (std::fabs(cx - o.x) > maxT + 3 || std::fabs(cz - o.z) > maxT + 3) continue;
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
    for (int i = 0; i < IT_COUNT; i++) inv[i] -= cost[i];
}
int nearStation(int station) {
    if (station == ST_HAND) return 1;
    PieceShape want = station == ST_WORKBENCH ? SH_WORKBENCH : station == ST_FORGE ? SH_FORGE : SH_ANVIL;
    for (auto& pc : pieces) {
        if (PIECES[pc.def].shape != want) continue;
        v3 c{pc.x * 2 + 1.0f, pc.y * 2 + 1.0f, pc.z * 2 + 1.0f};
        if (len(c - P.pos) < 7) return 1;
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
    float maxT = 8;
    float tb;
    v3 nb{0, 1, 0};
    int pidx = -1;
    bool hitBox = rayBoxes(o, d, maxT, tb, nb, &pidx);
    float tt = raycastTerrain(o, d, maxT);
    bool hitT = tt > 0;
    if (!hitBox && !hitT) return;
    if (rmb && placeCd <= 0 && hitBox && pidx >= 0 && (!hitT || tb <= tt)) {
        const Piece pc = pieces[pidx];
        for (int i = 0; i < IT_COUNT; i++) inv[i] += PIECES[pc.def].cost[i];
        pieces.erase(pieces.begin() + pidx);
        if (PIECES[pc.def].shape == SH_BED) {
            hasBedSpawn = false;
            for (auto& q : pieces)
                if (PIECES[q.def].shape == SH_BED) { spawnPoint = {q.x * 2 + 1.0f, q.y * 2 + 0.6f, q.z * 2 + 1.0f}; hasBedSpawn = true; }
            if (!hasBedSpawn) { spawnPoint = {0, terrainHeight(0, 0), 0}; msg("Respawn point reset to the start."); }
        }
        audio::play(SFX_HARVEST_WOOD, 0.8f, 0.8f);
        burst(v3{pc.x * 2 + 1.0f, pc.y * 2 + 1.0f, pc.z * 2 + 1.0f}, PIECES[pc.def].color, 14, 4, 0.12f, 0.6f, true, 0.1f);
        placeCd = 0.2f;
        return;
    }
    v3 p;
    if (hitBox && (!hitT || tb <= tt)) p = o + d * tb + nb * 0.3f;
    else {
        p = o + d * tt;
        p.y += 0.6f;
    }
    const PieceDef& def = PIECES[buildPiece];
    Piece g{};
    g.def = (uint8_t)buildPiece;
    g.x = (int)std::floor(p.x / 2);
    g.y = (int)std::floor(p.y / 2);
    g.z = (int)std::floor(p.z / 2);
    // Orientation follows view direction; R rotates by 90°.
    float yaw = std::atan2(camF.x, -camF.z);
    int q = ((int)std::floor((yaw + PI / 4) / (PI / 2)) % 4 + 4) % 4;  // 0 north(-z),1 east,2 south,3 west
    g.rot = (uint8_t)((q + buildRot) & 3);
    if ((def.shape == SH_WALL || def.shape == SH_DOOR) && hitBox && pidx >= 0 && PIECES[pieces[pidx].def].shape == SH_FLOOR && nb.y > 0.5f) {
        // Walls on a floor: snap to the edge nearest the aim point.
        float fx = p.x - g.x * 2, fz = p.z - g.z * 2;
        float dN = fz, dS = 2 - fz, dW = fx, dE = 2 - fx, m = std::min(std::min(dN, dS), std::min(dW, dE));
        g.rot = (uint8_t)(m == dN ? 0 : m == dE ? 1 : m == dS ? 2 : 3);
    }
    ghost = g;
    bool occupied = findPiece(g.x, g.y, g.z, layerOf(g)) >= 0;
    if (def.shape != SH_FLOOR && def.shape != SH_WALL && def.shape != SH_DOOR && findPiece(g.x, g.y, g.z, 5) >= 0) occupied = true;
    std::vector<Box> bx;
    pieceBoxes(g, bx);
    bool blocksPlayer = false;
    Box pb{P.pos + v3{-0.35f, 0.05f, -0.35f}, P.pos + v3{0.35f, 1.8f, 0.35f}};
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
            pieces.push_back(g);
            if (def.shape == SH_BED) {
                spawnPoint = {g.x * 2 + 1.0f, g.y * 2 + 0.6f, g.z * 2 + 1.0f};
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
    uint32_t magic = 0x32595242, ver = 4;  // "BRY2"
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
    n = (uint32_t)g_edits.size();
    W1(f, n);
    for (auto& e : g_edits) { W1(f, e.first); W1(f, e.second); }
    n = (uint32_t)W.depleted.size();
    W1(f, n);
    for (auto& e : W.depleted) { W1(f, e.first); W1(f, e.second); }
    n = (uint32_t)W.openedChests.size();
    W1(f, n);
    for (auto id : W.openedChests) W1(f, id);
    fclose(f);
    MoveFileExA(tmp.c_str(), savePath().c_str(), MOVEFILE_REPLACE_EXISTING);
}

bool loadGame() {
    FILE* f = fopen(savePath().c_str(), "rb");
    if (!f) return false;
    uint32_t magic = 0, ver = 0;
    bool ok = R1(f, magic) && R1(f, ver) && magic == 0x32595242 && ver >= 2 && ver <= 4;
    ok = ok && R1(f, P.pos) && R1(f, P.yaw) && R1(f, P.pitch) && R1(f, P.hp);
    if (ok && ver >= 3) ok = R1(f, spawnPoint) && R1(f, hasBedSpawn);
    ok = ok && R1(f, gtime) && R1(f, tod) && R1(f, G);
    for (int i = 0; ok && i < IT_COUNT; i++) ok = R1(f, inv[i]);
    ok = ok && R1(f, bossesBeaten);
    uint32_t n = 0;
    if (ok && R1(f, n)) {
        pieces.resize(n);
        for (auto& p : pieces) ok = ok && R1(f, p);
        if (ver < 4) for (auto& p : pieces) p.open = 0;  // byte was padding before doors existed
    }
    if (ok && R1(f, n)) for (uint32_t i = 0; ok && i < n; i++) { int64_t k; float v; ok = R1(f, k) && R1(f, v); g_edits[k] = v; }
    if (ok && R1(f, n)) for (uint32_t i = 0; ok && i < n; i++) { uint32_t k; double v; ok = R1(f, k) && R1(f, v); W.depleted[k] = v; }
    if (ok && R1(f, n)) for (uint32_t i = 0; ok && i < n; i++) { uint32_t k; ok = R1(f, k); W.openedChests.insert(k); }
    fclose(f);
    if (!ok) logf("save file damaged, partially loaded\n");
    victory = (bossesBeaten & 4) != 0;
    return true;
}

void newGame() {
    DeleteFileA(savePath().c_str());
    pieces.clear();
    g_edits.clear();
    W.depleted.clear();
    W.openedChests.clear();
    for (auto& kv : W.chunks) {
        if (kv.second.slot >= 0) W.pendingFree.push_back({kv.second.slot, R.frameNo});
    }
    W.chunks.clear();
    for (int i = 0; i < IT_COUNT; i++) inv[i] = 0;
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

bool toggleDoorAimed() {
    float best = 4.0f;
    int hit = -1;
    std::vector<Box> bx;
    for (size_t i = 0; i < pieces.size(); i++) {
        Piece& p = pieces[i];
        if (PIECES[p.def].shape != SH_DOOR) continue;
        v3 c{p.x * 2 + 1.0f, p.y * 2 + 1.0f, p.z * 2 + 1.0f};
        if (len(c - eye) > 5) continue;
        Piece q = p;
        q.open = 0;  // test against the closed slab so open doors can be clicked too
        bx.clear();
        pieceBoxes(q, bx);
        for (auto& b : bx) {
            Box e{b.mn - v3{0.3f, 0, 0.3f}, b.mx + v3{0.3f, 0, 0.3f}};
            float t;
            v3 n;
            if (rayBox(eye, camF, e, t, n) && t < best) { best = t; hit = (int)i; }
        }
    }
    if (hit < 0) return false;
    Piece& p = pieces[hit];
    p.open = !p.open;
    audio::play(SFX_HARVEST_WOOD, 0.7f, p.open ? 0.7f : 0.55f);
    return true;
}

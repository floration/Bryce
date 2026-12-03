// Building blocks, headless part: the material table, the BLOCKS entries past B_COUNT, item names and the boxes
// each shaped block is made of (used for drawing and for bumping into it). See build.h.
#include "build.h"
#include <algorithm>
#include <string>
#include <vector>

BuildMat BUILD_MAT[BUILD_MATS];
// Names kept for the life of the game (BLOCKS and items point into them). A function-local list, so it exists
// whichever file's start-up code runs first; reserved so the strings never move.
static const char* keep(const std::string& s) {
    static std::vector<std::string>* names = [] { auto* v = new std::vector<std::string>(); v->reserve(4096); return v; }();
    names->push_back(s);
    return names->back().c_str();
}
static std::string lower(std::string s) { if (!s.empty() && s[0] >= 'A' && s[0] <= 'Z') s[0] = (char)(s[0] - 'A' + 'a'); return s; }

static const char* s_itemName[ITEM_BUILD_END - ITEM_BUILD0];

void buildFillBlocks() {
    static bool done = false;
    if (done) return;
    done = true;
    // materials
    BUILD_MAT[MAT_PLANKS] = {B_PLANKS, TX_PLANKS, MF_WOOD, "Plank"};
    BUILD_MAT[MAT_COBBLE] = {B_COBBLE, TX_COBBLE, MF_STONE, "Cobblestone"};
    BUILD_MAT[MAT_THATCH] = {(BlockId)B_THATCH, (uint16_t)BT_THATCH, MF_SOFT, "Thatch"};
    BUILD_MAT[MAT_DAUB] = {(BlockId)B_DAUB, (uint16_t)BT_DAUB, MF_SOFT, "Daub"};
    for (int k = 0; k < BUILD_STONES; k++) {
        BlockId raw = BUILD_STONE_BLOCK[k];
        std::string n = BUILD_STONE_NAME[k];
        BUILD_MAT[MAT_STONE0 + 3 * k] = {raw, BLOCKS[raw].side, MF_STONE, keep(n)};
        BUILD_MAT[MAT_STONE0 + 3 * k + 1] = {stoneVariant(k, 0), (uint16_t)(BUILD_TILE0 + 3 * k), MF_STONE, keep(n + " brick")};
        BUILD_MAT[MAT_STONE0 + 3 * k + 2] = {stoneVariant(k, 1), (uint16_t)(BUILD_TILE0 + 3 * k + 1), MF_STONE, keep("Smooth " + lower(n))};
    }
    // built cubes: stone variants
    for (int k = 0; k < BUILD_STONES; k++) {
        const BlockDef& r = BLOCKS[BUILD_STONE_BLOCK[k]];
        std::string n = BUILD_STONE_NAME[k];
        const char* names[3] = {keep(n + " bricks"), keep("Smooth " + lower(n)), keep("Chiseled " + lower(n))};
        for (int v = 0; v < 3; v++) {
            BlockId b = stoneVariant(k, v);
            uint16_t t = (uint16_t)(BUILD_TILE0 + 3 * k + v);
            BLOCKS[b] = {names[v], SH_CUBE, t, t, t, std::max(2.0f, r.hardness * 0.8f), TOOL_HAMMER, TOOL_NONE, cubeItem(b), 1, false};
        }
    }
    BLOCKS[B_THATCH] = {"Thatch", SH_CUBE, BT_THATCH, BT_THATCH, BT_THATCH, 0.6f, TOOL_KNIFE, TOOL_NONE, cubeItem(B_THATCH), 1, true};
    BLOCKS[B_DAUB] = {"Wattle and daub", SH_CUBE, BT_DAUB, BT_DAUB, BT_DAUB, 1.5f, TOOL_NONE, TOOL_NONE, cubeItem(B_DAUB), 1, false};
    // special pieces
    BLOCKS[B_WORKBENCH] = {"Workbench", SH_PART, BT_BENCH_TOP, TX_PLANKS, TX_PLANKS, 1.5f, TOOL_AXE, TOOL_NONE, IT_WORKBENCH, 1, true};
    BLOCKS[B_TORCH] = {"Torch", SH_PART_OPEN, BT_TORCH, TX_LOG_SIDE, TX_LOG_SIDE, 0.1f, TOOL_NONE, TOOL_NONE, IT_TORCH, 1, true};
    for (int f = 0; f < 4; f++) BLOCKS[B_LADDER0 + f] = {"Ladder", SH_PART_OPEN, TX_PLANKS, TX_PLANKS, TX_PLANKS, 0.6f, TOOL_AXE, TOOL_NONE, IT_LADDER, 1, true};
    for (int s = 0; s < 16; s++) {
        bool up = s >= 8;
        BLOCKS[B_DOOR0 + s] = {"Door", SH_PART, (uint16_t)(up ? BT_DOOR_TOP : BT_DOOR_LOW), (uint16_t)(up ? BT_DOOR_TOP : BT_DOOR_LOW), TX_PLANKS, 1.5f, TOOL_AXE, TOOL_NONE, IT_DOOR, 1, true};
    }
    // shaped blocks
    for (int m = 0; m < BUILD_MATS; m++) {
        const BuildMat& M = BUILD_MAT[m];
        const BlockDef& base = BLOCKS[M.cube];
        std::string n = M.name;
        const char* slab = keep(n + " slab");
        const char* stairs = keep(n + (M.family == MF_SOFT ? " roof" : " stairs"));
        const char* post = keep(M.family == MF_WOOD ? std::string("Fence") : n + " wall");
        const char* gate = keep("Fence gate");
        float hard = std::max(0.5f, base.hardness * 0.7f);
        for (int f = 0; f < F_FORMS; f++) {
            BlockId b = shapedBlock(m, f);
            const char* nm = f <= F_SLAB_TOP ? slab : f < F_POST ? stairs : f == F_POST ? post : gate;
            int kind = f <= F_SLAB_TOP ? SK_SLAB : f < F_POST ? SK_STAIRS : f == F_POST ? SK_POST : SK_GATE;
            bool open = f >= F_GATE + 2 && f < F_GATE + 4;
            bool unused = f >= F_GATE + 4 || ((f >= F_POST) && M.family == MF_SOFT) || (f >= F_GATE && M.family != MF_WOOD);
            if (unused) { BLOCKS[b] = {"?", SH_NONE, TX_NONE, TX_NONE, TX_NONE, 0, TOOL_NONE, TOOL_NONE, -1, 0, false}; continue; }
            BLOCKS[b] = {nm, open ? SH_PART_OPEN : SH_PART, M.tile, M.tile, M.tile, hard, base.tool, TOOL_NONE, shapeItem(m, kind), 1, base.flammable};
        }
    }
    // item names
    for (int i = 0; i < ITEM_BUILD_END - ITEM_BUILD0; i++) s_itemName[i] = nullptr;
    for (int b = CUBE0; b < CUBE_END; b++) if (BLOCKS[b].name) s_itemName[cubeItem((BlockId)b) - ITEM_BUILD0] = BLOCKS[b].name;
    s_itemName[IT_WORKBENCH - ITEM_BUILD0] = "Workbench";
    s_itemName[IT_TORCH - ITEM_BUILD0] = "Torch";
    s_itemName[IT_LADDER - ITEM_BUILD0] = "Ladder";
    s_itemName[IT_DOOR - ITEM_BUILD0] = "Door";
    for (int m = 0; m < BUILD_MATS; m++) {
        s_itemName[shapeItem(m, SK_SLAB) - ITEM_BUILD0] = BLOCKS[shapedBlock(m, F_SLAB)].name;
        s_itemName[shapeItem(m, SK_STAIRS) - ITEM_BUILD0] = BLOCKS[shapedBlock(m, F_STAIRS)].name;
        if (BUILD_MAT[m].family != MF_SOFT) s_itemName[shapeItem(m, SK_POST) - ITEM_BUILD0] = BLOCKS[shapedBlock(m, F_POST)].name;
        if (BUILD_MAT[m].family == MF_WOOD) s_itemName[shapeItem(m, SK_GATE) - ITEM_BUILD0] = BLOCKS[shapedBlock(m, F_GATE)].name;
    }
}

bool buildItemValid(int id) { return isBuildItem(id) && s_itemName[id - ITEM_BUILD0] != nullptr; }
const char* buildItemName(int id) { return buildItemValid(id) ? s_itemName[id - ITEM_BUILD0] : "?"; }
int buildItemMat(int id) { return id >= ITEM_SHAPE0 && id < ITEM_BUILD_END ? (id - ITEM_SHAPE0) / 4 : -1; }
int buildItemKind(int id) { return id >= ITEM_SHAPE0 && id < ITEM_BUILD_END ? (id - ITEM_SHAPE0) % 4 : -1; }
BlockId buildItemBlock(int id) {
    if (!buildItemValid(id)) return B_AIR;
    if (id < ITEM_BUILD0 + 256) return (BlockId)(CUBE0 + (id - ITEM_BUILD0));
    if (id == IT_WORKBENCH) return (BlockId)B_WORKBENCH;
    if (id == IT_TORCH) return (BlockId)B_TORCH;
    if (id == IT_LADDER) return (BlockId)B_LADDER0;
    if (id == IT_DOOR) return (BlockId)B_DOOR0;
    int m = buildItemMat(id), k = buildItemKind(id);
    return shapedBlock(m, k == SK_SLAB ? F_SLAB : k == SK_STAIRS ? F_STAIRS : k == SK_POST ? F_POST : F_GATE);
}
int buildItemTile(int id) {
    if (id == IT_WORKBENCH) return BT_BENCH_TOP;
    if (id == IT_TORCH) return BT_TORCH;
    if (id == IT_LADDER) return TX_PLANKS;
    if (id == IT_DOOR) return BT_DOOR_LOW;
    BlockId b = buildItemBlock(id);
    return b ? BLOCKS[b].side : TX_NONE;
}
int matCubeItem(int m) {
    BlockId c = BUILD_MAT[m].cube;
    return isBuiltCube(c) ? cubeItem(c) : blockItem(c);
}
int matOfCube(BlockId b) {
    for (int m = 0; m < BUILD_MATS; m++) if (BUILD_MAT[m].cube == b) return m;
    return -1;
}

// ---------------- the workbench ----------------
int benchOptions(int item, BenchOpt* out, int max) {
    int n = 0;
    auto add = [&](int o, int on, int in, int tool, const char* what) { if (n < max && buildItemValid(o)) out[n++] = {o, on, item, in, tool, what}; };
    for (int m = 0; m < BUILD_MATS; m++) {
        if (matCubeItem(m) != item) continue;
        const BuildMat& M = BUILD_MAT[m];
        int tool = M.family == MF_STONE ? TOOL_HAMMER : M.family == MF_WOOD ? TOOL_AXE : TOOL_NONE;
        add(shapeItem(m, SK_SLAB), 2, 1, tool, "Cut it in half");
        add(shapeItem(m, SK_STAIRS), 1, 1, tool, M.family == MF_SOFT ? "A sloped roof piece" : "Cut a step");
        if (M.family == MF_STONE) add(shapeItem(m, SK_POST), 1, 1, tool, "A low wall that joins its neighbours");
        if (M.family == MF_WOOD) { add(shapeItem(m, SK_POST), 2, 1, tool, "Fence posts and rails"); add(shapeItem(m, SK_GATE), 1, 2, tool, "Opens with a right click"); }
    }
    // dressing a stone: raw stone (or cobble for plain stone) into bricks, smooth and chiseled blocks
    for (int k = 0; k < BUILD_STONES; k++) {
        int raw = k == 0 ? (int)IT_COBBLE : blockItem(BUILD_STONE_BLOCK[k]);
        int bricksItem = cubeItem(stoneVariant(k, 0)), smoothItem = cubeItem(stoneVariant(k, 1));
        if (item == raw) {
            add(bricksItem, 1, 1, TOOL_HAMMER, "Dress into bricks");
            add(smoothItem, 1, 1, TOOL_HAMMER, "Grind the face smooth");
            add(cubeItem(stoneVariant(k, 2)), 1, 1, TOOL_HAMMER, "Carve a pattern");
        }
        if (item == smoothItem) add(cubeItem(stoneVariant(k, 2)), 1, 1, TOOL_HAMMER, "Carve a pattern");
    }
    return n;
}
int benchFixed(BenchOpt* out, int max) {
    int n = 0;
    auto add = [&](int o, int on, int in, int inN, int tool, const char* what) { if (n < max) out[n++] = {o, on, in, inN, tool, what}; };
    add(IT_DOOR, 1, IT_PLANKS, 6, TOOL_AXE, "Two blocks tall; right click to open");
    add(IT_LADDER, 3, IT_STICK, 7, TOOL_KNIFE, "Hang it on a wall and climb");
    return n;
}

// ---------------- boxes ----------------
// Turn a box given for facing 0 (-z) to facing f (quarter turns: -z, +x, +z, -x).
static PBox turn(PBox b, int f) {
    for (int k = 0; k < (f & 3); k++) {
        // (x, z) about the centre: forward (0, -1) goes to (1, 0): x' = 0.5 - (z - 0.5), z' = 0.5 + (x - 0.5)
        float ax = 1 - b.z0, az = b.x0, bx = 1 - b.z1, bz = b.x1;
        b.x0 = std::min(ax, bx); b.x1 = std::max(ax, bx);
        b.z0 = std::min(az, bz); b.z1 = std::max(az, bz);
    }
    return b;
}
int partBoxesImpl(BlockId b, const BlockId side[4], bool collide, PBox* out) {
    int n = 0;
    const BlockDef& d = BLOCKS[b];
    int tt = d.top, ts = d.side;
    auto put = [&](float x0, float y0, float z0, float x1, float y1, float z1, int f = 0, int t0 = -1, int t1 = -1) {
        out[n++] = turn(PBox{x0, y0, z0, x1, y1, z1, t0 >= 0 ? t0 : tt, t1 >= 0 ? t1 : ts}, f);
    };
    const float S = 1.0f / 16;
    if (b == B_WORKBENCH) {
        if (collide) { put(0, 0, 0, 1, 1, 0 + 1); return n; }
        put(0, 12 * S, 0, 1, 1, 1, 0, BT_BENCH_TOP, TX_PLANKS);
        put(1 * S, 0, 1 * S, 3 * S, 12 * S, 3 * S, 0, TX_PLANKS, TX_PLANKS); put(13 * S, 0, 1 * S, 15 * S, 12 * S, 3 * S, 0, TX_PLANKS, TX_PLANKS);
        put(1 * S, 0, 13 * S, 3 * S, 12 * S, 15 * S, 0, TX_PLANKS, TX_PLANKS); put(13 * S, 0, 13 * S, 15 * S, 12 * S, 15 * S, 0, TX_PLANKS, TX_PLANKS);
        put(3 * S, 3 * S, 2 * S, 13 * S, 5 * S, 3 * S, 0, TX_PLANKS, TX_PLANKS);  // a stretcher between the legs
        return n;
    }
    if (b == B_TORCH) {
        if (collide) return 0;
        put(7 * S, 0, 7 * S, 9 * S, 10 * S, 9 * S, 0, TX_LOG_SIDE, TX_LOG_SIDE);
        put(6.5f * S, 10 * S, 6.5f * S, 9.5f * S, 13 * S, 9.5f * S, 0, BT_TORCH, BT_TORCH);
        return n;
    }
    if (isLadder(b)) {
        if (collide) return 0;
        int f = b - B_LADDER0;  // against the wall on side f
        put(2 * S, 0, 0, 4 * S, 1, 2 * S, f); put(12 * S, 0, 0, 14 * S, 1, 2 * S, f);
        for (int r = 0; r < 4; r++) put(4 * S, (2 + 4 * r) * S, 0.5f * S, 12 * S, (3.5f + 4 * r) * S, 1.5f * S, f);
        return n;
    }
    if (isDoor(b)) {
        int s = b - B_DOOR0, f = s & 3;
        bool open = (s >> 2) & 1;
        // closed: across the doorway on the near side; open: swung back along the left jamb
        if (!open) put(0, 0, 13 * S, 1, 1, 1, f);
        else put(0, 0, 0, 3 * S, 1, 1, f);
        return n;
    }
    if (!isShaped(b)) { put(0, 0, 0, 1, 1, 1); return n; }
    int form = shapeForm(b), fam = BUILD_MAT[shapeMat(b)].family;
    if (form == F_SLAB) { put(0, 0, 0, 1, 0.5f, 1); return n; }
    if (form == F_SLAB_TOP) { put(0, 0.5f, 0, 1, 1, 1); return n; }
    if (form >= F_STAIRS && form < F_STAIRS + 4) { put(0, 0, 0, 1, 0.5f, 1); put(0, 0.5f, 0, 1, 1, 0.5f, form - F_STAIRS); return n; }
    if (form >= F_STAIRS_TOP && form < F_STAIRS_TOP + 4) { put(0, 0.5f, 0, 1, 1, 1); put(0, 0, 0, 1, 0.5f, 0.5f, form - F_STAIRS_TOP); return n; }
    float top = collide ? 1.5f : 1.0f;
    if (form == F_POST) {
        bool wood = fam == MF_WOOD;
        float p0 = wood ? 6 * S : 4 * S, p1 = 1 - p0;
        float a0 = wood ? 7 * S : 5 * S;
        put(p0, 0, p0, p1, top, p1);
        for (int f = 0; f < 4; f++) {
            if (!joins(side[f])) continue;
            if (collide) { put(p0, 0, 0, p1, top, p0, f); continue; }
            if (wood) { put(a0, 6 * S, 0, 1 - a0, 9 * S, p0, f); put(a0, 12 * S, 0, 1 - a0, 15 * S, p0, f); }
            else put(a0, 0, 0, 1 - a0, 13 * S, p0, f);
        }
        return n;
    }
    if (form >= F_GATE && form < F_GATE + 4) {
        int g = form - F_GATE;
        bool alongZ = g & 1, open = g & 2;
        int f = alongZ ? 1 : 0;  // (turned so the panel lies across x, i.e. spans the fence line)
        if (open) {
            if (collide) return 0;
            put(0, 6 * S, 7 * S - 6 * S, 2 * S, 15 * S, 7 * S, f); put(1 - 2 * S, 6 * S, 7 * S - 6 * S, 1, 15 * S, 7 * S, f);
            put(0, 5 * S, 7 * S, 2 * S, 1, 9 * S, f); put(1 - 2 * S, 5 * S, 7 * S, 1, 1, 9 * S, f);
            return n;
        }
        if (collide) { put(0, 0, 7 * S, 1, top, 9 * S, f); return n; }
        put(0, 5 * S, 7 * S, 2 * S, 1, 9 * S, f); put(1 - 2 * S, 5 * S, 7 * S, 1, 1, 9 * S, f);
        put(2 * S, 6 * S, 7 * S, 1 - 2 * S, 9 * S, 9 * S, f); put(2 * S, 12 * S, 7 * S, 1 - 2 * S, 15 * S, 9 * S, f);
        put(7 * S, 9 * S, 7 * S, 9 * S, 12 * S, 9 * S, f);
        return n;
    }
    put(0, 0, 0, 1, 1, 1);
    return n;
}

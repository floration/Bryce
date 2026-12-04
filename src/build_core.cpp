// Building blocks, headless part: the material table, the BLOCKS entries past B_COUNT, item names and the boxes
// each shaped block is made of (used for drawing and for bumping into it). See build.h.
#include "build.h"
#include "content.h"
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
static BlockId s_woodLog[BUILD_WOODS];  // the log each wood's planks are sawn from
BlockId woodLog(int w) { return w >= 0 && w < BUILD_WOODS ? s_woodLog[w] : B_AIR; }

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
    // each wood's planks
    for (int w = 0; w < BUILD_WOODS; w++) {
        std::string log = BUILD_WOOD_LOG[w];
        s_woodLog[w] = B_AIR;
        for (int b = 0; b < B_COUNT; b++)
            if (BLOCKS[b].name && log == BLOCKS[b].name) { s_woodLog[w] = (BlockId)b; break; }
        std::string wood = log.substr(0, log.size() - 4);  // (" log")
        BlockId pb = (BlockId)(B_PLANKS0 + w);
        const BlockDef& pl = BLOCKS[B_PLANKS];
        BLOCKS[pb] = {keep(wood + " planks"), SH_CUBE, (uint16_t)(BT_WOOD0 + w), (uint16_t)(BT_WOOD0 + w), (uint16_t)(BT_WOOD0 + w), pl.hardness, pl.tool, pl.needs, cubeItem(pb), 1, true};
        BUILD_MAT[MAT_WOOD0 + w] = {pb, (uint16_t)(BT_WOOD0 + w), MF_WOOD, keep(wood + " plank")};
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
    BLOCKS[B_CHEST] = {"Chest", SH_PART, BT_CHEST_TOP, BT_CHEST_SIDE, BT_CHEST_TOP, 1.5f, TOOL_AXE, TOOL_NONE, IT_CHEST, 1, true};
    BLOCKS[B_BASKET] = {"Basket", SH_PART, BT_BASKET, BT_BASKET, BT_BASKET, 0.5f, TOOL_NONE, TOOL_NONE, IT_BASKET, 1, true};
    BLOCKS[B_JAR] = {"Storage jar", SH_PART, BT_JAR, BT_JAR, BT_JAR, 0.8f, TOOL_NONE, TOOL_NONE, IT_JAR, 1, false};
    BLOCKS[B_LANTERN] = {"Lantern", SH_PART, BT_LANTERN, BT_LANTERN, BT_LANTERN, 0.3f, TOOL_NONE, TOOL_NONE, IT_LANTERN, 1, false};
    BLOCKS[B_GLASS] = {"Glass", SH_PART, BT_GLASS, BT_GLASS, BT_GLASS, 0.4f, TOOL_NONE, TOOL_NONE, IT_GLASS, 1, false};
    BLOCKS[B_PANE] = {"Glass pane", SH_PART, BT_GLASS, BT_GLASS, BT_GLASS, 0.3f, TOOL_NONE, TOOL_NONE, IT_PANE, 1, false};
    // phase 8: tilled ground, the quern and planted crops
    BLOCKS[B_FARMLAND] = {"Tilled soil", SH_CUBE, BT_FARMLAND, TX_DIRT, TX_DIRT, BLOCKS[B_DIRT].hardness, TOOL_DIGGER, TOOL_NONE, IT_DIRT, 1, false};
    BLOCKS[B_FARMLAND_WET] = {"Tilled soil (watered)", SH_CUBE, BT_FARMLAND_WET, TX_DIRT, TX_DIRT, BLOCKS[B_DIRT].hardness, TOOL_DIGGER, TOOL_NONE, IT_DIRT, 1, false};
    BLOCKS[B_SKEP] = {"Skep", SH_PART, BT_SKEP, BT_SKEP, BT_SKEP, 0.5f, TOOL_NONE, TOOL_NONE, IT_SKEP, 1, true};
    BLOCKS[B_SKEP_FULL] = {"Skep with bees", SH_PART, BT_SKEP_FULL, BT_SKEP_FULL, BT_SKEP_FULL, 0.5f, TOOL_NONE, TOOL_NONE, IT_SKEP, 1, true};
    BLOCKS[B_SCARECROW] = {"Scarecrow", SH_PART, BT_THATCH, TX_LOG_SIDE, TX_LOG_SIDE, 0.5f, TOOL_NONE, TOOL_NONE, IT_SCARECROW, 1, true};
    BLOCKS[B_HABITAT] = {"Habitat post", SH_PART, TX_LOG_SIDE, TX_LOG_SIDE, TX_LOG_SIDE, 0.5f, TOOL_NONE, TOOL_NONE, IT_HABITAT, 1, true};
    BLOCKS[B_COMPOST_BIN] = {"Compost bin", SH_PART, BT_COMPOST, BT_COMPOST_BIN, BT_COMPOST_BIN, 1.0f, TOOL_AXE, TOOL_NONE, IT_COMPOST_BIN, 1, true};
    BLOCKS[B_QUERN] = {"Quern", SH_PART, BT_QUERN_TOP, BT_QUERN_SIDE, BT_QUERN_SIDE, 3.0f, TOOL_HAMMER, TOOL_NONE, IT_QUERN, 1, false};
    for (int c = 0; c < FARM_CROPS; c++) {
        std::string n = CROP_DEF[c].name;
        const char* names[4] = {keep(n + " sprouts"), keep(n + " seedlings"), keep("Young " + lower(n)), keep("Ripe " + lower(n))};
        int wild = blockItem(cropWild(c));
        for (int st = 0; st < 4; st++) {
            uint16_t t = (uint16_t)(st == 0 ? BT_SPROUT : st == 1 ? BT_SEEDLING : st == 2 ? BT_CROPY0 + c : BLOCKS[cropWild(c)].side);
            BLOCKS[cropBlock(c, st)] = {names[st], SH_CROSS, t, t, t, 0.1f, TOOL_NONE, TOOL_NONE, wild, st == 3 ? 3 : 1, true};
        }
    }
    for (int s = 0; s < 16; s++) BLOCKS[B_TRAP0 + s] = {"Trapdoor", SH_PART, BT_TRAPDOOR, BT_TRAPDOOR, BT_TRAPDOOR, 1.2f, TOOL_AXE, TOOL_NONE, IT_TRAPDOOR, 1, true};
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
        std::string wood = m >= MAT_WOOD0 ? n.substr(0, n.size() - 6) + " " : "";  // ("Birch plank" -> "Birch ")
        const char* post = keep(M.family == MF_WOOD ? wood + (wood.empty() ? "Fence" : "fence") : n + " wall");
        const char* gate = keep(wood + (wood.empty() ? "Fence gate" : "fence gate"));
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
    s_itemName[IT_GLASS - ITEM_BUILD0] = "Glass";
    s_itemName[IT_PANE - ITEM_BUILD0] = "Glass pane";
    s_itemName[IT_CHEST - ITEM_BUILD0] = "Chest";
    s_itemName[IT_BASKET - ITEM_BUILD0] = "Basket";
    s_itemName[IT_JAR - ITEM_BUILD0] = "Storage jar";
    s_itemName[IT_LANTERN - ITEM_BUILD0] = "Lantern";
    s_itemName[IT_TRAPDOOR - ITEM_BUILD0] = "Trapdoor";
    s_itemName[IT_FLOUR - ITEM_BUILD0] = "Flour";
    s_itemName[IT_BREAD - ITEM_BUILD0] = "Bread";
    s_itemName[IT_QUERN - ITEM_BUILD0] = "Quern";
    {
        static const char* N[9] = {"Shears", "Fishing rod", "Chisel", "Saw", "Sickle", "Cast net", "Bug net", "Bee swarm", "Skep"};
        for (int i = 0; i < 9; i++) s_itemName[IT_SHEARS + i - ITEM_BUILD0] = N[i];
        static const char* M[14] = {"Lead", "Shepherd's crook", "Bucket", "Bucket of water", "Compost", "Scarecrow", "Compost bin",
                                    "Apple", "Cherries", "Olives", "Nuts", "Dates", "Coconut", "Banana"};
        for (int i = 0; i < 14; i++) s_itemName[IT_LEAD + i - ITEM_BUILD0] = M[i];
    }
    s_itemName[IT_HABITAT - ITEM_BUILD0] = "Habitat post";
    s_itemName[IT_STONE_HOE - ITEM_BUILD0] = "Stone hoe";
    s_itemName[IT_COPPER_HOE - ITEM_BUILD0] = "Copper hoe";
    s_itemName[IT_BRONZE_HOE - ITEM_BUILD0] = "Bronze hoe";
    s_itemName[IT_IRON_HOE - ITEM_BUILD0] = "Iron hoe";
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
    if (id == IT_GLASS) return (BlockId)B_GLASS;
    if (id == IT_PANE) return (BlockId)B_PANE;
    if (id == IT_CHEST) return (BlockId)B_CHEST;
    if (id == IT_BASKET) return (BlockId)B_BASKET;
    if (id == IT_JAR) return (BlockId)B_JAR;
    if (id == IT_LANTERN) return (BlockId)B_LANTERN;
    if (id == IT_TRAPDOOR) return (BlockId)B_TRAP0;
    if (id == IT_QUERN) return (BlockId)B_QUERN;
    if (id == IT_SKEP) return (BlockId)B_SKEP;
    if (id == IT_SCARECROW) return (BlockId)B_SCARECROW;
    if (id == IT_HABITAT) return (BlockId)B_HABITAT;
    if (id == IT_COMPOST_BIN) return (BlockId)B_COMPOST_BIN;
    if (id < ITEM_SHAPE0) return B_AIR;  // (flour, bread: not blocks)
    int m = buildItemMat(id), k = buildItemKind(id);
    return shapedBlock(m, k == SK_SLAB ? F_SLAB : k == SK_STAIRS ? F_STAIRS : k == SK_POST ? F_POST : F_GATE);
}
int buildItemTile(int id) {
    if (id == IT_WORKBENCH) return BT_BENCH_TOP;
    if (id == IT_TORCH) return BT_TORCH;
    if (id == IT_LADDER) return TX_PLANKS;
    if (id == IT_DOOR) return BT_DOOR_LOW;
    if (id == IT_CHEST) return BT_CHEST_SIDE;
    if (id == IT_FLOUR) return BT_FLOUR;
    if (id == IT_BREAD) return BT_BREAD;
    if (id == IT_QUERN) return BT_QUERN_TOP;
    if (isHoe(id)) return BT_HOE_STONE + (id - IT_HOE0);
    if (id >= IT_SHEARS && id <= IT_SWARM) return BT_SHEARS + (id - IT_SHEARS);
    if (id == IT_SKEP) return BT_SKEP;
    if (id >= IT_LEAD && id <= IT_BUCKET_WATER) return BT_LEAD + (id - IT_LEAD);
    if (id >= IT_COMPOST && id <= IT_BANANA) return BT_COMPOST + (id - IT_COMPOST);
    if (id == IT_HABITAT) return BT_HABITAT;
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
    // a log sawn into its own wood's planks; glass cut into panes
    for (int w = 0; w < BUILD_WOODS; w++)
        if (s_woodLog[w] && blockItem(s_woodLog[w]) == item) {
            add(cubeItem((BlockId)(B_PLANKS0 + w)), 3, 1, TOOL_AXE, "Split into boards");
            add(cubeItem((BlockId)(B_PLANKS0 + w)), 5, 1, TOOL_SAW_ITEM, "Saw into boards: more from each log");
        }
    if (item == IT_LOG) add(IT_PLANKS, 5, 1, TOOL_SAW_ITEM, "Saw into boards: more from each log");
    if (item == IT_GLASS) add(IT_PANE, 3, 1, TOOL_NONE, "Score and snap into panes");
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
    auto add = [&](int o, int on, int in, int inN, int tool, const char* what, int in2 = -1, int in2N = 0) {
        if (n < max) out[n++] = {o, on, in, inN, tool, what, in2, in2N};
    };
    add(IT_DOOR, 1, IT_PLANKS, 6, TOOL_AXE, "Two blocks tall; right click to open");
    add(IT_TRAPDOOR, 2, IT_PLANKS, 3, TOOL_AXE, "A hatch in a floor or ceiling; right click to open");
    add(IT_LADDER, 3, IT_STICK, 7, TOOL_KNIFE, "Hang it on a wall and climb");
    add(IT_CHEST, 1, IT_PLANKS, 8, TOOL_AXE, "Keeps 24 stacks; right click to open");
    add(IT_BASKET, 1, IT_REED, 8, TOOL_KNIFE, "Woven reeds; keeps 9 stacks");
    add(IT_JAR, 1, IT_POT, 2, TOOL_NONE, "Two fired pots sealed with clay; keeps 6 stacks", IT_CLAY, 1);
    add(IT_BUCKET, 1, IT_PLANKS, 5, TOOL_AXE, "Carries water: water a field, or pour it out to start a ditch", IT_CORDAGE, 1);
    add(IT_CAST_NET, 1, IT_CORDAGE, 8, TOOL_KNIFE, "Throw it on water for several fish at once", IT_STONE, 3);
    add(IT_SKEP, 1, IT_REED, 8, TOOL_KNIFE, "A straw hive: put a swarm in it for honey and wax", IT_CORDAGE, 2);
    add(IT_COMPOST_BIN, 1, IT_PLANKS, 6, TOOL_AXE, "Plant waste rots down into compost for worn-out soil");
    add(IT_SCARECROW, 1, IT_STICK, 3, TOOL_KNIFE, "Keeps birds off ripe grain within 8 blocks", IT_FIBER, 4);
    add(IT_HABITAT, 1, IT_PLANKS, 2, TOOL_KNIFE, "Set it in a place you've built for animals: wild ones that fit settle there. Right click it to see what fits", IT_STICK, 2);
    add(IT_QUERN, 1, IT_STONE, 4, TOOL_HAMMER, "Two grinding stones: right click it holding grain to make flour");
    add(IT_LANTERN, 1, IT_PANE, 4, TOOL_KNIFE, "A torch boxed in glass: a steady, bright light", IT_TORCH, 1);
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
    if (isContentBlock(b)) return contentPartBoxes(b, collide, out);  // (the tech tree's blocks, content.h)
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
    if (b == B_CHEST) { put(S, 0, S, 1 - S, 14 * S, 1 - S); return n; }
    if (b == B_BASKET) { put(2 * S, 0, 2 * S, 14 * S, 10 * S, 14 * S); return n; }
    if (b == B_JAR) {
        if (collide) { put(3 * S, 0, 3 * S, 13 * S, 14 * S, 13 * S); return n; }
        put(3 * S, 0, 3 * S, 13 * S, 11 * S, 13 * S); put(5 * S, 11 * S, 5 * S, 11 * S, 14 * S, 11 * S);
        return n;
    }
    if (b == B_LANTERN) {
        put(5 * S, 0, 5 * S, 11 * S, 8 * S, 11 * S);
        if (!collide) { put(6 * S, 8 * S, 6 * S, 10 * S, 9 * S, 10 * S, 0, TX_LOG_SIDE, TX_LOG_SIDE); put(7.5f * S, 9 * S, 6.5f * S, 8.5f * S, 11 * S, 9.5f * S, 0, TX_LOG_SIDE, TX_LOG_SIDE); }
        return n;
    }
    if (b == B_GLASS) { put(0, 0, 0, 1, 1, 1); return n; }
    if (b == B_HABITAT) {  // a post with a carved board on top
        if (collide) { put(7 * S, 0, 7 * S, 9 * S, 1, 9 * S); return n; }
        put(7 * S, 0, 7 * S, 9 * S, 12 * S, 9 * S, 0, TX_LOG_SIDE, TX_LOG_SIDE);
        put(3 * S, 11 * S, 7.5f * S, 13 * S, 16 * S, 8.5f * S, 0, BT_HABITAT, BT_HABITAT);
        return n;
    }
    if (b == B_SCARECROW) {
        if (collide) { put(7 * S, 0, 7 * S, 9 * S, 1, 9 * S); return n; }
        put(7 * S, 0, 7 * S, 9 * S, 1, 9 * S, 0, TX_LOG_SIDE, TX_LOG_SIDE);
        put(1 * S, 10 * S, 7 * S, 15 * S, 11 * S, 9 * S, 0, TX_LOG_SIDE, TX_LOG_SIDE);   // the arms
        put(5 * S, 6 * S, 6 * S, 11 * S, 11 * S, 10 * S, 0, BT_THATCH, BT_THATCH);       // the stuffed coat
        put(6 * S, 12 * S, 6 * S, 10 * S, 16 * S, 10 * S, 0, BT_DAUB, BT_DAUB);         // the head
        return n;
    }
    if (b == B_COMPOST_BIN) {
        if (collide) { put(S, 0, S, 1 - S, 12 * S, 1 - S); return n; }
        put(S, 0, S, 1 - S, 1 * S, 1 - S, 0, BT_COMPOST_BIN, BT_COMPOST_BIN);
        put(S, 0, S, 1 - S, 12 * S, 2 * S, 0, BT_COMPOST_BIN, BT_COMPOST_BIN); put(S, 0, 1 - 2 * S, 1 - S, 12 * S, 1 - S, 0, BT_COMPOST_BIN, BT_COMPOST_BIN);
        put(S, 0, 2 * S, 2 * S, 12 * S, 1 - 2 * S, 0, BT_COMPOST_BIN, BT_COMPOST_BIN); put(1 - 2 * S, 0, 2 * S, 1 - S, 12 * S, 1 - 2 * S, 0, BT_COMPOST_BIN, BT_COMPOST_BIN);
        put(2 * S, 1 * S, 2 * S, 1 - 2 * S, 9 * S, 1 - 2 * S, 0, BT_COMPOST, BT_COMPOST);  // what's rotting inside
        return n;
    }
    if (b == B_SKEP || b == B_SKEP_FULL) {
        put(2 * S, 0, 2 * S, 14 * S, 6 * S, 14 * S); put(3 * S, 6 * S, 3 * S, 13 * S, 10 * S, 13 * S); put(5 * S, 10 * S, 5 * S, 11 * S, 13 * S, 11 * S);
        return n;
    }
    if (b == B_QUERN) {
        if (collide) { put(S, 0, S, 1 - S, 11 * S, 1 - S); return n; }
        put(S, 0, S, 1 - S, 5 * S, 1 - S); put(2 * S, 6 * S, 2 * S, 14 * S, 11 * S, 14 * S);
        put(5 * S, 5 * S, 5 * S, 11 * S, 6 * S, 11 * S);  // the spindle between them
        put(11 * S, 11 * S, 7 * S, 12 * S, 15 * S, 8 * S, 0, TX_LOG_SIDE, TX_LOG_SIDE);  // the handle
        return n;
    }
    if (b == B_PANE) {
        put(7 * S, 0, 7 * S, 9 * S, 1, 9 * S);
        bool any = false;
        for (int f = 0; f < 4; f++)
            if (joins(side[f])) { put(7 * S, 0, 0, 9 * S, 1, 7 * S, f); any = true; }
        if (!any) { put(7 * S, 0, 0, 9 * S, 1, 7 * S, 1); put(7 * S, 0, 0, 9 * S, 1, 7 * S, 3); }
        return n;
    }
    if (isTrapdoor(b)) {
        int s = b - B_TRAP0, f = s & 3;
        bool top = s & 8, open = s & 4;
        if (open) put(0, 0, 0, 1, 1, 3 * S, f);  // swung up against its hinge side
        else if (top) put(0, 13 * S, 0, 1, 1, 1);
        else put(0, 0, 0, 1, 3 * S, 1);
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

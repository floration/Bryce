#pragma once
// Building blocks (phase 7): the built cube blocks (brick, smooth and chiseled stones, thatch, wattle and daub), the
// shaped blocks cut from a material at the workbench (slabs, stairs, walls, fences, gates), and the special pieces
// (workbench, torch, ladder, door). None of these are generated; they live in their own block id range from
// BUILD_BASE so the Block enum stays as it was, and their items from ITEM_BUILD0.
// Headless: tables, names, items, shapes and boxes (build_core.cpp). Placing and using them: build.cpp.
#include "blocks.h"
#include "build_data.h"
#include <string>

// ---------------- block ids ----------------
constexpr int BUILD_BASE = 4096;
constexpr int CUBE0 = BUILD_BASE;               // built cubes: stone k variant v at CUBE0 + 3k + v
constexpr int B_THATCH = CUBE0 + 200, B_DAUB = CUBE0 + 201;
constexpr int B_PLANKS0 = CUBE0 + 202;          // + wood w: each wood's own planks (BUILD_WOOD_LOG)
constexpr int CUBE_END = B_PLANKS0 + BUILD_WOODS;
static_assert(CUBE_END <= CUBE0 + 256, "built cubes past their item range");
constexpr int SPEC0 = BUILD_BASE + 256;         // special pieces
constexpr int B_WORKBENCH = SPEC0, B_TORCH = SPEC0 + 1, B_CHEST = SPEC0 + 2, B_BASKET = SPEC0 + 3;
constexpr int B_LADDER0 = SPEC0 + 4;            // + facing (the wall it hangs on: 0 -z, 1 +x, 2 +z, 3 -x)
constexpr int B_JAR = SPEC0 + 8, B_LANTERN = SPEC0 + 9, B_GLASS = SPEC0 + 10, B_PANE = SPEC0 + 11;
constexpr int B_FARMLAND = SPEC0 + 12, B_FARMLAND_WET = SPEC0 + 13, B_QUERN = SPEC0 + 14;  // (phase 8)
constexpr int B_DOOR0 = SPEC0 + 16;             // + upper * 8 + open * 4 + facing
constexpr int B_TRAP0 = SPEC0 + 32;             // trapdoor: + top * 8 + open * 4 + facing (the hinge side)
constexpr int B_SKEP = SPEC0 + 48, B_SKEP_FULL = SPEC0 + 49;
constexpr int B_SCARECROW = SPEC0 + 50, B_COMPOST_BIN = SPEC0 + 51;
constexpr int B_HABITAT = SPEC0 + 52;  // (v107) a habitat post: wild creatures settle where their conditions are built  // a straw hive, empty and with bees in it
constexpr int B_CROP0 = SPEC0 + 64;             // planted crop c at stage s (0 sprout, 1 seedling, 2 half grown, 3 ripe): + c * 4 + s
constexpr int SPEC_END = B_CROP0 + FARM_CROPS * 4;
static_assert(SPEC_END <= BUILD_BASE + 512, "special pieces run into the shaped blocks");
constexpr int SHAPE0 = BUILD_BASE + 512;        // shaped: SHAPE0 + material * 16 + form
// forms
enum Form : int {
    F_SLAB = 0, F_SLAB_TOP = 1,
    F_STAIRS = 2,      // + facing (the high side): 2..5
    F_STAIRS_TOP = 6,  // upside down + facing: 6..9
    F_POST = 10,       // wall (stone) or fence (wood): joins its neighbours
    F_GATE = 11,       // + axis (0: spans x, 1: spans z) + open * 2: 11..14 (wood only)
    F_FORMS = 16
};
// materials
enum MatFamily : uint8_t { MF_WOOD, MF_STONE, MF_SOFT };
struct BuildMat { BlockId cube; uint16_t tile; uint8_t family; const char* name; };
constexpr int MAT_PLANKS = 0, MAT_COBBLE = 1, MAT_THATCH = 2, MAT_DAUB = 3, MAT_STONE0 = 4;  // stone k: raw 4+3k, bricks 5+3k, smooth 6+3k
constexpr int MAT_WOOD0 = MAT_STONE0 + 3 * BUILD_STONES;  // + wood w: its planks
constexpr int BUILD_MATS = MAT_WOOD0 + BUILD_WOODS;
constexpr int SHAPE_END = SHAPE0 + BUILD_MATS * F_FORMS;
constexpr int BLOCK_MAX_USED = SHAPE_END;
static_assert(BLOCK_MAX_USED <= BLOCK_MAX, "built blocks past BLOCK_MAX");
static_assert(CUBE0 + 3 * BUILD_STONES <= B_THATCH, "stone variants overlap");
extern BuildMat BUILD_MAT[BUILD_MATS];

inline BlockId stoneVariant(int k, int v) { return (BlockId)(CUBE0 + 3 * k + v); }
inline bool isBuilt(BlockId b) { return b >= BUILD_BASE && b < BLOCK_MAX_USED; }
inline bool isBuiltCube(BlockId b) { return b >= CUBE0 && b < CUBE_END; }
inline bool isShaped(BlockId b) { return b >= SHAPE0 && b < SHAPE_END; }
inline int shapeMat(BlockId b) { return (b - SHAPE0) / F_FORMS; }
inline int shapeForm(BlockId b) { return (b - SHAPE0) % F_FORMS; }
inline BlockId shapedBlock(int mat, int form) { return (BlockId)(SHAPE0 + mat * F_FORMS + form); }
inline bool isLadder(BlockId b) { return b >= B_LADDER0 && b < B_LADDER0 + 4; }
inline bool isDoor(BlockId b) { return b >= B_DOOR0 && b < B_DOOR0 + 16; }
inline bool isTrapdoor(BlockId b) { return b >= B_TRAP0 && b < B_TRAP0 + 16; }
inline bool isContainer(BlockId b) { return b == B_CHEST || b == B_BASKET || b == B_JAR; }
inline int containerSlots(BlockId b) { return b == B_CHEST ? 24 : b == B_BASKET ? 9 : b == B_JAR ? 6 : 0; }
inline bool isFarmland(BlockId b) { return b == B_FARMLAND || b == B_FARMLAND_WET; }
inline bool isCrop(BlockId b) { return b >= B_CROP0 && b < B_CROP0 + FARM_CROPS * 4; }
inline int cropKind(BlockId b) { return (b - B_CROP0) / 4; }
inline int cropStage(BlockId b) { return (b - B_CROP0) % 4; }
inline BlockId cropBlock(int c, int s) { return (BlockId)(B_CROP0 + c * 4 + s); }
inline BlockId cropWild(int c) { return (BlockId)(B_WILD_WHEAT + c); }  // the wild plant (and its item: the seed)
inline int cropOfSeed(int item) { for (int c = 0; c < FARM_CROPS; c++) if (blockItem(cropWild(c)) == item) return c; return -1; }
inline bool isSaplingBlock(BlockId b) { return (b >= B_SAPLINGS_FIRST && b <= B_SAPLINGS_LAST) || (b >= B_SAPLINGS2_FIRST && b <= B_SAPLINGS2_LAST); }
inline bool isGlassy(BlockId b) { return b == B_GLASS || b == B_PANE; }  // drawn with the see-through (cut-out) faces
inline bool isGate(BlockId b) { return isShaped(b) && shapeForm(b) >= F_GATE && shapeForm(b) < F_GATE + 4; }
inline bool isPostLike(BlockId b) { return isShaped(b) && shapeForm(b) >= F_POST && shapeForm(b) < F_GATE + 4; }
inline int buildEmit(BlockId b) { return b == B_TORCH ? 14 : b == B_LANTERN ? 15 : 0; }
static_assert(B_TORCH == 4096 + 257 && B_LANTERN == 4096 + 265, "blockEmit in blocks.h names the torch and lantern by number");

// ---------------- items ----------------
constexpr int ITEM_BUILD0 = 20000;
constexpr int IT_WORKBENCH = ITEM_BUILD0 + 256, IT_TORCH = ITEM_BUILD0 + 257, IT_LADDER = ITEM_BUILD0 + 258, IT_DOOR = ITEM_BUILD0 + 259;
constexpr int IT_GLASS = ITEM_BUILD0 + 260, IT_PANE = ITEM_BUILD0 + 261, IT_CHEST = ITEM_BUILD0 + 262, IT_BASKET = ITEM_BUILD0 + 263;
constexpr int IT_JAR = ITEM_BUILD0 + 264, IT_LANTERN = ITEM_BUILD0 + 265, IT_TRAPDOOR = ITEM_BUILD0 + 266;
constexpr int IT_FLOUR = ITEM_BUILD0 + 267, IT_BREAD = ITEM_BUILD0 + 268, IT_QUERN = ITEM_BUILD0 + 269;
constexpr int IT_HOE0 = ITEM_BUILD0 + 270;  // hoes: stone, copper, bronze, iron (tier 1..4)
constexpr int IT_STONE_HOE = IT_HOE0, IT_COPPER_HOE = IT_HOE0 + 1, IT_BRONZE_HOE = IT_HOE0 + 2, IT_IRON_HOE = IT_HOE0 + 3;
// Field tools (one kind each, they wear like other tools): shears, fishing rod, chisel, saw, sickle, cast net, bug net
constexpr int IT_SHEARS = ITEM_BUILD0 + 274, IT_FISHING_ROD = ITEM_BUILD0 + 275, IT_CHISEL = ITEM_BUILD0 + 276, IT_SAW = ITEM_BUILD0 + 277;
constexpr int IT_SICKLE = ITEM_BUILD0 + 278, IT_CAST_NET = ITEM_BUILD0 + 279, IT_BUG_NET = ITEM_BUILD0 + 280;
constexpr int IT_SWARM = ITEM_BUILD0 + 281, IT_SKEP = ITEM_BUILD0 + 282;  // a caught swarm of bees, and a straw hive
// v91: the lead (put on an animal, it follows you; on a fence post it stays), the shepherd's crook, the bucket
constexpr int IT_LEAD = ITEM_BUILD0 + 283, IT_CROOK = ITEM_BUILD0 + 284, IT_BUCKET = ITEM_BUILD0 + 285, IT_BUCKET_WATER = ITEM_BUILD0 + 286;
// v98: compost and its bin, the scarecrow, and fruit and nuts picked from trees in season
constexpr int IT_COMPOST = ITEM_BUILD0 + 287, IT_SCARECROW = ITEM_BUILD0 + 288, IT_COMPOST_BIN = ITEM_BUILD0 + 289;
constexpr int IT_APPLE = ITEM_BUILD0 + 290, IT_CHERRIES = ITEM_BUILD0 + 291, IT_OLIVES = ITEM_BUILD0 + 292, IT_NUTS = ITEM_BUILD0 + 293;
constexpr int IT_DATES = ITEM_BUILD0 + 294, IT_COCONUT = ITEM_BUILD0 + 295, IT_BANANA = ITEM_BUILD0 + 296;
constexpr int IT_HABITAT = ITEM_BUILD0 + 297;
inline bool isFieldTool(int id) { return (id >= IT_SHEARS && id <= IT_BUG_NET) || id == IT_CROOK; }
inline int fieldToolLife(int id) {
    static const int L[7] = {200, 150, 150, 300, 200, 60, 100};
    return id == IT_CROOK ? 300 : isFieldTool(id) ? L[id - IT_SHEARS] : 0;
}
constexpr int TOOL_SAW_ITEM = 100;  // BenchOpt.tool: needs the saw (an item, not a tool kind)
inline bool isHoe(int id) { return id >= IT_HOE0 && id < IT_HOE0 + 4; }
inline int hoeTier(int id) { return 1 + (id - IT_HOE0); }
constexpr int ITEM_SHAPE0 = ITEM_BUILD0 + 300;  // + material * 4 + kind (0 slab, 1 stairs, 2 wall or fence, 3 gate)
enum ShapeKind { SK_SLAB, SK_STAIRS, SK_POST, SK_GATE };
constexpr int ITEM_BUILD_END = ITEM_SHAPE0 + BUILD_MATS * 4;
inline int cubeItem(BlockId b) { return ITEM_BUILD0 + (b - CUBE0); }
inline int shapeItem(int mat, int kind) { return ITEM_SHAPE0 + mat * 4 + kind; }
inline bool isBuildItem(int id) { return id >= ITEM_BUILD0 && id < ITEM_BUILD_END; }
bool buildItemValid(int id);
const char* buildItemName(int id);
BlockId buildItemBlock(int id);  // the block it places (its first form; build.cpp turns it to face the player)
int buildItemMat(int id);        // shaped items: the material, -1 otherwise
int buildItemKind(int id);       // shaped items: ShapeKind, -1 otherwise
int buildItemTile(int id);       // the tile its icon shows
// The item a material's whole block is (for the workbench): planks, cobble, a raw stone, bricks, smooth ...
int matCubeItem(int mat);
// The material a placed whole block belongs to (-1: none), for joining two slabs into a block
int matOfCube(BlockId b);
BlockId woodLog(int w);  // the log wood w's planks are sawn from

// The workbench: what can be made from one item put on the bench (and the fixed recipes for the special pieces).
struct BenchOpt { int out, outN, inItem, inN, tool; const char* what; int in2 = -1, in2N = 0; };
int benchOptions(int item, BenchOpt* out, int max);  // shapes and stone dressing for this item
int benchFixed(BenchOpt* out, int max);              // door and the rest, from planks and sticks

// Fill BLOCKS past B_COUNT (called once from blocks.cpp at start-up).
void buildFillBlocks();

// ---------------- shapes ----------------
struct PBox { float x0, y0, z0, x1, y1, z1; int tileTop, tileSide; };
// Whether the block next to a post (wall or fence) or a pane makes it reach out that way.
inline bool joins(BlockId n) { return isPostLike(n) || opaqueBlock(n) || isGlassy(n); }
// Boxes of a part block in its cell (0..1; tall walls and fences reach 1.5 when 'collide'). nb(dx, dz): the block
// beside it on the same level. collide: the boxes you bump into (none for torches, ladders and open gates);
// otherwise the boxes to draw. Returns the count (at most 8).
int partBoxesImpl(BlockId b, const BlockId side[4], bool collide, PBox* out);
template <class NB> int partBoxes(BlockId b, NB nb, bool collide, PBox* out) {
    BlockId s[4] = {B_AIR, B_AIR, B_AIR, B_AIR};
    if (isPostLike(b) || b == B_PANE) { s[0] = nb(0, -1); s[1] = nb(1, 0); s[2] = nb(0, 1); s[3] = nb(-1, 0); }
    return partBoxesImpl(b, s, collide, out);
}

// ---------------- crops and trees (phase 8) ----------------
// What each crop likes, on the climate's 0..1 temperature scale (snow lies below about 0.15, the tropics are above
// about 0.66) and its 0..1 yearly rain. Tender crops die in a frost; rice wants its field wet.
struct CropDef { const char* name; float tMin, tLo, tHi, tMax, rLo, rHi; bool tender, paddy; float days; };
extern const CropDef CROP_DEF[FARM_CROPS];
// The growing conditions at a plot and how fast it grows there (fraction of the way to ripe per world day).
struct GrowCond { float temp, rain; bool watered, frost; float fert = 1; float light = 1; };  // fert: the soil's fertility 0..1.2; light: the day's length (0 midwinter's short days .. 1; v124)
struct GrowRate { float perDay; float tempF, rainF; bool dies; };
GrowRate cropRate(int crop, const GrowCond& c);  // crop -1: a sapling (any tree, 5 days in a mild season)
std::string growReason(int crop, const GrowCond& c, float progress);  // what the player is told on a right click

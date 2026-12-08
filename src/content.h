#pragma once
// ============================================================================================================
// Content framework: the tech tree's items, blocks, recipes and stations as data tables.
// ============================================================================================================
// Each builder adds ONE file, src/content_<chunk>.cpp (headless: include only "content.h"), with tables and a
// CONTENT_CHUNK(...) line at the bottom. Nothing else needs editing: build.ps1 and tests/run_tests.bat pick up every
// src/content*.cpp, and the game finds the chunk when it starts (static registration, resolved by contentInit()).
//
// ID RANGES (stable: saves store them; append, never renumber)
//   items   B1 5000-5599  B2 5600-6199  B3 6200-6799  B4 6800-7399  B5 7400-7989  (7990-7999: tests/core_test.cpp)
//   blocks  B1 3000-3199  B2 3200-3399  B3 3400-3599  B4 3600-3799  B5 3800-3999  (4000-4089 spare, 4090-4095 tests)
//           (the generated blocks end at B_COUNT, below 3000; the farming/building thread owns 4096 on)
//   atlas   tiles 1280-2047 (768) are painted at start-up from the generic patterns below (CT_*); the farming thread's
//           tools/building.py owns 1024-1279 (the generated atlas must end by 1280: atlas.cpp checks). Icons are never in the atlas: each item is a tinted generic shape
//           (IC_*) drawn by the UI.
//
// REFERRING TO ITEMS: anywhere a recipe names an item (CRef) give either a game id (IT_PLANKS, blockItem(B_PEAT),
//   5012) or a tree.json id as a string ("bark", "cord", "planks"). Strings resolve at start-up against every
//   chunk's items (their `tree` field) and the built game's items; a recipe whose item is not built yet (another
//   chunk) is hidden, and listed by contentUnresolved(). Groups start with '#': "#log" (any log), "#planks" (any
//   wood's planks), "#rock" (any quarried rock or cobble), "#gem", "#flower", "#sapling", "#ore", or any tag an
//   item declares (CItem::tag, e.g. "#dye").
//
// HOW TO ADD ...
//   an item:     cMat(5010, "bark", "Bark", IC_STRIPS, 0x7a5434, "Peeled from logs: tannin and tinder")
//                cFood(5011, "nuts", "Nuts", IC_NUTS, 0x9a6a3a, food(8, 0, 2, 6, 4), "Shaken from hazel trees")
//                cFuel(5012, "", "Peat brick", IC_BRICK, 0x3a2a1a, 120, 1, "Dried peat: a slow fire")
//                cTool(5013, "hidescraper", "Hide scraper", IC_BLADE, 0xd8d0c0, TOOL_KNIFE, 1, 150, "...")
//                cMed(5014, "salve", "Herb salve", IC_JAR, 0x6a9a4a, surv::S_WOUND, "...")   (cures a sickness)
//                cWear(5015, "", "Wool cap", IC_CLOTH, 0x9a8a7a, 0, 0.02f, 4, "...")      (part 0..3, cut, warmth)
//                then chain extras: .stack(16) .left(IT_POT) .group("dye") .col2(0x...)
//   a block:     the item: cPlace(5020, "crate", "Crate", 3001, "Keeps 12 stacks")
//                the block: {3001, 5020, "Crate", CF_BOX, CT(CT_CRATE, 0x9a7044), CT(CT_CRATE, 0x9a7044), 1.5f,
//                            TOOL_AXE}   then optional fields in order: emit (0-15), use (CU_*), useArg, solid, flammable
//                e.g. a lamp: {3002, 5021, "Oil lamp", CF_SMALL, CT(CT_LAMP, 0xe0a040), CT(CT_LAMP, 0xe0a040), 0.3f,
//                              TOOL_NONE, 13}
//   a recipe:    {"Crate", 5020, 1, {{IT_PLANKS, 6}, {"cord", 1}}, AT_BENCH, TOOL_AXE}
//                (fields: name, out, outN, up to 6 inputs, where (AT_HAND, AT_BENCH, AT_ANVIL or a station's item),
//                 tool kind, min tool tier, a tool ITEM needed but not used up (e.g. IT_SAW, or "boneneedle"), hint)
//   a MAKE station (a block whose right-click opens a list of its recipes, like the workbench's Make tab):
//                {5030 /*its item*/, ST_MAKE, "Loom", "Weave thread into cloth."}
//                and recipes with at = 5030.
//   a PROCESS station (input slots, optional fuel, outputs, a timer per recipe; runs while its chunk is loaded):
//                {5031, ST_PROCESS, "Lime kiln", "Burns limestone to quicklime.", 1 /*inputs*/, true /*fuel*/,
//                 0 /*heat bonus*/, NEED_NONE, 0}
//                and process recipes: {5031, {{"#limestone", 2}}, 5040, 1, 30.0f /*seconds*/, 2 /*heat*/}
//                (fields: station, up to 2 inputs, out, outN, seconds, min heat, byproduct, byproductN, name)
//                A station may need something next to it: NEED_WATER (water beside it), NEED_BLOCK (block id
//                needArg within 1 block, e.g. a water wheel), NEED_SKY (open sky above), NEED_FIRE (a lit campfire,
//                smelter or lava within 1 block). Process recipes may also run at AT_CAMPFIRE (laid on the fire, one
//                input) and AT_SMELTER (one input, heat 2 means it needs charcoal or coal).
//   finally:     CONTENT_CHUNK(b1, CONTENT_ARR(ITEMS), CONTENT_ARR(BLOCKS_), CONTENT_ARR(RECIPES_), CONTENT_ARR(STATIONS_),
//                              CONTENT_ARR(PROCS_));   (CONTENT_NONE in place of an empty table)
//
// FUEL AND HEAT: heat 1 a wood fire, 2 charcoal or coal (smelting copper), 3 forced draft / coke (iron, steel),
//   4 electric arc. A station burns its fuel slot; its heat is the fuel's heat plus the station's bonus.
// ============================================================================================================
#include "blocks.h"
#include "pack.h"
#include "survival.h"
#include <cstdint>
#include <string>
#include <vector>

// ---------------- ranges ----------------
constexpr int CONTENT_ITEM0 = 5000, CONTENT_ITEM_END = 8000;
constexpr int CBLOCK0 = 3000, CBLOCK_END = 4096;
constexpr int CB_B1 = 3000, CB_B2 = 3200, CB_B3 = 3400, CB_B4 = 3600, CB_B5 = 3800;
constexpr int CONTENT_TILE0 = 1280, CONTENT_TILE_END = 2048;  // (2048: the texture-layer limit of common GPUs)
static_assert(B_COUNT <= CBLOCK0, "the generated blocks reach the content blocks");
static_assert(ID_BLOCK_HI + B_COUNT <= CONTENT_ITEM0, "block items reach the content items");
inline bool isContentItem(int id) { return id >= CONTENT_ITEM0 && id < CONTENT_ITEM_END; }
inline bool isContentBlock(int b) { return b >= CBLOCK0 && b < CBLOCK_END; }

// ---------------- icons: generic shapes, tinted ----------------
enum CIcon : uint8_t {
    IC_LUMP, IC_INGOT, IC_BAR, IC_POWDER, IC_JAR, IC_BOTTLE, IC_PLANK, IC_BLOCK, IC_TOOL, IC_DEVICE,
    IC_FOOD, IC_CLOTH, IC_GEM, IC_ROD, IC_COIL, IC_SHEET, IC_GEAR, IC_PIPE, IC_ROPE, IC_LAMP,
    IC_POT, IC_BOWL, IC_LEAF, IC_PAPER, IC_BRICK, IC_STRIPS, IC_NUTS, IC_BLADE, IC_NEEDLE, IC_BAG,
    IC_CHAIR, IC_TABLE, IC_BOX, IC_FLAG, IC_INSTRUMENT, IC_WHEEL, IC_FRAME, IC_CANDLE, IC_SHELL, IC_LIQUID,
    IC_COUNT
};
// ---------------- block textures: an atlas tile, or a generic pattern tinted (painted at start-up) ----------------
enum CTex : uint8_t {
    CT_PLAIN, CT_PLANKS, CT_BRICK, CT_SMOOTH, CT_TILES, CT_METAL, CT_CRATE, CT_WEAVE, CT_GLASS, CT_MACHINE,
    CT_LAMP, CT_CLOTH, CT_ROUGH, CT_LOGS, CT_SHELF, CT_PANEL, CT_GRID, CT_SPECKLE, CT_COUNT
};
using TexRef = uint32_t;  // < 0x10000: an atlas tile (Tex, or a build tile); else CT() below
constexpr TexRef CT(int pattern, uint32_t rgb) { return 0x80000000u | ((uint32_t)pattern << 24) | (rgb & 0xFFFFFF); }

// ---------------- references ----------------
struct CRef {
    int id = -1;
    const char* tree = nullptr;
    CRef() {}
    CRef(int i) : id(i) {}
    CRef(const char* t) : tree(t) {}
};
constexpr int AT_HAND = -1, AT_BENCH = -2, AT_ANVIL = -3, AT_CAMPFIRE = -4, AT_SMELTER = -5;
struct CIn { CRef item; int n = 0; };

// ---------------- items ----------------
enum CKind : uint8_t { CK_MATERIAL, CK_FOOD, CK_DRINK, CK_FUEL, CK_TOOL, CK_WEAR, CK_PLACE, CK_MEDICINE };
struct CItem {
    int id = -1;
    const char* tree = "";      // tree.json id ("" none)
    const char* name = "?";
    uint8_t kind = CK_MATERIAL;
    uint8_t icon = IC_LUMP;
    uint32_t color = 0x808080, color2 = 0;  // tint (0xRRGGBB); color2: the accent (0: a darker shade of color)
    int stackN = 64;
    const char* desc = "";
    const char* tags = "";      // space-separated groups ("dye fabric")
    surv::Food food{};          // food, drink, medicine
    int cures = -1;             // medicine: the sickness it ends (surv::Sick)
    int leftover = -1;          // given back after eating or drinking (a pot, a bottle)
    float burn = 0; uint8_t heat = 0;            // fuel: seconds, heat level
    uint8_t toolKind = TOOL_NONE, tier = 0; int life = 0;  // tool
    int8_t wearPart = -1; float cut = 0, warmth = 0;       // wearable: 0 head 1 body 2 legs 3 feet
    int block = -1;             // placeable: the block it places
    CItem& stack(int n) { stackN = n; return *this; }
    CItem& left(int item) { leftover = item; return *this; }
    CItem& group(const char* t) { tags = t; return *this; }
    CItem& col2(uint32_t c) { color2 = c; return *this; }
    CItem& asFuel(float secs, int h) { burn = secs; heat = (uint8_t)h; return *this; }
    CItem& place(int b) { block = b; return *this; }
};
inline surv::Food food(float hunger, float thirst = 0, float staple = 0, float protein = 0, float produce = 0, float salt = 0) {
    return surv::Food{hunger, thirst, staple, protein, produce, salt, 0, 0, false};
}
CItem cMat(int id, const char* tree, const char* name, int icon, uint32_t color, const char* desc);
CItem cFood(int id, const char* tree, const char* name, int icon, uint32_t color, surv::Food f, const char* desc);
CItem cDrink(int id, const char* tree, const char* name, int icon, uint32_t color, surv::Food f, const char* desc);
CItem cMed(int id, const char* tree, const char* name, int icon, uint32_t color, int cures, const char* desc);
CItem cFuel(int id, const char* tree, const char* name, int icon, uint32_t color, float secs, int heat, const char* desc);
CItem cTool(int id, const char* tree, const char* name, int icon, uint32_t color, int toolKind, int tier, int life, const char* desc);
CItem cWear(int id, const char* tree, const char* name, int icon, uint32_t color, int part, float cut, float warmth, const char* desc);
CItem cPlace(int id, const char* tree, const char* name, int block, const char* desc);  // icon from the block (or set .icon)

// ---------------- blocks ----------------
enum CForm : uint8_t {
    CF_CUBE,    // a full block
    CF_SLAB,    // the lower half
    CF_CARPET,  // a thin layer on the floor (walk over it)
    CF_TABLE,   // a top on four legs
    CF_CHAIR,   // a seat with a back
    CF_BOX,     // a box a little smaller than the cell (crate, chest of drawers)
    CF_SMALL,   // a small thing on the floor (lamp, pot, vase)
    CF_POST,    // an upright post (lamp post, sign)
    CF_PANEL,   // a thin upright panel (painting, banner, sign board)
    CF_STATION, // a work station: a body with a worktop
    CF_TALL,    // a tall cabinet (wardrobe, bookcase): full cell
    CF_CROSS,   // crossed sprites like a plant (walk through)
    CF_COUNT
};
// What a right-click on the block does.
enum CUse : uint8_t {
    CU_NONE,
    CU_STATION,   // a MAKE or PROCESS station (filled in from the station table)
    CU_STORAGE,   // keeps useArg stacks, like a chest
    CU_SIT,       // sit for a moment: a little rest
    CU_TIME,      // tells the time (sundial, clock); useArg 1: only under the open sky
    CU_SEASON,    // tells the season and the days to the next one
    CU_TEXT,      // shows its item's description
    CU_MUSIC,     // plays a note
};
struct CBlock {
    int id = -1, item = -1;
    const char* name = "?";
    uint8_t form = CF_CUBE;
    TexRef top = TX_PLANKS, side = TX_PLANKS;
    float hardness = 1.0f;
    uint8_t tool = TOOL_NONE;
    uint8_t emit = 0;          // light 0..15
    uint8_t use = CU_NONE;
    int useArg = 0;            // CU_STORAGE: slots
    bool solid = true;         // false: walk through (carpet, cross)
    bool flammable = false;
    uint8_t warmth = 0;        // warms the player within 5 blocks (+degrees on the 0..100 scale); a heater station
                               // only while it burns
};

// ---------------- recipes (made at once from the pack) ----------------
struct CRecipe {
    const char* name = "?";
    CRef out; int outN = 1;
    CIn in[6];
    CRef at = CRef(AT_HAND);
    uint8_t tool = TOOL_NONE, tier = 0;
    CRef toolItem;             // an item needed in the pack, not used up (-1: none)
    const char* hint = "";
};

// ---------------- stations ----------------
enum CStationType : uint8_t { ST_MAKE, ST_PROCESS };
enum CNeed : uint8_t { NEED_NONE, NEED_WATER, NEED_BLOCK, NEED_SKY, NEED_FIRE, NEED_LOG, NEED_SALTWATER,
                       NEED_CUSTOM,  // NEED_CUSTOM: asked of the world hooks below (needArg is the hook's own)
                       NEED_POWER /* needArg: the mechanical power it takes (content_b4.h) */ };
struct CStation {
    CRef item;                 // the station's item (its block is the item's block)
    uint8_t type = ST_MAKE;
    const char* name = "?";
    const char* help = "";
    uint8_t inputs = 1;        // PROCESS: input slots (1 or 2)
    bool fuel = false;         // PROCESS: burns fuel
    uint8_t heatBonus = 0;     // added to the fuel's heat (a bellows)
    uint8_t need = NEED_NONE;
    int needArg = 0;           // NEED_BLOCK: the block id
    const char* needText = ""; // what to tell the player when the need is not met
    bool heater = false;       // PROCESS: burns its fuel whenever it has some (a hearth, a brazier), recipe or not
    CRef also;                 // PROCESS: also runs this other station's recipes (a better kiln runs the first kiln's)
};
struct CProc {
    CRef at;                   // a PROCESS station's item, AT_CAMPFIRE or AT_SMELTER
    CIn in[2];                 // none at all: it makes its output from nothing over time (a well, a salt pan)
    CRef out; int outN = 1;
    float secs = 10;
    uint8_t heat = 0;          // the heat it needs (fuelled stations)
    CRef out2; int out2N = 0;  // a byproduct
    const char* name = nullptr;
};

// ---------------- registration ----------------
struct ContentChunk {
    const char* name;
    const CItem* items; int nItems;
    const CBlock* blocks; int nBlocks;
    const CRecipe* recipes; int nRecipes;
    const CStation* stations; int nStations;
    const CProc* procs; int nProcs;
};
struct ContentReg { explicit ContentReg(const ContentChunk& c); };
#define CONTENT_ARR(a) a, (int)(sizeof(a) / sizeof(a[0]))
#define CONTENT_NONE nullptr, 0
#define CONTENT_CHUNK(nm, ...) static ContentReg s_contentReg_##nm(ContentChunk{#nm, __VA_ARGS__})
// Extra drops when a block is broken (gathering): blocks first..last (last 0: just first), the item held must be of
// tool kind `tool` (TOOL_NONE: anything) or be `held` (an item, -1 any); chance 0..1; replace: instead of its own drop.
struct CDrop { int first, last; uint8_t tool; CRef held; CRef item; int n; float chance; bool replace; };
struct ContentDrops { const char* name; const CDrop* drops; int n; };
struct ContentDropReg { explicit ContentDropReg(const ContentDrops& d); };
#define CONTENT_DROPS(nm, arr) static ContentDropReg s_contentDrops_##nm(ContentDrops{#nm, CONTENT_ARR(arr)})
// Item tags with a built-in effect: "music" (right-click in the hand plays a note), "firework" (used up with a bang),
// "firestarter" (lights a campfire like flint), "umbrella" (held, the rain doesn't wet you).

// ============================================================================================================
// The game side (used by the hooks in blocks.cpp, recipes, ui.cpp, station and world code, and by tests)
// ============================================================================================================
void contentInit();                       // resolve every chunk (idempotent; cheap once done)
const CItem* contentItem(int id);         // null: not a content item
const CBlock* contentBlockDef(int b);
const CStation* contentStationAt(int block);  // the station a placed block is (null: none)
int contentStationItem(const CStation& s);
int contentResolve(const CRef& r);        // game id, or -1 (unknown), or a group (<= -100)
const std::vector<std::string>& contentUnresolved();
int contentCount();                       // items registered
bool contentValid(int id);
const char* contentName(int id);
int contentStack(int id);
BlockId contentItemBlock(int id);
int contentToolKind(int id);
int contentToolTier(int id);
int contentToolLife(int id);
const surv::Food* contentFood(int id);
int contentLeftover(int id);              // -1 none
int contentCures(int id);                 // -1 none
int contentWearPart(int id);              // -1 not worn
float contentWearCut(int id);
float contentWearWarmth(int id);
// Fuel of any item (built or content): seconds and heat (0: not fuel).
float contentFuelSecs(int item, int* heat);
// Groups and counting in a pack: a recipe input may be a group.
bool contentInGroup(int group, int item);
int contentHave(Pack& p, int ref);        // ref: a game id or a group
bool contentTake(Pack& p, int ref, int n);
std::string contentRefName(int ref);      // an item's or group's name for the lists

// Recipes. Lists hold indexes into one table of every resolved recipe.
struct CRecipeR { const CRecipe* src; int out, outN, at, tool, tier, toolItem; int in[6], inN[6]; };
const std::vector<CRecipeR>& contentRecipes();
void contentRecipesAt(int at, std::vector<int>& out);  // AT_HAND, AT_BENCH, AT_ANVIL or a station's item
const char* contentCraftBlocked(Pack& p, int recipe);
bool contentCraft(Pack& p, int recipe, std::string& msg);  // make one: all or nothing
std::string contentInputsText(int recipe);

// Process recipes.
struct CProcR { const CProc* src; int at; int in[2], inN[2]; int out, outN, out2, out2N; float secs; int heat; };
const std::vector<CProcR>& contentProcs();
int contentCampfireOut(int item, float* secs);   // laid on the campfire: -1 nothing
int contentSmeltOut(int item, bool* needHot);    // in the smelter: -1 nothing
bool contentProcInput(int stationItem, int item);  // can this go in the station's input slots
bool contentStationRuns(const CStation& st, int at);  // does this station run the recipes of station item `at`
// A PROCESS station's state and one step of its work (headless; the world calls it while the chunk is loaded).
struct CProcState {
    Slot in[2], fuel, out[2];
    float prog = 0, burn = 0, burnMax = 0;
    uint8_t heat = 0;          // heat of the fuel now burning
    int16_t job = -1;          // the process recipe running (-2: just loaded, the inputs pick it and progress is kept)
};
// ok: the station's need is met. Returns the status line (nullptr: working).
const char* contentProcTick(const CStation& st, CProcState& s, float dt, bool ok);
int contentProcJob(const CStation& st, const CProcState& s);  // the recipe that would run (-1 none)
void contentProcSlots(CProcState& s, std::vector<Slot>& out);  // everything in it (when broken)

// Pixels (headless): a content item's 16x16 icon and the painted tiles (RGBA, full range 0..255).
void contentIconPixels(int item, uint8_t out[16 * 16 * 4]);
void contentTilePixels(int tile, uint8_t out[16 * 16 * 4]);  // tiles CONTENT_TILE0 on
int contentTile(TexRef t);           // the atlas tile for a texture reference
int contentTilesUsed();              // painted tiles in use (from CONTENT_TILE0)
// Boxes of a content block (for build.h's partBoxes): returns the count.
struct PBox;
int contentPartBoxes(BlockId b, bool collide, PBox* out);
void contentPaintAtlas(uint8_t* px, int rows);
// Drops for a broken block (pairs of item, count); returns true if they replace the block's own drop. rnd: 0..1 each.
bool contentDrops(BlockId b, int held, float (*rnd)(), std::vector<std::pair<int, int>>& out);
bool contentHasTag(int item, const char* tag);
int contentBlockWarmth(BlockId b);  // atlas.cpp: paint the pattern tiles (colours halved)

// ---------------- the world side (world_content.cpp; not headless) ----------------
#include <cstdio>
#include <unordered_map>
extern std::unordered_map<int64_t, CProcState> g_cproc;  // PROCESS stations by block key
void contentWorldUpdate(float dt);                        // run the PROCESS stations in loaded chunks
bool contentUse(int x, int y, int z);                     // RMB on a content block with a use (station.cpp)
bool contentUseHeld(int held);                            // RMB with a content item in hand (music, fireworks)
float contentWarmthAt(int x, int y, int z, BlockId b);    // warmth of a block there now (needs.cpp)
void contentGone(int64_t key, int x, int y, int z);       // a content station was broken: contents come out
void contentShiftClick(Slot& sl);                         // shift-click in the pack while one is open
std::string contentHint(int x, int y, int z);             // the line under the crosshair
bool contentNeedMet(const CStation& st, int x, int y, int z);
const char* contentStatus(int64_t key);                   // a PROCESS station's status (nullptr: working)
void contentSave(FILE* f);
bool contentLoad(FILE* f);
void contentClear();
// World hooks (not headless): a chunk's world file (src/world_<chunk>.cpp, listed in build.ps1) may register them.
// need: a NEED_CUSTOM station's need here (return -1: not mine, 0 unmet, 1 met); useBlock: right-click on a content
// block, before its CU_ use (true: handled); useOn: right-click with an item in hand on any block, before stations and
// campfires get it (true: handled); useHeld: right-click with an item in hand, after everything else (true: handled);
// update: every frame with the PROCESS stations. Any pointer may be null.
struct ContentHooks {
    const char* name;
    int (*need)(const CStation& st, int x, int y, int z);
    bool (*useBlock)(int x, int y, int z);
    bool (*useOn)(int held, int x, int y, int z);
    bool (*useHeld)(int held);
    void (*update)(float dt);
};
bool contentUseOn(int held, int x, int y, int z);  // play.cpp: the hooks' useOn
struct ContentHookReg { explicit ContentHookReg(const ContentHooks& h); };
#define CONTENT_HOOKS(nm, ...) static ContentHookReg s_contentHooks_##nm(ContentHooks{#nm, __VA_ARGS__})

// ---------------- world hooks: a chunk's own world-side code (src/world_<chunk>.cpp: not headless) ----------------
// world_content.cpp calls every registered hook; a hook ignores what isn't its own. Any pointer may be null.
struct ContentWorldHook {
    const char* name;
    uint32_t saveTag;                                       // its own tagged save section (0: saves nothing)
    void (*update)(float dt);                               // every frame (and through slept time)
    int (*need)(const CStation& st, int x, int y, int z);   // -1: not its business; 0: unmet; 1: met
    bool (*use)(int x, int y, int z);                       // RMB on a content block: true = handled
    bool (*useHeld)(int held);                              // RMB with a content item in hand: true = handled
    void (*placed)(int x, int y, int z, BlockId b);         // the player placed a content block
    void (*gone)(int64_t key, int x, int y, int z);         // a content station was broken
    bool (*hint)(int x, int y, int z, std::string& out);    // the line under the crosshair: true = use out
    void (*save)(FILE* f);
    bool (*load)(FILE* f);
    void (*clear)();
};
struct ContentWorldHookReg { explicit ContentWorldHookReg(const ContentWorldHook& h); };
#define CONTENT_WORLD_HOOK(nm, ...) static ContentWorldHookReg s_contentHook_##nm(ContentWorldHook{#nm, __VA_ARGS__})
void contentPlaced(int x, int y, int z);                  // play.cpp, after the player places a content block

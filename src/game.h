#pragma once
// Shared game state and definitions used across main/entities/building/draw.
#include "vkr.h"
#include "world.h"
#include "audio.h"
#include "pottery_core.h"
#include <string>
#include <vector>

// ---------------- gear ----------------
// Every tool can attack, harvest and dig; they differ in damage, harvest power and tier.
enum ToolKind { TK_STICK, TK_AXE, TK_PICK, TK_SWORD, TK_DRILL, TK_BLASTER, TK_LANCE, TK_HAND, TK_SHEARS, TK_ROD, TK_FLINT };
enum ToolId {
    T_STICK, T_STONE_AXE, T_STONE_PICK, T_COPPER_SWORD, T_COPPER_PICK, T_IRON_BLADE, T_IRON_DRILL,
    T_SPARK_BLASTER, T_CRYSTAL_DRILL, T_PRISM_LANCE, T_WOOD_AXE, T_WOOD_PICK, T_WOOD_SWORD, T_SHEARS, T_ROD, T_FLINT, T_HAND, TOOL_COUNT  // T_HAND: empty hand (never an item)
};
struct ToolDef {
    const char* name;
    ToolKind kind;
    float dmg, range, cd;  // attack
    float power;           // harvest/dig speed
    int tier;              // highest ore tier it can harvest
    bool ranged, pierce;
    v3 color;
};
struct ArmorDef { const char* name; float hp; };
extern const ToolDef TOOLS[TOOL_COUNT];
extern const ArmorDef ARMOR[5];
constexpr int HOTBAR = 10;  // the first 10 inventory slots, keys 1-0

struct Gear {
    bool owned[32] = {};  // by tool id (fixed size so new tools don't change the save layout)
    int legacyHotbar[9] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};  // save v8 and older (tool ids)
    int armor = 0;
    bool sprintBoots = false, jumpBoots = false, dashBoots = false;
    int vitality = 0;        // permanent +10 max HP shards
    bool wardenCore = false, colossusHeart = false, prismCrown = false;
};

struct Player {
    v3 pos{0, 0, 0}, vel{0, 0, 0};
    float yaw = 0, pitch = 0;
    float hp = 100;
    bool onGround = false, inWater = false;
    double lastHurt = -100;
    float bob = 0, stepAcc = 0;
    int jumpsLeft = 0;
    float dashCd = 0;
    float maxHp() const;
};

// ---------------- building ----------------
enum PieceShape { SH_FLOOR, SH_WALL, SH_BLOCK, SH_STAIRS, SH_WORKBENCH, SH_FORGE, SH_ANVIL, SH_LAMP, SH_CAMPFIRE, SH_BED, SH_DOOR, SH_VOXEL, SH_CHEST, SH_SLAB, SH_TABLE, SH_FURNACE, SH_TORCH, SH_LADDER,
                 SH_SAPLING, SH_WIRE, SH_GENERATOR, SH_SOLAR, SH_MINER, SH_PLACER, SH_HOPPER, SH_FRAME, SH_CANVAS, SH_FENCE, SH_STONEWALL, SH_QUARRY, SH_PIPE, SH_SORTER, SH_CRAFTER, SH_TURRET, SH_BATTERY, SH_ELAMP, SH_CRATE, SH_TERMINAL, SH_EXPORTER, SH_CROP, SH_HARVESTER, SH_FISHER,
                 SH_BPCORNER, SH_BUILDER, SH_CONSTRUCTOR, SH_COLLECTOR, SH_CLEARER,
                 SH_STUDY, SH_POTBENCH, SH_RACK, SH_KILN, SH_PILE };  // pottery stations and the dropped-belongings pile
// Fences and walls join to the same kind of piece or to a solid block on each side (dx, dz).
bool fenceConnects(const struct Piece& p, int dx, int dz);
// Wall-mounted pieces (torch, ladder): rot 0-3 = the wall face normal (-z, +x, +z, -x), 4 = standing on the floor.
inline v3 wallNormal(int rot) { static const v3 N[4] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}}; return N[rot & 3]; }
// Placeable non-cube items: slabs, stairs, doors, chest and stations. tile = 8x8 texture (-1 none).
struct PieceDef { const char* name; PieceShape shape; v3 color; int tile; int req; };  // req: 0 none, 2 colossus heart
extern const PieceDef PIECES[];
extern const int PIECE_COUNT;
struct Piece { int x, y, z; uint8_t def, rot, open; };  // rot bits 0-1 facing, bit 2 upper slab; open: door state
// Building grid: 2-unit blocks. The player is 1.8 blocks tall and doors are 2 blocks tall.
constexpr float CELL = 2.0f;
constexpr float PLAYER_H = 1.8f * CELL;      // 3.6 units
constexpr float PLAYER_R = 0.6f;
constexpr float EYE_H = 1.5f * CELL;          // eye at 1.5 blocks
constexpr float PLAYER_MID = PLAYER_H * 0.5f;
constexpr float REACH = 10.0f;  // five blocks: mining, placing, harvesting and melee all share it
constexpr float STEP_H = 0.6f * CELL;         // auto-step 0.6 blocks: slabs and stairs yes, full blocks need a jump
constexpr float GRAVITY = 36.0f;  // 1.5x the old 24: snappier falls (jump height stays 1.3 blocks)
const float JUMP_V = std::sqrt(2.0f * GRAVITY * 1.3f * CELL);  // jump clears 1.3 blocks
bool isFurniture(int def);  // 2x2 footprint pieces (stations, bed, lamp, campfire)
v3 pieceOrigin(const Piece& p);
v3 pieceCenter(const Piece& p);
// Beds are 2 blocks long: the head cell is next to the placed (foot) cell, away from the player who placed it.
inline void bedHead(int rot, int& dx, int& dz) {
    static const int H[4][2] = {{0, 1}, {-1, 0}, {0, -1}, {1, 0}};
    dx = H[rot & 3][0];
    dz = H[rot & 3][1];
}
// Axis-aligned box along a bed: t runs 0 (foot end) .. 4 (head end), half-width w across it.
inline Box bedBox(const Piece& p, float t0, float t1, float y0, float y1, float w) {
    int hx, hz;
    bedHead(p.rot, hx, hz);
    v3 h{(float)hx, 0, (float)hz}, s{std::fabs((float)hz), 0, std::fabs((float)hx)};
    v3 c0{p.x * CELL + 1.0f, p.y * CELL, p.z * CELL + 1.0f};
    v3 a = c0 + h * (t0 - 1), b = c0 + h * (t1 - 1);
    v3 mn{std::min(a.x, b.x), y0, std::min(a.z, b.z)}, mx{std::max(a.x, b.x), y1, std::max(a.z, b.z)};
    return {mn - s * w + v3{0, c0.y, 0}, mx + s * w + v3{0, c0.y, 0}};
}
enum Station { ST_HAND, ST_WORKBENCH, ST_FORGE, ST_ANVIL };

// ---------------- crafting ----------------
enum RecipeKind { RK_TOOL, RK_ARMOR, RK_SPRINT, RK_JUMP, RK_DASH, RK_PACK, RK_ITEM };
void giveTool(int t);
int toolRank(int t);  // quality within a family
bool toolSuperseded(int t);  // a better tool of the same family is owned
int curTool();  // tool in the selected hotbar slot, or T_HAND
int heldItem(); // item id in the selected hotbar slot (-1 empty)
// RK_ITEM: value = item id, count = how many are made.
struct Slot;
// Shaped recipe (see building.cpp). station: ST_HAND = any grid, ST_FORGE / ST_ANVIL = must stand next to one.
struct Recipe {
    const char* name; const char* desc; int station; const char* pat; RecipeKind kind; int value; int req; int count = 1;  // req 1 warden core, 2 colossus heart
    int pw = 0, ph = 0, cells[9] = {}, cost[IT_COUNT] = {};  // parsed from pat
};
int matchRecipe(const std::vector<Slot>& grid, int n);
const char* recipeBlocked(int i);
bool craftFromGrid(std::vector<Slot>& grid, int n, bool toCursor);
extern std::vector<Slot> craftGrid;  // 3x3 storage, the top-left n x n is used
extern int craftN;                   // 1 inventory, 2 crafting table, 3 crafting bench
int aimedShape(int shape);

// ---------------- item ids ----------------
// Slots hold one id space: resources/blocks [0, IT_COUNT), tools ID_TOOL + tool, placeables ID_PIECE + piece def.
constexpr int ID_TOOL = 100, ID_PIECE = 200;
inline bool isToolItem(int id) { return id >= ID_TOOL && id < ID_TOOL + TOOL_COUNT; }
inline bool isPieceItem(int id) { return id >= ID_PIECE && id < ID_PIECE + 64; }
// Plants picked up with shears: ID_PLANT + (tile - TL_TALLGRASS): grass, 6 flowers, bush, reed.
constexpr int ID_PLANT = 300, PLANT_KINDS = 9;
inline bool isPlantItem(int id) { return id >= ID_PLANT && id < ID_PLANT + PLANT_KINDS; }
// Armor pieces: ID_ARMOR + (tier-1)*4 + part (0 helmet, 1 chestplate, 2 leggings, 3 boots), tier 1 gel .. 4 crystal.
constexpr int ID_ARMOR = 400;
#define ARMOR_ITEM(tier, part) (ID_ARMOR + ((tier) - 1) * 4 + (part))
inline bool isArmorItem(int id) { return id >= ID_ARMOR && id < ID_ARMOR + 20; }  // tiers 1-4 gel..crystal, 5 leather
inline int armorPart(int id) { return (id - ID_ARMOR) % 4; }
// Trinkets worn on the toolbelt.
enum Trinket { TR_TORCH, TR_SPRINT, TR_JUMP, TR_DASH, TR_MAGNET, TR_REGEN, TR_COUNT };
constexpr int ID_TRINKET = 450;
inline bool isTrinketItem(int id) { return id >= ID_TRINKET && id < ID_TRINKET + TR_COUNT; }
// Saplings: ID_SAPLING + kind (0 oak, 1 birch, 2 pine, 3 palm). Planted as a P_SAPLING piece with rot = kind.
constexpr int ID_SAPLING = 470, SAPLING_KINDS = 4;
// Blueprints: ID_BLUEPRINT + index into g_blueprints (the layout, stored as a string, saved with the world).
constexpr int ID_BLUEPRINT = 2000, MAX_BLUEPRINTS = 30000;
inline bool isBlueprintItem(int id) { return id >= ID_BLUEPRINT && id < ID_BLUEPRINT + MAX_BLUEPRINTS; }
extern std::vector<std::string> g_blueprints;
bool captureBlueprint(int cornerIdx);
int clearDecorAt(int x, int y, int z);  // building.cpp: remove a plant (returns its item, -1 none kept, -2 no plant)  // RMB on a blueprint corner: record the box to the other corner (automation.cpp)
inline bool isSaplingItem(int id) { return id >= ID_SAPLING && id < ID_SAPLING + SAPLING_KINDS; }
const char* itemName(int id);
v3 itemColor(int id);
int itemTile(int id);  // texture tile for icons and held blocks (-1 none)
extern Recipe RECIPES[];
extern const int RECIPE_COUNT;

// ---------------- mobs, bosses, projectiles ----------------
enum MobType { MOB_BLOB, MOB_SPIKER, MOB_GOLEM, MOB_SPITTER, MOB_WISP, MOB_SCUTTLER, MOB_FROSTLING, MOB_BARKLING, MOB_COUNT };
struct MobDef { const char* name; float hp, speed, dmg, radius; v3 color; };
extern const MobDef MOB_DEFS[MOB_COUNT];
struct Mob {
    v3 pos, knock{0, 0, 0}, center, wanderDir{0, 0, 0};
    int type;
    float hp, maxHp, dmg, yaw = 0, atkCd = 0, hop = 0, hurtT = 0, wanderT = 0, anim = 0, voiceT = 3;
    bool aggro = false, alive = true, bossMinion = false;
};
struct Boss {
    int kind = -1;  // ArenaKind
    bool active = false;
    v3 pos, vel{0, 0, 0}, center;
    float hp = 0, maxHp = 0, yaw = 0, t = 0, atkT = 3, hurtT = 0, summonT = 12;
    int attack = 0;       // current attack state
    float attackT = 0;    // time in attack
    float ring = -1;      // shockwave radius (-1 none)
    float beamAng = 0;
};
struct Proj { v3 p, v, col; float r, dmg, life, splash; bool grav, hostile, pierce; };
struct Particle { v3 p, v, c; float life, max, size; bool grav; float emis; };
struct Tracer { v3 a, b, c; float life, max, w; };
struct Msg { std::string s; v3 c; float t; };

// ---------------- globals ----------------
extern Renderer R;
extern World W;
extern DrawLists DL;
extern Player P;
extern Gear G;
extern int inv[IT_COUNT];
extern int slot;
extern double gtime;
extern float tod;
extern v3 spawnPoint, eye, camF, camR, camU;
extern m4 VP;
extern Frustum FR;
extern std::vector<Mob> mobs;
extern std::vector<Proj> projs;
extern std::vector<Particle> parts;
extern std::vector<Tracer> tracers;
extern std::vector<Piece> pieces;
extern Boss boss;
extern unsigned bossesBeaten;  // bit per ArenaKind
extern bool victory;
extern float victoryT;
extern Rng rng;
extern float dmgFlash, danger;
extern bool dead;

// helpers (main.cpp)
void msg(const std::string& s, v3 c = {0.937f, 0.890f, 0.784f});  // cream (docs/THEME.md)
void playAt(Sfx s, v3 p, float vol = 1, float pitch = 1);
void addItem(Item it, int n, bool quiet = false);
void burst(v3 p, v3 c, int n, float speed, float size, float life, bool grav = true, float emis = 0.6f);
float raySphere(v3 o, v3 d, v3 c, float r);
void hurtPlayer(float dmg, v3 dir);
float difficultyAt(v3 p);

// entities.cpp
void updateMobs(float dt, float night);
void updateBoss(float dt);
void updateProjectiles(float dt);
void damageMob(Mob& m, float dmg, v3 dir);
void damageBoss(float dmg, v3 dir);
Mob& spawnMob(int type, v3 pos, float diff);
void updateRuins(float dt);

// building.cpp
void gatherBoxes(v3 p, float rad, std::vector<Box>& out);  // pieces, ruins, arenas
bool rayBoxes(v3 o, v3 d, float maxT, float& t, v3& n, int* pieceIdx);
void updateBuild(float dt, bool place);  // ghost preview + RMB placement of the held block/piece
bool mineAimed(float dt);  // LMB: break the block or piece under the crosshair; false if nothing in reach
void pickAimed();
v3 blockDustColor(uint8_t t);  // draw.cpp: average colour of a block's texture (break dust)
void testCritters();  // life.cpp test helper
// Powered storage (storage.cpp): crates, terminal and exporters that touch form a network.
constexpr int CRATE_SLOTS = 50;
extern int64_t g_terminalKey;                                   // open terminal screen (-1 none)
std::vector<int64_t> storageCrates(int pieceIdx);               // crate keys in the network of this piece
std::vector<std::pair<int, int>> storageList(const std::vector<int64_t>& crates);  // (item, total), most first
int storageFree(const std::vector<int64_t>& crates);            // empty slots
int storageTake(const std::vector<int64_t>& crates, int item, int n);  // returns how many were taken
int storageAdd(const std::vector<int64_t>& crates, int item, int n);   // returns what didn't fit
int pieceIndexByKey(int64_t key);
bool terminalPowered(int64_t key);                             // has its full 1 power
bool litArea(v3 p);
// Fishing (main.cpp): the bobber, if cast.
struct Bobber { bool active = false, inWater = false; v3 p{0, 0, 0}, v{0, 0, 0}; float biteT = 0, bitingT = 0; };
extern Bobber g_bobber;   // inside the light of a torch, lamp, campfire...: monsters can't spawn there (life.cpp)          // middle click: bring the aimed block/object's item into your hand
void decorSupportChanged(int bx, int by, int bz);  // a plant on a removed block breaks
bool pieceBlocksWater(int x, int y, int z);  // a full-cube piece fills this cell
bool washablePieceItem(int item);            // torches, saplings, wire: can't go in water
void waterWashes(int x, int y, int z);       // water entered: plants and thin pieces there break
extern std::unordered_map<int64_t, float> g_battery;  // battery piece key -> stored power-seconds (automation.cpp)
constexpr float BATTERY_CAP = 0.5f * 60.0f * 64.0f;    // 64 solar-panel minutes
extern std::unordered_map<int64_t, v3> g_turretAim;   // turret piece key -> where its barrel points
bool aimedOutline(std::vector<Box>& out);  // block/piece under the crosshair
int nearStation(int station);
bool canAfford(const int* cost);
void pay(const int* cost);
void craft(int recipe);
bool recipeOwned(int recipe);
bool recipeUnlocked(int recipe);
extern bool ghostValid, ghostShow, ghostVoxel;
extern Piece ghost;
extern float mineFrac;  // 0..1 progress on the block being mined
extern v3 mineCell;     // its centre
void pieceBoxes(const Piece& p, std::vector<Box>& out);
void saveGame();
bool loadGame();
void newGame();

// draw.cpp
void drawWorld();
void drawHud(float night);
extern float HW, HH, mouseX, mouseY;
extern bool menuOpen, menuClick, menuClose;
extern int menuMode;  // 0 crafting, 1 build menu
bool losBlocked(v3 a, v3 b);  // walls/buildings between two points
bool toggleDoorAimed(bool fallback = true);
int aimedDoor(bool fallback = true);
extern const Resource* hudRes;
extern float hudResFrac;
extern std::string hudHint;

// Felled trees topple as a rigid set of blocks, then burst into item drops (building.cpp).
struct FallingTree {
    v3 pivot, axis;      // rotation about a horizontal axis through the trunk base
    float ang = 0, angV = 0;
    struct Blk { v3 rel; uint8_t t; };
    std::vector<Blk> blocks;
};
extern std::vector<FallingTree> fallingTrees;
void updateFallingTrees(float dt);
bool fellTreeAt(int bx, int by, int bz);  // natural tree whose base log is at this block
m4 rotAxis(v3 axis, float a);

// ---------------- life & feedback (life.cpp) ----------------
extern float g_wind;       // 0..1 current gust strength
extern float shakeAmt;     // camera shake
extern float hitMarkT;     // crosshair hitmarker timer
extern bool killMark;
struct DmgNum { v3 p; float t; v3 col; char txt[12]; };
extern std::vector<DmgNum> dmgNums;
void dmgNumber(v3 p, float v, v3 col);
void dmgText(v3 p, const char* s, v3 col);
void mobVoice(const Mob& m, float vol, float pitchMul);
void updateLife(float dt, float night);
void drawLife();
// Nearest campfire/lamp/bed safe zone within range; returns true and its centre.
bool safeZone(v3 p, float extra, v3* centre);
extern bool hasBedSpawn;

// ---------------- inventory (inventory.cpp) ----------------
#include "slot.h"  // struct Slot
struct Drop { v3 p, v; int item, count; float t; };
extern std::vector<Slot> pack;   // backpack slots
extern int packSize;
extern std::unordered_map<int64_t, std::vector<Slot>> chests;  // placed storage chests
extern std::vector<Drop> drops;
constexpr int CHEST_SLOTS = 50;  // 10 x 5
int stackMax(int item);
// Equipment: slots 0-3 armor (helmet, chestplate, leggings, boots), 4-7 the toolbelt (trinkets).
constexpr int EQUIP_ARMOR = 4, EQUIP_BELT = 4;
extern std::vector<Slot> equip;
float armorHp();
bool hasTrinket(int t);
void syncEquip();  // refresh trinket effects (G.sprintBoots etc.) from the toolbelt
void syncInv();                  // recompute inv[] totals from the backpack
void setPackSize(int n);
int containerAdd(std::vector<Slot>& c, int item, int n);  // returns what did not fit
int packAdd(int item, int n);
bool packRemove(int item, int n);
int packFreeSlots();
extern Slot cursorSlot;           // stack carried by the mouse in the inventory screen
void returnCursor();
void returnCraftGrid();          // grid items go back to the pack when the screen closes             // put it back (or drop it) when the screen closes
bool takeHeld(int n);            // use up n of the item in the selected hotbar slot
bool hasToolOrBetter(int t);     // that tool (or a better one of its family) is in the pack or a chest
int toolFamily(int t);
void dropItem(v3 p, int item, int count);
void updateDrops(float dt);
int64_t chestKey(const Piece& p);
// Furnaces: input (raw ore), fuel (logs/planks) and output, keyed like chests.
struct FurnaceState { Slot in, fuel, out; float burn = 0, burnMax = 1, prog = 0; };
extern std::unordered_map<int64_t, FurnaceState> furnaces;
extern int64_t openFurnaceKey;   // furnace shown in the inventory screen, or -1
int smeltResult(int item);       // ingot for a raw ore (-1 if it can't be smelted)
float fuelTime(int item);        // seconds of burning (0 = not fuel)
void updateFurnaces(float dt);

// ---------------- liquids (liquids.cpp) ----------------
// Water is its own layer: level 1..8 per cell (8 = source). The sea is implicit, infinite source water.
extern std::unordered_map<int64_t, uint8_t> g_liquid;
bool isSeaWater(int x, int y, int z);
int liquidAt(int x, int y, int z);
bool eyeUnderwater();
int lavaAt(int x, int y, int z);              // lava level 0..8 (liquids.cpp)
void setLava(int x, int y, int z, int level);
void lavaTouches(int x, int y, int z);
void burnPiece(int idx, bool ash);            // building.cpp: a piece burnt (ash) or blasted away
bool ignite(int x, int y, int z);             // fire.cpp: light a fire in an open cell
bool fireAt(int x, int y, int z);
size_t g_fireCount();
void primeTnt(int x, int y, int z, float fuse);
void updateFire(float dt);
void drawFire(std::vector<v3>& lights);      // fills in the nearest flames for lighting
extern float g_burnT;                         // seconds you'll keep burning
void fireQuad(const m4& M, v3 col);            // draw.cpp
void tntCube(v3 c, bool flash);               // draw.cpp         // fire.cpp: lava just arrived here (burns what it touches)
void drawLavaCell(int x, int y, int z, float hgt, const bool sides[4]);  // draw.cpp
void drawSeaNear(int cx, int cz, int half);  // liquids.cpp: the sea around the camera, per cell
void drawSeaStrip(float x0, float x1, float z0, float z1, float y);  // draw.cpp: a strip of open sea surface  // camera under the surface of any water
void setLiquid(int x, int y, int z, int level);
bool liquidRefills(int x, int y, int z);
void updateLiquids(float dt);
void drawLiquids();
void drawWaterCell(int x, int y, int z, float hgt, const bool sides[4]);  // draw.cpp

// ---------------- automation (automation.cpp) ----------------
// Wires carry power from generators (burn fuel) and solar panels (daytime) to machines in the same network.
// Miners break the block in front, placers place blocks in front, hoppers move items between containers.
extern std::unordered_map<int64_t, float> saplingAge;
extern std::unordered_map<int64_t, float> powerLevel;  // 0..1 per powered piece (for drawing)
extern const char* openChestTitle;
int machineSlots(int shape);                    // inventory size of a chest-like piece (0 = none)
bool isConductor(int shape);
int pieceAtCell(int x, int y, int z);           // building.cpp
void updateAutomation(float dt);
int decorTile(const Decor& d);   // draw.cpp: sprite tile of a plant
extern int64_t openChestKey;     // chest shown in the inventory screen, or -1
extern bool menuRClick;
int aimedChest();                // placed storage chest under the crosshair, or -1

// ---------------- settings (main.cpp) ----------------
struct Settings {
    float fov = 120, sens = 1, master = 0.8f, music = 1, sfx = 1;
    int viewDist = 16, cloudQuality = 2;  // 0 low .. 3 ultra
    bool invertY = false, shadows = true, vsync = true, fullscreen = false, headBob = true, showFps = true;
};
extern Settings S;
void saveSettings();
void applySettings();
extern int pauseAction;        // set by the pause screen: 1 resume, 2 settings, 3 new world, 4 quit
extern bool pauseClick, menuMouseDown;

// ---------------- pottery and field notes (pottery.cpp; rules in pottery_core.cpp) ----------------
extern pot::State g_pot;
extern int64_t g_potKey;      // open pottery station (-1 none)
extern int g_potShape;        // its shape
extern int g_readDoc;         // document open in the reader (item id, -1 none)
extern int64_t g_readFrameKey;  // the item frame it hangs in (-1: from the pack)
extern int g_potSel;          // notebook entry picked at the study table
extern std::string g_potMsg;
extern float g_potMsgT;
void potSay(const std::string& s, bool good);
pot::Inv& potInv();
pot::Doc* docOfItem(int item);
const char* docItemName(int item);
int docKindOf(int item);
int newNotebookItem();
pot::Doc* carriedNotebook();
const char* methodSourceAt(v3 at);  // where the verified method can be read at this spot (nullptr: nowhere)
void potteryPieceGone(const Piece& pc);
bool potteryStationShape(int sh);
int potteryUse(int pieceIdx);  // 1 open its screen, 2 used directly, 0 not pottery
void potteryClose();
bool potteryShiftClick(Slot& sl);
void potteryShape(int n);
bool potteryFill();
bool potteryPour();
void updatePottery(float dt);
void potteryResultsSeen();
void potteryHint();
void potteryDeathPile();
void potteryNewWorld(v3 spawn);
void potteryStarterKit();
void potteryFixture();
void potterySave(FILE* f);
bool potteryLoad(FILE* f);

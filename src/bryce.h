#pragma once
// Shared state of the rebuilt game (window and renderer side). The rules that need no window live in
// blocks/voxel/gen/pack/recipes/pottery_core and are tested headless.
#include "vkr.h"
#include "voxel.h"
#include "build.h"
#include "recipes.h"
#include "mob_models.h"
#include "survival.h"
#include "lang.h"
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

// ---------------- player ----------------
constexpr float P_W = 0.6f, P_H = 1.8f, P_EYE = 1.62f, REACH = 5.0f;
struct Player {
    dv3 pos{0, 0, 0};  // feet centre (doubles: the world is 2,000,000 blocks across)
    v3 vel{0, 0, 0};
    float yaw = 0, pitch = 0;
    float hp = 100, air = 10, fallFrom = 0;
    bool onGround = false, inWater = false, headInWater = false;
    int sel = 0;  // hotbar slot
};

// Items lying in the world (a full pack spills here; picked up by walking over them).
struct Drop { dv3 p; int item, count; float age; int wear = 0; };

// ---------------- globals ----------------
extern Renderer R;
extern DrawLists DL;
extern VoxelWorld W;
extern Player PL;
extern Pack PK;
extern pot::State g_pot;
extern std::vector<Drop> g_drops;
// Station storage by block key: study table (notebook, sample), pin board (one document), belongings pile.
extern std::unordered_map<int64_t, std::vector<Slot>> g_store;
extern std::unordered_map<int64_t, uint8_t> g_facing;  // model blocks: 0-3, the side that faces the player who placed it
extern double g_time;     // seconds of world time
// Away time (v122): world time that passed while a job's chunk was not loaded (a campfire, smelter or station far
// away), handed back a little each frame once it is loaded again, so distant work carries on. Not saved: the world
// only runs while you play. take() returns the extra seconds to run this frame (at most 240).
struct AwayClock {
    std::unordered_map<int64_t, double> seen;
    std::unordered_map<int64_t, float> debt;
    std::string world;
    float take(int64_t k, float dt);
};
extern float g_tod;       // the clock: time of day 0..1 (0.5 noon; sunrise and sunset move with the season: g_sunT)
extern float g_rain;      // 0..1
extern dv3 g_eye;         // camera position
extern v3 g_fwd;          // camera direction
// The render origin: whole blocks, near the camera (it moves in steps of ORG_STEP). Everything sent to the GPU
// (chunk and distant terrain offsets, models, the camera) is relative to it, so floats stay small and exact
// however far out in the world the player is.
constexpr int ORG_STEP = 1024;
extern int g_orgX, g_orgZ;
inline v3 rel(const dv3& p) { return {(float)(p.x - g_orgX), (float)p.y, (float)(p.z - g_orgZ)}; }
inline v3 relBlock(int x, int y, int z) { return {(float)(x - g_orgX), (float)y, (float)(z - g_orgZ)}; }
extern m4 g_VP;
extern bool g_smoke;
extern bool g_dev;  // developer keys (F5-F10, G survey, M map overlays): only with -dev on the command line, or in shot/smoke runs
extern std::string g_dir;  // folder of the exe (saves, settings)

// ---------------- messages and hints ----------------
void say(const std::string& s, bool good = true);
extern std::string g_hint;  // one line under the crosshair this frame

// ---------------- play.cpp ----------------
int heldItem();
bool takeHeld(int n);
void giveOrDrop(int item, int n, dv3 at);
void giveOrDrop(const std::vector<Slot>& items, dv3 at);
void updatePlayer(float dt, bool fwd, bool back, bool left, bool right, bool jump, bool sprint, bool crouch);
void updateInteract(float dt, bool lmb, bool rmbPressed, bool crouch = false);
void updateDrops(float dt);
extern Known g_known;  // (v101) everything you have held: recipes show once you've held their ingredients
void updateKnown();    // notes what is in the pack; says which hand recipes just became known
void knownSave(FILE* f);
extern Slot g_grid[9];   // (v101) the crafting grid on the pack and workbench screens
void craftGridReturn();
extern bool g_textFocus;  // a text box in a menu has the keys (E doesn't close it)  // its contents back into the pack (or dropped), when the screen closes
bool knownLoad(FILE* f);
bool aimBlock(int& x, int& y, int& z, int& nx, int& ny, int& nz);
extern float g_breakProg;
extern int g_breakX, g_breakY, g_breakZ;
void killPlayer(const char* why);
// ---------------- campfire.cpp ----------------
constexpr int FIRE_LANES = 3;
struct Fire { float burn = 0, rainT = 0; Slot fuel; Slot lane[FIRE_LANES], out[FIRE_LANES]; float prog[FIRE_LANES] = {}; };
extern std::unordered_map<int64_t, Fire> g_fires;
float fireFuel(int item);
int cookedOf(int item);
float cookTime(int item);
bool fireLight(int64_t k);
bool fireUse(int x, int y, int z);   // RMB with flint, fuel or food on it (false: open its screen)
void fireGone(int64_t k, dv3 c);
void fireShiftClick(Slot& sl);
void updateFires(float dt);
const char* stewBlocked(int64_t k);
void makeStew(int64_t k);
void firesSave(FILE* f);
// ---------------- metal.cpp (v84): the smelter and the anvil ----------------
struct Smelter { float burn = 0, prog = 0; bool hot = false; Slot fuel; Slot in[2]; Slot out; };
extern std::unordered_map<int64_t, Smelter> g_smelters;
float smeltFuel(int item, bool* hot);
int smeltsTo(int item, bool* needHot);
const char* smelterStatus(int64_t k);
bool smelterLight(int64_t k);
void updateSmelters(float dt);
bool smelterUse(int x, int y, int z);
void smelterGone(int64_t k, dv3 c);
void smelterShiftClick(Slot& sl);
struct AnvilRecipe { const char* name; int out, metal, metalN, sticks; };
extern const AnvilRecipe ANVIL[];
extern const int ANVIL_COUNT;
const char* anvilBlocked(int i);
void anvilMake(int i);
int metalOfTool(int item);
const char* repairBlocked(const Slot& s);
void repairHeld();
void smeltersSave(FILE* f);
bool smeltersLoad(FILE* f);
// ---------------- combat.cpp (v85): weapons, the bow, armour ----------------
struct WeaponStats { float dmg, reach, cd; };
WeaponStats weaponStats(int item);
struct Arrow { dv3 p; v3 v; float dmg = 0, age = 0; int item = IT_ARROW; };  // (item: what falls where it lands)
extern std::vector<Arrow> g_arrows;
extern Slot g_armor[4];
extern float g_bowDraw;
extern bool g_rmbDown;
float armorCut();
bool wornTag(const char* tag);  // a worn piece carries this content tag (rainproof, gasmask, divehelm: content_b2.cpp)
float armorWarmth();
float armored(float dmg);
bool bowUpdate(float dt, bool rmb);
void updateArrows(float dt);
void armorSave(FILE* f);
bool armorLoad(FILE* f);
// ---------------- GPS (v92): exact coordinates only once satellites are up ----------------
// g_gpsLaunched is a world flag (saved) for the tech tree to set when GPS satellites are in orbit; g_gpsReceiverItem,
// if the tech tree sets it (>= 0), must also be carried. Until then the HUD and survey show no X/Y/Z (spectator excepted).
extern bool g_gpsLaunched;
extern int g_gpsReceiverItem;
bool gpsOn();
// Nav towers (nav.cpp): a beacon 12+ blocks above the ground gives your chunk within 32 blocks per block of rise.
float beaconRange(int x, int y, int z);
int beaconRise(int x, int y, int z);
void beaconPlaced(int x, int y, int z);
void beaconGone(int x, int y, int z);
bool navChunk(int& cx, int& cz);
void beaconsSave(FILE* f);
bool beaconsLoad(FILE* f);
void beaconsClear();
// The electrical stage (tech tree) owns the beacon's recipe, and can make it need power: if set, a beacon only
// works while this says it is powered.
extern bool (*g_beaconPowered)(int x, int y, int z);
// play.cpp: used tools
void giveSlot(const Slot& s, dv3 at);
void wearHeld(int n);
// crops and trees (farm.cpp)
void updateFarm(float dt);
bool farmUse(int held, int x, int y, int z, int nx, int ny, int nz, bool crouch);
void farmBroken(int x, int y, int z, BlockId b);
void farmSave(FILE* f);
bool farmLoad(FILE* f);
void farmClear();
// the paper map (mapping.cpp): what it has seen, a chunk at a time (4 by 4 samples), and your pins
struct MapCell { uint16_t col[16]; int16_t h[16]; };  // col: the ground's top block, or 0x8000 | water depth
struct MapPin { int x, z; uint8_t colour; char name[23]; };
extern std::unordered_map<int64_t, MapCell> g_mapCells;
extern std::vector<MapPin> g_pins;
const MapCell* mapCellAt(int cx, int cz);
void updateMap(float dt);
bool mapAddPin(int x, int z);
void mapRemovePin(int i);
void mapSave(FILE* f);
bool mapLoad(FILE* f);
void mapClear();
// field tools (tools.cpp)
void updateTools(float dt);
bool toolUse(int held, bool hit, int x, int y, int z, int nx, int ny, int nz);
void farmWater(int x, int y, int z);  // a bucket of water on the field here: watered for a day
bool toolHarvest(int x, int y, int z, BlockId b);
// needs.cpp: beds and your respawn point
extern bool g_hasBed;
extern int g_bedPos[3];
bool sleepInBed(int x, int y, int z);
void bedGone(int x, int y, int z);
bool firesLoad(FILE* f);
// ---------------- needs.cpp (the survival needs in the world; rules in survival.cpp) ----------------
extern surv::State g_surv;
extern surv::Effects g_fx;       // this frame: slower walking/work, the view's wobble, health's cap
extern float g_sunT;             // sun time: 0.25 sunrise, 0.5 noon, 0.75 sunset (the day's light runs on it)
extern bool g_sunIsClock;        // shots: the sun follows the clock exactly (-tod means sun time)
extern bool g_hasDeathPos;
extern dv3 g_deathPos;           // where your belongings were left (the map's pin)
extern float g_sleepFade, g_useProg;
extern std::string g_sleepLine;
extern int g_jumps;
extern bool g_actSprint, g_actSwim, g_actWork;
void hurtPlayer(float dmg, const char* why);  // any harm (Master doubles it); kills at 0
void beeSting(bool bumble);  // (v134, play.cpp) wild bees sting when their nest is taken without a veil or smoker
void bitten(float dmg, bool venom, float size, bool scavenger);
void updateNeeds(float dt, bool rmbHeld);
void updateSun();
bool needsUse(bool hit, int x, int y, int z, bool crouch);  // RMB: eat, drink or nap
bool trySleep(bool forced);
void rockDust();
bool hostileNear(float r);
void notice(const std::string& s);  // a line in the middle of the screen (ui.cpp)
void newWorld(uint32_t seed, bool fixture);
dv3 blockCentre(int x, int y, int z);

// ---------------- station.cpp (pottery in the world) ----------------
enum Screen { SCR_NONE, SCR_PACK, SCR_STATION, SCR_READ, SCR_PAUSE, SCR_CODEX, SCR_BENCH, SCR_TITLE, SCR_MAP, SCR_ENDING, SCR_VOYAGE, SCR_CANVAS };
// Building blocks in the world (build.cpp)
bool buildPlace(int item, int x, int y, int z, int nx, int ny, int nz);  // place a built item at the aimed face
bool buildUse(int x, int y, int z);              // RMB: doors and gates open and shut, the workbench opens
void buildBroken(int x, int y, int z, BlockId b);  // after breaking: a door goes as a pair
bool onLadder();                                 // (play.cpp)
extern int64_t g_benchKey;                       // the workbench open in SCR_BENCH
extern int g_benchInput;                         // the item chosen to work there, -1 none
const char* benchBlocked(const BenchOpt& o);     // why it can't be made now (nullptr: it can)
bool benchMake(const BenchOpt& o);
extern int g_screen;
extern int64_t g_openKey;  // station open in SCR_STATION
extern BlockId g_openBlock;
// Canvas walls (canvas.cpp, v130): joined canvas panels you draw on or print your map onto. Each panel keeps
// CANVAS_RES x CANVAS_RES pixels: 0 = bare cloth, else 0x8000 | 5-5-5 rgb. g_canvasView is the wall open in SCR_CANVAS.
constexpr int CANVAS_RES = 16;
struct CanvasView { int x0 = 0, ytop = 0, z = 0, w = 0, h = 0; };
extern CanvasView g_canvasView;
bool isCanvasAt(int x, int y, int z);
uint16_t* canvasPanel(int x, int y, int z, bool create);   // (nullptr when it has never been drawn on)
uint16_t canvasGet(int gx, int gy);                         // the open wall, pixels from its top left
void canvasSet(int gx, int gy, uint16_t c);
bool canvasOpen(int x, int y, int z);
void canvasBroken(int x, int y, int z, BlockId b);
void canvasForNear(double cx, double cz, float r, void (*fn)(int x, int y, int z, const uint16_t* px));
void canvasSave(FILE* f);
bool canvasLoad(FILE* f);
void canvasClear();
void billSave(FILE* f);  // (world_content.cpp, v132: machine bills follow the hardest difficulty played)
bool billLoad(FILE* f);
void billClear();
int billDifficulty();
extern float g_snowGlare;  // (needs.cpp, v130) 0..1: the eyes ache from the glare off snow and ice
#define BRYCE_VERSION "0.134"  // (keep with src/bryce.rc)
extern int g_readDoc;      // document item shown in SCR_READ
extern int64_t g_readBoardKey;
pot::Doc* docOfItem(int item);
std::string itemLabel(int item);  // documents get their real name
pot::Doc* carriedNotebook();
void researchInit();               // (v117, research.cpp) studying any sample writes a notebook entry
void researchFirstHeld(int item);  // (v117) a "Made" entry for something you first hold
const char* methodSourceAt(dv3 at);
bool stationUse(int x, int y, int z);      // RMB on a station: true if handled
void stationGone(int x, int y, int z, BlockId b);  // a station was broken: contents come out exactly once
void stationShiftClick(Slot& s);           // shift-click in the pack while a station is open
void stationShape(int n);
bool potFill();                            // RMB with a fired pot aimed at water
void potPour();
void updateStations(float dt);
void resultsSeen();
void stationHint(int x, int y, int z, BlockId b);
void deathPile(dv3 at);
// (v121) g_store keys that are no block's: what you carry in bags (world_items.cpp), and the post (every post box)
constexpr int64_t BAG_STORE_KEY = (1LL << 62) | (0x7FFFFFLL << 36) | 1, POST_STORE_KEY = (1LL << 62) | (0x7FFFFFLL << 36) | 2;
extern float g_itemZoom;  // (v121) a telescope looked through: the view this many times closer (1: none; app.cpp)
void mapSurveyAround(int r);                // (v121) the paper map fills in every loaded chunk within r chunks (mapping.cpp)
const char* weatherAhead(double t);         // (v121) the weather picked for that time here (sky.cpp): the barometer
v3 weatherWind();                           // (v121) weather.cpp: where the wind blows, blocks a second
bool hostileNearAt(dv3 at, float r);
bool waterByLine(int x, int y, int z, int r, bool (*source)(BlockId));  // (v121) water at the far end of a water line within r (world_items.cpp)        // (v121) something that attacks the player within r of a place (mobs.cpp)
void studyNow();
void copyEntry(int entry);
void bindBook();
void copyIntoNotebook();
void pinboardTake();

// ---------------- mesh.cpp ----------------
void lodUpdate(int pcx, int pcz, int r);  // distant terrain rings (lod.cpp)
void lodSlots(std::vector<TDraw>& out, const m4& vpFar);  // the distant tiles in view
void lodShutdown();
// Background world generation (stream.cpp): chunk columns and their sections are generated on worker threads,
// nearest the player first, and handed to the world by streamPump on the main thread. The mesher only builds a
// chunk once everything it reads is there, so walking never waits on the generator.
void streamPump(int pcx, int pcz, int keepR);  // main thread, once a frame: install finished work, drop far requests
bool streamColumn(int cx, int cz);              // the chunk is in the world (else it is asked for)
bool streamSections(Chunk& c, const bool need[NSEC]);  // all needed sections exist (else the missing are asked for)
int streamBusy();                               // requests queued or running
void streamShutdown();
float lodReach();
bool lodReady();                           // every level built and nothing pending                          // blocks
bool meshChunks(float budgetMs);    // build meshes for dirty chunks near the player, up to budgetMs of work; true: all built
void freeAllMeshes();
void collectChunkSlots(std::vector<TDraw>& out, std::vector<TDraw>& cut);  // terrain in view, nearest first
void collectOreSlots(std::vector<TDraw>& out, bool caves);  // ore faces only, or underground space only (spectator views)
extern bool g_xray, g_caveView;
bool distantVisible();             // false when shut in where no distant terrain can be seen
void drawModels();                  // stations, drops, held item, break overlay, water
void movingLights(FrameUBO& U);       // held torch and glowing drops: the frame's moving lights (mesh.cpp)
// ---------------- ui.cpp ----------------
void drawUI(float dt);
extern float g_mouseX, g_mouseY;
extern bool g_click, g_rclick, g_shift;
extern bool g_mouseHeld;        // left button down (menus: dragging sliders)
extern float g_fov, g_sens;     // settings: horizontal field of view (degrees), mouse sensitivity (1 = default)
extern bool g_settingsDirty;    // a setting changed: save settings.ini
extern int g_wheelMenu;
extern bool g_spectator;        // free flight through blocks, no gravity or harm (F6 toggles)
extern float g_flySpeed;        // spectator speed, blocks a second (scroll wheel)

// ---------------- mobs.cpp ----------------
void updateMobs(float dt);
void mobBoxes(std::vector<MobBox>& out);
int mobAimed(dv3 eye, v3 dir, float maxT, float* tHit);  // index of the mob in the line of sight, or -1
void hitMob(int i, float dmg, v3 dir);
const char* mobName(int i);
int mobLeadUse(int i, bool put);  // the lead on a creature: 1 on (put), 2 off, 3 untied from its post, 0 nothing done
int mobsTie(int x, int y, int z); // tie every creature on a lead to the post here; returns how many
int mobsLed();
int mobFeed(int i, int item);  // (v105) 1 fed (now yours), 2 not hungry, 0 doesn't eat that
int mobProduce(int i, int held, int& out, int& outN, std::string& why);  // milk (empty pot) or fleece (shears): 1, 0 n/a, -1 not ready
std::string mobStatus(int i);  // one line about livestock (empty: not livestock)
bool mobLikes(int kind, int item);
int mobsOwned();
int mobPetToggle(int i);   // a tame dog or fox: 1 stay, 2 follow, 0 not a pet
bool mobsMouserNear(dv3 at, float r);
// habitat.cpp (v107): habitat posts draw wild creatures that fit the built conditions
// mining.cpp (v109): blasting powder, cave-ins and props
bool mineUse(int held, bool hit, int x, int y, int z);
void mineCheckRoof(int x, int y, int z);
bool mineDevice(int held, bool hit, int x, int y, int z);
float mineStaleAir(float dt);  // (v111) stale air in a deep closed working: how fast your air falls
bool mineVentUse(int held, bool hit, int x, int y, int z, int nx, int ny, int nz);
void miningSave(FILE* f);
bool miningLoad(FILE* f);  // (v110) the assay and prospecting instruments  // (after digging or a blast underground)
void updateMining(float dt);
void miningClear();
void habitatClear();
void habitatPlaced(int x, int y, int z);
bool habitatUse(int x, int y, int z);
void updateHabitats(float dt);
void habitatSave(FILE* f);
bool habitatLoad(FILE* f);
bool mobSettle(int kind, dv3 at, dv3 home);       // (v107) a wild one arrives and stays near home
int mobsHomedNear(dv3 home, float r, int kind);   // settled or owned ones near (kind -1: any)
bool mobSwims(int kind);
bool mobFlies(int kind);
bool mobSpawnGuardian(dv3 at, dv3 home);  // (v112) the crystal guardian of a deep ruin
int mobsGuardiansNear(dv3 at, float r);
void ruinGuardianFell(dv3 at);            // (ruins.cpp: a guardian was killed here)
// ruins.cpp (v112): surface ruins and deep halls of the crystal people
void updateRuins(float dt);
bool ruinUse(int x, int y, int z);        // a carved stone or a mural
void ruinsClear();
void ruinsSave(FILE* f);
bool ruinsLoad(FILE* f);
bool mobRideable(int i);   // (v106)
int mobMount(int i);       // 1 on, -1 not yours, -2 too young, 0 can't be ridden
void mobDismount();
bool mobRiding();
float mobRideMul();        // speed times walking (0: not riding)
float mobRideHeight();     // how much higher you sit
const char* mobRiddenName();
bool mobHandled(int i);  // on a lead or tied
const char* livestockText(int kind);  // the field guide line for livestock (null: not livestock)
int mobCrook(int i);              // drive it (and its group) along with you for a while; returns how many
int mobKindAt(int i);
bool mobPosAt(int i, dv3& p);    // where mob i is (false: no such mob)
void mobsNear(float r, std::vector<int>& kinds);  // kinds of the mobs within r blocks
int mobCount();
void mobsClear();
int mobKindCount();             // every creature kind (roster species, then cave creatures)
int mobKindByIndex(int i);
const char* mobKindName(int kind);

// ---------------- codex.cpp (field guide J, survey readout G) ----------------
struct CodexItem { std::string name; bool found; int id = -1; };
struct CodexSection { std::string title; std::vector<CodexItem> items; int found, total; };
extern bool g_survey;
void codexUpdate(float dt);
void codexShutdown();
void codexFoundBlock(BlockId b);
const std::vector<std::string>& surveyLines();
void codexSections(std::vector<CodexSection>& out);
void codexHunted(int kind);                                      // (mobs.cpp: you killed one)
void codexCreaturePage(int kind, std::vector<std::string>& out);  // a creature's page, line by line
bool codexCreatureFound(int kind);
int codexScore(int* best);                                       // discovery points (and the most there are)
const char* codexRank(int score, int* next);                     // the rank's name (and the score for the next)

// ---------------- audio.cpp (all sound is synthesized: no files) ----------------
enum Snd {
    SND_STEP_GRASS, SND_STEP_STONE, SND_STEP_SAND, SND_STEP_SNOW, SND_STEP_WOOD, SND_STEP_WATER,
    SND_SPLASH, SND_HIT, SND_HURT, SND_MOB_DIE, SND_THUNDER, SND_THUNDER_NEAR, SND_BREAK, SND_PLACE,
    // creature voices
    SND_CALL_LOW, SND_CALL_BLEAT, SND_CALL_HOWL, SND_CALL_ROAR, SND_CALL_GRUNT, SND_CALL_SQUEAK, SND_CALL_BIRD,
    SND_CALL_CAW, SND_CALL_HOOT, SND_CALL_CROAK, SND_CALL_HISS, SND_CALL_BUZZ, SND_CALL_CHIRP, SND_CALL_WHALE,
    // (audio pass) the interface, tools, eating, stations and machines
    SND_UI_CLICK, SND_UI_OPEN, SND_UI_CLOSE, SND_UI_TICK, SND_CRAFT, SND_DENY, SND_CHIME, SND_PICKUP,
    SND_SWING, SND_DIG_STONE, SND_DIG_WOOD, SND_DIG_SOFT, SND_DIG_LEAF, SND_TOOL_BREAK, SND_EAT, SND_DRINK, SND_BOW,
    SND_ANVIL, SND_FIRE_LIGHT, SND_FIRE_OUT, SND_STATION_DONE, SND_STEAM, SND_DOOR,
    SND_COUNT
};
// What the world around the player sounds like now, 0..1 each (weather.cpp fills it; the mixer fades between).
struct Ambience {
    float wind = 0, gust = 0;      // wind strength, and how harsh (storms, blizzards, sand)
    float rain = 0, roof = 0;      // rain on open ground; rain heard from under a roof
    float surf = 0, stream = 0;    // the sea's waves; running water (rivers, falls)
    float cave = 0, lava = 0;      // underground: drips and the deep hum; lava near
    float birds = 0, crickets = 0, cicadas = 0, frogs = 0, owls = 0;  // the living chorus
    float under = 0;               // the head under water: everything muffled
};
extern float g_volume;  // master volume 0..1 (settings.ini, pause screen)
extern float g_fxVol, g_ambVol, g_musicVol;  // (v113) effects and ambience, 0..1 under the master volume
extern float g_bright;  // (v113) brightness: the exposure times this (0.6..1.6)
extern float g_uiMul;   // (v113) interface size: the HUD and menu scale times this (0.75..1.5)
extern bool g_invertY;
extern float g_textMul;   // (v117) text size: messages, tips, goals, captions and pages times this (1..1.4)
extern int g_cbFilter;      // colour filter for colour-blind players: 0 off, 1 red-weak, 2 green-weak, 3 blue-weak
extern float g_cbStrength;  // its strength 0..1
extern bool g_safeColours;  // good/bad shown blue/orange with marks instead of green/red
extern bool g_subtitles;  // (v117) captions for sounds, bottom right
void captionsDraw(float W_, float H_, float U, float dt);  // (audio.cpp: the captions, drawn by the HUD)
// Key bindings (v115): each action's virtual key (settings.ini key_<name>; the Controls tab of Settings)
enum Bind { BI_FWD, BI_BACK, BI_LEFT, BI_RIGHT, BI_JUMP, BI_SPRINT, BI_CROUCH, BI_PACK, BI_DROP, BI_GUIDE, BI_MAP, BI_GOALS, BIND_N };
extern int g_bind[BIND_N];
extern const char* const BIND_NAME[BIND_N];   // ("forward", ... in settings.ini)
extern const char* const BIND_LABEL[BIND_N];  // ("Forward", ... on the Controls tab)
extern int g_lastKey;  // the last key pressed (a virtual key; -1 once read): for rebinding
std::string keyName(int vk);  // (v113) mouse up looks down
// ---------------- pad.cpp: a game controller (XInput: Xbox and compatible pads; v122) ----------------
// Play: left stick moves (analog), right stick looks, the actions below on their buttons (the Controls tab rebinds
// them; settings.ini pad_<name>). Screens: left stick moves the pointer, the d-pad jumps it between buttons and slots,
// A clicks, X right-clicks (half a stack), Y shift-clicks (moves a stack), B is Esc, the right stick scrolls.
enum PadBtn { PB_A, PB_B, PB_X, PB_Y, PB_LB, PB_RB, PB_LT, PB_RT, PB_LS, PB_RS, PB_BACK, PB_START, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_N };
enum PadAct { PA_JUMP, PA_SPRINT, PA_CROUCH, PA_BREAK, PA_USE, PA_PREV, PA_NEXT, PA_PACK, PA_DROP, PA_GUIDE, PA_MAP, PA_GOALS, PA_PAUSE, PA_N };
extern int g_padBind[PA_N];                     // each action's button (PadBtn)
extern const int PAD_DEFAULT[PA_N];
extern const char* const PAD_ACT_NAME[PA_N];    // ("jump", ... in settings.ini)
extern const char* const PAD_ACT_LABEL[PA_N];   // ("Jump / swim up", ... on the Controls tab)
const char* padBtnName(int b);                  // "A", "LB", "D-pad up", ...
extern float g_padSens;                         // look speed (1 = default)
extern bool g_padInvert, g_padVibe;             // invert the look up/down; rumble when hurt
extern bool g_padActive;                        // the last input came from a pad (prompts name its buttons)
extern float g_padMX, g_padMY;                  // the left stick in play: right and forward, -1..1 (0 when not playing)
extern int g_padLast;                           // the last pad button pressed (PadBtn; -1 once read): for rebinding
bool padConnected();
void padPoll(float dt);                         // once a frame, before the input is used
bool padHeld(int act);                          // (play) the action's button is down
bool padPressed(int act);                       // (play) ... went down this frame
void padLook(float dt, float& dYaw, float& dPitch);  // (play) the right stick's turn this frame, radians
void padMenu(float dt, void* hwnd, bool& esc);  // (screens) pointer, clicks, scrolling; esc on B or Menu
void padNavRect(float x, float y, float w, float h);  // (ui.cpp) a hover area drawn this frame: a d-pad target
void padNavFrame(float W_, float H_);           // (ui.cpp) the end of a frame's UI: its targets become current
void padRumble(float strength, float seconds);
std::string padWords(const std::string& s);     // with a pad in use: "left-click" -> "RT", "(E)" -> "(Y)", ...
bool menuRebinding();                           // (menu.cpp) the Controls tab waits for a key or button
void sndInit();
void sndShutdown();
void sndPlay(int snd, float vol = 1, float pitch = 1, float pan = 0, float delay = 0);
void sndAt(int snd, dv3 at, float vol = 1, float pitch = 1, float delay = 0);  // from a place: quieter with distance, panned
void sndAmbience(const Ambience& a);
// (audio pass) Work going on near the player, music and stings; soundscape.cpp fills these each frame (soundTick).
enum WorkSound { WK_FIRE, WK_FURNACE, WK_GEARS, WK_HUM, WK_STEAM, WK_COUNT };
enum EngineSound { ENG_NONE, ENG_MOTOR, ENG_STEAM, ENG_ELECTRIC, ENG_JET, ENG_ROTOR };
struct WorkScene {
    float lvl[WK_COUNT] = {}, pan[WK_COUNT] = {};  // loudness 0..1 of each kind of work near, and where it is (-1 left .. 1 right)
    int engine = ENG_NONE; float load = 0;        // the vehicle in hand and how hard it is going (0..1)
};
void sndWork(const WorkScene& w);
// Music: original, composed as it plays (no files). The game names the mood; pieces come with quiet gaps between.
enum Mood { MUS_NONE, MUS_TITLE, MUS_DAWN, MUS_DAY, MUS_DUSK, MUS_NIGHT, MUS_CAVE, MUS_DEEP, MUS_COLD, MUS_ENDING, MUS_COUNT };
enum Sting { STING_DEATH, STING_GOAL, STING_SLEEP };
void sndMusic(int mood);
void sndSting(int sting);
void soundTick(float dt);  // soundscape.cpp: picks the mood, the screen sounds, the work around (every frame)
void uiSnd(int snd, float vol = 0.4f, float pitch = 1);  // an interface sound, not repeated within a moment
int digSound(BlockId b);  // a tool striking this block
float sndRand();          // 0..1, for varying sounds
void weatherSoundPlace(float& depth, bool& roofed, float& lava);  // (weather.cpp) for the music's mood

// ---------------- weather.cpp (weather by place, rain/snow/dust you can see, lightning, the ambience) ----------------
// Flowing liquids (fluids.cpp): water and lava spread from their sources, a level per flowing block.
void fluidsInit();                         // hooks block changes (once, at start)
void fluidsClear();
void updateFluids(float dt);
int fluidLevel(int x, int y, int z);       // 0 source (or not a liquid), 1..7 flowing (7 thinnest), 8 falling
bool fluidSource(int x, int y, int z);
void fluidsSave(FILE* f);
bool fluidsLoad(FILE* f);
// Trees (trees.cpp): after a log is broken, whatever of the tree no longer stands on the ground comes down.
void treeFell(int x, int y, int z, BlockId log);
void updateWeather(float dt);              // lightning, thunder, footsteps and the ambience for the mixer
void weatherFrame(FrameUBO& U, float& fogDensity, float& daylight);  // fog, dust and flashes on this frame's sky
void drawWeather();                        // rain streaks, snowflakes, blowing sand, lightning bolts
const char* weatherLabel();                // "  rain", "  fog" ... for the clock line ("" in fair weather)

// ---------------- save.cpp ----------------
void mobsSave(FILE* f);
bool mobsLoad(FILE* f);
bool saveGame();
bool loadGame();                 // false: g_loadResult says why
enum { LOAD_OK, LOAD_NOFILE, LOAD_NEWER, LOAD_OLD, LOAD_BAD };
extern int g_loadResult;         // the last loadGame's outcome
extern uint32_t g_loadVer;       // and the version the file said it was (0: not a Bryce save)
uint32_t saveVersion();          // the version this build writes
bool saveGameAs(uint32_t ver);   // the self-test: write world.sav in an older version (6, 7) to check it still loads
bool savePartHasMore(FILE* f);
bool saveChainedNow();          // a part's save: true while writing a version 6 file (write only what v112 wrote)
bool savePartBytes(std::vector<std::pair<std::string, std::string>>& out);  // the self-test: each part's bytes now   // a part's load: true when its tagged part has bytes left (data a later build appended)

// ---------------- menu.cpp: the title screen, the worlds (saves\<folder>\), settings and the pause menu ----------------
// First steps (tutorial.cpp)
void tutorialClear();
void tutorialSave(FILE* f);
bool tutorialLoad(FILE* f);
void tutorialUpdate(float dt, bool toggleKey);
bool tutorialGoal(std::string& title, std::string& text, std::string& tip, int& stagesDone, int& stagesTotal);  // (onboarding: a tip under the goal; the stage marks)
extern bool g_tutDrank;
extern std::string g_worldDir;  // folder of the world being played, with a trailing slash ("" on the title screen: nothing is saved)
extern std::string g_typed;     // characters typed this frame (text fields)
extern bool g_wantTitle, g_wantFullscreen;
void menuInit();                // at startup: an old world.sav moves into saves\, the title opens over a backdrop
void drawTitle(float W, float H);
void drawPause(float W, float H);
void menuToTitle();             // save, close the world, show the list
bool menuBack();                // Esc on the title or pause: back one page (false: nothing to go back from)
void menuTick(float dt);        // play time
void worldSaved();              // after a save: the world's world.ini
void clearMessages();           // (ui.cpp)
bool isFullscreen();            // (app.cpp)
float uiScale();
void uiRect(float x, float y, float w, float h, v4 c);
void uiFrame(float x, float y, float w, float h, v4 c, float t);
void uiPanel(float x, float y, float w, float h);
void uiText(float x, float y, float size, const std::string& s, v4 c);
void uiTextC(float cx, float y, float size, const std::string& s, v4 c);
float uiTextW(const std::string& s, float size);
void uiHudText(float x, float y, float size, const std::string& s, v4 c);
float uiHudW(const std::string& s, float size);
float uiWrap(float x, float y, float w, float size, const std::string& s, v4 c);
bool uiOver(float x, float y, float w, float h);
bool uiButton(float x, float y, float w, float h, const std::string& label, bool enabled = true);
bool uiSlider(float x, float y, float w, float h, const char* label, float& v, float lo, float hi, const char* fmt);

// Live world-gen tuning (worldgen_live.cpp): build\worldgen.ini knobs, F9/F10 regenerate, M map overlay.
struct GenMapImage { int n = 0; float cx = 0, cz = 0, bpp = 1; int mode = 0; const char* name = ""; bool valid = false; std::vector<v3> rgb; };
const GenMapImage* genMapImage();  // null when the map is off or not ready
bool genMapOn();
void genLiveInit(const char* cmdLine);
void genLiveUpdate(float dt, bool f9, bool f10, bool mapKey, bool shift, bool ctrl);

// ---------------- the end of the campaign (voyage.cpp, v117): seed lines, the voyage, the destination world ----------------
extern std::string g_saveFile;          // the save being played in g_worldDir: "world.sav" (home) or "dest.sav" (the destination)
void voyageShip(int x, int y, int z);   // RMB on a seed ship: launch, or fly between the worlds
bool voyageShipHint(int x, int y, int z, std::string& out);
void voyageLink(int x, int y, int z);   // a powered interstellar teleport link was used
bool voyageLinkReady();
void voyageArrive();                    // the jump screen's button (ui.cpp)
std::string voyageStars();              // the star chart, beacon and antennas after the launch ("" before)
std::string voyageEndingText();         // the ending page: what the landed seed did ("" until it has)
const char* voyagePlanet();
bool voyageAway();                      // the player is on the destination world
bool voyageWon();
void voyageLegacyLaunch(double launchT);
void voyageAfterOpen();                 // menu.cpp: a world whose player was on the destination opens there
void voyageDevKit(bool prove);          // dev builds (-dev), F3: a seed, a seed ship and a link in the pack; Shift+F3 marks the seed proven
void b5Launched();                      // world_b5.cpp
bool b5NetworkLive(int64_t key);        // world_b5.cpp: a powered network reaches this block

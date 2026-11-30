#pragma once
// Shared game state and definitions used across main/entities/building/draw.
#include "vkr.h"
#include "world.h"
#include "audio.h"
#include <string>
#include <vector>

// ---------------- gear ----------------
enum SlotId { SLOT_MELEE, SLOT_RANGED, SLOT_TOOL, SLOT_BUILD, SLOT_COUNT };
struct MeleeDef { const char* name; float dmg, range, cd; };
struct RangedDef { const char* name; float dmg, cd; bool pierce; v3 color; };
struct ToolDef { const char* name; float power; int tier; };
struct ArmorDef { const char* name; float hp; };
extern const MeleeDef MELEE[4];
extern const RangedDef RANGED[2];
extern const ToolDef TOOLS[5];
extern const ArmorDef ARMOR[5];

struct Gear {
    int melee = 0, ranged = -1, tool = 0, armor = 0;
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
enum PieceShape { SH_FLOOR, SH_WALL, SH_BLOCK, SH_STAIRS, SH_WORKBENCH, SH_FORGE, SH_ANVIL, SH_LAMP };
struct PieceDef { const char* name; PieceShape shape; int cost[IT_COUNT]; v3 color; int req; };  // req: 0 none, 2 colossus heart
extern const PieceDef PIECES[];
extern const int PIECE_COUNT;
struct Piece { int x, y, z; uint8_t def, rot; };
enum Station { ST_HAND, ST_WORKBENCH, ST_FORGE, ST_ANVIL };

// ---------------- crafting ----------------
enum RecipeKind { RK_MELEE, RK_RANGED, RK_TOOL, RK_ARMOR, RK_SPRINT, RK_JUMP, RK_DASH, RK_TONIC };
struct Recipe { const char* name; const char* desc; int station; int cost[IT_COUNT]; RecipeKind kind; int value; int req; };  // req 1 warden core, 2 colossus heart
extern const Recipe RECIPES[];
extern const int RECIPE_COUNT;

// ---------------- mobs, bosses, projectiles ----------------
enum MobType { MOB_BLOB, MOB_SPIKER, MOB_GOLEM, MOB_SPITTER, MOB_COUNT };
struct MobDef { const char* name; float hp, speed, dmg, radius; v3 color; };
extern const MobDef MOB_DEFS[MOB_COUNT];
struct Mob {
    v3 pos, knock{0, 0, 0}, center, wanderDir{0, 0, 0};
    int type;
    float hp, maxHp, dmg, yaw = 0, atkCd = 0, hop = 0, hurtT = 0, wanderT = 0, anim = 0;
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
void msg(const std::string& s, v3 c = {1, 1, 1});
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
void updateBuild(float dt, bool lmb, bool rmb);
int nearStation(int station);
bool canAfford(const int* cost);
void pay(const int* cost);
void craft(int recipe);
bool recipeOwned(int recipe);
bool recipeUnlocked(int recipe);
extern int buildPiece, buildRot;
extern bool ghostValid;
extern Piece ghost;
void pieceBoxes(const Piece& p, std::vector<Box>& out);
void saveGame();
bool loadGame();
void newGame();

// draw.cpp
void drawWorld();
void drawHud(float night);
extern float HW, HH, mouseX, mouseY;
extern bool menuOpen, menuClick;
extern const Resource* hudRes;
extern float hudResFrac;
extern std::string hudHint;

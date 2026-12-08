#pragma once
// ============================================================================================================
// Mechanical power (tech tree chunk B4, content_b4.cpp). Headless: the world is seen through CPowerView.
// ============================================================================================================
// THE RULE
//   A power network is every power part joined face to face (6 neighbours): SOURCES (water wheel, windmill, tide
//   mill, treadwheel, horse gin, Stirling engine, steam engine, steam plant), SHAFTS (line shafts carry power and do
//   nothing else) and MACHINES (any PROCESS station whose CStation::need is NEED_POWER; needArg is the power it
//   takes). Machines pass power on too, so a mill set against a wheel needs no shaft.
//   supply = what every source in the network gives right now; load = the needArg of every machine in it.
//   Each machine runs only while supply >= load (an overloaded line stalls everything on it: add a source or split
//   the line). A network stops growing at 96 parts.
// SOURCES and what they need (CPowerPart::cond):
//   PW_ALWAYS   always turns
//   PW_WATER    water (any water-like block) beside it: the water wheel           (+bonus with bonusBlock beside it)
//   PW_SEA      sea water or brine beside it: the tide mill
//   PW_SKY      open sky above it; +1 at y >= 24 and +1 more at y >= 48: the windmill
//   PW_RUNNING  it is itself a PROCESS station and is working or burning: the horse gin (eats fodder), steam plant
//   PW_PLAYER   the player within 4 blocks walks it: the treadwheel
//   PW_FIRE     a lit campfire, lit smelter, lava or a burning content heater beside it: the Stirling engine
//   PW_STEAM    a running station of block alt[0] or alt[1] beside it (a boiler or a gas producer): the steam engine
// FOR OTHER CHUNKS (Builder 5's electricity): register more parts with CONTENT_POWER(name, table) of CPowerPart
//   (a dynamo can be a machine that also feeds its own network, or a source with PW_RUNNING); machines are simply
//   stations with need NEED_POWER. contentPowerNet() gives a network's numbers for hints and tests.
// MOVEMENT: contentMoveMul() is the speed factor of the held vehicle on what is under the player (play.cpp).
// ============================================================================================================
#include "content.h"

struct CPowerView {
    BlockId (*get)(int x, int y, int z);
    int (*skyTop)(int x, int z);                  // highest light-blocking block of the column
    bool (*running)(int x, int y, int z);         // the PROCESS station there is working or burning, its need met
    float (*playerDist2)(int x, int y, int z);    // squared distance from the player to the block's centre
};
enum CPowerCond : uint8_t { PW_ALWAYS, PW_WATER, PW_SEA, PW_SKY, PW_RUNNING, PW_PLAYER, PW_FIRE, PW_STEAM };
enum CPowerKind : uint8_t { PK_SHAFT, PK_SOURCE };
struct CPowerPart {
    int block;
    uint8_t kind = PK_SHAFT;
    uint8_t cond = PW_ALWAYS;
    int power = 0;                 // a source's output
    int bonusBlock = -1, bonus = 0;  // + bonus while a bonusBlock is beside it (a headrace by a water wheel)
    int alt[2] = {-1, -1};         // PW_STEAM: the blocks that feed it
};
struct ContentPower { const char* name; const CPowerPart* parts; int n; };
struct ContentPowerReg { explicit ContentPowerReg(const ContentPower& p); };
#define CONTENT_POWER(nm, arr) static ContentPowerReg s_contentPower_##nm(ContentPower{#nm, CONTENT_ARR(arr)})

struct CPowerNet { int supply = 0, load = 0, parts = 0, sources = 0, machines = 0; };
const CPowerPart* contentPowerPart(BlockId b);               // null: not a shaft or source
bool contentPowerMachine(BlockId b, int* load = nullptr);     // a station that needs power
int contentSourcePower(BlockId b, int x, int y, int z, const CPowerView& v);  // what a source gives now (0: still)
CPowerNet contentPowerNet(int x, int y, int z, const CPowerView& v);         // the network through this block
bool contentPowerMet(int x, int y, int z, const CPowerView& v);              // a machine here may run
std::string contentPowerHint(int x, int y, int z, const CPowerView& v);      // "" not a power block
// Movement: the walking speed factor for the held item (a vehicle) on these blocks (1: no change).
// body: the block at the player's middle (water?), feet: the block the feet are in (a rail), below: the one under.
float contentMoveMul(int held, BlockId body, BlockId feet, BlockId below);
extern float (*g_railSignalMul)();  // (v121) set by the world: rail speed times this near signals (a lit one clears the line, a dark one stops you)
int contentAirMode(int held, float* mul);  // (v115) 1: a powered aircraft (flies), 2: a glider (glides when airborne); 0: neither

// ---------------- B4's ids used across its files (content_b4*.cpp) ----------------
namespace b4 {
constexpr int SHAFTS = 6803, SAWDUST = 6824, DUNG = 6828;
constexpr int WROUGHT = 6854, STEEL = 6855, RAILSTOCK = 6862, COKE = 6864, SPRINGS = 6871, IRONWARE = 6861;
constexpr int ABRASIVE = 6910, TOOLSTEEL = 6911, GAUGES = 6913, SHAFTSB = 6914, PLATE = 6915, VALVES = 6916, BOLTS = 6919;
constexpr int GEARS2 = 6926, RUBBER = 6928, WIREROPE = 6929;
constexpr int ENGINE = 6973, TINNED = 6982;
constexpr int N_IRON = 7063, N_COPPER = 7064, N_TIN = 7065, N_GOLD = 7066, N_SILVER = 7067, N_LEAD = 7068;  // ore nuggets
constexpr int SLAG = 7075, TAILINGS = 7076, MESHES = 7062, FROTH = 7085, PELLETS = 7100;
// blocks the power rule and movement name
constexpr int BK_HEADRACE = 3600, BK_WHEEL = 3601, BK_WINDMILL = 3602, BK_SHAFT = 3603, BK_TIDEMILL = 3620, BK_TREAD = 3621,
              BK_GIN = 3622, BK_RAIL = 3633, BK_BOILER = 3670, BK_ENGINE = 3671, BK_STEAMPLANT = 3672, BK_MACADAM = 3689,
              BK_STIRLING = 3692, BK_GASIFIER = 3693;
}

// Tech tree chunk B4 (content.h): stage 5 mechanical power and stage 6 ironworks, and the POWER RULE every powered
// machine uses. Items 6800-6899, blocks 3600-3649. The other B4 files: content_b4_steam.cpp (precision machining,
// steam), content_b4_mine.cpp (mining and ore processing, transport, notes and survey). Earliest first.
//
// ============================================================================================================
// POWER API (declared in content_b4.h; read its header for the full rule)
//   * a machine is a PROCESS station with need = NEED_POWER and needArg = the power it takes, e.g.
//       {6804, ST_PROCESS, "Gristmill", "...", 1, false, 0, NEED_POWER, 2, POWER_TEXT}
//   * sources and shafts are CPowerPart rows registered with CONTENT_POWER(name, table) (see POWER_ below)
//   * a network = power parts and machines joined face to face; every machine on it runs while supply >= load
//   * contentPowerNet(x, y, z, view) gives {supply, load, parts, sources, machines}; contentPowerHint() the hover line
//   * the world passes a CPowerView (world_content.cpp): block lookup, sky, "is this station running", player distance
//   Builder 5 (electricity): register dynamos/motors the same way (a dynamo: a machine, needArg its mechanical draw,
//   that is also a PW_RUNNING source of an electric rule of your own), or reuse contentPowerNet for wires.
// ============================================================================================================
#include "content_b4.h"
#include "build.h"
#include <algorithm>
#include <cstring>

using namespace b4;
constexpr uint32_t WOOD = 0x9a7048, DARKWOOD = 0x6a4a2c, STONE = 0x8e8a84, IRONC = 0x5e5e66, BRONZEC = 0xc08a48;
constexpr uint32_t STEELC = 0x9aa4b0, WATERC = 0x3a6a9a, BRICKC = 0xa0503a, CLOTHC = 0xd8ccb0;
static const char* POWER_TEXT = "Needs power: join it to a turning wheel, windmill, gin or engine (shafts carry it)";

// ============================================================================================================
// The power rule
// ============================================================================================================
static std::vector<ContentPower>& powerRegs() { static std::vector<ContentPower> v; return v; }
static bool s_powerDirty = true;
ContentPowerReg::ContentPowerReg(const ContentPower& p) { powerRegs().push_back(p); s_powerDirty = true; }
static const CPowerPart** powerTable() {
    static const CPowerPart* tab[BLOCK_MAX];
    if (s_powerDirty) {
        s_powerDirty = false;
        for (auto& t : tab) t = nullptr;
        for (auto& r : powerRegs())
            for (int i = 0; i < r.n; i++)
                if (r.parts[i].block >= 0 && r.parts[i].block < BLOCK_MAX) tab[r.parts[i].block] = &r.parts[i];
    }
    return tab;
}
const CPowerPart* contentPowerPart(BlockId b) { return b < BLOCK_MAX ? powerTable()[b] : nullptr; }
bool contentPowerMachine(BlockId b, int* load) {
    const CStation* st = contentStationAt(b);
    if (!st || st->type != ST_PROCESS || st->need != NEED_POWER) return false;
    if (load) *load = std::max(0, st->needArg);
    return true;
}
static const int N6[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};
int contentSourcePower(BlockId b, int x, int y, int z, const CPowerView& v) {
    const CPowerPart* p = contentPowerPart(b);
    if (!p || p->kind != PK_SOURCE) return 0;
    bool on = false;
    int extra = 0;
    switch (p->cond) {
    case PW_ALWAYS: on = true; break;
    case PW_WATER: for (auto& d : N6) if (isWaterLike(v.get(x + d[0], y + d[1], z + d[2]))) on = true; break;
    case PW_SEA:
        for (auto& d : N6) { BlockId n = v.get(x + d[0], y + d[1], z + d[2]); if (n == B_SALT_WATER || n == B_BRINE || n == B_BRACKISH_WATER) on = true; }
        break;
    case PW_SKY: on = v.skyTop(x, z) <= y; extra = (y >= 24) + (y >= 48); break;
    case PW_RUNNING: on = v.running(x, y, z); break;
    case PW_PLAYER: on = v.playerDist2(x, y, z) <= 16.0f; break;
    case PW_FIRE:
        for (auto& d : N6) {
            int nx = x + d[0], ny = y + d[1], nz = z + d[2];
            BlockId n = v.get(nx, ny, nz);
            const CStation* st = contentStationAt(n);
            if (n == B_CAMPFIRE_LIT || n == B_SMELTER_LIT || isLava(n) || (st && st->heater && v.running(nx, ny, nz))) on = true;
        }
        break;
    case PW_STEAM:
        for (auto& d : N6) {
            int nx = x + d[0], ny = y + d[1], nz = z + d[2];
            BlockId n = v.get(nx, ny, nz);
            if ((n == p->alt[0] || n == p->alt[1]) && v.running(nx, ny, nz)) on = true;
        }
        break;
    default: break;
    }
    if (!on) return 0;
    if (p->bonusBlock >= 0)
        for (auto& d : N6) if (v.get(x + d[0], y + d[1], z + d[2]) == p->bonusBlock) { extra += p->bonus; break; }
    return p->power + extra;
}
CPowerNet contentPowerNet(int x, int y, int z, const CPowerView& v) {
    CPowerNet net;
    struct P { int x, y, z; };
    std::vector<P> seen, todo;
    auto member = [&](BlockId b) { return contentPowerPart(b) != nullptr || contentPowerMachine(b); };
    if (!member(v.get(x, y, z))) return net;
    seen.push_back({x, y, z});
    todo.push_back({x, y, z});
    while (!todo.empty()) {
        P p = todo.back();
        todo.pop_back();
        BlockId b = v.get(p.x, p.y, p.z);
        net.parts++;
        int load = 0;
        if (contentPowerMachine(b, &load)) { net.load += load; net.machines++; }
        else if (const CPowerPart* pp = contentPowerPart(b))
            if (pp->kind == PK_SOURCE) { net.sources++; net.supply += contentSourcePower(b, p.x, p.y, p.z, v); }
        if (seen.size() >= 96) continue;  // (a network stops growing at 96 parts)
        for (auto& d : N6) {
            P n{p.x + d[0], p.y + d[1], p.z + d[2]};
            bool dup = false;
            for (auto& s : seen) if (s.x == n.x && s.y == n.y && s.z == n.z) { dup = true; break; }
            if (dup || seen.size() >= 96 || !member(v.get(n.x, n.y, n.z))) continue;
            seen.push_back(n);
            todo.push_back(n);
        }
    }
    return net;
}
bool contentPowerMet(int x, int y, int z, const CPowerView& v) {
    CPowerNet n = contentPowerNet(x, y, z, v);
    return n.load > 0 && n.supply >= n.load;
}
std::string contentPowerHint(int x, int y, int z, const CPowerView& v) {
    BlockId b = v.get(x, y, z);
    const CBlock* d = contentBlockDef(b);
    const char* name = d ? d->name : BLOCKS[b].name ? BLOCKS[b].name : "";
    const CPowerPart* p = contentPowerPart(b);
    bool machine = contentPowerMachine(b);
    if (!p && !machine) return "";
    CPowerNet n = contentPowerNet(x, y, z, v);
    char s[200];
    if (machine) {
        if (n.supply >= n.load) return "";  // (powered: its own status line)
        if (n.sources == 0) snprintf(s, sizeof s, "%s: no power (set it by a wheel or join it with shafts) (right-click)", name);
        else snprintf(s, sizeof s, "%s: not enough power: the line gives %d, its machines take %d (right-click)", name, n.supply, n.load);
        return s;
    }
    if (p->kind == PK_SHAFT) {
        snprintf(s, sizeof s, "%s: carries %d power; the machines on it take %d", name, n.supply, n.load);
        return s;
    }
    int g = contentSourcePower(b, x, y, z, v);
    static const char* WHY[] = {"", "needs water beside it", "needs sea water beside it", "needs the open sky above it",
                                "needs feeding (right-click)", "walk it: stand close by", "needs a fire beside it",
                                "needs a running boiler or gas producer beside it"};
    if (g <= 0) snprintf(s, sizeof s, "%s: still (%s)", name, p->cond < 8 ? WHY[p->cond] : "");
    else snprintf(s, sizeof s, "%s: turning, gives %d (line: %d power, machines take %d)", name, g, n.supply, n.load);
    std::string r = s;
    if (const CStation* st = contentStationAt(b)) if (st->type == ST_PROCESS) r += " (right-click)";
    return r;
}

// ---------------- vehicles: the held item's speed on what is under you ----------------
enum { MV_LAND, MV_WATER, MV_RAIL, MV_SNOW, MV_AMPHI, MV_AIR, MV_GLIDE };
struct CVehicle { int item; uint8_t mode; float mul; };
static const CVehicle VEHICLES[] = {
    // land (not in water)
    {6879, MV_LAND, 1.7f},   // stagecoach
    {6978, MV_LAND, 1.5f},   // steam tractor
    {6996, MV_LAND, 1.2f},   // steamroller
    {7008, MV_LAND, 1.4f},   // log skidder
    {7111, MV_LAND, 2.0f},   // haul truck
    {7144, MV_LAND, 1.4f},   // draft wagon
    {7146, MV_LAND, 2.4f},   // powered road vehicle
    {7155, MV_LAND, 1.15f},  // wheelbarrow
    {7140, MV_LAND, 1.1f},   // handcart
    {7159, MV_LAND, 1.8f},   // bicycle
    // water (swimming)
    {7141, MV_WATER, 1.6f},  // raft
    {7142, MV_WATER, 2.2f},  // dugout canoe
    {7143, MV_WATER, 3.0f},  // sailing boat
    {7158, MV_WATER, 2.5f},  // keelboat
    {7160, MV_WATER, 3.5f},  // paddle steamer
    {7149, MV_WATER, 4.0f},  // cargo vessel
    {7168, MV_WATER, 4.0f},  // ocean sailing ship
    {7169, MV_WATER, 3.0f},  // whaling boat
    {7164, MV_WATER, 3.0f},  // submarine
    {7167, MV_WATER, 1.6f},  // rope ferry
    // rails (on rail track)
    {7145, MV_RAIL, 2.5f},   // minecart
    {6979, MV_RAIL, 4.0f},   // steam locomotive
    {7147, MV_RAIL, 4.0f},   // powered rail
    {7165, MV_RAIL, 3.5f},   // electric tram
    // snow and ice
    {7154, MV_SNOW, 1.9f},   // sledge, skis, skates
    // (v115: the motor age's vehicles drive)
    {7458, MV_LAND, 3.0f},   // motor car
    {7459, MV_LAND, 3.3f},   // motorbike
    {7460, MV_LAND, 2.6f},   // bus and lorry
    {7474, MV_LAND, 1.6f},   // combine harvester
    {7556, MV_LAND, 3.0f},   // electric vehicle
    {7624, MV_LAND, 2.5f},   // planet rover
    {7466, MV_SNOW, 3.2f},   // snowmobile
    {7504, MV_AMPHI, 3.0f},  // hovercraft: land and water
    // (v115: aircraft: Space climbs, crouch descends, they hold their height otherwise)
    {7156, MV_AIR, 1.5f},    // hot air balloon
    {7157, MV_AIR, 3.0f},    // airship
    {7505, MV_AIR, 5.0f},    // helicopter
    {7463, MV_AIR, 6.0f},    // biplane
    {7527, MV_AIR, 10.0f},   // jet aircraft
    {7622, MV_AIR, 12.0f},   // spaceplane
    {7148, MV_GLIDE, 2.5f},  // glider: jump off somewhere high
};
static bool isRoad(BlockId b) {
    return b == 3057 || b == 3058 || b == 3059 || b == 3080 || b == 3081 || b == 3119 || b == BK_MACADAM || b == 3844;  // (asphalt, v115; B1's paths, roads and paving; macadam)
}
int contentAirMode(int held, float* mul) {
    for (auto& v : VEHICLES) if (v.item == held && (v.mode == MV_AIR || v.mode == MV_GLIDE)) { if (mul) *mul = v.mul; return v.mode == MV_AIR ? 1 : 2; }
    return 0;
}
float (*g_railSignalMul)() = nullptr;  // (v121) the rail signals near the player (world_items.cpp): 1 none
float contentMoveMul(int held, BlockId body, BlockId feet, BlockId below) {
    bool wet = isLiquid(body);
    bool rail = feet == BK_RAIL || below == BK_RAIL;
    bool snow = below == B_SNOW || below == B_ICE || below == B_PACKED_ICE || feet == B_SNOW;
    float road = !wet && isRoad(below) ? 1.2f : 1.0f;  // (any road: a little faster on foot or wheels)
    for (auto& v : VEHICLES) {
        if (v.item != held) continue;
        switch (v.mode) {
        case MV_LAND: return wet ? 1.0f : v.mul * road;
        case MV_WATER: return wet ? v.mul : 1.0f;
        case MV_RAIL: return rail && !wet ? v.mul * (g_railSignalMul ? g_railSignalMul() : 1.0f) : 1.0f;
        case MV_SNOW: return snow && !wet ? v.mul : road;
        case MV_AMPHI: return v.mul;
        case MV_AIR: return wet ? 1.0f : v.mul;
        case MV_GLIDE: return 1.0f;  // (in the air: contentAirMode)
        }
    }
    return road;
}

// ============================================================================================================
// Items
// ============================================================================================================
static const CItem ITEMS[] = {
    // ---------------- 5: mechanical power (k) ----------------
    cPlace(6800, "headrace", "Headrace", BK_HEADRACE, "A stone-lined channel with a spillway: set it beside a water wheel and the wheel gives 2 more power"),
    cPlace(6801, "wheel", "Water wheel", BK_WHEEL, "Set it beside water: it turns and gives 4 power to machines joined to it (6 with a headrace beside it)"),
    cPlace(6802, "windmill", "Windmill", BK_WINDMILL, "Under the open sky it gives 3 power; 4 from y 24 up, 5 from y 48 up"),
    cPlace(6803, "shafts", "Line shaft", BK_SHAFT, "Shafts, gears and belts: carries power from a wheel to the machines it touches").stack(64),
    cPlace(6804, "gristmill", "Gristmill", 3604, "Millstones on a shaft: grain to flour by the sack (takes 2 power)"),
    cPlace(6805, "sawmill", "Sawmill", 3605, "A powered saw: six planks from each log, and sawdust (takes 3 power)"),
    cPlace(6806, "crusher", "Ore crusher", 3606, "Iron jaws on a shaft: one ore crushes to 11 nuggets (9 make an ore), stone to gravel, gravel to sand (takes 3 power)"),
    cPlace(6807, "pump", "Water pump", 3607, "Draws ground water: fills pots, buckets, bottles and waterskins (takes 2 power)"),
    cPlace(6808, "press", "Oil press", 3608, "A powered screw press: oilseed to plant oil, blubber to whale oil, fish to fish oil (takes 2 power)"),
    cPlace(6809, "windpump", "Wind pump", 3609, "A windmill on a pump: under the open sky it fills pots and bottles with ground water, no other power needed"),
    cPlace(6810, "bucketelev", "Bucket elevator", 3610, "A belt of buckets in a frame: keeps 9 stacks, shared by every bucket elevator stacked in the same column (put in below, take out above)"),
    cPlace(6811, "fulling", "Fulling mill", 3611, "Powered hammers felt wool and cloth (takes 2 power)"),
    cPlace(6812, "papermill", "Paper mill", 3612, "Beats fibre, reeds or sawdust with water into paper by the stack, and gives the pot back (takes 2 power)"),
    cPlace(6813, "stampmill", "Stamp mill", 3613, "Heavy stamps crush one ore to 12 nuggets, and garnet to abrasive (takes 3 power)"),
    cPlace(6814, "spinframe", "Spinning frame", 3614, "Spins fibre, wool and flax into cord fast (takes 1 power)"),
    cPlace(6815, "woodlathe", "Wood lathe", 3615, "Turns planks into bowls, chairs and sticks (takes 1 power)"),
    cPlace(6816, "powgrind", "Powered grindstone", 3616, "Grinds garnet and quartz to abrasive, and shards to grog (takes 1 power)"),
    cPlace(6817, "winch", "Winch and capstan", 3617, "A geared drum and rope: it stands in a shaft line, and right-click hauls you onto the highest footing beside it"),
    cPlace(6818, "towerclock", "Clock tower", 3618, "A clock in a stone tower: right-click for the time, anywhere"),
    cPlace(6819, "waterclock", "Water clock", 3619, "Water drips from pot to pot: right-click for the time, shade or not"),
    cPlace(6820, "tidemill", "Tide mill", BK_TIDEMILL, "A wheel in a tidal pond: beside sea water or brine it gives 6 power"),
    cPlace(6821, "treadwheel", "Treadwheel", BK_TREAD, "Power before water: while you stand within 4 blocks you walk it, and it gives 2 power"),
    cPlace(6822, "horsegin", "Horse gin", BK_GIN, "A beast walks a circle to turn a shaft: feed it grain or fibre (hay) and it gives 4 power while it eats (the beast walking it is assumed)"),
    cPlace(6823, "logflume", "Log flume", 3623, "A plank trough: part of a water line, like clay pipe (joined face to face, it carries water to a tap, tower or hydrant)").stack(64),
    cMat(6824, "sawdust", "Sawdust", IC_POWDER, 0xd0b080, "From the sawmill: tinder, fuel, chipboard and paper").asFuel(8, 1).group("tinder"),
    cPlace(6825, "cottongin", "Cotton gin", 3624, "Combs the seeds out of flax and wild cotton: lots of fibre (takes 1 power)"),
    cPlace(6826, "oilmill", "Oil mill", 3625, "Edge runners and a press: does all the oil press does, and oilseed one for one (takes 3 power)"),
    cPlace(6827, "thresher", "Threshing machine", 3626, "Threshes and winnows grain stalks: meal ready to bake, and straw as fibre (takes 2 power)"),
    cFuel(6828, "", "Dung", IC_LUMP, 0x6a5030, 20, 1, "From the horse gin: dried, it burns; and it feeds the soil").group("fertiliser"),

    // ---------------- 6: ironworks (i) ----------------
    cPlace(6850, "bloomery", "Lined bloomery", 3630, "A clay-lined shaft furnace (one step hotter than its fuel): more iron bloom from each ore, and slag"),
    cMat(6851, "bellows", "Bellows", IC_BAG, 0x8a6040, "Leather and boards that blow a fire hot: forges and furnaces"),
    cPlace(6852, "forge", "Forge", 3631, "A hearth with bellows by an anvil (one step hotter than its fuel): wrought iron, steel, springs, rails"),
    cPlace(6853, "triphammer", "Trip hammer", 3632, "A water-driven hammer: blooms to wrought iron, steel to plate, wire rope (takes 3 power, no fuel)"),
    cMat(6854, "wrought", "Wrought iron", IC_BAR, 0x50505a, "Bloom hammered clean of slag: tough and easy to forge"),
    cMat(6855, "steel", "Steel", IC_INGOT, STEELC, "Iron with a little carbon, quenched: hard and strong"),
    cTool(6856, "steeltools", "Steel pick", IC_TOOL, STEELC, TOOL_HAMMER, 5, 1400, "Mines the deepest rock, fastest"),
    cTool(6857, "", "Steel axe", IC_TOOL, STEELC, TOOL_AXE, 5, 1400, "Fells and chops fastest"),
    cTool(6858, "", "Steel knife", IC_BLADE, STEELC, TOOL_KNIFE, 5, 1400, "Holds an edge"),
    cTool(6859, "", "Steel shovel", IC_TOOL, STEELC, TOOL_DIGGER, 5, 1400, "Digs fastest"),
    cMat(6860, "wedges", "Iron wedges", IC_BLADE, IRONC, "Split stone and logs: the quarry's tools (needed in your pack)").stack(16),
    cMat(6861, "ironware", "Ironware", IC_GEAR, IRONC, "Nails, hinges, latches and chain links: fittings for stoves, safes and wagons"),
    cMat(6862, "railstock", "Rail stock", IC_BAR, 0x6a6a72, "Forged iron rail: lay track"),
    cPlace(6863, "adit", "Adit frame", 3640, "A timbered mine entrance with a drainage ditch: it holds the roof like a prop"),
    cFuel(6864, "coke", "Coke", IC_LUMP, 0x3a3a40, 200, 3, "Coal baked in a clamp or retort: burns hot enough for iron and steel"),
    cMat(6865, "magnesia", "Magnesia lining", IC_BRICK, 0xe0dcd0, "Burned magnesite: furnace lining that stands the hottest fires"),
    cPlace(6866, "cupola", "Cupola furnace", 3634, "A coke-fired shaft furnace: melts iron to cast stoves, pans and parts in moulds"),
    cPlace(6867, "stove", "Iron stove", 3635, "Burns any fuel: warms a room and cooks whatever a hearth cooks"),
    cMat(6868, "ironpans", "Cast iron pans", IC_BOWL, 0x3a3a3e, "Pans and kettles: they go into cookers and kitchens"),
    cMat(6869, "ironsaw", "Woodworking tools", IC_TOOL, STEELC, "Saw, file, plane and brace: six planks from a log at the workbench (needed in your pack)").stack(1),
    cPlace(6870, "vise", "Vise bench", 3636, "A heavy bench with an iron vise: more planks and sticks from each cut, and ironware"),
    cMat(6871, "springs", "Steel springs", IC_COIL, STEELC, "Clocks, locks, coaches and traps"),
    cMat(6872, "horseshoe", "Horseshoes", IC_SHELL, IRONC, "For wagons and coaches"),
    cMat(6873, "chains", "Chain and anchor", IC_COIL, IRONC, "Heavy chain: skidders, anchors, cranes"),
    cPlace(6874, "safe", "Iron safe", 3637, "A steel box with a lock: keeps 27 stacks; what is in it stays put when you die"),
    cTool(6875, "cutlery", "Steel blades", IC_BLADE, 0xc0c8d0, TOOL_KNIFE, 5, 2000, "A set of fine steel blades: cuts like a knife, and lasts longest"),
    cPlace(6876, "fences2", "Wrought iron fence", 3638, "Wrought iron railings").stack(64),
    cMat(6877, "tinplate", "Tinplate", IC_SHEET, 0xc8ccd0, "Iron sheet dipped in tin: cans and lamps"),
    cPlace(6878, "tunnel", "Tunnel lining", 3639, "Blasted, propped and lined: a strong tunnel wall").stack(64),
    cMat(6879, "coach", "Stagecoach", IC_WHEEL, 0x5a3a2a, "Hold it to ride: 1.7 times walking speed on land, faster on roads").stack(1),
    cMat(6880, "grapple", "Grappling hook", IC_TOOL, IRONC, "An iron hook on a rope: right-click at a ledge within 24 blocks to haul yourself up onto it").stack(1),
    cTool(6881, "felling", "Felling axe", IC_TOOL, 0xb0b8c0, TOOL_AXE, 5, 1800, "A long steel axe with a crosscut saw: fells fastest and lasts long"),
    cMat(6882, "scissors", "Scissors and razors", IC_BLADE, 0xc0c8d0, "Cut cloth clean: the sewing machine's batches need them (in your pack)").stack(1),
    cPlace(6883, "spur", "Rail track", BK_RAIL, "Iron rails on sleepers: lay it flat; a minecart, train or tram held on it runs fast").stack(64),
};

// ============================================================================================================
// Blocks
// ============================================================================================================
static const CBlock BLOCKS_[] = {
    // mechanical power
    {BK_HEADRACE, 6800, "Headrace", CF_SLAB, CT(CT_SMOOTH, 0x4a6a8a), CT(CT_BRICK, 0x8e8a84), 2.5f, TOOL_HAMMER},
    {BK_WHEEL, 6801, "Water wheel", CF_BOX, CT(CT_PLANKS, 0x9a7048), CT(CT_GRID, 0x6a4a2c), 1.5f, TOOL_AXE, 0, CU_NONE, 0, true, true},
    {BK_WINDMILL, 6802, "Windmill", CF_TALL, CT(CT_PLANKS, 0x9a7048), CT(CT_CLOTH, 0xc8b0a0), 1.5f, TOOL_AXE, 0, CU_NONE, 0, true, true},
    {BK_SHAFT, 6803, "Line shaft", CF_POST, CT(CT_LOGS, 0x9a7048), CT(CT_LOGS, 0x9a7048), 1.0f, TOOL_AXE, 0, CU_NONE, 0, true, true},
    {3604, 6804, "Gristmill", CF_STATION, CT(CT_ROUGH, 0x8a7a6a), CT(CT_PLANKS, 0x9a7048), 2.0f, TOOL_AXE, 0, CU_STATION},
    {3605, 6805, "Sawmill", CF_STATION, CT(CT_METAL, 0x9aa4b0), CT(CT_PLANKS, 0x9a7048), 2.0f, TOOL_AXE, 0, CU_STATION},
    {3606, 6806, "Ore crusher", CF_CUBE, CT(CT_METAL, 0x6a6a70), CT(CT_MACHINE, 0xd8b030), 3.0f, TOOL_HAMMER, 0, CU_STATION},
    {3607, 6807, "Water pump", CF_BOX, CT(CT_SMOOTH, 0x4a6a8a), CT(CT_PLANKS, 0x9a7048), 1.5f, TOOL_AXE, 0, CU_STATION},
    {3608, 6808, "Oil press", CF_STATION, CT(CT_PLANKS, 0x6a4a2c), CT(CT_MACHINE, 0xa05a40), 1.5f, TOOL_AXE, 0, CU_STATION},
    {3609, 6809, "Wind pump", CF_TALL, CT(CT_METAL, 0x6a6a70), CT(CT_GRID, 0x6a6a70), 2.0f, TOOL_HAMMER, 0, CU_STATION},
    {3610, 6810, "Bucket elevator", CF_TALL, CT(CT_PLANKS, 0x9a7048), CT(CT_GRID, 0x9a7048), 1.5f, TOOL_AXE, 0, CU_STORAGE, 9, true, true},
    {3611, 6811, "Fulling mill", CF_STATION, CT(CT_PLANKS, 0x9a7048), CT(CT_MACHINE, 0x9a8070), 1.5f, TOOL_AXE, 0, CU_STATION},
    {3612, 6812, "Paper mill", CF_STATION, CT(CT_SMOOTH, 0xe8e4dc), CT(CT_MACHINE, 0xa05a40), 1.5f, TOOL_AXE, 0, CU_STATION},
    {3613, 6813, "Stamp mill", CF_TALL, CT(CT_METAL, 0x6a6a70), CT(CT_MACHINE, 0x3a3a3e), 3.0f, TOOL_HAMMER, 0, CU_STATION},
    {3614, 6814, "Spinning frame", CF_STATION, CT(CT_GRID, 0x9a7048), CT(CT_PANEL, 0x9a7048), 1.0f, TOOL_AXE, 0, CU_STATION, 0, true, true},
    {3615, 6815, "Wood lathe", CF_STATION, CT(CT_PLANKS, 0x9a7048), CT(CT_MACHINE, 0xa05a40), 1.0f, TOOL_AXE, 0, CU_STATION},
    {3616, 6816, "Powered grindstone", CF_STATION, CT(CT_SMOOTH, 0xa0a0a0), CT(CT_PLANKS, 0x9a7048), 2.0f, TOOL_HAMMER, 0, CU_STATION},
    {3617, 6817, "Winch and capstan", CF_SMALL, CT(CT_LOGS, 0x9a7048), CT(CT_WEAVE, 0xb89a60), 1.0f, TOOL_AXE, 0, CU_TEXT, 0, true, true},
    {3618, 6818, "Clock tower", CF_TALL, CT(CT_SMOOTH, 0xd8d4c8), CT(CT_BRICK, 0xb0aaa0), 5.0f, TOOL_HAMMER, 0, CU_TIME, 0},
    {3619, 6819, "Water clock", CF_SMALL, CT(CT_SMOOTH, 0x4a6a8a), CT(CT_SMOOTH, 0xb06a48), 0.8f, TOOL_NONE, 0, CU_TIME, 0},
    {BK_TIDEMILL, 6820, "Tide mill", CF_BOX, CT(CT_PLANKS, 0x6a4a2c), CT(CT_BRICK, 0x8e8a84), 3.0f, TOOL_HAMMER},
    {BK_TREAD, 6821, "Treadwheel", CF_BOX, CT(CT_PLANKS, 0x9a7048), CT(CT_GRID, 0x9a7048), 1.0f, TOOL_AXE, 0, CU_NONE, 0, true, true},
    {BK_GIN, 6822, "Horse gin", CF_STATION, CT(CT_LOGS, 0x9a7048), CT(CT_PLANKS, 0x6a4a2c), 1.5f, TOOL_AXE, 0, CU_STATION, 0, true, true},
    {3623, 6823, "Log flume", CF_SLAB, CT(CT_SMOOTH, 0x4a6a8a), CT(CT_PLANKS, 0x9a7048), 0.8f, TOOL_AXE, 0, CU_NONE, 0, true, true},
    {3624, 6825, "Cotton gin", CF_BOX, CT(CT_GRID, 0x9a7048), CT(CT_MACHINE, 0xa05a40), 1.0f, TOOL_AXE, 0, CU_STATION},
    {3625, 6826, "Oil mill", CF_CUBE, CT(CT_ROUGH, 0x8a7a6a), CT(CT_MACHINE, 0x3a3a3e), 2.5f, TOOL_HAMMER, 0, CU_STATION},
    {3626, 6827, "Threshing machine", CF_BOX, CT(CT_PLANKS, 0x9a7048), CT(CT_MACHINE, 0xa05a40), 1.5f, TOOL_AXE, 0, CU_STATION},
    // ironworks
    {3630, 6850, "Lined bloomery", CF_CUBE, CT(CT_ROUGH, 0x6a5038), CT(CT_BRICK, 0xb0aaa0), 4.0f, TOOL_HAMMER, 6, CU_STATION},
    {3631, 6852, "Forge", CF_STATION, CT(CT_LAMP, 0xc06030), CT(CT_BRICK, 0x8e8a84), 4.0f, TOOL_HAMMER, 8, CU_STATION},
    {3632, 6853, "Trip hammer", CF_TALL, CT(CT_METAL, 0x6a6a70), CT(CT_LOGS, 0x6a4a2c), 3.0f, TOOL_HAMMER, 0, CU_STATION},
    {BK_RAIL, 6883, "Rail track", CF_CARPET, CT(CT_GRID, 0x6a6a70), CT(CT_PLANKS, 0x6a4a2c), 1.0f, TOOL_HAMMER, 0, CU_NONE, 0, false},
    {3634, 6866, "Cupola furnace", CF_TALL, CT(CT_LAMP, 0xe07030), CT(CT_METAL, 0x4a4a52), 5.0f, TOOL_HAMMER, 6, CU_STATION},
    {3635, 6867, "Iron stove", CF_BOX, CT(CT_METAL, 0x3a3a3e), CT(CT_LAMP, 0xc06030), 4.0f, TOOL_HAMMER, 8, CU_STATION, 0, true, false, 30},
    {3636, 6870, "Vise bench", CF_STATION, CT(CT_METAL, 0x6a6a70), CT(CT_PLANKS, 0x9a7048), 2.0f, TOOL_AXE, 0, CU_STATION},
    {3637, 6874, "Iron safe", CF_BOX, CT(CT_METAL, 0x3a3a3e), CT(CT_PANEL, 0x3a3a42), 10.0f, TOOL_HAMMER, 0, CU_STORAGE, 27},
    {3638, 6876, "Wrought iron fence", CF_PANEL, CT(CT_GRID, 0x6a4a2c), CT(CT_GRID, 0x6a4a2c), 5.0f, TOOL_HAMMER},
    {3639, 6878, "Tunnel lining", CF_CUBE, CT(CT_BRICK, 0x8e8a84), CT(CT_BRICK, 0x8e8a84), 6.0f, TOOL_HAMMER},
    {3640, 6863, "Adit frame", CF_TABLE, TX_LOG_TOP, TX_LOG_SIDE, 1.5f, TOOL_AXE, 0, CU_NONE, 0, true, true},
};

// ============================================================================================================
// Recipes
// ============================================================================================================
static const CRecipe RECIPES_[] = {
    // ---------------- mechanical power ----------------
    {"Treadwheel", 6821, 1, {{IT_PLANKS, 6}, {"rope", 1}, {IT_STICK, 4}}, AT_BENCH, TOOL_AXE, 0, -1, "Power before water: a wheel you walk. 2 power while you stand by it."},
    {"Treadwheel (cord)", 6821, 1, {{IT_PLANKS, 6}, {IT_CORDAGE, 3}, {IT_STICK, 4}}, AT_BENCH, TOOL_AXE},
    {"Line shafts", 6803, 4, {{"#log", 1}, {"bushing", 1}, {"plantoil", 1}}, AT_BENCH, TOOL_AXE, 0, -1, "Shafts on bronze bushings, oiled: join wheels to machines."},
    {"Line shafts (greased)", 6803, 4, {{"#log", 1}, {IT_BRONZE_INGOT, 1}, {IT_FAT, 1}}, AT_BENCH, TOOL_AXE, 0, -1, "Bronze pins and a fat-greased wooden shaft."},
    {"Line shafts (machined)", 6803, 8, {{"#log", 1}, {SHAFTSB, 1}}, AT_BENCH, TOOL_AXE},
    {"Headrace", 6800, 2, {{IT_STONE, 4}, {IT_PLANKS, 2}}, AT_HAND, TOOL_DIGGER, 0, -1, "Dig a channel and line it: set it beside a water wheel for 2 more power."},
    {"Water wheel", 6801, 1, {{IT_PLANKS, 8}, {"bushing", 2}, {IT_STICK, 4}}, AT_BENCH, TOOL_AXE},
    {"Water wheel (bronze pins)", 6801, 1, {{IT_PLANKS, 8}, {IT_BRONZE_INGOT, 1}, {IT_STICK, 4}}, AT_BENCH, TOOL_AXE, 0, -1, "Set it beside water: 4 power to the machines joined to it."},
    {"Windmill", 6802, 1, {{IT_PLANKS, 10}, {5730, 4}, {"bushing", 2}}, AT_BENCH, TOOL_AXE},
    {"Windmill (hide sails)", 6802, 1, {{IT_PLANKS, 10}, {IT_HIDE, 4}, {IT_BRONZE_INGOT, 1}, {IT_CORDAGE, 2}}, AT_BENCH, TOOL_AXE, 0, -1, "Under the open sky: 3 power, more higher up."},
    {"Horse gin", 6822, 1, {{SHAFTS, 2}, {IT_PLANKS, 4}, {IT_CORDAGE, 2}, {"tack", 1}}, AT_BENCH, TOOL_AXE},  // (v130: the tack the gin's animal wears)
    {"Tide mill", 6820, 1, {{"wheel", 1}, {"#dressed", 4}}, AT_BENCH, TOOL_HAMMER},
    {"Gristmill", 6804, 1, {{SHAFTS, 2}, {IT_STONE, 6}, {IT_PLANKS, 4}}, AT_BENCH, TOOL_HAMMER},
    {"Sawmill", 6805, 1, {{SHAFTS, 2}, {STEEL, 1}, {IT_PLANKS, 4}}, AT_BENCH, TOOL_AXE},
    {"Sawmill (iron blade)", 6805, 1, {{SHAFTS, 2}, {IT_IRON_INGOT, 3}, {IT_PLANKS, 4}}, AT_BENCH, TOOL_AXE},
    {"Ore crusher", 6806, 1, {{SHAFTS, 2}, {IT_BRONZE_INGOT, 2}, {IT_IRON_INGOT, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Water pump", 6807, 1, {{SHAFTS, 1}, {IT_PLANKS, 4}, {"pipes", 2}}, AT_BENCH, TOOL_AXE},
    {"Water pump (copper)", 6807, 1, {{SHAFTS, 1}, {IT_PLANKS, 4}, {IT_COPPER_INGOT, 1}}, AT_BENCH, TOOL_AXE},
    {"Oil press", 6808, 1, {{SHAFTS, 1}, {IT_PLANKS, 4}, {IT_STONE, 2}}, AT_BENCH, TOOL_AXE},
    {"Wind pump", 6809, 1, {{"windmill", 1}, {"pump", 1}}, AT_BENCH, TOOL_HAMMER},
    {"Bucket elevator", 6810, 1, {{SHAFTS, 2}, {IT_PLANKS, 4}, {"bucket", 2}}, AT_BENCH, TOOL_AXE},
    {"Bucket elevator (pots)", 6810, 1, {{SHAFTS, 2}, {IT_PLANKS, 4}, {IT_POT, 4}}, AT_BENCH, TOOL_AXE},
    {"Fulling mill", 6811, 1, {{SHAFTS, 1}, {IT_PLANKS, 6}, {"#cloth", 1}}, AT_BENCH, TOOL_AXE},
    {"Fulling mill (plain)", 6811, 1, {{SHAFTS, 1}, {IT_PLANKS, 8}}, AT_BENCH, TOOL_AXE},
    {"Paper mill", 6812, 1, {{SHAFTS, 1}, {IT_FIBER, 4}, {IT_POT_WATER, 1}, {IT_PLANKS, 4}}, AT_BENCH, TOOL_AXE},
    {"Stamp mill", 6813, 1, {{SHAFTS, 2}, {IT_IRON_INGOT, 4}, {"#log", 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Spinning frame", 6814, 1, {{IT_PLANKS, 4}, {SHAFTS, 1}, {IT_STICK, 4}}, AT_BENCH, TOOL_AXE},
    {"Wood lathe", 6815, 1, {{SHAFTS, 1}, {IT_PLANKS, 4}, {IT_IRON_INGOT, 1}}, AT_BENCH, TOOL_AXE},
    {"Powered grindstone", 6816, 1, {{SHAFTS, 1}, {"grindstone", 1}}, AT_BENCH, TOOL_HAMMER},
    {"Powered grindstone (cut)", 6816, 1, {{SHAFTS, 1}, {IT_STONE, 3}, {ABRASIVE, 1}}, AT_BENCH, TOOL_HAMMER},
    {"Winch and capstan", 6817, 1, {{SHAFTS, 1}, {"rope", 2}}, AT_BENCH, TOOL_AXE},
    {"Clock tower", 6818, 1, {{"clock", 1}, {"#dressed", 8}, {"bell", 1}}, AT_BENCH, TOOL_HAMMER},
    {"Clock tower (bronze chime)", 6818, 1, {{"clock", 1}, {"#dressed", 8}, {IT_BRONZE_INGOT, 2}}, AT_BENCH, TOOL_HAMMER},
    {"Water clock", 6819, 1, {{IT_POT, 2}, {"pipes", 1}}, AT_BENCH},
    {"Water clock (reed)", 6819, 1, {{IT_POT, 3}, {IT_REED, 2}}, AT_BENCH},
    {"Log flume", 6823, 4, {{IT_PLANKS, 3}}, AT_BENCH, TOOL_AXE},
    {"Cotton gin", 6825, 1, {{SHAFTS, 1}, {IT_PLANKS, 3}, {IT_IRON_INGOT, 1}}, AT_BENCH, TOOL_AXE},
    {"Oil mill", 6826, 1, {{SHAFTS, 2}, {"press", 1}, {IT_STONE, 4}}, AT_BENCH, TOOL_HAMMER},
    {"Threshing machine", 6827, 1, {{SHAFTS, 2}, {IT_PLANKS, 6}, {IT_IRON_INGOT, 1}}, AT_BENCH, TOOL_AXE},
    // ---------------- ironworks ----------------
    {"Lined bloomery", 6850, 1, {{IT_STONE, 8}, {"fireclay", 4}, {"refract", 4}}, AT_BENCH, TOOL_HAMMER},
    {"Bellows", 6851, 1, {{"leather", 2}, {IT_PLANKS, 2}}, AT_BENCH, TOOL_KNIFE},
    {"Bellows (rawhide)", 6851, 1, {{IT_HIDE, 2}, {IT_PLANKS, 2}, {IT_CORDAGE, 1}}, AT_BENCH, TOOL_KNIFE},
    {"Forge", 6852, 1, {{IT_STONE, 8}, {6851, 1}, {blockItem(B_ANVIL), 1}}, AT_BENCH, TOOL_HAMMER},
    {"Trip hammer", 6853, 1, {{SHAFTS, 2}, {IT_IRON_INGOT, 4}, {"#log", 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Steel pick", 6856, 1, {{STEEL, 3}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Steel axe", 6857, 1, {{STEEL, 3}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Steel knife", 6858, 1, {{STEEL, 1}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Steel shovel", 6859, 1, {{STEEL, 1}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Iron wedges", 6860, 4, {{WROUGHT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Ironware", 6861, 4, {{WROUGHT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Ironware (ingot)", 6861, 2, {{IT_IRON_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Rail track", 6883, 8, {{RAILSTOCK, 2}, {IT_PLANKS, 2}}, AT_BENCH, TOOL_HAMMER},
    {"Adit frame", 6863, 1, {{"props", 3}, {IT_STONE, 2}}, AT_HAND, TOOL_DIGGER},
    {"Cupola furnace", 6866, 1, {{IT_IRON_INGOT, 4}, {"refract", 6}, {COKE, 4}}, AT_BENCH, TOOL_HAMMER},
    {"Cupola furnace (magnesia)", 6866, 1, {{IT_IRON_INGOT, 4}, {6865, 4}, {COKE, 4}}, AT_BENCH, TOOL_HAMMER},
    {"Iron stove (wrought)", 6867, 1, {{IRONWARE, 2}, {IT_IRON_INGOT, 4}}, AT_ANVIL, TOOL_HAMMER},
    {"Woodworking tools", 6869, 1, {{STEEL, 1}, {IT_PLANKS, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Planks (woodworking tools)", IT_PLANKS, 6, {{"#log", 1}}, AT_BENCH, TOOL_NONE, 0, 6869, "Sawn and planed: six planks from a log."},
    {"Vise bench", 6870, 1, {{IT_IRON_INGOT, 3}, {IT_PLANKS, 4}, {"workbench", 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Horseshoes", 6872, 4, {{IT_IRON_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Chain and anchor", 6873, 2, {{IT_IRON_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Iron safe", 6874, 1, {{STEEL, 6}, {SPRINGS, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Steel blades", 6875, 1, {{STEEL, 1}, {IT_PLANKS, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Wrought iron fence", 6876, 6, {{WROUGHT, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Tinplate", 6877, 4, {{IT_IRON_INGOT, 1}, {IT_TIN_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Tunnel lining", 6878, 8, {{"powder", 1}, {"props", 4}, {RAILSTOCK, 1}}, AT_BENCH, TOOL_HAMMER},
    {"Tunnel lining (dressed)", 6878, 4, {{"#dressed", 4}, {"props", 2}}, AT_BENCH, TOOL_HAMMER},
    {"Stagecoach", 6879, 1, {{"wagon", 1}, {SPRINGS, 4}, {6872, 4}}, AT_BENCH, TOOL_AXE, 0, -1, "Hold it to ride: 1.7 times walking speed on land."},
    {"Grappling hook", 6880, 1, {{IT_IRON_INGOT, 2}, {"rope", 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Felling axe", 6881, 1, {{STEEL, 3}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Scissors and razors", 6882, 1, {{STEEL, 1}}, AT_ANVIL, TOOL_HAMMER},
    // the vise bench (a MAKE station): better yields
    {"Planks (vise)", IT_PLANKS, 6, {{"#log", 1}}, 6870, TOOL_AXE},
    {"Sticks (vise)", IT_STICK, 8, {{IT_PLANKS, 1}}, 6870, TOOL_KNIFE},
    {"Ironware (vise)", 6861, 6, {{WROUGHT, 1}}, 6870, TOOL_HAMMER},
    {"Horseshoes (vise)", 6872, 6, {{IT_IRON_INGOT, 1}}, 6870, TOOL_HAMMER},
};

// ============================================================================================================
// Stations
// ============================================================================================================
static const CStation STATIONS_[] = {
    {6804, ST_PROCESS, "Gristmill", "Grain in: flour out. Needs 2 power from a wheel, windmill or gin it touches or is joined to by shafts.", 1, false, 0, NEED_POWER, 2, POWER_TEXT},
    {6805, ST_PROCESS, "Sawmill", "Logs in: six planks and sawdust. Planks in: sticks. Needs 3 power.", 1, false, 0, NEED_POWER, 3, POWER_TEXT},
    {6806, ST_PROCESS, "Ore crusher", "Ore in: 11 nuggets (9 make an ore, so more metal). Cobble to gravel, gravel to sand. Needs 3 power.", 1, false, 0, NEED_POWER, 3, POWER_TEXT},
    {6807, ST_PROCESS, "Water pump", "Empty pots, buckets, bottles or waterskins in: they come out full. Needs 2 power.", 1, false, 0, NEED_POWER, 2, POWER_TEXT},
    {6808, ST_PROCESS, "Oil press", "Oilseed, blubber or fish in: oil out. Needs 2 power.", 1, false, 0, NEED_POWER, 2, POWER_TEXT},
    {6809, ST_PROCESS, "Wind pump", "Empty pots or bottles in: under the open sky the wind fills them.", 1, false, 0, NEED_SKY, 0, "Needs the open sky above it"},
    {6811, ST_PROCESS, "Fulling mill", "Wool or cloth in: felt out. Needs 2 power.", 1, false, 0, NEED_POWER, 2, POWER_TEXT},
    {6812, ST_PROCESS, "Paper mill", "Fibre, reeds or sawdust and a pot of water: paper by the stack. Needs 2 power.", 2, false, 0, NEED_POWER, 2, POWER_TEXT},
    {6813, ST_PROCESS, "Stamp mill", "Ore in: 12 nuggets. Garnet and quartz to abrasive. Needs 3 power.", 1, false, 0, NEED_POWER, 3, POWER_TEXT},
    {6814, ST_PROCESS, "Spinning frame", "Fibre, wool or flax in: cord out. Needs 1 power.", 1, false, 0, NEED_POWER, 1, POWER_TEXT},
    {6815, ST_PROCESS, "Wood lathe", "Planks or logs in: bowls, chairs, sticks. Needs 1 power.", 1, false, 0, NEED_POWER, 1, POWER_TEXT},
    {6816, ST_PROCESS, "Powered grindstone", "Garnet, quartz or shards in: abrasive or grog. Needs 1 power.", 1, false, 0, NEED_POWER, 1, POWER_TEXT},
    {6822, ST_PROCESS, "Horse gin", "Put fodder in (grain, or fibre as hay): while the beast eats it walks the circle, and the gin gives 4 power to the shafts it touches.", 1, false, 0},
    {6825, ST_PROCESS, "Cotton gin", "Flax in: lots of fibre. Needs 1 power.", 1, false, 0, NEED_POWER, 1, POWER_TEXT},
    {6826, ST_PROCESS, "Oil mill", "Everything the oil press does, and oilseed one for one. Needs 3 power.", 1, false, 0, NEED_POWER, 3, POWER_TEXT, false, 6808},
    {6827, ST_PROCESS, "Threshing machine", "Grain in: meal and straw (fibre). Needs 2 power.", 1, false, 0, NEED_POWER, 2, POWER_TEXT},
    // ironworks
    {6850, ST_PROCESS, "Lined bloomery", "Iron ore, bog iron or lodestone in, charcoal or coke as fuel (one step hotter): iron bloom and slag.", 1, true, 1},
    {6852, ST_PROCESS, "Forge", "Charcoal or coke as fuel (one step hotter). Bloom to wrought iron; wrought or ingots and charcoal to steel; rails, springs, tool steel, alloy steels.", 2, true, 1},
    {6853, ST_PROCESS, "Trip hammer", "Blooms to wrought iron (two for one), steel to plate, steel and rope to wire rope. Needs 3 power, no fuel.", 2, false, 0, NEED_POWER, 3, POWER_TEXT},
    {6866, ST_PROCESS, "Cupola furnace", "Coke as fuel. Iron ingots and a mould: stoves, pans; pellets to iron.", 2, true, 0},
    {6867, ST_PROCESS, "Iron stove", "Burns any fuel to warm the room, and cooks what a hearth cooks.", 1, true, 0, NEED_NONE, 0, "", true, 5132},
    {6870, ST_MAKE, "Vise bench", "Clamped work: more from every cut."},
};

// ============================================================================================================
// Processes
// ============================================================================================================
static const CProc PROCS_[] = {
    // the horse gin eats (and gives dung)
    {6822, {{"#grain", 1}}, DUNG, 1, 60, 0, -1, 0, "Feed: grain"},
    {6822, {{IT_FIBER, 4}}, DUNG, 1, 45, 0, -1, 0, "Feed: hay"},
    // gristmill
    {6804, {{"#grain", 2}}, IT_FLOUR, 3, 10, 0, -1, 0, "Flour"},
    // sawmill
    {6805, {{"#log", 1}}, IT_PLANKS, 6, 8, 0, SAWDUST, 2, "Planks"},
    {6805, {{IT_PLANKS, 1}}, IT_STICK, 6, 3, 0, -1, 0, "Sticks"},
    // ore crusher: nuggets (9 make an ore again)
    {6806, {{"feore", 1}}, N_IRON, 11, 8, 0, -1, 0, "Iron nuggets"},
    {6806, {{"cuore", 1}}, N_COPPER, 11, 8, 0, -1, 0, "Copper nuggets"},
    {6806, {{"snore", 1}}, N_TIN, 11, 8, 0, -1, 0, "Tin nuggets"},
    {6806, {{"auore", 1}}, N_GOLD, 11, 8, 0, -1, 0, "Gold nuggets"},
    {6806, {{"agore", 1}}, N_SILVER, 11, 8, 0, -1, 0, "Silver nuggets"},
    {6806, {{"galena", 1}}, N_LEAD, 11, 8, 0, -1, 0, "Lead nuggets"},
    {6806, {{IT_STONE, 1}}, IT_GRAVEL, 1, 4, 0, -1, 0, "Gravel"},
    {6806, {{IT_GRAVEL, 1}}, IT_SAND, 1, 4, 0, -1, 0, "Sand"},
    // pumps
    {6807, {{IT_POT, 1}}, IT_POT_WATER, 1, 3, 0, -1, 0, "Pot of water"},
    {6807, {{IT_BUCKET, 1}}, IT_BUCKET_WATER, 1, 3, 0, -1, 0, "Bucket of water"},
    {6807, {{"bottles", 1}}, 5106, 1, 2, 0, -1, 0, "Bottle of water"},
    {6807, {{IT_SKIN_EMPTY, 1}}, IT_SKIN_FULL, 1, 4, 0, -1, 0, "Full waterskin"},
    {6809, {{IT_POT, 1}}, IT_POT_WATER, 1, 10, 0, -1, 0, "Pot of water"},
    {6809, {{"bottles", 1}}, 5106, 1, 8, 0, -1, 0, "Bottle of water"},
    // oil press (the oil mill too)
    {6808, {{"oilseed", 2}}, "plantoil", 1, 12, 0, -1, 0, "Plant oil"},
    {6808, {{IT_BLUBBER, 1}}, IT_WHALE_OIL, 1, 10, 0, -1, 0, "Whale oil"},
    {6808, {{IT_RAW_FISH, 3}}, IT_FISH_OIL, 1, 10, 0, -1, 0, "Fish oil"},
    {6826, {{"oilseed", 1}}, "plantoil", 1, 6, 0, -1, 0, "Plant oil"},
    // fulling, paper, spinning, turning, grinding, ginning, threshing
    {6811, {{IT_WOOL, 3}}, "felt", 1, 12, 0, -1, 0, "Felt"},
    {6811, {{"#cloth", 2}}, "felt", 1, 10, 0, -1, 0, "Felt"},
    {6812, {{IT_FIBER, 4}, {IT_POT_WATER, 1}}, IT_PAPER, 6, 15, 0, IT_POT, 1, "Paper"},
    {6812, {{IT_REED, 4}, {IT_POT_WATER, 1}}, IT_PAPER, 6, 15, 0, IT_POT, 1, "Paper"},
    {6812, {{SAWDUST, 4}, {IT_POT_WATER, 1}}, IT_PAPER, 4, 15, 0, IT_POT, 1, "Paper"},
    {6813, {{"feore", 1}}, N_IRON, 12, 10, 0, -1, 0, "Iron nuggets"},
    {6813, {{"cuore", 1}}, N_COPPER, 12, 10, 0, -1, 0, "Copper nuggets"},
    {6813, {{"snore", 1}}, N_TIN, 12, 10, 0, -1, 0, "Tin nuggets"},
    {6813, {{"auore", 1}}, N_GOLD, 12, 10, 0, -1, 0, "Gold nuggets"},
    {6813, {{"agore", 1}}, N_SILVER, 12, 10, 0, -1, 0, "Silver nuggets"},
    {6813, {{"galena", 1}}, N_LEAD, 12, 10, 0, -1, 0, "Lead nuggets"},
    {6813, {{"garnet", 1}}, ABRASIVE, 3, 8, 0, -1, 0, "Abrasive"},
    {6814, {{IT_FIBER, 3}}, IT_CORDAGE, 3, 3, 0, -1, 0, "Cord"},
    {6814, {{IT_WOOL, 1}}, IT_CORDAGE, 2, 3, 0, -1, 0, "Wool cord"},
    {6814, {{"flax", 1}}, IT_CORDAGE, 3, 3, 0, -1, 0, "Linen cord"},
    {6815, {{IT_PLANKS, 1}}, "bowls", 2, 6, 0, -1, 0, "Bowls"},
    {6815, {{IT_PLANKS, 3}}, 5201, 1, 10, 0, -1, 0, "Turned chair"},
    {6815, {{"#log", 1}}, IT_STICK, 12, 6, 0, -1, 0, "Sticks"},
    {6816, {{"garnet", 1}}, ABRASIVE, 3, 6, 0, -1, 0, "Abrasive"},
    {6816, {{"quartz", 1}}, ABRASIVE, 2, 6, 0, -1, 0, "Abrasive"},
    {6816, {{IT_SHARDS, 2}}, "grog", 3, 4, 0, -1, 0, "Grog"},
    {6825, {{"flax", 1}}, IT_FIBER, 6, 4, 0, -1, 0, "Fibre"},
    {6825, {{blockItem(B_WILD_COTTON), 1}}, IT_FIBER, 6, 4, 0, -1, 0, "Cotton fibre"},  // (v130)
    {6827, {{"#grain", 3}}, IT_FLOUR, 2, 8, 0, IT_FIBER, 3, "Meal and straw"},
    // coke in the charcoal clamp and retort (B1's stations)
    {5078, {{"coal", 1}}, COKE, 1, 80, 0, -1, 0, "Coke"},
    {5079, {{"coal", 2}}, COKE, 2, 50, 1, 5080, 1, "Coke and tar"},
    // magnesia in the updraft kiln (B1)
    {5070, {{"magnesite", 1}}, 6865, 2, 30, 2, -1, 0, "Magnesia"},
    // the lined bloomery
    {6850, {{"feore", 2}}, IT_IRON_BLOOM, 3, 30, 3, SLAG, 1, "Iron bloom"},
    {6850, {{blockItem(B_BOG_IRON), 2}}, IT_IRON_BLOOM, 2, 30, 3, SLAG, 1, "Iron bloom"},
    {6850, {{"lode", 2}}, IT_IRON_BLOOM, 3, 30, 3, SLAG, 1, "Iron bloom"},
    {6850, {{N_IRON, 9}}, IT_IRON_BLOOM, 1, 15, 3, SLAG, 1, "Iron bloom"},
    // the forge (recipes with two inputs first: the first that matches runs)
    {6852, {{IT_IRON_BLOOM, 1}}, WROUGHT, 1, 15, 2, SLAG, 1, "Wrought iron"},
    {6852, {{WROUGHT, 2}, {IT_CHARCOAL, 1}}, STEEL, 1, 25, 3, -1, 0, "Steel"},
    {6852, {{IT_IRON_INGOT, 2}, {IT_CHARCOAL, 1}}, STEEL, 1, 25, 3, -1, 0, "Steel"},
    {6852, {{STEEL, 1}, {ABRASIVE, 1}}, TOOLSTEEL, 1, 25, 3, -1, 0, "Tool steel (case-hardened)"},
    {5693, {{STEEL, 2}, {IT_CHARCOAL, 1}}, TOOLSTEEL, 2, 40, 3, -1, 0, "Crucible tool steel"},
    {6852, {{STEEL, 2}, {"ferromang", 1}}, 6918, 2, 30, 3, -1, 0, "Manganese steel"},
    {6852, {{STEEL, 2}, {"ferrochrome", 1}}, 6918, 2, 30, 3, -1, 0, "Chrome steel"},
    {6852, {{STEEL, 2}, {"ferromoly", 1}}, 6918, 2, 30, 3, -1, 0, "Molybdenum steel"},
    {6852, {{WROUGHT, 2}}, RAILSTOCK, 4, 15, 2, -1, 0, "Rail stock"},
    {6852, {{STEEL, 1}}, SPRINGS, 4, 15, 3, -1, 0, "Springs"},
    // the trip hammer (no fuel)
    {6853, {{IT_IRON_BLOOM, 1}}, WROUGHT, 2, 10, 0, SLAG, 1, "Wrought iron"},
    {6853, {{STEEL, 1}, {"rope", 1}}, WIREROPE, 2, 15, 0, -1, 0, "Wire rope"},
    {6853, {{STEEL, 1}}, PLATE, 2, 12, 0, -1, 0, "Plate"},
    {6853, {{WROUGHT, 1}}, IRONWARE, 6, 8, 0, -1, 0, "Ironware"},
    // the cupola (coke)
    {6866, {{"pigiron", 4}, {"mould", 1}}, 6867, 1, 30, 3, SLAG, 1, "Iron stove"},
    {6866, {{"pigiron", 1}, {"mould", 1}}, 6868, 2, 20, 3, -1, 0, "Pans"},
    {6866, {{PELLETS, 2}}, IT_IRON_INGOT, 2, 20, 3, SLAG, 1, "Iron"},
    {6866, {{IT_IRON_INGOT, 2}}, "pigiron", 2, 20, 3, -1, 0, "Remelt to cast iron"},
};

// ============================================================================================================
// Power parts: sources and shafts (machines are the NEED_POWER stations above and in the other B4 files)
// ============================================================================================================
static const CPowerPart POWER_[] = {
    {BK_SHAFT, PK_SHAFT},
    {3617, PK_SHAFT},                                     // the winch stands in a line like a shaft
    {BK_TREAD, PK_SOURCE, PW_PLAYER, 2},
    {BK_WHEEL, PK_SOURCE, PW_WATER, 4, BK_HEADRACE, 2},
    {BK_WINDMILL, PK_SOURCE, PW_SKY, 3},
    {BK_GIN, PK_SOURCE, PW_RUNNING, 4},
    {BK_TIDEMILL, PK_SOURCE, PW_SEA, 6},
    {BK_STIRLING, PK_SOURCE, PW_FIRE, 2},
    {BK_ENGINE, PK_SOURCE, PW_STEAM, 8, -1, 0, {BK_BOILER, BK_GASIFIER}},
    {BK_STEAMPLANT, PK_SOURCE, PW_RUNNING, 12},
};

CONTENT_CHUNK(b4, CONTENT_ARR(ITEMS), CONTENT_ARR(BLOCKS_), CONTENT_ARR(RECIPES_), CONTENT_ARR(STATIONS_), CONTENT_ARR(PROCS_));
CONTENT_POWER(b4, POWER_);

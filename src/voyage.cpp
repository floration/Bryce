// The end of the campaign (design Stages 14 and 15), in a minimal playable form.
//
// STAGE 14, THE SEED LINE. A planted "Seed (self-replicating)" works on its own: it quarries a 3x3 pit beside it
// (ore is worth 4, rock and sand 1, soil nothing), and once it has 24 units it builds the next seed kit and sets a
// daughter seed down on open, dry, level ground 20-32 blocks away. The daughter does the same. Each seed raises one
// daughter. When a daughter of the second generation stands (the planted seed's granddaughter), the line is proven:
// the seed ship may launch. Seeds work while their chunk is loaded. The station side (feeding it iron and silicon for
// a seed kit by hand) still works as before.
//
// STAGE 15, THE VOYAGE. Right-clicking the seed ship (twice: once to read, once to go) launches it with you aboard.
// A short jump screen, then the destination: a second world with its own seed (derived from the home seed), saved
// in the same world folder as dest.sav beside world.sav. The ship lands with the mission seed beside it. The seed
// surveys the landing region, starts its own power from the new sun (or from a network you wire to it), digs a local
// feedstock (the nearest ore, or rock if there is none) and smelts the first batch. That batch, made from what it dug
// there with power made there, is the win: once, recorded with what was dug, where, and the power source.
// The ship is a ferry: right-clicking it on either world flies you (and it) to the other. A powered interstellar
// teleport link also steps between the worlds once the ship has landed. Your pack, armour, needs, notebooks, what you
// know and the clock go with you; each world keeps its own blocks, chests, machines and creatures.
#include "bryce.h"
#include "content.h"
#include "content_b5.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <unordered_map>

std::string g_saveFile = "world.sav";  // (save.cpp) the save of the world being played, in g_worldDir

// ---------------- the mission (carried between the two worlds) ----------------
enum MState : uint8_t { M_NONE, M_FLYING, M_LANDED, M_WON };
enum SPhase : uint8_t { SP_SURVEY, SP_POWER, SP_DIG, SP_SMELT, SP_DONE };
struct Mission {
    uint8_t state = M_NONE;
    uint8_t away = 0;          // the player is on the destination world
    uint8_t proven = 0;        // Stage 14: a second-generation daughter seed has stood up
    uint8_t phase = SP_SURVEY; // the landed seed's work
    uint32_t destSeed = 0;
    double launchT = 0, landT = 0, wonT = 0;
    int64_t shipHome = 0, shipDest = 0, seedKey = 0;  // (0: none)
    float phaseT = 0;          // seconds of work in this phase
    int16_t want = 0, dug = 0; // feedstock blocks to dig, dug so far
    uint16_t feedBlock = 0;    // the feedstock chosen (block id)
    int64_t firstDug = 0;      // where the first was dug (provenance)
    uint8_t power = 0;         // 1 the new sun, 2 a network built there
    int32_t outItem = -1, outN = 0;
    int64_t target[8] = {};
    int16_t depth = 0;         // how far down the first was dug
};
static Mission s_m;

// ---------------- the seed lines (per world) ----------------
enum LPhase : uint8_t { L_DIG, L_BUILD, L_DEPLOY, L_DONE };
struct Lin {
    uint8_t gen = 0, phase = L_DIG, paused = 0;
    float feed = 0, t = 0;
    int32_t qi = 0;     // next quarry cell
    int64_t child = 0;  // where the daughter stands
};
static std::unordered_map<int64_t, Lin> s_lin;
static constexpr float FEED_NEED = 24, DIG_SECS = 3, BUILD_SECS = 45, RETRY_SECS = 20;
static constexpr int QUARRY_LAYERS = 24;

static const char* planetName(uint32_t seed) {
    static const char* N[8] = {"Halcyon", "Tessaly", "Corrib", "Veyra", "Ostra", "Pellucid", "Ammerin", "Sabeth"};
    return N[(seed >> 7) % 8];
}
static uint32_t destSeedOf(uint32_t home) {
    uint32_t h = home * 2654435761u ^ 0x9E3779B9u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    return h ? h : 1;
}
static bool loaded(int x, int z) { return W.chunk(fdiv(x, CS), fdiv(z, CS), false) != nullptr; }
static bool sunUp() { return g_sunT > 0.27f && g_sunT < 0.73f; }
static uint64_t nowMs() { return GetTickCount64(); }
static std::string dirText(int dx, int dz) {
    static const char* N[8] = {TRN("north"), TRN("north-east"), TRN("east"), TRN("south-east"), TRN("south"), TRN("south-west"), TRN("west"), TRN("north-west")};
    double a = std::atan2((double)dx, (double)-dz);
    int i = ((int)std::lround(a / (PI / 4)) % 8 + 8) % 8;
    return TR(N[i]);
}

// The top of the dry ground in a column: INT_MIN under water, lava or a tree.
static int groundY(int x, int z) {
    int top = W.skyTop(x, z);
    for (int y = top + 2; y >= top - 48; y--) {
        BlockId b = W.get(x, y, z);
        if (b == B_AIR || isCover(b)) continue;
        if (isLiquid(b) || isLeaves(b) || isLog(b)) return INT_MIN;
        if (solidBlock(b)) return y;
    }
    return INT_MIN;
}
// Ground fit for a seed or the ship: dry, level with its four neighbours, clear above.
static bool siteOk(int x, int z, int& gy) {
    gy = groundY(x, z);
    if (gy == INT_MIN || gy < 1) return false;
    for (int d = 0; d < 4; d++) {
        int nx = x + (d == 0) - (d == 1), nz = z + (d == 2) - (d == 3), ny = groundY(nx, nz);
        if (ny == INT_MIN || std::abs(ny - gy) > 1) return false;
    }
    for (int y = gy + 1; y <= gy + 3; y++) { BlockId b = W.get(x, y, z); if (b != B_AIR && !isCover(b)) return false; }
    if (isContentBlock(W.get(x, gy, z))) return false;
    return true;
}
static bool place(int x, int y, int z, BlockId b) {
    W.set(x, y, z, b);
    contentPlaced(x, y, z);  // (the machines' own records: power, process stations, ours)
    return W.get(x, y, z) == b;
}

// ---------------- Stage 14: the seed lines ----------------
static int feedOf(BlockId b) {
    if (isDeposit(b)) return 4;
    if (isHostRock(b) || b == B_SAND || b == B_RED_SANDSTONE) return 1;
    return 0;
}
static bool diggable(BlockId b) {
    return feedOf(b) > 0 || b == B_DIRT || b == B_GRASS || b == B_GRAVEL || b == B_CLAY;
}
static bool quarryCell(int64_t k, int qi, int& x, int& y, int& z) {
    if (qi >= 9 * QUARRY_LAYERS) return false;
    int sx, sy, sz;
    unpackKey(k, sx, sy, sz);
    int layer = qi / 9, c = qi % 9;
    x = sx + 2 + c % 3; z = sz - 1 + c / 3; y = sy - 1 - layer;
    return true;
}
static void linAdd(int64_t k, int gen) { Lin l; l.gen = (uint8_t)gen; s_lin[k] = l; }
static bool deploy(int64_t k, Lin& l) {
    int sx, sy, sz;
    unpackKey(k, sx, sy, sz);
    uint32_t h = (uint32_t)(k * 2654435761u) ^ (uint32_t)(g_time * 7);
    for (int i = 0; i < 16; i++) {
        double a = (h % 6283) / 1000.0 + i * 2.39996, r = 20 + ((h >> 13) + i * 5) % 13;
        int x = sx + (int)std::lround(std::cos(a) * r), z = sz + (int)std::lround(std::sin(a) * r), gy;
        if (!loaded(x, z) || !siteOk(x, z, gy)) continue;
        bool crowded = false;  // (not on top of another seed's work)
        for (auto& kv : s_lin) { int ox, oy, oz; unpackKey(kv.first, ox, oy, oz); if (std::abs(ox - x) < 8 && std::abs(oz - z) < 8) crowded = true; }
        if (crowded) continue;
        if (!place(x, gy + 1, z, (BlockId)B5B_lineage)) continue;
        int64_t ck = blockKey(x, gy + 1, z);
        linAdd(ck, l.gen + 1);
        l.child = ck;
        l.phase = L_DONE;
        sndAt(SND_PLACE, blockCentre(x, gy + 1, z), 1.0f, 0.7f);
        char b[200];
        snprintf(b, sizeof b, TR("Seed %d set down seed %d, %d blocks %s of it, without you."), l.gen, l.gen + 1,
                 (int)std::lround(std::sqrt((double)(x - sx) * (x - sx) + (double)(z - sz) * (z - sz))), dirText(x - sx, z - sz).c_str());
        notice(b);
        if (l.gen + 1 >= 2 && !s_m.proven && !s_m.away) {
            s_m.proven = 1;
            notice("Stage 14: the seed line has raised two generations by itself");
            say("The seed is proven: a granddaughter of the seed you planted is starting up with no help from you. The seed ship can carry a seed now.");
        }
        return true;
    }
    return false;
}
// (v132) after a few tries with no fit ground, the seed clears and levels a patch for its daughter itself: trees,
// bushes and loose cover go, low neighbours are filled with earth. Not over water, lava or another seed's ground.
static std::unordered_map<int64_t, int> s_deployFails;
static bool clearSite(int64_t k) {
    int sx, sy, sz;
    unpackKey(k, sx, sy, sz);
    for (int i = 0; i < 12; i++) {
        double a = i * 0.5236 + (k & 7) * 0.3;
        int x = sx + (int)std::lround(std::cos(a) * 24), z = sz + (int)std::lround(std::sin(a) * 24);
        if (!loaded(x, z) || !loaded(x + 2, z + 2) || !loaded(x - 2, z - 2)) continue;
        bool crowded = false;
        for (auto& kv : s_lin) { int ox, oy, oz; unpackKey(kv.first, ox, oy, oz); if (std::abs(ox - x) < 8 && std::abs(oz - z) < 8) crowded = true; }
        if (crowded) continue;
        int top = W.skyTop(x, z), gy = INT_MIN;
        bool wet = false;
        for (int y = top + 2; y >= top - 48; y--) {
            BlockId b = W.get(x, y, z);
            if (b == B_AIR || isCover(b) || isLeaves(b) || isLog(b)) continue;
            if (isLiquid(b) || isLava(b)) { wet = true; break; }
            if (solidBlock(b)) { gy = y; break; }
        }
        if (wet || gy == INT_MIN || gy < 1 || isContentBlock(W.get(x, gy, z))) continue;
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                for (int y = gy + 1; y <= gy + 8; y++) {
                    BlockId b = W.get(x + dx, y, z + dz);
                    if (b != B_AIR && !isContentBlock(b) && !isLiquid(b)) W.set(x + dx, y, z + dz, B_AIR);
                }
                for (int y = gy; y >= gy - 3; y--) {
                    BlockId b = W.get(x + dx, y, z + dz);
                    if (solidBlock(b) && !isLeaves(b) && !isLog(b)) break;
                    if (!isContentBlock(b)) W.set(x + dx, y, z + dz, B_DIRT);
                }
            }
        int g2;
        if (siteOk(x, z, g2)) return true;
    }
    return false;
}
static void linTick(float dt) {
    std::vector<int64_t> gone;
    std::vector<std::pair<int64_t, Lin*>> work;
    for (auto& kv : s_lin) work.push_back({kv.first, &kv.second});
    for (auto& w : work) {
        int64_t k = w.first;
        Lin& l = *w.second;
        int sx, sy, sz;
        unpackKey(k, sx, sy, sz);
        static std::unordered_map<int64_t, double> lastSeen;  // (v132: a seed out of reach catches up when it is loaded again)
        if (!loaded(sx, sz) || l.paused || l.phase == L_DONE) continue;
        if (W.get(sx, sy, sz) != B5B_lineage) { gone.push_back(k); continue; }
        auto ls = lastSeen.find(k);
        double away = ls != lastSeen.end() ? g_time - ls->second - dt : 0;
        lastSeen[k] = g_time;
        l.t += dt + (float)std::min(std::max(0.0, away), 4.0 * surv::DAY_LEN);
        switch (l.phase) {
        case L_DIG:
            while (l.t >= DIG_SECS && l.phase == L_DIG) {
                l.t -= DIG_SECS;
                int x, y, z;
                bool dug = false;
                while (!dug && quarryCell(k, l.qi, x, y, z)) {
                    l.qi++;
                    BlockId b = W.get(x, y, z);
                    if (!diggable(b)) continue;
                    l.feed += feedOf(b);
                    W.set(x, y, z, B_AIR);
                    if (std::abs(x - PL.pos.x) + std::abs(z - PL.pos.z) < 48) sndAt(SND_BREAK, blockCentre(x, y, z), 0.5f, 0.8f);
                    dug = true;
                }
                if (l.feed >= FEED_NEED || !dug) { l.phase = L_BUILD; l.t = 0; }  // (a worked-out quarry builds with what it has)
            }
            break;
        case L_BUILD:
            if (l.t >= BUILD_SECS) { l.phase = L_DEPLOY; l.t = RETRY_SECS; }
            break;
        case L_DEPLOY:
            if (l.t >= RETRY_SECS) {
                l.t = 0;
                if (deploy(k, l)) s_deployFails.erase(k);
                else if (++s_deployFails[k] >= 3 && clearSite(k)) {
                    s_deployFails.erase(k);
                    if (std::abs(sx - PL.pos.x) + std::abs(sz - PL.pos.z) < 96) say("The seed found no open level ground, so it is clearing and levelling a patch for its daughter.", false);
                    deploy(k, l);
                }
            }
            break;
        default: break;
        }
    }
    for (int64_t k : gone) s_lin.erase(k);
}
static std::string linText(int64_t k, const Lin& l) {
    char b[200];
    const char* who = l.gen == 0 ? "Seed (planted by you)" : "Seed";
    std::string g = l.gen == 0 ? std::string(who) : std::string(who) + " " + std::to_string(l.gen);
    switch (l.phase) {
    case L_DIG: snprintf(b, sizeof b, TR("%s: quarrying the ground beside it, %.0f of %.0f feedstock"), g.c_str(), l.feed, FEED_NEED); break;
    case L_BUILD: snprintf(b, sizeof b, TR("%s: building the next seed kit (%d%%)"), g.c_str(), (int)(100 * l.t / BUILD_SECS)); break;
    case L_DEPLOY: snprintf(b, sizeof b, TR("%s: looking for open, dry, level ground 20-32 blocks away for its daughter (it clears a patch itself after a minute)"), g.c_str()); break;
    default: {
        int cx, cy, cz, sx, sy, sz;
        unpackKey(l.child, cx, cy, cz);
        unpackKey(k, sx, sy, sz);
        snprintf(b, sizeof b, TR("%s: its daughter stands %s"), g.c_str(), dirText(cx - sx, cz - sz).c_str());
    }
    }
    return b;
}

// ---------------- Stage 15: the landed seed ----------------
static bool missionSeedAt(int64_t k) { return s_m.away && s_m.seedKey == k && s_m.state >= M_LANDED; }
static void survey() {
    int sx, sy, sz;
    unpackKey(s_m.seedKey, sx, sy, sz);
    struct C { int64_t k; int d; BlockId b; };
    std::vector<C> ore, rock;
    for (int dy = -1; dy >= -28; dy--)
        for (int dz = -12; dz <= 12; dz++)
            for (int dx = -12; dx <= 12; dx++) {
                BlockId b = W.get(sx + dx, sy + dy, sz + dz);
                int d = dx * dx + dz * dz + dy * dy;
                if (isDeposit(b)) ore.push_back({blockKey(sx + dx, sy + dy, sz + dz), d, b});
                else if (isHostRock(b) && d < 64) rock.push_back({blockKey(sx + dx, sy + dy, sz + dz), d, b});
            }
    auto pick = [](std::vector<C>& v, int want) {
        std::sort(v.begin(), v.end(), [](const C& a, const C& b) { return a.d < b.d; });
        BlockId kind = v[0].b;
        s_m.feedBlock = kind;
        s_m.want = 0;
        for (auto& c : v) if (c.b == kind && s_m.want < want) s_m.target[s_m.want++] = c.k;
    };
    // Metal ores first (iron, copper, tin), then any deposit, then rock (a trace of iron won from it).
    std::vector<C> metal;
    for (auto& c : ore) if (c.b == B_IRON_ORE || c.b == B_COPPER_ORE || c.b == B_TIN_ORE || c.b == B_BOG_IRON || c.b == B_MAGNETITE || c.b == B_NATIVE_COPPER || c.b == B_MALACHITE) metal.push_back(c);
    if (!metal.empty()) pick(metal, 4);
    else if (!ore.empty()) pick(ore, 4);
    else if (!rock.empty()) pick(rock, 8);
    else { s_m.feedBlock = 0; s_m.want = 0; }
}
static void outputOf(BlockId b, int& item, int& n) {
    if (b == B_IRON_ORE || b == B_BOG_IRON || b == B_MAGNETITE) { item = IT_IRON_INGOT; n = 4; }
    else if (b == B_COPPER_ORE || b == B_NATIVE_COPPER || b == B_MALACHITE) { item = IT_COPPER_INGOT; n = 4; }
    else if (b == B_TIN_ORE) { item = IT_TIN_INGOT; n = 4; }
    else if (isDeposit(b) && BLOCKS[b].drop >= 0) { item = BLOCKS[b].drop; n = 8; }  // (concentrate: what the deposit gives, washed and sorted)
    else { item = IT_IRON_INGOT; n = 1; }  // (rock: a trace of iron)
}
static bool seedPowered(int x, int y, int z, uint8_t& src) {
    for (int d = 0; d < 6; d++) {  // a network built there: a generator beside it, or anything powered it touches
        static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, 1, 0}, {0, -1, 0}};
        int64_t nk = blockKey(x + D[d][0], y + D[d][1], z + D[d][2]);
        if (b5NetworkLive(nk)) { src = 2; return true; }
    }
    if (sunUp() && W.skyTop(x, z) <= y) { src = 1; return true; }
    return false;
}
static void win(int x, int y, int z);
static void missionTick(float dt) {
    if (!s_m.away || s_m.state != M_LANDED || !s_m.seedKey) return;
    int sx, sy, sz;
    unpackKey(s_m.seedKey, sx, sy, sz);
    if (!loaded(sx, sz)) return;
    if (W.get(sx, sy, sz) != B5B_lineage) {  // (broken: set a seed down again on this world and it takes over)
        s_m.seedKey = 0;
        say("The landed seed is gone. Set a Seed (self-replicating) down on this world and it takes up the mission.", false);
        return;
    }
    uint8_t src = 0;
    switch (s_m.phase) {
    case SP_SURVEY:
        s_m.phaseT += dt;
        if (s_m.phaseT >= 12) {
            survey();
            s_m.phase = SP_POWER;
            s_m.phaseT = 0;
            s_m.dug = 0;
            if (s_m.want) {
                int tx, ty, tz;
                unpackKey(s_m.target[0], tx, ty, tz);
                say(TRF("The landed seed has surveyed the ground: %s, %d blocks down, %s. It will start there.", TR(BLOCKS[s_m.feedBlock].name), sy - ty,
                        dirText(tx - sx, tz - sz).c_str()));
            } else say("The landed seed finds no ore or rock it can work within 12 blocks and 28 down. Break it, carry it to rockier ground and set it down again.", false);
        }
        break;
    case SP_POWER:
        if (!s_m.want) { s_m.phase = SP_SURVEY; s_m.phaseT = 0; break; }
        if (seedPowered(sx, sy, sz, src)) {
            s_m.power = src;
            s_m.phase = SP_DIG;
            s_m.phaseT = 0;
            say(src == 1 ? "The seed unfolds its solar array: the first power made on this world, from its own sun."
                         : "The seed draws on the power network built here.");
        }
        break;
    case SP_DIG:
        if (!seedPowered(sx, sy, sz, src)) break;
        s_m.phaseT += dt;
        while (s_m.phaseT >= 3 && s_m.phase == SP_DIG) {
            s_m.phaseT -= 3;
            int i = 0, tx = 0, ty = 0, tz = 0;
            for (; i < s_m.want; i++) {
                if (!s_m.target[i]) continue;
                unpackKey(s_m.target[i], tx, ty, tz);
                if (W.get(tx, ty, tz) == s_m.feedBlock) break;
                s_m.target[i] = 0;  // (dug by someone else)
            }
            if (i >= s_m.want) {
                if (s_m.dug > 0) { s_m.phase = SP_SMELT; s_m.phaseT = 0; }
                else { s_m.phase = SP_SURVEY; s_m.phaseT = 0; }
                break;
            }
            W.set(tx, ty, tz, B_AIR);
            if (!s_m.dug) { s_m.firstDug = s_m.target[i]; s_m.depth = (int16_t)std::max(1, sy - ty); }
            s_m.target[i] = 0;
            s_m.dug++;
            sndAt(SND_BREAK, blockCentre(tx, ty, tz), 0.6f, 0.8f);
            if (s_m.dug >= s_m.want) { s_m.phase = SP_SMELT; s_m.phaseT = 0; }
        }
        break;
    case SP_SMELT:
        if (!seedPowered(sx, sy, sz, src)) break;
        s_m.power = src;
        s_m.phaseT += dt;
        if (s_m.phaseT >= 30) win(sx, sy, sz);
        break;
    default: break;
    }
}
static std::string missionText() {
    char b[240];
    const char* who = TR("The landed seed");
    uint8_t src = 0;
    int sx, sy, sz;
    unpackKey(s_m.seedKey, sx, sy, sz);
    bool pw = s_m.seedKey && seedPowered(sx, sy, sz, src);
    const char* wait = TR("waiting for the sun (or wire a generator built here to it)");
    switch (s_m.phase) {
    case SP_SURVEY: snprintf(b, sizeof b, TR("%s: surveying the landing region"), who); break;
    case SP_POWER: snprintf(b, sizeof b, TR("%s: %s"), who, wait); break;
    case SP_DIG: snprintf(b, sizeof b, TR("%s: %s %s, %d of %d"), who, pw ? TR("digging") : TR("dug"), s_m.feedBlock ? TR(BLOCKS[s_m.feedBlock].name) : "", s_m.dug, s_m.want); if (!pw) { strncat(b, "; ", sizeof b - strlen(b) - 1); strncat(b, wait, sizeof b - strlen(b) - 1); } break;
    case SP_SMELT: snprintf(b, sizeof b, TR("%s: smelting the first batch (%d%%)%s%s"), who, (int)(100 * s_m.phaseT / 30), pw ? "" : "; ", pw ? "" : wait); break;
    default: snprintf(b, sizeof b, TR("%s: it made the first batch on %s"), who, planetName(s_m.destSeed));
    }
    return b;
}
static void win(int x, int y, int z) {
    s_m.phase = SP_DONE;
    s_m.state = M_WON;
    s_m.wonT = g_time;
    outputOf(s_m.feedBlock, s_m.outItem, s_m.outN);
    dv3 at = blockCentre(x, y, z) + dv3{0, 1.0, 0};
    g_drops.push_back(Drop{at, s_m.outItem, s_m.outN, -0.5f});
    if (W.get(x, y + 1, z) == B_AIR) place(x, y + 1, z, (BlockId)B5B_victory);  // (a keepsake lamp on the seed, and one for the pack)
    giveOrDrop(B5I_victory, 1, PL.pos);
    linAdd(s_m.seedKey, 0);  // (it goes on as a seed line of this world)
    sndAt(SND_THUNDER_NEAR, at, 0.8f, 1.4f);
    notice("VICTORY: the first batch on another world");
    char b[300];
    snprintf(b, sizeof b, TR("The landed seed tips out its first batch: %d %s, smelted from %s it dug here, with power from %s. You won Bryce."),
             s_m.outN, TR(itemName(s_m.outItem)), TR(BLOCKS[s_m.feedBlock].name), s_m.power == 2 ? TR("the network built here") : TR("this world's sun"));
    say(b);
    g_screen = SCR_ENDING;
}

// ---------------- moving between the worlds ----------------
static bool fileThere(const std::string& p) { DWORD a = GetFileAttributesA(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static void landingSite() {
    // The ship lands on dry level ground near the new world's riverbank start, the seed beside it.
    int px = (int)std::floor(PL.pos.x), pz = (int)std::floor(PL.pos.z), gy = 0, sx = px, sz = pz, sy = 0;
    bool found = false;
    for (int r = 3; r <= 40 && !found; r++)
        for (int i = 0; i < 8 * r && !found; i++) {
            double a = i * 2 * PI / (8 * r);
            int x = px + (int)std::lround(std::cos(a) * r), z = pz + (int)std::lround(std::sin(a) * r), g2;
            if (siteOk(x, z, gy) && siteOk(x + 3, z, g2) && std::abs(g2 - gy) <= 2) { sx = x; sz = z; sy = gy; found = true; }
        }
    if (!found) { sy = std::max(W.topSolid(px, pz), 1); sx = px; sz = pz; }
    place(sx, sy + 1, sz, (BlockId)B5B_ship);
    s_m.shipDest = blockKey(sx, sy + 1, sz);
    int ky = groundY(sx + 3, sz);
    if (ky == INT_MIN) ky = sy;
    place(sx + 3, ky + 1, sz, (BlockId)B5B_lineage);
    {   // the terraforming kit's landing habitat (a store of 18 stacks), on the other side of the ship
        int hy = groundY(sx - 3, sz + 2);
        if (hy != INT_MIN && W.get(sx - 3, hy + 1, sz + 2) == B_AIR) place(sx - 3, hy + 1, sz + 2, (BlockId)B5B_habmodule);
    }
    s_m.seedKey = blockKey(sx + 3, ky + 1, sz);
    s_lin.erase(s_m.seedKey);  // (the mission seed is not a seed line until it has won)
    s_m.phase = SP_SURVEY;
    s_m.phaseT = 0;
    PL.pos = dv3{sx - 1.5, (double)sy + 1.05, sz + 0.5};
    PL.vel = {0, 0, 0};
    PL.fallFrom = (float)PL.pos.y;
    PL.yaw = PI / 2;  // (facing the ship and the seed, east)
}
// The ship at the far end of a ferry flight: where it stood before, or beside the player.
static void shipArrives(int64_t& key) {
    int x, y, z;
    if (key) { unpackKey(key, x, y, z); if (W.get(x, y, z) == B_AIR) { place(x, y, z, (BlockId)B5B_ship); return; } }
    int px = (int)std::floor(PL.pos.x), pz = (int)std::floor(PL.pos.z), gy;
    for (int r = 2; r <= 12; r++)
        for (int i = 0; i < 8; i++) {
            int x2 = px + (int)std::lround(std::cos(i * PI / 4) * r), z2 = pz + (int)std::lround(std::sin(i * PI / 4) * r);
            if (siteOk(x2, z2, gy)) { place(x2, gy + 1, z2, (BlockId)B5B_ship); key = blockKey(x2, gy + 1, z2); return; }
        }
    giveOrDrop(B5I_ship, 1, PL.pos);  // (nowhere to stand it: it comes as an item)
    key = 0;
}
// Leave this world for the other. byShip: the ship goes too.
static bool goWorld(bool toDest, bool byShip) {
    if (g_worldDir.empty()) { say("The ship cannot fly from the title screen's world.", false); return false; }
    for (auto& g : g_grid) if (g.item >= 0) { addSlot(PK.s, PACK, g); g = Slot{}; }
    Pack pk = PK;
    Slot armor[4];
    for (int i = 0; i < 4; i++) armor[i] = g_armor[i];
    surv::State sv = g_surv;
    float hp = PL.hp;
    double t = g_time;
    float tod = g_tod;
    Known kn = g_known;
    auto docs = g_pot.docs;
    auto trials = g_pot.trials;
    std::string carry = g_worldDir + "voyage.tmp";
    if (FILE* f = fopen(carry.c_str(), "wb")) { tutorialSave(f); fclose(f); }
    if (byShip) {  // (the ship leaves with you)
        int64_t& k = s_m.away ? s_m.shipDest : s_m.shipHome;
        int x, y, z;
        unpackKey(k, x, y, z);
        if (k && W.get(x, y, z) == B5B_ship) { W.set(x, y, z, B_AIR); contentGone(k, x, y, z); }
    }
    s_m.away = toDest;
    Mission m = s_m;
    saveGame();
    std::string from = g_saveFile;
    g_saveFile = toDest ? "dest.sav" : "world.sav";
    bool fresh = false, ok = fileThere(g_worldDir + g_saveFile) && loadGame();
    if (!ok) {
        if (!toDest) {  // (home could not be read: stay where we are)
            logf("voyage: %s could not be read; staying on the destination\n", g_saveFile.c_str());
            g_saveFile = from;
            loadGame();
            s_m.away = 1;
            say("The ship cannot find home: the home world's save could not be read.", false);
            remove(carry.c_str());
            return false;
        }
        newWorld(m.destSeed, false);
        fresh = true;
    }
    PK = pk;
    for (int i = 0; i < 4; i++) g_armor[i] = armor[i];
    g_surv = sv;
    PL.hp = hp;
    g_time = t;
    g_tod = tod;
    g_known = kn;
    g_pot.docs = docs;
    g_pot.trials = trials;
    s_m = m;
    if (FILE* f = fopen(carry.c_str(), "rb")) { tutorialClear(); tutorialLoad(f); fclose(f); }
    remove(carry.c_str());
    clearMessages();
    g_screen = SCR_NONE;
    if (fresh) {
        // the jump lands in the new world's morning
        float yt = W.gen.yearAt(g_time);
        float want = surv::sunriseClock(yt) + surv::daylightFrac(yt) * 0.1f, skip = want - g_tod;
        if (skip < 0) skip += 1;
        g_time += skip * surv::DAY_LEN;
        g_tod = want;
        landingSite();
        s_m.state = M_LANDED;
        s_m.landT = g_time;
    } else if (byShip) shipArrives(toDest ? s_m.shipDest : s_m.shipHome);
    saveGame();
    return true;
}

// ---------------- the hooks ----------------
static uint64_t s_askT = 0;
static int64_t s_askK = 0;
static bool confirm(int64_t k, const std::string& first) {
    uint64_t now = nowMs();
    if (s_askK == k && now - s_askT < 8000) { s_askK = 0; return true; }
    s_askK = k;
    s_askT = now;
    say(first);
    return false;
}
// RMB on a seed ship (world_b5.cpp).
void voyageShip(int x, int y, int z) {
    int64_t k = blockKey(x, y, z);
    if (s_m.away) {
        std::string q = s_m.state == M_WON ? "Right-click again to fly home. The ship can bring you back here."
                                           : "The seed has not made its first batch yet: it waits while you are away. Right-click again to fly home anyway.";
        if (!confirm(k, q)) return;
        s_m.shipDest = k;
        if (goWorld(false, true)) say(TRF("The ship sets down where it left from. Right-click it to fly back to %s.", planetName(s_m.destSeed)));
        return;
    }
    if (W.skyTop(x, z) > y + 2) { say("The seed ship needs the open sky above it to launch.", false); return; }
    if (s_m.state == M_NONE) {
        if (!s_m.proven) {
            say("The seed has to be proven before the ship can carry it (Stage 14): plant a Seed (self-replicating) on open land "
                "and let its line raise two generations without you. Stay near: seeds only work where the world is loaded.", false);
            return;
        }
        if (!confirm(k, "Right-click again to launch. The ship carries the seed and you to another star (it can bring you back).")) return;
        s_m.state = M_FLYING;
        s_m.launchT = g_time;
        s_m.destSeed = destSeedOf(W.gen.seed);
        s_m.shipHome = k;
        b5Launched();
        sndAt(SND_THUNDER_NEAR, blockCentre(x, y, z), 1.0f, 0.6f);
        g_screen = SCR_VOYAGE;  // (ui.cpp: the jump; its button calls voyageArrive)
        return;
    }
    if (!confirm(k, TRF("Right-click again to fly to %s.", planetName(s_m.destSeed)))) return;
    s_m.shipHome = k;
    goWorld(true, true);
}
void voyageArrive() {
    if (s_m.state == M_FLYING && !s_m.away) {
        if (goWorld(true, true)) {  // (the ship leaves home; it lands as part of the landing site)
            char b[300];
            snprintf(b, sizeof b, TR("The ship comes down on %s, a rocky world of another star. The seed beside it begins to work on its own: "
                     "it surveys, starts its power, digs and smelts. Right-click it to see how far it has got."), planetName(s_m.destSeed));
            say(b);
            notice(TRF("Landed on %s", planetName(s_m.destSeed)));
        }
    }
    if (g_screen == SCR_VOYAGE) g_screen = SCR_NONE;
}
bool voyageShipHint(int x, int y, int z, std::string& out) {
    (void)x; (void)y; (void)z;
    if (s_m.away) out = std::string("Seed ship (landed on ") + planetName(s_m.destSeed) + "): right-click to fly home";
    else if (s_m.state == M_NONE) out = s_m.proven ? "Seed ship: right-click to launch" : "Seed ship: the seed must be proven first (right-click)";
    else out = std::string("Seed ship: right-click to fly to ") + planetName(s_m.destSeed);
    return true;
}
// A powered interstellar teleport link (world_b5.cpp): to the other world once the ship has landed.
bool voyageLinkReady() { return s_m.state >= M_LANDED || (s_m.state == M_FLYING && s_m.away); }
void voyageLink(int x, int y, int z) {
    if (!voyageLinkReady()) { say("The interstellar link waits for the seed ship to land on the other world.", false); return; }
    if (!confirm(blockKey(x, y, z), std::string("Right-click again to step through to ") + (s_m.away ? "home" : planetName(s_m.destSeed)) + ".")) return;
    if (goWorld(!s_m.away, false)) say(s_m.away ? TRF("You step out on %s.", planetName(s_m.destSeed)) : std::string(TR("You step out at home.")));
}
std::string voyageStars() {
    if (s_m.state == M_NONE) return "";
    char b[300];
    int days = (int)((g_time - s_m.launchT) / surv::DAY_LEN);
    const char* p = planetName(s_m.destSeed);
    if (s_m.state == M_WON)
        snprintf(b, sizeof b, TR("%s answers: the seed made its first batch there %d day%s ago and goes on building. %d day%s since the launch."), p,
                 (int)((g_time - s_m.wonT) / surv::DAY_LEN), (int)((g_time - s_m.wonT) / surv::DAY_LEN) == 1 ? "" : "s", days, days == 1 ? "" : "s");
    else if (s_m.state == M_LANDED)
        snprintf(b, sizeof b, TR("%s answers: the ship is down and the seed is starting work (%s). %d day%s since the launch."), p,
                 s_m.phase == SP_SURVEY ? "surveying" : s_m.phase == SP_POWER ? "waiting for power" : s_m.phase == SP_DIG ? "digging" : "smelting", days, days == 1 ? "" : "s");
    else snprintf(b, sizeof b, TR("The seed ship is in flight to %s."), p);
    return b;
}
bool voyageAway() { return s_m.away != 0; }
bool voyageWon() { return s_m.state == M_WON; }
bool voyageSeedProven() { return s_m.proven != 0; }
// world_b5.cpp: a save from before v117 whose ship had flown: the ship landed by itself; the link reaches it.
void voyageLegacyLaunch(double launchT) {
    if (s_m.state != M_NONE) return;
    s_m.state = M_LANDED;
    s_m.proven = 1;
    s_m.launchT = launchT;
    s_m.destSeed = destSeedOf(W.gen.seed);
}
// menu.cpp: a world opened from the list whose player was on the destination goes on to it.
void voyageAfterOpen() {
    if (!s_m.away || g_saveFile != "world.sav") return;
    if (!fileThere(g_worldDir + "dest.sav")) { s_m.away = 0; return; }
    g_saveFile = "dest.sav";
    CopyFileA((g_worldDir + "dest.sav").c_str(), (g_worldDir + "dest.sav.prev").c_str(), FALSE);  // (as for world.sav: the last good one)
    if (!loadGame()) {
        logf("voyage: dest.sav could not be read; opening the home world\n");
        g_saveFile = "world.sav";
        loadGame();
        s_m.away = 0;
    }
}
// The ending page (ui.cpp): what the seed did, once it has.
std::string voyageEndingText() {
    if (s_m.state != M_WON) return "";
    char b[400];
    snprintf(b, sizeof b, TR("On %s, under another sun, the seed you built surveyed the ground, made its own power from %s, dug %d %s from %d blocks down "
             "and smelted its first batch: %d %s. Nobody carried that there. The seed goes on from here, and so can you."),
             planetName(s_m.destSeed), s_m.power == 2 ? "a network built there" : "that sun", s_m.dug, BLOCKS[s_m.feedBlock].name,
             (int)s_m.depth, s_m.outN, itemName(s_m.outItem));
    return b;
}
void voyageDevKit(bool prove) {
    if (prove) { s_m.proven = 1; say("Dev: the seed is marked proven (Stage 14 skipped)."); return; }
    giveOrDrop(B5I_lineage, 2, PL.pos);
    giveOrDrop(B5I_ship, 1, PL.pos);
    giveOrDrop(B5I_telelink, 1, PL.pos);
    say("Dev: two seeds, a seed ship and an interstellar link are in your pack. Shift+F3 skips the seed proof.");
}
const char* voyagePlanet() { return planetName(s_m.destSeed ? s_m.destSeed : destSeedOf(W.gen.seed)); }

static void update(float dt) {
    if (dt > 5) dt = 5;  // (through slept time: a few steps, not a jump)
    static float acc = 0;
    acc += dt;
    if (acc < 0.25f) return;
    float step = acc;
    acc = 0;
    linTick(step);
    missionTick(step);
}
static void placed(int x, int y, int z, BlockId b) {
    if (b != B5B_lineage) return;
    int64_t k = blockKey(x, y, z);
    if (s_m.away && s_m.state == M_LANDED && !s_m.seedKey) {  // (a new seed takes up the mission)
        s_m.seedKey = k;
        s_m.phase = SP_SURVEY;
        s_m.phaseT = 0;
        say("The seed takes up the mission: it surveys the ground here.");
        return;
    }
    if (!s_lin.count(k)) linAdd(k, 0);
}
static void gone(int64_t k, int, int, int) { s_lin.erase(k); }
static bool hint(int x, int y, int z, std::string& out) {
    if (W.get(x, y, z) != B5B_lineage) return false;
    int64_t k = blockKey(x, y, z);
    if (missionSeedAt(k) && s_m.state == M_LANDED) { out = missionText() + " (right-click)"; return true; }
    auto it = s_lin.find(k);
    if (it == s_lin.end()) { linAdd(k, 0); it = s_lin.find(k); }  // (a seed from before v117 starts its line)
    out = linText(k, it->second) + " (right-click: feed it by hand)";
    return true;
}
static bool use(int x, int y, int z) {
    if (W.get(x, y, z) != B5B_lineage) return false;
    int64_t k = blockKey(x, y, z);
    if (missionSeedAt(k) && s_m.state == M_LANDED) { say(missionText() + "."); return true; }
    auto it = s_lin.find(k);
    if (it != s_lin.end()) say(linText(k, it->second) + ".");
    return false;  // (its station opens too)
}
// ---------------- saving ----------------
template <class T> static void put(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool get(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }
static void save(FILE* f) {
    put(f, (uint8_t)1);
    put(f, s_m);
    put(f, (uint32_t)s_lin.size());
    for (auto& kv : s_lin) { put(f, kv.first); put(f, kv.second); }
}
static void clear() { s_m = Mission{}; s_lin.clear(); }
static bool load(FILE* f) {
    uint8_t v = 0;
    uint32_t n = 0;
    if (!get(f, v) || v != 1 || !get(f, s_m) || !get(f, n) || n > 100000) return false;
    for (uint32_t i = 0; i < n; i++) { int64_t k; Lin l; if (!get(f, k) || !get(f, l)) return false; s_lin[k] = l; }
    return true;
}
CONTENT_WORLD_HOOK(voyage, 0x47594F56u /* "VOYG" */, update, nullptr, use, nullptr, placed, gone, hint, save, load, clear);

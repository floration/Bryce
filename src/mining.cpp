// Mining (v109): blasting powder charges with a fuse, cave-ins in wide workings, and mine supports.
// - Blasting powder: right click rock with it to set a charge. Four seconds later it breaks the rock and ore within
//   two blocks (ore always drops; plain rock half the time) and hurts anything close.
// - Cave-ins: underground, a working you dig (natural caves stand as they are) that opens a wide span under a roof of rock or earth can come down. Posts,
//   fences, walls and logs standing in it are props: about one for every 16 open squares holds it. The roof creaks
//   first. A fall drops the roof's lowest layer as gravel and hurts whoever is under it.
#include "bryce.h"
#include "build.h"
#include "content.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <deque>
#include <unordered_set>
#include <vector>

struct Charge { int x, y, z; float t; };
static std::vector<Charge> g_charges;
static float g_creakT = 0;
// Blocks dug out underground lately (natural caves stand as they are: only your own workings can fall in)
static std::unordered_set<int64_t> g_dug;
static std::deque<int64_t> g_dugOrder;
static void markDug(int x, int y, int z) {
    int64_t k = blockKey(x, y, z);
    if (!g_dug.insert(k).second) return;
    g_dugOrder.push_back(k);
    if (g_dugOrder.size() > 6000) { g_dug.erase(g_dugOrder.front()); g_dugOrder.pop_front(); }
}

static int powderItem() {
    static int id = -2;
    if (id == -2) { id = contentResolve(CRef("powder")); if (id < 0) id = -1; }
    return id;
}
static bool rubbly(BlockId b) { return isHostRock(b) || isDeposit(b) || b == B_COBBLE || b == B_DIRT || b == B_GRAVEL || b == B_CLAY || b == B_SAND; }
static bool isProp(BlockId b) { return isPostLike(b) || isGate(b) || isLog(b) || isLadder(b) || b == 3053 || b == 3640; }  // (3053 the mine prop, 3640 the adit frame: content_b1, b4)

// How the working around (x, y, z) stands: open squares under a roof, and props in it.
static void workings(int x, int y, int z, int& open, int& props) {
    open = props = 0;
    for (int dz = -3; dz <= 3; dz++)
        for (int dx = -3; dx <= 3; dx++) {
            int cx = x + dx, cz = z + dz;
            bool opened = false;
            for (int yy = y - 2; yy <= y + 2 && !opened; yy++) {
                if (W.solid(cx, yy, cz) || !g_dug.count(blockKey(cx, yy, cz))) continue;
                for (int r = 1; r <= 4; r++)
                    if (W.solid(cx, yy + r, cz)) { opened = true; break; }
            }
            open += opened;
            for (int yy = y - 2; yy <= y + 3; yy++)
                if (isProp(W.get(cx, yy, cz))) { props++; break; }
        }
}

static void caveIn(int x, int y, int z) {
    int fell = 0;
    for (int dz = -2; dz <= 2; dz++)
        for (int dx = -2; dx <= 2; dx++) {
            if (dx * dx + dz * dz > 5) continue;
            int cx = x + dx, cz = z + dz;
            // the topmost open cell in this column near the working, and the roof block right over it
            int air = -99999;
            for (int yy = y + 2; yy >= y - 2; yy--) if (!W.solid(cx, yy, cz) && W.solid(cx, yy + 1, cz)) { air = yy; break; }
            if (air == -99999) continue;
            BlockId roof = W.get(cx, air + 1, cz);
            if (!rubbly(roof)) continue;
            W.set(cx, air + 1, cz, B_AIR);
            int floor = air;
            while (floor > y - 6 && !W.solid(cx, floor - 1, cz)) floor--;
            W.set(cx, floor, cz, B_GRAVEL);
            fell++;
            double px = PL.pos.x - (cx + 0.5), pz = PL.pos.z - (cz + 0.5);
            if (px * px + pz * pz < 1.2 && PL.pos.y < air + 1.5 && PL.pos.y > floor - 2) PL.pos.y = floor + 1.0;  // (on top of the rubble, not in it)
        }
    if (!fell) return;
    dv3 c = blockCentre(x, y, z);
    sndAt(SND_THUNDER_NEAR, c, 1.0f, 0.7f);
    if (len(PL.pos - c) < 3.5) hurtPlayer(18, "You were buried in a cave-in.");
    notice("CAVE-IN");
    say("The roof comes down! Prop wide workings with posts or logs (one for about every 16 open squares).");
}

// After a block is dug or blasted out: is the working too wide for its props?
void mineCheckRoof(int x, int y, int z) {
    if (g_spectator) return;
    if (y > W.topSolid(x, z) - 5) return;  // (only under real cover)
    markDug(x, y, z);
    int open, props;
    workings(x, y, z, open, props);
    if (open < 14) return;
    int need = open / 16;
    if (props >= std::max(1, need)) return;
    bool bad = open >= 20 && props * 16 < open;
    if (bad && (rand() % 100) < 22) { caveIn(x, y, z); return; }
    if (g_time - g_creakT > 15) {
        g_creakT = (float)g_time;
        sndAt(SND_BREAK, blockCentre(x, y + 2, z), 0.6f, 0.5f);
        say("The roof creaks. This working is wide: set a post or a log as a prop.", false);
    }
}

// Blasting powder: right click rock with it.
bool mineUse(int held, bool hit, int x, int y, int z) {
    if (!hit || held < 0 || held != powderItem()) return false;
    BlockId b = W.get(x, y, z);
    if (!rubbly(b)) { say("Pack blasting powder into rock or earth.", false); return true; }
    for (auto& c : g_charges) if (c.x == x && c.y == y && c.z == z) return true;
    takeHeld(1);
    g_charges.push_back({x, y, z, 4.0f});
    sndAt(SND_CALL_HISS, blockCentre(x, y, z), 0.7f, 1.6f);
    say("The fuse is lit! Get back.");
    return true;
}

static void blow(const Charge& c) {
    dv3 at = blockCentre(c.x, c.y, c.z);
    int n = 0;
    const int R = 2;
    for (int dy = -R; dy <= R; dy++)
        for (int dz = -R; dz <= R; dz++)
            for (int dx = -R; dx <= R; dx++) {
                if (dx * dx + dy * dy + dz * dz > R * R + 1) continue;
                int x = c.x + dx, y = c.y + dy, z = c.z + dz;
                if (y <= YFLOOR + 2) continue;
                BlockId b = W.get(x, y, z);
                if (!rubbly(b) || isStation(b) || isPart(b)) continue;
                if (BLOCKS[b].drop >= 0 && (isDeposit(b) || rand() % 2 == 0)) giveOrDrop(BLOCKS[b].drop, std::max(1, (int)BLOCKS[b].dropN), blockCentre(x, y, z));
                W.set(x, y, z, B_AIR);
                markDug(x, y, z);
                n++;
            }
    sndAt(SND_THUNDER_NEAR, at, 1.0f, 1.4f);
    notice("BOOM");
    double d = len(PL.pos + dv3{0, 0.9, 0} - at);
    if (d < 5) hurtPlayer((float)(5 - d) * 9, "You were caught in your own blast.");
    say("The blast breaks " + std::to_string(n) + " blocks.");
    mineCheckRoof(c.x, c.y, c.z);
}

void updateMining(float dt) {
    for (size_t i = 0; i < g_charges.size();) {
        g_charges[i].t -= dt;
        if (g_charges[i].t <= 0) {
            Charge c = g_charges[i];
            g_charges.erase(g_charges.begin() + i);
            if (W.get(c.x, c.y, c.z) != B_AIR) blow(c);
            continue;
        }
        i++;
    }
}
void miningClear() { g_charges.clear(); g_dug.clear(); g_dugOrder.clear(); }

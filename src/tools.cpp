// Field tools: the fishing rod (cast, wait for a bite, reel in), the cast net, the chisel (dress a stone where it
// stands), the bug net (a swarm from a wild bee nest), and shears and the sickle when breaking plants.
// (The hoe and the skep are in farm.cpp; the saw works at the workbench, build.cpp.)
#include "bryce.h"
#include <algorithm>
#include <cmath>

static Rng g_toolRng(0x5eed7001u);

// The first water the aim reaches within 'reach' blocks (before anything solid).
static bool aimWater(double reach, int& wx, int& wy, int& wz) {
    for (double t = 0.3; t < reach; t += 0.1) {
        dv3 p = g_eye + g_fwd * t;
        int x = (int)std::floor(p.x), y = (int)std::floor(p.y), z = (int)std::floor(p.z);
        BlockId b = W.get(x, y, z);
        if (isWaterLike(b)) { wx = x; wy = y; wz = z; return true; }
        if (solidBlock(b)) return false;
    }
    return false;
}
static int waterAround(int x, int y, int z, int r) {
    int n = 0;
    for (int dy = -3; dy <= 0; dy++)
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++)
                if (isWaterLike(W.get(x + dx, y + dy, z + dz))) n++;
    return n;
}

bool seasonIce(int x, int y, int z);  // (winter.cpp)
// ---------------- fishing ----------------
enum { FISH_IDLE, FISH_WAIT, FISH_BITE };
static int g_fishState = FISH_IDLE;
static float g_fishT = 0;
static dv3 g_fishAt;
static float g_netCd = 0;

static void fishWait() {
    g_fishState = FISH_WAIT;
    g_fishT = g_toolRng.range(5, 15) * (g_rain > 0.3f ? 0.7f : 1.0f);  // (they bite better in the rain)
}
void updateTools(float dt) {
    g_netCd = std::max(0.0f, g_netCd - dt);
    if (g_fishState == FISH_IDLE) return;
    if (heldItem() != IT_FISHING_ROD || len(PL.pos - g_fishAt) > 18) { g_fishState = FISH_IDLE; say("You reel in the line.", false); return; }
    g_fishT -= dt;
    if (g_fishT > 0) return;
    if (g_fishState == FISH_WAIT) {
        g_fishState = FISH_BITE;
        g_fishT = 1.5f;
        sndAt(SND_SPLASH, g_fishAt, 0.6f, 1.6f);
        say("A fish bites! Right click now.", true);
    } else {
        say("It got away.", false);
        fishWait();
    }
}

// Right click with a field tool. True when it did something.
bool toolUse(int held, bool hit, int x, int y, int z, int nx, int ny, int nz) {
    if (mineDevice(held, hit, x, y, z)) return true;
    if (mineVentUse(held, hit, x, y, z, nx, ny, nz)) return true;  // (v111: a ventilation fan set in place)  // (v110: the assay, detector, Geiger counter, echo sounder, spectroscope)
    // animals: a post ties whatever you're leading; the lead goes on or comes off; the crook drives a herd
    if (hit && isPostLike(W.get(x, y, z)) && mobsLed() > 0) {
        int n = mobsTie(x, y, z);
        say(n > 1 ? "You tie them to the post." : "You tie it to the post. Right click it to lead it again.");
        return true;
    }
    {  // livestock (v105): feed it what it likes, milk it into an empty pot, shear it
        float t;
        int mi = mobAimed(g_eye, g_fwd, 4.5f, &t);
        if (mi >= 0 && hit) {  // (a block in front of it comes first)
            double dx = x + 0.5 - g_eye.x, dy = y + 0.5 - g_eye.y, dz = z + 0.5 - g_eye.z;
            if (std::sqrt(dx * dx + dy * dy + dz * dz) < t - 0.6) mi = -1;
        }
        if (mi >= 0) {
            std::string nm = mobName(mi);
            int r = held >= 0 ? mobFeed(mi, held) : 0;
            if (r == 1) { takeHeld(1); say(mobStatus(mi)); return true; }
            if (r == 3) { takeHeld(1); say(TRF("The %s eats, and watches you. Try again.", TR(nm.c_str())), false); return true; }
            if (r == 2) { say(TRF("The %s isn't hungry. ", TR(nm.c_str())) + TR(mobStatus(mi)), false); return true; }
            int out = -1, outN = 0;
            std::string why;
            int p = mobProduce(mi, held, out, outN, why);
            if (p == -1) { say(why, false); return true; }
            if (p == 1) {
                if (held == IT_POT) takeHeld(1);
                else wearHeld(1);
                giveOrDrop(out, outN, PL.pos);
                say(held == IT_POT ? TRF("You milk the %s.", TR(nm.c_str())) : TRF("You shear the %s.", TR(nm.c_str())));
                return true;
            }
            if (held < 0) {
                int pt = mobPetToggle(mi);
                if (pt == 1) { say(TRF("Your %s stays here.", TR(nm.c_str()))); return true; }
                if (pt == 2) { say(TRF("Your %s follows you again.", TR(nm.c_str()))); return true; }
            }
            if (held < 0 && mobRideable(mi) && !mobHandled(mi)) {  // (v106) climb on your horse
                int r = mobMount(mi);
                if (r == 1) { say(TRF("You climb on the %s. W to ride, Shift to gallop, Space to jump, C or Ctrl to get down.", TR(nm.c_str()))); return true; }
                if (r == -2) { say(TRF("This %s is too young to ride.", TR(nm.c_str())), false); return true; }
                if (r == -1) { say(TRF("The %s won't let you on. Feed it first.", TR(nm.c_str())), false); return true; }
            }
            if (held < 0 && !mobHandled(mi) && !mobStatus(mi).empty()) { say(mobStatus(mi), false); return true; }
        }
    }
    if (held == IT_LEAD || held == IT_CROOK || held < 0) {
        float t;
        int mi = mobAimed(g_eye, g_fwd, 4.5f, &t);
        if (mi >= 0 && held == IT_CROOK) {
            int n = mobCrook(mi);
            if (!n) { say(TRF("The %s won't be driven.", TR(mobName(mi))), false); return true; }
            wearHeld(1);
            say(n > 1 ? TRF("You gather the herd: %d follow you for a while.", n) : TRF("The %s follows you for a while.", TR(mobName(mi))));
            return true;
        }
        if (mi >= 0) {
            std::string nm = mobName(mi);
            int r = mobLeadUse(mi, held == IT_LEAD);
            if (r == 0 && held == IT_LEAD) { say(TRF("The %s won't take a lead.", TR(nm.c_str())), false); return true; }
            if (r == 1) { takeHeld(1); say(TRF("The %s is on the lead and follows you. Right click a fence post to tie it.", TR(nm.c_str()))); return true; }
            if (r == 2) { giveOrDrop(IT_LEAD, 1, PL.pos); say(TRF("You take the lead off the %s.", TR(nm.c_str()))); return true; }
            if (r == 3) { say(TRF("You untie the %s. It follows you again.", TR(nm.c_str()))); return true; }
        }
    }
    if (held == IT_BUCKET || held == IT_BUCKET_WATER) {
        int wx, wy, wz;
        if (held == IT_BUCKET) {
            if (!aimWater(5, wx, wy, wz)) return false;
            PK.s[PL.sel] = Slot{(int16_t)IT_BUCKET_WATER, 1};
            sndAt(SND_SPLASH, blockCentre(wx, wy, wz), 0.5f, 1.3f);
            if (isLiquid(W.get(wx, wy, wz))) W.set(wx, wy, wz, B_AIR);  // (the block is taken; a lake fills the gap back in)
            return true;
        }
        if (!hit) return false;
        BlockId b = W.get(x, y, z);
        if (isFarmland(b) || isCrop(b) || isFarmland(W.get(x, y - 1, z))) {
            int fy = isFarmland(b) ? y : y - 1;
            farmWater(x, fy, z);
            PK.s[PL.sel] = Slot{(int16_t)IT_BUCKET, 1};
            sndAt(SND_SPLASH, blockCentre(x, y, z), 0.5f, 1.1f);
            say("You water the field around it. It counts as watered for a day.");
            return true;
        }
        // poured out: a block of water where you aim (to start a ditch or a pond)
        int px = x + nx, py = y + ny, pz = z + nz;
        BlockId c = W.get(px, py, pz);
        if (!(c == B_AIR || (isCover(c) && !isCrop(c)))) return true;
        W.set(px, py, pz, B_WATER);
        PK.s[PL.sel] = Slot{(int16_t)IT_BUCKET, 1};
        sndAt(SND_SPLASH, blockCentre(px, py, pz), 0.7f, 1.0f);
        return true;
    }
    if (held == IT_FISHING_ROD) {
        if (g_fishState == FISH_BITE) {
            int n = g_toolRng.f() < 0.2f ? 2 : 1;
            giveOrDrop(IT_RAW_FISH, n, PL.pos);
            say(n > 1 ? "Two fish on the line!" : "You land a fish.");
            sndAt(SND_SPLASH, g_fishAt, 0.8f, 1.0f);
            wearHeld(1);
            fishWait();
            return true;
        }
        if (g_fishState == FISH_WAIT) { g_fishState = FISH_IDLE; say("You reel in the line.", false); return true; }
        int wx, wy, wz;
        if (!aimWater(14, wx, wy, wz)) return false;
        if (waterAround(wx, wy, wz, 2) < 6) { say("Too little water there for fish.", false); return true; }
        g_fishAt = blockCentre(wx, wy, wz);
        fishWait();
        sndAt(SND_SPLASH, g_fishAt, 0.4f, 1.8f);
        if (seasonIce(wx, wy, wz)) {  // (v124: ice fishing: slow, the fish are sluggish under the ice)
            g_fishT *= 1.8f;
            say("You chip a hole in the ice and drop the line through. Fish are slow to bite in winter.");
        } else say("You cast the line. Wait for a bite.");
        return true;
    }
    if (held == IT_CAST_NET) {
        int wx, wy, wz;
        if (!aimWater(10, wx, wy, wz)) return false;
        if (g_netCd > 0) { say("Gather the net in first.", false); return true; }
        if (seasonIce(wx, wy, wz)) { say("The water's frozen over: a net needs open water. Fish through the ice with a rod.", false); return true; }
        int w = waterAround(wx, wy, wz, 2);
        if (w < 20) { say("The water's too small or shallow to throw a net.", false); return true; }
        int n = std::min(4, 1 + w / 30 + (g_toolRng.f() < 0.5f ? 1 : 0)) - (g_toolRng.f() < 0.25f ? 1 : 0);
        g_netCd = 12;
        sndAt(SND_SPLASH, blockCentre(wx, wy, wz), 0.9f, 0.8f);
        wearHeld(1);
        if (n <= 0) { say("The net comes back empty.", false); return true; }
        giveOrDrop(IT_RAW_FISH, n, PL.pos);
        say(TRF("The net brings in %d fish.", (int)n));
        return true;
    }
    if (!hit) return false;
    BlockId b = W.get(x, y, z);
    if (held == IT_CHISEL) {
        // a raw stone turns to bricks; a dressed one goes bricks, smooth, chiseled and round again
        for (int k = 0; k < BUILD_STONES; k++) {
            int v = b == BUILD_STONE_BLOCK[k] ? -1 : (b >= stoneVariant(k, 0) && b <= stoneVariant(k, 2)) ? b - stoneVariant(k, 0) : -2;
            if (v == -2) continue;
            W.set(x, y, z, stoneVariant(k, (v + 1) % 3));
            sndAt(SND_BREAK, blockCentre(x, y, z), 0.5f, 1.6f);
            wearHeld(1);
            return true;
        }
        say("The chisel works stone: raw stone into bricks, then smooth, then chiseled.", false);
        return true;
    }
    if (held == IT_BUG_NET) {
        if (b == B_BEE_NEST || b == B_BUMBLEBEE_NEST) {
            static std::unordered_map<int64_t, double> taken;  // a nest gives one swarm a day
            int64_t k = blockKey(x, y, z);
            auto it = taken.find(k);
            if (it != taken.end() && g_time - it->second < surv::DAY_LEN) { say("The nest has no swarm to spare today.", false); return true; }
            taken[k] = g_time;
            beeSting(b == B_BUMBLEBEE_NEST);
            giveOrDrop(IT_SWARM, 1, PL.pos);
            wearHeld(1);
            say("You net a swarm. Put it in a skep before long.");
            return true;
        }
        if (isFlowerPlant(b)) { say("Butterflies and bees flit away. For a swarm, net a wild bee nest.", false); return true; }
        return false;
    }
    return false;
}

// Breaking a block with shears or a sickle: true when the tool took care of what it drops.
bool toolHarvest(int x, int y, int z, BlockId b) {
    int held = heldItem();
    dv3 c = blockCentre(x, y, z);
    bool grass = (b >= B_GRASSES_FIRST && b <= B_GRASSES_LAST) || b == B_WILD_GRAIN;
    if (held == IT_SHEARS) {
        if (isLeaves(b)) {
            BlockId sap = Gen::leafSapling(b);
            if (sap && g_toolRng.f() < 0.35f) giveOrDrop(blockItem(sap), 1, c);
            else giveOrDrop(IT_STICK, 1, c);
            wearHeld(1);
            return true;
        }
        if (grass || isShrubPlant(b)) { giveOrDrop(IT_FIBER, 2, c); wearHeld(1); return true; }
        return false;
    }
    if (held == IT_SICKLE) {
        if (grass) { giveOrDrop(IT_FIBER, 1, c); wearHeld(1); return true; }
        if (!isCrop(b) || cropStage(b) != 3) return false;
        // the ripe crop and every ripe one of the same kind around it, a little more from each
        int got = 0, item = BLOCKS[b].drop;
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                bool self = !dx && !dz;
                if (!self && W.get(x + dx, y, z + dz) != b) continue;
                if (!self) { W.set(x + dx, y, z + dz, B_AIR); farmBroken(x + dx, y, z + dz, b); }
                got += BLOCKS[b].dropN + 1;
            }
        giveOrDrop(item, got, c);
        wearHeld(1);
        return true;
    }
    return false;
}

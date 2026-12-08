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
static std::vector<dv3> g_vents;  // (v111: ventilation fans set in place)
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
    say(TRF("The blast breaks %d blocks.", (int)n));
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
void miningClear() { g_charges.clear(); g_dug.clear(); g_dugOrder.clear(); g_vents.clear(); }

// ---------------- the assay and the prospecting instruments (v110) ----------------
// Balance scales (right click them holding ore): what it is, how much metal is in it, what it smelts to.
// Metal detector: the nearest metal ore within 12 blocks. Geiger counter: uranium within 24. Echo sounder: the
// water's depth here and the deepest near. Spectroscope: the elements in the rock you look at.
struct Assay { int block; const char* metal; int pct; const char* note; };
static const Assay ASSAYS[] = {
    {B_COAL_ORE, TRN("carbon"), 80, TRN("a fuel, not a metal: it burns hot")},
    {B_COPPER_ORE, TRN("copper"), 35, TRN("with iron and sulfur in it")},
    {B_NATIVE_COPPER, TRN("copper"), 95, TRN("almost pure")},
    {B_MALACHITE, TRN("copper"), 57, TRN("the green copper ore")},
    {B_TIN_ORE, TRN("tin"), 78, TRN("cassiterite: heavy and dark")},
    {B_TIN_GRAVEL, TRN("tin"), 60, TRN("washed down from veins upstream")},
    {B_IRON_ORE, TRN("iron"), 65, TRN("hematite: it streaks red")},
    {B_MAGNETITE, TRN("iron"), 72, TRN("it pulls a compass needle")},
    {B_BOG_IRON, TRN("iron"), 40, TRN("laid down in wet ground")},
    {B_GALENA, TRN("lead"), 86, TRN("it often carries silver")},
    {B_SPHALERITE, TRN("zinc"), 60, TRN("with copper it makes brass")},
    {B_GOLD_ORE, TRN("gold"), 1, TRN("a little gold in a lot of quartz")},
    {B_GOLD_GRAVEL, TRN("gold"), 3, TRN("washed gold: pan it")},
    {B_SILVER_ORE, TRN("silver"), 20, ""},
    {B_PENTLANDITE, TRN("nickel"), 30, TRN("with iron and sulfur")},
    {B_LATERITE, TRN("nickel"), 2, TRN("a weathered red earth")},
    {B_SCHEELITE, TRN("tungsten"), 60, TRN("it glows blue under ultraviolet")},
    {B_WOLFRAMITE, TRN("tungsten"), 60, TRN("heavy and black")},
    {B_BAUXITE, TRN("aluminium"), 50, TRN("it needs electricity to win the metal")},
    {B_MAGNESITE, TRN("magnesium"), 28, ""},
    {B_CHROMITE, TRN("chromium"), 46, TRN("for steel that never rusts")},
    {B_MANGANESE, TRN("manganese"), 60, TRN("for tough steel")},
    {B_MOLYBDENITE, TRN("molybdenum"), 60, TRN("soft and greasy like graphite")},
    {B_SPODUMENE, TRN("lithium"), 3, ""},
    {B_BASTNASITE, TRN("rare earths"), 70, TRN("for magnets")},
    {B_PYROCHLORE, TRN("niobium"), 50, ""},
    {B_MONAZITE_SAND, TRN("rare earths"), 60, TRN("with a little thorium")},
    {B_REE_CLAY, TRN("rare earths"), 1, TRN("a trace, but easy to leach")},
    {B_ILMENITE_SAND, TRN("titanium"), 30, TRN("with iron")},
    {B_RUTILE, TRN("titanium"), 60, ""},
    {B_URANINITE, TRN("uranium"), 80, TRN("radioactive: don't keep it close")},
    {B_CINNABAR, TRN("mercury"), 86, TRN("poisonous fumes when roasted")},
};
static const Assay* assayOf(int b) { for (auto& a : ASSAYS) if (a.block == b) return &a; return nullptr; }
static const char* compassWord(double dx, double dz) {
    static const char* N[8] = {TRN("north"), TRN("north-east"), TRN("east"), TRN("south-east"), TRN("south"), TRN("south-west"), TRN("west"), TRN("north-west")};
    double a = std::atan2(dx, -dz);  // (north is -z)
    int i = (int)std::floor((a / (2 * PI)) * 8 + 0.5);
    return N[((i % 8) + 8) % 8];
}
static std::string whereFrom(int x, int y, int z) {
    double dx = x + 0.5 - PL.pos.x, dy = y + 0.5 - (PL.pos.y + 1), dz = z + 0.5 - PL.pos.z;
    int d = (int)std::round(std::sqrt(dx * dx + dy * dy + dz * dz));
    std::string s = dx * dx + dz * dz > 4 ? TRF("about %d blocks %s", d, TR(compassWord(dx, dz))) : TRF("about %d blocks", d);
    if (dy < -2) s += TR(", below"); else if (dy > 2) s += TR(", above");
    return s;
}
static int contentId(const char* t) { int id = contentResolve(CRef(t)); return id >= 0 ? id : -1; }
// the nearest block within r that matches
template <class F> static bool nearest(int r, F match, int& bx, int& by, int& bz, BlockId& bb) {
    int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y + 1), pz = (int)std::floor(PL.pos.z);
    int best = 1 << 30;
    for (int y = py - r; y <= py + r; y++) {
        if (y < YMIN || y > YMAX) continue;
        for (int z = pz - r; z <= pz + r; z++)
            for (int x = px - r; x <= px + r; x++) {
                int d = (x - px) * (x - px) + (y - py) * (y - py) + (z - pz) * (z - pz);
                if (d >= best || d > r * r) continue;
                BlockId b = W.get(x, y, z);
                if (!match(b)) continue;
                best = d; bb = b; bx = x; by = y; bz = z;
            }
    }
    return best < (1 << 30);
}
static bool metallic(BlockId b) { const Assay* a = assayOf(b); return a && b != B_COAL_ORE; }

bool mineDevice(int held, bool hit, int x, int y, int z) {
    if (held < 0) return false;
    // the balance scales (the tech tree's block 3206) with ore in hand
    if (hit && W.get(x, y, z) == 3206 && held < B_COUNT) {
        const Assay* a = assayOf(held);
        bool hot = false;
        int out = smeltsTo(held, &hot);
        if (!a && out < 0) { say(TRF("The scales can't make anything of %s. Weigh an ore.", TR(BLOCKS[held].name)), false); return true; }
        std::string s = TRF("Assay: %s", TR(BLOCKS[held].name));
        if (a) s += TRF(", about %d%% %s", a->pct, TR(a->metal)) + (a->note[0] ? std::string(" (") + TR(a->note) + ")" : "");
        if (out >= 0) s += hot ? TRF(". Smelts to %s in a hot fire (charcoal or coal).", TR(itemName(out))) : TRF(". Smelts to %s.", TR(itemName(out)));
        else s += TR(". Nothing here smelts it yet.");
        say(s);
        return true;
    }
    static int detector = -2, geiger = -2, sonar = -2, spectro = -2;
    if (detector == -2) { detector = contentId("metaldet"); geiger = contentId("geiger"); sonar = contentId("sonar"); spectro = contentId("spectroscope"); }
    int bx, by, bz; BlockId bb = 0;
    if (held == detector && detector >= 0) {
        if (nearest(12, metallic, bx, by, bz, bb)) {
            int d = (int)std::round(std::sqrt((bx - PL.pos.x) * (bx - PL.pos.x) + (by - PL.pos.y) * (by - PL.pos.y) + (bz - PL.pos.z) * (bz - PL.pos.z)));
            say(std::string(TR(d < 4 ? "Beep-beep-beep! " : d < 8 ? "Beep-beep. " : "Beep. ")) + TRF("Metal: %s, %s.", TR(assayOf(bb)->metal), whereFrom(bx, by, bz).c_str()));
        } else say("The detector is quiet: no metal ore within 12 blocks.", false);
        return true;
    }
    if (held == geiger && geiger >= 0) {
        if (nearest(24, [](BlockId b) { return b == B_URANINITE; }, bx, by, bz, bb)) {
            double d = std::sqrt((bx - PL.pos.x) * (bx - PL.pos.x) + (by - PL.pos.y) * (by - PL.pos.y) + (bz - PL.pos.z) * (bz - PL.pos.z));
            say(std::string(TR(d < 6 ? "Click-click-click-click! " : d < 14 ? "Click-click. " : "Click. ")) + TRF("Uranium, %s.", whereFrom(bx, by, bz).c_str()));
        } else say("A slow tick now and then: nothing radioactive within 24 blocks.", false);
        return true;
    }
    if (held == sonar && sonar >= 0) {
        int px = (int)std::floor(PL.pos.x), pz = (int)std::floor(PL.pos.z), py = (int)std::floor(PL.pos.y);
        auto depth = [&](int cx, int cz) {
            int y = py + 2;
            while (y > py - 4 && !isWaterLike(W.get(cx, y, cz))) y--;  // (the surface near you)
            if (!isWaterLike(W.get(cx, y, cz))) return 0;
            int d = 0;
            while (d < 200 && isWaterLike(W.get(cx, y - d, cz))) d++;
            return d;
        };
        int here = depth(px, pz), deep = 0, dx = 0, dz = 0;
        for (int z = -16; z <= 16; z += 2)
            for (int x = -16; x <= 16; x += 2) { int d = depth(px + x, pz + z); if (d > deep) { deep = d; dx = x; dz = z; } }
        if (!here && !deep) { say("No water under you to sound.", false); return true; }
        std::string s = TRF("Echo: %d blocks of water under you", here);
        if (deep > here) s += TRF("; deepest near, %d blocks, to the %s", deep, TR(compassWord(dx, dz)));
        say(s + ".");
        return true;
    }
    if (held == spectro && spectro >= 0 && hit) {
        BlockId b = W.get(x, y, z);
        const Assay* a = assayOf(b);
        std::string s = TRF("Spectrum of %s: ", TR(BLOCKS[b].name));
        if (a) s += TRF("strong lines of %s, with oxygen and silicon", TR(a->metal));
        else if (isHostRock(b)) s += TR("silicon, oxygen, aluminium, iron, calcium, sodium and potassium (common rock)");
        else if (b == B_HALITE || b == B_BRINE_ROCK) s += TR("sodium and chlorine (salt)");
        else if (b == B_GYPSUM) s += TR("calcium, sulfur and oxygen");
        else if (b == B_FLUORITE) s += TR("calcium and fluorine");
        else if (b == B_BORAX) s += TR("sodium and boron");
        else if (b == B_POTASH || b == B_TRONA) s += TR("potassium and sodium salts");
        else if (b == B_PHOSPHORITE) s += TR("phosphorus and calcium");
        else if (b == B_GRAPHITE || b == B_KIMBERLITE || b == B_DIAMOND_GRAVEL) s += TR("carbon");
        else if (isLeaves(b) || isLog(b) || isCover(b)) s += TR("carbon, hydrogen and oxygen (living matter)");
        else s += TR("nothing unusual");
        say(s + ".");
        return true;
    }
    return false;
}

// ---------------- stale air in deep workings (v111) ----------------
// More than 25 blocks under the surface, in a closed-off working (the open space around you is small and reaches no
// open sky), the air goes stale and your air falls. A shaft to the sky, or a big cave, keeps it fresh. A ventilation
// fan, set in place (right click a block with it), keeps the air fresh within 32 blocks. A canary in your pack stops
// singing as the air turns, before it starts to choke you.
static float g_staleT = 0, g_staleLevel = 0, g_staleFor = 0;
static int ventItem() { static int id = -2; if (id == -2) { id = contentResolve(CRef("vent")); if (id < 0) id = -1; } return id; }
static int canaryItem() { static int id = -2; if (id == -2) { id = contentResolve(CRef("canary")); if (id < 0) id = -1; } return id; }

static bool closedSpace() {
    int sx = (int)std::floor(g_eye.x), sy = (int)std::floor(g_eye.y), sz = (int)std::floor(g_eye.z);
    if (W.solid(sx, sy, sz)) return false;
    static std::vector<int64_t> q;
    static std::unordered_set<int64_t> seen;
    q.clear(); seen.clear();
    q.push_back(blockKey(sx, sy, sz)); seen.insert(q.back());
    const int LIMIT = 2500;
    for (size_t i = 0; i < q.size(); i++) {
        int x, y, z;
        unpackKey(q[i], x, y, z);
        if (i % 6 == 0 && !W.roofOver(x, y, z)) return false;  // (open sky)
        static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (auto& d : D) {
            int nx = x + d[0], ny = y + d[1], nz = z + d[2];
            if (std::abs(nx - sx) > 40 || std::abs(nz - sz) > 40 || std::abs(ny - sy) > 40) continue;
            BlockId b = W.get(nx, ny, nz);
            if (W.solid(nx, ny, nz) || isLiquid(b)) continue;
            int64_t k = blockKey(nx, ny, nz);
            if (!seen.insert(k).second) continue;
            q.push_back(k);
            if ((int)q.size() >= LIMIT) return false;  // (a big cave system: plenty of air)
        }
    }
    return true;
}
// Called by the needs (every frame): how fast the air falls here from staleness (0: fresh).
float mineStaleAir(float dt) {
    g_staleT -= dt;
    if (g_staleT <= 0) {
        g_staleT = 3;
        float lvl = 0;
        int px = (int)std::floor(PL.pos.x), pz = (int)std::floor(PL.pos.z);
        if (!g_spectator && PL.pos.y < W.topSolid(px, pz) - 25) {
            bool vented = false;
            for (auto& v : g_vents) if (len(v - PL.pos) < 32) { vented = true; break; }
            if (!vented && closedSpace()) lvl = 1;
        }
        g_staleLevel = lvl;
    }
    if (g_staleLevel > 0) g_staleFor += dt; else g_staleFor = 0;
    int canary = canaryItem();
    static bool sang = true;
    if (g_staleFor > 0 && sang && canary >= 0 && PK.count(canary) > 0) { say("The canary has stopped singing. The air here is going bad: get out, or open a shaft to the sky.", false); sang = false; }
    if (g_staleFor == 0) sang = true;
    // (with a canary you get 20 seconds' warning; without one the air starts to fall at once)
    if (g_staleFor <= 0 || (canary >= 0 && PK.count(canary) > 0 && g_staleFor < 20)) return 0;
    return 0.6f;
}
bool mineVentUse(int held, bool hit, int x, int y, int z, int nx, int ny, int nz) {
    if (!hit || held < 0 || held != ventItem()) return false;
    dv3 at = blockCentre(x + nx, y + ny, z + nz);
    for (auto& v : g_vents) if (len(v - at) < 4) { say("There's a fan here already.", false); return true; }
    takeHeld(1);
    g_vents.push_back(at);
    say("You set the ventilation fan. The air within 32 blocks stays fresh.");
    return true;
}
void miningSave(FILE* f) {
    uint32_t n = (uint32_t)g_vents.size();
    fwrite(&n, 4, 1, f);
    for (auto& v : g_vents) fwrite(&v, sizeof v, 1, f);
}
bool miningLoad(FILE* f) {
    g_vents.clear();
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 10000) return false;
    for (uint32_t i = 0; i < n; i++) { dv3 v; if (fread(&v, sizeof v, 1, f) != 1) return false; g_vents.push_back(v); }
    return true;
}

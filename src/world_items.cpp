// v121: the tech tree's items that used to say "not built yet", made to work (content.h world hooks).
//
// BAGS. A belt pouch, pack frame, travois or backpack anywhere in your pack opens extra carrying room: right-click with
//   one in hand (crouch and right-click to set it down as a stash instead). The biggest bag you carry sets the room
//   (pack frame 12, travois 16, backpack 18) and a belt pouch adds 4 to it (4 on its own). The bags' contents live in
//   g_store under BAG_STORE_KEY (so they save with the stores); without the bag they fall out (into the stash you just
//   set down, or at your feet), and at death they go into the pile with everything else (station.cpp).
// WATER LINES. Clay pipes, gutters, aqueduct channels and log flumes joined face to face carry water: a tap, water tower,
//   hydrant or treatment works counts water at the far end of a line (world_b3.cpp asks waterByLine()).
// RAIL SIGNALS. While you ride a rail vehicle: a lit (powered) signal within 24 blocks clears the line, 1.5 times the
//   speed; within 2 blocks of a dark one the train brakes to a crawl (a stop: power it to clear it).
// TRAVEL. A zipline anchor slides you to the next anchor you face within 64 blocks (no more than 4 up); a funicular
//   winding house to the next within 96; a crane, winch or canal lock hoists you onto the highest footing beside it; the
//   grappling hook pulls you up onto what you aim at within 24 blocks. The diving bell keeps your breath topped up.
// SHARED STORES. Bucket elevators in one column share one store (put in at the bottom, take out at the top); every post
//   box and dispatch office opens the same post.
// SAFETY AND HEALTH. A bell rings when something hostile comes within 12 blocks of it, a tripwire bell when it comes within
//   3 at night. A grindstone sharpens the edged tool you hold (a third of its wear off). A sickbed ends stomach upsets,
//   food poisoning, mild mushroom poisoning and heatstroke; the infirmary any sickness. Soap washes a wound and your hands.
// INSTRUMENTS (right-click). Barometer: the weather for the next quarter hour. Weather vane: the wind. Telescope: look
//   through it (six times closer). Seismograph: caverns and lava below. Pilot core rig: the deposits under it. Survey kit:
//   deposits under you. UV lamp: scheelite and fluorite glowing nearby. Microscope: what the aimed block is. Theodolite:
//   the distance, rise and grade to the aimed block. Sextant: how far north or south you are. Electrical meter: the power
//   at a block. Survey drone: fills your paper map 160 blocks round. Atlas and globe: opens the map. Encyclopaedia: opens
//   the field guide. Camera: a photograph (a picture file in the world's photos folder). Wall screen: the time and the
//   weather. Sprinklers and drip irrigation: water the tilled ground round the block you right-click.
#include "bryce.h"
#include "content.h"
#include "content_b4.h"
#include <algorithm>
#include <cmath>
#include <cstring>
extern bool g_crouchNow;  // (play.cpp, v129: the crouch passed with this frame's clicks, keyboard or controller)

float g_itemZoom = 1;

namespace {
// ---------------- ids, resolved from the tech tree's names ----------------
int rid(const char* tree) { return contentResolve(CRef(tree)); }
struct Ids {
    int pouch, frame, travois, backpack;
    int pipes, gutter, aqueduct, flume;
    int signals, spur;
    int bell, tripwire, grindstone, sickbed, infirmary, soap;
    int zipline, funicular, crane, winch, canal, grapple, divebell;
    int bucketelev, postbox, dispatch;
    int barometer, vane, telescope, seismo, corerig, survey, uvlamp, microscope, theodolite, sextant, meter, drone,
        globe, encyclopedia, camera, wallscreen, sprinkler, dripirr;
};
Ids I;
bool s_ready = false;
int blk(int item) { return item >= 0 ? (int)contentItemBlock(item) : -1; }
void ready() {
    if (s_ready) return;
    s_ready = true;
    contentInit();
    I.pouch = rid("pouch"); I.frame = rid("packframe"); I.travois = rid("travois"); I.backpack = rid("backpack");
    I.pipes = rid("pipes"); I.gutter = rid("gutter"); I.aqueduct = rid("aqueduct"); I.flume = rid("logflume");
    I.signals = rid("signals"); I.spur = rid("spur");
    I.bell = rid("bell"); I.tripwire = rid("tripwire"); I.grindstone = rid("grindstone"); I.sickbed = rid("sickbed");
    I.infirmary = rid("hospital"); I.soap = rid("soap");
    I.zipline = rid("zipline"); I.funicular = rid("funicular"); I.crane = rid("crane"); I.winch = rid("winch");
    I.canal = rid("canal"); I.grapple = rid("grapple"); I.divebell = rid("divebell");
    I.bucketelev = rid("bucketelev"); I.postbox = rid("postroute"); I.dispatch = rid("dispatch");
    I.barometer = rid("barometer"); I.vane = rid("vane"); I.telescope = rid("telescope"); I.seismo = rid("seismo");
    I.corerig = rid("corerig"); I.survey = rid("survey"); I.uvlamp = rid("uvlamp"); I.microscope = rid("microscope");
    I.theodolite = rid("theodolite"); I.sextant = rid("sextant"); I.meter = rid("meter"); I.drone = rid("drone");
    I.globe = rid("globe"); I.encyclopedia = rid("encyclopedia"); I.camera = rid("camera"); I.wallscreen = rid("wallscreen");
    I.sprinkler = rid("sprinkler"); I.dripirr = rid("dripirr");
}
// the content item a block belongs to (-1: none): a lit lamp's block counts as its item's
int itemOfBlock(BlockId b) {
    const CBlock* d = contentBlockDef(b);
    return d ? d->item : -1;
}
bool isBlockOf(BlockId b, int item) { return item >= 0 && itemOfBlock(b) == item; }

const char* dirName(double dx, double dz) {
    static const char* N[8] = {TRN("north"), TRN("north-east"), TRN("east"), TRN("south-east"), TRN("south"), TRN("south-west"), TRN("west"), TRN("north-west")};
    double a = std::atan2(dx, -dz);  // 0 north (-z), east +x
    int i = ((int)std::lround(a / (PI / 4)) % 8 + 8) % 8;
    return TR(N[i]);  // (for showing: translated)
}
std::string whereFrom(dv3 from, int x, int y, int z) {
    double dx = x + 0.5 - from.x, dy = y + 0.5 - from.y, dz = z + 0.5 - from.z;
    int d = (int)std::lround(std::sqrt(dx * dx + dz * dz));
    int up = (int)std::lround(std::fabs(dy));
    if (d < 2) return dy > 0 ? TRF("%d blocks up", up) : TRF("%d blocks down", up);
    return dy > 0 ? TRF("%d blocks %s, %d up", d, dirName(dx, dz), up) : TRF("%d blocks %s, %d down", d, dirName(dx, dz), up);
}
// A block in a loaded chunk (anything farther reads as air: the scans never generate the world)
BlockId getL(int x, int y, int z) { return W.chunk(fdiv(x, CS), fdiv(z, CS), false) ? W.get(x, y, z) : (BlockId)B_AIR; }
bool crouching() { return g_crouchNow; }
Slot* heldSlot() { return PL.sel >= 0 && PL.sel < HOTBAR ? &PK.s[PL.sel] : nullptr; }
void openStore(int64_t key, BlockId b, int slots) {
    auto& s = g_store[key];
    if ((int)s.size() < slots) s.resize(slots);
    g_openKey = key;
    g_openBlock = b;
    g_screen = SCR_STATION;
}
bool standable(int x, int y, int z) {  // feet at y: solid under, room for the body
    return solidBlock(getL(x, y - 1, z)) && !solidBlock(getL(x, y, z)) && !solidBlock(getL(x, y + 1, z)) && !isLiquid(getL(x, y + 1, z));
}

// ============================================================================================================
// Bags
// ============================================================================================================
int bagRoom(int* bigItem) {
    ready();
    bool pouch = false;
    int big = 0, bi = -1;
    auto see = [&](int it) {
        if (it < 0) return;
        if (it == I.pouch) pouch = true;
        int r = it == I.frame ? 12 : it == I.travois ? 16 : it == I.backpack ? 18 : 0;
        if (r > big) { big = r; bi = it; }
    };
    for (auto& s : PK.s) see(s.item);
    see(PK.cursor.item);
    if (bigItem) *bigItem = bi >= 0 ? bi : pouch ? I.pouch : -1;
    return big + (pouch ? 4 : 0);
}
bool isBag(int it) { ready(); return it >= 0 && (it == I.pouch || it == I.frame || it == I.travois || it == I.backpack); }
int64_t s_stashKey = -1;    // the bag just set down as a stash (what no longer fits goes in it)
double s_stashT = -1e9;
float s_bagT = 0;
void bagUpdate(float dt) {
    if ((s_bagT += dt) < 0.2f) return;
    s_bagT = 0;
    auto it = g_store.find(BAG_STORE_KEY);
    int room = bagRoom(nullptr);
    if (it == g_store.end()) return;
    auto& v = it->second;
    if ((int)v.size() <= room) return;
    // more held than the bags carried now have room for: it falls out (into the stash just set down, if any)
    std::vector<Slot> out;
    for (size_t i = room; i < v.size(); i++) if (v[i].item >= 0) out.push_back(v[i]);
    v.resize(room);
    for (auto& s : v) if (s.item < 0) for (auto& o : out) if (o.item >= 0) { s = o; o = Slot{}; break; }  // (pack it down first)
    if (g_openKey == BAG_STORE_KEY && g_screen == SCR_STATION && room == 0) { g_screen = SCR_NONE; g_openKey = -1; }
    bool any = false;
    for (auto& o : out) any |= o.item >= 0;
    if (!any) return;
    if (s_stashKey >= 0 && g_time - s_stashT < 3) {
        auto st = g_store.find(s_stashKey);
        if (st != g_store.end()) for (auto& o : out) if (o.item >= 0) o.count = (int16_t)addSlot(st->second.data(), (int)st->second.size(), o);
    }
    std::vector<Slot> rest;
    for (auto& o : out) if (o.item >= 0 && o.count > 0) rest.push_back(o);
    if (!rest.empty()) { giveOrDrop(rest, PL.pos); say("Without that bag, what it held spills out.", false); }
}
bool bagOpen() {
    int big = -1, room = bagRoom(&big);
    if (room <= 0 || big < 0) return false;
    BlockId b = (BlockId)blk(big);
    auto& v = g_store[BAG_STORE_KEY];
    if ((int)v.size() < room) v.resize(room);
    openStore(BAG_STORE_KEY, b, room);
    return true;
}

// ============================================================================================================
// Water lines: pipe blocks joined face to face, traced from a place to a water source
// ============================================================================================================
bool isPipe(BlockId b) {
    ready();
    int it = itemOfBlock(b);
    return it >= 0 && (it == I.pipes || it == I.gutter || it == I.aqueduct || it == I.flume);
}
}  // namespace

// A water source (water, a well, a rain barrel ...: the asker's test) at the far end of a water line that starts
// within r blocks of (x, y, z). Up to 512 pipe blocks are followed.
bool waterByLine(int x, int y, int z, int r, bool (*source)(BlockId)) {
    std::vector<int64_t> todo;
    std::unordered_map<int64_t, bool> seen;
    for (int dy = -r; dy <= r; dy++)
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++)
                if (isPipe(W.get(x + dx, y + dy, z + dz))) {
                    int64_t k = blockKey(x + dx, y + dy, z + dz);
                    if (!seen.count(k)) { seen[k] = true; todo.push_back(k); }
                }
    static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (size_t i = 0; i < todo.size() && i < 512; i++) {
        int px, py, pz;
        unpackKey(todo[i], px, py, pz);
        for (auto& d : D) {
            int qx = px + d[0], qy = py + d[1], qz = pz + d[2];
            BlockId q = W.get(qx, qy, qz);
            if (source(q)) return true;
            if (!isPipe(q)) continue;
            int64_t k = blockKey(qx, qy, qz);
            if (!seen.count(k)) { seen[k] = true; todo.push_back(k); }
        }
    }
    return false;
}

namespace {
// ============================================================================================================
// Rail signals
// ============================================================================================================
float s_railMul = 1;
float s_sigT = 0;
bool s_atDanger = false;
float railSignalMul() { return s_railMul; }
void signalUpdate(float dt) {
    if ((s_sigT += dt) < 0.25f) return;
    s_sigT = 0;
    s_railMul = 1;
    ready();
    if (I.signals < 0 || I.spur < 0) return;
    int fx = (int)std::floor(PL.pos.x), fy = (int)std::floor(PL.pos.y + 0.05), fz = (int)std::floor(PL.pos.z);
    int rail = blk(I.spur);
    if (W.get(fx, fy, fz) != rail && W.get(fx, fy - 1, fz) != rail) { s_atDanger = false; return; }
    bool lit = false, danger = false;
    for (int dy = -3; dy <= 3; dy++)
        for (int dz = -24; dz <= 24; dz++)
            for (int dx = -24; dx <= 24; dx++) {
                BlockId b = getL(fx + dx, fy + dy, fz + dz);
                if (!isBlockOf(b, I.signals)) continue;
                const CBlock* d = contentBlockDef(b);
                bool on = d && d->emit > 0;  // (the lit block: powered)
                if (on) lit = true;
                else if (dx * dx + dz * dz <= 4 && dx * g_fwd.x + dz * g_fwd.z > 0) danger = true;  // (ahead of you: turn round to leave)
            }
    if (danger) {
        s_railMul = 0.1f;
        if (!s_atDanger) notice("Signal at danger: the train stops. Power the signal to clear it, or turn back.");
        s_atDanger = true;
        return;
    }
    s_atDanger = false;
    if (lit) s_railMul = 1.5f;
}

// ============================================================================================================
// Rides: a slide along a straight line (zipline, funicular, hoists, the grappling hook)
// ============================================================================================================
struct Ride { bool on = false; dv3 a, b; double t = 0, len = 1; float speed = 8; const char* done = ""; };
Ride s_ride;
void rideTo(dv3 to, float speed, const char* done) {
    s_ride.on = true;
    s_ride.a = PL.pos;
    s_ride.b = to;
    dv3 d = to - PL.pos;
    s_ride.len = std::max(0.5, std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z));
    s_ride.t = 0;
    s_ride.speed = speed;
    s_ride.done = done;
    g_screen = SCR_NONE;
}
void rideUpdate(float dt) {
    if (!s_ride.on) return;
    if (PL.hp <= 0) { s_ride.on = false; return; }
    s_ride.t += dt * s_ride.speed / s_ride.len;
    double f = std::min(1.0, s_ride.t);
    PL.pos = s_ride.a + (s_ride.b - s_ride.a) * f;
    PL.vel = {0, 0, 0};
    PL.fallFrom = (float)PL.pos.y;
    if (f >= 1) { s_ride.on = false; if (s_ride.done[0]) say(s_ride.done); }
}
// Where to stand by a block: on one of its four sides (feet within 3 below its top), else on top of it.
dv3 standBy(int x, int y, int z) {
    static const int S[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int up = 1; up >= -3; up--)
        for (auto& s : S)
            if (standable(x + s[0], y + up, z + s[1])) return {x + s[0] + 0.5, (double)(y + up), z + s[1] + 0.5};
    return {x + 0.5, (double)(y + 1), z + 0.5};
}
// The same kind of block as (x, y, z) within reach, the one most in the direction you face (none: false).
bool findPartner(int item, int x, int y, int z, int reach, int maxUp, int& ox, int& oy, int& oz) {
    float best = -1e9f;
    bool found = false;
    int ry = std::min(reach, 32);
    for (int dy = -ry; dy <= std::min(ry, maxUp); dy++)
        for (int dz = -reach; dz <= reach; dz++)
            for (int dx = -reach; dx <= reach; dx++) {
                if (dx * dx + dz * dz > reach * reach || (dx * dx + dz * dz) < 4) continue;
                if (!isBlockOf(getL(x + dx, y + dy, z + dz), item)) continue;
                double h = std::sqrt((double)dx * dx + (double)dz * dz);
                float score = (float)((dx * g_fwd.x + dz * g_fwd.z) / std::max(1.0, h)) * 1000.0f - (float)h * 0.01f;
                if (score > best) { best = score; ox = x + dx; oy = y + dy; oz = z + dz; found = true; }
            }
    return found;
}
// The highest place to stand within 2 blocks round (x, z), from y up to y + 40 (no higher place: false).
bool hoistTarget(int x, int y, int z, dv3& to) {
    int bestY = y + 1;
    bool found = false;
    for (int dz = -2; dz <= 2; dz++)
        for (int dx = -2; dx <= 2; dx++)
            for (int yy = y + 40; yy > bestY; yy--)
                if (standable(x + dx, yy, z + dz)) { bestY = yy; to = {x + dx + 0.5, (double)yy, z + dz + 0.5}; found = true; break; }
    return found && bestY > (int)std::floor(PL.pos.y) + 1;
}

// ============================================================================================================
// Bells, tripwires and the diving bell: what happens near the player
// ============================================================================================================
float s_bellT = 0;
std::unordered_map<int64_t, double> s_rung;  // when each bell last rang (by itself)
void bellUpdate(float dt) {
    if ((s_bellT += dt) < 2.0f) return;
    s_bellT = 0;
    ready();
    if (I.bell < 0 && I.tripwire < 0) return;
    int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
    bool night = g_tod < 0.25f || g_tod > 0.76f;
    for (int dy = -12; dy <= 12; dy++)
        for (int dz = -32; dz <= 32; dz++)
            for (int dx = -32; dx <= 32; dx++) {
                BlockId b = getL(px + dx, py + dy, pz + dz);
                bool bell = isBlockOf(b, I.bell), trip = !bell && isBlockOf(b, I.tripwire);
                if (!bell && !trip) continue;
                if (trip && !night) continue;
                int x = px + dx, y = py + dy, z = pz + dz;
                int64_t k = blockKey(x, y, z);
                auto r = s_rung.find(k);
                if (r != s_rung.end() && g_time - r->second < 20) continue;
                dv3 c = blockCentre(x, y, z);
                if (!hostileNearAt(c, bell ? 12.0f : 3.0f)) continue;
                s_rung[k] = g_time;
                for (int i = 0; i < 3; i++) sndAt(SND_CALL_CHIRP, c, 0.9f, 0.5f, i * 0.35f);
                notice(bell ? TRF("The bell rings: something hostile is near it, %s.", whereFrom(PL.pos, x, y, z).c_str()) : TRF("The tripwire bell jangles: something crossed it, %s.", whereFrom(PL.pos, x, y, z).c_str()));
            }
    if (s_rung.size() > 256) s_rung.clear();
}
float s_diveT = 0;
void diveUpdate(float dt) {
    if (!PL.headInWater) { s_diveT = 0; return; }
    if ((s_diveT += dt) < 0.5f) return;
    s_diveT = 0;
    ready();
    if (I.divebell < 0) return;
    int px = (int)std::floor(g_eye.x), py = (int)std::floor(g_eye.y), pz = (int)std::floor(g_eye.z);
    for (int dy = -2; dy <= 2; dy++)
        for (int dz = -2; dz <= 2; dz++)
            for (int dx = -2; dx <= 2; dx++)
                if (isBlockOf(W.get(px + dx, py + dy, pz + dz), I.divebell)) {
                    if (PL.air < 9) say("You breathe from the air caught under the diving bell.");
                    PL.air = 10;
                    return;
                }
}

// ============================================================================================================
// The telescope stand
// ============================================================================================================
bool s_scope = false;
dv3 s_scopeAt;
void scopeUpdate() {
    if (!s_scope) { g_itemZoom = 1; return; }
    dv3 d = PL.pos - s_scopeAt;
    if (d.x * d.x + d.z * d.z > 3.0 * 3.0 || g_screen != SCR_NONE || PL.hp <= 0) { s_scope = false; g_itemZoom = 1; return; }
    g_itemZoom = 6;
}

// ============================================================================================================
// Readouts
// ============================================================================================================
std::string clockText() {
    int mins = (int)(g_tod * 24 * 60);
    char s[16];
    snprintf(s, sizeof s, "%d:%02d", mins / 60, mins % 60);
    return s;
}
void barometer() {
    std::string now = weatherAhead(g_time), a = weatherAhead(g_time + 300), b = weatherAhead(g_time + 600);
    const char* glass = (a == "Rain" || a == "Thunderstorm" || a == "Downpour" || b == "Thunderstorm") ? TRN("The mercury is falling") :
                        (a == "Clear" || a == "Fair weather") ? TRN("The mercury is rising") : TRN("The mercury is steady");
    say(TRF("Barometer: %s. %s now; %s in five minutes, then %s.", TR(glass), TR(now.c_str()), TR(a.c_str()), TR(b.c_str())));
}
void vane(int x, int y, int z) {
    if (W.skyTop(x, z) > y + 1) { say("The weather vane is sheltered: it needs the open sky.", false); return; }
    v3 w = weatherWind();
    float s = std::sqrt(w.x * w.x + w.z * w.z);
    const char* str = s < 2.5f ? TRN("a light breeze") : s < 5 ? TRN("a moderate wind") : s < 9 ? TRN("a strong wind") : s < 14 ? TRN("a gale") : TRN("a storm wind");
    say(TRF("Weather vane: %s from the %s.", TR(str), dirName(-w.x, -w.z)));
}
std::string depositName(BlockId b) { return BLOCKS[b].name ? BLOCKS[b].name : "?"; }
void seismograph(int x, int y, int z) {
    int bestD = 1 << 30, cx = 0, cy = 0, cz = 0, lavaD = 1 << 30, lx = 0, ly = 0, lz = 0;
    for (int dz = -24; dz <= 24; dz += 4)
        for (int dx = -24; dx <= 24; dx += 4) {
            int top = W.skyTop(x + dx, z + dz);
            int start = std::min(y - 2, top - 3);
            for (int yy = start; yy > start - 96 && yy > YFLOOR; yy--) {
                BlockId b = W.get(x + dx, yy, z + dz);
                if (isLava(b)) { int d = std::abs(dx) + std::abs(dz) + (y - yy); if (d < lavaD) { lavaD = d; lx = x + dx; ly = yy; lz = z + dz; } break; }
                if (b == B_AIR && !solidBlock(W.get(x + dx, yy + 1, z + dz)) && solidBlock(W.get(x + dx, yy + 3, z + dz))) {
                    int d = std::abs(dx) + std::abs(dz) + (y - yy);
                    if (d < bestD) { bestD = d; cx = x + dx; cy = yy; cz = z + dz; }
                    break;
                }
            }
        }
    dv3 at = blockCentre(x, y, z);
    std::string s = bestD < (1 << 30) ? TRF("Seismograph: a hollow under ground %s", whereFrom(at, cx, cy, cz).c_str()) : std::string(TR("Seismograph: no caverns within 96 blocks below"));
    if (lavaD < (1 << 30)) s += TRF("; lava %s", whereFrom(at, lx, ly, lz).c_str());
    say(s + ".");
}
// Deposits in the columns round (x, z) from y down `depth` blocks, by kind: the most common first.
std::string depositsBelow(int x, int y, int z, int r, int step, int depth, int* firstDepth) {
    std::unordered_map<int, int> n;
    if (firstDepth) *firstDepth = -1;
    for (int dz = -r; dz <= r; dz += step)
        for (int dx = -r; dx <= r; dx += step)
            for (int yy = y; yy > y - depth && yy > YFLOOR; yy--) {
                BlockId b = W.get(x + dx, yy, z + dz);
                if (!isDeposit(b)) continue;
                n[b]++;
                if (firstDepth && (*firstDepth < 0 || y - yy < *firstDepth)) *firstDepth = y - yy;
            }
    std::vector<std::pair<int, int>> v(n.begin(), n.end());
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second > b.second; });
    std::string s;
    for (size_t i = 0; i < v.size() && i < 5; i++) s += (i ? ", " : "") + TR(depositName((BlockId)v[i].first));
    return s;
}
void coreRig(int x, int y, int z) {
    int first = -1;
    std::string s = depositsBelow(x, y - 1, z, 0, 1, 160, &first);
    if (s.empty()) say("Pilot core: 160 blocks of core with nothing worth mining in it.", false);
    else say(TRF("Pilot core: %s (the first %d blocks down).", s.c_str(), first));
}
void surveyKit() {
    int x = (int)std::floor(PL.pos.x), y = (int)std::floor(PL.pos.y) - 1, z = (int)std::floor(PL.pos.z);
    int first = -1;
    std::string s = depositsBelow(x, y, z, 8, 2, 48, &first);
    if (s.empty()) say("Survey kit: nothing worth mining within 48 blocks under you.", false);
    else say(TRF("Survey kit, under you: %s (the nearest about %d blocks down).", s.c_str(), first));
}
void uvLamp(int x, int y, int z) {
    int n = 0, best = 1 << 30, bx = 0, by = 0, bz = 0;
    for (int dy = -8; dy <= 8; dy++)
        for (int dz = -8; dz <= 8; dz++)
            for (int dx = -8; dx <= 8; dx++) {
                BlockId b = W.get(x + dx, y + dy, z + dz);
                if (b != B_SCHEELITE && b != B_FLUORITE && b != B_CALCITE) continue;
                n++;
                int d = dx * dx + dy * dy + dz * dz;
                if (d < best) { best = d; bx = x + dx; by = y + dy; bz = z + dz; }
            }
    if (!n) { say("UV lamp: nothing glows in the rock within 8 blocks.", false); return; }
    say(TRF(n == 1 ? "UV lamp: %d glowing block within 8 blocks; the nearest is %s, %s." : "UV lamp: %d glowing blocks within 8 blocks; the nearest is %s, %s.", n,
            TR(depositName(W.get(bx, by, bz))), whereFrom(blockCentre(x, y, z), bx, by, bz).c_str()));
}
bool aimed(int& x, int& y, int& z, float reach = 24) {
    int nx, ny, nz;
    return W.raycast(g_eye, g_fwd, reach, x, y, z, nx, ny, nz, true);
}
void microscope(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    const BlockDef& d = BLOCKS[b];
    std::string s = TRF("Under the lens: %s", d.name ? TR(d.name) : "?");
    if (isDeposit(b)) s += TR(", a mineral worth mining");
    else if (isHostRock(b) || isRock(b)) s += TR(", rock");
    s += TRF(" (hardness %.1f", d.hardness);
    s += TR(d.needs == TOOL_AXE ? ", wants an axe)" : d.needs == TOOL_HAMMER ? ", wants a hammer or pick)" : ")");
    if (const CBlock* c = contentBlockDef(b)) if (const CItem* it = contentItem(c->item)) if (it->desc && it->desc[0]) s += std::string(": ") + TR(it->desc);
    say(s + ".");
}
void theodolite() {
    int x, y, z;
    if (!aimed(x, y, z, 160)) { say(TRF("Theodolite: nothing in sight to sight on. You stand %d blocks above the sea.", (int)std::floor(PL.pos.y)), false); return; }
    double dx = x + 0.5 - PL.pos.x, dz = z + 0.5 - PL.pos.z, rise = (y + 1) - PL.pos.y, h = std::sqrt(dx * dx + dz * dz);
    say(TRF(rise >= 0 ? "Theodolite: %d blocks off to the %s, %d up (a grade of %d%%). You stand %d blocks above the sea."
                      : "Theodolite: %d blocks off to the %s, %d down (a grade of %d%%). You stand %d blocks above the sea.",
            (int)std::lround(h), dirName(dx, dz), (int)std::lround(std::fabs(rise)), h > 0.5 ? (int)std::lround(rise / h * 100) : 0, (int)std::floor(PL.pos.y)));
}
void sextant() {
    int x = (int)std::floor(g_eye.x), y = (int)std::floor(g_eye.y), z = (int)std::floor(g_eye.z);
    if (W.skyTop(x, z) > y) { say("A sextant needs the open sky: the sun by day, the stars by night.", false); return; }
    if (g_rain > 0.5f) { say("Too overcast to take a sighting.", false); return; }
    int north = (int)std::lround(-PL.pos.z / 100.0) * 100;
    bool sun = g_tod > 0.26f && g_tod < 0.74f;
    say(TRF(sun ? (north >= 0 ? "Sextant, from the noon sun: about %d blocks north of the world's middle line." : "Sextant, from the noon sun: about %d blocks south of the world's middle line.")
                : (north >= 0 ? "Sextant, from the pole star: about %d blocks north of the world's middle line." : "Sextant, from the pole star: about %d blocks south of the world's middle line."),
            std::abs(north)));
}
void meter(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    std::string h = isContentBlock(b) ? contentHint(x, y, z) : "";
    if (h.empty() || h == contentBlockDef(b)->name) say("Electrical meter: the needle doesn't move: no power here.", false);
    else say(TRF("Electrical meter: %s", h.c_str()));
}
void camera() {
    if (g_worldDir.empty()) return;
    std::string dir = g_worldDir + "photos\\";
    CreateDirectoryA(dir.c_str(), nullptr);
    static int n = 0;
    char name[64];
    snprintf(name, sizeof name, "photo_day%d_%s_%d.bmp", (int)(g_time / surv::DAY_LEN) + 1, clockText().c_str(), ++n);
    for (char* c = name; *c; c++) if (*c == ':') *c = '-';
    R.capturePath = dir + name;
    sndPlay(SND_BREAK, 0.4f, 2.4f);
    say(TRF("Click. The photograph is saved in the world's photos folder (%s).", name));
}
void wallScreen() {
    say(TRF("Wall screen: day %d, %s. %s now; %s next. Health %d.", (int)(g_time / surv::DAY_LEN) + 1, clockText().c_str(), TR(weatherAhead(g_time)),
            TR(weatherAhead(g_time + 300)), (int)PL.hp));
}
void irrigate(int x, int y, int z, int r) {
    int n = 0;
    for (int dz = -r; dz <= r; dz += 3)
        for (int dx = -r; dx <= r; dx += 3)
            for (int dy = -1; dy <= 1; dy++) {
                BlockId b = W.get(x + dx, y + dy, z + dz);
                if (isFarmland(b)) { farmWater(x + dx, y + dy, z + dz); n++; }
            }
    if (n) say("The tilled ground round about is watered for a day.");
    else say("Point it at tilled ground to water it.", false);
}

// ============================================================================================================
// The hooks
// ============================================================================================================
void update(float dt) {
    bagUpdate(dt);
    signalUpdate(dt);
    rideUpdate(dt);
    bellUpdate(dt);
    diveUpdate(dt);
    scopeUpdate();
}

bool use(int x, int y, int z) {
    ready();
    BlockId b = W.get(x, y, z);
    int it = itemOfBlock(b);
    if (it < 0) return false;
    dv3 at = blockCentre(x, y, z);
    if (it == I.zipline || it == I.funicular) {
        bool zip = it == I.zipline;
        int ox, oy, oz;
        if (!findPartner(it, x, y, z, zip ? 64 : 96, zip ? 4 : 96, ox, oy, oz)) {
            say(zip ? "No other zipline anchor within 64 blocks (a zipline can't run more than 4 blocks uphill)." : "No other funicular winding house within 96 blocks.", false);
            return true;
        }
        std::string w = whereFrom(at, ox, oy, oz);
        rideTo(standBy(ox, oy, oz), zip ? 14.0f : 7.0f, zip ? "You let go of the zipline." : "The funicular car stops at the top house.");
        say(zip ? TRF("You clip on and slide: %s.", w.c_str()) : TRF("The cable hauls the car: %s.", w.c_str()));
        sndAt(SND_STEP_STONE, at, 0.6f, 1.6f);
        return true;
    }
    if (it == I.crane || it == I.winch || it == I.canal) {
        dv3 to;
        if (!hoistTarget(x, y, z, to)) { say(TRF("Nothing higher beside the %s to be hoisted onto.", TR(contentName(it))), false); return true; }
        rideTo(to, it == I.canal ? 3.0f : 5.0f, it == I.canal ? "The lock fills and lifts you to the top." : "Hoisted up.");
        return true;
    }
    if (it == I.bucketelev) {  // the column's store is the lowest elevator's
        int low = y;
        for (int yy = y - 1; yy > y - 64; yy--) if (isBlockOf(W.get(x, yy, z), I.bucketelev)) low = yy;
        int64_t k = blockKey(x, low, z);
        if (low != y) {  // (anything left in an upper one before v121 joins the column's store)
            auto mine = g_store.find(blockKey(x, y, z));
            if (mine != g_store.end()) {
                auto& base = g_store[k];
                if (base.size() < 9) base.resize(9);
                for (auto& s : mine->second) if (s.item >= 0) { s.count = (int16_t)addSlot(base.data(), (int)base.size(), s); if (s.count <= 0) s = Slot{}; }
            }
        }
        openStore(k, b, 9);
        return true;
    }
    if (it == I.postbox || it == I.dispatch) {
        auto& post = g_store[POST_STORE_KEY];
        if (post.size() < 12) post.resize(12);
        auto mine = g_store.find(blockKey(x, y, z));  // (a post box's own stash from before v121 joins the post)
        if (mine != g_store.end())
            for (auto& s : mine->second) if (s.item >= 0) { s.count = (int16_t)addSlot(post.data(), (int)post.size(), s); if (s.count <= 0) s = Slot{}; }
        openStore(POST_STORE_KEY, (BlockId)blk(I.postbox), 12);
        return true;
    }
    if (it == I.grindstone) {
        Slot* h = heldSlot();
        int held = heldItem();
        int life = held >= 0 ? toolLife(held) : 0;
        if (!h || life <= 0 || toolKind(held) == TOOL_HAMMER) return false;  // (not an edge: the grindstone's own work)
        if (h->wear == 0) { say("That edge is already keen.", false); return true; }
        h->wear = (uint16_t)std::max(0, (int)h->wear - std::max(1, life / 3));
        sndAt(SND_STEP_SAND, at, 0.8f, 1.8f);
        say(TRF("You hold the %s to the turning stone: a keener edge.", TR(itemName(held))));
        return true;
    }
    if (it == I.sickbed || it == I.infirmary) {
        static double last = -1e9;
        bool ward = it == I.infirmary;
        g_surv.rest = std::min(100.0f, g_surv.rest + 10);
        if (g_time - last < 60) { say("You lie down a moment and rest. (A bed only helps a cure once a minute.)"); return true; }
        static const int MILD[] = {surv::S_UPSET, surv::S_FOOD_POISON, surv::S_MUSH_MILD, surv::S_HEATSTROKE};
        static const int ALL[] = {surv::S_UPSET, surv::S_FOOD_POISON, surv::S_MUSH_MILD, surv::S_HEATSTROKE, surv::S_FEVER, surv::S_WOUND,
                                  surv::S_VENOM, surv::S_MUSH_SEVERE, surv::S_BLOOD_POISON};
        int cured = 0;
        if (ward) { for (int s : ALL) if (surv::hasSick(g_surv, s)) { surv::cure(g_surv, s); cured++; } }
        else { for (int s : MILD) if (surv::hasSick(g_surv, s)) { surv::cure(g_surv, s); cured++; } }
        if (cured) { last = g_time; say(ward ? "Nursed in the ward, you get up well again." : "A clean bed and a long rest: you feel well again."); }
        else if (!ward) {
            bool sick = false;
            for (int s : ALL) sick |= surv::hasSick(g_surv, s);
            say(sick ? "You rest, but this needs medicine or an infirmary." : "You lie down a moment and rest.", !sick);
        } else say("You lie down a moment and rest.");
        return true;
    }
    if (it == I.telescope) {
        if (s_scope) { s_scope = false; say("You step back from the telescope."); return true; }
        s_scope = true;
        s_scopeAt = at;
        say("You look through the telescope: six times closer. Right-click again or step away to stop.");
        return true;
    }
    if (it == I.barometer) { barometer(); return true; }
    if (it == I.vane) { vane(x, y, z); return true; }
    if (it == I.seismo) { seismograph(x, y, z); return true; }
    if (it == I.corerig) { coreRig(x, y, z); return true; }
    if (it == I.uvlamp) { uvLamp(x, y, z); return true; }
    if (it == I.globe) { g_screen = SCR_MAP; return true; }
    if (it == I.wallscreen) { wallScreen(); return true; }
    return false;
}

bool useHeld(int held) {
    ready();
    if (isBag(held)) {
        if (crouching()) return false;  // (crouch: set it down as a stash)
        return bagOpen();
    }
    if (held == I.grapple) {
        int x, y, z;
        if (!aimed(x, y, z, 24)) { say("The hook falls short: aim at something within 24 blocks.", false); return true; }
        dv3 to{};
        bool ok = false;
        for (int yy = y + 1; yy <= y + 6 && !ok; yy++) if (standable(x, yy, z)) { to = {x + 0.5, (double)yy, z + 0.5}; ok = true; }
        if (!ok) { say("The hook finds no hold there: nothing to climb onto.", false); return true; }
        sndAt(SND_HIT, blockCentre(x, y, z), 0.6f, 1.4f);
        rideTo(to, 12.0f, "You haul yourself up the rope.");
        return true;
    }
    if (held == I.survey) { surveyKit(); return true; }
    if (held == I.sextant) { sextant(); return true; }
    if (held == I.theodolite) { theodolite(); return true; }
    if (held == I.drone) {
        mapSurveyAround(10);
        sndPlay(SND_CALL_BUZZ, 0.6f, 1.5f);
        bool map = false;
        for (auto& s : PK.s) map |= s.item == IT_MAP;
        say(map ? "The drone climbs, circles and comes back: your paper map is filled in 160 blocks round." :
                  "The drone circles and comes back. Carry a paper map and it fills it in 160 blocks round.", map);
        return true;
    }
    if (held == I.encyclopedia) { g_screen = SCR_CODEX; return true; }
    if (held == I.camera) { camera(); return true; }
    if (held == I.soap) {
        bool water = PL.inWater;
        int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
        for (int dy = -2; dy <= 1 && !water; dy++)
            for (int dz = -2; dz <= 2 && !water; dz++)
                for (int dx = -2; dx <= 2 && !water; dx++) water = isWaterLike(W.get(px + dx, py + dy, pz + dz));
        if (!water) { say("You need water to wash with soap.", false); return true; }
        takeHeld(1);
        bool upset = surv::hasSick(g_surv, surv::S_UPSET), wound = surv::hasSick(g_surv, surv::S_WOUND);
        if (upset) surv::cure(g_surv, surv::S_UPSET);
        if (wound) surv::cure(g_surv, surv::S_WOUND);
        sndPlay(SND_SPLASH, 0.6f, 1.3f);
        say(wound ? "You wash the wound clean: it will heal now." : upset ? "Washed: your stomach settles." : "You wash with soap and feel fresh.");
        return true;
    }
    return false;
}

bool useOn(int held, int x, int y, int z) {
    ready();
    if (held < 0) return false;
    if (held == I.microscope) { microscope(x, y, z); return true; }
    if (held == I.meter) { meter(x, y, z); return true; }
    if (held == I.sprinkler || held == I.dripirr) {
        if (!isFarmland(W.get(x, y, z))) return false;
        irrigate(x, y, z, held == I.dripirr ? 6 : 3);
        return true;
    }
    return false;
}

void placed(int x, int y, int z, BlockId b) {
    int it = itemOfBlock(b);
    if (isBag(it)) {  // (set down as a stash: what the bags can no longer hold goes in it)
        s_stashKey = blockKey(x, y, z);
        s_stashT = g_time;
        const CBlock* d = contentBlockDef(b);
        auto& st = g_store[s_stashKey];
        if (d && (int)st.size() < d->useArg) st.resize(d->useArg);
        s_bagT = 1;  // (look at once)
    }
}

bool hint(int x, int y, int z, std::string& out) {
    ready();
    BlockId b = W.get(x, y, z);
    int it = itemOfBlock(b);
    if (it < 0) return false;
    const char* nm = contentName(it);
    const char* what = nullptr;
    if (it == I.zipline) what = "right-click to ride to the anchor you face";
    else if (it == I.funicular) what = "right-click to ride to the next winding house";
    else if (it == I.crane || it == I.winch) what = "right-click to be hoisted up";
    else if (it == I.canal) what = "right-click to be lifted to the top";
    else if (it == I.bucketelev) what = "right-click: the column's store";
    else if (it == I.postbox || it == I.dispatch) what = "right-click: the post";
    else if (it == I.telescope) what = "right-click to look through it";
    else if (it == I.barometer) what = "right-click: the forecast";
    else if (it == I.vane) what = "right-click: the wind";
    else if (it == I.seismo) what = "right-click: what lies below";
    else if (it == I.corerig) what = "right-click: take a core";
    else if (it == I.uvlamp) what = "right-click: light up the rock";
    else if (it == I.globe) what = "right-click: open the map";
    else if (it == I.wallscreen) what = "right-click: the time and weather";
    else if (it == I.sickbed || it == I.infirmary) what = "right-click to lie down";
    else if (it == I.divebell) what = "under water, breathe beside it";
    else if (isPipe(b)) what = "a water line: joined face to face it carries water";
    if (!what) return false;
    out = std::string(nm) + " (" + what + ")";
    return true;
}

void clear() {
    s_ride.on = false;
    s_scope = false;
    g_itemZoom = 1;
    s_rung.clear();
    s_stashKey = -1;
    s_railMul = 1;
}

struct Init { Init() { g_railSignalMul = railSignalMul; } } s_init;
}  // namespace

CONTENT_WORLD_HOOK(items, 0, update, nullptr, use, useHeld, placed, nullptr, hint, nullptr, nullptr, clear);
// useOn has to come before the stations: the older hooks table carries it
CONTENT_HOOKS(items, nullptr, nullptr, useOn, nullptr, nullptr);

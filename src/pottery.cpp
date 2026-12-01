// Pottery in the game: the stations as placed pieces, using them, the water test, notes pinned in item frames,
// the dropped-belongings pile, the starter clay bank and kit. The rules themselves are in pottery_core.cpp.
#include "game.h"
#include <algorithm>
#include <cstring>

extern float g_rain;
pot::State g_pot;
int64_t g_potKey = -1;
int g_potShape = -1;
int g_readDoc = -1;
int64_t g_readFrameKey = -1;
int g_potSel = 0;
std::string g_potMsg;
float g_potMsgT = 0;

void potSay(const std::string& s, bool good) {
    g_potMsg = s;
    g_potMsgT = 8.0f;
    if (!s.empty()) msg(s, good ? v3{0.937f, 0.890f, 0.784f} : v3{0.92f, 0.55f, 0.4f});
}

// ---------------- the backpack as the pottery rules see it ----------------
struct PackInv : pot::Inv {
    int count(int item) override {
        int c = 0;
        for (int i = 0; i < packSize && i < (int)pack.size(); i++) if (pack[i].item == item) c += pack[i].count;
        return c;
    }
    bool remove(int item, int n) override {
        if (count(item) < n) return false;
        for (int i = std::min(packSize, (int)pack.size()) - 1; i >= 0 && n > 0; i--) {
            Slot& s = pack[i];
            if (s.item != item) continue;
            int k = std::min(n, (int)s.count);
            s.count = (int16_t)(s.count - k);
            n -= k;
            if (s.count <= 0) s = Slot{};
        }
        syncInv();
        return true;
    }
    int room(int item) override {
        int r = 0, mx = stackMax(item);
        for (int i = 0; i < packSize && i < (int)pack.size(); i++)
            r += pack[i].item < 0 ? mx : pack[i].item == item ? std::max(0, mx - pack[i].count) : 0;
        return r;
    }
    int add(int item, int n) override { return packAdd(item, n); }
};
static PackInv g_inv;
pot::Inv& potInv() { return g_inv; }

// ---------------- documents ----------------
pot::Doc* docOfItem(int item) { return pot::docOf(g_pot.docs, item); }
const char* docItemName(int item) {
    static std::string nm;
    if (item == ID_NEW_NOTEBOOK) return "Field notebook";
    pot::Doc* d = docOfItem(item);
    nm = d ? pot::docName(*d) : "Torn paper";
    return nm.c_str();
}
int docKindOf(int item) {
    if (item == ID_NEW_NOTEBOOK) return pot::NOTEBOOK;
    pot::Doc* d = docOfItem(item);
    return d ? d->kind : pot::PAGE;
}
int newNotebookItem() {
    int id = pot::newDoc(g_pot.docs, pot::NOTEBOOK, "Field notebook");
    return id < 0 ? IT_PAPER : id;
}
// The notebook you carry: the one in your hand, else the first in the pack.
pot::Doc* carriedNotebook() {
    int h = heldItem();
    pot::Doc* d = docOfItem(h);
    if (d && d->kind == pot::NOTEBOOK) return d;
    for (int i = 0; i < packSize && i < (int)pack.size(); i++) {
        d = docOfItem(pack[i].item);
        if (d && d->kind == pot::NOTEBOOK) return d;
    }
    return nullptr;
}

// Is the verified method here? In the notebook you carry, or written down on site: a page or book in an item
// frame, or a notebook or copy lying on a study table, within reach of this spot.
const char* methodSourceAt(v3 at) {
    pot::Doc* nb = carriedNotebook();
    if (nb && pot::docHasMethod(*nb)) return "your notebook";
    const char* found = nullptr;
    for (auto& pc : pieces) {
        int sh = PIECES[pc.def].shape;
        if (sh != SH_FRAME && sh != SH_STUDY) continue;
        if (len(pieceCenter(pc) - at) > pot::T.copyRange) continue;
        auto it = chests.find(chestKey(pc));
        if (it == chests.end()) continue;
        for (auto& sl : it->second) {
            pot::Doc* d = docOfItem(sl.item);
            if (!d || !pot::docHasMethod(*d)) continue;
            found = d->kind == pot::BOOK ? "the book here" : d->kind == pot::PAGE ? "the page pinned here" : "the notebook on the table";
            if (sh == SH_FRAME) return found;
        }
    }
    return found;
}

// ---------------- pieces ----------------
static void unkey(int64_t k, int& x, int& y, int& z) {
    auto sx = [](int64_t v) { v &= 0xfffff; return (int)(v >= 0x80000 ? v - 0x100000 : v); };
    x = sx(k >> 40); y = sx(k >> 20); z = sx(k);
}
static void giveOrDrop(v3 at, const std::vector<Slot>& items) {
    for (auto& s : items) {
        if (s.item < 0 || s.count <= 0) continue;
        int left = packAdd(s.item, s.count);
        if (left > 0) dropItem(at, s.item, left);
    }
}
// A pottery station was mined, burnt or blasted: its contents come out exactly once.
void potteryPieceGone(const Piece& pc) {
    int64_t k = chestKey(pc);
    int sh = PIECES[pc.def].shape;
    if (sh == SH_RACK) {
        auto it = g_pot.racks.find(k);
        if (it != g_pot.racks.end()) { giveOrDrop(pieceCenter(pc), pot::rackDismantle(it->second)); g_pot.racks.erase(it); }
    } else if (sh == SH_KILN) {
        auto it = g_pot.kilns.find(k);
        if (it != g_pot.kilns.end()) {
            if (it->second.phase == pot::FIRING) potSay("You pull the kiln apart mid-firing: the ware comes out unfired.", false);
            giveOrDrop(pieceCenter(pc), pot::kilnDismantle(it->second));
            g_pot.kilns.erase(it);
        }
    }
    if (g_potKey == k) { g_potKey = -1; g_potShape = -1; }
}
bool potteryStationShape(int sh) { return sh == SH_STUDY || sh == SH_POTBENCH || sh == SH_RACK || sh == SH_KILN; }

// RMB on a pottery piece: open its screen next to the backpack (1), or, holding a pot or a log, put it
// straight on the rack / in the kiln (2). 0: not a pottery piece.
int potteryUse(int idx) {
    if (idx < 0) return 0;
    const Piece& pc = pieces[idx];
    int sh = PIECES[pc.def].shape;
    int64_t k = chestKey(pc);
    int held = heldItem();
    if (sh == SH_RACK && pot::isGreenware(held)) {
        if (pot::rackPut(g_pot.racks[k], held)) { takeHeld(1); audio::play(SFX_PLACE, 0.5f, 1.2f); return 2; }
        potSay("The rack is full.", false);
        return 2;
    }
    if (sh == SH_KILN && (pot::isGreenware(held) || pot::isKilnFuel(held))) {
        pot::Kiln& kl = g_pot.kilns[k];
        if (pot::isKilnFuel(held) && kl.phase != pot::FIRING && (kl.fuel.item < 0 || (kl.fuel.item == held && kl.fuel.count < stackMax(held)))) {
            kl.fuel = Slot{(int16_t)held, (int16_t)(kl.fuel.item < 0 ? 1 : kl.fuel.count + 1)};
            takeHeld(1);
            audio::play(SFX_PLACE, 0.5f, 0.9f);
            return 2;
        }
        if (pot::isGreenware(held) && pot::kilnLoad(kl, held)) { takeHeld(1); audio::play(SFX_PLACE, 0.5f, 1.1f); return 2; }
    }
    if (sh == SH_PILE) {
        openChestTitle = "Your dropped belongings";
        openChestKey = k;
        g_potKey = -1;
        return 1;
    }
    if (!potteryStationShape(sh)) return 0;
    g_potKey = k;
    g_potShape = sh;
    g_potSel = 0;
    g_potMsg.clear();
    openChestKey = -1;
    if (sh == SH_STUDY) {
        auto& c = chests[k];
        if (c.size() < pot::TABLE_SLOTS) c.resize(pot::TABLE_SLOTS);
        openChestKey = k;
        openChestTitle = "Study table: your field notebook, and a sample to study";
    } else if (sh == SH_RACK) {
        g_pot.racks[k];
    } else if (sh == SH_KILN) {
        g_pot.kilns[k];
    }
    return 1;
}
void potteryClose() { g_potKey = -1; g_potShape = -1; g_readDoc = -1; g_readFrameKey = -1; }

// Shift-click in the pack while a station is open: pots go onto the rack / into the kiln, logs into the firebox.
bool potteryShiftClick(Slot& sl) {
    if (g_potKey < 0 || sl.item < 0) return false;
    bool moved = false;
    if (g_potShape == SH_RACK) {
        auto& r = g_pot.racks[g_potKey];
        while (sl.count > 0 && pot::rackPut(r, sl.item)) { sl.count--; moved = true; }
    } else if (g_potShape == SH_KILN) {
        auto& k = g_pot.kilns[g_potKey];
        if (pot::isKilnFuel(sl.item) && k.phase != pot::FIRING && (k.fuel.item < 0 || k.fuel.item == sl.item)) {
            int have = k.fuel.item < 0 ? 0 : k.fuel.count, n = std::min((int)sl.count, stackMax(sl.item) - have);
            if (n > 0) { k.fuel = Slot{sl.item, (int16_t)(have + n)}; sl.count = (int16_t)(sl.count - n); moved = true; }
        } else
            while (sl.count > 0 && pot::kilnLoad(k, sl.item)) { sl.count--; moved = true; }
    } else return false;
    if (sl.count <= 0) sl = Slot{};
    if (!moved) audio::play(SFX_UI, 0.4f, 0.6f);
    return true;
}

// Bench buttons.
void potteryShape(int n) {
    int idx = pieceIndexByKey(g_potKey);
    v3 at = idx >= 0 ? pieceCenter(pieces[idx]) : P.pos;
    pot::Result r = pot::shapePots(g_inv, n, methodSourceAt(at) != nullptr);
    potSay(r.msg, r.ok);
    if (r.ok) { syncInv(); audio::play(SFX_STEP, 0.6f, 0.7f); }
    else audio::play(SFX_UI, 0.4f, 0.6f);
}

// ---------------- the water test and pouring ----------------
// RMB with a fired pot: fill it from the water you aim at.
bool potteryFill() {
    float tb = raycastBlocks(eye, camF, REACH);
    float lim = tb >= 0 ? tb : REACH;
    for (float t = 0.3f; t < lim; t += 0.25f) {
        v3 q = eye + camF * t;
        int x = vfloor(q.x), y = vfloor(q.y), z = vfloor(q.z);
        if (lavaAt(x, y, z) > 0) { potSay("Not lava.", false); return true; }
        if (liquidAt(x, y, z) <= 0) continue;
        if (!takeHeld(1)) return true;
        int left = packAdd(IT_POT_WATER, 1);
        if (left) dropItem(P.pos, IT_POT_WATER, left);
        burst(q, {0.4f, 0.6f, 0.95f}, 10, 2, 0.07f, 0.5f, true, 0.2f);
        audio::play(SFX_SPLASH, 0.5f, 1.4f);
        pot::Result r = pot::waterTest(g_pot, carriedNotebook());
        potSay(r.msg, true);
        return true;
    }
    return false;
}
// RMB with a pot of water (aiming at no water): pour it out.
bool potteryPour() {
    if (!takeHeld(1)) return false;
    int left = packAdd(IT_POT, 1);
    if (left) dropItem(P.pos, IT_POT, left);
    burst(eye + camF * 1.5f, {0.4f, 0.6f, 0.95f}, 14, 3, 0.06f, 0.6f, true, 0.2f);
    audio::play(SFX_SPLASH, 0.4f, 1.6f);
    return true;
}

// ---------------- jobs ----------------
// Racks and kilns run wherever they are, loaded or not, while world time runs.
void updatePottery(float dt) {
    g_potMsgT = std::max(0.0f, g_potMsgT - dt);
    for (auto& kv : g_pot.racks) {
        int x, y, z;
        unkey(kv.first, x, y, z);
        bool exposed = surfaceTop(x, z) <= y + 1;
        pot::rackTick(kv.second, dt, g_rain > 0.3f && exposed);
    }
    for (auto& kv : g_pot.kilns) {
        if (!pot::kilnTick(kv.second, dt, g_pot.trials)) continue;
        int x, y, z;
        unkey(kv.first, x, y, z);
        v3 c{x * CELL + 1, y * CELL + 1, z * CELL + 1};
        playAt(SFX_HARVEST_STONE, c, 0.8f, 0.6f);
        bool close = len(c - P.pos) < 60.0f;
        msg(close ? "The kiln has cooled. Open it to see how the firing went." : "A kiln firing has finished (it waits for you to unload it).", {0.878f, 0.706f, 0.361f});
    }
    // The dropped-belongings pile goes away once it's empty.
    for (size_t i = 0; i < pieces.size(); i++) {
        if (PIECES[pieces[i].def].shape != SH_PILE) continue;
        int64_t k = chestKey(pieces[i]);
        if (k == openChestKey) continue;
        auto it = chests.find(k);
        bool empty = true;
        if (it != chests.end()) for (auto& s : it->second) if (s.item >= 0) empty = false;
        if (empty) { chests.erase(k); pieces.erase(pieces.begin() + i); i--; }
    }
}
// Kiln results are noted when you look at them with a notebook along.
void potteryResultsSeen() {
    pot::Result r = pot::noteResults(g_pot, carriedNotebook());
    if (!r.msg.empty()) potSay(r.msg, r.ok);
}

// ---------------- death: everything carried stays together where you fell ----------------
void potteryDeathPile() {
    std::vector<Slot> all;
    auto take = [&](Slot& s) { if (s.item >= 0 && s.count > 0) all.push_back(s); s = Slot{}; };
    for (auto& s : pack) take(s);
    for (auto& s : equip) take(s);
    take(cursorSlot);
    for (auto& s : craftGrid) take(s);
    syncEquip();
    syncInv();
    if (all.empty()) return;
    int x = vfloor(P.pos.x), y = vfloor(P.pos.y + 0.5f), z = vfloor(P.pos.z);
    for (int k = 0; k < 12; k++, y++)
        if (!solidAt(x, y, z) && pieceAtCell(x, y, z) < 0 && lavaAt(x, y, z) <= 0) break;
    Piece pc{};
    for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == SH_PILE) pc.def = (uint8_t)i;
    pc.x = x; pc.y = y; pc.z = z;
    // Two piles in one cell (died twice on the spot): merge into the old one.
    int old = pieceAtCell(x, y, z);
    int64_t k = chestKey(pc);
    if (old >= 0 && PIECES[pieces[old].def].shape == SH_PILE) k = chestKey(pieces[old]);
    else pieces.push_back(pc);
    auto& c = chests[k];
    c.insert(c.end(), all.begin(), all.end());
    msg("Everything you carried lies where you fell.", {1, 0.6f, 0.45f});
}

// ---------------- new worlds ----------------
static void setVoxRaw(int x, int y, int z, uint8_t t) {
    auto& col = g_vox[gridKey(x, z)];
    for (auto& e : col) if (e.first == y) { e.second = t; return; }
    col.push_back({y, t});
}
// A clay bank near the start: a low shore beside water within reach, else a pit by the spawn.
void potterySeedClay(v3 spawn) {  // (the camera faces north, -z, at yaw 0)
    int sx = vfloor(spawn.x), sz = vfloor(spawn.z);
    int bx = sx + 5, bz = sz, best = 1 << 30;
    static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int r = 3; r <= 64 && best == (1 << 30); r++)  // rings outward: the first ring with a shore has the nearest one
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++) {
                if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
                int x = sx + dx, z = sz + dz, top = surfaceTop(x, z);
                if (top * VOX < SEA_LEVEL || top * VOX > SEA_LEVEL + 4.0f) continue;  // just above the water line
                bool water = false;
                for (int k = 1; k <= 3 && !water; k++)
                    for (int q = 0; q < 4; q++)
                        if (surfaceTop(x + D[q][0] * k, z + D[q][1] * k) * VOX < SEA_LEVEL) water = true;
                if (!water) continue;
                int d = dx * dx + dz * dz;
                if (d < best) { best = d; bx = x; bz = z; }
            }
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            int x = bx + dx, z = bz + dz, top = surfaceTop(x, z);
            if (top * VOX < SEA_LEVEL - 2.0f) continue;  // under water already: leave the bed alone
            for (int d = 1; d <= 2; d++) setVoxRaw(x, top - d, z, B_CLAY);
        }
    logf("starter clay bank at %d,%d (%s)\n", bx, bz, best < (1 << 30) ? "shore" : "by the spawn");
    int dx = bx - sx, dz = bz - sz, dist = (int)std::sqrt((float)(dx * dx + dz * dz));
    const char* ns = dz < -dist / 3 ? "north" : dz > dist / 3 ? "south" : "";
    const char* ew = dx > dist / 3 ? "east" : dx < -dist / 3 ? "west" : "";
    char b[160];
    snprintf(b, sizeof b, "Grey clay shows in the bank about %d blocks %s%s of here.", dist, ns, ew);
    msg(b, {0.878f, 0.706f, 0.361f});
}
// What every new world starts with: a field notebook and some blank paper.
void potteryStarterKit() {
    int nb = newNotebookItem();
    if (packAdd(nb, 1)) dropItem(P.pos, nb, 1);
    if (int left = packAdd(IT_PAPER, 4)) dropItem(P.pos, IT_PAPER, left);
}
void potteryNewWorld(v3 spawn) {
    g_pot.clear();
    potteryClose();
    potterySeedClay(spawn);
    potteryStarterKit();
}
// -pottery: the quick-start fixture: the four stations and the materials for a few pots.
void potteryFixture() {
    for (int i = 0; i < PIECE_COUNT; i++)
        if (potteryStationShape(PIECES[i].shape)) packAdd(ID_PIECE + i, 1);
    packAdd(IT_CLAY, 8);
    packAdd(IT_WOOD, 6);
    packAdd(IT_PLANKS, 4);
    packAdd(IT_STICK, 4);
    msg("Pottery quick start: stations, clay and logs in your pack.", {0.878f, 0.706f, 0.361f});
}

// ---------------- save ----------------
void potterySave(FILE* f) { pot::save(f, g_pot); }
bool potteryLoad(FILE* f) { return pot::load(f, g_pot); }

// What the crosshair is on: a line under it for racks, kilns and pinned notes.
void potteryHint() {
    float t;
    v3 n;
    int pi = -1;
    if (!rayBoxes(eye, camF, REACH, t, n, &pi) || pi < 0) return;
    const Piece& pc = pieces[pi];
    int sh = PIECES[pc.def].shape;
    int64_t k = chestKey(pc);
    char b[160];
    b[0] = 0;
    if (sh == SH_RACK) {
        auto it = g_pot.racks.find(k);
        int w = 0, l = 0, d = 0;
        if (it != g_pot.racks.end())
            for (auto& s : it->second.s) { w += s.item == IT_POT_WET; l += s.item == IT_POT_LEATHER; d += s.item == IT_POT_DRY; }
        if (w + l + d == 0) snprintf(b, sizeof b, "Drying rack: empty (RMB holding a wet pot)");
        else snprintf(b, sizeof b, "Drying rack: %d wet, %d leather-hard, %d dry", w, l, d);
    } else if (sh == SH_KILN) {
        auto it = g_pot.kilns.find(k);
        if (it == g_pot.kilns.end() || it->second.phase == pot::IDLE) {
            int nware = 0;
            if (it != g_pot.kilns.end()) for (auto& s : it->second.ware) nware += s.item >= 0;
            snprintf(b, sizeof b, "Rough kiln: %d pot%s loaded, %d log%s (RMB)", nware, nware == 1 ? "" : "s",
                     it != g_pot.kilns.end() ? (int)it->second.fuel.count : 0, it != g_pot.kilns.end() && it->second.fuel.count == 1 ? "" : "s");
        } else if (it->second.phase == pot::FIRING)
            snprintf(b, sizeof b, "Rough kiln: firing %s, %d%%", it->second.mode == pot::HARD ? "hard" : "steady", (int)(100 * it->second.t / std::max(1.0f, it->second.tMax)));
        else snprintf(b, sizeof b, "Rough kiln: cooled, ready to unload (RMB)");
    } else if (sh == SH_POTBENCH) snprintf(b, sizeof b, "Potter's bench (RMB to shape pots)");
    else if (sh == SH_STUDY) snprintf(b, sizeof b, "Study table (RMB)");
    else if (sh == SH_PILE) snprintf(b, sizeof b, "Your dropped belongings (RMB)");
    else if (sh == SH_FRAME) {
        auto it = chests.find(k);
        if (it != chests.end() && !it->second.empty() && isDocItem(it->second[0].item)) snprintf(b, sizeof b, "%s (RMB to read)", docItemName(it->second[0].item));
    }
    if (b[0]) hudHint = b;
}

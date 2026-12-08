// Pottery in the world: the stations as blocks, using them, the water test, pinned documents, the
// dropped-belongings pile. The rules themselves are in pottery_core.cpp.
#include "bryce.h"
#include "content.h"
#include <algorithm>

pot::State g_pot;
std::unordered_map<int64_t, std::vector<Slot>> g_store;
std::unordered_map<int64_t, uint8_t> g_facing;
int g_screen = SCR_NONE;
int64_t g_openKey = -1;
BlockId g_openBlock = B_AIR;
int g_readDoc = -1;
int64_t g_readBoardKey = -1;

pot::Doc* docOfItem(int item) { return pot::docOf(g_pot.docs, item); }
std::string itemLabel(int item) {
    if (isDocItem(item)) {
        pot::Doc* d = docOfItem(item);
        return d ? pot::docName(*d) : TR("Torn paper");
    }
    return TR(itemName(item));  // (for showing: translated)
}

pot::Doc* carriedNotebook() {
    pot::Doc* d = docOfItem(heldItem());
    if (d && d->kind == pot::NOTEBOOK) return d;
    for (auto& s : PK.s) {
        d = docOfItem(s.item);
        if (d && d->kind == pot::NOTEBOOK) return d;
    }
    return nullptr;
}

dv3 blockCentre(int x, int y, int z) { return {x + 0.5, y + 0.5, z + 0.5}; }

// Is the verified method here? In the notebook you carry, or written down on site: a page or book on a
// pin board, or a notebook or copy lying on a study table, within reach of this spot.
const char* methodSourceAt(dv3 at) {
    pot::Doc* nb = carriedNotebook();
    if (nb && pot::docHasMethod(*nb)) return "your notebook";
    const char* found = nullptr;
    for (auto& kv : g_store) {
        int x, y, z;
        unpackKey(kv.first, x, y, z);
        BlockId b = W.get(x, y, z);
        if (b != B_PINBOARD && b != B_STUDY) continue;
        if (len(blockCentre(x, y, z) - at) > pot::T.copyRange) continue;
        for (auto& sl : kv.second) {
            pot::Doc* d = docOfItem(sl.item);
            if (!d || !pot::docHasMethod(*d)) continue;
            found = d->kind == pot::BOOK ? "the book here" : d->kind == pot::PAGE ? "the page pinned here" : "the notebook on the table";
            if (b == B_PINBOARD) return found;
        }
    }
    return found;
}

void stationGone(int x, int y, int z, BlockId b) {
    int64_t k = blockKey(x, y, z);
    dv3 c = blockCentre(x, y, z);
    if (isCampfire(b)) fireGone(k, c);
    if (isBed(b)) bedGone(x, y, z);
    if (isSmelter(b)) smelterGone(k, c);
    if (isContentBlock(b)) contentGone(k, x, y, z);
    if (b == B_BEACON) beaconGone(x, y, z);
    if (b == B_RACK) {
        auto it = g_pot.racks.find(k);
        if (it != g_pot.racks.end()) { giveOrDrop(pot::rackDismantle(it->second), c); g_pot.racks.erase(it); }
    } else if (b == B_KILN) {
        auto it = g_pot.kilns.find(k);
        if (it != g_pot.kilns.end()) {
            if (it->second.phase == pot::FIRING) say("You pull the kiln apart mid-firing: the ware comes out unfired.", false);
            giveOrDrop(pot::kilnDismantle(it->second), c);
            g_pot.kilns.erase(it);
        }
    }
    auto st = g_store.find(k);
    if (st != g_store.end()) { giveOrDrop(st->second, c); g_store.erase(st); }
    g_facing.erase(k);
    if (g_openKey == k) { g_openKey = -1; if (g_screen == SCR_STATION) g_screen = SCR_NONE; }
    if (g_readBoardKey == k) { g_readBoardKey = -1; if (g_screen == SCR_READ) g_screen = SCR_NONE; }
}

static void open(int64_t k, BlockId b) {
    g_openKey = k;
    g_openBlock = b;
    g_screen = SCR_STATION;
}

bool stationUse(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    if (!isStation(b)) return false;
    int64_t k = blockKey(x, y, z);
    int held = heldItem();
    if (isContentBlock(b)) return contentUse(x, y, z);  // (the tech tree's blocks: world_content.cpp)
    if (isCampfire(b)) { if (!fireUse(x, y, z)) { g_fires[k]; open(k, B_CAMPFIRE); } return true; }
    if (isBed(b)) { sleepInBed(x, y, z); return true; }
    if (isSmelter(b)) { if (!smelterUse(x, y, z)) open(k, B_SMELTER); return true; }
    if (b == B_ANVIL) { open(k, B_ANVIL); return true; }
    if (b == B_BEACON) {
        float r = beaconRange(x, y, z);
        if (r > 0) say("Nav tower: " + std::to_string(beaconRise(x, y, z)) + " blocks above the ground, reaching " + std::to_string((int)r) + " blocks.");
        else if (beaconRise(x, y, z) >= 12) say("The beacon is dark: it needs power.", false);
        else say("Too low to work: a beacon must stand at least 12 blocks above the ground.", false);
        return true;
    }
    if (b == B_RACK && pot::isGreenware(held)) {
        if (pot::rackPut(g_pot.racks[k], held)) takeHeld(1);
        else say("The rack is full.", false);
        return true;
    }
    if (b == B_KILN) {
        pot::Kiln& kl = g_pot.kilns[k];
        if (pot::isKilnFuel(held) && kl.phase != pot::FIRING && (kl.fuel.item < 0 || (kl.fuel.item == held && kl.fuel.count < stackMax(held)))) {
            kl.fuel = Slot{(int16_t)held, (int16_t)(kl.fuel.item < 0 ? 1 : kl.fuel.count + 1)};
            takeHeld(1);
            return true;
        }
        if (pot::kilnLoadable(held) && pot::kilnLoad(kl, held)) { takeHeld(1); return true; }
    }
    if (b == B_PINBOARD) {
        auto& s = g_store[k];
        if (s.empty()) s.resize(1);
        if (s[0].item < 0 && isDocItem(held) && docOfItem(held) && docOfItem(held)->kind != pot::NOTEBOOK) {
            s[0] = Slot{(int16_t)held, 1};
            takeHeld(1);
            say("Pinned. It counts at stations within " + std::to_string((int)pot::T.copyRange) + " blocks.");
            return true;
        }
        if (s[0].item >= 0) { g_readDoc = s[0].item; g_readBoardKey = k; g_screen = SCR_READ; return true; }
        say(isDocItem(held) ? "Notebooks stay with you: copy a page or bind a book to pin." : "Hold a page or a book to pin it here.", false);
        return true;
    }
    if (b == B_STUDY) { auto& s = g_store[k]; if (s.size() < pot::TABLE_SLOTS) s.resize(pot::TABLE_SLOTS); }
    if (b == B_PILE) { if (g_store[k].empty()) return true; }
    if (b == B_RACK) g_pot.racks[k];
    if (b == B_KILN && g_pot.kilns[k].phase == pot::DONE) resultsSeen();
    open(k, b);
    return true;
}

void pinboardTake() {
    auto it = g_store.find(g_readBoardKey);
    if (it == g_store.end() || it->second.empty() || it->second[0].item < 0) return;
    Slot& s = it->second[0];
    if (PK.add(s.item, 1) == 0) { s = Slot{}; g_screen = SCR_NONE; g_readBoardKey = -1; }
    else say("No room in your pack.", false);
}

void stationShiftClick(Slot& sl) {
    if (g_openKey < 0 || sl.item < 0) return;
    if (g_openBlock == B_CAMPFIRE) fireShiftClick(sl);
    else if (g_openBlock == B_SMELTER) smelterShiftClick(sl);
    else if (isContentBlock(g_openBlock)) contentShiftClick(sl);
    else if (g_openBlock == B_RACK) {
        auto& r = g_pot.racks[g_openKey];
        while (sl.count > 0 && pot::rackPut(r, sl.item)) sl.count--;
    } else if (g_openBlock == B_KILN) {
        auto& k = g_pot.kilns[g_openKey];
        if (pot::isKilnFuel(sl.item) && k.phase != pot::FIRING && (k.fuel.item < 0 || k.fuel.item == sl.item)) {
            int have = k.fuel.item < 0 ? 0 : k.fuel.count, n = std::min((int)sl.count, stackMax(sl.item) - have);
            if (n > 0) { k.fuel = Slot{sl.item, (int16_t)(have + n)}; sl.count = (int16_t)(sl.count - n); }
        } else {
            while (sl.count > 0 && pot::kilnLoad(k, sl.item)) sl.count--;
        }
    } else if (g_openBlock == B_STUDY || g_openBlock == B_PILE || isContainer(g_openBlock)) {
        auto& st = g_store[g_openKey];
        int left = addSlot(st.data(), (int)st.size(), sl);
        sl.count = (int16_t)left;
    }
    if (sl.count <= 0) sl = Slot{};
}

void stationShape(int n) {
    int x, y, z;
    unpackKey(g_openKey, x, y, z);
    pot::Result r = pot::shapePots(PK, n, methodSourceAt(blockCentre(x, y, z)) != nullptr);
    say(r.msg, r.ok);
}

void studyNow() {
    auto& t = g_store[g_openKey];
    if (t.size() < pot::TABLE_SLOTS) t.resize(pot::TABLE_SLOTS);
    pot::Result r = pot::study(t, g_pot, PK);
    say(r.msg, r.ok);
}
void copyEntry(int e) { pot::Result r = pot::copyToPage(g_store[g_openKey], g_pot, e, PK); say(r.msg, r.ok); }
void bindBook() { pot::Result r = pot::bindBook(g_store[g_openKey], g_pot, PK); say(r.msg, r.ok); }
void copyIntoNotebook() {
    pot::Doc* nb = carriedNotebook();
    pot::Doc* src = docOfItem(g_readDoc);
    if (!nb || !src) { say("Carry your field notebook to copy this into it.", false); return; }
    pot::Result r = pot::copyInto(*nb, *src);
    say(r.msg, r.ok);
}

// ---------------- the water test ----------------
bool potFill() {
    v3 d = g_fwd;
    for (float t = 0.3f; t < REACH; t += 0.2f) {
        dv3 q = g_eye + d * t;
        int x = (int)std::floor(q.x), y = (int)std::floor(q.y), z = (int)std::floor(q.z);
        BlockId b = W.get(x, y, z);
        if (solidBlock(b)) return false;
        if (!isWaterLike(b)) continue;
        if (!takeHeld(1)) return true;
        giveOrDrop(IT_POT_WATER, 1, PL.pos);
        pot::Result r = pot::waterTest(g_pot, carriedNotebook());
        say(r.msg, true);
        return true;
    }
    return false;
}
void potPour() {
    if (!takeHeld(1)) return;
    giveOrDrop(IT_POT, 1, PL.pos);
    say("You pour the water out.");
}

// ---------------- jobs ----------------
// Racks and kilns run wherever they are, loaded or not, while world time runs.
void updateStations(float dt) {
    for (auto& kv : g_pot.racks) {
        int x, y, z;
        unpackKey(kv.first, x, y, z);
        bool roofed = false;
        Chunk* c = W.chunk(fdiv(x, CS), fdiv(z, CS), false);
        if (c) {
            roofed = W.roofOver(x, y, z);  // anything solid overhead (slabs and stairs too)
            for (int yy = y + 1; yy <= y + 24 && !roofed; yy++) roofed = isLeaves(W.get(x, yy, z));  // or a canopy
        }
        pot::rackTick(kv.second, dt, g_rain > 0.3f && !roofed);
    }
    for (auto& kv : g_pot.kilns) {
        if (!pot::kilnTick(kv.second, dt, g_pot.trials)) continue;
        int x, y, z;
        unpackKey(kv.first, x, y, z);
        bool close = len(blockCentre(x, y, z) - PL.pos) < 30.0f;
        say(close ? "The kiln has cooled. Open it to see how the firing went." : "A kiln firing has finished (it waits for you to unload it).");
    }
    // The belongings pile goes away once it's empty.
    for (auto it = g_store.begin(); it != g_store.end();) {
        int x, y, z;
        unpackKey(it->first, x, y, z);
        bool empty = true;
        for (auto& s : it->second) if (s.item >= 0) empty = false;
        if (empty && it->first != g_openKey && W.get(x, y, z) == B_PILE) {
            W.set(x, y, z, B_AIR);
            it = g_store.erase(it);
        } else {
            ++it;
        }
    }
}
void resultsSeen() {
    pot::Result r = pot::noteResults(g_pot, carriedNotebook());
    if (!r.msg.empty()) say(r.msg, r.ok);
}

// ---------------- death ----------------
void deathPile(dv3 at) {
    std::vector<Slot> all;
    const int keep = surv::diffRules(g_surv.diff).keep;  // (v122: Easy keeps the hotbar and what you wear, Peaceful all)
    if (keep >= 2) { say("You keep everything you carried.", false); return; }
    for (int i = keep >= 1 ? HOTBAR : 0; i < PACK; i++) { Slot& s = PK.s[i]; if (s.item >= 0) { all.push_back(s); s = Slot{}; } }
    if (PK.cursor.item >= 0) { all.push_back(PK.cursor); PK.cursor = Slot{}; }
    if (keep < 1) for (auto& a : g_armor) if (a.item >= 0) { all.push_back(a); a = Slot{}; }  // (what you wore, too)
    {   // (v121) and what was in your bags
        auto bag = g_store.find(BAG_STORE_KEY);
        if (bag != g_store.end()) { for (auto& s : bag->second) if (s.item >= 0) all.push_back(s); g_store.erase(bag); }
    }
    if (all.empty()) return;
    int x = (int)std::floor(at.x), y = (int)std::floor(at.y + 0.2f), z = (int)std::floor(at.z);
    for (int k = 0; k < 20; k++, y++) {
        BlockId b = W.get(x, y, z);
        if (b == B_PILE || b == B_AIR || isCover(b) || b == B_WATER) break;
    }
    int64_t k = blockKey(x, y, z);
    if (W.get(x, y, z) != B_PILE) W.set(x, y, z, B_PILE);
    auto& c = g_store[k];
    c.insert(c.end(), all.begin(), all.end());
    if (keep >= 1) say("Your pack lies where you fell; you kept your hotbar and what you wore.", false);
    else say("Everything you carried lies where you fell.", false);
}

// ---------------- hints ----------------
void stationHint(int x, int y, int z, BlockId b) {
    int64_t k = blockKey(x, y, z);
    char s[200];
    s[0] = 0;
    if (isContentBlock(b)) { g_hint = contentHint(x, y, z); return; }
    if (b == B_RACK) {
        auto it = g_pot.racks.find(k);
        int w = 0, l = 0, d = 0;
        if (it != g_pot.racks.end())
            for (auto& q : it->second.s) { w += q.item == IT_POT_WET; l += q.item == IT_POT_LEATHER; d += q.item == IT_POT_DRY; }
        if (w + l + d == 0) snprintf(s, sizeof s, "Drying rack: empty (right-click holding a wet pot)");
        else snprintf(s, sizeof s, "Drying rack: %d wet, %d leather-hard, %d dry", w, l, d);
    } else if (b == B_KILN) {
        auto it = g_pot.kilns.find(k);
        if (it == g_pot.kilns.end() || it->second.phase == pot::IDLE) {
            int n = 0, f = 0;
            if (it != g_pot.kilns.end()) { for (auto& q : it->second.ware) n += q.item >= 0; f = std::max(0, (int)it->second.fuel.count); }
            snprintf(s, sizeof s, "Rough kiln: %d pot%s, %d log%s (right-click)", n, n == 1 ? "" : "s", f, f == 1 ? "" : "s");
        } else if (it->second.phase == pot::FIRING) {
            snprintf(s, sizeof s, "Rough kiln: firing %s, %d%%", it->second.mode == pot::HARD ? "hard" : "steady", (int)(100 * it->second.t / std::max(1.0f, it->second.tMax)));
        } else {
            snprintf(s, sizeof s, "Rough kiln: cooled, ready to unload (right-click)");
        }
    } else if (isSmelter(b)) {
        const char* st = smelterStatus(k);
        snprintf(s, sizeof s, "Smelter: %s (right-click%s)", b == B_SMELTER_LIT ? (st ? st : "smelting") : "cold", b == B_SMELTER_LIT ? "" : "; flint lights it");
    } else if (b == B_BEACON) {
        float r = beaconRange(x, y, z);
        if (r > 0) snprintf(s, sizeof s, "Radio nav beacon: %d above the ground, reaches %d blocks", beaconRise(x, y, z), (int)r);
        else if (beaconRise(x, y, z) >= 12) snprintf(s, sizeof s, "Radio nav beacon: dark (needs power)");
        else snprintf(s, sizeof s, "Radio nav beacon: too low (needs 12+ blocks above the ground)");
    } else if (b == B_ANVIL) {
        snprintf(s, sizeof s, "Stone anvil: right-click to shape metal (needs a hammer in your pack)");
    } else if (isBed(b)) {
        bool mine = g_hasBed && g_bedPos[0] == x && g_bedPos[1] == y && g_bedPos[2] == z;
        snprintf(s, sizeof s, "%s: right-click to sleep%s", b == B_BED ? "Bed" : "Bedroll", mine ? " (you wake here)" : "");
    } else if (isCampfire(b)) {
        auto it = g_fires.find(k);
        int fuel = it == g_fires.end() || it->second.fuel.item < 0 ? 0 : it->second.fuel.count;
        int cooking = 0;
        if (it != g_fires.end()) for (auto& l : it->second.lane) cooking += l.item >= 0 ? l.count : 0;
        if (b == B_CAMPFIRE_LIT) snprintf(s, sizeof s, "Campfire: burning, %d fuel left, %d cooking (right-click)", fuel, cooking);
        else snprintf(s, sizeof s, "Campfire: cold, %d fuel (right-click with flint to light; with sticks to feed)", fuel);
    } else if (b == B_POTBENCH) snprintf(s, sizeof s, "Potter's bench (right-click to shape pots)");
    else if (b == B_STUDY) snprintf(s, sizeof s, "Study table (right-click)");
    else if (b == B_PILE) snprintf(s, sizeof s, "Your dropped belongings (right-click)");
    else if (b == B_PINBOARD) {
        auto it = g_store.find(k);
        if (it != g_store.end() && !it->second.empty() && it->second[0].item >= 0) snprintf(s, sizeof s, "%s (right-click to read)", itemLabel(it->second[0].item).c_str());
        else snprintf(s, sizeof s, "Pin board (right-click holding a page or book)");
    }
    if (s[0]) g_hint = s;
}

// The campfire: sticks and stones, lit with flint, fed sticks or logs; light and warmth; it cooks what is laid on it
// (meat, fish, grubs, roots, beans, grain, mushrooms, a pot of water to boil) and makes stew. It goes out when the
// fuel runs out, or in heavy rain without cover. Cooking is done on the fire itself (right-click it).
#include "bryce.h"
#include "content.h"
#include <algorithm>
#include <cmath>

std::unordered_map<int64_t, Fire> g_fires;

// What a fuel is worth (seconds of burning), 0: not fuel.
float fireFuel(int item) {
    if (item == IT_STICK) return 40;
    if (isLogItem(item) || itemBlockId(item) == B_SPRUCE_LOG || (itemBlockId(item) >= B_LOGS_FIRST && itemBlockId(item) <= B_LOGS_LAST) ||
        (itemBlockId(item) >= B_LOGS2_FIRST && itemBlockId(item) <= B_LOGS2_LAST)) return 240;
    if (item == IT_PLANKS) return 90;
    if (item == IT_FAT || item == IT_BLUBBER) return 60;
    if (item == IT_FIBER || item == IT_REED) return 8;
    return 0;
}
// What the fire makes of something laid on it (-1: nothing), and how long it takes.
int cookedOf(int item) {
    switch (item) {
    case IT_RAW_MEAT: return IT_COOKED_MEAT;
    case IT_WHITE_MEAT: case IT_DARK_MEAT: return IT_COOKED_FOWL;
    case IT_ORGAN_MEAT: return IT_COOKED_ORGAN;
    case IT_RAW_FISH: return IT_COOKED_FISH;
    case IT_GRUB: return IT_ROAST_GRUBS;
    case blockItem(B_WILD_POTATO): case blockItem(B_WILD_CARROT): case blockItem(B_WILD_SQUASH): return IT_ROAST_ROOTS;
    case blockItem(B_WILD_BEANS): return IT_COOKED_BEANS;
    case blockItem(B_WILD_WHEAT): case blockItem(B_WILD_BARLEY): case blockItem(B_WILD_RICE): case blockItem(B_WILD_MAIZE): return IT_PARCHED_GRAIN;
    case blockItem(B_BUTTON_MUSHROOM): case blockItem(B_FIELD_MUSHROOM): case blockItem(B_MOREL): case blockItem(B_CHANTERELLE):
    case blockItem(B_PORCINI): case blockItem(B_OYSTER_MUSHROOM): case blockItem(B_INKCAP): case blockItem(B_PUFFBALL): return IT_COOKED_MUSHROOMS;
    case IT_POT_WATER: return IT_POT_BOILED;
    case IT_FLOUR: return IT_BREAD;  // (phase 8)
    }
    return contentCampfireOut(item, nullptr);  // (the tech tree's: content.h)
}
float cookTime(int item) {
    float s;
    if (contentCampfireOut(item, &s) >= 0) return s;
    return item == IT_POT_WATER ? 30.0f : 15.0f;
}

static bool fireLoaded(int64_t k, int& x, int& y, int& z) {
    unpackKey(k, x, y, z);
    return W.chunk(fdiv(x, CS), fdiv(z, CS), false) != nullptr;
}
static void setLit(int x, int y, int z, bool lit) {
    W.set(x, y, z, lit ? B_CAMPFIRE_LIT : B_CAMPFIRE);
}

bool fireLight(int64_t k) {
    int x, y, z;
    if (!fireLoaded(k, x, y, z)) return false;
    Fire& f = g_fires[k];
    if (W.get(x, y, z) == B_CAMPFIRE_LIT) return true;
    if (f.burn <= 0) {
        if (f.fuel.item < 0 || f.fuel.count <= 0) { say("The fire needs fuel first: sticks or logs.", false); return false; }
        f.burn = fireFuel(f.fuel.item);
        if (--f.fuel.count <= 0) f.fuel = Slot{};
    }
    extern float g_rain;
    if (g_rain > 0.6f && !W.roofOver(x, y, z)) { say("The rain puts out your sparks. Build it under cover.", false); return false; }
    setLit(x, y, z, true);
    sndAt(SND_FIRE_LIGHT, blockCentre(x, y, z), 0.8f, 1.0f);
    say("You strike flint and the tinder catches. The fire is lit.");
    return true;
}

void updateFires(float dt) {
    extern float g_rain;
    static AwayClock away;  // (v122: a fire far away kept burning and cooking)
    for (auto& kv : g_fires) {
        int x, y, z;
        if (!fireLoaded(kv.first, x, y, z)) continue;
        Fire& f = kv.second;
        float left = dt + away.take(kv.first, dt);
        while (left > 0) {
        float dt = std::min(left, 2.0f);
        left -= dt;
        bool lit = W.get(x, y, z) == B_CAMPFIRE_LIT;
        if (!lit) break;
        // heavy rain on an open fire puts it out
        if (g_rain > 0.6f && !W.roofOver(x, y, z)) {
            f.rainT += dt;
            if (f.rainT > 20) { setLit(x, y, z, false); f.rainT = 0; sndAt(SND_FIRE_OUT, blockCentre(x, y, z), 0.7f); if (len(blockCentre(x, y, z) - PL.pos) < 24) say("The rain has put the campfire out.", false); break; }
        } else f.rainT = 0;
        f.burn -= dt;
        if (f.burn <= 0) {
            if (f.fuel.item >= 0 && f.fuel.count > 0) { f.burn += fireFuel(f.fuel.item); if (--f.fuel.count <= 0) f.fuel = Slot{}; }
            else { f.burn = 0; setLit(x, y, z, false); if (len(blockCentre(x, y, z) - PL.pos) < 24) say("The campfire has burned out.", false); break; }
        }
        for (int i = 0; i < FIRE_LANES; i++) {
            Slot& in = f.lane[i];
            Slot& out = f.out[i];
            int c = in.item >= 0 ? cookedOf(in.item) : -1;
            if (c < 0 || in.count <= 0) { f.prog[i] = 0; continue; }
            if (out.item >= 0 && (out.item != c || out.count >= stackMax(c))) continue;  // (take the cooked food off)
            f.prog[i] += dt / cookTime(in.item);
            if (f.prog[i] >= 1) {
                f.prog[i] = 0;
                if (--in.count <= 0) in = Slot{};
                out = Slot{(int16_t)c, (int16_t)(out.item < 0 ? 1 : out.count + 1)};
            }
        }
        }
    }
}

// Stew on the fire: a pot of water, meat or fish (raw or cooked), and roots, greens or mushrooms.
static bool stewPart(int item, int kind) {
    if (kind == 0) return item == IT_RAW_MEAT || item == IT_WHITE_MEAT || item == IT_DARK_MEAT || item == IT_ORGAN_MEAT || item == IT_RAW_FISH ||
                          item == IT_COOKED_MEAT || item == IT_COOKED_FOWL || item == IT_COOKED_ORGAN || item == IT_COOKED_FISH;
    return item == blockItem(B_WILD_POTATO) || item == blockItem(B_WILD_CARROT) || item == blockItem(B_WILD_SQUASH) || item == blockItem(B_WILD_BEANS) ||
           item == IT_ROAST_ROOTS || item == IT_COOKED_BEANS || item == IT_BERRIES || item == IT_COOKED_MUSHROOMS ||
           (cookedOf(item) == IT_COOKED_MUSHROOMS);
}
const char* stewBlocked(int64_t k) {
    int x, y, z;
    unpackKey(k, x, y, z);
    if (W.get(x, y, z) != B_CAMPFIRE_LIT) return "Light the fire first";
    if (PK.count(IT_POT_WATER) < 1) return "Needs a pot of water";
    bool meat = false, veg = false;
    for (auto& s : PK.s) { if (s.item >= 0 && stewPart(s.item, 0)) meat = true; if (s.item >= 0 && stewPart(s.item, 1)) veg = true; }
    if (!meat) return "Needs meat or fish";
    if (!veg) return "Needs roots, beans, greens or mushrooms";
    return nullptr;
}
void makeStew(int64_t k) {
    if (stewBlocked(k)) return;
    PK.remove(IT_POT_WATER, 1);
    for (int kind = 0; kind < 2; kind++)
        for (auto& s : PK.s) if (s.item >= 0 && stewPart(s.item, kind)) { PK.remove(s.item, 1); break; }
    giveOrDrop(IT_STEW, 1, PL.pos);
    say("You simmer a pot of stew: a meal and a drink in one.");
}

bool fireUse(int x, int y, int z) {
    int64_t k = blockKey(x, y, z);
    Fire& f = g_fires[k];
    int held = heldItem();
    bool lit = W.get(x, y, z) == B_CAMPFIRE_LIT;
    if ((held == IT_FLINT || contentHasTag(held, "firestarter")) && !lit) { fireLight(k); if (contentHasTag(held, "match")) takeHeld(1); return true; }  // (a match is used up)
    if (held >= 0 && fireFuel(held) > 0 && cookedOf(held) < 0 && (f.fuel.item < 0 || (f.fuel.item == held && f.fuel.count < stackMax(held)))) {
        f.fuel = Slot{(int16_t)held, (int16_t)(f.fuel.item < 0 ? 1 : f.fuel.count + 1)};
        takeHeld(1);
        return true;
    }
    if (held >= 0 && cookedOf(held) >= 0)
        for (int i = 0; i < FIRE_LANES; i++)
            if (f.lane[i].item < 0 || (f.lane[i].item == held && f.lane[i].count < stackMax(held))) {
                f.lane[i] = Slot{(int16_t)held, (int16_t)(f.lane[i].item < 0 ? 1 : f.lane[i].count + 1)};
                takeHeld(1);
                if (!lit) say("Laid on the fire. Light it with flint to cook.", false);
                return true;
            }
    return false;  // (the screen opens)
}
void fireGone(int64_t k, dv3 c) {
    auto it = g_fires.find(k);
    if (it == g_fires.end()) return;
    Fire& f = it->second;
    std::vector<Slot> v{f.fuel};
    for (int i = 0; i < FIRE_LANES; i++) { v.push_back(f.lane[i]); v.push_back(f.out[i]); }
    for (auto& s : v) if (s.item >= 0 && s.count > 0) giveOrDrop(s.item, s.count, c);
    g_fires.erase(it);
}
void fireShiftClick(Slot& sl) {
    Fire& f = g_fires[g_openKey];
    if (fireFuel(sl.item) > 0 && cookedOf(sl.item) < 0) {
        if (f.fuel.item < 0 || f.fuel.item == sl.item) {
            int have = f.fuel.item < 0 ? 0 : f.fuel.count, n = std::min((int)sl.count, stackMax(sl.item) - have);
            if (n > 0) { f.fuel = Slot{sl.item, (int16_t)(have + n)}; sl.count = (int16_t)(sl.count - n); }
        }
    } else if (cookedOf(sl.item) >= 0) {
        for (int i = 0; i < FIRE_LANES && sl.count > 0; i++)
            if (f.lane[i].item < 0 || f.lane[i].item == sl.item) {
                int have = f.lane[i].item < 0 ? 0 : f.lane[i].count, n = std::min((int)sl.count, stackMax(sl.item) - have);
                if (n > 0) { f.lane[i] = Slot{sl.item, (int16_t)(have + n)}; sl.count = (int16_t)(sl.count - n); }
            }
    }
    if (sl.count <= 0) sl = Slot{};
}

// Saving (save.cpp)
template <class T> static void put(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool get(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }
void firesSave(FILE* f) {
    put(f, (uint32_t)g_fires.size());
    for (auto& kv : g_fires) {
        put(f, kv.first); put(f, kv.second.burn); put(f, kv.second.fuel);
        for (int i = 0; i < FIRE_LANES; i++) { put(f, kv.second.lane[i]); put(f, kv.second.out[i]); put(f, kv.second.prog[i]); }
    }
}
bool firesLoad(FILE* f) {
    g_fires.clear();
    uint32_t n = 0;
    if (!get(f, n) || n > 1000000) return false;
    for (uint32_t i = 0; i < n; i++) {
        int64_t k; Fire fi;
        bool ok = get(f, k) && get(f, fi.burn) && get(f, fi.fuel);
        for (int j = 0; ok && j < FIRE_LANES; j++) ok = get(f, fi.lane[j]) && get(f, fi.out[j]) && get(f, fi.prog[j]);
        if (!ok) return false;
        g_fires[k] = fi;
    }
    return true;
}

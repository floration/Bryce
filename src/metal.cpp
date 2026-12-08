// Metal (v84): the smelter turns ore into ingots and logs into charcoal; the anvil shapes ingots into metal tools
// and mends worn ones. Both are worked on the block itself (right-click it), never from the pack.
//   Smelter: a fuel slot, two input slots and an output. Lit with flint. Wood only chars logs into charcoal;
//   charcoal or coal burns hot enough to smelt ore. 3 copper ingots + 1 tin ingot in the two inputs alloy to 4 bronze.
//   Anvil: needs a hammer in your pack. Iron comes out of the smelter as a bloom and is hammered into iron here.
#include "bryce.h"
#include "content.h"
#include "content_b2.h"
#include <algorithm>
#include <cmath>

std::unordered_map<int64_t, Smelter> g_smelters;

// Fuel: seconds of burning, and whether it burns hot enough to smelt.
float smeltFuel(int item, bool* hot) {
    float t = 0;
    bool h = false;
    if (item == IT_CHARCOAL) { t = 60; h = true; }
    else if (item == B_COAL_ORE || item == blockItem(B_ANTHRACITE)) { t = 90; h = true; }
    else if (item == blockItem(B_LIGNITE)) { t = 50; h = true; }
    else if (isLogItem(item) || item == ANY_LOG) t = 40;
    else if (item == IT_PLANKS) t = 15;
    else if (item == IT_STICK) t = 6;
    else if (itemBlock(item) != B_AIR && isLog(itemBlock(item))) t = 40;
    if (hot) *hot = h;
    return t;
}
// What an input becomes (-1 nothing), and whether it needs a hot fire.
int smeltsTo(int item, bool* needHot) {
    bool hot = true;
    int out = -1;
    switch (item) {
    case B_COPPER_ORE: case B_NATIVE_COPPER: case B_MALACHITE: out = IT_COPPER_INGOT; break;
    case B_TIN_ORE: case B_TIN_GRAVEL: out = IT_TIN_INGOT; break;
    case B_IRON_ORE: case B_BOG_IRON: case B_MAGNETITE: out = IT_IRON_BLOOM; break;  // (laterite: nickel, content_b6)
    case B_GALENA: out = IT_LEAD_INGOT; break;
    case B_SILVER_ORE: out = IT_SILVER_INGOT; break;
    case B_GOLD_ORE: case B_GOLD_GRAVEL: out = IT_GOLD_INGOT; break;
    default:
        if (isLogItem(item) || (itemBlock(item) != B_AIR && isLog(itemBlock(item)))) { out = IT_CHARCOAL; hot = false; }
        else out = contentSmeltOut(item, &hot);  // (the tech tree's: content.h)
        break;
    }
    if (needHot) *needHot = hot;
    return out;
}
static bool loaded(int64_t k, int& x, int& y, int& z) {
    unpackKey(k, x, y, z);
    return W.chunk(fdiv(x, CS), fdiv(z, CS), false) != nullptr;
}
static void take(Slot& s, int n) { s.count = (int16_t)(s.count - n); if (s.count <= 0) s = Slot{}; }
static bool fits(const Slot& out, int item, int n) { return out.item < 0 || (out.item == item && out.count + n <= stackMax(item)); }
static void put(Slot& out, int item, int n) { out = Slot{(int16_t)item, (int16_t)(out.item < 0 ? n : out.count + n)}; }

// The job the smelter would do now: 1 alloy, 2 a single input (slot in *which), 0 nothing.
static int job(const Smelter& s, int& which, int& out, float& time, bool& needHot) {
    for (int a = 0; a < 2; a++) {
        const Slot &cu = s.in[a], &sn = s.in[1 - a];
        if (cu.item == IT_COPPER_INGOT && cu.count >= 3 && sn.item == IT_TIN_INGOT && sn.count >= 1) { which = a; out = IT_BRONZE_INGOT; time = 30; needHot = true; return 1; }
    }
    for (int i = 0; i < 2; i++) {
        if (s.in[i].item < 0) continue;
        int o = smeltsTo(s.in[i].item, &needHot);
        if (o < 0) continue;
        which = i; out = o; time = o == IT_CHARCOAL ? 20.0f : 25.0f;
        return 2;
    }
    return 0;
}
const char* smelterStatus(int64_t k) {
    auto it = g_smelters.find(k);
    if (it == g_smelters.end()) return "Put ore or logs in and fuel it.";
    const Smelter& s = it->second;
    int which, out; float time; bool needHot;
    int j = job(s, which, out, time, needHot);
    if (!j) return s.in[0].item >= 0 || s.in[1].item >= 0 ? "That won't smelt. Ore, logs, or 3 copper + 1 tin for bronze." : "Put ore or logs in and fuel it.";
    if (needHot && s.burn > 0 && !s.hot) return "A wood fire isn't hot enough to smelt: burn charcoal or coal.";
    if (!fits(s.out, out, j == 1 ? 4 : 1)) return "Take the ingots out first.";
    return nullptr;
}

bool smelterLight(int64_t k) {
    int x, y, z;
    if (!loaded(k, x, y, z)) return false;
    Smelter& s = g_smelters[k];
    if (W.get(x, y, z) == B_SMELTER_LIT) return true;
    if (s.burn <= 0) {
        bool hot = false;
        float t = s.fuel.item >= 0 ? smeltFuel(s.fuel.item, &hot) : 0;
        if (t <= 0) { say("The smelter needs fuel: charcoal or coal to smelt, wood to make charcoal.", false); return false; }
        s.burn = t; s.hot = hot;
        take(s.fuel, 1);
    }
    W.set(x, y, z, B_SMELTER_LIT);
    sndAt(SND_FIRE_LIGHT, blockCentre(x, y, z), 0.9f, 0.8f);
    say(s.hot ? "The charcoal catches and the smelter roars." : "The wood catches. It burns too cool to smelt, but it will char logs.");
    return true;
}

void updateSmelters(float dt) {
    static AwayClock away;  // (v122: a smelter far away kept working)
    for (auto& kv : g_smelters) {
        int x, y, z;
        if (!loaded(kv.first, x, y, z)) continue;
        Smelter& s = kv.second;
        float left = dt + away.take(kv.first, dt);
        while (left > 0) {
        float dt = std::min(left, 2.0f);
        left -= dt;
        if (W.get(x, y, z) != B_SMELTER_LIT) break;
        s.burn -= dt;
        if (s.burn <= 0) {
            bool hot = false;
            float t = s.fuel.item >= 0 ? smeltFuel(s.fuel.item, &hot) : 0;
            if (t > 0) { s.burn += t; s.hot = hot; take(s.fuel, 1); }
            else { s.burn = 0; s.prog = 0; W.set(x, y, z, B_SMELTER); if (len(blockCentre(x, y, z) - PL.pos) < 24) say("The smelter has burned out.", false); break; }
        }
        int which, out; float time; bool needHot;
        int j = job(s, which, out, time, needHot);
        int n = j == 1 ? 4 : 1;
        if (!j || (needHot && !s.hot) || !fits(s.out, out, n)) { s.prog = 0; break; }
        s.prog += dt / time;
        if (s.prog >= 1) {
            s.prog = 0;
            if (j == 1) { take(s.in[which], 3); take(s.in[1 - which], 1); }
            else take(s.in[which], 1);
            put(s.out, out, n);
        }
        }
    }
}

bool smelterUse(int x, int y, int z) {
    int64_t k = blockKey(x, y, z);
    g_smelters[k];
    int held = heldItem();
    if (held == IT_FLINT && W.get(x, y, z) != B_SMELTER_LIT) { smelterLight(k); return true; }
    return false;  // (its screen opens)
}
void smelterGone(int64_t k, dv3 c) {
    auto it = g_smelters.find(k);
    if (it == g_smelters.end()) return;
    for (Slot* p : {&it->second.fuel, &it->second.in[0], &it->second.in[1], &it->second.out})
        if (p->item >= 0 && p->count > 0) giveOrDrop(p->item, p->count, c);
    g_smelters.erase(it);
}
static void moveInto(Slot& dst, Slot& sl) {
    if (dst.item >= 0 && dst.item != sl.item) return;
    int have = dst.item < 0 ? 0 : dst.count, n = std::min((int)sl.count, stackMax(sl.item) - have);
    if (n > 0) { dst = Slot{sl.item, (int16_t)(have + n)}; sl.count = (int16_t)(sl.count - n); }
}
void smelterShiftClick(Slot& sl) {
    Smelter& s = g_smelters[g_openKey];
    bool hot;
    if (smeltsTo(sl.item, nullptr) >= 0 || sl.item == IT_COPPER_INGOT || sl.item == IT_TIN_INGOT) {
        if (s.in[0].item < 0 || s.in[0].item == sl.item) moveInto(s.in[0], sl);
        if (sl.count > 0) moveInto(s.in[1], sl);
    } else if (smeltFuel(sl.item, &hot) > 0) moveInto(s.fuel, sl);
    if (sl.count <= 0) sl = Slot{};
}

// ---------------- the anvil ----------------
const AnvilRecipe ANVIL[] = {
    {"Iron (hammer the bloom)", IT_IRON_INGOT, IT_IRON_BLOOM, 1, 0},
    {"Copper knife", IT_COPPER_KNIFE, IT_COPPER_INGOT, 1, 1}, {"Copper axe", IT_COPPER_AXE, IT_COPPER_INGOT, 2, 2},
    {"Copper pick", IT_COPPER_PICK, IT_COPPER_INGOT, 3, 2}, {"Copper shovel", IT_COPPER_SHOVEL, IT_COPPER_INGOT, 1, 2},
    {"Bronze knife", IT_BRONZE_KNIFE, IT_BRONZE_INGOT, 1, 1}, {"Bronze axe", IT_BRONZE_AXE, IT_BRONZE_INGOT, 2, 2},
    {"Bronze pick", IT_BRONZE_PICK, IT_BRONZE_INGOT, 3, 2}, {"Bronze shovel", IT_BRONZE_SHOVEL, IT_BRONZE_INGOT, 1, 2},
    {"Iron knife", IT_IRON_KNIFE, IT_IRON_INGOT, 1, 1}, {"Iron axe", IT_IRON_AXE, IT_IRON_INGOT, 2, 2},
    {"Iron pick", IT_IRON_PICK, IT_IRON_INGOT, 3, 2}, {"Iron shovel", IT_IRON_SHOVEL, IT_IRON_INGOT, 1, 2},
    {"Copper hoe", IT_COPPER_HOE, IT_COPPER_INGOT, 2, 2}, {"Bronze hoe", IT_BRONZE_HOE, IT_BRONZE_INGOT, 2, 2},
    {"Iron hoe", IT_IRON_HOE, IT_IRON_INGOT, 2, 2},
    {"Shears", IT_SHEARS, IT_COPPER_INGOT, 2, 0}, {"Chisel", IT_CHISEL, IT_COPPER_INGOT, 1, 1}, {"Saw", IT_SAW, IT_COPPER_INGOT, 2, 1},
    {"Pocket watch", IT_WATCH, IT_BRONZE_INGOT, 2, 0}, {"Thermometer", IT_THERMOMETER, IT_SILVER_INGOT, 1, 0},
    // (v85: weapons and metal armour)
    {"Copper spear", IT_COPPER_SPEAR, IT_COPPER_INGOT, 2, 2}, {"Bronze spear", IT_BRONZE_SPEAR, IT_BRONZE_INGOT, 2, 2},
    {"Bronze sword", IT_BRONZE_SWORD, IT_BRONZE_INGOT, 3, 1}, {"Iron sword", IT_IRON_SWORD, IT_IRON_INGOT, 3, 1},
    {"Bronze helm", armorItem(3, 0), IT_BRONZE_INGOT, 3, 0}, {"Bronze cuirass", armorItem(3, 1), IT_BRONZE_INGOT, 6, 0},
    {"Bronze greaves", armorItem(3, 2), IT_BRONZE_INGOT, 5, 0}, {"Bronze boots", armorItem(3, 3), IT_BRONZE_INGOT, 2, 0},
    {"Iron helm", armorItem(4, 0), IT_IRON_INGOT, 3, 0}, {"Iron cuirass", armorItem(4, 1), IT_IRON_INGOT, 6, 0},
    {"Iron greaves", armorItem(4, 2), IT_IRON_INGOT, 5, 0}, {"Iron boots", armorItem(4, 3), IT_IRON_INGOT, 2, 0},
};
const int ANVIL_COUNT = sizeof(ANVIL) / sizeof(*ANVIL);
static Slot* packHammer() {
    for (auto& s : PK.s) if (toolKind(s.item) == TOOL_HAMMER) return &s;
    return nullptr;
}
const char* anvilBlocked(int i) {
    const AnvilRecipe& r = ANVIL[i];
    if (!packHammer()) return "Needs a hammer in your pack";
    if (PK.count(r.metal) < r.metalN) return "Not enough metal";
    if (PK.count(IT_STICK) < r.sticks) return "Needs sticks for the handle";
    if (PK.room(r.out) < 1) return "No room in your pack";
    return nullptr;
}
static void useHammer() {
    Slot* h = packHammer();
    if (!h) return;
    h->wear = (uint16_t)(h->wear + 1);
    if (h->wear >= toolLife(h->item)) { say(TRF("Your %s breaks.", TR(itemName(h->item))), false); *h = Slot{}; }
}
void anvilMake(int i) {
    if (anvilBlocked(i)) return;
    const AnvilRecipe& r = ANVIL[i];
    PK.remove(r.metal, r.metalN);
    if (r.sticks) PK.remove(IT_STICK, r.sticks);
    giveOrDrop(r.out, 1, PL.pos);
    useHammer();
    sndPlay(SND_ANVIL, 0.7f, 0.95f + 0.1f * sndRand());
    sndPlay(SND_ANVIL, 0.5f, 1.0f, 0, 0.32f);
    say(toolLife(r.out) > 0 || isArmorItem(r.out) ? TRF("You hammer out a %s.", TR(itemName(r.out))) : TRF("You hammer out %s.", TR(itemName(r.out))));
}
int metalOfTool(int item) {
    switch (item) {
    case IT_COPPER_SPEAR: return IT_COPPER_INGOT;
    case IT_BRONZE_SPEAR: case IT_BRONZE_SWORD: return IT_BRONZE_INGOT;
    case IT_IRON_SWORD: return IT_IRON_INGOT;
    case IT_FLINT_SPEAR: case IT_BOW: return -1;
    }
    if (isContentItem(item)) return b2MendMetal(item);  // (the tech tree's tools and weapons: content_b2.cpp)
    switch (toolTier(item)) { case 2: return IT_COPPER_INGOT; case 3: return IT_BRONZE_INGOT; case 4: return IT_IRON_INGOT; default: return -1; }
}
const char* repairBlocked(const Slot& s) {
    if (toolLife(s.item) <= 0) return "Hold a metal tool or weapon to mend it";
    if (metalOfTool(s.item) < 0) return "Only metal can be mended: make a new one";
    if (!s.wear) return "It isn't worn";
    if (!packHammer()) return "Needs a hammer in your pack";
    if (PK.count(metalOfTool(s.item)) < 1) return "Needs an ingot of its metal";
    return nullptr;
}
void repairHeld() {
    Slot& s = PK.s[PL.sel];
    if (repairBlocked(s)) return;
    PK.remove(metalOfTool(s.item), 1);
    s.wear = 0;
    useHammer();
    sndPlay(SND_ANVIL, 0.6f, 1.08f);
    say(TRF("You mend the %s: good as new.", TR(itemName(s.item))));
}

// Saving (save.cpp, after the bed)
template <class T> static void putv(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool getv(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }
void smeltersSave(FILE* f) {
    putv(f, (uint32_t)g_smelters.size());
    for (auto& kv : g_smelters) {
        const Smelter& s = kv.second;
        putv(f, kv.first); putv(f, s.burn); putv(f, (uint8_t)s.hot); putv(f, s.prog); putv(f, s.fuel); putv(f, s.in[0]); putv(f, s.in[1]); putv(f, s.out);
    }
}
bool smeltersLoad(FILE* f) {
    g_smelters.clear();
    uint32_t n = 0;
    if (!getv(f, n) || n > 1000000) return false;
    for (uint32_t i = 0; i < n; i++) {
        int64_t k; Smelter s; uint8_t hot = 0;
        if (!(getv(f, k) && getv(f, s.burn) && getv(f, hot) && getv(f, s.prog) && getv(f, s.fuel) && getv(f, s.in[0]) && getv(f, s.in[1]) && getv(f, s.out))) return false;
        s.hot = hot != 0;
        g_smelters[k] = s;
    }
    return true;
}

// Headless tests for tech tree chunk B2 (src/content_b2.cpp): ids, recipes, stations, medicine, tiers, weapons.
#include "content.h"
#include "content_b2.h"
#include "recipes.h"
#include <cstdio>
#include <cstring>
#include <set>

static int g_pass = 0, g_fail = 0;
#define CHECK(c) do { if (c) g_pass++; else { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int recipeFor(int out, int at = -999) {
    const auto& R = contentRecipes();
    for (int i = 0; i < (int)R.size(); i++) if (R[i].out == out && (at == -999 || R[i].at == at)) return i;
    return -1;
}
static const CStation* stationOf(int item) { const CItem* c = contentItem(item); return c ? contentStationAt(c->block) : nullptr; }

int main() {
    contentInit();
    // nothing of b2 is out of range, duplicated or broken
    for (auto& u : contentUnresolved())
        if (u.rfind("b2", 0) == 0) {
            CHECK(u.find("out of range") == std::string::npos && u.find("duplicate") == std::string::npos && u.find("station without") == std::string::npos);
        }
    int items = 0;
    for (int id = 5600; id < 6200; id++) if (contentItem(id)) items++;
    CHECK(items >= 150);
    // every b2 item comes from somewhere: a recipe, a process or a drop (made now, or waiting for another chunk)
    std::set<int> made;
    for (auto& r : contentRecipes()) made.insert(r.out);
    for (auto& r : contentProcs()) { made.insert(r.out); if (r.out2N > 0) made.insert(r.out2); }
    static auto one = []() { return 0.0f; };
    for (int b = 0; b < BLOCK_MAX; b++) {
        std::vector<std::pair<int, int>> d;
        for (int held : {-1, 5622, (int)IT_HAMMER}) { d.clear(); contentDrops((BlockId)b, held, one, d); for (auto& x : d) made.insert(x.first); }
    }
    int waiting = 0;
    for (int id = 5600; id < 6200; id++) {
        if (!contentItem(id) || made.count(id)) continue;
        waiting++;
        printf("  b2 item %d (%s) is made only by a recipe that waits for another chunk\n", id, itemName(id));
    }
    // the tree ids other chunks use resolve to b2's items
    for (const char* t : {"cloth", "leather", "loom", "nails", "felt", "glue", "foil", "brass", "powder", "zinc", "still", "cupipe", "bell", "remedy", "soap", "filter", "tannin", "titm", "tungm", "lithm", "indu", "carbide", "bushing", "silkcloth", "shellacvar", "heatsuit", "javelin", "concentrator", "sterilizer", "grindstone", "scales"})
        if (!(contentResolve(CRef(t)) >= 5600 && contentResolve(CRef(t)) < 6200)) { printf("  tree id %s doesn't resolve to b2\n", t); CHECK(false); }
    // "dyes": no item has the id, every colour carries it as a tag
    int dyes = contentResolve(CRef("dyes"));
    CHECK(dyes <= -100 && contentInGroup(dyes, 5860) && contentInGroup(dyes, 5869) && !contentInGroup(dyes, 5727));
    CHECK(contentResolve(CRef("sword")) == IT_IRON_SWORD && contentResolve(CRef("bow")) == IT_BOW && contentResolve(CRef("arrow")) == IT_ARROW);
    // tool tiers past iron
    CHECK(toolKind(5670) == TOOL_HAMMER && toolTier(5670) == 5 && toolLife(5670) == 1400 && toolSpeed(5670, B_STONE) > toolSpeed(IT_IRON_PICK, B_STONE));
    CHECK(toolTier(5682) == 8 && toolSpeed(5682, B_STONE) > toolSpeed(5678, B_STONE) && toolSpeed(5678, B_STONE) > toolSpeed(5670, B_STONE));
    CHECK(strcmp(tierName(5), "steel") == 0);
    CHECK(b2MendMetal(5602) == IT_BRONZE_INGOT && b2MendMetal(5686) == 5649 && b2MendMetal(5734) == -1 && b2MendMetal(IT_STICK) == -1);
    // armour and clothing
    CHECK(contentWearPart(5749) == 1 && contentWearCut(5749) > 0.13f && contentWearPart(5752) == 3);
    CHECK(contentWearPart(5720) == -1 && contentWearCut(5720) > 0 && contentHasTag(5720, "shield"));
    CHECK(contentWearWarmth(5722) > 0 && contentWearWarmth(5765) < 0 && contentHasTag(5757, "rainproof") && contentHasTag(5764, "gasmask"));
    // weapons
    float d, r, c;
    CHECK(b2WeaponStats(5771, d, r, c) && d > 22 && !b2WeaponStats(IT_STICK, d, r, c));
    CHECK(b2WeaponStats(5739, d, r, c) && r > 6.5f);
    Pack p;
    p.clear();
    float bonus = 0;
    CHECK(b2Launcher(IT_BOW) == B2_BOW && b2Launcher(5741) == B2_CROSSBOW && b2Launcher(IT_STICK) == B2_NONE);
    CHECK(b2Ammo(B2_BOW, IT_BOW, p, &bonus) == -1);
    p.add(IT_ARROW, 3);
    CHECK(b2Ammo(B2_BOW, IT_BOW, p, &bonus) == IT_ARROW && bonus == 0);
    p.add(5774, 2);
    CHECK(b2Ammo(B2_BOW, IT_BOW, p, &bonus) == 5774 && bonus > 0);
    p.add(5733, 2);
    CHECK(b2Ammo(B2_JAVELIN, 5733, p, &bonus) == 5733);
    float rate = b2DrawRate(B2_BOW, p);
    p.add(5743, 1);
    CHECK(b2DrawRate(B2_BOW, p) > rate);
    // medicine: every sickness has a cure made now (a resolved recipe or process)
    for (int s = 0; s < surv::SICK_N; s++) {
        bool ok = false;
        for (int id = 5800; id < 5860; id++)
            if (contentCures(id) == s && (recipeFor(id) >= 0 || [&]() { for (auto& q : contentProcs()) if (q.out == id) return true; return false; }())) ok = true;
        if (!ok) printf("  no cure made yet for %s\n", surv::sickName(s));
        CHECK(ok);
    }
    CHECK(contentHasTag(5833, "cureall") && surv::foodOf(5802) && surv::foodOf(5802)->thirst > 0 && contentLeftover(5802) == IT_POT);
    // craft: a herbal remedy at the mortar
    int rem = recipeFor(5801, 5800);
    CHECK(rem >= 0);
    p.clear();
    p.add(5002, 2);
    std::string msg;
    CHECK(contentCraft(p, rem, msg) && p.count(5801) == 2 && p.count(5002) == 0);
    // the crucible furnace: brass with charcoal; titanium needs a hotter fuel than charcoal
    const CStation* cf = stationOf(5693);
    CHECK(cf && cf->type == ST_PROCESS);
    CProcState s;
    s.in[0] = Slot{(int16_t)IT_COPPER_INGOT, 3};
    s.in[1] = Slot{5640, 1};
    s.fuel = Slot{(int16_t)IT_CHARCOAL, 4};
    for (int t = 0; t < 35; t++) contentProcTick(*cf, s, 1, true);
    CHECK(s.out[0].item == 5641 && s.out[0].count == 4 && s.in[0].item < 0);
    CProcState ti;
    ti.in[0] = Slot{(int16_t)contentResolve(CRef("titan")), 3};
    ti.in[1] = Slot{5648, 1};
    ti.fuel = Slot{(int16_t)IT_CHARCOAL, 4};
    CHECK(contentProcTick(*cf, ti, 1, true) != nullptr);
    // the tanning pit (needs water), the still, the filter
    const CStation* pit = stationOf(5879);
    CProcState tp;
    tp.in[0] = Slot{(int16_t)IT_HIDE, 1};
    tp.in[1] = Slot{5001, 2};
    CHECK(contentProcTick(*pit, tp, 1, false) != nullptr);
    for (int t = 0; t < 125; t++) contentProcTick(*pit, tp, 1, true);
    CHECK(tp.out[0].item == 5726 && tp.out[0].count == 1);
    const CStation* still = stationOf(5609);
    CProcState st;
    st.in[0] = Slot{(int16_t)IT_BERRIES, 6};
    st.in[1] = Slot{(int16_t)IT_POT_WATER, 1};
    st.fuel = Slot{(int16_t)IT_STICK, 10};
    for (int t = 0; t < 45; t++) contentProcTick(*still, st, 1, true);
    CHECK(st.out[0].item == 5834 && st.out[1].item == IT_POT);
    const CStation* fl = stationOf(5815);
    CProcState fs;
    fs.in[0] = Slot{(int16_t)IT_POT_WATER, 1};
    for (int t = 0; t < 30; t++) contentProcTick(*fl, fs, 1, true);
    CHECK(fs.out[0].item == IT_POT_BOILED);
    // drops: petals from flowers, flax stalks, peat bricks only with the spade
    std::vector<std::pair<int, int>> dr;
    contentDrops(B_POPPY, -1, one, dr);
    { bool petals = false; for (auto& x : dr) petals |= x.first == 5870; CHECK(petals); }  // (and now and then poppy heads: b6)
    dr.clear();
    {   // (any order: other chunks' peat drops, such as B1's bog iron for any digging tool, may come first)
        bool rep = contentDrops(B_PEAT, 5622, one, dr), brick = false;
        for (auto& x : dr) if (x.first == 5624) brick = true;
        CHECK(rep && brick);
    }
    dr.clear();
    contentDrops(B_PEAT, IT_DIGGER, one, dr);
    for (auto& x : dr) CHECK(x.first != 5624);
    // signature drops have uses
    int sigN = 0;
    for (auto& q : contentRecipes()) for (int k = 0; k < 6; k++) if (q.inN[k] > 0 && q.in[k] >= ID_UNIQUE && q.in[k] < ID_UNIQUE + MAX_UNIQUE) { sigN++; break; }
    CHECK(sigN >= 40);
    int b2r = 0, b2w = 0;
    for (auto& q : contentRecipes()) if (q.out >= 5600 && q.out < 6200) b2r++;
    for (auto& u : contentUnresolved()) if (u.rfind("b2", 0) == 0) { b2w++; printf("  %s\n", u.c_str()); }
    printf("b2: %d items, %d recipes made now, %d waiting, %d signature-drop recipes, %d items only waiting, %d painted tiles in all\n", items, b2r, b2w, sigN, waiting, contentTilesUsed());
    printf("b2 tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

// Headless tests of the rebuilt world, pack and crafting (no window, no GPU).
#include "../src/recipes.h"
#include "../src/survival.h"
#include "../src/voxel.h"
#include "../src/build.h"
#include "../src/mob_data.h"
#include "../src/content.h"
#include <cstring>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static int passed = 0, failed = 0;
#define CHECK(c) do { if (c) passed++; else { failed++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

// Nearest block of a kind to (x, z) within r columns (any height); distance in blocks, -1 if none.
static float nearest(VoxelWorld& w, int x0, int z0, int r, BlockId want) {
    float best = -1;
    for (int z = z0 - r; z <= z0 + r; z++)
        for (int x = x0 - r; x <= x0 + r; x++) {
            int top = w.topSolid(x, z);
            for (int y = top - 3; y <= top + 12; y++)
                if (w.get(x, y, z) == want) {
                    float d = std::sqrt((float)((x - x0) * (x - x0) + (z - z0) * (z - z0)));
                    if (best < 0 || d < best) best = d;
                }
        }
    return best;
}

static void testStart(uint32_t seed) {
    VoxelWorld w;
    w.reset(seed);
    v3 sp = w.gen.spawnPoint();
    int sx = (int)std::floor(sp.x), sz = (int)std::floor(sp.z), sy = (int)std::floor(sp.y);
    CHECK(sy > w.gen.river(sp.x, sp.z).level && sy > SEA);          // on dry land, above the river
    CHECK(!w.solid(sx, sy, sz) && !w.solid(sx, sy + 1, sz));  // room to stand
    CHECK(w.solid(sx, sy - 1, sz));
    {   // rain cover: a glass (or slab) roof overhead counts, though it lets the sunlight through
        bool open = !w.roofOver(sx, sy, sz);
        w.set(sx, sy + 4, sz, (BlockId)B_GLASS);
        CHECK(!open || w.roofOver(sx, sy, sz));
        CHECK(w.skyTop(sx, sz) < sy + 4);
        w.set(sx, sy + 4, sz, B_AIR);
    }
    float water = nearest(w, sx, sz, 24, B_WATER), clay = nearest(w, sx, sz, 24, B_CLAY);
    float logs = std::min(nearest(w, sx, sz, 40, B_LOG) < 0 ? 999 : nearest(w, sx, sz, 40, B_LOG),
                          std::min(nearest(w, sx, sz, 40, B_BIRCH_LOG) < 0 ? 999 : nearest(w, sx, sz, 40, B_BIRCH_LOG),
                                   nearest(w, sx, sz, 40, B_PINE_LOG) < 0 ? 999 : nearest(w, sx, sz, 40, B_PINE_LOG)));
    float flint = nearest(w, sx, sz, 40, B_FLINT_PEBBLES), stones = nearest(w, sx, sz, 40, B_LOOSE_STONES);
    float fiber = nearest(w, sx, sz, 30, B_TALLGRASS), reeds = nearest(w, sx, sz, 30, B_REEDS);
    float sticks = nearest(w, sx, sz, 40, B_FALLEN_STICKS);
    printf("seed %u: water %.0f clay %.0f wood %.0f flint %.0f stones %.0f grass %.0f reeds %.0f sticks %.0f\n", seed, water, clay, logs, flint, stones, fiber, reeds, sticks);
    CHECK(water >= 0 && water < 14);
    CHECK(clay >= 0 && clay < 14);
    CHECK(logs < 40);
    CHECK(flint >= 0 && stones >= 0 && fiber >= 0 && reeds >= 0 && sticks >= 0);
    // the clay is reachable from the surface (not under water)
    int cx, cy, cz;
    w.gen.clayBank(cx, cy, cz);
    CHECK(w.get(cx, cy, cz) == B_CLAY && cy >= w.gen.river((float)cx, (float)cz).level);
    printf("  spawn %.0f %d %.0f, river level %.0f\n", sp.x, sy, sp.z, w.gen.river(sp.x, sp.z).level);
}

static void testSaveLoad() {
    VoxelWorld w;
    w.reset(5);
    w.set(3, 60, 4, B_PLANKS);
    int gy = w.topSolid(-20, -33);
    w.set(-20, gy, -33, B_AIR);
    w.set(7, -2500, 9, B_AIR);     // deep down
    w.set(7, YFLOOR, 9, B_AIR);    // the floor can't be dug
    w.get(200, 10, 200);  // an unedited chunk
    FILE* f = tmpfile();
    w.save(f);
    rewind(f);
    VoxelWorld b;
    b.reset(5);
    CHECK(b.load(f, 4));
    fclose(f);
    {   // a version-3 save (1-byte block ids) still loads
        FILE* g = tmpfile();
        uint32_t n = 1, len = 3; int32_t h[3] = {40, 41, 20};
        const int N = CS * SH * CS;
        uint8_t run[3] = {(uint8_t)B_PLANKS, (uint8_t)(N & 255), (uint8_t)(N >> 8)};
        fwrite(&n, 4, 1, g); fwrite(h, 4, 3, g); fwrite(&len, 4, 1, g); fwrite(run, 1, 3, g);
        rewind(g);
        VoxelWorld o;
        o.reset(5);
        CHECK(o.load(g, 3));
        fclose(g);
        CHECK(o.get(40 * CS + 3, secY0(20) + 5, 41 * CS + 7) == B_PLANKS);
    }
    {   // sections hold 2-byte block ids, packed or not
        Section sc;
        sc.b.assign(CS * SH * CS, (BlockId)300);
        sc.b[5] = 301; sc.b[777] = 4000;
        sc.compact();
        CHECK(!sc.pk.empty() && sc.get(5, 0, 0) == 301 && sc.get(777 % CS, 777 / (CS * CS), (777 / CS) % CS) == 4000 && sc.get(1, 0, 0) == 300);
        sc.expand();
        CHECK(sc.get(5, 0, 0) == 301 && sc.get(2, 3, 4) == 300);
        CHECK(blockItem(B_PLANKS) == B_PLANKS && blockItem(300) == ID_BLOCK_HI + 300 && itemBlockId(IT_STICK) == 0 && itemBlockId(B_COBBLE) == B_COBBLE);
    }
    CHECK(b.chunks.size() == 2);
    CHECK(b.get(3, 60, 4) == B_PLANKS && b.get(-20, gy, -33) == B_AIR);
    CHECK(b.get(7, -2500, 9) == B_AIR && b.get(7, -2501, 9) == w.get(7, -2501, 9) && b.get(7, YFLOOR, 9) == B_BEDROCK);
    CHECK(b.get(7, YMIN - 5, 9) == B_BEDROCK && b.get(7, YMAX + 5, 9) == B_AIR);
    CHECK(b.get(200, 10, 200) == w.get(200, 10, 200));
}

static void testWorld() {
    VoxelWorld w;
    w.reset(11);
    // keys round-trip across the whole height
    for (int y : {YMIN, -1, 0, 1, YMAX}) {
        int x, yy, z;
        unpackKey(blockKey(-123, y, 4567), x, yy, z);
        CHECK(x == -123 && yy == y && z == 4567);
    }
    // ocean somewhere out in the world: water at Y 0 over ground below it
    bool sea = false;
    for (int z = -6000; z <= 6000 && !sea; z += 400)
        for (int x = -6000; x <= 6000 && !sea; x += 400) {
            int g = w.gen.surface(x, z);
            if (g < -4) { sea = isWaterLike(w.get(x, 0, z)) && !isWaterLike(w.get(x, 1, z)); printf("sea at %d,%d floor %d\n", x, z, g); }
        }
    CHECK(sea);
    // sky tops follow edits: dig a shaft and roof it
    int x = 40, z = 40, top = w.topSolid(x, z);
    CHECK(w.skyTop(x, z) >= top - 0);
    w.set(x, top + 5, z, B_PLANKS);
    CHECK(w.skyTop(x, z) == top + 5);
    w.set(x, top + 5, z, B_AIR);
    CHECK(w.skyTop(x, z) <= top);
    // the deep world is solid rock (in bands) until the floor
    auto rocky = [](BlockId b) { return solidBlock(b) || isLiquid(b) || b == B_LAVA || isGas(b); };
    CHECK(rocky(w.get(x, -1500, z)) && rocky(w.get(x, YFLOOR + 1, z)) && w.get(x, YFLOOR, z) == B_BEDROCK);
    // deep down it is rock all through, apart from caves and pockets
    {
        int solid = 0, n = 0;
        for (int y = -700; y > YFLOOR + 40; y -= 7) { n++; if (solidBlock(w.get(x, y, z))) solid++; }
        CHECK(solid * 10 >= n * 7);
    }
}

static int total(Pack& p) {
    int n = 0;
    for (auto& s : p.s) n += s.item >= 0 ? s.count : 0;
    return n + (p.cursor.item >= 0 ? p.cursor.count : 0);
}

static void testPack() {
    Pack p;
    CHECK(p.add(IT_DIRT, 100) == 0 && p.count(IT_DIRT) == 100);
    CHECK(p.add(IT_KNIFE, 1) == 0);
    int t = total(p);
    for (int i = 0; i < PACK; i++) { p.click(i, i & 1); p.click((i * 7) % PACK, false); p.click((i * 5) % PACK, true); }
    for (int i = 0; i < PACK; i++) p.quickMove(i);
    CHECK(total(p) == t);
    if (p.cursor.item >= 0) { p.add(p.cursor.item, p.cursor.count); p.cursor = Slot{}; }
    CHECK(total(p) == t && p.count(IT_DIRT) == 100 && p.count(IT_KNIFE) == 1);
    // full pack: add returns what didn't fit
    Pack q;
    for (auto& s : q.s) s = Slot{(int16_t)IT_SAND, 64};
    CHECK(q.add(IT_FLINT, 3) == 3 && q.room(IT_FLINT) == 0 && q.room(IT_SAND) == 0);
    CHECK(!q.remove(IT_FLINT, 1) && q.remove(IT_SAND, 64) && q.room(IT_FLINT) == 64);
}

static int craftByName(Pack& p, pot::State& s, const char* name) {
    for (int i = 0; i < RECIPE_COUNT; i++)
        if (!strcmp(RECIPES[i].name, name)) return craft(p, i, s).ok ? 1 : 0;
    return 0;
}

static void testCraftChain() {
    // From what lies on the ground at the start to every pottery station.
    Pack p;
    pot::State s;
    p.add(IT_FIBER, 15); p.add(IT_FLINT, 2); p.add(IT_STICK, 6); p.add(IT_STONE, 9); p.add(IT_REED, 6); p.add(IT_CLAY, 4);
    CHECK(!craftByName(p, s, "Planks"));  // no axe yet
    CHECK(craftByName(p, s, "Cordage") && craftByName(p, s, "Cordage") && craftByName(p, s, "Cordage") && craftByName(p, s, "Cordage") && craftByName(p, s, "Cordage"));
    CHECK(craftByName(p, s, "Flint knife") && craftByName(p, s, "Stone axe") && craftByName(p, s, "Stone hammer"));
    CHECK(p.count(IT_FLINT) == 0 && p.count(IT_CORDAGE) == 3);
    p.add(IT_LOG, 3); p.add(IT_BIRCH_LOG, 2);
    for (int i = 0; i < 5; i++) CHECK(craftByName(p, s, "Planks"));
    CHECK(p.count(IT_PLANKS) == 15 && have(p, ANY_LOG) == 0);
    CHECK(craftByName(p, s, "Sticks") && craftByName(p, s, "Sticks"));
    CHECK(craftByName(p, s, "Study table") && craftByName(p, s, "Potter's bench") && craftByName(p, s, "Drying rack") && craftByName(p, s, "Rough kiln"));
    CHECK(craftByName(p, s, "Paper") && craftByName(p, s, "Paper"));
    CHECK(craftByName(p, s, "Field notebook"));
    CHECK(s.docs.size() == 1 && p.count(ID_DOC) == 1 && p.count(IT_PAPER) == 0);
    CHECK(craftByName(p, s, "Sticks") && craftByName(p, s, "Pot former") && craftByName(p, s, "Pin board"));
    CHECK(p.count(IT_STUDY) == 1 && p.count(IT_KILN) == 1 && p.count(IT_RACK) == 1 && p.count(IT_POTBENCH) == 1);
    // a full pack refuses without consuming anything
    Pack q;
    for (auto& x : q.s) x = Slot{(int16_t)IT_SAND, 64};
    q.s[0] = Slot{(int16_t)IT_FIBER, 6};
    q.s[1] = Slot{(int16_t)IT_CORDAGE, 64};
    CHECK(!craftByName(q, s, "Cordage") && q.count(IT_FIBER) == 6);
}

// The 2,000,000-block world: the edge at +-1,000,000, and positions out there still resolve within a block.
static void testWorldEdge() {
    VoxelWorld w;
    w.reset(1);
    const int E = WORLD_R;
    // inside, the last blocks before the edge are real ground; past it, nothing
    int top = w.topSolid(E - 1, 5000);
    CHECK(top > YFLOOR && top < YMAX);
    CHECK(w.get(E, top, 5000) == B_AIR && w.get(-E - 1, top, 5000) == B_AIR && w.get(5000, top, E) == B_AIR);
    Chunk* out = w.chunk(fdiv(E, CS), 0);
    CHECK(out && out->outside && !w.chunk(fdiv(E - 1, CS), 0)->outside && !w.chunk(-WORLD_CR, 0)->outside && w.chunk(-WORLD_CR - 1, 0)->outside);
    // nothing can be built past it, and the edge is a wall
    w.set(E + 3, top + 2, 5000, B_STONE);
    CHECK(w.get(E + 3, top + 2, 5000) == B_AIR);
    CHECK(w.boxHits({E - 0.2, (double)top + 5, 4999.5}, {E + 0.4, (double)top + 6.8, 5000.1}));
    CHECK(!w.boxHits({E - 0.7, (double)top + 5, 4999.5}, {E - 0.1, (double)top + 6.8, 5000.1}));
    // a ray from far out: down from a quarter block into the next column over hits that column, not its neighbour
    int x = E - 10, z = -E + 10;
    int ty = w.topSolid(x, z);
    int hx, hy, hz, nx, ny, nz;
    CHECK(w.raycast(dv3{x + 0.97, ty + 3.0, z + 0.03}, v3{0, -1, 0}, 8, hx, hy, hz, nx, ny, nz, false) && hx == x && hz == z && hy == ty);
    CHECK(w.raycast(dv3{x + 1.02, ty + 3.0, z + 0.03}, v3{0, -1, 0}, 8, hx, hy, hz, nx, ny, nz, false) && hx == x + 1 && hz == z);
    // small steps add up out there as they do at home (floats would round each 0.004 step away)
    dv3 p{E - 100.5, 0, 0};
    for (int i = 0; i < 250; i++) p += v3{0.004f, 0, 0};
    CHECK(std::fabs(p.x - (E - 99.5)) < 1e-3);
    // the generator still makes sensible ground out there: heights in range, neighbours a few blocks apart at most
    int worst = 0;
    for (int i = 0; i < 64; i++) {
        int a = w.gen.surface(E - 200 + i, 777777), b = w.gen.surface(E - 199 + i, 777777);
        CHECK(a > YFLOOR && a < YMAX);
        worst = std::max(worst, std::abs(a - b));
    }
    CHECK(worst < 40);
}

// seasons and spawn rules: winter colder than summer; no predators near the start; caves give cave kinds
static void testSeasonsSpawns() {
    VoxelWorld w;
    w.reset(1);
    v3 sp = w.gen.spawnPoint();
    int h = w.gen.surface((int)sp.x, (int)sp.z);
    Gen::Season win = w.gen.seasonAt(sp.x, sp.z, (float)h, 0.02f), sum = w.gen.seasonAt(sp.x, sp.z, (float)h, 0.52f);
    CHECK(win.temp < sum.temp);
    CHECK(win.season == Gen::SEASON_WINTER && sum.season == Gen::SEASON_SUMMER);
    CHECK(w.gen.yearAt(0) == w.gen.k.year_start);
    for (float tod : {0.1f, 0.5f})
        for (float yt : {0.0f, 0.3f, 0.55f, 0.8f}) {
            Gen::SpawnOption o[8];
            int n = w.gen.spawnRules((int)sp.x + 20, w.gen.surface((int)sp.x + 20, (int)sp.z) + 1, (int)sp.z, yt, tod, o, 8);
            for (int i = 0; i < n; i++) CHECK(Gen::mobDef(o[i].mob).budget != 2);
        }
    int any = 0;
    for (int y : {-300, -900, -1500, -2100}) {
        Gen::SpawnOption o[8];
        int n = w.gen.spawnRules((int)sp.x + 300, y, (int)sp.z, 0.5f, 0.5f, o, 8);
        any += n;
        for (int i = 0; i < n; i++) CHECK(o[i].mob >= Gen::MOB_BAT || o[i].mob == Gen::MOB_FISH);
    }
    CHECK(any > 0);
    // the underground roster: something at every depth, small burrowers near the top, big things only deep
    int found = 0;
    for (int d : {20, 300, 900, 1500, 2100, 2700}) {
        int got = 0;
        for (int t = 0; t < 40 && !got; t++) {
            int x = (int)sp.x + 300 + t * 97, z = (int)sp.z - 200 + t * 61;
            Gen::SpawnOption o[8];
            int n = w.gen.spawnCave(x, w.gen.surface(x, z) - d, z, 0.5f, 0.5f, o, 8);
            for (int i = 0; i < n; i++) {
                CHECK(o[i].mob >= SURFACE_SPECIES_N && o[i].mob < SPECIES_N);
                if (d < 200) CHECK(SPECIES[o[i].mob].hp < 100);
            }
            got = n;
        }
        found += got > 0;
    }
    CHECK(found >= 5);
}

// Rare natural sights: every kind within 128 km of a far spot, and a meteorite's iron really in the world.
static void testRareSights() {
    static VoxelWorld w;
    w.reset(1);
    for (int k = Gen::SITE_DINO; k < Gen::SITE_COUNT; k++) {
        int x, y, z;
        bool f = w.gen.findSite(k, 300000, -200000, 128000, x, y, z);
        CHECK(f);
        if (!f) printf("  no %s within 128 km\n", Gen::siteName(k));
    }
    int x, y, z;
    if (w.gen.findSite(Gen::SITE_METEORITE, 300000, -200000, 128000, x, y, z)) {
        int n = 0;
        for (int dy = -8; dy <= 3; dy++) for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) n += w.get(x + dx, y + dy, z + dz) == B_METEORITE;
        CHECK(n > 0);
    }
}


// The survival needs (survival.cpp): a normal day's cost, the sun's hours by season, difficulty, food, death.
// v83: tool tiers, wear and the gated blocks
static void testTools() {
    CHECK(toolKind(IT_HAMMER) == TOOL_HAMMER && toolTier(IT_HAMMER) == 1 && toolLife(IT_HAMMER) == 120);
    CHECK(toolKind(IT_COPPER_PICK) == TOOL_HAMMER && toolTier(IT_COPPER_PICK) == 2 && toolLife(IT_COPPER_PICK) == 250);
    CHECK(toolKind(IT_IRON_AXE) == TOOL_AXE && toolTier(IT_IRON_AXE) == 4 && toolLife(IT_IRON_AXE) == 800);
    CHECK(toolKind(IT_BRONZE_SHOVEL) == TOOL_DIGGER && toolKind(IT_BRONZE_KNIFE) == TOOL_KNIFE);
    CHECK(toolTier(IT_STICK) == 0 && stackMax(IT_IRON_PICK) == 1);
    CHECK(toolSpeed(IT_IRON_PICK, B_STONE) > toolSpeed(IT_HAMMER, B_STONE));
    CHECK(tierNeeded(B_NATIVE_COPPER, 0, 0, 0) == 0 && tierNeeded(B_IRON_ORE, 0, 0, 0) == 2 && tierNeeded(B_RUBY, 0, 0, 0) == 3 && tierNeeded(B_PLATINUM, 0, 0, 0) == 4);
    CHECK(tierNeeded(B_MAGNETITE, 0, 0, 0) == 0);  // (the compass needs it from the start)
    Slot sl[3];
    Slot worn{(int16_t)IT_AXE, 1, 40};
    CHECK(addSlot(sl, 3, worn) == 0 && sl[0].item == IT_AXE && sl[0].wear == 40);
    Slot cur;
    slotClick(sl[0], cur, false);
    CHECK(cur.item == IT_AXE && cur.wear == 40);
}

static void testSurvival() {
    using namespace surv;
    // the day: 4 minutes of sun at midwinter, 20 at midsummer; noon is clock noon; sunrise is sun time 0.25
    CHECK(std::fabs(daylightFrac(0.0f) * 24 - 4) < 0.01f && std::fabs(daylightFrac(0.5f) * 24 - 20) < 0.01f);
    CHECK(std::fabs(sunTime(0.5f, 0.0f) - 0.5f) < 1e-4f && std::fabs(sunTime(0.5f, 0.5f) - 0.5f) < 1e-4f);
    CHECK(std::fabs(sunTime(sunriseClock(0.0f), 0.0f) - 0.25f) < 1e-4f && std::fabs(sunTime(sunsetClock(0.5f), 0.5f) - 0.75f) < 1e-4f);
    // a quiet day at Normal: about 48 hunger and 96 thirst
    State s;
    Activity a;
    Effects e;
    std::vector<std::string> m, c;
    s.thirst = 100; s.hunger = 100;
    for (int i = 0; i < 1440 * 4 && s.thirst > 0; i++) { s.thirst = std::max(s.thirst, 50.0f); tick(s, a, 0.25f, e, m, c, 0.5f); }
    s = State{};
    s.staple = s.protein = s.produce = 50;  // (not "well fed", which slows hunger)
    for (int i = 0; i < 1440 * 4; i++) { float t = s.thirst; tick(s, a, 0.25f, e, m, c, 0.5f); if (s.thirst < 5) s.thirst = t; }
    CHECK(std::fabs((100 - s.hunger) - 48) < 1.5f);
    CHECK(s.rest < 70 && s.rest > 60);               // about 35 a day
    CHECK(!(s.shown & (1 << N_REST)));                 // rest joins the band only once it falls below 50
    for (int i = 0; i < 4000; i++) { s.hunger = s.thirst = 80; tick(s, a, 0.25f, e, m, c, 0.5f); }
    CHECK(s.shown & (1 << N_REST));
    // Easy drains at half rate; Peaceful holds everything full
    State easy; easy.diff = EASY; easy.staple = easy.protein = easy.produce = 50;
    for (int i = 0; i < 240; i++) tick(easy, a, 0.25f, e, m, c, 0.5f);
    CHECK(std::fabs((100 - easy.hunger) - 1) < 0.05f);  // a minute: 2 x 0.5
    State calm; calm.diff = PEACEFUL; calm.hunger = 10;
    tick(calm, a, 1, e, m, c, 0.5f);
    CHECK(calm.hunger == 100 && calm.shown == (1 << N_HEALTH));
    // food: raw meat can poison, too full to eat, berries feed produce
    State f; f.hunger = 50;
    CHECK(eat(f, IT_RAW_MEAT, m, 0.05f) && f.hunger == 65 && hasSick(f, S_FOOD_POISON));
    State g; g.hunger = 99;
    CHECK(!eat(g, IT_BERRIES, m, 0.9f));
    g.hunger = 50; g.produce = 50;
    CHECK(eat(g, IT_BERRIES, m, 0.9f) && g.produce == 60);
    // sea water makes you thirstier
    State w; w.thirst = 50;
    drink(w, W_SEA, 8, m, 0.9f);
    CHECK(w.thirst == 40 && w.salt == 95);
    // dying: hunger comes back at least 25, short sicknesses end, weakened for a day
    State d; d.hunger = 0; d.cause = C_HUNGER;
    addSick(d, S_FOOD_POISON, m); addSick(d, S_FEVER, m);
    died(d);
    CHECK(d.hunger >= 49 && !hasSick(d, S_FOOD_POISON) && hasSick(d, S_FEVER) && d.weak == 1 && maxHealth(d) == 60);
    died(d);
    CHECK(d.weak == 2 && maxHealth(d) == 45);
    // starving: a minute's grace, then 1 health every 6 seconds (never past 1 every 2 s with thirst too)
    State h; h.hunger = 0; h.thirst = 0; h.graceFood = 100; h.graceWater = 100;
    tick(h, a, 1, e, m, c, 0.5f);
    CHECK(e.damage <= 0.5f + 1e-4f && e.damage > 0.3f && e.regen == 0);
}

// Building blocks (v79): the built block range, names, items, the workbench, boxes you bump into, saving them.
static void testBuilding() {
    // every built block that is used has a name; shaped blocks of each material
    BlockId slab = shapedBlock(MAT_PLANKS, F_SLAB);
    CHECK(BLOCKS[slab].shape == SH_PART && strcmp(BLOCKS[slab].name, "Plank slab") == 0);
    CHECK(strcmp(BLOCKS[stoneVariant(1, 0)].name, "Granite bricks") == 0 && strcmp(BLOCKS[stoneVariant(1, 2)].name, "Chiseled granite") == 0);
    CHECK(strcmp(BLOCKS[shapedBlock(MAT_STONE0 + 3 * 1 + 2, F_STAIRS + 2)].name, "Smooth granite stairs") == 0);
    CHECK(BLOCKS[shapedBlock(MAT_STONE0, F_GATE)].shape == SH_NONE);  // (no stone gates)
    CHECK(BLOCKS[shapedBlock(MAT_PLANKS, F_GATE + 2)].shape == SH_PART_OPEN && !solidBlock(shapedBlock(MAT_PLANKS, F_GATE + 2)));
    CHECK(solidBlock(slab) && !opaqueBlock(slab) && targetable(slab) && !solidBlock(B_TORCH) && blockEmit(B_TORCH) == 14);
    // items: a slab item places a slab, names, validity, stacks
    int si = shapeItem(MAT_PLANKS, SK_SLAB);
    CHECK(validItem(si) && itemBlock(si) == slab && strcmp(itemName(si), "Plank slab") == 0 && stackMax(si) == 64);
    CHECK(validItem(IT_DOOR) && itemBlock(IT_DOOR) == B_DOOR0 && validItem(cubeItem(B_THATCH)) && !validItem(shapeItem(MAT_STONE0, SK_GATE)));
    CHECK(BLOCKS[slab].drop == si && BLOCKS[B_DOOR0 + 9].drop == IT_DOOR);
    // the workbench: granite gives slabs, stairs, a wall, bricks, smooth and chiseled
    BenchOpt o[16];
    int n = benchOptions(blockItem(B_GRANITE), o, 16);
    CHECK(n == 6 && o[0].out == shapeItem(MAT_STONE0 + 3, SK_SLAB) && o[0].outN == 2 && o[0].tool == TOOL_HAMMER);
    CHECK(benchOptions(IT_PLANKS, o, 16) == 4 && benchOptions(IT_STICK, o, 16) == 0);
    CHECK(benchOptions(IT_COBBLE, o, 16) == 6);  // (cobble's own shapes, and plain stone dressed)
    // boxes you bump into, high above the ground
    VoxelWorld w;
    w.reset(5);
    int x = 10, y = 900, z = 10;
    w.set(x, y, z, slab);
    CHECK(w.boxHits({x + 0.2, y + 0.4, z + 0.2}, {x + 0.8, y + 2.0, z + 0.8}));
    CHECK(!w.boxHits({x + 0.2, y + 0.5, z + 0.2}, {x + 0.8, y + 2.0, z + 0.8}));
    CHECK(std::fabs(w.boxTop({x + 0.2, y + 0.2, z + 0.2}, {x + 0.8, y + 0.6, z + 0.8}) - (y + 0.5)) < 1e-6);
    w.set(x, y, z, shapedBlock(MAT_PLANKS, F_STAIRS));  // high side to -z
    CHECK(w.boxHits({x + 0.1, y + 0.6, z + 0.1}, {x + 0.9, y + 1.5, z + 0.4}) && !w.boxHits({x + 0.1, y + 0.6, z + 0.6}, {x + 0.9, y + 1.5, z + 0.9}));
    w.set(x, y, z, shapedBlock(MAT_PLANKS, F_POST));  // a fence: can't be stepped over
    CHECK(w.boxHits({x + 0.3, y + 1.2, z + 0.3}, {x + 0.7, y + 2.9, z + 0.7}) && !w.boxHits({x + 0.3, y + 1.6, z + 0.3}, {x + 0.7, y + 2.9, z + 0.7}));
    w.set(x + 1, y, z, B_COBBLE);  // joins toward +x
    CHECK(w.boxHits({x + 0.8, y + 0.2, z + 0.45}, {x + 0.95, y + 0.4, z + 0.55}));
    w.set(x, y, z, B_TORCH);
    CHECK(!w.boxHits({x + 0.1, y + 0.1, z + 0.1}, {x + 0.9, y + 0.9, z + 0.9}));
    // doors: shut across the near side, open along the left
    PBox bx[8];
    BlockId none[4] = {B_AIR, B_AIR, B_AIR, B_AIR};
    CHECK(partBoxesImpl(B_DOOR0 + 0, none, true, bx) == 1 && bx[0].z0 > 0.8f && bx[0].x1 == 1);
    CHECK(partBoxesImpl(B_DOOR0 + 4, none, true, bx) == 1 && bx[0].x1 < 0.2f && bx[0].z1 == 1);
    CHECK(partBoxesImpl(B_DOOR0 + 1, none, true, bx) == 1 && bx[0].x0 < 0.2f && bx[0].z1 == 1);  // facing +x: across x
    // step 2: every wood has planks from its own log, glass panes join their neighbours, trapdoors, storage
    for (int wd = 0; wd < BUILD_WOODS; wd++) {
        CHECK(woodLog(wd) != B_AIR && isLog(woodLog(wd)));
        BenchOpt o[16];
        int n = benchOptions(blockItem(woodLog(wd)), o, 16);
        CHECK(n == 2 && o[0].out == cubeItem((BlockId)(B_PLANKS0 + wd)) && buildItemValid(o[0].out) && o[1].tool == TOOL_SAW_ITEM && o[1].outN > o[0].outN);
        CHECK(buildItemValid(shapeItem(MAT_WOOD0 + wd, SK_GATE)));
    }
    CHECK(partBoxesImpl(B_PANE, none, true, bx) == 3);  // alone: a pane along x
    BlockId glassN[4] = {(BlockId)B_PANE, B_AIR, B_AIR, B_AIR};
    CHECK(partBoxesImpl(B_PANE, glassN, true, bx) == 2 && bx[1].z0 == 0);
    CHECK(partBoxesImpl(B_TRAP0, none, true, bx) == 1 && bx[0].y1 < 0.2f);
    CHECK(partBoxesImpl(B_TRAP0 + 8, none, true, bx) == 1 && bx[0].y0 > 0.8f);
    CHECK(partBoxesImpl(B_TRAP0 + 4, none, true, bx) == 1 && bx[0].y1 == 1 && bx[0].z1 < 0.2f);
    CHECK(containerSlots(B_CHEST) == 24 && buildItemBlock(IT_CHEST) == B_CHEST && buildItemBlock(IT_PANE) == B_PANE);
    CHECK(blockEmit((BlockId)B_LANTERN) == 15 && !opaqueBlock((BlockId)B_GLASS) && solidBlock((BlockId)B_GLASS));
    {
        BenchOpt o[16];
        CHECK(benchOptions(IT_GLASS, o, 16) == 1 && o[0].out == IT_PANE);
        int n = benchFixed(o, 16);
        bool lantern = false;
        for (int i = 0; i < n; i++) lantern |= o[i].out == IT_LANTERN && o[i].in2 == IT_TORCH;
        CHECK(lantern);
    }
    // built blocks survive a save and reload
    w.set(x, y, z, stoneVariant(3, 1));
    w.set(x, y + 1, z, (BlockId)(B_DOOR0 + 9));
    FILE* f = tmpfile();
    w.save(f);
    rewind(f);
    VoxelWorld b;
    b.reset(5);
    CHECK(b.load(f, 6));
    fclose(f);
    CHECK(b.get(x, y, z) == stoneVariant(3, 1) && b.get(x, y + 1, z) == B_DOOR0 + 9 && b.get(x + 1, y, z) == B_COBBLE);
}

// Phase 8: crops grow by what they like, die of frost if tender, and say why they're slow.
static void testFarm() {
    GrowCond mild{0.45f, 0.45f, false, false};
    GrowRate w = cropRate(0, mild);  // wheat in a mild, moist place: ripe in its 4 days
    CHECK(w.tempF == 1 && w.rainF == 1 && std::fabs(w.perDay - 0.25f) < 1e-4f && !w.dies);
    GrowCond cold{0.1f, 0.45f, false, true};
    CHECK(cropRate(0, cold).perDay == 0 && !cropRate(0, cold).dies);  // wheat: too cold, but hardy
    CHECK(cropRate(4, cold).dies);                                    // potatoes: tender, killed by frost
    GrowCond dry{0.45f, 0.05f, false, false};
    CHECK(cropRate(0, dry).rainF < 0.5f);
    dry.watered = true;
    CHECK(cropRate(0, dry).rainF == 1);  // water close by makes up for the rain
    GrowCond hotDry{0.75f, 0.4f, false, false};
    CHECK(cropRate(7, hotDry).perDay < cropRate(7, GrowCond{0.75f, 0.4f, true, false}).perDay);  // rice wants water
    CHECK(growReason(0, cold, 0).find("too cold") != std::string::npos);
    GrowCond worn = mild; worn.fert = 0.2f;
    CHECK(cropRate(0, worn).perDay < cropRate(0, mild).perDay * 0.6f && growReason(0, worn, 0).find("worn out") != std::string::npos);
    GrowCond rich = mild; rich.fert = 1.2f;
    CHECK(cropRate(0, rich).perDay > cropRate(0, mild).perDay);
    for (int id = IT_COMPOST; id <= IT_BANANA; id++) CHECK(buildItemValid(id));
    CHECK(buildItemBlock(IT_SCARECROW) == B_SCARECROW && buildItemBlock(IT_COMPOST_BIN) == B_COMPOST_BIN && buildItemBlock(IT_APPLE) == B_AIR);
    CHECK(surv::foodOf(IT_APPLE) && surv::foodOf(IT_NUTS) && surv::foodOf(IT_COCONUT));
    CHECK(growReason(0, mild, 1).find("ripe") != std::string::npos);
    CHECK(growReason(-1, mild, 0).find("tree") != std::string::npos);
    // crops are their own blocks, give seed back, and more when ripe
    for (int c = 0; c < FARM_CROPS; c++) {
        CHECK(cropOfSeed(blockItem(cropWild(c))) == c);
        CHECK(BLOCKS[cropBlock(c, 0)].drop == blockItem(cropWild(c)) && BLOCKS[cropBlock(c, 3)].dropN == 3);
        CHECK(isCrop(cropBlock(c, 3)) && cropKind(cropBlock(c, 3)) == c && cropStage(cropBlock(c, 3)) == 3);
    }
    CHECK(isCover(cropBlock(0, 1)) && !solidBlock(cropBlock(0, 1)));
    CHECK(buildItemBlock(IT_BREAD) == B_AIR && buildItemBlock(IT_QUERN) == B_QUERN && buildItemValid(IT_FLOUR));
    // hoes: tools with tiers and wear, the stone one made by hand
    CHECK(toolLife(IT_STONE_HOE) == toolLife(IT_KNIFE) && toolLife(IT_IRON_HOE) > toolLife(IT_COPPER_HOE) && stackMax(IT_BRONZE_HOE) == 1);
    CHECK(strcmp(itemName(IT_STONE_HOE), "Stone hoe") == 0 && buildItemBlock(IT_STONE_HOE) == B_AIR && toolTier(IT_COPPER_HOE) == 2);
    {
        bool hand = false;
        for (int i = 0; i < RECIPE_COUNT; i++) hand |= RECIPES[i].out == IT_STONE_HOE && !RECIPES[i].bench;
        CHECK(hand);
    }
    // the field tools wear, stack alone and have names and icons; the hand ones are hand recipes
    for (int id = IT_SHEARS; id <= IT_BUG_NET; id++) CHECK(toolLife(id) > 0 && stackMax(id) == 1 && buildItemValid(id) && buildItemBlock(id) == B_AIR);
    CHECK(toolLife(IT_CROOK) > 0 && stackMax(IT_BUCKET_WATER) == 1 && buildItemValid(IT_LEAD) && buildItemBlock(IT_BUCKET) == B_AIR && strcmp(itemName(IT_BUCKET_WATER), "Bucket of water") == 0);
    CHECK(buildItemBlock(IT_SKEP) == B_SKEP && buildItemValid(IT_SWARM) && BLOCKS[B_SKEP_FULL].drop == IT_SKEP);
    for (int id : {IT_FISHING_ROD, IT_SICKLE, IT_BUG_NET, IT_LEAD, IT_CROOK}) {
        bool hand = false;
        for (int i = 0; i < RECIPE_COUNT; i++) hand |= RECIPES[i].out == id && !RECIPES[i].bench;
        CHECK(hand);
    }
    {   // the crafting grid (v101): shapeless, at least the amounts, exact first; recipes show once their inputs are known
        Slot g[9];
        g[0] = Slot{(int16_t)IT_FIBER, 7};
        int m[8], k = gridMatches(g, 9, false, m, 8);
        CHECK(k >= 1 && RECIPES[m[0]].out == IT_CORDAGE && gridTimes(g, 9, RECIPES[m[0]]) == 2);
        CHECK(gridTake(g, 9, RECIPES[m[0]]) && g[0].count == 4);
        g[1] = Slot{(int16_t)IT_STONE, 1};
        CHECK(gridMatches(g, 9, false, m, 8) == 0);  // (an extra kind: nothing)
        Slot h[9];
        h[0] = Slot{(int16_t)IT_PINE_LOG, 1};
        k = gridMatches(h, 9, false, m, 8);
        CHECK(k == 1 && RECIPES[m[0]].out == IT_PLANKS);
        h[0] = Slot{(int16_t)IT_PLANKS, 4}; h[1] = Slot{(int16_t)IT_STICK, 4}; h[2] = Slot{(int16_t)IT_CORDAGE, 1};
        CHECK(gridMatches(h, 9, true, m, 8) >= 1 && RECIPES[m[0]].out == IT_WORKBENCH);
        Known kn;
        int cord = -1;
        for (int i = 0; i < RECIPE_COUNT; i++) if (RECIPES[i].out == IT_CORDAGE && RECIPES[i].in[0].item == IT_FIBER) cord = i;
        CHECK(cord >= 0 && !recipeKnown(kn, RECIPES[cord]));
        CHECK(kn.mark(IT_FIBER) && !kn.mark(IT_FIBER) && recipeKnown(kn, RECIPES[cord]));
    }
    // saplings know their trees, and leaves their saplings
    BlockId log, leaf;
    int kind;
    CHECK(Gen::saplingTree(B_BIRCH_SAPLING, log, leaf, kind) && log == B_BIRCH_LOG && leaf == B_BIRCH_LEAVES);
    CHECK(Gen::leafSapling(B_LEAVES) == B_OAK_SAPLING && Gen::leafSapling(B_STONE) == B_AIR);
}


// ---------------- the content framework (content.h) ----------------
// A small chunk of its own (ids 7990-7999 and blocks 4090-4095 are kept for tests).
static const CItem T_ITEMS[] = {
    cMat(7990, "t_board", "Test board", IC_PLANK, 0xa07040, "A test material"),
    cFood(7991, "", "Test bun", IC_FOOD, 0xd0a060, food(20, 0, 15), "A test food").left(IT_POT),
    cFuel(7992, "", "Test coke", IC_LUMP, 0x303030, 120, 3, "A hot test fuel"),
    cTool(7993, "", "Test steel pick", IC_TOOL, 0xb0b8c0, TOOL_HAMMER, 5, 900, "A test tool"),
    cPlace(7994, "t_lamp", "Test lamp", 4090, "A test lamp"),
    cPlace(7995, "", "Test furnace", 4091, "A test PROCESS station"),
    cMat(7996, "", "Test ash", IC_POWDER, 0xc0c0c0, "A test byproduct").group("testdust"),
    cMed(7997, "", "Test salve", IC_JAR, 0x60a040, surv::S_WOUND, "A test medicine"),
};
static const CBlock T_BLOCKS[] = {
    {4090, 7994, "Test lamp", CF_SMALL, CT(CT_LAMP, 0xe0b040), CT(CT_LAMP, 0xe0b040), 0.3f, TOOL_NONE, 13},
    {4091, 7995, "Test furnace", CF_CUBE, CT(CT_BRICK, 0x904030), CT(CT_MACHINE, 0x605850), 3.0f, TOOL_HAMMER},
};
static const CRecipe T_RECIPES[] = {
    {"Test boards", 7990, 2, {{"planks", 1}, {IT_STICK, 1}}, AT_HAND, TOOL_KNIFE},
    {"Test lamp", "t_lamp", 1, {{"t_board", 2}, {"#testdust", 1}}, AT_BENCH},
    {"Waits for others", 7990, 1, {{"no_such_item", 1}}, AT_HAND},
};
static const CStation T_STATIONS[] = {
    {7995, ST_PROCESS, "Test furnace", "Bakes boards.", 1, true, 0},
};
static const CProc T_PROCS[] = {
    {7995, {{"t_board", 2}}, 7991, 1, 10.0f, 3, 7996, 1, "Bake"},
    {AT_CAMPFIRE, {{7990, 1}}, 7996, 1, 5.0f},
};
CONTENT_CHUNK(tests, CONTENT_ARR(T_ITEMS), CONTENT_ARR(T_BLOCKS), CONTENT_ARR(T_RECIPES), CONTENT_ARR(T_STATIONS), CONTENT_ARR(T_PROCS));

static void testContent() {
    contentInit();
    // the registry and the game's hooks
    CHECK(contentCount() >= 8);
    CHECK(validItem(7990) && strcmp(itemName(7990), "Test board") == 0 && stackMax(7990) == 64);
    CHECK(!validItem(7998) && !validItem(4999) && contentItem(7998) == nullptr);  // (unused ids are not items)
    CHECK(itemBlock(7994) == 4090 && BLOCKS[4090].drop == 7994 && blockEmit(4090) == 13 && !isStation(4090));
    CHECK(isStation(4091) && contentStationAt(4091) != nullptr && solidBlock(4091) && opaqueBlock(4091));
    CHECK(toolKind(7993) == TOOL_HAMMER && toolTier(7993) == 5 && toolLife(7993) == 900 && stackMax(7993) == 1);
    CHECK(toolSpeed(7993, B_STONE) > toolSpeed(IT_IRON_PICK, B_STONE));
    CHECK(surv::foodOf(7991) != nullptr && surv::foodOf(7991)->hunger == 20 && contentLeftover(7991) == IT_POT);
    CHECK(contentCures(7997) == surv::S_WOUND && surv::foodOf(7997) != nullptr);
    int heat = 0;
    CHECK(contentFuelSecs(7992, &heat) == 120 && heat == 3 && contentFuelSecs(IT_CHARCOAL, &heat) > 0 && heat == 2);
    CHECK(contentResolve(CRef("t_board")) == 7990 && contentResolve(CRef("cord")) == IT_CORDAGE && contentResolve(CRef("no_such_item")) == -1);
    CHECK(contentInGroup(contentResolve(CRef("#log")), IT_BIRCH_LOG) && contentInGroup(contentResolve(CRef("#testdust")), 7996));
    CHECK(contentTile(CT(CT_LAMP, 0xe0b040)) >= CONTENT_TILE0 && contentTile(CT(CT_LAMP, 0xe0b040)) < CONTENT_TILE_END);
    {   // icons and tiles have pixels
        uint8_t px[16 * 16 * 4];
        int on = 0;
        contentIconPixels(7990, px);
        for (int i = 0; i < 256; i++) on += px[i * 4 + 3] > 0;
        CHECK(on > 20);
        contentTilePixels(BLOCKS[4091].top, px);
        CHECK(px[3] == 255);
    }
    bool waits = false;
    for (auto& u : contentUnresolved()) if (u.find("no_such_item") != std::string::npos) waits = true;
    CHECK(waits);  // a recipe naming an item no chunk makes is held back, not broken
    // every registered chunk: items, blocks, recipes and stations hang together
    for (int id = CONTENT_ITEM0; id < CONTENT_ITEM_END; id++) {
        const CItem* c = contentItem(id);
        if (!c) continue;
        CHECK(validItem(id) && itemName(id)[0] && stackMax(id) >= 1);
        if (c->block >= 0) {
            bool ok = itemBlock(id) == c->block && BLOCKS[c->block].name && BLOCKS[c->block].drop == id;
            if (!ok) printf("  content item %d (%s): its block %d doesn't place or give it back\n", id, c->name, c->block);
            CHECK(ok);
        }
    }
    for (auto& r : contentRecipes()) CHECK(validItem(r.out) && r.outN > 0);
    for (auto& r : contentProcs()) CHECK(validItem(r.out) && r.secs > 0);
    // crafting from the pack: all or nothing, nothing made or lost
    std::vector<int> hand, bench;
    contentRecipesAt(AT_HAND, hand);
    contentRecipesAt(AT_BENCH, bench);
    int boards = -1, lamp = -1;
    for (int i : hand) if (contentRecipes()[i].out == 7990) boards = i;
    for (int i : bench) if (contentRecipes()[i].out == 7994) lamp = i;
    CHECK(boards >= 0 && lamp >= 0);
    Pack p;
    p.clear();
    p.add(IT_PLANKS, 3);
    p.add(IT_STICK, 3);
    std::string msg;
    CHECK(contentCraftBlocked(p, boards) != nullptr && !contentCraft(p, boards, msg));  // no knife
    CHECK(p.count(IT_PLANKS) == 3 && p.count(7990) == 0);
    p.add(IT_KNIFE, 1);
    CHECK(contentCraft(p, boards, msg) && p.count(IT_PLANKS) == 2 && p.count(IT_STICK) == 2 && p.count(7990) == 2 && p.count(IT_KNIFE) == 1);
    CHECK(contentCraftBlocked(p, lamp) != nullptr);  // no ash yet
    p.add(7996, 1);
    CHECK(contentCraft(p, lamp, msg) && p.count(7990) == 0 && p.count(7996) == 0 && p.count(7994) == 1);
    // a full pack: the recipe is refused and nothing changes
    Pack f;
    f.clear();
    for (int i = 0; i < PACK; i++) f.s[i] = Slot{(int16_t)IT_FLINT, 64};
    f.s[0] = Slot{(int16_t)IT_PLANKS, 2}; f.s[1] = Slot{(int16_t)IT_STICK, 2}; f.s[2] = Slot{(int16_t)IT_KNIFE, 1};  // (none of them frees a slot)
    CHECK(contentCraftBlocked(f, boards) != nullptr && f.count(IT_PLANKS) == 2);
    // a PROCESS station: fuel, heat, a timer, a byproduct
    const CStation* st = contentStationAt(4091);
    CProcState s;
    s.in[0] = Slot{7990, 5};
    CHECK(contentProcTick(*st, s, 1, true) != nullptr);  // no fuel
    s.fuel = Slot{(int16_t)IT_CHARCOAL, 2};
    CHECK(contentProcTick(*st, s, 1, true) != nullptr && s.fuel.count == 2);  // charcoal is not hot enough (3)
    s.fuel = Slot{7992, 1};
    for (int t = 0; t < 25; t++) contentProcTick(*st, s, 1, true);
    CHECK(s.out[0].item == 7991 && s.out[0].count == 2 && s.out[1].item == 7996 && s.out[1].count == 2 && s.in[0].count == 1 && s.fuel.item < 0);
    CHECK(contentProcTick(*st, s, 1, false) != nullptr);  // its need not met: it waits
    float secs = 0;
    CHECK(contentCampfireOut(7990, &secs) == 7996 && secs == 5);
    // chunk b1: drops, a kiln, a heater, a station that makes from nothing
    {
        static auto one = []() { return 0.0f; };  // every chance hits
        std::vector<std::pair<int, int>> d;
        CHECK(contentDrops(B_ICE, IT_HAMMER, one, d) && d.size() == 1 && d[0].first == 5005);
        d.clear();
        CHECK(!contentDrops(B_ICE, -1, one, d) && d.empty());  // bare hands: the ice's own drop
        d.clear();
        CHECK(!contentDrops(B_HAZEL_LEAVES, -1, one, d) && d.size() == 1 && d[0].first == 5000);
        CHECK(contentHasTag(5021, "firestarter") && contentHasTag(5034, "umbrella") && contentHasTag(5081, "alkali"));
        const CStation* kiln = contentStationAt(3030);
        CHECK(kiln && kiln->type == ST_PROCESS);
        CProcState k;
        k.in[0] = Slot{(int16_t)blockItem(B_LIMESTONE), 1};
        k.fuel = Slot{(int16_t)IT_STICK, 8};
        CHECK(contentProcTick(*kiln, k, 1, true) != nullptr);  // sticks are not hot enough to burn lime
        k.fuel = Slot{(int16_t)IT_CHARCOAL, 4};
        for (int t = 0; t < 45; t++) contentProcTick(*kiln, k, 1, true);
        CHECK(k.out[0].item == 5073 && k.out[0].count == 2);
        const CStation* pan = contentStationAt(3003);
        CProcState sp;
        for (int t = 0; t < 125; t++) contentProcTick(*pan, sp, 1, true);
        CHECK(sp.out[0].item == 5012 && sp.out[0].count == 1);
        const CStation* hearth = contentStationAt(3052);
        CProcState h;
        h.fuel = Slot{(int16_t)IT_STICK, 2};
        contentProcTick(*hearth, h, 1, true);
        CHECK(h.burn > 0);  // a heater burns with nothing to cook
        const CStation* fp = contentStationAt(3061);
        CProcState f2;
        f2.in[0] = Slot{(int16_t)IT_RAW_MEAT, 1};
        f2.fuel = Slot{(int16_t)IT_STICK, 8};
        for (int t = 0; t < 20; t++) contentProcTick(*fp, f2, 1, true);
        CHECK(f2.out[0].item == IT_COOKED_MEAT);  // the fireplace runs the hearth's recipes
        Pack q;
        q.clear();
        q.add(IT_CORDAGE, 3);
        int rope = -1;
        for (int i = 0; i < (int)contentRecipes().size(); i++) if (contentRecipes()[i].out == 5024) rope = i;
        CHECK(rope >= 0 && contentCraft(q, rope, msg) && q.count(5024) == 1 && q.count(IT_CORDAGE) == 0);
    }
    printf("content: %d items, %d recipes, %d processes, %d painted tiles, %zu waiting\n", contentCount(), (int)contentRecipes().size(),
           (int)contentProcs().size(), contentTilesUsed(), contentUnresolved().size());
    for (auto& u : contentUnresolved()) if (u.find("tests:") != 0) printf("  %s\n", u.c_str());
}

int main() {
    for (uint32_t seed : {1u, 2u, 3u, 1234u, 98765u}) testStart(seed);
    testWorld();
    testSaveLoad();
    testPack();
    testCraftChain();
    testFarm();
    testWorldEdge();
    testSeasonsSpawns();
    testRareSights();
    testSurvival();
    testTools();
    testBuilding();
    testContent();
    printf("core tests: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}

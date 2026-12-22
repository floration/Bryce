// ============================================================================================================
// Headless self-test (dev builds only): Bryce.exe -selftest
// ============================================================================================================
// Runs the game's own rules with no window and no Vulkan, and writes selftest_report.txt next to the exe:
//   catalog   every item and block has a name; recipes resolve; stations and inputs are reachable
//   craft     every hand recipe, workbench option, anvil recipe and tech-tree recipe, made from a pack that holds
//             exactly its inputs and tool: the output must arrive and the inputs must be used
//   process   every process recipe run in its station until done; every campfire dish and smelter melt in the world
//   blocks    every block placed from its item by a right-click, used with an empty hand, then broken with the
//             right tool (the world ticks between): it must place, break and drop what it says
//   items     every item held and used: right-click on ground, water and air, left-click on stone, eaten if food
//   research  the pottery study loop (observe clay, shape, dry, fire, water-test, method), the field guide score
//   save      save the test world, load it back, compare
// A crash or a hang is written to the report and the test starts again after the step that failed.
// Everything is in this file and the BRYCE_SELFTEST blocks it adds elsewhere: build without -DBRYCE_SELFTEST
// (build.ps1 -Release) and none of it is in the exe.
#ifdef BRYCE_SELFTEST
#include "bryce.h"
#include "content.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstring>
#include <map>
#include <set>
void mobDropsSample(int kind, std::vector<int>& items);  // (mobs.cpp, self-test builds)
std::string tutorialStagesWalk();  // (tutorial.cpp)
bool voyageSeedProven();
void contentPlaced(int x, int y, int z);
extern float g_rain;

void (*g_sayHook)(const std::string& s, bool good) = nullptr;
extern float g_rain;

namespace {

// ---------------- the report ----------------
FILE* g_rep = nullptr;
std::string g_repPath;
volatile long g_stepNo = 0;
volatile DWORD g_stepTick = 0;
long g_resumeFrom = 0;
int g_crashes = 0;
std::string g_section, g_step;
std::string g_cmd;
int g_pass = 0;
std::vector<std::string> g_heard;  // say() lines during the current step

void rep(const char* fmt, ...) {
    char buf[4096];
    va_list a;
    va_start(a, fmt);
    vsnprintf(buf, sizeof buf, fmt, a);
    va_end(a);
    if (g_rep) { fputs(buf, g_rep); fflush(g_rep); }
}
void fail(const std::string& what) { rep("FAIL  [%s] %s: %s\n", g_section.c_str(), g_step.c_str(), what.c_str()); }
void warn(const std::string& what) { rep("WARN  [%s] %s: %s\n", g_section.c_str(), g_step.c_str(), what.c_str()); }
void sayHook(const std::string& s, bool) { if (g_heard.size() < 50) g_heard.push_back(s); }
bool heard(const char* part) {
    for (auto& s : g_heard) if (s.find(part) != std::string::npos) return true;
    return false;
}
std::string heardText() {
    std::string s;
    for (auto& h : g_heard) { if (!s.empty()) s += " | "; s += h; }
    return s;
}
// A numbered step: skipped when resuming after a crash. Returns false to skip.
bool step(const std::string& name) {
    g_stepNo++;
    g_step = name;
    g_stepTick = GetTickCount();
    g_heard.clear();
    return g_stepNo >= g_resumeFrom;
}
void section(const char* name) { g_section = name; rep("\n== %s\n", name); }
std::string nm(int item) { return item >= 0 ? std::string(itemName(item)) + " (" + std::to_string(item) + ")" : std::string("nothing"); }
std::string bn(int b) { return std::string(BLOCKS[b].name ? BLOCKS[b].name : "?") + " (block " + std::to_string(b) + ")"; }

// ---------------- crash and hang: note it, start again after the step ----------------
void relaunch() {
    if (g_crashes >= 40) { rep("STOP  too many crashes: the rest is not tested\n"); return; }
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string cmd = std::string("\"") + exe + "\" -selftest -resume " + std::to_string(g_stepNo + 1) + " -crashes " + std::to_string(g_crashes + 1);
    if (const char* q = strstr(g_cmd.c_str(), "-only ")) { char w[64] = {}; sscanf(q + 6, "%63s", w); cmd += std::string(" -only ") + w; }
    STARTUPINFOA si{sizeof si};
    PROCESS_INFORMATION pi{};
    if (CreateProcessA(nullptr, (char*)cmd.c_str(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        if (g_rep) fclose(g_rep);
        g_rep = nullptr;
        WaitForSingleObject(pi.hProcess, INFINITE);  // (so a console that started us waits for the whole run)
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        ExitProcess(code);
    }
}
LONG WINAPI crashed(EXCEPTION_POINTERS* e) {
    rep("CRASH [%s] %s: exception 0x%08lx at %p (step %ld)\n", g_section.c_str(), g_step.c_str(), e->ExceptionRecord->ExceptionCode,
        e->ExceptionRecord->ExceptionAddress, g_stepNo);
    relaunch();
    ExitProcess(3);
}
void terminated() {
    rep("CRASH [%s] %s: an uncaught C++ exception (step %ld)\n", g_section.c_str(), g_step.c_str(), g_stepNo);
    relaunch();
    ExitProcess(3);
}
DWORD WINAPI watchdog(void*) {
    for (;;) {
        Sleep(1000);
        long n = g_stepNo;
        if (n > 0 && GetTickCount() - g_stepTick > 30000 && n == g_stepNo) {
            rep("HANG  [%s] %s: no progress for 30 s (step %ld)\n", g_section.c_str(), g_step.c_str(), n);
            HANDLE self = GetCurrentProcess();
            relaunch();
            TerminateProcess(self, 4);
        }
    }
}

// ---------------- the world for the tests ----------------
constexpr int GRID = 24, SPACING = 4;
int g_ax = 0, g_az = 0, g_fy = 300;  // arena corner and floor height
std::vector<int> g_allItems;
int g_bestTool[5] = {-1, -1, -1, -1, -1};
int g_bestFuel[5] = {-1, -1, -1, -1, -1};

void resetPlayer() {
    PL.hp = 100;
    PL.air = 10;
    PL.vel = {0, 0, 0};
    uint8_t d = g_surv.diff;
    g_surv = surv::State{};
    g_surv.diff = d;
    g_surv.hunger = 60;
    g_surv.thirst = 60;
    g_screen = SCR_NONE;
    g_openKey = -1;
    g_spectator = false;
    g_rain = 0;
}
void closeScreens() {
    if (g_screen != SCR_NONE) craftGridReturn();
    g_screen = SCR_NONE;
    g_openKey = -1;
}
void clearPack() {
    PK.clear();
    for (auto& g : g_grid) g = Slot{};
    for (auto& a : g_armor) a = Slot{};
    PL.sel = 0;
}
// The world's updates without the creatures and the weather (as in the main loop).
void tick(float secs, bool rmbHeld = false) {
    const float dt = 0.05f;
    for (float t = 0; t < secs; t += dt) {
        g_time += dt;
        updateNeeds(dt, rmbHeld);
        updateKnown();
        updateArrows(dt);
        updateStations(dt);
        updateFires(dt);
        updateFarm(dt);
        updateTools(dt);
        updateHabitats(dt);
        updateMining(dt);
        updateSmelters(dt);
        contentWorldUpdate(dt);
        codexUpdate(dt);
        updateFluids(dt);
        if (PL.hp <= 0) break;
    }
}
void cellXZ(int i, int& x, int& z) {
    i %= GRID * GRID;
    x = g_ax + (i % GRID) * SPACING;
    z = g_az + (i / GRID) * SPACING;
}
// A clean cell: dirt floor (stone under), air above, nothing left from the last test.
void prepCell(int x, int z) {
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            for (int y = g_fy + 1; y <= g_fy + 6; y++) if (W.get(x + dx, y, z + dz) != B_AIR) W.set(x + dx, y, z + dz, B_AIR);
            W.set(x + dx, g_fy, z + dz, B_DIRT);
            W.set(x + dx, g_fy - 1, z + dz, B_STONE);
        }
    g_drops.clear();
    PL.pos = {x + 2.5, (double)g_fy + 1, z + 0.5};
    g_eye = PL.pos + dv3{0, P_EYE, 0};
}
// Look straight down onto block (x, y, z) from 2.6 blocks above its top.
void aimDown(int x, int y, int z) {
    g_eye = {x + 0.5, y + 3.6, z + 0.5};
    g_fwd = {0, -1, 0};
    PL.pitch = -1.55f;
}
void hold(int item, int n = 1) {
    PK.s[0] = item >= 0 ? Slot{(int16_t)item, (int16_t)std::min(n, stackMax(item))} : Slot{};
    PL.sel = 0;
}
void rmb(bool crouch = false) {
    updateInteract(0.3f, false, false, crouch);  // (the use cooldown passes)
    updateInteract(0.05f, false, true, crouch);
}
int packTotal() {
    int n = 0;
    for (auto& s : PK.s) if (s.item >= 0) n += s.count;
    return n;
}
int countAll(int item) {
    int n = PK.count(item);
    for (auto& d : g_drops) if (d.item == item) n += d.count;
    return n;
}

// ---------------- catalog ----------------
int g_groupMember(int ref) {
    static std::map<int, int> cache;
    auto it = cache.find(ref);
    if (it != cache.end()) return it->second;
    int m = -1;
    if (ref == ANY_LOG) m = IT_LOG;
    else for (int id : g_allItems) if (contentInGroup(ref, id)) { m = id; break; }
    cache[ref] = m;
    return m;
}
int member(int ref) { return ref >= 0 ? ref : g_groupMember(ref); }

void scanItems() {
    for (int id = 0; id < ITEM_BUILD_END; id++) {
        if (isDocItem(id)) continue;
        if (!validItem(id)) continue;
        g_allItems.push_back(id);
    }
    for (int id : g_allItems) {
        int k = toolKind(id);
        if (k > 0 && k < 5 && (g_bestTool[k] < 0 || toolTier(id) > toolTier(g_bestTool[k]))) g_bestTool[k] = id;
        int heat = 0;
        float secs = contentFuelSecs(id, &heat);
        if (secs > 0)
            for (int h = 1; h <= heat && h < 5; h++) {
                int hb = 0;
                if (g_bestFuel[h] < 0 || secs > contentFuelSecs(g_bestFuel[h], &hb)) g_bestFuel[h] = id;
            }
    }
}

void testCatalog() {
    section("catalog");
    if (!step("items")) return;
    rep("INFO  [catalog] %zu items, tools: axe %s, hammer %s, digger %s, knife %s\n", g_allItems.size(), nm(g_bestTool[1]).c_str(),
        nm(g_bestTool[2]).c_str(), nm(g_bestTool[3]).c_str(), nm(g_bestTool[4]).c_str());
    int notBuilt = 0;
    for (int id : g_allItems) {
        const char* n = itemName(id);
        if (!n || !*n || !strcmp(n, "?")) { g_step = "item " + std::to_string(id); fail("has no name"); }
        if (stackMax(id) <= 0) { g_step = nm(id); fail("stack size 0"); }
        if (const CItem* c = contentItem(id)) {
            if (c->desc && (strstr(c->desc, "not built yet") || strstr(c->desc, "Not built yet"))) notBuilt++;
            if (c->kind == CK_PLACE && contentItemBlock(id) == B_AIR) { g_step = nm(id); fail("a placeable item with no block"); }
        }
        g_pass++;
    }
    if (notBuilt) { g_step = "items"; warn(std::to_string(notBuilt) + " items still say \"not built yet\" in their description"); }
    step("blocks");
    for (int b = 1; b < BLOCK_MAX; b++) {
        const BlockDef& d = BLOCKS[b];
        if (!d.name) continue;
        g_step = bn(b);
        if (d.drop >= 0 && !validItem(d.drop) && !isDocItem(d.drop)) fail("drops item " + std::to_string(d.drop) + ", which does not exist");
        if (isContentBlock(b)) {
            const CBlock* cb = contentBlockDef(b);
            if (cb && cb->item >= 0 && !validItem(cb->item)) fail("its item " + std::to_string(cb->item) + " does not exist");
        }
        g_pass++;
    }
    step("unresolved");
    for (auto& u : contentUnresolved()) { g_step = "tech tree"; warn("unresolved: " + u); }
    // every station item named by a recipe has a station; every recipe input comes from somewhere
    step("stations");
    std::set<int> stationItems, made;
    for (int id : g_allItems) {
        BlockId b = itemBlock(id);
        if (b != B_AIR && contentStationAt(b)) stationItems.insert(id);
    }
    for (size_t i = 0; i < contentRecipes().size(); i++) {
        const CRecipeR& r = contentRecipes()[i];
        made.insert(r.out);
        if (r.at >= 0 && !stationItems.count(r.at)) { g_step = std::string("recipe ") + r.src->name; fail("made at " + nm(r.at) + ", which is not a placeable station"); }
    }
    for (auto& p : contentProcs()) {
        made.insert(p.out);
        if (p.out2 >= 0) made.insert(p.out2);
        if (p.at >= 0 && !stationItems.count(p.at)) { g_step = std::string("process ") + (p.src->name ? p.src->name : itemName(p.out)); fail("runs at " + nm(p.at) + ", which is not a placeable station"); }
    }
    for (int i = 0; i < RECIPE_COUNT; i++) made.insert(RECIPES[i].out);
    for (int i = 0; i < ANVIL_COUNT; i++) made.insert(ANVIL[i].out);
    for (int id : g_allItems) {
        int c = cookedOf(id);
        if (c >= 0) made.insert(c);
        bool hot;
        int s = smeltsTo(id, &hot);
        if (s >= 0) made.insert(s);
        BenchOpt o[64];
        int n = benchOptions(id, o, 64);
        for (int k = 0; k < n; k++) made.insert(o[k].out);
    }
    {
        BenchOpt o[64];
        int n = benchFixed(o, 64);
        for (int k = 0; k < n; k++) made.insert(o[k].out);
    }
    for (int b = 1; b < BLOCK_MAX; b++) if (BLOCKS[b].name && BLOCKS[b].drop >= 0) made.insert(BLOCKS[b].drop);
    {   // (v130) the gathering tables (bark, herbs, petals, resin...: every block with every tool) and what creatures leave
        static auto always = []() { return 0.0f; };
        int tools[] = {-1, g_bestTool[1], g_bestTool[2], g_bestTool[3], g_bestTool[4]};
        for (int b = 1; b < BLOCK_MAX; b++) {
            if (!BLOCKS[b].name) continue;
            for (int t : tools) {
                std::vector<std::pair<int, int>> ex;
                contentDrops((BlockId)b, t, always, ex);
                for (auto& e : ex) made.insert(e.first);
            }
        }
        std::vector<int> md;
        for (int i = 0; i < mobKindCount(); i++) mobDropsSample(mobKindByIndex(i), md);
        for (int it : md) made.insert(it);
        for (int it = IT_APPLE; it <= IT_BANANA; it++) made.insert(it);  // (picked from fruit trees: farm.cpp)
        made.insert(B_OBSIDIAN);   // (lava meets water: fluids.cpp)
        made.insert(IT_SHARDS);    // (a cracked firing: pottery_core.cpp)
        made.insert(6520);         // (an extinguisher once used: world_b3.cpp)
    }
    // inputs nothing makes or drops (they may still come from creatures or the content drop tables)
    std::set<int> orphan;
    for (auto& r : contentRecipes())
        for (int k = 0; k < 6; k++) if (r.inN[k] > 0 && r.in[k] >= 0 && !made.count(r.in[k]) && !isUniqueItem(r.in[k])) orphan.insert(r.in[k]);
    for (int o : orphan) { g_step = nm(o); warn("used by a recipe, but no recipe, process or block makes it (a creature or a gathering drop may)"); }
    {   // (v132) assembled parts keep their written counts at every difficulty (the balance pass grows bulk only)
        g_step = "balance";
        for (const char* t : {"seedkit", "scwire", "tinplate", "abrasive", "indu", "actcarbon", "chlorine", "ironware"}) {
            int id = contentResolve(CRef(t));
            for (auto& r : contentRecipes())
                for (int k = 0; k < 6; k++)
                    if (r.in[k] == id && r.inN[k] != r.src->in[k].n) fail(std::string(r.src->name) + " takes " + std::to_string(r.inN[k]) + " " + nm(id) + ", written " + std::to_string(r.src->in[k].n));
        }
    }
    {   // (v130) dead ends: items you can get that nothing takes in and that do nothing themselves (a list for review, not a warning)
        std::set<int> used, groups;
        auto use = [&](int ref) { if (ref == -1) return; if (ref >= 0) used.insert(ref); else groups.insert(ref); };
        for (auto& r : contentRecipes()) { for (int k = 0; k < 6; k++) if (r.inN[k] > 0) use(r.in[k]); if (r.toolItem >= 0) use(r.toolItem); }
        for (auto& p : contentProcs()) for (int k = 0; k < 2; k++) if (p.inN[k] > 0) use(p.in[k]);
        for (int i = 0; i < RECIPE_COUNT; i++) for (auto& g : RECIPES[i].in) if (g.n > 0) use(g.item == ANY_LOG ? IT_LOG : g.item);
        for (int i = 0; i < ANVIL_COUNT; i++) use(ANVIL[i].metal);
        FILE* df = fopen("selftest_deadends.txt", "w");
        int dead = 0;
        for (int id : made) {
            if (!validItem(id) || used.count(id)) continue;
            bool grouped = false;
            for (int g : groups) if (contentInGroup(g, id)) { grouped = true; break; }
            if (grouped) continue;
            int heat = 0;
            bool hot;
            if (itemBlock(id) != B_AIR || isBuildItem(id) || isToolItem(id) || isWeaponItem(id) || isArmorItem(id) || isDocItem(id)) continue;
            if (surv::foodOf(id) || contentFood(id) || contentFuelSecs(id, &heat) > 0 || cookedOf(id) >= 0 || smeltsTo(id, &hot) >= 0) continue;
            if (contentCures(id) >= 0 || contentWearPart(id) >= 0 || contentToolLife(id) > 0) continue;
            const CItem* c = contentItem(id);
            if (c && (c->kind != CK_MATERIAL)) continue;
            dead++;
            if (df) fprintf(df, "%d\t%s\t%s\n", id, itemName(id), c && c->desc ? c->desc : "");
        }
        if (df) fclose(df);
        rep("INFO  [catalog] %d items lead nowhere: nothing takes them in and they do nothing themselves (selftest_deadends.txt)\n", dead);
    }
}

// ---------------- crafting ----------------
bool givePack(int item, int n) {
    if (item < 0) return false;
    return PK.add(item, n) == 0;
}
void testCraft() {
    section("craft");
    // hand and bench recipes (recipes.cpp)
    for (int i = 0; i < RECIPE_COUNT; i++) {
        const Recipe& r = RECIPES[i];
        if (!step(std::string("recipe ") + r.name)) continue;
        clearPack();
        bool ok = true;
        for (auto& g : r.in) if (g.n > 0) ok &= givePack(g.item == ANY_LOG ? IT_LOG : g.item, g.n);
        if (r.tool != TOOL_NONE) { if (g_bestTool[r.tool] < 0) { fail("no tool item of the kind it needs"); continue; } ok &= givePack(g_bestTool[r.tool], 1); }
        if (!ok) { fail("its inputs don't fit in a pack"); continue; }
        // the grid finds it
        Slot grid[9];
        int gi = 0;
        for (auto& g : r.in) if (g.n > 0 && gi < 9) grid[gi++] = Slot{(int16_t)(g.item == ANY_LOG ? IT_LOG : g.item), (int16_t)g.n};
        int found[16];
        int nf = gridMatches(grid, 9, r.bench, found, 16);
        bool inGrid = false;
        for (int k = 0; k < nf; k++) if (found[k] == i) inGrid = true;
        if (!inGrid) fail("the crafting grid doesn't offer it when it holds the inputs" + std::string(nf ? std::string(" (it offers ") + RECIPES[found[0]].name + ")" : ""));
        int before = r.out == ID_NEW_NOTEBOOK ? 0 : PK.count(r.out);
        pot::Result res = craft(PK, i, g_pot);
        if (!res.ok) { fail("can't be made: " + res.msg); continue; }
        if (r.out != ID_NEW_NOTEBOOK && PK.count(r.out) != before + r.outN) { fail("made " + std::to_string(PK.count(r.out) - before) + " " + nm(r.out) + ", expected " + std::to_string(r.outN)); continue; }
        for (auto& g : r.in) if (g.n > 0 && g.item != ANY_LOG && g.item != r.out && PK.count(g.item) != 0) { fail("did not use up " + nm(g.item)); ok = false; }
        if (ok) g_pass++;
    }
    // tech-tree recipes (content.h)
    const auto& cr = contentRecipes();
    for (size_t i = 0; i < cr.size(); i++) {
        const CRecipeR& r = cr[i];
        if (!step(std::string("recipe ") + r.src->name + " -> " + nm(r.out))) continue;
        clearPack();
        bool ok = true, noItem = false;
        std::vector<std::pair<int, int>> given;
        for (int k = 0; k < 6; k++)
            if (r.inN[k] > 0) {
                int m = member(r.in[k]);
                if (m < 0) { fail("input " + contentRefName(r.in[k]) + " has no item"); noItem = true; break; }
                ok &= givePack(m, r.inN[k]);
                given.push_back({m, r.inN[k]});
            }
        if (noItem) continue;
        if (!ok) { fail("its inputs don't fit in a pack"); continue; }
        if (r.tool != TOOL_NONE) {
            int t = r.tool < 5 ? g_bestTool[r.tool] : -1;
            if (t < 0 || toolTier(t) < r.tier) { fail("needs a tool (kind " + std::to_string(r.tool) + " tier " + std::to_string(r.tier) + ") no item is"); continue; }
            givePack(t, 1);
        }
        if (r.toolItem != -1) {
            int m = member(r.toolItem);
            if (m < 0) { fail("needs " + contentRefName(r.toolItem) + ", which no item is"); continue; }
            givePack(m, 1);
        }
        if (const char* why = contentCraftBlocked(PK, (int)i)) { fail(std::string("blocked with every input in the pack: ") + why); continue; }
        int before = PK.count(r.out);
        std::string msg;
        if (!contentCraft(PK, (int)i, msg)) { fail("can't be made: " + msg); continue; }
        int got = PK.count(r.out) - before;
        bool selfIn = false;
        for (auto& g : given) if (g.first == r.out) selfIn = true;
        if (got != r.outN && !selfIn) { fail("made " + std::to_string(got) + ", expected " + std::to_string(r.outN)); continue; }
        for (auto& g : given) if (g.first != r.out && g.first != r.toolItem && PK.count(g.first) != 0 && member(r.toolItem) != g.first) { fail("did not use up " + nm(g.first)); ok = false; }
        if (ok) g_pass++;
    }
    // workbench: the fixed list and each material's shapes
    {
        BenchOpt fx[64];
        int n = benchFixed(fx, 64);
        std::vector<BenchOpt> all(fx, fx + n);
        for (int id : g_allItems) { BenchOpt o[64]; int m = benchOptions(id, o, 64); all.insert(all.end(), o, o + m); }
        for (auto& o : all) {
            if (!step(std::string("bench ") + nm(o.out) + " from " + nm(o.inItem))) continue;
            clearPack();
            givePack(o.inItem, o.inN);
            if (o.in2 >= 0) givePack(o.in2, o.in2N);
            if (o.tool == TOOL_SAW_ITEM) givePack(IT_SAW, 1);
            else if (o.tool > 0 && o.tool < 5) givePack(g_bestTool[o.tool], 1);
            if (const char* why = benchBlocked(o)) { fail(std::string("blocked: ") + why); continue; }
            int before = PK.count(o.out);
            if (!benchMake(o) || PK.count(o.out) - before != o.outN - (o.out == o.inItem ? o.inN : 0)) { fail("made " + std::to_string(PK.count(o.out) - before) + ", expected " + std::to_string(o.outN)); continue; }
            g_pass++;
        }
    }
    // the anvil
    for (int i = 0; i < ANVIL_COUNT; i++) {
        const AnvilRecipe& r = ANVIL[i];
        if (!step(std::string("anvil ") + r.name)) continue;
        clearPack();
        givePack(g_bestTool[TOOL_HAMMER], 1);
        givePack(r.metal, r.metalN);
        if (r.sticks) givePack(IT_STICK, r.sticks);
        if (const char* why = anvilBlocked(i)) { fail(std::string("blocked: ") + why); continue; }
        int before = countAll(r.out);
        anvilMake(i);
        if (countAll(r.out) != before + 1) { fail("nothing made"); continue; }
        if (PK.count(r.metal) != 0) { fail("metal not used"); continue; }
        g_pass++;
    }
}

// ---------------- processes ----------------
void testProcess() {
    section("process");
    const auto& procs = contentProcs();
    for (size_t i = 0; i < procs.size(); i++) {
        const CProcR& p = procs[i];
        if (p.at < 0) continue;  // (the campfire and smelter are tested in the world below)
        if (!step(std::string("process ") + (p.src->name ? p.src->name : itemName(p.out)) + " at " + nm(p.at))) continue;
        const CStation* st = contentStationAt(itemBlock(p.at));
        if (!st) { fail("no station for " + nm(p.at)); continue; }
        CProcState s;
        bool ok = true;
        for (int k = 0; k < 2; k++)
            if (p.inN[k] > 0) {
                int m = member(p.in[k]);
                if (m < 0) { fail("input has no item"); ok = false; break; }
                if (!contentProcInput(p.at, m)) { fail(nm(m) + " is not accepted in the input slots"); ok = false; break; }
                s.in[k] = Slot{(int16_t)m, (int16_t)std::min(p.inN[k], stackMax(m))};  // (exactly its inputs)
            }
        if (!ok) continue;
        if (st->fuel) {
            int h = std::max(0, (int)p.heat - (int)st->heatBonus);
            int f = g_bestFuel[std::max(1, std::min(4, h))];
            if (f < 0) { fail("no fuel burns hot enough (heat " + std::to_string(p.heat) + ")"); continue; }
            s.fuel = Slot{(int16_t)f, (int16_t)stackMax(f)};
        }
        int job = contentProcJob(*st, s);
        if (job < 0) { fail(std::string("the station picks no recipe from these inputs (status: ") + (contentProcTick(*st, s, 0, true) ?: "working") + ")"); continue; }
        if (job != (int)i) {  // another recipe with the same inputs runs first: this one can never be made this way
            const CProcR& o = procs[job];
            if (o.out != p.out) { warn("never runs: " + std::string(o.src->name ? o.src->name : itemName(o.out)) + " takes the same inputs first"); continue; }
        }
        float limit = p.secs * 3 + 120;
        const char* why = nullptr;
        for (float t = 0; t < limit; t += 0.25f) {
            why = contentProcTick(*st, s, 0.25f, true);
            if ((s.out[0].item == p.out || s.out[1].item == p.out) && (p.outN <= 0 || true)) break;
        }
        int got = (s.out[0].item == p.out ? s.out[0].count : 0) + (s.out[1].item == p.out ? s.out[1].count : 0);
        if (got <= 0) { fail(std::string("nothing came out after ") + std::to_string((int)limit) + " s" + (why ? std::string(" (status: ") + why + ")" : "")); continue; }
        g_pass++;
    }
    // campfire dishes and smelter melts, in the world
    int x, z;
    cellXZ(0, x, z);
    prepCell(x, z);
    int y = g_fy + 1;
    for (int id : g_allItems) {
        int c = cookedOf(id);
        if (c < 0) continue;
        if (!step("campfire " + nm(id))) continue;
        resetPlayer();
        W.set(x, y, z, B_CAMPFIRE);
        int64_t k = blockKey(x, y, z);
        g_fires[k] = Fire{};
        Fire& f = g_fires[k];
        f.fuel = Slot{(int16_t)IT_LOG, 32};
        if (!fireLight(k)) { fail("the campfire won't light"); continue; }
        f.lane[0] = Slot{(int16_t)id, 1};
        float lim = cookTime(id) * 2 + 10;
        for (float t = 0; t < lim && f.out[0].item < 0; t += 0.5f) updateFires(0.5f);
        if (f.out[0].item != c) { fail("cooked to " + nm(f.out[0].item) + ", expected " + nm(c)); continue; }
        g_pass++;
    }
    g_fires.erase(blockKey(x, y, z));
    W.set(x, y, z, B_AIR);
    int hotFuel = -1;
    for (int id : g_allItems) { bool hot = false; if (smeltFuel(id, &hot) > 0 && hot) { hotFuel = id; break; } }
    for (int id : g_allItems) {
        bool needHot = false;
        int out = smeltsTo(id, &needHot);
        if (out < 0) continue;
        if (!step("smelter " + nm(id))) continue;
        if (hotFuel < 0) { fail("no fuel burns hot"); continue; }
        W.set(x, y, z, B_SMELTER);
        int64_t k = blockKey(x, y, z);
        g_smelters[k] = Smelter{};
        Smelter& s = g_smelters[k];
        s.fuel = Slot{(int16_t)hotFuel, (int16_t)stackMax(hotFuel)};
        s.in[0] = Slot{(int16_t)id, 1};
        if (!smelterLight(k)) { fail(std::string("the smelter won't light: ") + (smelterStatus(k) ?: "")); continue; }
        for (float t = 0; t < 240 && s.out.item < 0; t += 0.5f) updateSmelters(0.5f);
        if (s.out.item != out) { fail("smelted to " + nm(s.out.item) + ", expected " + nm(out) + std::string(" (") + (smelterStatus(k) ?: "") + ")"); continue; }
        g_pass++;
    }
    g_smelters.erase(blockKey(x, y, z));
    W.set(x, y, z, B_AIR);
}

// ---------------- blocks ----------------
void testBlocks() {
    section("blocks");
    std::map<int, int> itemOf;  // block -> an item that places it
    for (int id : g_allItems) {
        BlockId b = isBuildItem(id) ? buildItemBlock(id) : itemBlock(id);
        if (b != B_AIR && !itemOf.count(b)) itemOf[b] = id;
    }
    int cell = 1, placed = 0, broke = 0, used = 0, unpowered = 0;
    for (int b = 1; b < BLOCK_MAX; b++) {
        const BlockDef& d = BLOCKS[b];
        if (!d.name || d.shape == SH_NONE) continue;
        if (isLiquid((BlockId)b) || isLava((BlockId)b) || BLOCKS[b].shape == SH_LIQUID) continue;
        if (!step("block " + bn(b))) { cell++; continue; }
        int x, z;
        cellXZ(cell++, x, z);
        prepCell(x, z);
        resetPlayer();
        clearPack();
        int y = g_fy + 1;
        // place it: from its item, by a right-click on the floor
        auto it = itemOf.find(b);
        bool fromItem = it != itemOf.end();
        if (fromItem) {
            hold(it->second, 4);
            aimDown(x, g_fy, z);
            rmb();
            BlockId now = W.get(x, y, z);
            if (now == B_AIR) {
                W.set(x, g_fy, z, B_STONE);  // (some things want stone, not soil)
                rmb();
                now = W.get(x, y, z);
                if (now == B_AIR) {  // on the side of a block (ladders, things hung on walls)
                    W.set(x, g_fy, z, B_DIRT);
                    W.set(x - 1, y, z, B_STONE);
                    g_eye = {x + 1.9, y + 0.5, z + 0.5};
                    g_fwd = {-1, 0, 0};
                    rmb();
                    now = W.get(x, y, z);
                    if (now == B_AIR) W.set(x - 1, y, z, B_AIR);
                }
                if (now == B_AIR) {  // (bags: a right-click opens them, crouch and right-click sets them down)
                    g_screen = SCR_NONE;  // (the plain right-click opened the bag)
                    hold(it->second, 4);
                    W.set(x, g_fy, z, B_DIRT);
                    aimDown(x, g_fy, z);
                    rmb(true);
                    now = W.get(x, y, z);
                    g_screen = SCR_NONE;
                }
                if (now == B_AIR) { warn("its item " + nm(it->second) + " didn't place it on dirt or stone" + (g_heard.empty() ? std::string("") : ": " + heardText())); W.set(x, y, z, (BlockId)b); }
            }
            if (W.get(x, y, z) != B_AIR) placed++;
        } else {
            W.set(x, y, z, (BlockId)b);
            if (isContentBlock(b)) contentPlaced(x, y, z);
        }
        BlockId at = W.get(x, y, z);
        closeScreens();
        tick(0.5f);
        if (PL.hp <= 0) { fail("placing it killed the player: " + heardText()); continue; }
        // use it with an empty hand
        clearPack();
        g_heard.clear();
        at = W.get(x, y, z);
        if (at != B_AIR) {
            aimDown(x, y, z);
            rmb();
            bool opened = g_screen != SCR_NONE;
            if (opened || !g_heard.empty()) used++;
            if (const CBlock* cb = contentBlockDef(at)) {
                if (cb->use == CU_STATION && !opened && heard("no power")) unpowered++;
                else if (cb->use == CU_STATION && !opened) fail("a station, but a right-click opens nothing" + (g_heard.empty() ? std::string("") : ": " + heardText()));
                if (cb->use == CU_STORAGE && !opened) fail("storage, but a right-click opens nothing");
            }
            if (heard("not built yet")) warn("using it: " + heardText());
            closeScreens();
            tick(0.25f);
        }
        // break it with the right tool
        at = W.get(x, y, z);
        if (at == B_AIR) { g_pass++; continue; }
        const BlockDef& ad = BLOCKS[at];
        if (ad.hardness < 0 || ad.hardness >= 1e6f) {  // (unbreakable: bedrock, geyser vents)
            W.set(x, y, z, B_AIR); g_pass++; continue; }
        int best = -1;
        float bestSp = 1;
        for (int k = 1; k < 5; k++) if (g_bestTool[k] >= 0) { float sp = toolSpeed(g_bestTool[k], at); if (sp > bestSp || (ad.needs == k)) { best = g_bestTool[k]; bestSp = sp; if (ad.needs == k) break; } }
        if (tierNeeded(at, x, y, z) > 1) best = g_bestTool[TOOL_HAMMER];
        hold(best);
        int dropItem = ad.drop;
        int before = dropItem >= 0 ? countAll(dropItem) : 0;
        int total0 = packTotal() + (int)g_drops.size();
        aimDown(x, y, z);
        float t = 0;
        g_heard.clear();
        for (; t < 120 && W.get(x, y, z) == at; t += 0.05f) {
            updateInteract(0.05f, true, false, false);
            if (best >= 0 && PK.s[0].item != best) hold(best);  // (a worn-out tool: a new one; bare hands: the drop may land in slot 0)
        }
        if (W.get(x, y, z) == at) { fail("didn't break in 120 s with " + nm(best) + (g_heard.empty() ? std::string("") : ": " + heardText())); W.set(x, y, z, B_AIR); continue; }
        broke++;
        tick(0.5f);
        if (dropItem >= 0 && canHarvest(best, at) && countAll(dropItem) <= before && packTotal() + (int)g_drops.size() <= total0)
            fail("broke with " + nm(best) + " but gave nothing (it should drop " + nm(dropItem) + ")" + (g_heard.empty() ? std::string("") : ": " + heardText()));
        else g_pass++;
        g_drops.clear();
    }
    g_section = "blocks";
    rep("INFO  [blocks] %d placed from their items, %d answered a right-click, %d broken; %d powered stations said they have no power (expected: nothing is wired in the test)\n", placed, used, broke, unpowered);
}

// ---------------- items in the hand ----------------
void testItems() {
    section("items");
    int x, z;
    cellXZ(GRID * GRID - 1, x, z);
    int eaten = 0, foods = 0;
    for (int id : g_allItems) {
        if (!step("use " + nm(id))) continue;
        prepCell(x, z);
        // water beside, stone and a log to hit
        W.set(x + 1, g_fy, z, B_WATER);
        W.set(x - 1, g_fy + 1, z, B_STONE);
        W.set(x, g_fy + 1, z - 1, B_LOG);
        resetPlayer();
        clearPack();
        hold(id, stackMax(id));
        // right-click: the ground, the water, the air, and hold it (eating takes a moment)
        aimDown(x, g_fy, z);
        rmb();
        closeScreens();
        aimDown(x + 1, g_fy, z);
        rmb();
        closeScreens();
        if (PK.s[0].item < 0) hold(id, stackMax(id));
        g_eye = {x + 0.5, (double)g_fy + 30, z + 0.5};
        g_fwd = {0, 1, 0};
        rmb();
        closeScreens();
        bool food = surv::foodOf(id) != nullptr;
        if (food) {
            foods++;
            g_surv.hunger = 30; g_surv.thirst = 30;
            hold(id, 4);
            aimDown(x, g_fy, z);
            int before = PK.count(id);
            updateInteract(0.3f, false, false);
            updateInteract(0.05f, false, true);
            for (float t = 0; t < 3; t += 0.05f) { updateInteract(0.05f, false, false); updateNeeds(0.05f, true); }
            if (PK.count(id) < before) eaten++;
            else if (!heard("full") && !heard("Full")) warn("held as food for 3 s but not eaten" + (g_heard.empty() ? std::string("") : ": " + heardText()));
            closeScreens();
        }
        // left-click the stone and the log for a moment (tools wear; weapons swing)
        if (PK.s[0].item < 0) hold(id, 1);
        g_eye = {x + 0.5, (double)g_fy + 1.6, z + 0.5};
        g_fwd = {-1, 0, 0};
        for (float t = 0; t < 1; t += 0.05f) updateInteract(0.05f, true, false);
        g_fwd = {0, 0, -1};
        for (float t = 0; t < 1; t += 0.05f) updateInteract(0.05f, true, false);
        closeScreens();
        tick(0.5f);
        if (PL.hp <= 0) warn("using it killed the player" + (g_heard.empty() ? std::string("") : ": " + heardText()));
        if (heard("not built yet")) warn("using it: " + heardText());
        g_pass++;
        g_drops.clear();
        W.set(x + 1, g_fy, z, B_DIRT);
        g_fires.clear();
    }
    rep("INFO  [items] %d foods, %d eaten when held\n", foods, eaten);
}

// ---------------- research: the pottery study loop, the field guide ----------------
void testResearch() {
    section("research");
    if (!step("pottery study to method")) return;
    resetPlayer();
    clearPack();
    int x, z;
    cellXZ(1, x, z);
    for (int i = 0; i < 5; i++) prepCell(x + i, z);
    int y = g_fy + 1;
    BlockId st[5] = {B_STUDY, B_POTBENCH, B_RACK, B_KILN, B_PINBOARD};
    for (int i = 0; i < 5; i++) W.set(x + i, y, z, st[i]);
    int nb = pot::newDoc(g_pot.docs, pot::NOTEBOOK, "Field notebook");
    PK.add(IT_CLAY, 4);
    PK.add(IT_LOG, 2);
    auto& t = g_store[blockKey(x, y, z)];
    t.resize(pot::TABLE_SLOTS);
    t[0] = Slot{(int16_t)nb, 1};
    t[1] = Slot{(int16_t)IT_CLAY, 1};
    PK.remove(IT_CLAY, 1);
    g_openKey = blockKey(x, y, z);
    g_openBlock = B_STUDY;
    studyNow();
    if (!pot::docFind(*docOfItem(nb), "obs:clay")) fail("studying clay wrote nothing in the notebook");
    PK.add(nb, 1);
    t[0] = Slot{};
    g_openKey = blockKey(x + 1, y, z);
    g_openBlock = B_POTBENCH;
    stationShape(1);
    if (PK.count(IT_POT_WET) != 1) { fail("the potter's bench shaped no pot"); return; }
    auto& rack = g_pot.racks[blockKey(x + 2, y, z)];
    PK.remove(IT_POT_WET, 1);
    pot::rackPut(rack, IT_POT_WET);
    for (int i = 0; i < 400; i++) pot::rackTick(rack, 1.0f, false);
    std::vector<Slot> dried = pot::rackDismantle(rack);
    if (dried.empty() || dried[0].item == IT_POT_WET) fail("the pot didn't dry on the rack in 400 s");
    auto& kiln = g_pot.kilns[blockKey(x + 3, y, z)];
    pot::kilnLoad(kiln, dried.empty() ? IT_POT_WET : dried[0].item);
    kiln.fuel = Slot{(int16_t)IT_LOG, 1};
    PK.remove(IT_LOG, 1);
    kiln.mode = pot::STEADY;
    pot::kilnStart(kiln);
    for (int i = 0; i < 400 && kiln.phase != pot::DONE; i++) pot::kilnTick(kiln, 1.0f, g_pot.trials);
    if (kiln.phase != pot::DONE) { fail("the kiln didn't finish in 400 s"); return; }
    pot::kilnTakeAll(kiln, PK);
    if (PK.count(IT_POT) != 1) warn("the firing gave no sound pot (a pot can crack: rerun to be sure)");
    pot::Result r = pot::waterTest(g_pot, carriedNotebook());
    if (!pot::docHasMethod(*docOfItem(nb))) warn("no method written after one firing: " + r.msg);
    else g_pass++;
    closeScreens();
}
void testGuide() {
    g_section = "research";
    step("field guide");
    int best = 0, score = codexScore(&best);
    rep("INFO  [research] field guide: %d of %d points after the block tests (biomes, caves and creatures need travel)\n", score, best);
}

// ---------------- the climb and the seed line (v132) ----------------
// A platform of earth over stone, open to the sky, w blocks each side of (cx, cz), top at y.
static void platform(int cx, int cz, int y, int w) {
    for (int z = cz - w; z <= cz + w; z++)
        for (int x = cx - w; x <= cx + w; x++) {
            for (int yy = y + 1; yy <= y + 10; yy++) if (W.get(x, yy, z) != B_AIR) W.set(x, yy, z, B_AIR);
            W.set(x, y, z, B_DIRT);
            for (int d = 1; d <= 4; d++) W.set(x, y - d, z, B_STONE);
        }
}
static int seedsNear(int cx, int cy, int cz, int r) {
    int n = 0;
    for (int z = cz - r; z <= cz + r; z++)
        for (int x = cx - r; x <= cx + r; x++)
            if (W.get(x, cy, z) == (BlockId)3930) n++;
    return n;
}
void testClimb() {
    section("climb");
    // the seed line: planted on open level ground it should raise a daughter and a granddaughter by itself
    bool provenBefore = voyageSeedProven();
    auto runLine = [&](const char* what, bool forest) {
        step(what);
        int cx = g_ax + 400 + (forest ? 200 : 0), cz = g_az + 400, y = g_fy;
        platform(cx, cz, y, 70);
        if (forest)  // (every spot but the seed's own covered by trees: it must clear its own patch)
            for (int z = cz - 70; z <= cz + 70; z += 2)
                for (int x = cx - 70; x <= cx + 70; x += 2)
                    if (std::abs(x - cx) > 2 || std::abs(z - cz) > 2) for (int h = 1; h <= 4; h++) W.set(x, y + h, z, B_LOG);
        W.set(cx, y + 1, cz, (BlockId)3930);
        contentPlaced(cx, y + 1, cz);
        PL.pos = {cx + 0.5, (double)y + 1, cz + 3.5};
        int n = 0;
        for (int t = 0; t < 4000 && n < 3; t++) {
            g_time += 0.5;
            contentWorldUpdate(0.5f);
            if (t % 20 == 0) n = seedsNear(cx, y + 1, cz, 70) ;
        }
        n = 0;
        for (int dy = -1; dy <= 3; dy++) n += seedsNear(cx, y + dy, cz, 70);
        if (n < 3) fail(std::string("after 2000 s the line has ") + std::to_string(n) + " seeds, expected 3 (a daughter and a granddaughter)");
        else g_pass++;
    };
    runLine("seed line on open ground", false);
    if (!provenBefore && !voyageSeedProven()) fail("the line raised two generations but the seed is not proven");
    runLine("seed line in a forest (clears its own patch)", true);
    step("power: a windmill turns a cotton gin; a solar panel lights a carbon lamp by day, not by night");
    {
        int cx = g_ax + 300, cz = g_az + 700, y = g_fy;
        platform(cx, cz, y, 6);
        float tod = g_tod, rain = g_rain;
        g_rain = 0;
        g_tod = 0.5f;
        auto tick = [&]() { for (int i = 0; i < 6; i++) { g_time += 0.5; contentWorldUpdate(0.5f); } };
        // mechanical: a windmill beside the gin, under the open sky
        W.set(cx, y + 1, cz, (BlockId)3602); contentPlaced(cx, y + 1, cz);
        W.set(cx + 1, y + 1, cz, (BlockId)3624); contentPlaced(cx + 1, y + 1, cz);
        tick();
        const CStation* st = contentStationAt(3624);
        if (!st || !contentNeedMet(*st, cx + 1, y + 1, cz)) fail("a cotton gin beside a windmill has no power");
        else g_pass++;
        // electric: a solar panel beside a carbon lamp
        W.set(cx, y + 1, cz + 4, (BlockId)3970); contentPlaced(cx, y + 1, cz + 4);
        W.set(cx + 1, y + 1, cz + 4, (BlockId)3808); contentPlaced(cx + 1, y + 1, cz + 4);
        tick();
        BlockId lit = W.get(cx + 1, y + 1, cz + 4);
        g_tod = 0.02f;
        tick();
        BlockId dark = W.get(cx + 1, y + 1, cz + 4);
        if (lit != (BlockId)3809) fail("a carbon lamp beside a solar panel did not light by day (block " + std::to_string(lit) + ")");
        else if (dark != (BlockId)3808) fail("the carbon lamp stayed lit at night with no battery");
        else g_pass++;
        g_tod = tod; g_rain = rain;
    }
    step("wild bees sting without a veil or smoker");
    {
        Slot keepArmor[4]; memcpy(keepArmor, g_armor, sizeof keepArmor); float hp0 = PL.hp; bool spec = g_spectator; g_spectator = false;
        for (auto& a : g_armor) a = Slot{};
        PL.hp = 100; beeSting(false);
        if (!(PL.hp < 100)) fail("taking a wild bee nest bare-faced does not sting");
        int veil = contentResolve(CRef("beeveil"));
        g_armor[0] = Slot{(int16_t)veil, 1, 0};
        PL.hp = 100; beeSting(false);
        if (PL.hp < 100) fail("the bee veil does not keep the bees off");
        memcpy(g_armor, keepArmor, sizeof keepArmor); PL.hp = hp0; g_spectator = spec;
        g_pass++;
    }
    step("first-steps recipes show up as you find things");
    {
        Known keep = g_known;
        g_known = Known{};
        auto known = [&](const char* name) {
            for (int i = 0; i < RECIPE_COUNT; i++) if (!strcmp(RECIPES[i].name, name)) return recipeKnown(g_known, RECIPES[i]);
            fail(std::string("no recipe called ") + name);
            return false;
        };
        int nStart = 0;
        for (int i = 0; i < RECIPE_COUNT; i++) nStart += recipeKnown(g_known, RECIPES[i]);
        for (int it : {IT_FLINT, IT_STICK, IT_FIBER, IT_STONE, IT_REED}) g_known.mark(it);
        for (const char* n : {"Flint knife", "Cordage", "Campfire"}) if (!known(n)) fail(std::string(n) + " is not offered after holding its parts");
        g_known.mark(IT_CORDAGE);
        if (!known("Stone axe")) fail("Stone axe is not offered after holding flint, sticks and cordage");
        g_known.mark(IT_KNIFE);
        if (!known("Thatch")) fail("Thatch is not offered after holding reeds and a knife");
        g_known.mark(IT_HIDE); g_known.mark(IT_FUR_PELT);
        if (!known("Bedroll") || !known("Fur bedroll")) fail("a bedroll is not offered after holding hides, fur and fibre");
        rep("INFO  [climb] %d hand and bench recipes known with empty hands\n", nStart);
        g_known = keep;
        g_pass++;
    }
    step("stage tracker 1 to 15");
    std::string err = tutorialStagesWalk();
    if (!err.empty()) fail(err); else g_pass++;
}

// ---------------- the start (v132) ----------------
// What the first metal needs lies a short walk from the start in every world: fireclay, tin and copper.
void testStart() {
    section("start");
    step("first metal near the start");
    v3 sp = W.gen.spawnPoint();
    int sx = (int)std::floor(sp.x), sz = (int)std::floor(sp.z);
    int found[3] = {0, 0, 0};
    const BlockId want[3] = {B_FIRECLAY, B_TIN_GRAVEL, B_MALACHITE};
    for (int z = sz - 32; z <= sz + 32; z++)
        for (int x = sx - 32; x <= sx + 32; x++) {
            int top = W.gen.surface(x, z);
            for (int y = top - 3; y <= top + 1; y++) {
                BlockId b = W.get(x, y, z);
                for (int i = 0; i < 3; i++) if (b == want[i]) found[i]++;
            }
        }
    const char* nm3[3] = {"fireclay", "tin gravel", "malachite"};
    for (int i = 0; i < 3; i++) if (!found[i]) fail(std::string("no ") + nm3[i] + " within 32 blocks of the start");
    rep("INFO  [start] within 32 blocks: %d fireclay, %d tin gravel, %d malachite\n", found[0], found[1], found[2]);
}

// ---------------- the voyage (v132): launch, land, the first batch, and home ----------------
void testVoyage() {
    section("voyage");
    step("launch a proven seed");
    {   // (a world folder of its own: the save test leaves a deliberately unreadable save in its folder)
        std::string dir = g_dir + "selftest_voyage\\";
        CreateDirectoryA(dir.c_str(), nullptr);
        DeleteFileA((dir + "world.sav").c_str());
        DeleteFileA((dir + "dest.sav").c_str());
        g_worldDir = dir;
        g_saveFile = "world.sav";
    }
    if (!voyageSeedProven()) voyageDevKit(true);
    int cx = g_ax + 600, cz = g_az + 400, y = g_fy;
    platform(cx, cz, y, 6);
    W.set(cx, y + 1, cz, (BlockId)3942); contentPlaced(cx, y + 1, cz);
    PL.pos = {cx + 2.5, (double)y + 1, cz + 0.5};
    bool smoke = g_smoke;
    g_smoke = false;  // (the worlds are saved and loaded for real across the jump)
    struct Back { bool& r; bool v; ~Back() { r = v; } } back{g_smoke, smoke};
    voyageShip(cx, y + 1, cz);
    voyageShip(cx, y + 1, cz);  // (the second click confirms)
    if (g_screen != SCR_VOYAGE) { fail("the ship did not take off"); return; }
    voyageArrive();
    if (!voyageAway()) { fail("the ship did not land on the other world"); return; }
    g_pass++;
    step("the landed seed makes its first batch");
    int t = 0;
    for (; t < 20000 && !voyageWon(); t++) {  // (up to 10,000 s of world time, in half seconds)
        g_time += 0.5;
        g_tod = std::fmod(g_tod + 0.5f / surv::DAY_LEN, 1.0f);
        contentWorldUpdate(0.5f);
    }
    if (!voyageWon()) fail("no first batch after 10,000 s on the new world");
    else { g_pass++; rep("INFO  [voyage] the first batch came after %d s on the new world\n", t / 2); }
    g_screen = SCR_NONE;
    step("fly home");
    int sx = 0, sy = 0, sz = 0;
    bool found = false;
    for (int dz = -40; dz <= 40 && !found; dz++)
        for (int dx = -40; dx <= 40 && !found; dx++)
            for (int dy = -20; dy <= 20 && !found; dy++) {
                int x = (int)std::floor(PL.pos.x) + dx, yy = (int)std::floor(PL.pos.y) + dy, z = (int)std::floor(PL.pos.z) + dz;
                if (W.get(x, yy, z) == (BlockId)3942) { sx = x; sy = yy; sz = z; found = true; }
            }
    if (!found) { fail("no ship stands near where you landed"); return; }
    voyageShip(sx, sy, sz);
    voyageShip(sx, sy, sz);
    if (voyageAway()) fail("the ship did not fly home");
    else g_pass++;
    g_screen = SCR_NONE;
}

// ---------------- canvas walls (v130) ----------------
void testCanvas() {
    section("canvas");
    step("joined panels");
    int x, z;
    cellXZ(2, x, z);
    prepCell(x, z);
    int y = g_fy + 1;
    const BlockId CV = (BlockId)3785;
    for (int dx = -1; dx <= 1; dx++) W.set(x + dx, y, z, CV);
    for (int dx = -1; dx <= 0; dx++) W.set(x + dx, y + 1, z, CV);
    if (!canvasOpen(x - 1, y, z) || g_canvasView.w != 3 || g_canvasView.h != 1) fail("the bottom row should open as 3 x 1, got " + std::to_string(g_canvasView.w) + " x " + std::to_string(g_canvasView.h));
    if (!canvasOpen(x, y + 1, z) || g_canvasView.w != 2 || g_canvasView.h != 2 || g_canvasView.x0 != x - 1 || g_canvasView.ytop != y + 1)
        fail("the top row should open as the 2 x 2 block, got " + std::to_string(g_canvasView.w) + " x " + std::to_string(g_canvasView.h));
    canvasSet(CANVAS_RES + 1, CANVAS_RES + 2, 0x801f);  // (the lower right panel: x, y)
    const uint16_t* p = canvasPanel(x, y, z, false);
    if (!p || p[2 * CANVAS_RES + 1] != 0x801f) fail("a pixel did not land on the right panel");
    if (canvasGet(CANVAS_RES + 1, CANVAS_RES + 2) != 0x801f) fail("a pixel did not read back");
    step("breaking a panel");
    W.set(x, y, z, B_AIR);
    canvasBroken(x, y, z, CV);
    if (canvasPanel(x, y, z, false)) fail("a broken panel kept its picture");
    if (g_screen == SCR_CANVAS) fail("the easel stayed open on a broken wall");
    canvasOpen(x - 1, y + 1, z);
    canvasSet(0, 0, 0xfc00);  // (left for the save test to carry)
    closeScreens();
    g_screen = SCR_NONE;
}

// ---------------- save and load ----------------
// Each part's bytes, sorted (a map saves its entries in whatever order it holds them; the same entries give the same bytes).
std::vector<std::pair<std::string, std::string>> partPrints() {
    std::vector<std::pair<std::string, std::string>> v;
    if (!savePartBytes(v)) fail("the parts could not be written to compare");
    for (auto& p : v) std::sort(p.second.begin(), p.second.end());
    return v;
}
// What came back from a load against what was saved: every part, the pack, a placed block, a station's progress.
void compareParts(const std::vector<std::pair<std::string, std::string>>& before, const char* what, const std::set<std::string>& skip = {}) {
    auto after = partPrints();
    for (size_t i = 0; i < before.size() && i < after.size(); i++) {
        if (skip.count(before[i].first.substr(0, 4))) continue;
        if (before[i].second.size() != after[i].second.size())
            fail(std::string(what) + ": " + before[i].first + " came back with " + std::to_string(after[i].second.size()) + " bytes, saved " + std::to_string(before[i].second.size()));
        else if (before[i].second != after[i].second)
            fail(std::string(what) + ": " + before[i].first + " came back different");
    }
}
void testSave() {
    section("save");
    std::string dir = g_dir + "selftest_world\\";
    CreateDirectoryA(dir.c_str(), nullptr);
    g_worldDir = dir;
    int x = 0, z = 0;
    int64_t pk = 0;
    std::vector<std::pair<std::string, std::string>> before;
    // Something in every part, so a part that loses data shows (v117: the save soak test)
    auto fill = [&]() {
        resetPlayer();
        clearPack();
        PK.add(IT_LOG, 7);
        PK.add(g_bestTool[TOOL_AXE], 1);
        cellXZ(2, x, z);
        prepCell(x, z);
        int y = g_fy + 1;
        W.set(x, y, z, B_COBBLE);
        g_armor[0] = Slot{(int16_t)IT_LOG, 1, 0};
        Fire fr; fr.burn = 33; fr.fuel = Slot{(int16_t)IT_LOG, 2, 0}; g_fires[blockKey(x + 1, y, z)] = fr;
        Smelter sm; sm.burn = 12; sm.prog = 0.25f; sm.in[0] = Slot{(int16_t)IT_LOG, 3, 0}; g_smelters[blockKey(x + 2, y, z)] = sm;
        pk = blockKey(x + 3, y, z);
        CProcState ps; ps.in[0] = Slot{(int16_t)IT_LOG, 4, 0}; ps.prog = 0.5f; ps.burn = 9; ps.burnMax = 20; g_cproc[pk] = ps;
        MapPin pin{}; pin.x = x; pin.z = z; pin.colour = 2; strcpy(pin.name, "selftest"); g_pins.push_back(pin);
        g_known.mark(IT_LOG);
        g_hasBed = false;
        farmWater(x, y - 1, z);
        g_store[blockKey(x + 4, y, z)] = {Slot{(int16_t)IT_LOG, 5, 0}};
        g_drops.push_back(Drop{dv3(x + 0.5, y + 1.0, z + 0.5), IT_LOG, 6, 0});
    };
    auto checkBack = [&](const char* what) {
        if (PK.count(IT_LOG) != 7) fail(std::string(what) + ": the pack came back with " + std::to_string(PK.count(IT_LOG)) + " logs, not 7");
        if (W.get(x, g_fy + 1, z) != B_COBBLE) fail(std::string(what) + ": a placed block was lost: " + bn(W.get(x, g_fy + 1, z)));
    };
    auto wipe = [&]() {
        PK.clear();
        W.set(x, g_fy + 1, z, B_AIR);
        W.reset(W.gen.seed);
    };

    if (step("save and reload")) {
        fill();
        before = partPrints();
        g_smoke = false;  // (saveGame skips smoke runs)
        bool saved = saveGame();
        g_smoke = true;
        if (!saved) fail("saveGame failed");
        else {
            wipe();
            if (!loadGame()) fail("loadGame failed (result " + std::to_string(g_loadResult) + ")");
            else {
                checkBack("this version");
                compareParts(before, "this version");
                auto it = g_cproc.find(pk);
                if (it == g_cproc.end()) fail("a station's contents were lost");
                else if (it->second.prog != 0.5f || it->second.job != -2) fail("a station came back with progress " + std::to_string(it->second.prog) + " (job " + std::to_string(it->second.job) + ")");
                g_pass++;
            }
        }
    }
    if (step("a v116 (version 7) save loads")) {
        fill();
        before = partPrints();
        if (!saveGameAs(7)) fail("could not write a version 7 save");
        else {
            wipe();
            if (!loadGame()) fail("a version 7 save did not load (result " + std::to_string(g_loadResult) + ")");
            else {
                checkBack("version 7");
                compareParts(before, "version 7");
                g_pass++;
            }
        }
    }
    if (step("a v78-v112 (version 6) save loads")) {
        fill();
        before = partPrints();
        if (!saveGameAs(6)) fail("could not write a version 6 save");
        else {
            wipe();
            if (!loadGame()) fail("a version 6 save did not load (result " + std::to_string(g_loadResult) + ")");
            else {
                checkBack("version 6");
                compareParts(before, "version 6", {"FARM", "TUTR"});  // (v6 had no first-steps goals, and its crops part no watered soil)
                g_pass++;
            }
        }
    }
    if (step("a newer save is left alone")) {
        std::string p = dir + "world.sav";
        if (FILE* f = fopen(p.c_str(), "r+b")) {
            uint32_t v = saveVersion() + 1;
            fseek(f, 4, SEEK_SET);
            fwrite(&v, 4, 1, f);
            fclose(f);
            if (loadGame()) fail("a save from a newer version loaded");
            else if (g_loadResult != LOAD_NEWER) fail("a newer save gave result " + std::to_string(g_loadResult) + ", not 'newer'");
            else g_pass++;
        } else fail("no world.sav to change");
    }
    g_cproc.erase(pk);
    g_pins.clear();
    g_worldDir.clear();
}

void summary() {
    if (g_rep) fclose(g_rep);
    g_rep = nullptr;
    int fails = 0, warns = 0, crashes = 0, hangs = 0;
    std::vector<std::string> lines;
    if (FILE* f = fopen(g_repPath.c_str(), "r")) {
        char line[4096];
        while (fgets(line, sizeof line, f)) {
            if (!strncmp(line, "FAIL", 4)) fails++;
            if (!strncmp(line, "WARN", 4)) warns++;
            if (!strncmp(line, "CRASH", 5)) crashes++;
            if (!strncmp(line, "HANG", 4)) hangs++;
        }
        fclose(f);
    }
    g_rep = fopen(g_repPath.c_str(), "a");
    rep("\n== summary\n%d failures, %d warnings, %d crashes, %d hangs (passes in the last run: %d)\n", fails, warns, crashes, hangs, g_pass);
    if (g_rep) fclose(g_rep);
    g_rep = nullptr;
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        if (FILE* c = fopen("CONOUT$", "w")) {
            fprintf(c, "\nBryce self-test: %d failures, %d warnings, %d crashes, %d hangs. Report: %s\n", fails, warns, crashes, hangs, g_repPath.c_str());
            fclose(c);
        }
    }
}

}  // namespace

// Bryce.exe -selftest [-only catalog|craft|process|blocks|items|research|save]  (-resume N: after a crash)
int runSelfTest(const char* cmdLine) {
    g_cmd = cmdLine;
    g_repPath = g_dir + "selftest_report.txt";
    if (const char* r = strstr(cmdLine, "-resume ")) g_resumeFrom = atol(r + 8);
    if (const char* c = strstr(cmdLine, "-crashes ")) g_crashes = atoi(c + 9);
    g_rep = fopen(g_repPath.c_str(), g_resumeFrom ? "a" : "w");
    if (!g_rep) return 2;
    SetUnhandledExceptionFilter(crashed);
    std::set_terminate(terminated);
    CreateThread(nullptr, 0, watchdog, nullptr, 0, nullptr);
    g_sayHook = sayHook;
    if (!g_resumeFrom) rep("Bryce self-test (headless). FAIL: broken; WARN: worth a look; INFO: counts.\n");
    else rep("\n-- started again after the crash, from step %ld --\n", g_resumeFrom);
    g_smoke = true;  // (no saves of the world, no sound)
    g_dev = true;
    pot::loadTuning((exeDir() + "pottery.cfg").c_str());
    genLiveInit("");
    newWorld(1, false);
    g_worldDir.clear();
    // the arena: a dirt floor high over the spawn, open to the sky
    dv3 sp = PL.pos;
    g_ax = (int)std::floor(sp.x) - GRID * SPACING / 2;
    g_az = (int)std::floor(sp.z) - GRID * SPACING / 2;
    g_fy = std::max(300, W.topSolid((int)sp.x, (int)sp.z) + 60);
    scanItems();
    std::string only;
    if (const char* o = strstr(cmdLine, "-only ")) { char w[64] = {}; sscanf(o + 6, "%63s", w); only = w; }
    auto want = [&](const char* s) { return only.empty() || only == s; };
    DWORD t0 = GetTickCount();
    if (want("catalog")) testCatalog();
    if (want("craft")) testCraft();
    if (want("process")) testProcess();
    if (want("research")) testResearch();
    if (want("blocks")) testBlocks();
    if (want("blocks") || want("research")) testGuide();
    if (want("items")) testItems();
    if (want("start") || want("save")) testStart();
    if (want("climb") || want("save")) testClimb();
    if (want("save")) { testCanvas(); testSave(); }
    if (want("voyage") || want("save")) testVoyage();
    rep("\n(this run took %.0f s)\n", (GetTickCount() - t0) / 1000.0);
    summary();
    return 0;
}
#endif

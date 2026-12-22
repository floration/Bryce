// Pacing: a bottom-up timing of the campaign from the game's own recipe and process tables (balance pass, v122).
// For each of the 15 stages (the stage tracker's milestones, src/tutorial.cpp) it expands every milestone into the
// cheapest way to make it from the land, counts the stations and tools needed along the way once, and prices:
//   gathering  raw items x a per-item allowance (seconds on foot, including finding it: see rawSecs)
//   handling   a few seconds per hand or bench craft, per station load and unload
//   waiting    station process seconds, run 4 at a time (the player works while they run)
// then compares each stage's cumulative hours with the design's bottom-up model (design-master.md, "Where each
// milestone lands"). The game's making is only part of the design's task ledger (it also prices building, travel,
// learning and upkeep), so the report also gives the share left for those.
// Build (headless, like tests/run_tests.bat):
//   (Windows or Linux; v134: lang.cpp builds without windows.h)
//   g++ -std=c++17 -O1 -Isrc tools/pacing.cpp src/pottery_core.cpp src/blocks.cpp src/build_core.cpp src/farm_core.cpp
//       src/pack.cpp src/survival.cpp src/recipes.cpp src/balance.cpp src/lang.cpp src/content*.cpp -o build/pacing
//   build/pacing            the stage table at Normal;  build/pacing -d 0..4  at another difficulty;
//   build/pacing -c relay   one item's cost and ways;  build/pacing -table  src/balance_data.h (run on unscaled data);
//    build/pacing -v   also every stage's bill (raw items, stations)
#include "content.h"
#include "recipes.h"
#include "blocks.h"
#include "build.h"
#include "balance.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
static FILE* stdout_ = stdout;
#define printf(...) fprintf(stdout_, __VA_ARGS__)

struct AnvilRecipe { const char* name; int out, metal, metalN, sticks; };
// (metal.cpp is not headless: its anvil table's first rows, as the pacing needs them)
static const AnvilRecipe ANVIL_LITE[] = {
    {"Iron", IT_IRON_INGOT, IT_IRON_BLOOM, 1, 0},
    {"Copper pick", IT_COPPER_PICK, IT_COPPER_INGOT, 3, 2}, {"Bronze pick", IT_BRONZE_PICK, IT_BRONZE_INGOT, 3, 2},
    {"Iron pick", IT_IRON_PICK, IT_IRON_INGOT, 3, 2}, {"Saw", IT_SAW, IT_COPPER_INGOT, 2, 1}, {"Chisel", IT_CHISEL, IT_COPPER_INGOT, 1, 1},
};

struct In { int ref, n; };
struct Way {
    std::string what;
    int outN = 1;
    std::vector<In> in;
    int station = -1;     // an item that must exist (a placed station), -1 none
    int toolItem = -1;    // an item needed, not used up
    float procSecs = 0;   // waiting at a station
    float handSecs = 3;   // the player's own seconds per making
};
static std::map<int, std::vector<Way>> g_ways;

static std::string nm(int id) {
    if (id == ANY_LOG) return "log";
    if (id < -10) return contentRefName(id);
    const char* s = itemName(id);
    return s ? s : "?";
}
static bool has(const std::string& s, const char* k) {
    std::string a = s; for (auto& c : a) c = (char)tolower(c);
    return a.find(k) != std::string::npos;
}
// Seconds on foot to get one of a raw item: breaking it, and the share of the walk to where it is.
static float rawSecs(int id) {
    std::string s = nm(id);
    if (id == ANY_LOG || has(s, "log")) return 10;
    if (has(s, "water") || has(s, "sea")) return 4;
    if (has(s, "llama") || has(s, "alpaca") || has(s, "silk") || has(s, "snake") || has(s, "seal") || has(s, "skin") || has(s, "shell"))
        return 45;
    if (has(s, "fiber") || has(s, "fibre") || has(s, "reed") || has(s, "stick") || has(s, "grass") || has(s, "leaves") ||
        has(s, "flint") || has(s, "stone") || has(s, "cobble") || has(s, "dirt") || has(s, "sand") || has(s, "gravel") ||
        has(s, "clay") || has(s, "berr") || has(s, "bark") || has(s, "seed") || has(s, "mud") || has(s, "peat"))
        return 4;
    if (has(s, "hide") || has(s, "sinew") || has(s, "fat") || has(s, "bone") || has(s, "meat") || has(s, "feather") ||
        has(s, "fur") || has(s, "wool") || has(s, "horn") || has(s, "egg") || has(s, "milk") || has(s, "fish") || has(s, "tallow"))
        return 45;  // a hunt shared among a creature's drops
    if (has(s, "coal") || has(s, "lignite") || has(s, "limestone") || has(s, "granite") || has(s, "basalt") || has(s, "slate") ||
        has(s, "chalk") || has(s, "marble") || has(s, "sandstone") || has(s, "shale") || has(s, "rock"))
        return 8;
    if (has(s, "copper") || has(s, "malachite") || has(s, "tin") || has(s, "iron") || has(s, "bog") || has(s, "magnetite") ||
        has(s, "galena") || has(s, "zinc") || has(s, "sphalerite") || has(s, "ore"))
        return 25;  // a deposit found and walked to, shared over a haul
    if (has(s, "salt") || has(s, "sulfur") || has(s, "sulphur") || has(s, "saltpetre") || has(s, "quartz") || has(s, "mica") ||
        has(s, "graphite") || has(s, "feldspar") || has(s, "kaolin") || has(s, "silica") || has(s, "bauxite") || has(s, "oil") ||
        has(s, "brine") || has(s, "gem") || has(s, "crystal"))
        return 40;
    return 30;  // anything else from the land: a modest search
}

static int g_logRef;
static void addBuilt() {
    for (int i = 0; i < RECIPE_COUNT; i++) {
        const Recipe& r = RECIPES[i];
        Way w; w.what = std::string(r.bench ? "bench " : "hand ") + r.name; w.outN = r.outN;
        for (auto& g : r.in) if (g.n > 0) w.in.push_back({g.item, g.n});
        if (r.bench) w.station = IT_WORKBENCH;
        g_ways[r.out].push_back(w);
    }
    for (auto& a : ANVIL_LITE) {
        Way w; w.what = std::string("anvil ") + a.name; w.station = blockItem(B_ANVIL); w.handSecs = 6;
        w.in.push_back({a.metal, a.metalN}); if (a.sticks) w.in.push_back({IT_STICK, a.sticks});
        g_ways[a.out].push_back(w);
    }
    // the smelter (metal.cpp): ore to ingots 25 s, logs to charcoal 20 s, 3 copper + 1 tin to 4 bronze 30 s
    int sm = blockItem(B_SMELTER);
    auto smelt = [&](int ore, int out, float t) { Way w; w.what = "smelter " + nm(ore); w.station = sm; w.procSecs = t; w.handSecs = 2; w.in.push_back({ore, 1}); w.in.push_back({IT_CHARCOAL, 0}); g_ways[out].push_back(w); };
    smelt(blockItem(B_COPPER_ORE), IT_COPPER_INGOT, 25); smelt(blockItem(B_TIN_ORE), IT_TIN_INGOT, 25);
    smelt(blockItem(B_IRON_ORE), IT_IRON_BLOOM, 25); smelt(blockItem(B_GALENA), IT_LEAD_INGOT, 25);
    smelt(blockItem(B_SILVER_ORE), IT_SILVER_INGOT, 25); smelt(blockItem(B_GOLD_ORE), IT_GOLD_INGOT, 25);
    { Way w; w.what = "smelter charcoal"; w.station = sm; w.procSecs = 20; w.handSecs = 2; w.in.push_back({ANY_LOG, 1}); g_ways[IT_CHARCOAL].push_back(w); }
    { Way w; w.what = "smelter bronze"; w.outN = 4; w.station = sm; w.procSecs = 30; w.handSecs = 2; w.in.push_back({IT_COPPER_INGOT, 3}); w.in.push_back({IT_TIN_INGOT, 1}); g_ways[IT_BRONZE_INGOT].push_back(w); }
    // pottery: clay shaped on the bench, dried (150 s), fired (90 s)
    { Way w; w.what = "pottery pot"; w.station = blockItem(B_KILN); w.procSecs = 240; w.handSecs = 12; w.in.push_back({IT_CLAY, 2}); g_ways[IT_POT].push_back(w); }
}
static void addBench() {  // build_core.cpp's fixed bench pieces (workbench, door, torch ...)
    BenchOpt o[256];
    int n = benchFixed(o, 256);
    for (int i = 0; i < n; i++) {
        Way w; w.what = std::string("bench ") + (o[i].what ? o[i].what : "?"); w.outN = o[i].outN; w.station = IT_WORKBENCH;
        w.in.push_back({o[i].inItem, o[i].inN}); if (o[i].in2 >= 0) w.in.push_back({o[i].in2, o[i].in2N});
        g_ways[o[i].out].push_back(w);
    }
}
static void addContent() {
    for (auto& r : contentRecipes()) {
        Way w; w.outN = r.outN;
        w.what = std::string(r.src->name ? r.src->name : "?");
        for (int i = 0; i < 6; i++) if (r.inN[i] > 0) w.in.push_back({r.in[i], r.inN[i]});
        if (r.at == AT_BENCH) w.station = IT_WORKBENCH;
        else if (r.at == AT_ANVIL) w.station = blockItem(B_ANVIL);
        else if (r.at >= 0) w.station = r.at;
        w.toolItem = r.toolItem;
        g_ways[r.out].push_back(w);
    }
    for (auto& p : contentProcs()) {
        Way w; w.outN = p.outN; w.procSecs = p.secs; w.handSecs = 2;
        w.what = std::string("process ") + (p.src->name ? p.src->name : nm(p.out).c_str());
        for (int i = 0; i < 2; i++) if (p.inN[i] > 0) w.in.push_back({p.in[i], p.inN[i]});
        if (p.at == AT_SMELTER) w.station = blockItem(B_SMELTER);
        else if (p.at == AT_CAMPFIRE) w.station = blockItem(B_CAMPFIRE);
        else if (p.at >= 0) w.station = p.at;
        g_ways[p.out].push_back(w);
    }
}

// The cheapest way to get each item: seconds per unit (gathering + handling + waiting/4, plus the whole cost of a
// station or tool not built yet), found by relaxing every way until nothing gets cheaper (the tables have cycles).
struct Cost { float secs = 1e9f; int way = -1; };
static std::map<int, Cost> g_cost;
static std::set<int> g_have;  // stations and tools already built
static std::vector<int> g_items;
static std::vector<int> groupMembers(int g) {
    static std::map<int, std::vector<int>> cache;
    auto it = cache.find(g); if (it != cache.end()) return it->second;
    std::vector<int> v;
    if (g == ANY_LOG) v.push_back(IT_LOG);
    else for (int id : g_items) if (contentInGroup(g, id)) v.push_back(id);
    return cache[g] = v;
}
// Gathered from the land (as well as, or instead of, made): no way to make it, a generated block, or a built-in drop.
static bool gatherable(int id) {
    if (!g_ways.count(id)) return true;
    int b = itemBlockId(id);
    if (b > 0 && b < B_COUNT && !isStation((BlockId)b) && !isBed((BlockId)b)) return true;  // a generated block
    std::string s = nm(id);
    for (const char* k : {"fiber", "fibre", "flint", "stick", "hide", "sinew", "fat", "bone", "meat", "reed", "feather", "fish",
                          "berr", "egg", "fur", "wool", "bark", "seed", "clay", "sand", "stone", "dirt", "gravel", " log", " ore"})
        if (has(s, k) && !isContentItem(id)) return true;
    return false;
}
static float costOf(int id) {
    if (id == ANY_LOG || id < -10) {
        float b = 1e9f;
        for (int m : groupMembers(id)) { auto it = g_cost.find(m); if (it != g_cost.end()) b = std::min(b, it->second.secs); }
        return b;
    }
    auto it = g_cost.find(id);
    return it == g_cost.end() ? 1e9f : it->second.secs;
}
static int bestOf(int g) {
    int best = -1; float bs = 1e9f;
    for (int m : groupMembers(g)) { float s = costOf(m); if (s < bs) { bs = s; best = m; } }
    return best;
}
static void relax() {
    g_cost.clear();
    for (int id : g_items) if (gatherable(id)) g_cost[id] = Cost{rawSecs(id), -1};
    for (int pass = 0; pass < 200; pass++) {
        bool changed = false;
        for (auto& kv : g_ways) {
            int id = kv.first;
            for (int k = 0; k < (int)kv.second.size(); k++) {
                const Way& w = kv.second[k];
                float s = w.handSecs + w.procSecs / 4;
                for (auto& i : w.in) if (i.n > 0) s += i.n * costOf(i.ref);
                s /= std::max(1, w.outN);
                for (int need : {w.station, w.toolItem}) if (need >= 0 && need != id && !g_have.count(need)) s += costOf(need);
                if (s < 1e8f && s < costOf(id) - 1e-3f) { g_cost[id] = Cost{s, k}; changed = true; }
            }
        }
        if (!changed) break;
    }
}
static float unitSecs(int id) { return costOf(id); }

// A stage's bill: everything expanded, stations and tools counted once (across the whole campaign).
// First times (the design's "time to interact with an unfamiliar game"): finding a new raw material's source,
// working out a recipe the first time, and placing and testing a new station.
static float findSecs(int id) {
    float r = rawSecs(id);
    return r <= 4 ? 120 : r <= 10 ? 240 : r <= 30 ? 1200 : r <= 45 ? 600 : 1500;  // surface, rock, ore, a creature, a rare mineral
}
static const float LEARN_SECS = 60, SETUP_SECS = 180;
static std::set<int> g_found, g_learnt;
static std::map<int, int> g_stageOf;  // the stage an item is first made in
static int g_stageNow = 0;
struct Bill {
    double first = 0;
    std::map<int, double> raw;
    std::set<int> made;   // stations and tools built in this stage
    double hand = 0, proc = 0, gather = 0;
    int makings = 0;
};
static std::set<int> g_unreach;
static void need(int id, double n, Bill& b, int depth = 0);
static void needOnce(int id, Bill& b, int depth) {
    if (id < 0 || g_have.count(id)) return;
    g_have.insert(id);
    relax();
    b.made.insert(id);
    b.first += SETUP_SECS;
    need(id, 1, b, depth + 1);
}
static void need(int id, double n, Bill& b, int depth) {
    if (n <= 0 || depth > 60) return;
    if (id == ANY_LOG || id < -10) { int m = bestOf(id); if (m < 0) return; id = m; }
    Cost c = g_cost.count(id) ? g_cost[id] : Cost{};
    if (c.secs >= 1e8f) { g_unreach.insert(id); return; }
    if (c.way < 0) {
        b.raw[id] += n; b.gather += n * rawSecs(id);
        if (g_found.insert(id).second) b.first += findSecs(id);
        return;
    }
    const Way w = g_ways[id][c.way];
    double times = std::ceil(n / std::max(1, w.outN) - 1e-9);
    b.makings += (int)times;
    if (g_learnt.insert(id).second) { b.first += LEARN_SECS; g_stageOf[id] = g_stageNow; }
    b.hand += times * w.handSecs;
    b.proc += times * w.procSecs;
    if (w.station >= 0) needOnce(w.station, b, depth);
    if (w.toolItem >= 0) needOnce(w.toolItem, b, depth);
    for (auto& i : w.in) need(i.ref, times * i.n, b, depth + 1);
}

// Why an item can't be made: the inputs, stations and tools on its ways that can't be had either, down to the leaves.
static void why(int id, std::set<int>& seen, int depth) {
    if (seen.count(id) || depth > 12) return;
    seen.insert(id);
    auto ws = g_ways.find(id);
    if (ws == g_ways.end()) { printf(" [%s #%d]", nm(id).c_str(), id); return; }
    const Way& w = ws->second[0];
    for (auto& i : w.in) if (i.n > 0 && costOf(i.ref) >= 1e8f) { int r = i.ref; if (r < -10 || r == ANY_LOG) { printf(" [group %s]", nm(r).c_str()); continue; } why(r, seen, depth + 1); }
    for (int n : {w.station, w.toolItem}) if (n >= 0 && !g_have.count(n) && costOf(n) >= 1e8f) why(n, seen, depth + 1);
    if (depth == 0) printf(" via %s", w.what.c_str());
}

struct Mile { const char* ids[4]; };
struct Stage { const char* name; float designH; std::vector<Mile> m; };
// The stage tracker's milestones (src/tutorial.cpp STAGES) and the design's cumulative hours for each.
static const std::vector<Stage> STAGES = {
    {"Stone Age", 1.0f, {{{"knife"}}, {{"axe"}}, {{"campfire"}}}},
    {"Homestead", 5.4f, {{{"bedroll", "bed"}}, {{"thatch"}}, {{"workbench"}}, {{"skin"}}, {{"basket", "chest", "crate"}}}},
    {"Pottery and Fuel", 10.5f, {{{"potbench"}}, {{"rack"}}, {{"kiln"}}, {{"pot"}}, {{"charcoal"}}}},
    {"Copper and Bronze", 18.0f, {{{"smelter"}}, {{"anvil"}}, {{"cu"}}, {{"bz"}}}},
    {"Mechanical Power", 27.4f, {{{"wheel", "windmill", "tidemill"}}, {{"shafts"}}, {{"gristmill", "sawmill", "crusher"}}}},
    {"Ironworks", 43.6f, {{{"bloomery"}}, {{"bellows"}}, {{"fe"}}, {{"forge"}}, {{"steel"}}}},
    {"Precision Machining", 61.4f, {{{"toolsteel"}}, {{"lathe"}}, {{"shaftsb"}}}},
    {"Steam", 76.4f, {{{"boiler"}}, {{"engine"}}}},
    {"Local DC", 90.8f, {{{"wire"}}, {{"dynamo"}}, {{"motor"}}}},
    {"AC and Electrical Control", 104.0f, {{{"alternator"}}, {{"transformer"}}, {{"relay"}}}},
    {"Electronics", 120.9f, {{{"tubebench"}}, {{"tubes"}}}},
    {"Computing", 140.8f, {{{"computer"}}, {{"gantry"}}}},
    {"Chips and Automated Construction", 178.9f, {{{"wafer"}}, {{"fab"}}, {{"chips"}}}},
    {"Self-Replicating Industry", 271.7f, {{{"datacenter"}}, {{"seedkit"}}, {{"lineage"}}}},
    {"Interstellar Seed Mission", 0, {{{"physics"}}, {{"drive"}}, {{"ship"}}, {{"victory"}}}},
};

int main(int argc, char** argv) {
    bool verbose = argc > 1 && !strcmp(argv[1], "-v");
    contentInit();
    if (argc > 1 && !strcmp(argv[1], "-table")) balanceSetDifficulty(0);  // (the stages come from the unscaled tables)
    if (argc > 2 && !strcmp(argv[1], "-d")) { balanceSetDifficulty(atoi(argv[2])); argc = 1; }  // pacing -d 1: at Easy
    addBuilt();
    addContent();
    addBench();
    for (int id = 0; id < CONTENT_ITEM_END; id++) if (validItem(id)) g_items.push_back(id);
    relax();
    if (argc > 2 && !strcmp(argv[1], "-c")) {  // the cost of an item and its ways: pacing -c relay
        int id = contentResolve(CRef(argv[2]));
        printf("%s #%d: %.1f s\n", nm(id).c_str(), id, costOf(id));
        for (auto& w : g_ways[id]) {
            printf("  %s (x%d, %.0fs)%s%s:", w.what.c_str(), w.outN, w.procSecs, w.station >= 0 ? " at " : "", w.station >= 0 ? nm(w.station).c_str() : "");
            for (auto& i : w.in) printf(" %d %s(#%d %.0fs)", i.n, nm(i.ref).c_str(), i.ref, costOf(i.ref));
            if (w.station >= 0) printf(" | station %.0fs", costOf(w.station));
            if (w.toolItem >= 0) printf(" | tool %s %.0fs", nm(w.toolItem).c_str(), costOf(w.toolItem));
            printf("\n");
        }
        return 0;
    }
    double cumH = 0, prevD = 0;
    bool table = argc > 1 && !strcmp(argv[1], "-table");
    if (table) { FILE* nul = fopen("/dev/null", "w"); if (!nul) nul = fopen("NUL", "w"); if (nul) stdout_ = nul; }
    printf("%-34s %8s %8s %8s %8s %8s %7s %8s %8s %6s\n", "stage", "gather", "hand", "wait", "first", "makings", "stage h", "cum h", "design", "share");

    for (auto& st : STAGES) {
        g_stageNow = (int)(&st - &STAGES[0]);
        Bill b;
        for (auto& m : st.m) {
            int pick = -1; float ps = 1e9f;
            for (const char* t : m.ids) if (t) { int id = contentResolve(CRef(t)); if (id >= 0) { float s = unitSecs(id); if (s < ps) { ps = s; pick = id; } } }
            if (pick < 0) { printf("  (cannot make milestone %s: ", m.ids[0]); int id = contentResolve(CRef(m.ids[0])); std::set<int> seen; if (id >= 0) why(id, seen, 0); else printf("not in the game"); printf(")\n"); continue; }
            if (g_have.count(pick)) continue;
            needOnce(pick, b, 0);
        }
        double h = (b.gather + b.hand + b.proc / 4 + b.first) / 3600.0;
        double dh = st.designH - prevD;
        cumH += h;
        printf("%-34s %7.1fm %7.1fm %7.1fm %7.1fm %8d %7.2f %8.2f %8.1f %5.0f%%\n", st.name, b.gather / 60, b.hand / 60, b.proc / 60, b.first / 60, b.makings, h, cumH, st.designH, dh > 0 ? 100 * h / dh : 0);
        if (st.designH > 0) prevD = st.designH;
        if (verbose) {
            std::vector<std::pair<double, int>> rv;
            for (auto& r : b.raw) rv.push_back({r.second * rawSecs(r.first), r.first});
            std::sort(rv.rbegin(), rv.rend());
            printf("   raw:");
            for (int i = 0; i < (int)rv.size() && i < 14; i++) printf(" %s x%.0f (%.0fm);", nm(rv[i].second).c_str(), b.raw[rv[i].second], rv[i].first / 60);
            printf("\n   built (%zu):", b.made.size());
            for (int id : b.made) {
                const Cost& c = g_cost[id];
                printf(" %s", nm(id).c_str());
                if (c.way >= 0) { const Way& w = g_ways[id][c.way]; if (w.procSecs > 0) printf("[%.0fs]", w.procSecs); }
                printf(";");
            }
            printf("\n");
        }
    }
    if (table) {
        stdout_ = stdout;
        // Every item's tech stage: the earliest stage whose tools it can be made with. A milestone is at least its own
        // stage; anything else is the cheapest (lowest-stage) way's highest input, station or tool.
        std::map<int, int> lv;
        for (int id : g_items) if (!g_ways.count(id)) lv[id] = 0;
        for (int st = 0; st < (int)STAGES.size(); st++)
            for (auto& m : STAGES[st].m) for (const char* t : m.ids) if (t) { int id = contentResolve(CRef(t)); if (id >= 0) lv[id] = st; }
        std::map<int, int> pinned = lv;
        auto lvOf = [&](int r) -> int {
            if (r == ANY_LOG || r < -10) { int best = 99; for (int m : groupMembers(r)) { auto it = lv.find(m); if (it != lv.end()) best = std::min(best, it->second); } return best; }
            auto it = lv.find(r); return it == lv.end() ? 99 : it->second;
        };
        for (int pass = 0; pass < 100; pass++) {
            bool ch = false;
            for (auto& kv : g_ways) {
                int best = 99;
                for (auto& w : kv.second) {
                    int l = 0;
                    for (auto& i : w.in) if (i.n > 0) l = std::max(l, lvOf(i.ref));
                    for (int n : {w.station, w.toolItem}) if (n >= 0 && n != kv.first) l = std::max(l, lvOf(n));
                    best = std::min(best, l);
                }
                auto pi = pinned.find(kv.first);
                if (pi != pinned.end()) best = std::max(best, pi->second);
                if (gatherable(kv.first)) best = 0;
                if (best < lvOf(kv.first)) { lv[kv.first] = best; ch = true; }
            }
            if (!ch) break;
        }
        printf("// Generated by tools/pacing.cpp -table: each content station's or machine's tech stage (0 Stone Age .. 14 the\n"
               "// interstellar mission): the earliest stage whose tools can make it. src/balance.cpp scales by it.\n"
               "static const BalStage BAL_STAGE[] = {\n");
        for (auto& kv : lv) {
            const CItem* c = contentItem(kv.first);
            if (!c || c->block < 0 || kv.second < 4 || kv.second > 14) continue;
            bool station = contentStationAt(c->block) != nullptr, milestone = pinned.count(kv.first) > 0;
            if (!station && !milestone) continue;
            // (v134) placed in runs like conduit, not built once: the balance pass must not grow their bills
            static const char* RUNS[] = {"shafts"};
            bool run = false;
            for (const char* t : RUNS) if (contentResolve(CRef(t)) == kv.first) run = true;
            if (run) continue;
            printf("    {%d, %d},  // %s\n", kv.first, kv.second, c->name);
        }
        printf("};\n");
        return 0;
    }
    if (!g_unreach.empty()) { printf("\ncannot be made from the land:"); for (int id : g_unreach) printf(" %s;", nm(id).c_str()); printf("\n"); }
    return 0;
}

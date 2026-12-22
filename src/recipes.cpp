#include "lang.h"
#include "recipes.h"
#include "build.h"
#include "content.h"
#include <unordered_map>
#include <vector>
#include <algorithm>

const Recipe RECIPES[] = {
    {"Cordage", IT_CORDAGE, 1, {{IT_FIBER, 3}}, TOOL_NONE, "Twist plant fibre into a cord."},
    {"Flint knife", IT_KNIFE, 1, {{IT_FLINT, 1}, {IT_STICK, 1}}, TOOL_NONE, "Cuts grass, reeds and leaves faster; whittles wood."},
    {"Stone axe", IT_AXE, 1, {{IT_FLINT, 1}, {IT_STICK, 2}, {IT_CORDAGE, 1}}, TOOL_NONE, "Fells trees and splits logs."},
    {"Stone hammer", IT_HAMMER, 1, {{IT_STONE, 1}, {IT_STICK, 1}, {IT_CORDAGE, 1}}, TOOL_NONE, "Breaks rock into stone."},
    {"Digging stick", IT_DIGGER, 1, {{IT_STICK, 1}}, TOOL_KNIFE, "Digs earth, sand, gravel and clay faster."},
    {"Fishing rod", IT_FISHING_ROD, 1, {{IT_STICK, 3}, {IT_CORDAGE, 2}, {IT_BONE, 1}}, TOOL_KNIFE, "Right click water to cast; right click again when a fish bites."},
    {"Sickle", IT_SICKLE, 1, {{IT_FLINT, 2}, {IT_STICK, 1}, {IT_CORDAGE, 1}}, TOOL_NONE, "Cuts a ripe crop and the ripe ones around it, with a little more from each; grass gives fibre."},
    {"Lead", IT_LEAD, 1, {{IT_CORDAGE, 3}}, TOOL_NONE, "Right click a tame-natured animal to lead it; right click a fence post to tie it there."},
    {"Shepherd's crook", IT_CROOK, 1, {{IT_STICK, 3}, {IT_CORDAGE, 1}}, TOOL_KNIFE, "Right click an animal to drive it and its herd along with you for a while."},
    {"Bug net", IT_BUG_NET, 1, {{IT_STICK, 2}, {IT_FIBER, 4}}, TOOL_KNIFE, "Right click a wild bee nest to catch a swarm."},
    {"Stone hoe", IT_STONE_HOE, 1, {{IT_FLINT, 1}, {IT_STICK, 2}, {IT_CORDAGE, 1}}, TOOL_NONE, "Right click grass or dirt to till it for planting."},
    {"Planks", IT_PLANKS, 3, {{ANY_LOG, 1}}, TOOL_AXE, "Split a log into boards."},
    {"Sticks", IT_STICK, 3, {{IT_PLANKS, 1}}, TOOL_KNIFE, "Split a board into sticks."},
    {"Paper", IT_PAPER, 2, {{IT_REED, 3}}, TOOL_KNIFE, "Flatten split reeds into sheets."},
    {"Field notebook", ID_NEW_NOTEBOOK, 1, {{IT_PAPER, 4}, {IT_CORDAGE, 1}}, TOOL_NONE, "Write down what you find out."},
    {"Study table", IT_STUDY, 1, {{IT_PLANKS, 4}, {IT_STICK, 2}}, TOOL_NONE, "Study a sample and note it.", true},
    {"Potter's bench", IT_POTBENCH, 1, {{IT_PLANKS, 3}, {IT_STONE, 2}}, TOOL_NONE, "Shape clay into pots.", true},
    {"Drying rack", IT_RACK, 1, {{IT_STICK, 6}, {IT_CORDAGE, 2}}, TOOL_NONE, "Pots dry here, out of the rain.", true},
    {"Rough kiln", IT_KILN, 1, {{IT_STONE, 6}, {IT_CLAY, 4}}, TOOL_NONE, "Fires dry pots with a log.", true},
    {"Pot former", IT_FORMER, 1, {{IT_PLANKS, 1}}, TOOL_KNIFE, "Shape a batch of pots once you know the method.", true},
    {"Pin board", IT_PINBOARD, 1, {{IT_PLANKS, 2}, {IT_STICK, 2}}, TOOL_NONE, "Pin a page or book where it's needed.", true},
    // building (v79): the workbench cuts shapes and dresses stone (build.h). Recipes marked true are made at the
    // workbench (v81: stations and built things), the rest by hand
    {"Workbench", IT_WORKBENCH, 1, {{IT_PLANKS, 4}, {IT_STICK, 4}, {IT_CORDAGE, 1}}, TOOL_AXE, "Cut planks and stone into slabs, stairs, walls and fences; dress stone."},
    {"Torch", IT_TORCH, 4, {{IT_STICK, 2}, {IT_FAT, 1}}, TOOL_NONE, "Fat on a stick: a bright light to set on the ground."},
    {"Resin torch", IT_TORCH, 4, {{IT_STICK, 2}, {B_RESIN, 1}}, TOOL_NONE, "Resin on a stick: a bright light to set on the ground."},
    {"Thatch", cubeItem(B_THATCH), 1, {{IT_REED, 4}}, TOOL_KNIFE, "Bundled reeds: a light roof that keeps the rain off."},
    {"Wattle and daub", cubeItem(B_DAUB), 2, {{IT_STICK, 4}, {IT_CLAY, 2}}, TOOL_NONE, "Woven sticks plastered with clay: a quick, cheap wall.", true},
    {"Rawhide cord", IT_CORDAGE, 3, {{IT_HIDE, 1}}, TOOL_KNIFE, "Cut a hide into strong strips of cord."},
    {"Silk cord", IT_CORDAGE, 4, {{IT_SILK, 2}}, TOOL_NONE, "Twist spider silk into fine, strong cord."},
    {"Sinew cord", IT_CORDAGE, 3, {{IT_SINEW, 1}}, TOOL_NONE, "Dried sinew splits into tough threads."},
    {"Gut string", IT_CORDAGE, 2, {{IT_GUTS, 1}}, TOOL_KNIFE, "Cleaned and twisted guts make a strong string."},
    {"Tallow candle", blockItem(B_CANDLE), 2, {{IT_FAT, 1}, {IT_FIBER, 1}}, TOOL_NONE, "Rendered fat round a wick: a smoky little light."},
    {"Split bone", IT_BONE, 3, {{IT_LARGE_BONE, 1}}, TOOL_HAMMER, "Crack a big bone into small pieces."},
    {"Wool yarn", IT_CORDAGE, 3, {{IT_WOOL, 1}}, TOOL_NONE, "Spin wool into a soft yarn."},
    {"Render blubber", IT_WHALE_OIL, 1, {{IT_BLUBBER, 2}, {IT_POT, 1}}, TOOL_KNIFE, "Cut blubber into a pot and let the oil run off.", true},
    {"Fish oil candle", blockItem(B_CANDLE), 2, {{IT_FISH_OIL, 1}, {IT_FIBER, 1}, {IT_SHARDS, 1}}, TOOL_NONE, "A wick in a shard of pot filled with fish oil."},
    {"Oil candle", blockItem(B_CANDLE), 3, {{IT_WHALE_OIL, 1}, {IT_FIBER, 1}, {IT_SHARDS, 1}}, TOOL_NONE, "A wick in a shard of pot filled with oil: a bright, long light."},
    {"Beeswax", IT_BEESWAX, 2, {{IT_HONEYCOMB, 1}}, TOOL_NONE, "Squeeze the honey out of a comb; the wax is left."},
    {"Beeswax candle", blockItem(B_CANDLE), 2, {{IT_BEESWAX, 1}, {IT_FIBER, 1}}, TOOL_NONE, "A wick in wax: a small steady light."},
    {"Bedroll", blockItem(B_BEDROLL), 1, {{IT_HIDE, 2}, {IT_FIBER, 4}}, TOOL_NONE, "Hides stuffed with plant fibre. Right-click it at night to sleep; a night in it makes it your respawn point."},
    {"Fur bedroll", blockItem(B_BEDROLL), 1, {{IT_FUR_PELT, 1}, {IT_FIBER, 4}}, TOOL_NONE, "A fur pelt over a fibre mat. Right-click it at night to sleep; a night in it makes it your respawn point."},
    {"Bed", blockItem(B_BED), 1, {{IT_PLANKS, 4}, {IT_STICK, 4}, {blockItem(B_BEDROLL), 1}}, TOOL_AXE, "A wooden frame with the bedroll on it. Rests you a little better than a bedroll when it's cold or in the open.", true},
    {"Smelter", blockItem(B_SMELTER), 1, {{IT_STONE, 8}, {IT_CLAY, 4}, {blockItem(B_FIRECLAY), 2}}, TOOL_NONE, "A stone furnace lined with fireclay. Charcoal or coal in it smelts ore into ingots; wood in it chars logs into charcoal.", true},
    {"Stone anvil", blockItem(B_ANVIL), 1, {{IT_STONE, 6}}, TOOL_HAMMER, "A squared block of hard stone. Shape ingots into metal tools on it, and mend worn ones (needs a hammer).", true},
    {"Flint spear", IT_FLINT_SPEAR, 1, {{IT_FLINT, 2}, {IT_STICK, 2}, {IT_CORDAGE, 1}}, TOOL_KNIFE, "A flint head lashed to a long shaft: hits for 10 and reaches further than a tool."},
    {"Bow", IT_BOW, 1, {{IT_STICK, 3}, {IT_SINEW, 2}}, TOOL_KNIFE, "Hold right click to draw, let go to loose an arrow. A full draw hits hardest."},
    {"Bow (gut string)", IT_BOW, 1, {{IT_STICK, 3}, {IT_GUTS, 2}}, TOOL_KNIFE, "Hold right click to draw, let go to loose an arrow. A full draw hits hardest."},
    {"Arrows", IT_ARROW, 4, {{IT_STICK, 2}, {IT_FLINT, 1}, {IT_FEATHER, 2}}, TOOL_KNIFE, "Flint-tipped and fletched. Pick them up again where they land."},
    {"Hide cap", armorItem(0, 0), 1, {{IT_HIDE, 2}, {IT_SINEW, 1}}, TOOL_KNIFE, "Light armour for the head: cuts damage a little, keeps you a little warm."},
    {"Hide tunic", armorItem(0, 1), 1, {{IT_HIDE, 5}, {IT_SINEW, 1}}, TOOL_KNIFE, "Light armour for the body."},
    {"Hide leggings", armorItem(0, 2), 1, {{IT_HIDE, 4}, {IT_SINEW, 1}}, TOOL_KNIFE, "Light armour for the legs."},
    {"Hide boots", armorItem(0, 3), 1, {{IT_HIDE, 2}, {IT_SINEW, 1}}, TOOL_KNIFE, "Light armour for the feet."},
    {"Fur hood", armorItem(1, 0), 1, {{IT_FUR_PELT, 1}, {IT_SINEW, 1}}, TOOL_KNIFE, "Warm: a full set of fur keeps out the winter."},
    {"Fur coat", armorItem(1, 1), 1, {{IT_FUR_PELT, 3}, {IT_SINEW, 1}}, TOOL_KNIFE, "Warm: a full set of fur keeps out the winter."},
    {"Fur leggings", armorItem(1, 2), 1, {{IT_FUR_PELT, 2}, {IT_SINEW, 1}}, TOOL_KNIFE, "Warm: a full set of fur keeps out the winter."},
    {"Fur boots", armorItem(1, 3), 1, {{IT_FUR_PELT, 1}, {IT_SINEW, 1}}, TOOL_KNIFE, "Warm: a full set of fur keeps out the winter."},
    {"Chitin helm", armorItem(2, 0), 1, {{IT_CHITIN, 3}, {IT_CORDAGE, 1}}, TOOL_KNIFE, "Hard plates from insects and crabs: better protection than hide."},
    {"Chitin cuirass", armorItem(2, 1), 1, {{IT_CHITIN, 6}, {IT_CORDAGE, 2}}, TOOL_KNIFE, "Hard plates from insects and crabs: better protection than hide."},
    {"Turtle-shell cuirass", armorItem(2, 1), 1, {{IT_TURTLE_SHELL, 1}, {IT_CORDAGE, 2}}, TOOL_KNIFE, "A turtle's shell strapped on: as good as chitin."},
    {"Chitin greaves", armorItem(2, 2), 1, {{IT_CHITIN, 5}, {IT_CORDAGE, 1}}, TOOL_KNIFE, "Hard plates from insects and crabs: better protection than hide."},
    {"Chitin boots", armorItem(2, 3), 1, {{IT_CHITIN, 2}, {IT_CORDAGE, 1}}, TOOL_KNIFE, "Hard plates from insects and crabs: better protection than hide."},
    {"Campfire", blockItem(B_CAMPFIRE), 1, {{IT_STICK, 4}, {IT_STONE, 3}}, TOOL_NONE, "A ring of stones and a pile of sticks. Light it with flint; it warms, lights the dark and cooks."},
    {"Waterskin", IT_SKIN_EMPTY, 1, {{IT_HIDE, 1}, {IT_SINEW, 1}}, TOOL_KNIFE, "A hide sewn with sinew: carries four drinks. Right-click water with it to fill it."},
    {"Lodestone compass", IT_COMPASS, 1, {{blockItem(B_MAGNETITE), 1}, {IT_CORDAGE, 1}}, TOOL_HAMMER, "Chip a sliver of lodestone and hang it on a cord: it turns to the north. Shows your heading on the band."},
    {"Map", IT_MAP, 1, {{IT_PAPER, 2}, {IT_CORDAGE, 1}}, TOOL_NONE, "A sketch map, rolled and tied. Marks where you started and where you left your things."},
    {"Glow jar", blockItem(B_GLOW_JAR), 1, {{IT_GLOW_SAC, 3}, {IT_POT, 1}}, TOOL_NONE, "Glow sacs sealed in a fired pot: a cold light that never goes out.", true},
};
const int RECIPE_COUNT = sizeof(RECIPES) / sizeof(RECIPES[0]);

int have(Pack& p, int item) {
    if (item == ANY_LOG) return p.count(IT_LOG) + p.count(IT_BIRCH_LOG) + p.count(IT_PINE_LOG);
    return p.count(item);
}

// The members of a group, or the tools of a kind, found once (every item id the pack can hold).
static const std::vector<int>& membersOf(int key, bool tools) {
    static std::unordered_map<int, std::vector<int>> cache[2];
    auto it = cache[tools].find(key);
    if (it != cache[tools].end()) return it->second;
    std::vector<int> v;
    for (int i = 0; i < 32768; i++) if (tools ? toolKind(i) == key : contentInGroup(key, i)) v.push_back(i);
    return cache[tools].emplace(key, std::move(v)).first->second;
}
bool refKnown(const Known& k, int ref) {
    if (ref == ANY_LOG) return k.has(IT_LOG) || k.has(IT_BIRCH_LOG) || k.has(IT_PINE_LOG);
    if (ref >= 0) return k.has(ref);
    for (int i : membersOf(ref, false)) if (k.has(i)) return true;
    return false;
}
bool toolKnown(const Known& k, int kind, int tier) {
    if (kind == TOOL_NONE) return true;
    for (int i : membersOf(kind, true)) if (k.has(i) && toolTier(i) >= tier) return true;
    return false;
}
bool recipeKnown(const Known& k, const Recipe& r) {
    for (auto& g : r.in) if (g.n > 0 && !refKnown(k, g.item)) return false;
    return toolKnown(k, r.tool);
}
bool contentRecipeKnown(const Known& k, int i) {
    const auto& rs = contentRecipes();
    if (i < 0 || i >= (int)rs.size()) return false;
    const CRecipeR& r = rs[i];
    for (int j = 0; j < 6; j++) if (r.inN[j] > 0 && !refKnown(k, r.in[j])) return false;
    if (r.toolItem >= 0 && !k.has(r.toolItem)) return false;
    return toolKnown(k, r.tool, r.tier);
}

bool packHasTool(Pack& p, int kind) {
    for (auto& s : p.s) if (s.item >= 0 && toolKind(s.item) == kind) return true;
    return false;
}
static bool hasTool(Pack& p, int kind) { return packHasTool(p, kind); }
const char* toolName(int kind) {
    return TR(kind == TOOL_AXE ? "a stone axe" : kind == TOOL_KNIFE ? "a flint knife" : kind == TOOL_HAMMER ? "a stone hammer" : "a digging stick");  // (for showing: translated)
}

static bool isLog(int it) { return it == IT_LOG || it == IT_BIRCH_LOG || it == IT_PINE_LOG; }
static int gridKey(int it) { return isLog(it) ? ANY_LOG : it; }
static int gridCount(const Slot* g, int n, int key) {
    int c = 0;
    for (int i = 0; i < n; i++) if (g[i].item >= 0 && gridKey(g[i].item) == key) c += g[i].count;
    return c;
}
int gridTimes(const Slot* g, int n, const Recipe& r) {
    // every kind in the slots must be one of the recipe's
    for (int i = 0; i < n; i++) {
        if (g[i].item < 0) continue;
        bool in = false;
        for (auto& x : r.in) in |= x.n > 0 && x.item == gridKey(g[i].item);
        if (!in) return 0;
    }
    int t = 1 << 30;
    for (auto& x : r.in) if (x.n > 0) t = std::min(t, gridCount(g, n, x.item) / x.n);
    return t == (1 << 30) ? 0 : t;
}
int gridMatches(const Slot* g, int n, bool bench, int* out, int max) {
    int k = 0;
    for (int pass = 0; pass < 2; pass++)  // exact amounts first, then the rest
        for (int i = 0; i < RECIPE_COUNT && k < max; i++) {
            const Recipe& r = RECIPES[i];
            if (r.bench && !bench) continue;
            if (gridTimes(g, n, r) < 1) continue;
            bool exact = true;
            for (auto& x : r.in) if (x.n > 0 && gridCount(g, n, x.item) != x.n) exact = false;
            if (exact == (pass == 0)) out[k++] = i;
        }
    return k;
}
bool gridTake(Slot* g, int n, const Recipe& r) {
    if (gridTimes(g, n, r) < 1) return false;
    for (auto& x : r.in) {
        int need = x.n;
        for (int i = 0; i < n && need > 0; i++)
            if (g[i].item >= 0 && gridKey(g[i].item) == x.item) {
                int k = std::min(need, (int)g[i].count);
                g[i].count = (int16_t)(g[i].count - k);
                need -= k;
                if (g[i].count <= 0) g[i] = Slot{};
            }
    }
    return true;
}

const char* craftBlocked(Pack& p, const Recipe& r) {
    if (r.tool != TOOL_NONE && !hasTool(p, r.tool))
        return r.tool == TOOL_AXE ? "Needs a stone axe" : r.tool == TOOL_KNIFE ? "Needs a flint knife" : r.tool == TOOL_HAMMER ? "Needs a stone hammer" : "Needs a digging stick";
    for (auto& g : r.in)
        if (g.n > 0 && have(p, g.item) < g.n) return "Missing materials";
    int out = r.out == ID_NEW_NOTEBOOK ? ID_DOC : r.out;
    // Room is checked as if the inputs were already gone (they may free a slot).
    Pack t = p;
    for (auto& g : r.in) {
        if (g.n <= 0) continue;
        if (g.item == ANY_LOG) {
            int n = g.n;
            for (int it : {IT_LOG, IT_BIRCH_LOG, IT_PINE_LOG}) { int k = std::min(n, t.count(it)); t.remove(it, k); n -= k; }
        } else {
            t.remove(g.item, g.n);
        }
    }
    if (t.room(out) < r.outN) return "No room in your pack";
    return nullptr;
}

pot::Result craft(Pack& p, int i, pot::State& s) {
    if (i < 0 || i >= RECIPE_COUNT) return {false, ""};
    const Recipe& r = RECIPES[i];
    if (const char* why = craftBlocked(p, r)) return {false, why};
    int out = r.out;
    if (out == ID_NEW_NOTEBOOK) {
        out = pot::newDoc(s.docs, pot::NOTEBOOK, "Field notebook");
        if (out < 0) return {false, "Too many written documents in this world."};
    }
    for (auto& g : r.in) {
        if (g.n <= 0) continue;
        if (g.item == ANY_LOG) {
            int n = g.n;
            for (int it : {IT_LOG, IT_BIRCH_LOG, IT_PINE_LOG}) { int k = std::min(n, p.count(it)); p.remove(it, k); n -= k; }
        } else {
            p.remove(g.item, g.n);
        }
    }
    p.add(out, r.outN);
    return {true, std::string("Made ") + (r.outN > 1 ? std::to_string(r.outN) + " " : "") + r.name + "."};
}

#include "recipes.h"
#include <algorithm>

const Recipe RECIPES[] = {
    {"Cordage", IT_CORDAGE, 1, {{IT_FIBER, 3}}, TOOL_NONE, "Twist plant fibre into a cord."},
    {"Flint knife", IT_KNIFE, 1, {{IT_FLINT, 1}, {IT_STICK, 1}}, TOOL_NONE, "Cuts grass, reeds and leaves faster; whittles wood."},
    {"Stone axe", IT_AXE, 1, {{IT_FLINT, 1}, {IT_STICK, 2}, {IT_CORDAGE, 1}}, TOOL_NONE, "Fells trees and splits logs."},
    {"Stone hammer", IT_HAMMER, 1, {{IT_STONE, 1}, {IT_STICK, 1}, {IT_CORDAGE, 1}}, TOOL_NONE, "Breaks rock into stone."},
    {"Digging stick", IT_DIGGER, 1, {{IT_STICK, 1}}, TOOL_KNIFE, "Digs earth, sand, gravel and clay faster."},
    {"Planks", IT_PLANKS, 3, {{ANY_LOG, 1}}, TOOL_AXE, "Split a log into boards."},
    {"Sticks", IT_STICK, 3, {{IT_PLANKS, 1}}, TOOL_KNIFE, "Split a board into sticks."},
    {"Paper", IT_PAPER, 2, {{IT_REED, 3}}, TOOL_KNIFE, "Flatten split reeds into sheets."},
    {"Field notebook", ID_NEW_NOTEBOOK, 1, {{IT_PAPER, 4}, {IT_CORDAGE, 1}}, TOOL_NONE, "Write down what you find out."},
    {"Study table", IT_STUDY, 1, {{IT_PLANKS, 4}, {IT_STICK, 2}}, TOOL_NONE, "Study a sample and note it."},
    {"Potter's bench", IT_POTBENCH, 1, {{IT_PLANKS, 3}, {IT_STONE, 2}}, TOOL_NONE, "Shape clay into pots."},
    {"Drying rack", IT_RACK, 1, {{IT_STICK, 6}, {IT_CORDAGE, 2}}, TOOL_NONE, "Pots dry here, out of the rain."},
    {"Rough kiln", IT_KILN, 1, {{IT_STONE, 6}, {IT_CLAY, 4}}, TOOL_NONE, "Fires dry pots with a log."},
    {"Pot former", IT_FORMER, 1, {{IT_PLANKS, 1}}, TOOL_KNIFE, "Shape a batch of pots once you know the method."},
    {"Pin board", IT_PINBOARD, 1, {{IT_PLANKS, 2}, {IT_STICK, 2}}, TOOL_NONE, "Pin a page or book where it's needed."},
    {"Rawhide cord", IT_CORDAGE, 3, {{IT_HIDE, 1}}, TOOL_KNIFE, "Cut a hide into strong strips of cord."},
};
const int RECIPE_COUNT = sizeof(RECIPES) / sizeof(RECIPES[0]);

int have(Pack& p, int item) {
    if (item == ANY_LOG) return p.count(IT_LOG) + p.count(IT_BIRCH_LOG) + p.count(IT_PINE_LOG);
    return p.count(item);
}

static bool hasTool(Pack& p, int kind) {
    for (auto& s : p.s) if (s.item >= 0 && toolKind(s.item) == kind) return true;
    return false;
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

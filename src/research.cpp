// The research notebook beyond pottery (v117). Studying any sample at the study table writes an observation:
// what it is, where it comes from, what it is good for (fuel, food), how it is made, and the experiments worth trying
// next (the recipes and processes that take it). And whenever you first hold something you made or found, and carry
// your notebook, a short "Made" entry records how it is made. Entries are kept by item, so studying again updates them.
#include "bryce.h"
#include "content.h"
#include "recipes.h"
#include "pottery_core.h"
#include "survival.h"
#include <set>

static std::string atText(int at) {
    switch (at) {
    case AT_HAND: return "by hand";
    case AT_BENCH: return "at a workbench";
    case AT_ANVIL: return "at an anvil";
    case AT_CAMPFIRE: return "on a campfire";
    case AT_SMELTER: return "in a smelter";
    }
    return at >= 0 ? "at the " + itemLabel(at) : std::string("at a station");
}
static std::string nameN(int item, int n) {
    std::string s = item == ANY_LOG ? std::string("log") : itemLabel(item);
    return n > 1 ? std::to_string(n) + " " + s : s;
}

// How it is made: the first few recipes and processes whose output it is.
static std::string makingText(int item, int max) {
    std::vector<std::string> v;
    for (int i = 0; i < RECIPE_COUNT && (int)v.size() < max; i++) {
        const Recipe& r = RECIPES[i];
        if (r.out != item) continue;
        std::string s;
        for (auto& in : r.in) if (in.n > 0) s += (s.empty() ? "" : ", ") + nameN(in.item, in.n);
        s += r.bench ? ", at a workbench" : ", by hand";
        if (r.tool != TOOL_NONE) s += std::string(" with ") + toolName(r.tool);
        v.push_back(s);
    }
    for (auto& r : contentRecipes()) {
        if ((int)v.size() >= max) break;
        if (r.out != item) continue;
        std::string s;
        for (int k = 0; k < 6; k++) if (r.in[k] >= 0 && r.inN[k] > 0) s += (s.empty() ? "" : ", ") + nameN(r.in[k], r.inN[k]);
        v.push_back(s + ", " + atText(r.at));
    }
    for (auto& p : contentProcs()) {
        if ((int)v.size() >= max) break;
        if (p.out != item && p.out2 != item) continue;
        std::string s;
        for (int k = 0; k < 2; k++) if (p.in[k] >= 0 && p.inN[k] > 0) s += (s.empty() ? "" : ", ") + nameN(p.in[k], p.inN[k]);
        v.push_back(s + ", worked " + atText(p.at));
    }
    std::string out;
    for (auto& s : v) out += (out.empty() ? "" : "; or ") + s;
    return out;
}

// Worth trying: what takes it (outputs named once each).
static std::string usesText(int item, int max, int* total) {
    std::vector<std::string> v;
    std::set<int> seen;
    auto add = [&](int out, const std::string& where) {
        if (out < 0 || !seen.insert(out).second) return;
        if ((int)v.size() < max) v.push_back(itemLabel(out) + " (" + where + ")");
    };
    for (int i = 0; i < RECIPE_COUNT; i++)
        for (auto& in : RECIPES[i].in)
            if (in.n > 0 && (in.item == item || (in.item == ANY_LOG && contentHasTag(item, "log")))) { add(RECIPES[i].out, RECIPES[i].bench ? "at a workbench" : "by hand"); break; }
    for (auto& r : contentRecipes())
        for (int k = 0; k < 6; k++) if (r.in[k] == item && r.inN[k] > 0) { add(r.out, atText(r.at)); break; }
    for (auto& p : contentProcs())
        for (int k = 0; k < 2; k++) if (p.in[k] == item && p.inN[k] > 0) { add(p.out, atText(p.at)); break; }
    if (total) *total = (int)seen.size();
    std::string out;
    for (auto& s : v) out += (out.empty() ? "" : ", ") + s;
    return out;
}

static bool researchStudy(int item, pot::Entry& e) {
    if (item < 0) return false;
    e.type = pot::E_OBS;
    e.key = "obs:item:" + std::to_string(item);
    e.title = itemLabel(item);
    std::string b;
    if (const CItem* c = contentItem(item)) { if (c->desc && c->desc[0]) b += std::string(c->desc) + ". "; }
    else for (int i = 0; i < RECIPE_COUNT; i++) if (RECIPES[i].out == item && RECIPES[i].hint && RECIPES[i].hint[0]) { b += std::string(RECIPES[i].hint) + " "; break; }
    BlockId blk = itemBlock(item);
    if (blk != B_AIR && validBlock(blk)) {
        const BlockDef& d = BLOCKS[blk];
        char h[160];
        snprintf(h, sizeof h, "As a block it takes about %.1f s to break by hand%s%s. ", d.hardness,
                 d.needs != TOOL_NONE ? ", and gives nothing without " : d.tool != TOOL_NONE ? ", faster with " : "",
                 d.needs != TOOL_NONE ? toolName(d.needs) : d.tool != TOOL_NONE ? toolName(d.tool) : "");
        b += h;
        if (d.flammable) b += "It burns. ";
    }
    {   // where it comes from in the wild
        std::string src;
        int n = 0;
        for (int i = 0; i < B_COUNT && n < 4; i++) if (BLOCKS[i].name && BLOCKS[i].drop == item && i != (int)blk) { src += (src.empty() ? "" : ", ") + std::string(BLOCKS[i].name); n++; }
        if (!src.empty()) b += "Found by breaking: " + src + ". ";
    }
    if (float fu = fireFuel(item); fu > 0) { char f[80]; snprintf(f, sizeof f, "Fuel: it burns about %.0f s on a fire. ", fu); b += f; }
    if (const surv::Food* fo = surv::foodOf(item)) {
        char f[120];
        snprintf(f, sizeof f, "Food: %.0f against hunger, %.0f against thirst%s. ", fo->hunger, fo->thirst, fo->risk ? ", with some risk eaten as it is" : "");
        b += f;
    }
    if (int ck = cookedOf(item); ck >= 0) b += "Cooked on a campfire it becomes " + itemLabel(ck) + ". ";
    std::string mk = makingText(item, 3);
    if (!mk.empty()) b += "\nMade from: " + mk + ".";
    int total = 0;
    std::string us = usesText(item, 8, &total);
    if (!us.empty()) b += "\nWorth trying: " + us + (total > 8 ? " and " + std::to_string(total - 8) + " more" : "") + ".";
    else b += "\nNothing else is made from it that you know of.";
    e.body = b;
    return true;
}

void researchInit() { pot::studyHook = researchStudy; }

// First time held (play.cpp's updateKnown): a "Made" entry in the notebook you carry, for things that are made.
void researchFirstHeld(int item) {
    if (item < 0 || isDocItem(item)) return;
    pot::Doc* nb = carriedNotebook();
    if (!nb) return;
    std::string mk = makingText(item, 2);
    if (mk.empty()) return;
    pot::Entry e;
    e.type = pot::E_METHOD;
    e.key = "made:" + std::to_string(item);
    if (pot::docFind(*nb, e.key.c_str())) return;
    e.title = "Made: " + itemLabel(item);
    int day = (int)(g_time / surv::DAY_LEN) + 1;
    e.body = "First had on day " + std::to_string(day) + ". " + mk + ".";
    pot::docPut(*nb, e);
}

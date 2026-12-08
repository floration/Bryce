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
    case AT_HAND: return TR("by hand");
    case AT_BENCH: return TR("at a workbench");
    case AT_ANVIL: return TR("at an anvil");
    case AT_CAMPFIRE: return TR("on a campfire");
    case AT_SMELTER: return TR("in a smelter");
    }
    return at >= 0 ? TRF("at the %s", itemLabel(at).c_str()) : std::string(TR("at a station"));
}
static std::string nameN(int item, int n) {
    std::string s = item == ANY_LOG ? std::string(TR("log")) : itemLabel(item);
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
        s += TR(r.bench ? ", at a workbench" : ", by hand");
        if (r.tool != TOOL_NONE) s += TRF(" with %s", toolName(r.tool));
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
        v.push_back(s + TRF(", worked %s", atText(p.at).c_str()));
    }
    std::string out;
    for (auto& s : v) out += (out.empty() ? "" : TR("; or ")) + s;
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
            if (in.n > 0 && (in.item == item || (in.item == ANY_LOG && contentHasTag(item, "log")))) { add(RECIPES[i].out, TR(RECIPES[i].bench ? "at a workbench" : "by hand")); break; }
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
    if (const CItem* c = contentItem(item)) { if (c->desc && c->desc[0]) b += std::string(TR(c->desc)) + ". "; }
    else for (int i = 0; i < RECIPE_COUNT; i++) if (RECIPES[i].out == item && RECIPES[i].hint && RECIPES[i].hint[0]) { b += std::string(TR(RECIPES[i].hint)) + " "; break; }
    BlockId blk = itemBlock(item);
    if (blk != B_AIR && validBlock(blk)) {
        const BlockDef& d = BLOCKS[blk];
        char h[160];
        snprintf(h, sizeof h, TR("As a block it takes about %.1f s to break by hand%s%s. "), d.hardness,
                 d.needs != TOOL_NONE ? TR(", and gives nothing without ") : d.tool != TOOL_NONE ? TR(", faster with ") : "",
                 d.needs != TOOL_NONE ? toolName(d.needs) : d.tool != TOOL_NONE ? toolName(d.tool) : "");
        b += h;
        if (d.flammable) b += TR("It burns. ");
    }
    {   // where it comes from in the wild
        std::string src;
        int n = 0;
        for (int i = 0; i < B_COUNT && n < 4; i++) if (BLOCKS[i].name && BLOCKS[i].drop == item && i != (int)blk) { src += (src.empty() ? "" : ", ") + std::string(TR(BLOCKS[i].name)); n++; }
        if (!src.empty()) b += TRF("Found by breaking: %s. ", src.c_str());
    }
    if (float fu = fireFuel(item); fu > 0) { char f[80]; b += TRF("Fuel: it burns about %.0f s on a fire. ", fu); }
    if (const surv::Food* fo = surv::foodOf(item)) {
        b += TRF("Food: %.0f against hunger, %.0f against thirst%s. ", fo->hunger, fo->thirst, fo->risk ? TR(", with some risk eaten as it is") : "");
    }
    if (int ck = cookedOf(item); ck >= 0) b += TRF("Cooked on a campfire it becomes %s. ", itemLabel(ck).c_str());
    std::string mk = makingText(item, 3);
    if (!mk.empty()) b += TRF("\nMade from: %s.", mk.c_str());
    int total = 0;
    std::string us = usesText(item, 8, &total);
    if (!us.empty()) b += total > 8 ? TRF("\nWorth trying: %s and %d more.", us.c_str(), total - 8) : TRF("\nWorth trying: %s.", us.c_str());
    else b += TR("\nNothing else is made from it that you know of.");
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
    e.title = TRF("Made: %s", itemLabel(item).c_str());
    int day = (int)(g_time / surv::DAY_LEN) + 1;
    e.body = TRF("First had on day %d. %s.", day, mk.c_str());
    pot::docPut(*nb, e);
}

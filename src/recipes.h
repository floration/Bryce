#pragma once
// Hand crafting: a list of recipes, each made from what is in the pack. Tools named by a recipe are used, not used up.
#include "pack.h"
#include <cstdint>
#include <string>

constexpr int ANY_LOG = -2;  // recipe input: any kind of log
struct Ingredient { int item, n; };
struct Recipe {
    const char* name;
    int out, outN;
    Ingredient in[4];
    int tool;  // ToolKind needed in the pack (TOOL_NONE: none)
    const char* hint;
    bool bench = false;  // made at a workbench (stations and other built things), not in the hand
};
extern const Recipe RECIPES[];
extern const int RECIPE_COUNT;
int have(Pack& p, int item);  // count, with ANY_LOG summing every log
// Why it can't be made now (nullptr: it can).
const char* craftBlocked(Pack& p, const Recipe& r);
// What you have come across (v101): every item you have held. A recipe is listed once you have held each of its
// ingredients at least once, so the lists grow as you find things instead of showing everything at the start.
struct Known {
    uint8_t bits[4096] = {};
    bool has(int item) const { return item >= 0 && item < 32768 && (bits[item >> 3] >> (item & 7) & 1); }
    bool mark(int item) {  // true: new
        if (item < 0 || item >= 32768 || has(item)) return false;
        bits[item >> 3] |= (uint8_t)(1 << (item & 7));
        return true;
    }
};
// v128: a recipe is listed once you have held each ingredient (any one member of a group such as "any log"), and,
// when it needs a tool, a tool of that kind and tier; a tool item it names must have been held too.
bool recipeKnown(const Known& k, const Recipe& r);
bool refKnown(const Known& k, int ref);                  // an item, ANY_LOG or a content group (content.h)
bool toolKnown(const Known& k, int kind, int tier = 0);
bool contentRecipeKnown(const Known& k, int recipe);     // a tech-tree recipe (content.h)
// The crafting grid (v101): shapeless. Slots make a recipe when they hold the same kinds of item as it (any log
// counts as a log) and at least as many of each; exact amounts are listed first. The pack's grid makes hand
// recipes, the workbench's makes those and its own (bench) ones. Returns how many matched (at most max).
int gridMatches(const Slot* g, int n, bool bench, int* out, int max);
// Take one making's worth of a recipe out of the slots (false, and nothing taken, if they don't hold it).
bool gridTake(Slot* g, int n, const Recipe& r);
// How many of a recipe's inputs the slots hold: the number of times it could be made from them.
int gridTimes(const Slot* g, int n, const Recipe& r);
bool packHasTool(Pack& p, int kind);
const char* toolName(int kind);  // "a stone axe" ...
// Make one; documents (notebooks) are added to the pottery state's document list.
pot::Result craft(Pack& p, int recipe, pot::State& s);

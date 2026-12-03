#pragma once
// Hand crafting: a list of recipes, each made from what is in the pack. Tools named by a recipe are used, not used up.
#include "pack.h"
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
// Make one; documents (notebooks) are added to the pottery state's document list.
pot::Result craft(Pack& p, int recipe, pot::State& s);

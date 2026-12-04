// Integration recipes that join the tech tree's chunks to the other threads' items (content.h).
#include "content.h"
#include "blocks.h"

static const CRecipe RECIPES_[] = {
    // v96: the radio nav beacon (survival thread, nav.cpp) arrives with electricity; it needs power (world_b5.cpp)
    {"Radio nav beacon", blockItem(B_BEACON), 1, {{"radio", 1}, {"wire", 4}, {IT_COPPER_INGOT, 2}, {IT_PLANKS, 4}}, AT_BENCH, TOOL_NONE, 0},
};
CONTENT_CHUNK(bridge, CONTENT_NONE, CONTENT_NONE, CONTENT_ARR(RECIPES_), CONTENT_NONE, CONTENT_NONE);

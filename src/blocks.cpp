#include "blocks.h"

// name, shape, top, side, bottom, hardness, tool, needs, drop, count, flammable
const BlockDef BLOCKS[B_COUNT] = {
    {"Air", SH_NONE, TX_NONE, TX_NONE, TX_NONE, 0, TOOL_NONE, TOOL_NONE, -1, 0, false},
    {"Grass", SH_CUBE, TX_GRASS_TOP, TX_GRASS_SIDE, TX_DIRT, 0.9f, TOOL_DIGGER, TOOL_NONE, IT_DIRT, 1, false},
    {"Dirt", SH_CUBE, TX_DIRT, TX_DIRT, TX_DIRT, 0.8f, TOOL_DIGGER, TOOL_NONE, IT_DIRT, 1, false},
    {"Stone", SH_CUBE, TX_STONE, TX_STONE, TX_STONE, 12.0f, TOOL_HAMMER, TOOL_HAMMER, IT_COBBLE, 1, false},
    {"Sand", SH_CUBE, TX_SAND, TX_SAND, TX_SAND, 0.7f, TOOL_DIGGER, TOOL_NONE, IT_SAND, 1, false},
    {"Gravel", SH_CUBE, TX_GRAVEL, TX_GRAVEL, TX_GRAVEL, 1.0f, TOOL_DIGGER, TOOL_NONE, IT_GRAVEL, 1, false},
    {"Clay", SH_CUBE, TX_CLAY, TX_CLAY, TX_CLAY, 1.2f, TOOL_DIGGER, TOOL_NONE, IT_CLAY, 2, false},
    {"Water", SH_LIQUID, TX_WATER, TX_WATER, TX_WATER, 0, TOOL_NONE, TOOL_NONE, -1, 0, false},
    {"Oak log", SH_CUBE, TX_LOG_TOP, TX_LOG_SIDE, TX_LOG_TOP, 9.0f, TOOL_AXE, TOOL_AXE, IT_LOG, 1, true},
    {"Oak leaves", SH_CUBE, TX_LEAVES, TX_LEAVES, TX_LEAVES, 0.4f, TOOL_KNIFE, TOOL_NONE, IT_STICK, 1, true},
    {"Birch log", SH_CUBE, TX_LOG_TOP, TX_BIRCH_SIDE, TX_LOG_TOP, 8.0f, TOOL_AXE, TOOL_AXE, IT_BIRCH_LOG, 1, true},
    {"Birch leaves", SH_CUBE, TX_BIRCH_LEAVES, TX_BIRCH_LEAVES, TX_BIRCH_LEAVES, 0.4f, TOOL_KNIFE, TOOL_NONE, IT_STICK, 1, true},
    {"Pine log", SH_CUBE, TX_LOG_TOP, TX_PINE_SIDE, TX_LOG_TOP, 9.0f, TOOL_AXE, TOOL_AXE, IT_PINE_LOG, 1, true},
    {"Pine needles", SH_CUBE, TX_NEEDLES, TX_NEEDLES, TX_NEEDLES, 0.4f, TOOL_KNIFE, TOOL_NONE, IT_STICK, 1, true},
    {"Stone", SH_CUBE, TX_COBBLE, TX_COBBLE, TX_COBBLE, 3.0f, TOOL_HAMMER, TOOL_NONE, IT_COBBLE, 1, false},
    {"Planks", SH_CUBE, TX_PLANKS, TX_PLANKS, TX_PLANKS, 2.5f, TOOL_AXE, TOOL_NONE, IT_PLANKS, 1, true},
    {"Bedrock", SH_CUBE, TX_BEDROCK, TX_BEDROCK, TX_BEDROCK, -1, TOOL_NONE, TOOL_NONE, -1, 0, false},
    {"Tall grass", SH_CROSS, TX_TALLGRASS, TX_TALLGRASS, TX_TALLGRASS, 0.1f, TOOL_KNIFE, TOOL_NONE, IT_FIBER, 1, true},
    {"Reeds", SH_CROSS, TX_REEDS, TX_REEDS, TX_REEDS, 0.2f, TOOL_KNIFE, TOOL_NONE, IT_REED, 1, true},
    {"Loose stones", SH_FLAT, TX_LOOSE_STONES, TX_LOOSE_STONES, TX_LOOSE_STONES, 0.15f, TOOL_NONE, TOOL_NONE, IT_STONE, 1, false},
    {"Flint pebbles", SH_FLAT, TX_FLINT_PEBBLES, TX_FLINT_PEBBLES, TX_FLINT_PEBBLES, 0.15f, TOOL_NONE, TOOL_NONE, IT_FLINT, 1, false},
    {"Fallen sticks", SH_FLAT, TX_STICKS, TX_STICKS, TX_STICKS, 0.15f, TOOL_NONE, TOOL_NONE, IT_STICK, 2, true},
    {"Study table", SH_MODEL, TX_PLANKS, TX_PLANKS, TX_PLANKS, 1.5f, TOOL_AXE, TOOL_NONE, IT_STUDY, 1, true},
    {"Potter's bench", SH_MODEL, TX_PLANKS, TX_PLANKS, TX_PLANKS, 1.5f, TOOL_AXE, TOOL_NONE, IT_POTBENCH, 1, true},
    {"Drying rack", SH_MODEL, TX_LOG_SIDE, TX_LOG_SIDE, TX_LOG_SIDE, 1.0f, TOOL_AXE, TOOL_NONE, IT_RACK, 1, true},
    {"Rough kiln", SH_MODEL, TX_COBBLE, TX_COBBLE, TX_COBBLE, 3.0f, TOOL_HAMMER, TOOL_NONE, IT_KILN, 1, false},
    {"Dropped belongings", SH_MODEL, TX_DIRT, TX_DIRT, TX_DIRT, 0.3f, TOOL_NONE, TOOL_NONE, -1, 0, false},
    {"Pin board", SH_MODEL, TX_PLANKS, TX_PLANKS, TX_PLANKS, 1.0f, TOOL_AXE, TOOL_NONE, IT_PINBOARD, 1, true},
    {"Packed snow", SH_CUBE, TX_SNOW, TX_SNOW, TX_SNOW, 0.6f, TOOL_DIGGER, TOOL_NONE, -1, 0, false},
    {"Granite", SH_CUBE, TX_GRANITE, TX_GRANITE, TX_GRANITE, 15.0f, TOOL_HAMMER, TOOL_HAMMER, B_GRANITE, 1, false},
    {"Limestone", SH_CUBE, TX_LIMESTONE, TX_LIMESTONE, TX_LIMESTONE, 9.0f, TOOL_HAMMER, TOOL_HAMMER, B_LIMESTONE, 1, false},
    {"Sandstone", SH_CUBE, TX_SANDSTONE, TX_SANDSTONE, TX_SANDSTONE, 7.0f, TOOL_HAMMER, TOOL_HAMMER, B_SANDSTONE, 1, false},
    {"Slate", SH_CUBE, TX_SLATE, TX_SLATE, TX_SLATE, 10.0f, TOOL_HAMMER, TOOL_HAMMER, B_SLATE, 1, false},
    {"Basalt", SH_CUBE, TX_BASALT, TX_BASALT, TX_BASALT, 16.0f, TOOL_HAMMER, TOOL_HAMMER, B_BASALT, 1, false},
    {"Coal seam", SH_CUBE, TX_COAL_ORE, TX_COAL_ORE, TX_COAL_ORE, 8.0f, TOOL_HAMMER, TOOL_HAMMER, B_COAL_ORE, 1, true},
    {"Copper ore (chalcopyrite)", SH_CUBE, TX_COPPER_ORE, TX_COPPER_ORE, TX_COPPER_ORE, 13.0f, TOOL_HAMMER, TOOL_HAMMER, B_COPPER_ORE, 1, false},
    {"Tin ore (cassiterite)", SH_CUBE, TX_TIN_ORE, TX_TIN_ORE, TX_TIN_ORE, 13.0f, TOOL_HAMMER, TOOL_HAMMER, B_TIN_ORE, 1, false},
    {"Iron ore (hematite)", SH_CUBE, TX_IRON_ORE, TX_IRON_ORE, TX_IRON_ORE, 14.0f, TOOL_HAMMER, TOOL_HAMMER, B_IRON_ORE, 1, false},
    {"Mud", SH_CUBE, TX_MUD, TX_MUD, TX_MUD, 1.0f, TOOL_DIGGER, TOOL_NONE, B_MUD, 1, false},
    {"Dry grass", SH_CUBE, TX_DRY_GRASS_TOP, TX_DRY_GRASS_SIDE, TX_DIRT, 0.9f, TOOL_DIGGER, TOOL_NONE, IT_DIRT, 1, false},
    {"Autumn leaves", SH_CUBE, TX_AUTUMN_LEAVES, TX_AUTUMN_LEAVES, TX_AUTUMN_LEAVES, 0.4f, TOOL_KNIFE, TOOL_NONE, IT_STICK, 1, true},
    {"Golden leaves", SH_CUBE, TX_GOLD_LEAVES, TX_GOLD_LEAVES, TX_GOLD_LEAVES, 0.4f, TOOL_KNIFE, TOOL_NONE, IT_STICK, 1, true},
    {"Mushroom stem", SH_CUBE, TX_MUSH_STEM, TX_MUSH_STEM, TX_MUSH_STEM, 1.5f, TOOL_AXE, TOOL_NONE, -1, 0, true},
    {"Red mushroom cap", SH_CUBE, TX_MUSH_CAP_RED, TX_MUSH_CAP_RED, TX_MUSH_STEM, 1.0f, TOOL_KNIFE, TOOL_NONE, -1, 0, true},
    {"Brown mushroom cap", SH_CUBE, TX_MUSH_CAP_BROWN, TX_MUSH_CAP_BROWN, TX_MUSH_STEM, 1.0f, TOOL_KNIFE, TOOL_NONE, -1, 0, true},
    {"Mushrooms", SH_CROSS, TX_MUSHROOMS, TX_MUSHROOMS, TX_MUSHROOMS, 0.1f, TOOL_NONE, TOOL_NONE, -1, 0, false},
    {"Shelf fungus", SH_FLAT, TX_SHELF_FUNGUS, TX_SHELF_FUNGUS, TX_SHELF_FUNGUS, 0.2f, TOOL_KNIFE, TOOL_NONE, -1, 0, false},
    {"Lava", SH_CUBE, TX_LAVA, TX_LAVA, TX_LAVA, 1e9f, TOOL_NONE, TOOL_NONE, -1, 0, false},
    {"Obsidian", SH_CUBE, TX_OBSIDIAN, TX_OBSIDIAN, TX_OBSIDIAN, 30.0f, TOOL_HAMMER, TOOL_HAMMER, -1, 0, false},
    {"Black sand", SH_CUBE, TX_BLACK_SAND, TX_BLACK_SAND, TX_BLACK_SAND, 0.7f, TOOL_DIGGER, TOOL_NONE, IT_SAND, 1, false},
    {"Ice", SH_CUBE, TX_ICE, TX_ICE, TX_ICE, 1.0f, TOOL_HAMMER, TOOL_NONE, -1, 0, false},
    {"Packed ice", SH_CUBE, TX_PACKED_ICE, TX_PACKED_ICE, TX_PACKED_ICE, 1.6f, TOOL_HAMMER, TOOL_NONE, -1, 0, false},
    {"Salt crust", SH_CUBE, TX_SALT, TX_SALT, TX_SALT, 0.7f, TOOL_NONE, TOOL_NONE, -1, 0, false},
    {"Lush grass", SH_CUBE, TX_LUSH_GRASS_TOP, TX_LUSH_GRASS_SIDE, TX_DIRT, 0.9f, TOOL_DIGGER, TOOL_NONE, IT_DIRT, 1, false},
    {"Sandy grass", SH_CUBE, TX_SANDY_GRASS_TOP, TX_SANDY_GRASS_SIDE, TX_SAND, 0.8f, TOOL_DIGGER, TOOL_NONE, IT_SAND, 1, false},
    {"Peat", SH_CUBE, TX_PEAT, TX_PEAT, TX_PEAT, 0.9f, TOOL_DIGGER, TOOL_NONE, IT_DIRT, 1, true},
    {"Travertine", SH_CUBE, TX_TRAVERTINE, TX_TRAVERTINE, TX_TRAVERTINE, 7.0f, TOOL_HAMMER, TOOL_HAMMER, B_TRAVERTINE, 1, false},
    {"Sulfur crust", SH_CUBE, TX_SULFUR, TX_SULFUR, TX_TRAVERTINE, 1.2f, TOOL_HAMMER, TOOL_NONE, B_SULFUR, 1, false},
    {"Geyser vent", SH_CUBE, TX_GEYSER, TX_TRAVERTINE, TX_TRAVERTINE, 1e9f, TOOL_NONE, TOOL_NONE, -1, 0, false},
    {"Scoria", SH_CUBE, TX_SCORIA, TX_SCORIA, TX_SCORIA, 4.0f, TOOL_HAMMER, TOOL_NONE, B_SCORIA, 1, false},
    {"Tuff", SH_CUBE, TX_TUFF, TX_TUFF, TX_TUFF, 6.0f, TOOL_HAMMER, TOOL_HAMMER, B_TUFF, 1, false},
    {"Volcanic ash", SH_CUBE, TX_ASH, TX_ASH, TX_ASH, 0.7f, TOOL_DIGGER, TOOL_NONE, B_ASH, 1, false},
    {"Rusty soil", SH_CUBE, TX_GOSSAN, TX_GOSSAN, TX_GOSSAN, 1.1f, TOOL_DIGGER, TOOL_NONE, B_GOSSAN, 1, false},
    {"Tar", SH_CUBE, TX_TAR, TX_TAR, TX_TAR, 1.5f, TOOL_DIGGER, TOOL_NONE, B_TAR, 1, true},
    {"Native copper", SH_CUBE, TX_NATIVE_COPPER, TX_NATIVE_COPPER, TX_NATIVE_COPPER, 12.0f, TOOL_HAMMER, TOOL_HAMMER, B_NATIVE_COPPER, 1, false},
    {"Malachite", SH_CUBE, TX_MALACHITE, TX_MALACHITE, TX_MALACHITE, 6.0f, TOOL_HAMMER, TOOL_HAMMER, B_MALACHITE, 1, false},
    {"Tin gravel", SH_CUBE, TX_TIN_GRAVEL, TX_TIN_GRAVEL, TX_TIN_GRAVEL, 1.0f, TOOL_DIGGER, TOOL_NONE, B_TIN_GRAVEL, 1, false},
    {"Bog iron", SH_CUBE, TX_BOG_IRON, TX_BOG_IRON, TX_BOG_IRON, 1.4f, TOOL_DIGGER, TOOL_NONE, B_BOG_IRON, 1, false},
    {"Magnetite", SH_CUBE, TX_MAGNETITE, TX_MAGNETITE, TX_MAGNETITE, 15.0f, TOOL_HAMMER, TOOL_HAMMER, B_MAGNETITE, 1, false},
    {"Fireclay", SH_CUBE, TX_FIRECLAY, TX_FIRECLAY, TX_FIRECLAY, 2.0f, TOOL_DIGGER, TOOL_NONE, B_FIRECLAY, 1, false},
    {"Flint nodules", SH_CUBE, TX_FLINT_BAND, TX_FLINT_BAND, TX_FLINT_BAND, 9.0f, TOOL_HAMMER, TOOL_HAMMER, B_FLINT_BAND, 1, false},
    {"Quartz", SH_CUBE, TX_QUARTZ, TX_QUARTZ, TX_QUARTZ, 14.0f, TOOL_HAMMER, TOOL_HAMMER, B_QUARTZ, 1, false},
    {"Galena", SH_CUBE, TX_GALENA, TX_GALENA, TX_GALENA, 11.0f, TOOL_HAMMER, TOOL_HAMMER, B_GALENA, 1, false},
    {"Sphalerite", SH_CUBE, TX_SPHALERITE, TX_SPHALERITE, TX_SPHALERITE, 11.0f, TOOL_HAMMER, TOOL_HAMMER, B_SPHALERITE, 1, false},
};

static const char* MAT_NAMES[] = {"Stick", "Flint", "Plant fiber", "Cordage", "Clay", "Reed", "Paper",
                                  "Wet pot", "Leather-hard pot", "Dry pot", "Fired pot", "Pot of water", "Shards", "Pot former"};
static const char* TOOL_NAMES[] = {"Flint knife", "Stone axe", "Stone hammer", "Digging stick"};

bool validItem(int id) {
    if (id > 0 && id < B_COUNT) return itemBlock(id) != B_AIR || id == B_GRASS;
    if (id >= IT_STICK && id < IT_LAST_MATERIAL) return true;
    if (isToolItem(id)) return true;
    return isDocItem(id);
}

const char* itemName(int id) {
    if (id > 0 && id < B_COUNT) return BLOCKS[id].name;
    if (id >= IT_STICK && id < IT_LAST_MATERIAL) return MAT_NAMES[id - IT_STICK];
    if (isToolItem(id)) return TOOL_NAMES[id - IT_KNIFE];
    if (isDocItem(id)) return "Written document";
    return "?";
}

int stackMax(int id) {
    if (isDocItem(id) || isToolItem(id) || id == IT_FORMER) return 1;
    if (id == IT_POT_WET || id == IT_POT_LEATHER || id == IT_POT_DRY || id == IT_POT) return 8;
    if (id == IT_POT_WATER) return 4;
    if (id >= B_STUDY && id <= B_PINBOARD) return 4;
    return 64;
}

uint8_t itemBlock(int id) {
    switch (id) {
    case IT_DIRT: case IT_SAND: case IT_GRAVEL: case IT_LOG: case IT_BIRCH_LOG: case IT_PINE_LOG:
    case IT_COBBLE: case IT_PLANKS: case IT_STUDY: case IT_POTBENCH: case IT_RACK: case IT_KILN: case IT_PINBOARD:
    case B_GRANITE: case B_LIMESTONE: case B_SANDSTONE: case B_SLATE: case B_BASALT:
    case B_COAL_ORE: case B_COPPER_ORE: case B_TIN_ORE: case B_IRON_ORE: case B_MUD:
    case B_NATIVE_COPPER: case B_MALACHITE: case B_TIN_GRAVEL: case B_BOG_IRON: case B_MAGNETITE: case B_FIRECLAY:
    case B_FLINT_BAND: case B_QUARTZ: case B_GALENA: case B_SPHALERITE:
        return (uint8_t)id;
    default: return B_AIR;
    }
}

int toolKind(int id) {
    switch (id) {
    case IT_KNIFE: return TOOL_KNIFE;
    case IT_AXE: return TOOL_AXE;
    case IT_HAMMER: return TOOL_HAMMER;
    case IT_DIGGER: return TOOL_DIGGER;
    default: return TOOL_NONE;
    }
}

float toolSpeed(int id, uint8_t b) {
    if (b >= B_COUNT) return 1;
    int k = toolKind(id);
    if (k != TOOL_NONE && k == BLOCKS[b].tool) return k == TOOL_AXE ? 4.5f : k == TOOL_HAMMER ? 3.0f : 3.0f;
    return 1;
}

bool canHarvest(int id, uint8_t b) {
    if (b >= B_COUNT) return false;
    return BLOCKS[b].needs == TOOL_NONE || toolKind(id) == BLOCKS[b].needs;
}

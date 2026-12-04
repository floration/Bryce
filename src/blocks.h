#pragma once
#include <algorithm>
#include <cmath>
// Blocks and items of the rebuilt game. Ids are stable and only ever appended: saves store them directly.
// Nothing here depends on the window, the GPU or other game state, so tests can use it headless.
#include <cstdint>

// ---------------- textures ----------------
// 16x16 tiles in a 256x256 atlas (16 x 16 tiles), filled by atlas.cpp from tools/atlas.py.
enum Tex : uint16_t {
    TX_NONE = 0xFFFF,
    TX_GRASS_TOP = 0, TX_GRASS_SIDE, TX_DIRT, TX_STONE, TX_SAND, TX_GRAVEL, TX_CLAY, TX_COBBLE,
    TX_LOG_SIDE, TX_LOG_TOP, TX_BIRCH_SIDE, TX_PINE_SIDE, TX_LEAVES, TX_BIRCH_LEAVES, TX_NEEDLES, TX_PLANKS,
    TX_BEDROCK, TX_WATER, TX_TALLGRASS, TX_REEDS, TX_LOOSE_STONES, TX_FLINT_PEBBLES, TX_STICKS, TX_SNOW,
    TX_GRANITE, TX_LIMESTONE, TX_SANDSTONE, TX_SLATE, TX_BASALT, TX_COAL_ORE, TX_COPPER_ORE, TX_TIN_ORE,
    TX_IRON_ORE, TX_MUD, TX_DRY_GRASS_TOP, TX_DRY_GRASS_SIDE,
    TX_XRAY_COAL, TX_XRAY_COPPER, TX_XRAY_TIN, TX_XRAY_IRON, TX_XRAY_CAVE, TX_XRAY_WATER,
    TX_AUTUMN_LEAVES, TX_GOLD_LEAVES, TX_MUSH_STEM, TX_MUSH_CAP_RED, TX_MUSH_CAP_BROWN, TX_MUSHROOMS, TX_SHELF_FUNGUS, TX_LAVA, TX_OBSIDIAN, TX_BLACK_SAND,  // the ore view's bright ore tiles
    TX_ICE, TX_PACKED_ICE, TX_SALT,
    TX_LUSH_GRASS_TOP, TX_LUSH_GRASS_SIDE, TX_SANDY_GRASS_TOP, TX_SANDY_GRASS_SIDE, TX_PEAT,
    TX_TRAVERTINE, TX_SULFUR, TX_GEYSER, TX_SCORIA, TX_TUFF, TX_ASH, TX_GOSSAN, TX_TAR,
    TX_NATIVE_COPPER, TX_MALACHITE, TX_TIN_GRAVEL, TX_BOG_IRON, TX_MAGNETITE, TX_FIRECLAY, TX_FLINT_BAND, TX_QUARTZ,
    TX_GALENA, TX_SPHALERITE, TX_XRAY_PBZN, TX_XRAY_MINERAL,
    TX_GOLD_GRAVEL, TX_GOLD_ORE, TX_SILVER_ORE, TX_PENTLANDITE, TX_LATERITE, TX_SCHEELITE, TX_WOLFRAMITE, TX_BAUXITE, TX_MAGNESITE, TX_CHROMITE, TX_MANGANESE, TX_MOLYBDENITE, TX_SPODUMENE, TX_BASTNASITE, TX_PYROCHLORE, TX_MONAZITE_SAND, TX_REE_CLAY, TX_ILMENITE_SAND, TX_RUTILE, TX_URANINITE, TX_KAOLIN, TX_MICA, TX_DOLOSTONE, TX_SILICA_SAND, TX_FELDSPAR, TX_GARNET, TX_GRAPHITE, TX_HALITE, TX_BORAX, TX_PHOSPHORITE, TX_FLUORITE, TX_GYPSUM, TX_TRONA, TX_POTASH, TX_KIMBERLITE, TX_DIAMOND_GRAVEL, TX_OIL_SAND, TX_GAS_ROCK, TX_BRINE_ROCK, TX_HOT_ROCK, TX_CLEAR_QUARTZ, TX_SERPENTINITE, TX_CARBONATITE, TX_XRAY_FUEL,
    TX_SCHIST, TX_GNEISS, TX_MARBLE, TX_GABBRO,
    // (block tiles past the first 128 go after the item icons, from tile 160)
    TX_LAVA2 = 160, TX_LAVA3, TX_LAVA4,
    TX_MOSS, TX_MYCELIUM, TX_GLOWCAP, TX_HANGING_ROOTS, TX_CAVE_VINES, TX_GLOW_MOSS, TX_LICHEN, TX_ICICLE, TX_BLUE_ICE, TX_PERMAFROST, TX_FROST_CRYSTAL, TX_PUFFBALL, TX_AMETHYST, TX_CALCITE, TX_CRYSTAL_SHARD, TX_DRIPSTONE, TX_STALACTITE, TX_FOSSIL, TX_SULFUR_CRYSTAL, TX_ACID, TX_WEB, TX_RESIN, TX_EGGS, TX_BONES, TX_BLIGHT, TX_FERN, TX_FLOWERS_Y, TX_FLOWERS_R, TX_FLOWERS_B, TX_HEATHER, TX_BERRY_BUSH, TX_SHRUB, TX_DEAD_BUSH, TX_CACTUS, TX_SUCCULENT, TX_LILY_PAD, TX_SEAGRASS_BED, TX_CORAL_RED, TX_CORAL_YELLOW, TX_ACACIA_SIDE, TX_ACACIA_LEAVES, TX_JUNGLE_SIDE, TX_JUNGLE_LEAVES, TX_WILLOW_LEAVES, TX_PALM_SIDE, TX_PALM_LEAVES, 
    TX_PAHOEHOE, TX_AA, TX_COLUMN_BASALT_TOP, TX_COLUMN_BASALT, TX_PILLOW_BASALT, TX_PUMICE, TX_PETRIFIED_WOOD, TX_FULGURITE, TX_IMPACT_GLASS, TX_SELENITE, TX_NODULES, TX_HORNFELS, TX_SAPROLITE, TX_RED_SANDSTONE, TX_SEPTARIAN, TX_REACTOR_ORE,
    TX_SALT_WATER, TX_BRACKISH_WATER, TX_MUDDY_WATER, TX_MUD_POOL, TX_TAR_POOL, TX_CRUDE_OIL, TX_BRINE, TX_SLUSH, TX_HOT_WATER, TX_QUICKSAND,
    TX_LOAM, TX_SILT, TX_CLAY_SOIL, TX_SHALE, TX_CONGLOMERATE, TX_QUARTZITE, TX_SCREE, TX_REGOLITH,
    TX_SHELLS, TX_DRIFTWOOD,
    // plants (tools/plants.py)
    TX_SPRUCE_BARK = 256, TX_CEDAR_BARK, TX_REDWOOD_BARK, TX_CYPRESS_BARK, TX_MAPLE_BARK, TX_BEECH_BARK, TX_CHERRY_BARK, TX_OLIVE_BARK, TX_CORK_BARK, TX_EUCALYPTUS_BARK, TX_BAOBAB_BARK, TX_MANGROVE_BARK, TX_JOSHUA_BARK, TX_DRAGON_BARK, TX_MAHOGANY_BARK, TX_ASPEN_BARK, TX_JUNIPER_BARK, TX_RUBBER_BARK, TX_TEAK_BARK, TX_KAPOK_BARK, TX_BANANA_BARK, TX_POPLAR_BARK, TX_ALDER_BARK, TX_APPLE_BARK, TX_HAZEL_BARK, TX_SPRUCE_NEEDLES, TX_FIR_NEEDLES, TX_LARCH_NEEDLES, TX_CEDAR_LEAVES, TX_REDWOOD_NEEDLES, TX_CYPRESS_LEAVES, TX_MAPLE_LEAVES, TX_BEECH_LEAVES, TX_CHERRY_BLOSSOM, TX_OLIVE_LEAVES, TX_EUCALYPTUS_LEAVES, TX_MANGROVE_LEAVES, TX_JOSHUA_LEAVES, TX_DRAGON_LEAVES, TX_ASPEN_LEAVES, TX_JUNIPER_LEAVES, TX_TREE_FERN_FRONDS, TX_RUBBER_LEAVES, TX_TEAK_LEAVES, TX_BANANA_LEAVES, TX_POPLAR_LEAVES, TX_ALDER_LEAVES, TX_APPLE_LEAVES, TX_HAZEL_LEAVES, TX_COCONUT_FRONDS, TX_GORSE, TX_BROOM, TX_ROSEMARY, TX_LAVENDER, TX_SAGEBRUSH, TX_CREOSOTE, TX_BLUEBERRY, TX_HAWTHORN, TX_HOLLY, TX_RHODODENDRON, TX_SALTBUSH, TX_THORNBUSH, TX_DWARF_WILLOW, TX_GIANT_ROSETTE, TX_CUSHION_PLANT, TX_PAPYRUS, TX_TEA_BUSH, TX_BAMBOO, TX_RASPBERRY, TX_BLACKBERRY, TX_CRANBERRY, TX_HIBISCUS, TX_OLEANDER, TX_ALOE, TX_POPPY, TX_CORNFLOWER, TX_BLUEBELL, TX_DAISY, TX_LUPINE, TX_SUNFLOWER, TX_ORCHID, TX_EDELWEISS, TX_GENTIAN, TX_DESERT_MARIGOLD, TX_FIREWEED, TX_COTTON_GRASS, TX_TULIP, TX_BUTTERCUP, TX_FOXGLOVE, TX_MARSH_MARIGOLD, TX_SAXIFRAGE, TX_BIRD_OF_PARADISE, TX_PROTEA, TX_IRIS, TX_CLOVER, TX_CALIFORNIA_POPPY, TX_ASTER, TX_TIGER_LILY, TX_PEONY, TX_FORGET_ME_NOT, TX_PRIMROSE, TX_WINDFLOWER, TX_YARROW, TX_HEATH_ORCHID, TX_OAK_SAPLING, TX_BIRCH_SAPLING, TX_PINE_SAPLING, TX_ACACIA_SAPLING, TX_JUNGLE_SAPLING, TX_WILLOW_SAPLING, TX_PALM_SAPLING, TX_SPRUCE_SAPLING, TX_FIR_SAPLING, TX_LARCH_SAPLING, TX_CEDAR_SAPLING, TX_REDWOOD_SAPLING, TX_CYPRESS_SAPLING, TX_MAPLE_SAPLING, TX_BEECH_SAPLING, TX_CHERRY_SAPLING, TX_OLIVE_SAPLING, TX_CORK_SAPLING, TX_EUCALYPTUS_SAPLING, TX_BAOBAB_SAPLING, TX_MANGROVE_SAPLING, TX_JOSHUA_SAPLING, TX_DRAGON_SAPLING, TX_MAHOGANY_SAPLING, TX_ASPEN_SAPLING, TX_JUNIPER_SAPLING, TX_TREE_FERN_SAPLING, TX_RUBBER_SAPLING, TX_TEAK_SAPLING, TX_KAPOK_SAPLING, TX_BANANA_SAPLING, TX_POPLAR_SAPLING, TX_ALDER_SAPLING, TX_APPLE_SAPLING, TX_HAZEL_SAPLING, TX_COCONUT_SAPLING, TX_SHORT_GRASS, TX_DOUBLE_GRASS, TX_DOUBLE_GRASS_TOP, TX_TUSSOCK, TX_SEDGE, TX_PAMPAS, TX_RUSHES, TX_MARRAM, TX_BUNCHGRASS, TX_WILD_GRAIN, TX_BAMBOO_SHOOTS, TX_WILD_WHEAT, TX_WILD_BARLEY, TX_FLAX, TX_WILD_COTTON, TX_WILD_POTATO, TX_WILD_CARROT, TX_WILD_BEANS, TX_WILD_RICE, TX_WILD_MAIZE, TX_WILD_SQUASH, TX_SUGAR_CANE, TX_COFFEE_BUSH, TX_CACAO, TX_WILD_GRAPES, TX_HOPS, TX_LOTUS, TX_DUCKWEED, TX_KELP, TX_EELGRASS, TX_SEA_LETTUCE, TX_POND_WEED, TX_HORNWORT, TX_BRANCH_CORAL, TX_FAN_CORAL, TX_SOFT_CORAL, TX_TUBE_SPONGE, TX_ANEMONE, TX_SEA_URCHIN, TX_GIANT_CLAM, TX_STARFISH, TX_BRAIN_CORAL, TX_TABLE_CORAL, TX_BARREL_SPONGE, TX_ENCRUSTING_SPONGE, TX_BLIND_FERN, TX_GLOW_FERN, TX_CRYSTAL_FLOWER, TX_ROOT_NODULES, TX_GLOW_LICHEN, TX_BUTTON_MUSHROOM, TX_FIELD_MUSHROOM, TX_MOREL, TX_CHANTERELLE, TX_PORCINI, TX_OYSTER_MUSHROOM, TX_INKCAP, TX_FLY_AGARIC, TX_DEATH_CAP, TX_BLUE_GLOWCAP, TX_DEEP_PURPLECAP, TX_GHOST_FUNGUS, TX_MUSH_CAP_BLUE, TX_MUSH_CAP_PURPLE, TX_MUSH_CAP_WHITE, TX_BEE_NEST, TX_HANGING_HIVE, TX_BUMBLEBEE_NEST, TX_CLIFF_HONEYCOMB, TX_ANT_MOUND, TX_BIRD_NEST, TX_BEAVER_DAM, TX_MOSSY_LOG, TX_HOLLOW_LOG, TX_BURROW, TX_CHARRED_LOG, TX_WATERMELON_SNOW, TX_HANGING_MOSS, TX_SUNDEW, TX_PITCHER_PLANT, TX_BONE_BLOCK, TX_FOSSIL_BONE, TX_IVORY, TX_AMMONITE, TX_AMBER, TX_METEORITE, TX_GLOW_JAR, TX_CANDLE, TX_ANDESITE = 944, TX_DACITE, TX_RHYOLITE, TX_DIORITE, TX_PERIDOTITE, TX_PEGMATITE, TX_CHALK, TX_CHERT, TX_MUDSTONE, TX_SILTSTONE, TX_MARL, TX_COQUINA, TX_BANDED_IRON, TX_LIGNITE, TX_ANTHRACITE, TX_OIL_SHALE, TX_LOESS, TX_CHERNOZEM, TX_PODZOL, TX_CALICHE, TX_TERRA_ROSSA, TX_RUBY, TX_SAPPHIRE, TX_EMERALD, TX_AQUAMARINE, TX_TOPAZ, TX_TOURMALINE, TX_OPAL, TX_JADE, TX_LAPIS, TX_TURQUOISE, TX_AGATE, TX_JASPER, TX_GEM_GRAVEL, TX_CINNABAR, TX_STIBNITE, TX_COBALTITE, TX_PLATINUM, TX_BARITE, TX_BISMUTH, TX_ASH_BARK, TX_ELM_BARK, TX_LINDEN_BARK, TX_CHESTNUT_BARK, TX_WALNUT_BARK, TX_YEW_BARK, TX_HEMLOCK_BARK, TX_GINKGO_BARK, TX_MONKEY_PUZZLE_BARK, TX_BANYAN_BARK, TX_DATE_PALM_BARK, TX_BRISTLECONE_BARK, TX_EBONY_BARK, TX_ASH_LEAVES, TX_ELM_LEAVES, TX_LINDEN_LEAVES, TX_CHESTNUT_LEAVES, TX_WALNUT_LEAVES, TX_YEW_NEEDLES, TX_HEMLOCK_NEEDLES, TX_GINKGO_LEAVES, TX_MONKEY_PUZZLE_LEAVES, TX_BANYAN_LEAVES, TX_DATE_PALM_FRONDS, TX_BRISTLECONE_NEEDLES, TX_EBONY_LEAVES, TX_ASH_SAPLING, TX_ELM_SAPLING, TX_LINDEN_SAPLING, TX_CHESTNUT_SAPLING, TX_WALNUT_SAPLING, TX_YEW_SAPLING, TX_HEMLOCK_SAPLING, TX_GINKGO_SAPLING, TX_MONKEY_PUZZLE_SAPLING, TX_BANYAN_SAPLING, TX_DATE_PALM_SAPLING, TX_BRISTLECONE_SAPLING, TX_EBONY_SAPLING,
    TX_COUNT
};

// ---------------- blocks ----------------
using BlockId = uint16_t;  // (2 bytes: room for 65,536 kinds)
enum Block : uint16_t {
    B_AIR, B_GRASS, B_DIRT, B_STONE, B_SAND, B_GRAVEL, B_CLAY, B_WATER,
    B_LOG, B_LEAVES, B_BIRCH_LOG, B_BIRCH_LEAVES, B_PINE_LOG, B_NEEDLES, B_COBBLE, B_PLANKS, B_BEDROCK,
    // ground cover: no collision, drawn as crossed sprites or flat on the ground
    B_TALLGRASS, B_REEDS, B_LOOSE_STONES, B_FLINT_PEBBLES, B_FALLEN_STICKS,
    // stations and other model blocks: one cell, drawn as a model, their state lives at the block (see station.h)
    B_STUDY, B_POTBENCH, B_RACK, B_KILN, B_PILE, B_PINBOARD,
    B_SNOW,  // packed snow capping the high ground
    // named rock (bedrock provinces and strata), the first ores, and soils of other biomes
    B_GRANITE, B_LIMESTONE, B_SANDSTONE, B_SLATE, B_BASALT,
    B_COAL_ORE, B_COPPER_ORE, B_TIN_ORE, B_IRON_ORE,
    B_MUD, B_DRY_GRASS,
    B_AUTUMN_LEAVES, B_GOLD_LEAVES,  // turning leaves (for the seasons; not generated)
    B_MUSH_STEM, B_MUSH_CAP_RED, B_MUSH_CAP_BROWN,  // giant mushrooms (mushroom woods)
    B_MUSHROOMS, B_SHELF_FUNGUS,  // small mushrooms on the forest floor; bracket fungus on trunks
    B_LAVA, B_OBSIDIAN, B_BLACK_SAND,  // volcanic ground (lava glows)
    B_ICE, B_PACKED_ICE,  // sea ice, ice shelves and bergs; glacier ice and ice spikes
    B_SALT,  // salt crust on dry flats
    B_LUSH_GRASS, B_SANDY_GRASS, B_PEAT,  // soils: rich loam, sandy soil, peat bog
    B_TRAVERTINE, B_SULFUR, B_GEYSER,  // hot ground over magma: spring terraces and sinter, sulfur crust, a geyser's vent
    B_SCORIA, B_TUFF, B_ASH,  // volcanic: cinders on a live cone, pale welded ash rock, ashy soil
    B_GOSSAN, B_TAR,  // what shows over things underground: rusty soil over a shallow ore body, tar welling up from oil
    // named deposits (see the ore pass in gen.cpp): copper, tin, iron, lead-zinc, and the raw minerals with them
    B_NATIVE_COPPER, B_MALACHITE, B_TIN_GRAVEL, B_BOG_IRON, B_MAGNETITE, B_FIRECLAY, B_FLINT_BAND, B_QUARTZ,
    B_GALENA, B_SPHALERITE,
    // the rest of the resource catalog: metals, industrial minerals, evaporites, fuels and fluids, and the host rocks they need
    B_GOLD_GRAVEL, B_GOLD_ORE, B_SILVER_ORE, B_PENTLANDITE, B_LATERITE, B_SCHEELITE, B_WOLFRAMITE, B_BAUXITE, B_MAGNESITE, B_CHROMITE, B_MANGANESE, B_MOLYBDENITE, B_SPODUMENE, B_BASTNASITE, B_PYROCHLORE, B_MONAZITE_SAND, B_REE_CLAY, B_ILMENITE_SAND, B_RUTILE, B_URANINITE, B_KAOLIN, B_MICA, B_DOLOSTONE, B_SILICA_SAND, B_FELDSPAR, B_GARNET, B_GRAPHITE, B_HALITE, B_BORAX, B_PHOSPHORITE, B_FLUORITE, B_GYPSUM, B_TRONA, B_POTASH, B_KIMBERLITE, B_DIAMOND_GRAVEL, B_OIL_SAND, B_GAS_ROCK, B_BRINE_ROCK, B_HOT_ROCK, B_CLEAR_QUARTZ, B_SERPENTINITE, B_CARBONATITE,
    // gas pockets: sealed cavities in the rock full of gas (invisible, walk-through; what they do when opened is
    // up to the game): firedamp (methane) by coal and in gas country, carbon dioxide by volcanic ground, sour gas
    B_METHANE, B_CO2, B_SOUR_GAS,
    // the deep rock bands (see rockBands in gen.cpp): mica schist, banded gneiss, marble, gabbro
    B_SCHIST, B_GNEISS, B_MARBLE, B_GABBRO,
    // deeper kinds of lava (a new kind every 900 blocks down from Y 0): each hotter and slower than the one above
    B_LAVA2, B_LAVA3, B_LAVA4,
    // cave decor (the cave types: vegetated, ice, mushroom, geode, dripstone, fossil, sulfur caves)
    B_MOSS, B_MYCELIUM, B_GLOWCAP, B_HANGING_ROOTS, B_CAVE_VINES, B_GLOW_MOSS, B_LICHEN, B_ICICLE, B_BLUE_ICE, B_PERMAFROST, B_FROST_CRYSTAL, B_PUFFBALL, B_AMETHYST, B_CALCITE, B_CRYSTAL_SHARD, B_DRIPSTONE, B_STALACTITE, B_FOSSIL, B_SULFUR_CRYSTAL, B_ACID, 
    // infested caves
    B_WEB, B_RESIN, B_EGGS, B_BONES, B_BLIGHT, 
    // plant communities (ground cover by climate, soil and biome edges) and water life
    B_FERN, B_FLOWERS_Y, B_FLOWERS_R, B_FLOWERS_B, B_HEATHER, B_BERRY_BUSH, B_SHRUB, B_DEAD_BUSH, B_CACTUS, B_SUCCULENT, B_LILY_PAD, B_SEAGRASS_BED, B_CORAL_RED, B_CORAL_YELLOW, 
    // more trees: acacia (savanna), jungle (rainforest), willow (wetland), palm (warm coasts)
    B_ACACIA_LOG, B_ACACIA_LEAVES, B_JUNGLE_LOG, B_JUNGLE_LEAVES, B_WILLOW_LEAVES, B_PALM_LOG, B_PALM_LEAVES, 
    // geodiversity round 2: lava rock, basalt columns and pillows, ash and glass, crystals, sea floor nodules,
    // baked and rotted rock, red beds, concretions, natural reactor ore
    B_PAHOEHOE, B_AA, B_COLUMN_BASALT, B_PILLOW_BASALT, B_PUMICE, B_PETRIFIED_WOOD, B_FULGURITE, B_IMPACT_GLASS, B_SELENITE, B_NODULES, B_HORNFELS, B_SAPROLITE, B_RED_SANDSTONE, B_SEPTARIAN, B_REACTOR_ORE,
    // liquids: sea and brackish water, muddy water, mud, tar, crude oil, brine, slush, hot spring water, quicksand
    B_SALT_WATER, B_BRACKISH_WATER, B_MUDDY_WATER, B_MUD_POOL, B_TAR_POOL, B_CRUDE_OIL, B_BRINE, B_SLUSH, B_HOT_WATER, B_QUICKSAND,
    // the rest of the design's natural roster: soils (loam, silt, clay soil), shale, conglomerate, quartzite, scree, regolith
    B_LOAM, B_SILT, B_CLAY_SOIL, B_SHALE, B_CONGLOMERATE, B_QUARTZITE, B_SCREE, B_REGOLITH,
    // small world decorations: shells on beaches, bleached driftwood
    B_SHELLS, B_DRIFTWOOD,
    // plants (tools/plants.py): each kind a contiguous run (see the B_*_FIRST / _LAST marks after B_COUNT)
    B_SPRUCE_LOG, B_CEDAR_LOG, B_REDWOOD_LOG, B_CYPRESS_LOG, B_MAPLE_LOG, B_BEECH_LOG, B_CHERRY_LOG, B_OLIVE_LOG, B_CORK_LOG, B_EUCALYPTUS_LOG, B_BAOBAB_LOG, B_MANGROVE_LOG, B_JOSHUA_LOG, B_DRAGON_LOG, B_MAHOGANY_LOG, B_ASPEN_LOG, B_JUNIPER_LOG, B_RUBBER_LOG, B_TEAK_LOG, B_KAPOK_LOG, B_BANANA_LOG, B_POPLAR_LOG, B_ALDER_LOG, B_APPLE_LOG, B_HAZEL_LOG,
    B_SPRUCE_NEEDLES, B_FIR_NEEDLES, B_LARCH_NEEDLES, B_CEDAR_LEAVES, B_REDWOOD_NEEDLES, B_CYPRESS_LEAVES, B_MAPLE_LEAVES, B_BEECH_LEAVES, B_CHERRY_BLOSSOM, B_OLIVE_LEAVES, B_EUCALYPTUS_LEAVES, B_MANGROVE_LEAVES, B_JOSHUA_LEAVES, B_DRAGON_LEAVES, B_ASPEN_LEAVES, B_JUNIPER_LEAVES, B_TREE_FERN_FRONDS, B_RUBBER_LEAVES, B_TEAK_LEAVES, B_BANANA_LEAVES, B_POPLAR_LEAVES, B_ALDER_LEAVES, B_APPLE_LEAVES, B_HAZEL_LEAVES, B_COCONUT_FRONDS,
    B_GORSE, B_BROOM, B_ROSEMARY, B_LAVENDER, B_SAGEBRUSH, B_CREOSOTE, B_BLUEBERRY, B_HAWTHORN, B_HOLLY, B_RHODODENDRON, B_SALTBUSH, B_THORNBUSH, B_DWARF_WILLOW, B_GIANT_ROSETTE, B_CUSHION_PLANT, B_PAPYRUS, B_TEA_BUSH, B_BAMBOO, B_RASPBERRY, B_BLACKBERRY, B_CRANBERRY, B_HIBISCUS, B_OLEANDER, B_ALOE,
    B_POPPY, B_CORNFLOWER, B_BLUEBELL, B_DAISY, B_LUPINE, B_SUNFLOWER, B_ORCHID, B_EDELWEISS, B_GENTIAN, B_DESERT_MARIGOLD, B_FIREWEED, B_COTTON_GRASS, B_TULIP, B_BUTTERCUP, B_FOXGLOVE, B_MARSH_MARIGOLD, B_SAXIFRAGE, B_BIRD_OF_PARADISE, B_PROTEA, B_IRIS, B_CLOVER, B_CALIFORNIA_POPPY, B_ASTER, B_TIGER_LILY, B_PEONY, B_FORGET_ME_NOT, B_PRIMROSE, B_WINDFLOWER, B_YARROW, B_HEATH_ORCHID,
    B_OAK_SAPLING, B_BIRCH_SAPLING, B_PINE_SAPLING, B_ACACIA_SAPLING, B_JUNGLE_SAPLING, B_WILLOW_SAPLING, B_PALM_SAPLING, B_SPRUCE_SAPLING, B_FIR_SAPLING, B_LARCH_SAPLING, B_CEDAR_SAPLING, B_REDWOOD_SAPLING, B_CYPRESS_SAPLING, B_MAPLE_SAPLING, B_BEECH_SAPLING, B_CHERRY_SAPLING, B_OLIVE_SAPLING, B_CORK_SAPLING, B_EUCALYPTUS_SAPLING, B_BAOBAB_SAPLING, B_MANGROVE_SAPLING, B_JOSHUA_SAPLING, B_DRAGON_SAPLING, B_MAHOGANY_SAPLING, B_ASPEN_SAPLING, B_JUNIPER_SAPLING, B_TREE_FERN_SAPLING, B_RUBBER_SAPLING, B_TEAK_SAPLING, B_KAPOK_SAPLING, B_BANANA_SAPLING, B_POPLAR_SAPLING, B_ALDER_SAPLING, B_APPLE_SAPLING, B_HAZEL_SAPLING, B_COCONUT_SAPLING,
    B_SHORT_GRASS, B_DOUBLE_GRASS, B_DOUBLE_GRASS_TOP, B_TUSSOCK, B_SEDGE, B_PAMPAS, B_RUSHES, B_MARRAM, B_BUNCHGRASS, B_WILD_GRAIN, B_BAMBOO_SHOOTS,
    B_WILD_WHEAT, B_WILD_BARLEY, B_FLAX, B_WILD_COTTON, B_WILD_POTATO, B_WILD_CARROT, B_WILD_BEANS, B_WILD_RICE, B_WILD_MAIZE, B_WILD_SQUASH, B_SUGAR_CANE, B_COFFEE_BUSH, B_CACAO, B_WILD_GRAPES, B_HOPS,
    B_LOTUS, B_DUCKWEED, B_KELP, B_EELGRASS, B_SEA_LETTUCE, B_POND_WEED, B_HORNWORT, B_BRANCH_CORAL, B_FAN_CORAL, B_SOFT_CORAL, B_TUBE_SPONGE, B_ANEMONE, B_SEA_URCHIN, B_GIANT_CLAM, B_STARFISH, B_BRAIN_CORAL, B_TABLE_CORAL, B_BARREL_SPONGE, B_ENCRUSTING_SPONGE,
    B_BLIND_FERN, B_GLOW_FERN, B_CRYSTAL_FLOWER, B_ROOT_NODULES, B_GLOW_LICHEN,
    B_BUTTON_MUSHROOM, B_FIELD_MUSHROOM, B_MOREL, B_CHANTERELLE, B_PORCINI, B_OYSTER_MUSHROOM, B_INKCAP, B_FLY_AGARIC, B_DEATH_CAP, B_BLUE_GLOWCAP, B_DEEP_PURPLECAP, B_GHOST_FUNGUS,
    B_MUSH_CAP_BLUE, B_MUSH_CAP_PURPLE, B_MUSH_CAP_WHITE,
    B_BEE_NEST, B_HANGING_HIVE, B_BUMBLEBEE_NEST, B_CLIFF_HONEYCOMB, B_ANT_MOUND, B_BIRD_NEST, B_BEAVER_DAM, B_MOSSY_LOG, B_HOLLOW_LOG, B_BURROW, B_CHARRED_LOG, B_WATERMELON_SNOW, B_HANGING_MOSS, B_SUNDEW, B_PITCHER_PLANT, B_BONE_BLOCK, B_FOSSIL_BONE, B_IVORY, B_AMMONITE, B_AMBER, B_METEORITE, B_GLOW_JAR, B_CANDLE,
    B_ANDESITE, B_DACITE, B_RHYOLITE, B_DIORITE, B_PERIDOTITE, B_PEGMATITE, B_CHALK, B_CHERT, B_MUDSTONE, B_SILTSTONE, B_MARL, B_COQUINA, B_BANDED_IRON, B_LIGNITE, B_ANTHRACITE, B_OIL_SHALE,
    B_LOESS, B_CHERNOZEM, B_PODZOL, B_CALICHE, B_TERRA_ROSSA,
    B_RUBY, B_SAPPHIRE, B_EMERALD, B_AQUAMARINE, B_TOPAZ, B_TOURMALINE, B_OPAL, B_JADE, B_LAPIS, B_TURQUOISE, B_AGATE, B_JASPER, B_GEM_GRAVEL,
    B_CINNABAR, B_STIBNITE, B_COBALTITE, B_PLATINUM, B_BARITE, B_BISMUTH,
    B_ASH_LOG, B_ELM_LOG, B_LINDEN_LOG, B_CHESTNUT_LOG, B_WALNUT_LOG, B_YEW_LOG, B_HEMLOCK_LOG, B_GINKGO_LOG, B_MONKEY_PUZZLE_LOG, B_BANYAN_LOG, B_DATE_PALM_LOG, B_BRISTLECONE_LOG, B_EBONY_LOG,
    B_ASH_LEAVES, B_ELM_LEAVES, B_LINDEN_LEAVES, B_CHESTNUT_LEAVES, B_WALNUT_LEAVES, B_YEW_NEEDLES, B_HEMLOCK_NEEDLES, B_GINKGO_LEAVES, B_MONKEY_PUZZLE_LEAVES, B_BANYAN_LEAVES, B_DATE_PALM_FRONDS, B_BRISTLECONE_NEEDLES, B_EBONY_LEAVES,
    B_ASH_SAPLING, B_ELM_SAPLING, B_LINDEN_SAPLING, B_CHESTNUT_SAPLING, B_WALNUT_SAPLING, B_YEW_SAPLING, B_HEMLOCK_SAPLING, B_GINKGO_SAPLING, B_MONKEY_PUZZLE_SAPLING, B_BANYAN_SAPLING, B_DATE_PALM_SAPLING, B_BRISTLECONE_SAPLING, B_EBONY_SAPLING,
    B_CAMPFIRE, B_CAMPFIRE_LIT,  // (v80: the campfire, unlit and burning: light is baked per block, so lighting it swaps the block)
    B_BEDROLL, B_BED,            // (v82: sleep and your respawn point)
    B_SMELTER, B_SMELTER_LIT, B_ANVIL,  // (v84: metal)
    B_BEACON,                           // (v92: a nav tower's beacon)
    B_COUNT,
    // (marks: the plant runs)
    B_LOGS_FIRST = B_SPRUCE_LOG, B_LOGS_LAST = B_HAZEL_LOG, B_LEAVES_FIRST = B_SPRUCE_NEEDLES, B_LEAVES_LAST = B_COCONUT_FRONDS, B_SHRUBS_FIRST = B_GORSE, B_SHRUBS_LAST = B_ALOE, B_FLOWERS_FIRST = B_POPPY, B_FLOWERS_LAST = B_HEATH_ORCHID, B_SAPLINGS_FIRST = B_OAK_SAPLING, B_SAPLINGS_LAST = B_COCONUT_SAPLING, B_GRASSES_FIRST = B_SHORT_GRASS, B_GRASSES_LAST = B_BAMBOO_SHOOTS, B_CROPS_FIRST = B_WILD_WHEAT, B_CROPS_LAST = B_HOPS, B_WATER_PLANTS_FIRST = B_LOTUS, B_WATER_PLANTS_LAST = B_ENCRUSTING_SPONGE, B_CAVE_PLANTS_FIRST = B_BLIND_FERN, B_CAVE_PLANTS_LAST = B_GLOW_LICHEN, B_MUSHROOMS_FIRST = B_BUTTON_MUSHROOM, B_MUSHROOMS_LAST = B_GHOST_FUNGUS, B_GIANT_CAPS_FIRST = B_MUSH_CAP_BLUE, B_GIANT_CAPS_LAST = B_MUSH_CAP_WHITE, B_FEATURES_FIRST = B_BEE_NEST, B_FEATURES_LAST = B_CANDLE, B_GEO_ROCKS_FIRST = B_ANDESITE, B_GEO_ROCKS_LAST = B_OIL_SHALE, B_SOILS_FIRST = B_LOESS, B_SOILS_LAST = B_TERRA_ROSSA, B_GEMS_FIRST = B_RUBY, B_GEMS_LAST = B_GEM_GRAVEL, B_GEO_ORES_FIRST = B_CINNABAR, B_GEO_ORES_LAST = B_BISMUTH, B_LOGS2_FIRST = B_ASH_LOG, B_LOGS2_LAST = B_EBONY_LOG, B_LEAVES2_FIRST = B_ASH_LEAVES, B_LEAVES2_LAST = B_EBONY_LEAVES, B_SAPLINGS2_FIRST = B_ASH_SAPLING, B_SAPLINGS2_LAST = B_EBONY_SAPLING
};
// SH_PART: a built piece made of boxes (slab, stairs, wall, door, workbench: see build.h), bumped into box by box;
// SH_PART_OPEN: the same but walked through (torch, ladder, open gate).
enum Shape : uint8_t { SH_CUBE, SH_LIQUID, SH_CROSS, SH_FLAT, SH_MODEL, SH_NONE, SH_PART, SH_PART_OPEN };
enum ToolKind : uint8_t { TOOL_NONE, TOOL_AXE, TOOL_HAMMER, TOOL_DIGGER, TOOL_KNIFE };

struct BlockDef {
    const char* name;
    Shape shape;
    uint16_t top, side, bottom;  // Tex
    float hardness;             // seconds to break with the bare hand
    uint8_t tool;               // tool that speeds it up
    uint8_t needs;              // tool needed to get anything at all (TOOL_NONE: the hand works)
    int drop, dropN;            // item and count when broken (-1 nothing)
    bool flammable;
};
// The world's blocks from B_COUNT up to BLOCK_MAX are the built ones (build.h), filled in at start-up.
constexpr int BLOCK_MAX = 8192;
extern BlockDef BLOCKS[BLOCK_MAX];
inline bool validBlock(int b) { return b >= 0 && b < BLOCK_MAX && BLOCKS[b].name != nullptr; }
inline bool isPart(BlockId b) { return b < BLOCK_MAX && (BLOCKS[b].shape == SH_PART || BLOCKS[b].shape == SH_PART_OPEN); }
inline bool solidBlock(BlockId b) { return b < BLOCK_MAX && b != B_PILE && (BLOCKS[b].shape == SH_CUBE || BLOCKS[b].shape == SH_MODEL || BLOCKS[b].shape == SH_PART); }
// Anything the cursor can aim at: solid blocks, the belongings pile and ground cover.
inline bool targetable(BlockId b) { return b != B_AIR && b != B_WATER && b < BLOCK_MAX && BLOCKS[b].shape != SH_NONE; }
inline bool isGas(BlockId b) { return b >= B_METHANE && b <= B_SOUR_GAS; }
inline bool isLeavesId(BlockId b) { return b == B_LEAVES || b == B_BIRCH_LEAVES || b == B_NEEDLES || b == B_AUTUMN_LEAVES || b == B_GOLD_LEAVES || b == B_ACACIA_LEAVES || b == B_JUNGLE_LEAVES || b == B_WILLOW_LEAVES || b == B_PALM_LEAVES || (b >= B_LEAVES_FIRST && b <= B_LEAVES_LAST) || (b >= B_LEAVES2_FIRST && b <= B_LEAVES2_LAST); }
inline bool opaqueBlock(BlockId b) { return b < BLOCK_MAX && BLOCKS[b].shape == SH_CUBE && !isLeavesId(b); }
inline bool isLeaves(BlockId b) { return isLeavesId(b); }
inline bool isShrubPlant(BlockId b) { return b >= B_SHRUBS_FIRST && b <= B_SHRUBS_LAST; }
inline bool isFlowerPlant(BlockId b) { return (b >= B_FLOWERS_FIRST && b <= B_FLOWERS_LAST) || (b >= B_FLOWERS_Y && b <= B_FLOWERS_B); }
// Plants that grow under water (the cell counts as water for swimming and the view)
inline bool isWaterPlant(BlockId b) { return b >= B_KELP && b <= B_GIANT_CLAM; }
inline bool isLog(BlockId b) { return b == B_LOG || b == B_BIRCH_LOG || b == B_PINE_LOG || b == B_ACACIA_LOG || b == B_JUNGLE_LOG || b == B_PALM_LOG || (b >= B_LOGS_FIRST && b <= B_LOGS_LAST) || (b >= B_LOGS2_FIRST && b <= B_LOGS2_LAST); }
inline bool isLava(BlockId b) { return b == B_LAVA || (b >= B_LAVA2 && b <= B_LAVA4); }
// The liquids drawn as a surface (water and its kin, acid, mud, tar, oil, brine, slush, quicksand); lava is a glowing cube.
inline bool isLiquid(BlockId b) { return b < BLOCK_MAX && BLOCKS[b].shape == SH_LIQUID; }
// Water you swim in, of any kind (fresh, salt, brackish, muddy, brine, slush, hot)
inline bool isWaterLike(BlockId b) { return b == B_WATER || b == B_SALT_WATER || b == B_BRACKISH_WATER || b == B_MUDDY_WATER || b == B_BRINE || b == B_SLUSH || b == B_HOT_WATER; }
// How each liquid looks and acts. colour/alpha: the surface; drag: how much it slows you (1 none .. 0 stuck); density
// against water (oil floats, brine sinks); heat: damage per second; swim: you can swim up in it; drink: fresh to drink;
// flow: whether it runs into a gap next to it (thick ones don't); burns: catches fire.
struct LiquidDef { float r, g, b, alpha, drag, density, heat; bool swim, drink, flow, burns; };
inline LiquidDef liquidDef(BlockId b) {
    switch (b) {
    case B_WATER:           return {0.22f, 0.42f, 0.62f, 0.80f, 0.60f, 1.00f, 0.0f, true, true, true, false};
    case B_SALT_WATER:      return {0.16f, 0.36f, 0.58f, 0.82f, 0.60f, 1.03f, 0.0f, true, false, true, false};
    case B_BRACKISH_WATER:  return {0.22f, 0.40f, 0.46f, 0.84f, 0.60f, 1.01f, 0.0f, true, false, true, false};
    case B_MUDDY_WATER:     return {0.40f, 0.34f, 0.22f, 0.92f, 0.55f, 1.05f, 0.0f, true, false, true, false};
    case B_MUD_POOL:        return {0.30f, 0.22f, 0.14f, 0.98f, 0.25f, 1.60f, 0.0f, false, false, false, false};
    case B_TAR_POOL:        return {0.06f, 0.05f, 0.05f, 0.99f, 0.08f, 1.10f, 0.0f, false, false, false, true};
    case B_CRUDE_OIL:       return {0.10f, 0.08f, 0.05f, 0.97f, 0.40f, 0.85f, 0.0f, true, false, true, true};
    case B_BRINE:           return {0.34f, 0.46f, 0.44f, 0.86f, 0.50f, 1.20f, 0.0f, true, false, true, false};
    case B_SLUSH:           return {0.70f, 0.78f, 0.84f, 0.90f, 0.35f, 0.95f, 0.0f, true, true, false, false};
    case B_HOT_WATER:       return {0.30f, 0.56f, 0.62f, 0.78f, 0.60f, 1.00f, 0.5f, true, false, true, false};
    case B_QUICKSAND:       return {0.62f, 0.54f, 0.36f, 1.00f, 0.12f, 1.80f, 0.0f, false, false, false, false};
    case B_ACID:            return {0.48f, 0.74f, 0.18f, 0.85f, 0.55f, 1.05f, 2.0f, true, false, true, false};
    default:                return {0.22f, 0.42f, 0.62f, 0.80f, 0.60f, 1.00f, 0.0f, true, false, true, false};
    }
}
// 1 (B_LAVA, the top 900 blocks) .. 4 (the deepest); 0 if not lava
inline int lavaKind(BlockId b) { return b == B_LAVA ? 1 : b >= B_LAVA2 && b <= B_LAVA4 ? 2 + (b - B_LAVA2) : 0; }
// For the fluid and damage code: how hot each kind is (relative: damage, setting things alight, what it melts) and
// how slowly it flows (game ticks per step it spreads). Deeper is hotter and slower.
inline float lavaHeat(BlockId b) { static const float H[5] = {0, 1.0f, 1.6f, 2.4f, 3.5f}; return H[lavaKind(b)]; }
inline int lavaFlowTicks(BlockId b) { static const int T[5] = {0, 10, 16, 26, 40}; return T[lavaKind(b)]; }
inline int plantEmit(BlockId b) { switch (b) { case B_GLOW_FERN: return 6; case B_CRYSTAL_FLOWER: return 7; case B_GLOW_LICHEN: return 5; case B_BLUE_GLOWCAP: return 9; case B_DEEP_PURPLECAP: return 4; case B_GHOST_FUNGUS: return 6; case B_MUSH_CAP_BLUE: return 10; case B_CANDLE: return 11; case B_GLOW_JAR: return 12; default: return 0; } }  // (tools/plants.py)
// Content blocks (content.h, ids 3000-4095): their light and whether a right-click uses them, filled at start-up.
extern uint8_t CONTENT_EMIT[1096], CONTENT_STATION[1096];
inline int blockEmit(BlockId b) {
    if (b >= 3000 && b < 4096) return CONTENT_EMIT[b - 3000];
    if (b >= B_COUNT) return b == 4096 + 257 ? 14 : b == 4096 + 265 ? 15 : 0;  // (built blocks: the torch and lantern, build.h)
    if (int e = plantEmit(b)) return e;
    if (isLava(b)) return 15;
    switch (b) { case B_CAMPFIRE_LIT: return 14; case B_SMELTER_LIT: return 12; case B_BEACON: return 7; case B_GLOWCAP: return 10; case B_GLOW_MOSS: return 8; case B_FROST_CRYSTAL: return 3; case B_AMETHYST: return 4; case B_CRYSTAL_SHARD: return 6; case B_SULFUR_CRYSTAL: return 3; case B_ACID: return 2; case B_EGGS: return 1; case B_BLIGHT: return 2; case B_REACTOR_ORE: return 7; case B_SELENITE: return 2; default: return 0; }
}
inline bool isCover(BlockId b) { return b < BLOCK_MAX && (BLOCKS[b].shape == SH_CROSS || BLOCKS[b].shape == SH_FLAT); }
inline bool isCampfire(BlockId b) { return b == B_CAMPFIRE || b == B_CAMPFIRE_LIT; }
inline bool isBed(BlockId b) { return b == B_BEDROLL || b == B_BED; }
inline bool isSmelter(BlockId b) { return b == B_SMELTER || b == B_SMELTER_LIT; }
inline bool isStation(BlockId b) { return (b >= B_STUDY && b <= B_PINBOARD) || isCampfire(b) || isBed(b) || isSmelter(b) || b == B_ANVIL || b == B_BEACON || (b >= 3000 && b < 4096 && CONTENT_STATION[b - 3000]); }
inline bool isOre(BlockId b) { return b >= B_COAL_ORE && b <= B_IRON_ORE; }
// Every ore or mined mineral deposit (the first four ores plus the named deposits), and its tile in the ore view.
// (isOre is kept to the first four, whose ore-view tiles are contiguous.)
inline bool isDeposit(BlockId b) { return isOre(b) || (b >= B_NATIVE_COPPER && b <= B_CARBONATITE && b != B_DOLOSTONE && b != B_SERPENTINITE); }  // (host rocks are not)
inline uint16_t depositXrayTex(BlockId b) {
    switch (b) {
    case B_COAL_ORE: return TX_XRAY_COAL;
    case B_COPPER_ORE: case B_NATIVE_COPPER: case B_MALACHITE: return TX_XRAY_COPPER;
    case B_TIN_ORE: case B_TIN_GRAVEL: return TX_XRAY_TIN;
    case B_IRON_ORE: case B_BOG_IRON: case B_MAGNETITE: return TX_XRAY_IRON;
    case B_GALENA: case B_SPHALERITE: case B_SILVER_ORE: return TX_XRAY_PBZN;
    case B_OIL_SAND: case B_GAS_ROCK: case B_BRINE_ROCK: case B_HOT_ROCK: return TX_XRAY_FUEL;
    case B_GOLD_GRAVEL: case B_GOLD_ORE: return TX_XRAY_TIN;  // (bright: precious)
    default: return TX_XRAY_MINERAL;  // fireclay, flint, quartz
    }
}
inline bool isRock(BlockId b) { return b == B_STONE || (b >= B_GRANITE && b <= B_BASALT) || (b >= B_SCHIST && b <= B_GABBRO) || b == B_RED_SANDSTONE || b == B_HORNFELS || (b >= B_SHALE && b <= B_QUARTZITE) || (b >= B_GEO_ROCKS_FIRST && b <= B_GEO_ROCKS_LAST); }
// Host rocks the deposit pass makes (not resources in themselves, but quarried like rock)
inline bool isHostRock(BlockId b) { return isRock(b) || b == B_DOLOSTONE || b == B_SERPENTINITE || b == B_CARBONATITE; }
// Rock is harder the deeper it lies (squeezed and recrystallised), in five layers: each step down adds 4 to the
// time to break it. Four layers about 680 deep, then a thinner last one (~350) over the bedrock floor; edges tilted
// across the land and dithered, not at flat levels.
inline int hardnessLayer(int x, int y, int z) {
    float tilt = 70.0f * std::sin(x * 0.00083f + 1.7f * std::sin(z * 0.00061f)) + 50.0f * std::sin(z * 0.00117f + 1.3f * std::sin(x * 0.00071f));
    uint32_t h = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    float d = -y + tilt + ((h & 15) - 7.5f) * 1.2f;
    return d < 680 ? 0 : d < 1360 ? 1 : d < 2040 ? 2 : d < 2720 ? 3 : 4;
}
inline float depthHardness(BlockId b, int x, int y, int z) { return isHostRock(b) ? 4.0f * hardnessLayer(x, y, z) : 0.0f; }
// Blocks the player can stand inside (air, water, ground cover).
inline bool passable(BlockId b) { return !solidBlock(b); }

// ---------------- items ----------------
// One id space: placeable blocks use their block id (< 256), other items 256 and up, written documents 1000+,
// and blocks with ids of 256 and up 2000 + their id (blockItem). (Slots hold 16 bits: blocks up to about 30,000.)
enum Item : int {
    IT_GRASS = B_GRASS, IT_DIRT = B_DIRT, IT_SAND = B_SAND, IT_GRAVEL = B_GRAVEL,
    IT_LOG = B_LOG, IT_BIRCH_LOG = B_BIRCH_LOG, IT_PINE_LOG = B_PINE_LOG,
    IT_STONE = B_COBBLE, IT_COBBLE = B_COBBLE, IT_PLANKS = B_PLANKS,
    IT_STUDY = B_STUDY, IT_POTBENCH = B_POTBENCH, IT_RACK = B_RACK, IT_KILN = B_KILN, IT_PINBOARD = B_PINBOARD,
    IT_STICK = 256, IT_FLINT, IT_FIBER, IT_CORDAGE, IT_CLAY, IT_REED, IT_PAPER,
    IT_POT_WET, IT_POT_LEATHER, IT_POT_DRY, IT_POT, IT_POT_WATER, IT_SHARDS, IT_FORMER,
    IT_RAW_MEAT, IT_HIDE, IT_FEATHER, IT_BONE, IT_CHITIN, IT_RAW_FISH,  // (from animals)
    IT_SILK, IT_BEESWAX, IT_HONEYCOMB, IT_VENOM, IT_GLOW_SAC,           // (from insects and spiders)
    IT_LARGE_BONE, IT_SCALES, IT_GUTS, IT_FAT, IT_SINEW,                 // (butchering)
    IT_WHITE_MEAT, IT_DARK_MEAT, IT_ORGAN_MEAT,
    IT_HORN, IT_ANTLER, IT_WOOL, IT_WHALE_OIL, IT_MANDIBLE, IT_STINGER, IT_WING, IT_FORMIC_ACID, IT_GRUB, IT_RED_DYE, IT_SHELLAC,
    IT_LAST_MATERIAL,  // (= 300: the tools start here, so further materials go in the second run below)
    IT_KNIFE = 300, IT_AXE, IT_HAMMER, IT_DIGGER,
    // (v83: metal tools; the stone hammer is the stone-tier pick, the digging stick the first shovel)
    IT_COPPER_KNIFE, IT_COPPER_AXE, IT_COPPER_PICK, IT_COPPER_SHOVEL,
    IT_BRONZE_KNIFE, IT_BRONZE_AXE, IT_BRONZE_PICK, IT_BRONZE_SHOVEL,
    IT_IRON_KNIFE, IT_IRON_AXE, IT_IRON_PICK, IT_IRON_SHOVEL,
    IT_LAST_TOOL,
    IT_MAT2 = 320, IT_FUR_PELT = IT_MAT2, IT_BLUBBER, IT_TURTLE_SHELL, IT_FISH_OIL,
    IT_BERRIES, IT_COMPASS, IT_MAP,  // (v78: wild berries to eat; the compass and map fill the HUD band's middle)
    // (v80: cooked on the campfire, carried water)
    IT_COOKED_MEAT, IT_COOKED_FOWL, IT_COOKED_ORGAN, IT_COOKED_FISH, IT_ROAST_GRUBS, IT_ROAST_ROOTS, IT_COOKED_BEANS, IT_PARCHED_GRAIN, IT_COOKED_MUSHROOMS,
    IT_STEW, IT_POT_BOILED, IT_SKIN_EMPTY, IT_SKIN_1, IT_SKIN_2, IT_SKIN_3, IT_SKIN_FULL,
    // (v84: metal)
    IT_CHARCOAL, IT_COPPER_INGOT, IT_TIN_INGOT, IT_BRONZE_INGOT, IT_IRON_BLOOM, IT_IRON_INGOT, IT_LEAD_INGOT, IT_SILVER_INGOT, IT_GOLD_INGOT,
    IT_ARROW,  // (v85)
    IT_WATCH, IT_THERMOMETER,  // (v89: the exact time and the exact temperature on the band)
    IT_LAST_MATERIAL2,
    // (v85: weapons, worn like tools; armour in four places: head, body, legs, feet, in hide, fur, chitin, bronze, iron)
    IT_WEAPON0 = 360, IT_FLINT_SPEAR = IT_WEAPON0, IT_COPPER_SPEAR, IT_BRONZE_SPEAR, IT_BRONZE_SWORD, IT_IRON_SWORD, IT_BOW, IT_LAST_WEAPON,
    IT_ARMOR0 = 380, IT_LAST_ARMOR = IT_ARMOR0 + 20,
};
inline bool isWeaponItem(int id) { return id >= IT_WEAPON0 && id < IT_LAST_WEAPON; }
inline bool isArmorItem(int id) { return id >= IT_ARMOR0 && id < IT_LAST_ARMOR; }
inline int armorPart(int id) { return (id - IT_ARMOR0) % 4; }      // 0 head, 1 body, 2 legs, 3 feet
inline int armorMat(int id) { return (id - IT_ARMOR0) / 4; }       // 0 hide, 1 fur, 2 chitin, 3 bronze, 4 iron
constexpr int armorItem(int mat, int part) { return IT_ARMOR0 + mat * 4 + part; }
constexpr int ID_DOC = 1000, MAX_DOCS = 999;
constexpr int ID_BLOCK_HI = 2000;
constexpr int ID_UNIQUE = 4000, MAX_UNIQUE = 1000;  // each creature's own drop: ID_UNIQUE + its index in UNIQUE_DROPS (unique_data.h)
constexpr int blockItem(int b) { return b < 256 ? b : ID_BLOCK_HI + b; }  // the item id of a block (use it in drops of blocks 256 and up)
inline int itemBlockId(int id) { return id > 0 && id < 256 ? (id < B_COUNT ? id : 0) : id >= ID_BLOCK_HI + 256 && id < ID_BLOCK_HI + B_COUNT ? id - ID_BLOCK_HI : 0; }  // 0: not a block's item
constexpr int ID_NEW_NOTEBOOK = ID_DOC + MAX_DOCS;  // recipe result: a fresh notebook is made when it is crafted
inline bool isDocItem(int id) { return id >= ID_DOC && id <= ID_NEW_NOTEBOOK; }
bool isUniqueItem(int id);
inline bool isToolItem(int id) { return id >= IT_KNIFE && id < IT_LAST_TOOL; }
inline bool isLogItem(int id) { return id == IT_LOG || id == IT_BIRCH_LOG || id == IT_PINE_LOG; }
bool validItem(int id);
const char* itemName(int id);  // documents: "Written document" (the game names them from their contents)
int stackMax(int id);
BlockId itemBlock(int id);     // block placed by this item, B_AIR if none
int toolKind(int id);          // ToolKind of a tool item
// Tool tiers (v83): 0 the bare hand, 1 stone, 2 copper, 3 bronze, 4 iron. Each use wears a tool; at toolLife it breaks.
int toolTier(int id);
int toolLife(int id);         // (tools and weapons: uses before it breaks; 0 for anything else)
const char* tierName(int tier);
// The pick tier a block needs before it will break at all (0: anything breaks it). Deep rock layers and the
// harder ores are gated: copper for iron ores, gold and the second rock layer, bronze for gems, iron for the deep rare ores.
int tierNeeded(BlockId b, int x, int y, int z);
float toolSpeed(int id, BlockId block);  // break speed multiplier with this item in hand (1 = bare hand)
bool canHarvest(int id, BlockId block);  // whether breaking it with this in hand gives its drop

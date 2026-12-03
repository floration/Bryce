// Biome details: the small and middling things each biome is described with (docs/biome_descriptions.md), as a
// table of features placed by one pass in Gen::column. One chance per 8x8-block cell for each row of the biome
// found at the cell's point; the feature lands at a jittered spot in the cell. Included by gen.cpp only.
#pragma once
#include "blocks.h"
#include "biomes.h"

enum DetailKind : uint8_t {
    DK_BOULDER,   // a rounded boulder of b (0: the local rock), radius a..c
    DK_STONE,     // a single block b standing on the ground, a high (1 default)
    DK_CAIRN,     // a stacked marker of b, a high, wider at the foot
    DK_PILE,      // a loose pile: a blocks of b scattered within 2
    DK_SPIRE,     // a tapering spire of b, a..c high (1-3 wide by height), b2 capping its foot
    DK_MOUND,     // a dome of b, radius a, height c, topped with b2 (0: b)
    DK_PATCH,     // the ground's top replaced with b in a ragged disc of radius a
    DK_SCATTER,   // a cover plants (or ground things) of b within radius c (default 3)
    DK_RING,      // a ring of b (cover) of radius a: stone circles, fairy rings
    DK_POOL,      // a small pool of liquid b, radius a, c deep, rim cover b2
    DK_LOG,       // a fallen log of b (0: oak), a long
    DK_SNAG,      // a dead standing trunk of b, a high
    DK_SLOT,      // a crevasse or crack: air a deep, c long, 1-2 wide, b at its floor (0: none)
    DK_HOLES,     // a small holes 1 wide within radius 3, c deep, b at the bottom (water if b2 = B_WATER)
    DK_BUMPS,     // a single blocks of b raised on the ground within radius c (hummocks, drifts, ice rubble)
    DK_RIDGE,     // a line of jumbled b a long, up to c high (pressure ridges, moraines, walls)
    DK_TOR,       // a stack of rounded b boulders a high
    DK_TABLE,     // a boulder of b on a pedestal of b2 a high (glacier tables, hoodoos)
    DK_COLUMNS,   // a clump of columns of b up to a high, radius c (basalt columns)
    DK_BURROW,    // a burrow holes (an animal's home), spoil of b beside them
    DK_CRATER,    // a bowl of radius a, c deep, rim of b
    DK_HANG,      // b hanging from the first overhang above the ground within 12 (icicles, vines, nests)
};
enum DetailWhere : uint8_t { DW_DRY, DW_WET, DW_ANY, DW_SURFACE };  // land / under water / either / on the water's top

struct DetailRow { int16_t bi; uint8_t kind, where; float p; BlockId b, b2; int8_t a, c; };

#define R(bi, k, w, p, b, b2, a, c) {bi, k, w, p, (BlockId)(b), (BlockId)(b2), a, c}
inline const DetailRow DETAIL_ROWS[] = {
    // ---------------- polar ----------------
    R(BI_ICE_SHEET, DK_SLOT, DW_DRY, 0.03f, B_BLUE_ICE, 0, 12, 10),          // crevasses near the margins
    R(BI_ICE_SHEET, DK_PATCH, DW_DRY, 0.02f, B_BLUE_ICE, 0, 7, 0),           // wind-scoured blue ice
    R(BI_ICE_SHEET, DK_BUMPS, DW_DRY, 0.30f, B_SNOW, 0, 6, 4),               // sastrugi and drifts
    R(BI_ICE_SHEET, DK_STONE, DW_DRY, 0.001f, B_MAGNETITE, 0, 1, 0),         // a meteorite on the ice
    R(BI_POLAR_DESERT, DK_RING, DW_DRY, 0.15f, B_LOOSE_STONES, 0, 3, 0),     // sorted stone polygons
    R(BI_POLAR_DESERT, DK_STONE, DW_DRY, 0.15f, 0, 0, 1, 0),                 // ventifacts
    R(BI_POLAR_DESERT, DK_BOULDER, DW_DRY, 0.02f, 0, 0, 2, 3),               // scoured bedrock knobs
    R(BI_POLAR_DESERT, DK_POOL, DW_DRY, 0.01f, B_BRINE, B_SALT, 4, 1),       // hypersaline ponds
    R(BI_POLAR_DESERT, DK_PATCH, DW_DRY, 0.02f, B_SALT, 0, 4, 0),
    R(BI_POLAR_DESERT, DK_SCATTER, DW_DRY, 0.05f, B_LICHEN, 0, 3, 2),
    R(BI_POLAR_DESERT, DK_STONE, DW_DRY, 0.004f, B_BONES, 0, 1, 0),          // a mummified seal
    R(BI_FROST_HEAVE, DK_BUMPS, DW_DRY, 0.50f, B_MOSS, 0, 10, 3),            // earth hummocks
    R(BI_FROST_HEAVE, DK_RING, DW_DRY, 0.20f, B_LOOSE_STONES, 0, 2, 0),      // stone circles
    R(BI_FROST_HEAVE, DK_PATCH, DW_DRY, 0.10f, B_MUD, 0, 2, 0),              // frost boils
    R(BI_FROST_HEAVE, DK_BOULDER, DW_DRY, 0.04f, 0, 0, 1, 1),                // heaved boulders
    R(BI_FROST_HEAVE, DK_SCATTER, DW_DRY, 0.15f, B_DWARF_WILLOW, 0, 6, 3),
    R(BI_FROST_HEAVE, DK_SCATTER, DW_DRY, 0.10f, B_SAXIFRAGE, 0, 3, 2),
    R(BI_FROST_HEAVE, DK_SCATTER, DW_DRY, 0.15f, B_BUTTON_MUSHROOM, 0, 1, 1),
    R(BI_FROST_HEAVE, DK_POOL, DW_DRY, 0.05f, B_WATER, 0, 2, 1),
    R(BI_TUNDRA, DK_BOULDER, DW_DRY, 0.01f, B_GRANITE, 0, 1, 2),             // erratics
    R(BI_TUNDRA, DK_SCATTER, DW_DRY, 0.20f, B_LICHEN, 0, 8, 4),              // reindeer lichen mats
    R(BI_TUNDRA, DK_SCATTER, DW_DRY, 0.20f, B_POPPY, 0, 3, 3),               // Arctic poppies
    R(BI_TUNDRA, DK_SCATTER, DW_DRY, 0.15f, B_BLUEBERRY, 0, 4, 3),
    R(BI_TUNDRA, DK_SCATTER, DW_DRY, 0.05f, B_PUFFBALL, 0, 1, 1),
    R(BI_TUNDRA, DK_CAIRN, DW_DRY, 0.003f, B_COBBLE, 0, 3, 0),
    R(BI_TUNDRA, DK_STONE, DW_DRY, 0.002f, B_BONES, 0, 1, 0),                // shed antlers
    R(BI_TUNDRA, DK_POOL, DW_DRY, 0.01f, B_WATER, B_COTTON_GRASS, 4, 1),
    R(BI_WET_TUNDRA, DK_POOL, DW_DRY, 0.25f, B_WATER, B_COTTON_GRASS, 3, 1), // polygon ponds
    R(BI_WET_TUNDRA, DK_SCATTER, DW_DRY, 0.40f, B_COTTON_GRASS, 0, 8, 3),
    R(BI_WET_TUNDRA, DK_SCATTER, DW_DRY, 0.10f, B_MARSH_MARIGOLD, 0, 3, 2),
    R(BI_WET_TUNDRA, DK_SCATTER, DW_DRY, 0.10f, B_DWARF_WILLOW, 0, 4, 2),
    R(BI_WET_TUNDRA, DK_STONE, DW_DRY, 0.03f, B_BIRD_NEST, 0, 1, 0),         // ground nests
    R(BI_WET_TUNDRA, DK_SCATTER, DW_DRY, 0.01f, B_DRIFTWOOD, 0, 2, 2),
    R(BI_SHRUB_TUNDRA, DK_SCATTER, DW_DRY, 0.60f, B_DWARF_WILLOW, 0, 12, 4), // thickets
    R(BI_SHRUB_TUNDRA, DK_SCATTER, DW_DRY, 0.40f, B_SHRUB, 0, 8, 4),         // dwarf birch
    R(BI_SHRUB_TUNDRA, DK_SCATTER, DW_DRY, 0.20f, B_BLUEBERRY, 0, 4, 3),
    R(BI_SHRUB_TUNDRA, DK_SCATTER, DW_DRY, 0.15f, B_FIREWEED, 0, 4, 3),
    R(BI_SHRUB_TUNDRA, DK_SCATTER, DW_DRY, 0.10f, B_PORCINI, 0, 1, 2),
    R(BI_SHRUB_TUNDRA, DK_PATCH, DW_DRY, 0.02f, B_DIRT, 0, 1, 0),            // where a bear dug
    R(BI_TUNDRA_STEPPE, DK_SCATTER, DW_DRY, 0.50f, B_BUNCHGRASS, 0, 10, 4),
    R(BI_TUNDRA_STEPPE, DK_SCATTER, DW_DRY, 0.25f, B_SAGEBRUSH, 0, 4, 3),
    R(BI_TUNDRA_STEPPE, DK_SCATTER, DW_DRY, 0.15f, B_WINDFLOWER, 0, 3, 3),   // pasque flowers
    R(BI_TUNDRA_STEPPE, DK_STONE, DW_DRY, 0.01f, B_BONES, 0, 1, 0),          // bones and tusks
    R(BI_TUNDRA_STEPPE, DK_POOL, DW_DRY, 0.008f, B_WATER, B_SALT, 3, 1),     // alkaline ponds
    R(BI_TUNDRA_STEPPE, DK_RING, DW_DRY, 0.01f, B_FIELD_MUSHROOM, 0, 4, 0),  // fairy rings
    R(BI_LICHEN_WOODLAND, DK_SCATTER, DW_DRY, 0.90f, B_LICHEN, 0, 16, 4),    // the silver lichen floor
    R(BI_LICHEN_WOODLAND, DK_BOULDER, DW_DRY, 0.15f, B_GRANITE, 0, 1, 1),
    R(BI_LICHEN_WOODLAND, DK_SCATTER, DW_DRY, 0.15f, B_CRANBERRY, 0, 3, 3),
    R(BI_LICHEN_WOODLAND, DK_SCATTER, DW_DRY, 0.10f, B_PORCINI, 0, 1, 2),
    R(BI_LICHEN_WOODLAND, DK_SCATTER, DW_DRY, 0.08f, B_FLY_AGARIC, 0, 1, 2),
    R(BI_LICHEN_WOODLAND, DK_LOG, DW_DRY, 0.04f, B_SPRUCE_LOG, 0, 5, 0),     // bleached fallen spruce
    R(BI_LICHEN_WOODLAND, DK_MOUND, DW_DRY, 0.005f, B_GRANITE, B_LICHEN, 5, 3), // low granite domes
    R(BI_PINGO_FIELD, DK_MOUND, DW_DRY, 0.006f, B_DIRT, B_GRASS, 13, 10),   // pingos
    R(BI_PINGO_FIELD, DK_POOL, DW_DRY, 0.02f, B_WATER, B_COTTON_GRASS, 6, 2),
    R(BI_PINGO_FIELD, DK_SCATTER, DW_DRY, 0.20f, B_COTTON_GRASS, 0, 6, 3),
    R(BI_PINGO_FIELD, DK_SCATTER, DW_DRY, 0.08f, B_LUPINE, 0, 3, 3),
    R(BI_PINGO_FIELD, DK_BURROW, DW_DRY, 0.006f, B_BONES, 0, 2, 0),          // fox dens
    R(BI_THERMOKARST, DK_POOL, DW_DRY, 0.05f, B_WATER, B_RUSHES, 7, 3),
    R(BI_THERMOKARST, DK_SNAG, DW_WET, 0.05f, B_SPRUCE_LOG, 0, 4, 0),        // drowned stumps
    R(BI_THERMOKARST, DK_LOG, DW_DRY, 0.04f, B_SPRUCE_LOG, 0, 5, 0),
    R(BI_THERMOKARST, DK_SCATTER, DW_DRY, 0.20f, B_RUSHES, 0, 6, 3),          // horsetails
    R(BI_THERMOKARST, DK_SCATTER, DW_WET, 0.10f, B_POND_WEED, 0, 4, 3),
    R(BI_GLACIER, DK_SLOT, DW_DRY, 0.06f, B_BLUE_ICE, 0, 15, 12),            // crevasses
    R(BI_GLACIER, DK_SPIRE, DW_DRY, 0.02f, B_PACKED_ICE, 0, 5, 12),          // seracs
    R(BI_GLACIER, DK_TABLE, DW_DRY, 0.015f, 0, B_PACKED_ICE, 2, 0),          // glacier tables
    R(BI_GLACIER, DK_MOUND, DW_DRY, 0.01f, B_GRAVEL, 0, 1, 1),               // dirt cones
    R(BI_GLACIER, DK_HOLES, DW_DRY, 0.004f, 0, 0, 1, 20),                    // moulins
    R(BI_GLACIER, DK_PATCH, DW_DRY, 0.02f, B_WATERMELON_SNOW, 0, 3, 0),
    R(BI_GLACIER_FOREFIELD, DK_BOULDER, DW_DRY, 0.04f, 0, 0, 1, 3),          // erratics
    R(BI_GLACIER_FOREFIELD, DK_POOL, DW_DRY, 0.02f, B_WATER, 0, 5, 3),       // kettle holes
    R(BI_GLACIER_FOREFIELD, DK_MOUND, DW_DRY, 0.01f, B_ICE, 0, 2, 2),        // stranded ice
    R(BI_GLACIER_FOREFIELD, DK_PATCH, DW_DRY, 0.03f, B_SILT, 0, 4, 0),       // glacial flour flats
    R(BI_GLACIER_FOREFIELD, DK_SCATTER, DW_DRY, 0.15f, B_SAXIFRAGE, 0, 4, 3),
    R(BI_GLACIER_FOREFIELD, DK_SCATTER, DW_DRY, 0.10f, B_FIREWEED, 0, 3, 3),
    R(BI_GLACIER_FOREFIELD, DK_SCATTER, DW_DRY, 0.15f, B_DWARF_WILLOW, 0, 5, 3),
    R(BI_GLACIER_FOREFIELD, DK_SCATTER, DW_DRY, 0.06f, B_BIRCH_SAPLING, 0, 2, 3),
    R(BI_GLACIER_FOREFIELD, DK_SCATTER, DW_DRY, 0.04f, B_LARCH_SAPLING, 0, 2, 3),
    R(BI_GLACIER_FOREFIELD, DK_CAIRN, DW_DRY, 0.003f, B_COBBLE, 0, 3, 0),
    R(BI_SNOWFIELD, DK_BOULDER, DW_DRY, 0.02f, 0, 0, 1, 2),                  // rock ribs and boulders
    R(BI_SNOWFIELD, DK_BUMPS, DW_DRY, 0.20f, B_SNOW, 0, 6, 4),               // drifts
    R(BI_SNOWFIELD, DK_PATCH, DW_DRY, 0.04f, B_WATERMELON_SNOW, 0, 4, 0),    // pink snow-algae blooms
    R(BI_SNOWY_PEAKS, DK_CAIRN, DW_DRY, 0.003f, B_COBBLE, 0, 3, 0),
    R(BI_SNOWY_PEAKS, DK_SCATTER, DW_DRY, 0.03f, B_CUSHION_PLANT, 0, 1, 2),
    R(BI_SNOWY_PEAKS, DK_HANG, DW_DRY, 0.05f, B_ICICLE, 0, 0, 0),
    R(BI_SNOWY_PEAKS, DK_STONE, DW_DRY, 0.003f, B_BONES, 0, 1, 0),
    R(BI_ICE_SPIKES, DK_SPIRE, DW_DRY, 0.14f, B_PACKED_ICE, 0, 5, 26),       // the spikes
    R(BI_ICE_SPIKES, DK_MOUND, DW_DRY, 0.04f, B_PACKED_ICE, B_SNOW, 3, 3),   // ice domes
    R(BI_ICE_SPIKES, DK_SCATTER, DW_DRY, 0.05f, B_FROST_CRYSTAL, 0, 2, 2),   // hoarfrost
    R(BI_ICE_SPIKES, DK_BUMPS, DW_DRY, 0.03f, B_PACKED_ICE, 0, 3, 2),        // broken spikes
    R(BI_ICE_SPIKES, DK_PATCH, DW_DRY, 0.02f, B_ICE, 0, 3, 0),               // frozen ponds
    R(BI_FROZEN_SEA, DK_RIDGE, DW_SURFACE, 0.05f, B_PACKED_ICE, 0, 12, 3),   // pressure ridges
    R(BI_FROZEN_SEA, DK_HOLES, DW_SURFACE, 0.03f, 0, B_WATER, 1, 1),         // seal breathing holes
    R(BI_FROZEN_SEA, DK_MOUND, DW_SURFACE, 0.004f, B_PACKED_ICE, B_SNOW, 6, 12), // icebergs frozen in
    R(BI_ICE_SHELF, DK_SLOT, DW_DRY, 0.03f, B_BLUE_ICE, 0, 15, 16),          // rifts
    R(BI_ICE_SHELF, DK_POOL, DW_DRY, 0.006f, B_WATER, 0, 5, 1),              // melt ponds
    R(BI_ICEBERG_SEA, DK_MOUND, DW_SURFACE, 0.025f, B_PACKED_ICE, B_SNOW, 6, 12), // bergs
    R(BI_ICEBERG_SEA, DK_BUMPS, DW_SURFACE, 0.08f, B_ICE, 0, 2, 3),          // bergy bits
    R(BI_ICEBERG_SEA, DK_STONE, DW_WET, 0.05f, 0, 0, 1, 0),                  // dropstones
    R(BI_POLAR_COAST, DK_SCATTER, DW_DRY, 0.06f, B_DRIFTWOOD, 0, 2, 3),
    R(BI_POLAR_COAST, DK_STONE, DW_DRY, 0.01f, B_BONES, 0, 1, 0),            // whale bones
    R(BI_POLAR_COAST, DK_SCATTER, DW_DRY, 0.05f, B_SHELLS, 0, 3, 3),
    R(BI_POLAR_COAST, DK_CAIRN, DW_DRY, 0.004f, B_COBBLE, 0, 3, 0),
    R(BI_POLAR_COAST, DK_SCATTER, DW_DRY, 0.10f, B_PRIMROSE, 0, 3, 3),       // sea pinks
    R(BI_POLAR_COAST, DK_STONE, DW_DRY, 0.01f, B_BIRD_NEST, 0, 1, 0),
    R(BI_NUNATAK, DK_PATCH, DW_DRY, 0.03f, B_BLUE_ICE, 0, 6, 0),
    R(BI_NUNATAK, DK_STONE, DW_DRY, 0.003f, B_MAGNETITE, 0, 1, 0),           // meteorites
    R(BI_NUNATAK, DK_PATCH, DW_DRY, 0.08f, B_SCREE, 0, 4, 0),                // scree aprons
    R(BI_NUNATAK, DK_SCATTER, DW_DRY, 0.15f, B_LICHEN, 0, 4, 3),
    R(BI_NUNATAK, DK_CAIRN, DW_DRY, 0.003f, B_COBBLE, 0, 3, 0),
    R(BI_NUNATAK, DK_STONE, DW_DRY, 0.01f, B_BIRD_NEST, 0, 1, 0),
    R(BI_FROZEN_BOG, DK_MOUND, DW_DRY, 0.06f, B_PEAT, B_MOSS, 6, 2),         // palsas
    R(BI_FROZEN_BOG, DK_POOL, DW_DRY, 0.15f, B_WATER, B_COTTON_GRASS, 2, 1),
    R(BI_FROZEN_BOG, DK_SCATTER, DW_DRY, 0.30f, B_COTTON_GRASS, 0, 6, 3),
    R(BI_FROZEN_BOG, DK_SCATTER, DW_DRY, 0.15f, B_CRANBERRY, 0, 4, 3),       // cloudberries
    R(BI_FROZEN_BOG, DK_SCATTER, DW_DRY, 0.10f, B_LICHEN, 0, 4, 3),
    R(BI_FROZEN_BOG, DK_SCATTER, DW_DRY, 0.10f, B_MUSHROOMS, 0, 1, 2),
    R(BI_PERMAFROST_FOREST, DK_POOL, DW_DRY, 0.05f, B_WATER, 0, 1, 1),       // thaw pits
    R(BI_PERMAFROST_FOREST, DK_LOG, DW_DRY, 0.08f, B_PINE_LOG, 0, 5, 0),
    R(BI_PERMAFROST_FOREST, DK_MOUND, DW_DRY, 0.03f, B_DIRT, 0, 1, 2),       // torn-up root plates
    R(BI_PERMAFROST_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_PORCINI, 0, 2, 3),  // larch boletes
    R(BI_PERMAFROST_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_BLUEBERRY, 0, 3, 3),
    R(BI_PERMAFROST_FOREST, DK_BUMPS, DW_DRY, 0.20f, B_MOSS, 0, 4, 3),
    R(BI_COLD_DUNES, DK_STONE, DW_DRY, 0.005f, B_BONES, 0, 1, 0),
    R(BI_COLD_DUNES, DK_CAIRN, DW_DRY, 0.003f, B_COBBLE, 0, 3, 0),           // the caravan route
    R(BI_COLD_DUNES, DK_SCATTER, DW_DRY, 0.15f, B_MARRAM, 0, 4, 3),
    R(BI_COLD_DUNES, DK_SCATTER, DW_DRY, 0.08f, B_SAGEBRUSH, 0, 2, 3),
    R(BI_COLD_DUNES, DK_BOULDER, DW_DRY, 0.004f, B_SANDSTONE, 0, 2, 2),
    R(BI_FJORDLAND, DK_BOULDER, DW_DRY, 0.03f, 0, 0, 1, 2),                  // rockfall
    R(BI_FJORDLAND, DK_SCATTER, DW_DRY, 0.06f, B_FLY_AGARIC, 0, 1, 2),
    R(BI_FJORDLAND, DK_SCATTER, DW_DRY, 0.06f, B_CHANTERELLE, 0, 2, 2),
    R(BI_FJORDLAND, DK_SCATTER, DW_DRY, 0.15f, B_FERN, 0, 4, 3),
    R(BI_FJORDLAND, DK_SCATTER, DW_DRY, 0.15f, B_HEATHER, 0, 6, 3),
    R(BI_ICE_CAVE_VALLEY, DK_BOULDER, DW_DRY, 0.03f, 0, 0, 1, 2),
    R(BI_ICE_CAVE_VALLEY, DK_SCATTER, DW_DRY, 0.10f, B_SAXIFRAGE, 0, 3, 3),
    R(BI_ICE_CAVE_VALLEY, DK_SCATTER, DW_DRY, 0.08f, B_DWARF_WILLOW, 0, 3, 3),
    R(BI_ICE_CAVE_VALLEY, DK_HANG, DW_DRY, 0.08f, B_ICICLE, 0, 0, 0),
    R(BI_CRYOCONITE, DK_HOLES, DW_DRY, 0.90f, B_MUD, B_WATER, 6, 2),         // the polka-dot holes
    R(BI_CRYOCONITE, DK_MOUND, DW_DRY, 0.03f, B_GRAVEL, 0, 1, 1),            // debris cones
    R(BI_CRYOCONITE, DK_HOLES, DW_DRY, 0.003f, 0, 0, 1, 18),                 // moulins
    R(BI_ROCK_GLACIER, DK_BOULDER, DW_DRY, 0.40f, 0, 0, 1, 2),
    R(BI_ROCK_GLACIER, DK_PILE, DW_DRY, 0.20f, B_COBBLE, 0, 6, 0),
    R(BI_ROCK_GLACIER, DK_SCATTER, DW_DRY, 0.10f, B_LICHEN, 0, 3, 3),
    R(BI_SCREE_ALPINE, DK_PATCH, DW_DRY, 0.20f, B_SCREE, 0, 4, 0),
    R(BI_SCREE_ALPINE, DK_BOULDER, DW_DRY, 0.10f, 0, 0, 1, 2),
    R(BI_SCREE_ALPINE, DK_SCATTER, DW_DRY, 0.10f, B_POPPY, 0, 2, 3),         // alpine poppies
    R(BI_SCREE_ALPINE, DK_SCATTER, DW_DRY, 0.10f, B_SAXIFRAGE, 0, 2, 3),
    R(BI_ALPINE, DK_SCATTER, DW_DRY, 0.40f, B_GENTIAN, 0, 4, 3),
    R(BI_ALPINE, DK_SCATTER, DW_DRY, 0.15f, B_EDELWEISS, 0, 2, 2),
    R(BI_ALPINE, DK_SCATTER, DW_DRY, 0.20f, B_ASTER, 0, 3, 3),
    R(BI_ALPINE, DK_SCATTER, DW_DRY, 0.20f, B_BUTTERCUP, 0, 4, 3),
    R(BI_ALPINE, DK_SCATTER, DW_DRY, 0.20f, B_CLOVER, 0, 4, 3),
    R(BI_ALPINE, DK_SCATTER, DW_DRY, 0.10f, B_RHODODENDRON, 0, 4, 2),        // alpine roses
    R(BI_ALPINE, DK_BOULDER, DW_DRY, 0.04f, 0, 0, 1, 1),
    R(BI_ALPINE, DK_SCATTER, DW_DRY, 0.08f, B_FIELD_MUSHROOM, 0, 2, 3),
    R(BI_ALPINE, DK_BURROW, DW_DRY, 0.02f, B_LOAM, 0, 2, 0),                 // marmots
    R(BI_ALPINE, DK_RIDGE, DW_DRY, 0.005f, B_COBBLE, 0, 10, 1),              // dry stone walls
    R(BI_ALPINE, DK_POOL, DW_DRY, 0.004f, B_WATER, B_SEDGE, 6, 2),           // tarns
    R(BI_ALPINE_TUNDRA, DK_SCATTER, DW_DRY, 0.30f, B_CUSHION_PLANT, 0, 4, 3),
    R(BI_ALPINE_TUNDRA, DK_SCATTER, DW_DRY, 0.15f, B_FORGET_ME_NOT, 0, 3, 3),
    R(BI_ALPINE_TUNDRA, DK_SCATTER, DW_DRY, 0.15f, B_DWARF_WILLOW, 0, 4, 3),
    R(BI_ALPINE_TUNDRA, DK_SCATTER, DW_DRY, 0.20f, B_LICHEN, 0, 4, 3),
    R(BI_ALPINE_TUNDRA, DK_RING, DW_DRY, 0.10f, B_LOOSE_STONES, 0, 2, 0),    // frost circles
    R(BI_ALPINE_TUNDRA, DK_CAIRN, DW_DRY, 0.006f, B_COBBLE, 0, 3, 0),
    R(BI_ALPINE_TUNDRA, DK_POOL, DW_DRY, 0.004f, B_WATER, B_SEDGE, 6, 2),
    R(BI_ALPINE_TUNDRA, DK_SCATTER, DW_DRY, 0.03f, B_PUFFBALL, 0, 1, 2),
    R(BI_ALPINE_TUNDRA, DK_RIDGE, DW_DRY, 0.003f, B_COBBLE, 0, 5, 1),        // windbreaks
    R(BI_ROCKY_PEAKS, DK_PATCH, DW_DRY, 0.08f, B_SCREE, 0, 3, 0),
    R(BI_ROCKY_PEAKS, DK_SCATTER, DW_DRY, 0.08f, B_SAXIFRAGE, 0, 2, 2),
    R(BI_ROCKY_PEAKS, DK_SCATTER, DW_DRY, 0.05f, B_FERN, 0, 1, 2),
    R(BI_ROCKY_PEAKS, DK_CAIRN, DW_DRY, 0.004f, B_COBBLE, 0, 3, 0),
    R(BI_ROCKY_PEAKS, DK_STONE, DW_DRY, 0.006f, B_BIRD_NEST, 0, 1, 0),       // eagles
    R(BI_ROCKY_PEAKS, DK_PATCH, DW_DRY, 0.01f, B_GOSSAN, 0, 1, 0),           // rusty ore stains
    R(BI_SHATTERED_SUMMIT, DK_BOULDER, DW_DRY, 0.60f, 0, 0, 1, 2),           // the blockfield
    R(BI_SHATTERED_SUMMIT, DK_TOR, DW_DRY, 0.02f, 0, 0, 6, 0),
    R(BI_SHATTERED_SUMMIT, DK_SCATTER, DW_DRY, 0.40f, B_LICHEN, 0, 6, 3),
    R(BI_SHATTERED_SUMMIT, DK_SCATTER, DW_DRY, 0.08f, B_CUSHION_PLANT, 0, 2, 2),
    R(BI_SHATTERED_SUMMIT, DK_CAIRN, DW_DRY, 0.005f, B_COBBLE, 0, 4, 0),
    // ---------------- boreal ----------------
    R(BI_TAIGA, DK_BOULDER, DW_DRY, 0.008f, B_GRANITE, 0, 2, 3),             // erratics up to 5 wide
    R(BI_TAIGA, DK_BOULDER, DW_DRY, 0.06f, B_GRANITE, 0, 1, 1),
    R(BI_TAIGA, DK_SCATTER, DW_DRY, 0.30f, B_BLUEBERRY, 0, 4, 3),
    R(BI_TAIGA, DK_SCATTER, DW_DRY, 0.15f, B_CRANBERRY, 0, 3, 3),
    R(BI_TAIGA, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 4, 3),
    R(BI_TAIGA, DK_SCATTER, DW_DRY, 0.15f, B_FLY_AGARIC, 0, 1, 3),
    R(BI_TAIGA, DK_SCATTER, DW_DRY, 0.12f, B_PORCINI, 0, 1, 3),
    R(BI_TAIGA, DK_SCATTER, DW_DRY, 0.12f, B_CHANTERELLE, 0, 2, 3),
    R(BI_TAIGA, DK_LOG, DW_DRY, 0.05f, B_SPRUCE_LOG, 0, 4, 0),
    R(BI_TAIGA, DK_MOUND, DW_DRY, 0.012f, B_ANT_MOUND, 0, 1, 2),              // wood ant mounds
    R(BI_SNOWY_TAIGA, DK_BUMPS, DW_DRY, 0.25f, B_SNOW, 0, 5, 3),              // drifts and buried boulders
    R(BI_SNOWY_TAIGA, DK_MOUND, DW_DRY, 0.03f, B_SNOW, 0, 1, 1),
    R(BI_SNOWY_TAIGA, DK_SCATTER, DW_DRY, 0.08f, B_BERRY_BUSH, 0, 2, 3),      // rowan berries, juniper tips
    R(BI_SNOWY_TAIGA, DK_HANG, DW_DRY, 0.06f, B_ICICLE, 0, 0, 0),
    R(BI_SNOWY_TAIGA, DK_LOG, DW_DRY, 0.03f, B_SPRUCE_LOG, 0, 4, 0),
    R(BI_LARCH_TAIGA, DK_PATCH, DW_DRY, 0.05f, B_SCREE, 0, 3, 0),
    R(BI_LARCH_TAIGA, DK_PATCH, DW_DRY, 0.01f, B_ICE, 0, 6, 0),               // aufeis in the hollows
    R(BI_LARCH_TAIGA, DK_SCATTER, DW_DRY, 0.30f, B_LICHEN, 0, 6, 4),
    R(BI_LARCH_TAIGA, DK_SCATTER, DW_DRY, 0.20f, B_SHRUB, 0, 4, 3),           // dwarf birch and pine
    R(BI_LARCH_TAIGA, DK_SCATTER, DW_DRY, 0.15f, B_CRANBERRY, 0, 3, 3),
    R(BI_LARCH_TAIGA, DK_SCATTER, DW_DRY, 0.25f, B_PORCINI, 0, 2, 3),         // larch boletes
    R(BI_LARCH_TAIGA, DK_STONE, DW_DRY, 0.002f, B_BONES, 0, 1, 0),            // antlers
    R(BI_PINE_BARRENS, DK_SCATTER, DW_DRY, 0.50f, B_BLUEBERRY, 0, 6, 4),      // huckleberry, blueberry
    R(BI_PINE_BARRENS, DK_SCATTER, DW_DRY, 0.25f, B_LICHEN, 0, 4, 3),
    R(BI_PINE_BARRENS, DK_SCATTER, DW_DRY, 0.30f, B_SHRUB, 0, 4, 3),          // scrub oak
    R(BI_PINE_BARRENS, DK_SCATTER, DW_DRY, 0.10f, B_BUTTON_MUSHROOM, 0, 2, 3), // slippery jacks, earthballs
    R(BI_PINE_BARRENS, DK_PATCH, DW_DRY, 0.01f, B_BOG_IRON, 0, 2, 0),
    R(BI_PINE_BARRENS, DK_POOL, DW_DRY, 0.006f, B_MUDDY_WATER, B_PITCHER_PLANT, 4, 1), // tea-coloured ponds
    R(BI_PINE_BARRENS, DK_SNAG, DW_DRY, 0.02f, B_CHARRED_LOG, 0, 4, 0),       // fire-killed pines
    R(BI_PINE_BARRENS, DK_PATCH, DW_DRY, 0.01f, B_ASH, 0, 2, 0),              // an old charcoal pit
    R(BI_SPRUCE_FIR, DK_BOULDER, DW_DRY, 0.25f, 0, B_MOSS, 1, 1),             // mossy boulders, one per 15
    R(BI_SPRUCE_FIR, DK_LOG, DW_DRY, 0.15f, B_MOSSY_LOG, 0, 5, 0),            // nurse logs
    R(BI_SPRUCE_FIR, DK_SCATTER, DW_DRY, 0.40f, B_FERN, 0, 6, 3),
    R(BI_SPRUCE_FIR, DK_BUMPS, DW_DRY, 0.25f, B_MOSS, 0, 4, 3),
    R(BI_SPRUCE_FIR, DK_SCATTER, DW_DRY, 0.25f, B_MUSHROOMS, 0, 2, 3),
    R(BI_SPRUCE_FIR, DK_SCATTER, DW_DRY, 0.15f, B_CHANTERELLE, 0, 2, 3),
    R(BI_SPRUCE_FIR, DK_SNAG, DW_DRY, 0.04f, B_SPRUCE_LOG, 0, 8, 0),          // fir waves: dead silver trees
    R(BI_SPRUCE_FIR, DK_SCATTER, DW_DRY, 0.10f, B_FIR_SAPLING, 0, 3, 2),
    R(BI_MUSKEG, DK_BUMPS, DW_DRY, 0.50f, B_MOSS, 0, 8, 3),                   // sphagnum hummocks
    R(BI_MUSKEG, DK_POOL, DW_DRY, 0.03f, B_MUDDY_WATER, B_COTTON_GRASS, 4, 1),
    R(BI_MUSKEG, DK_POOL, DW_DRY, 0.08f, B_WATER, 0, 1, 1),                   // puddles in every hollow
    R(BI_MUSKEG, DK_SCATTER, DW_DRY, 0.25f, B_PITCHER_PLANT, 0, 2, 3),
    R(BI_MUSKEG, DK_SCATTER, DW_DRY, 0.25f, B_SUNDEW, 0, 2, 3),
    R(BI_MUSKEG, DK_SCATTER, DW_DRY, 0.30f, B_CRANBERRY, 0, 4, 3),            // cloudberry, leatherleaf
    R(BI_MUSKEG, DK_SCATTER, DW_DRY, 0.15f, B_MUSHROOMS, 0, 1, 3),
    R(BI_MUSKEG, DK_SNAG, DW_DRY, 0.02f, B_SPRUCE_LOG, 0, 5, 0),
    R(BI_MUSKEG, DK_RIDGE, DW_DRY, 0.003f, B_PLANKS, 0, 14, 1),               // old corduroy timbers
    R(BI_STRING_BOG, DK_RIDGE, DW_DRY, 0.30f, B_PEAT, 0, 16, 1),              // strings
    R(BI_STRING_BOG, DK_POOL, DW_DRY, 0.20f, B_WATER, B_SEDGE, 3, 1),         // flarks
    R(BI_STRING_BOG, DK_SCATTER, DW_DRY, 0.30f, B_COTTON_GRASS, 0, 6, 3),
    R(BI_STRING_BOG, DK_SCATTER, DW_DRY, 0.15f, B_CRANBERRY, 0, 3, 3),
    R(BI_STRING_BOG, DK_SCATTER, DW_DRY, 0.10f, B_SUNDEW, 0, 2, 3),
    R(BI_BOREAL_LAKES, DK_MOUND, DW_DRY, 0.02f, B_GRANITE, 0, 4, 2),          // whaleback outcrops
    R(BI_BOREAL_LAKES, DK_SCATTER, DW_DRY, 0.25f, B_BLUEBERRY, 0, 4, 3),
    R(BI_BOREAL_LAKES, DK_SCATTER, DW_DRY, 0.10f, B_PORCINI, 0, 1, 3),
    R(BI_BOREAL_LAKES, DK_SCATTER, DW_DRY, 0.10f, B_FLY_AGARIC, 0, 1, 3),
    R(BI_BOREAL_LAKES, DK_SCATTER, DW_WET, 0.15f, B_LILY_PAD, 0, 4, 3),
    R(BI_BOREAL_LAKES, DK_SCATTER, DW_DRY, 0.10f, B_REEDS, 0, 4, 3),
    R(BI_BOREAL_LAKES, DK_RING, DW_DRY, 0.003f, B_LOOSE_STONES, 0, 1, 0),     // a campfire ring on a point
    R(BI_BURNED_TAIGA, DK_SNAG, DW_DRY, 0.45f, B_CHARRED_LOG, 0, 7, 0),       // standing dead snags
    R(BI_BURNED_TAIGA, DK_LOG, DW_DRY, 0.20f, B_CHARRED_LOG, 0, 4, 0),        // fallen in a tangle
    R(BI_BURNED_TAIGA, DK_PATCH, DW_DRY, 0.30f, B_ASH, 0, 4, 0),
    R(BI_BURNED_TAIGA, DK_SCATTER, DW_DRY, 0.45f, B_FIREWEED, 0, 8, 4),       // pink sheets
    R(BI_BURNED_TAIGA, DK_SCATTER, DW_DRY, 0.20f, B_RASPBERRY, 0, 3, 3),
    R(BI_BURNED_TAIGA, DK_SCATTER, DW_DRY, 0.25f, B_MOREL, 0, 2, 3),          // morels after fire
    R(BI_BURNED_TAIGA, DK_SCATTER, DW_DRY, 0.15f, B_ASPEN_SAPLING, 0, 3, 3),
    R(BI_BURNED_TAIGA, DK_SCATTER, DW_DRY, 0.10f, B_PINE_SAPLING, 0, 2, 3),
    R(BI_ASPEN_PARKLAND, DK_POOL, DW_DRY, 0.02f, B_WATER, B_REEDS, 6, 2),     // pothole sloughs
    R(BI_ASPEN_PARKLAND, DK_BOULDER, DW_DRY, 0.006f, B_GRANITE, 0, 1, 2),     // bison rubbing stones
    R(BI_ASPEN_PARKLAND, DK_PATCH, DW_DRY, 0.01f, B_DIRT, 0, 2, 0),           // wallows
    R(BI_ASPEN_PARKLAND, DK_SCATTER, DW_DRY, 0.25f, B_ASTER, 0, 4, 3),
    R(BI_ASPEN_PARKLAND, DK_SCATTER, DW_DRY, 0.15f, B_WINDFLOWER, 0, 3, 3),   // prairie crocus
    R(BI_ASPEN_PARKLAND, DK_SCATTER, DW_DRY, 0.20f, B_BERRY_BUSH, 0, 3, 3),   // saskatoon, rose, snowberry
    R(BI_ASPEN_PARKLAND, DK_SCATTER, DW_DRY, 0.06f, B_OYSTER_MUSHROOM, 0, 1, 3),
    R(BI_ASPEN_PARKLAND, DK_RING, DW_DRY, 0.004f, B_LOOSE_STONES, 0, 2, 0),   // old camp circles
    R(BI_BIRCH_FOREST, DK_BOULDER, DW_DRY, 0.04f, 0, 0, 1, 1),
    R(BI_BIRCH_FOREST, DK_SCATTER, DW_DRY, 0.25f, B_FLY_AGARIC, 0, 2, 3),
    R(BI_BIRCH_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_PORCINI, 0, 1, 3),        // birch boletes
    R(BI_BIRCH_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_FERN, 0, 5, 3),           // bracken
    R(BI_BIRCH_FOREST, DK_SCATTER, DW_DRY, 0.25f, B_WINDFLOWER, 0, 4, 3),     // wood anemones
    R(BI_BIRCH_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_BLUEBERRY, 0, 4, 3),
    R(BI_BIRCH_FOREST, DK_LOG, DW_DRY, 0.06f, B_HOLLOW_LOG, 0, 3, 0),         // birch rots hollow
    R(BI_BIRCH_FOREST, DK_RING, DW_DRY, 0.006f, B_FIELD_MUSHROOM, 0, 3, 0),
    R(BI_BIRCH_FOREST, DK_RIDGE, DW_DRY, 0.004f, B_COBBLE, 0, 12, 1),         // old farm walls
    R(BI_OLD_TAIGA, DK_MOUND, DW_DRY, 0.06f, B_DIRT, B_MOSS, 2, 2),           // pit-and-mound
    R(BI_OLD_TAIGA, DK_HOLES, DW_DRY, 0.04f, B_MOSS, 0, 2, 1),
    R(BI_OLD_TAIGA, DK_LOG, DW_DRY, 0.25f, B_MOSSY_LOG, 0, 7, 0),             // logs on 10-20% of the floor
    R(BI_OLD_TAIGA, DK_BUMPS, DW_DRY, 0.30f, B_MOSS, 0, 5, 3),
    R(BI_OLD_TAIGA, DK_SCATTER, DW_DRY, 0.30f, B_FERN, 0, 5, 3),
    R(BI_OLD_TAIGA, DK_SCATTER, DW_DRY, 0.30f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_OLD_TAIGA, DK_SCATTER, DW_DRY, 0.25f, B_PORCINI, 0, 2, 3),
    R(BI_OLD_TAIGA, DK_SNAG, DW_DRY, 0.04f, B_SPRUCE_LOG, 0, 9, 0),
    R(BI_OLD_TAIGA, DK_SCATTER, DW_DRY, 0.005f, B_ORCHID, 0, 1, 2),           // calypso orchids
    R(BI_OLD_TAIGA, DK_SCATTER, DW_DRY, 0.10f, B_SPRUCE_SAPLING, 0, 3, 3),
    R(BI_COOL_RAINFOREST, DK_LOG, DW_DRY, 0.25f, B_MOSSY_LOG, 0, 8, 0),       // nurse logs
    R(BI_COOL_RAINFOREST, DK_BOULDER, DW_DRY, 0.05f, B_MOSS, 0, 1, 2),        // moss-buried boulders
    R(BI_COOL_RAINFOREST, DK_SCATTER, DW_DRY, 0.60f, B_FERN, 0, 8, 4),        // sword fern
    R(BI_COOL_RAINFOREST, DK_BUMPS, DW_DRY, 0.30f, B_MOSS, 0, 5, 3),
    R(BI_COOL_RAINFOREST, DK_SCATTER, DW_DRY, 0.30f, B_CHANTERELLE, 0, 2, 3),
    R(BI_COOL_RAINFOREST, DK_SCATTER, DW_DRY, 0.20f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_COOL_RAINFOREST, DK_SCATTER, DW_DRY, 0.10f, B_GHOST_FUNGUS, 0, 1, 3), // glowing on rotten wood
    R(BI_COOL_RAINFOREST, DK_SCATTER, DW_DRY, 0.15f, B_MARSH_MARIGOLD, 0, 3, 3), // skunk cabbage
    R(BI_COOL_RAINFOREST, DK_SNAG, DW_DRY, 0.03f, B_HOLLOW_LOG, 0, 4, 0),     // hollow redcedar stumps
    R(BI_COOL_FEN, DK_MOUND, DW_DRY, 0.02f, B_TRAVERTINE, 0, 2, 1),           // spring mounds and tufa
    R(BI_COOL_FEN, DK_PATCH, DW_DRY, 0.05f, B_CALCITE, 0, 3, 0),              // marl
    R(BI_COOL_FEN, DK_POOL, DW_DRY, 0.08f, B_WATER, B_SEDGE, 3, 1),
    R(BI_COOL_FEN, DK_SCATTER, DW_DRY, 0.50f, B_SEDGE, 0, 8, 4),
    R(BI_COOL_FEN, DK_SCATTER, DW_DRY, 0.20f, B_RUSHES, 0, 4, 3),
    R(BI_COOL_FEN, DK_SCATTER, DW_DRY, 0.03f, B_ORCHID, 0, 1, 2),             // fen orchids, lady's slipper
    R(BI_COOL_FEN, DK_SCATTER, DW_DRY, 0.08f, B_SUNDEW, 0, 2, 3),             // butterwort
    R(BI_COOL_FEN, DK_SCATTER, DW_DRY, 0.05f, B_DWARF_WILLOW, 0, 2, 3),
    R(BI_COOL_HEATH, DK_SCATTER, DW_DRY, 0.60f, B_HEATHER, 0, 10, 4),
    R(BI_COOL_HEATH, DK_SCATTER, DW_DRY, 0.25f, B_GORSE, 0, 4, 3),
    R(BI_COOL_HEATH, DK_SCATTER, DW_DRY, 0.15f, B_BLUEBERRY, 0, 3, 3),
    R(BI_COOL_HEATH, DK_BOULDER, DW_DRY, 0.012f, B_SANDSTONE, 0, 1, 2),
    R(BI_COOL_HEATH, DK_POOL, DW_DRY, 0.005f, B_WATER, B_SUNDEW, 4, 1),
    R(BI_COOL_HEATH, DK_PATCH, DW_DRY, 0.02f, B_ASH, 0, 3, 0),                // burned strips
    R(BI_COOL_HEATH, DK_MOUND, DW_DRY, 0.003f, B_DIRT, B_GRASS, 4, 2),        // burial mounds
    R(BI_COOL_HEATH, DK_STONE, DW_DRY, 0.002f, B_GRANITE, 0, 3, 0),           // standing stones
    R(BI_COOL_HEATH, DK_STONE, DW_DRY, 0.004f, B_BEE_NEST, 0, 1, 0),          // heather-honey hives
    R(BI_COOL_HEATH, DK_SCATTER, DW_DRY, 0.05f, B_PUFFBALL, 0, 1, 3),
    R(BI_MOORLAND, DK_RIDGE, DW_DRY, 0.04f, B_PEAT, 0, 8, 2),                 // peat hags
    R(BI_MOORLAND, DK_TOR, DW_DRY, 0.004f, B_GRANITE, 0, 8, 0),
    R(BI_MOORLAND, DK_BOULDER, DW_DRY, 0.03f, B_GRANITE, 0, 1, 1),            // clitter
    R(BI_MOORLAND, DK_POOL, DW_DRY, 0.03f, B_MUDDY_WATER, B_SUNDEW, 2, 1),
    R(BI_MOORLAND, DK_SCATTER, DW_DRY, 0.50f, B_HEATHER, 0, 10, 4),
    R(BI_MOORLAND, DK_SCATTER, DW_DRY, 0.30f, B_COTTON_GRASS, 0, 6, 3),
    R(BI_MOORLAND, DK_SCATTER, DW_DRY, 0.15f, B_BLUEBERRY, 0, 3, 3),
    R(BI_MOORLAND, DK_RIDGE, DW_DRY, 0.006f, B_COBBLE, 0, 14, 1),             // dry stone walls
    R(BI_MOORLAND, DK_STONE, DW_DRY, 0.003f, B_GRANITE, 0, 2, 0),             // waymarkers and boundary stones
    R(BI_COOL_STEPPE, DK_SCATTER, DW_DRY, 0.60f, B_BUNCHGRASS, 0, 10, 4),     // feather grass
    R(BI_COOL_STEPPE, DK_SCATTER, DW_DRY, 0.25f, B_SAGEBRUSH, 0, 4, 3),       // wormwood
    R(BI_COOL_STEPPE, DK_SCATTER, DW_DRY, 0.20f, B_TULIP, 0, 3, 3),
    R(BI_COOL_STEPPE, DK_SCATTER, DW_DRY, 0.15f, B_IRIS, 0, 3, 3),
    R(BI_COOL_STEPPE, DK_SCATTER, DW_DRY, 0.10f, B_WINDFLOWER, 0, 3, 3),
    R(BI_COOL_STEPPE, DK_MOUND, DW_DRY, 0.0015f, B_DIRT, B_GRASS, 7, 5),      // kurgans
    R(BI_COOL_STEPPE, DK_STONE, DW_DRY, 0.002f, B_LIMESTONE, 0, 2, 0),        // stone figures
    R(BI_COOL_STEPPE, DK_BURROW, DW_DRY, 0.03f, B_LOAM, 0, 2, 0),             // marmot mounds
    R(BI_COOL_STEPPE, DK_STONE, DW_DRY, 0.004f, B_BONES, 0, 1, 0),
    R(BI_COOL_STEPPE, DK_RING, DW_DRY, 0.008f, B_FIELD_MUSHROOM, 0, 4, 0),
    R(BI_COLD_MOUNTAIN_FOREST, DK_BOULDER, DW_DRY, 0.08f, 0, 0, 1, 2),
    R(BI_COLD_MOUNTAIN_FOREST, DK_PATCH, DW_DRY, 0.04f, B_SCREE, 0, 3, 0),
    R(BI_COLD_MOUNTAIN_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_BLUEBERRY, 0, 3, 3), // huckleberry
    R(BI_COLD_MOUNTAIN_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_FOXGLOVE, 0, 2, 3),  // beargrass spikes
    R(BI_COLD_MOUNTAIN_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 3, 3),
    R(BI_COLD_MOUNTAIN_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_PORCINI, 0, 2, 3),
    R(BI_COLD_MOUNTAIN_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_CHANTERELLE, 0, 2, 3),
    R(BI_COLD_MOUNTAIN_FOREST, DK_SNAG, DW_DRY, 0.03f, B_SPRUCE_LOG, 0, 3, 0), // snapped by avalanches
    R(BI_COLD_MOUNTAIN_FOREST, DK_PILE, DW_DRY, 0.01f, B_SPRUCE_LOG, 0, 6, 0), // avalanche debris
    R(BI_KRUMMHOLZ, DK_BUMPS, DW_DRY, 0.40f, B_NEEDLES, 0, 8, 3),             // mat trees growing sideways
    R(BI_KRUMMHOLZ, DK_SNAG, DW_DRY, 0.05f, B_PINE_LOG, 0, 2, 0),             // bare flag-tree stems
    R(BI_KRUMMHOLZ, DK_BOULDER, DW_DRY, 0.05f, 0, 0, 1, 1),
    R(BI_KRUMMHOLZ, DK_SCATTER, DW_DRY, 0.30f, B_HEATHER, 0, 4, 3),
    R(BI_KRUMMHOLZ, DK_SCATTER, DW_DRY, 0.20f, B_BLUEBERRY, 0, 3, 3),
    R(BI_KRUMMHOLZ, DK_SCATTER, DW_DRY, 0.15f, B_DWARF_WILLOW, 0, 3, 3),
    R(BI_KRUMMHOLZ, DK_BUMPS, DW_DRY, 0.05f, B_SNOW, 0, 4, 2),
    R(BI_SUBALPINE_MEADOW, DK_SCATTER, DW_DRY, 0.60f, B_LUPINE, 0, 8, 4),
    R(BI_SUBALPINE_MEADOW, DK_SCATTER, DW_DRY, 0.40f, B_FIREWEED, 0, 5, 3),   // paintbrush
    R(BI_SUBALPINE_MEADOW, DK_SCATTER, DW_DRY, 0.30f, B_TIGER_LILY, 0, 4, 3), // glacier and avalanche lilies
    R(BI_SUBALPINE_MEADOW, DK_SCATTER, DW_DRY, 0.30f, B_ASTER, 0, 4, 3),
    R(BI_SUBALPINE_MEADOW, DK_SCATTER, DW_DRY, 0.15f, B_YARROW, 0, 3, 3),     // valerian, bistort
    R(BI_SUBALPINE_MEADOW, DK_BOULDER, DW_DRY, 0.02f, B_GRANITE, 0, 1, 2),
    R(BI_SUBALPINE_MEADOW, DK_SCATTER, DW_DRY, 0.06f, B_FIELD_MUSHROOM, 0, 2, 3),
    R(BI_SUBALPINE_MEADOW, DK_PATCH, DW_DRY, 0.01f, B_SNOW, 0, 3, 0),         // late snowbanks
    R(BI_SUBALPINE_MEADOW, DK_POOL, DW_DRY, 0.005f, B_WATER, B_MARSH_MARIGOLD, 5, 2),
    R(BI_BOREAL_FLOODPLAIN, DK_PILE, DW_DRY, 0.04f, B_DRIFTWOOD, 0, 6, 0),    // driftwood jams
    R(BI_BOREAL_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.30f, B_DWARF_WILLOW, 0, 6, 3),
    R(BI_BOREAL_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.20f, B_RUSHES, 0, 4, 3),    // horsetails
    R(BI_BOREAL_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.10f, B_FIREWEED, 0, 3, 3),
    R(BI_BOREAL_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.08f, B_OYSTER_MUSHROOM, 0, 1, 3),
    R(BI_BOREAL_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.08f, B_INKCAP, 0, 2, 3),
    R(BI_BOREAL_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.06f, B_MOREL, 0, 1, 3),
    R(BI_BOREAL_FLOODPLAIN, DK_PATCH, DW_DRY, 0.03f, B_SILT, 0, 3, 0),
    R(BI_BOREAL_FLOODPLAIN, DK_BUMPS, DW_DRY, 0.004f, B_ICE, 0, 4, 2),        // stranded ice slabs
    R(BI_HIGHLAND, DK_SCATTER, DW_DRY, 0.50f, B_HEATHER, 0, 8, 4),
    R(BI_HIGHLAND, DK_SCATTER, DW_DRY, 0.30f, B_FERN, 0, 5, 3),               // bracken
    R(BI_HIGHLAND, DK_PATCH, DW_DRY, 0.06f, B_SCREE, 0, 3, 0),
    R(BI_HIGHLAND, DK_BOULDER, DW_DRY, 0.04f, 0, 0, 1, 2),
    R(BI_HIGHLAND, DK_RIDGE, DW_DRY, 0.005f, B_COBBLE, 0, 12, 1),             // walls and sheepfolds
    R(BI_HIGHLAND, DK_CAIRN, DW_DRY, 0.003f, B_COBBLE, 0, 3, 0),
    R(BI_HIGHLAND, DK_STONE, DW_DRY, 0.002f, B_GRANITE, 0, 3, 0),             // standing stones
    R(BI_HIGHLAND, DK_SCATTER, DW_DRY, 0.05f, B_FLY_AGARIC, 0, 1, 3),
    R(BI_HIGHLAND, DK_SCATTER, DW_DRY, 0.05f, B_CHANTERELLE, 0, 1, 3),
    R(BI_COLD_COAST_HEATH, DK_SCATTER, DW_DRY, 0.40f, B_HEATHER, 0, 6, 3),
    R(BI_COLD_COAST_HEATH, DK_SCATTER, DW_DRY, 0.30f, B_PRIMROSE, 0, 4, 3),   // thrift and sea campion
    R(BI_COLD_COAST_HEATH, DK_SCATTER, DW_DRY, 0.15f, B_BLUEBELL, 0, 3, 3),   // spring squill
    R(BI_COLD_COAST_HEATH, DK_SCATTER, DW_DRY, 0.05f, B_PUFFBALL, 0, 1, 3),
    R(BI_COLD_COAST_HEATH, DK_BURROW, DW_DRY, 0.02f, 0, 0, 3, 0),             // puffin burrows
    R(BI_COLD_COAST_HEATH, DK_RIDGE, DW_DRY, 0.004f, B_COBBLE, 0, 10, 1),
    R(BI_COLD_COAST_HEATH, DK_PILE, DW_DRY, 0.004f, B_PLANKS, 0, 4, 0),       // wreck timbers in coves
    R(BI_COLD_KELP_COAST, DK_SCATTER, DW_WET, 0.70f, B_KELP, 0, 8, 3),
    R(BI_COLD_KELP_COAST, DK_SCATTER, DW_WET, 0.20f, B_SEA_LETTUCE, 0, 4, 3),
    R(BI_COLD_KELP_COAST, DK_SCATTER, DW_WET, 0.15f, B_SEA_URCHIN, 0, 4, 3),  // urchin barrens
    R(BI_COLD_KELP_COAST, DK_SCATTER, DW_WET, 0.10f, B_ANEMONE, 0, 3, 3),
    R(BI_COLD_KELP_COAST, DK_SCATTER, DW_WET, 0.10f, B_STARFISH, 0, 2, 3),
    R(BI_COLD_KELP_COAST, DK_BOULDER, DW_WET, 0.10f, 0, 0, 1, 2),             // boulder gardens
    R(BI_COLD_KELP_COAST, DK_SCATTER, DW_DRY, 0.10f, B_SHELLS, 0, 3, 3),
    R(BI_BOREAL_KARST, DK_CRATER, DW_DRY, 0.004f, B_LIMESTONE, 0, 7, 8),      // dolines
    R(BI_BOREAL_KARST, DK_SLOT, DW_DRY, 0.08f, B_LIMESTONE, 0, 4, 8),         // grykes in the pavement
    R(BI_BOREAL_KARST, DK_PATCH, DW_DRY, 0.06f, B_LIMESTONE, 0, 4, 0),        // bare clints
    R(BI_BOREAL_KARST, DK_SCATTER, DW_DRY, 0.25f, B_FERN, 0, 4, 3),
    R(BI_BOREAL_KARST, DK_SCATTER, DW_DRY, 0.05f, B_ORCHID, 0, 1, 3),         // lady's slipper, helleborine
    R(BI_BOREAL_KARST, DK_SCATTER, DW_DRY, 0.10f, B_SAXIFRAGE, 0, 2, 3),      // mountain avens
    R(BI_BOREAL_KARST, DK_STONE, DW_DRY, 0.003f, B_BONES, 0, 1, 0),
    R(BI_DRUMLIN_FIELD, DK_BOULDER, DW_DRY, 0.008f, B_GRANITE, 0, 1, 2),
    R(BI_DRUMLIN_FIELD, DK_PILE, DW_DRY, 0.01f, B_COBBLE, 0, 6, 0),           // field-clearance cairns
    R(BI_DRUMLIN_FIELD, DK_RIDGE, DW_DRY, 0.006f, B_COBBLE, 0, 14, 1),
    R(BI_DRUMLIN_FIELD, DK_SCATTER, DW_DRY, 0.10f, B_FIELD_MUSHROOM, 0, 2, 3),
    R(BI_DRUMLIN_FIELD, DK_SCATTER, DW_DRY, 0.15f, B_BUTTERCUP, 0, 4, 3),
    R(BI_DRUMLIN_FIELD, DK_POOL, DW_DRY, 0.006f, B_WATER, B_REEDS, 4, 2),
    R(BI_ESKER_FOREST, DK_POOL, DW_DRY, 0.01f, B_WATER, B_SEDGE, 6, 3),       // kettle ponds
    R(BI_ESKER_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_BLUEBERRY, 0, 4, 3),
    R(BI_ESKER_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_LICHEN, 0, 5, 3),
    R(BI_ESKER_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_PORCINI, 0, 2, 3),
    R(BI_ESKER_FOREST, DK_SCATTER, DW_DRY, 0.06f, B_FLY_AGARIC, 0, 1, 3),
    R(BI_ESKER_FOREST, DK_MOUND, DW_DRY, 0.015f, B_ANT_MOUND, 0, 1, 2),
    R(BI_ESKER_FOREST, DK_BOULDER, DW_DRY, 0.02f, B_GRANITE, 0, 1, 1),
    R(BI_ESKER_FOREST, DK_LOG, DW_DRY, 0.04f, B_BIRCH_LOG, 0, 5, 0),
    R(BI_ESKER_FOREST, DK_PATCH, DW_DRY, 0.03f, B_GRAVEL, 0, 2, 0),
    R(BI_ERRATIC_PLAIN, DK_BOULDER, DW_DRY, 0.03f, B_GRANITE, 0, 3, 5),       // big erratics, 2-12 tall
    R(BI_ERRATIC_PLAIN, DK_BOULDER, DW_DRY, 0.015f, B_BASALT, 0, 2, 4),
    R(BI_ERRATIC_PLAIN, DK_BOULDER, DW_DRY, 0.012f, B_GNEISS, 0, 2, 4),
    R(BI_ERRATIC_PLAIN, DK_BOULDER, DW_DRY, 0.10f, B_GRANITE, 0, 1, 1),
    R(BI_ERRATIC_PLAIN, DK_TABLE, DW_DRY, 0.004f, B_GRANITE, B_STONE, 1, 0),  // perched on smaller stones
    R(BI_ERRATIC_PLAIN, DK_PATCH, DW_DRY, 0.04f, B_COBBLE, 0, 2, 0),
    R(BI_ERRATIC_PLAIN, DK_SCATTER, DW_DRY, 0.20f, B_YARROW, 0, 3, 3),
    R(BI_ERRATIC_PLAIN, DK_SCATTER, DW_DRY, 0.15f, B_BLUEBELL, 0, 3, 3),      // harebells
    R(BI_ERRATIC_PLAIN, DK_SCATTER, DW_DRY, 0.06f, B_PUFFBALL, 0, 1, 3),
    R(BI_ERRATIC_PLAIN, DK_CAIRN, DW_DRY, 0.003f, B_COBBLE, 0, 3, 0),
    R(BI_COLD_CANYONLANDS, DK_PATCH, DW_DRY, 0.10f, B_SCREE, 0, 4, 0),
    R(BI_COLD_CANYONLANDS, DK_BOULDER, DW_DRY, 0.06f, B_SANDSTONE, 0, 1, 2),  // rockfall
    R(BI_COLD_CANYONLANDS, DK_HANG, DW_DRY, 0.10f, B_ICICLE, 0, 0, 0),
    R(BI_COLD_CANYONLANDS, DK_SCATTER, DW_DRY, 0.25f, B_BUNCHGRASS, 0, 4, 3),
    R(BI_COLD_CANYONLANDS, DK_SCATTER, DW_DRY, 0.15f, B_SAGEBRUSH, 0, 3, 3),
    R(BI_COLD_CANYONLANDS, DK_SCATTER, DW_DRY, 0.08f, B_CUSHION_PLANT, 0, 2, 3),
    R(BI_COLD_CANYONLANDS, DK_PATCH, DW_DRY, 0.03f, B_SNOW, 0, 3, 0),
    R(BI_FROST_HOLLOW, DK_BUMPS, DW_DRY, 0.40f, B_MOSS, 0, 8, 3),             // frost hummocks
    R(BI_FROST_HOLLOW, DK_SCATTER, DW_DRY, 0.30f, B_SHRUB, 0, 5, 3),          // dwarf birch, bog rosemary
    R(BI_FROST_HOLLOW, DK_SCATTER, DW_DRY, 0.20f, B_DWARF_WILLOW, 0, 4, 3),
    R(BI_FROST_HOLLOW, DK_SCATTER, DW_DRY, 0.15f, B_GENTIAN, 0, 3, 3),
    R(BI_FROST_HOLLOW, DK_SCATTER, DW_DRY, 0.10f, B_SAXIFRAGE, 0, 3, 3),
    R(BI_FROST_HOLLOW, DK_SCATTER, DW_DRY, 0.10f, B_FROST_CRYSTAL, 0, 3, 3),  // hoarfrost
    R(BI_FROST_HOLLOW, DK_PATCH, DW_DRY, 0.04f, B_ICE, 0, 2, 0),              // frozen puddles
    R(BI_FROST_HOLLOW, DK_LOG, DW_DRY, 0.03f, B_SPRUCE_LOG, 0, 5, 0),
    R(BI_FROST_HOLLOW, DK_BOULDER, DW_DRY, 0.02f, 0, 0, 1, 1),
    // ---------------- temperate ----------------
    R(BI_MEADOW, DK_BOULDER, DW_DRY, 0.008f, 0, 0, 1, 1),                    // half-sunk lichen boulders
    R(BI_MEADOW, DK_SCATTER, DW_DRY, 0.40f, B_DOUBLE_GRASS, 0, 6, 4),
    R(BI_MEADOW, DK_SCATTER, DW_DRY, 0.25f, B_CLOVER, 0, 4, 3),
    R(BI_MEADOW, DK_SCATTER, DW_DRY, 0.25f, B_BUTTERCUP, 0, 4, 3),
    R(BI_MEADOW, DK_SCATTER, DW_DRY, 0.20f, B_DAISY, 0, 4, 3),
    R(BI_MEADOW, DK_SCATTER, DW_DRY, 0.12f, B_YARROW, 0, 3, 3),
    R(BI_MEADOW, DK_BUMPS, DW_DRY, 0.03f, B_DIRT, 0, 4, 4),                  // molehills
    R(BI_MEADOW, DK_SCATTER, DW_DRY, 0.06f, B_FIELD_MUSHROOM, 0, 2, 3),
    R(BI_MEADOW, DK_SCATTER, DW_DRY, 0.02f, B_PUFFBALL, 0, 1, 2),            // giant puffballs
    R(BI_MEADOW, DK_RING, DW_DRY, 0.004f, B_FIELD_MUSHROOM, 0, 3, 0),
    R(BI_MEADOW, DK_POOL, DW_DRY, 0.004f, B_WATER, B_RUSHES, 5, 2),
    R(BI_MEADOW, DK_LOG, DW_DRY, 0.006f, B_MOSSY_LOG, 0, 4, 0),
    R(BI_FOREST, DK_LOG, DW_DRY, 0.08f, B_MOSSY_LOG, 0, 4, 0),
    R(BI_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_FERN, 0, 5, 3),                 // bracken and ferns
    R(BI_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_RASPBERRY, 0, 3, 3),            // bramble tangles
    R(BI_FOREST, DK_SCATTER, DW_DRY, 0.12f, B_HOLLY, 0, 2, 3),
    R(BI_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_CHANTERELLE, 0, 2, 3),
    R(BI_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_FLY_AGARIC, 0, 1, 3),
    R(BI_FOREST, DK_SCATTER, DW_DRY, 0.08f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_FOREST, DK_BOULDER, DW_DRY, 0.02f, 0, 0, 1, 2),                      // outcrops
    R(BI_FOREST, DK_SCATTER, DW_DRY, 0.08f, B_WINDFLOWER, 0, 3, 3),           // wood sorrel, violets
    R(BI_MIXED_FOREST, DK_BOULDER, DW_DRY, 0.04f, 0, B_MOSS, 1, 2),
    R(BI_MIXED_FOREST, DK_SCATTER, DW_DRY, 0.25f, B_BLUEBERRY, 0, 4, 3),
    R(BI_MIXED_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_CRANBERRY, 0, 3, 3),
    R(BI_MIXED_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 4, 3),
    R(BI_MIXED_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_WINDFLOWER, 0, 3, 3),
    R(BI_MIXED_FOREST, DK_SCATTER, DW_DRY, 0.12f, B_PORCINI, 0, 2, 3),
    R(BI_MIXED_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_CHANTERELLE, 0, 2, 3),
    R(BI_MIXED_FOREST, DK_SCATTER, DW_DRY, 0.08f, B_FLY_AGARIC, 0, 1, 3),
    R(BI_MIXED_FOREST, DK_MOUND, DW_DRY, 0.01f, B_ANT_MOUND, 0, 1, 2),
    R(BI_MIXED_FOREST, DK_LOG, DW_DRY, 0.06f, B_SPRUCE_LOG, 0, 5, 0),
    R(BI_MIXED_FOREST, DK_MOUND, DW_DRY, 0.01f, B_DIRT, 0, 2, 3),             // root plates of fallen spruce
    R(BI_BEECH_FOREST, DK_SCATTER, DW_DRY, 0.08f, B_DEATH_CAP, 0, 2, 3),
    R(BI_BEECH_FOREST, DK_SCATTER, DW_DRY, 0.06f, B_PORCINI, 0, 1, 3),
    R(BI_BEECH_FOREST, DK_SCATTER, DW_DRY, 0.05f, B_GHOST_FUNGUS, 0, 1, 3),   // porcelain fungus
    R(BI_BEECH_FOREST, DK_SCATTER, DW_DRY, 0.03f, B_ORCHID, 0, 1, 2),         // ghost and bird's-nest orchids
    R(BI_BEECH_FOREST, DK_SCATTER, DW_DRY, 0.05f, B_BLUEBELL, 0, 4, 3),       // at the edges
    R(BI_BEECH_FOREST, DK_LOG, DW_DRY, 0.02f, B_BEECH_LOG, 0, 8, 0),          // huge fallen beeches
    R(BI_BEECH_FOREST, DK_MOUND, DW_DRY, 0.02f, B_DIRT, 0, 2, 4),             // with their root plates
    R(BI_BEECH_FOREST, DK_PATCH, DW_DRY, 0.04f, B_LIMESTONE, 0, 2, 0),
    R(BI_OAK_SAVANNA, DK_SCATTER, DW_DRY, 0.50f, B_DOUBLE_GRASS, 0, 8, 4),    // big bluestem
    R(BI_OAK_SAVANNA, DK_SCATTER, DW_DRY, 0.20f, B_LUPINE, 0, 3, 3),
    R(BI_OAK_SAVANNA, DK_SCATTER, DW_DRY, 0.20f, B_ASTER, 0, 3, 3),           // coneflower, bergamot
    R(BI_OAK_SAVANNA, DK_SCATTER, DW_DRY, 0.15f, B_SUNFLOWER, 0, 2, 3),       // black-eyed Susan
    R(BI_OAK_SAVANNA, DK_SCATTER, DW_DRY, 0.10f, B_SHRUB, 0, 3, 3),           // hazel, sumac
    R(BI_OAK_SAVANNA, DK_PATCH, DW_DRY, 0.02f, B_ASH, 0, 4, 0),               // burned patches
    R(BI_OAK_SAVANNA, DK_PATCH, DW_DRY, 0.01f, B_SAND, 0, 2, 0),              // wallows
    R(BI_OAK_SAVANNA, DK_SNAG, DW_DRY, 0.008f, B_LOG, 0, 6, 0),               // dead snag oaks
    R(BI_OAK_SAVANNA, DK_SCATTER, DW_DRY, 0.04f, B_PUFFBALL, 0, 1, 3),
    R(BI_MAPLE_FOREST, DK_BOULDER, DW_DRY, 0.06f, 0, B_MOSS, 1, 2),
    R(BI_MAPLE_FOREST, DK_SCATTER, DW_DRY, 0.25f, B_FERN, 0, 5, 3),
    R(BI_MAPLE_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_WINDFLOWER, 0, 3, 3),     // trillium, bloodroot
    R(BI_MAPLE_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_TIGER_LILY, 0, 2, 3),     // trout lilies
    R(BI_MAPLE_FOREST, DK_SCATTER, DW_DRY, 0.25f, B_MAPLE_SAPLING, 0, 4, 3),  // seedling carpets
    R(BI_MAPLE_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_OYSTER_MUSHROOM, 0, 2, 3),
    R(BI_MAPLE_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_SHELF_FUNGUS, 0, 2, 3),   // chicken-of-the-woods, turkey tail
    R(BI_MAPLE_FOREST, DK_SCATTER, DW_DRY, 0.05f, B_MOREL, 0, 1, 3),
    R(BI_MAPLE_FOREST, DK_RIDGE, DW_DRY, 0.004f, B_COBBLE, 0, 14, 1),         // old stone walls
    R(BI_MAPLE_FOREST, DK_SNAG, DW_DRY, 0.01f, B_HOLLOW_LOG, 0, 3, 0),
    R(BI_OLD_FOREST, DK_MOUND, DW_DRY, 0.08f, B_DIRT, B_MOSS, 2, 4),          // pit-and-mound
    R(BI_OLD_FOREST, DK_HOLES, DW_DRY, 0.05f, B_MUD, 0, 2, 1),
    R(BI_OLD_FOREST, DK_LOG, DW_DRY, 0.15f, B_MOSSY_LOG, 0, 12, 0),           // nurse logs
    R(BI_OLD_FOREST, DK_SNAG, DW_DRY, 0.10f, B_LOG, 0, 14, 0),                // snags with woodpecker holes
    R(BI_OLD_FOREST, DK_SNAG, DW_DRY, 0.005f, B_HOLLOW_LOG, 0, 5, 0),         // hollow trunks to enter
    R(BI_OLD_FOREST, DK_SCATTER, DW_DRY, 0.35f, B_FERN, 0, 6, 3),
    R(BI_OLD_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_OLD_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_OYSTER_MUSHROOM, 0, 2, 3),
    R(BI_OLD_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_HOLLY, 0, 2, 3),
    R(BI_OLD_FOREST, DK_BUMPS, DW_DRY, 0.20f, B_MOSS, 0, 5, 3),
    R(BI_BLUEBELL_WOOD, DK_SCATTER, DW_DRY, 0.95f, B_BLUEBELL, 0, 24, 5),     // the carpet: 50-80% of the floor
    R(BI_BLUEBELL_WOOD, DK_SCATTER, DW_DRY, 0.60f, B_BLUEBELL, 0, 16, 3),
    R(BI_BLUEBELL_WOOD, DK_SCATTER, DW_DRY, 0.20f, B_WINDFLOWER, 0, 4, 3),    // wood anemone, wild garlic
    R(BI_BLUEBELL_WOOD, DK_SCATTER, DW_DRY, 0.15f, B_PRIMROSE, 0, 3, 3),
    R(BI_BLUEBELL_WOOD, DK_SCATTER, DW_DRY, 0.08f, B_FERN, 0, 3, 3),
    R(BI_BLUEBELL_WOOD, DK_RIDGE, DW_DRY, 0.006f, B_DIRT, 0, 14, 1),          // old boundary banks
    R(BI_BLUEBELL_WOOD, DK_BURROW, DW_DRY, 0.01f, B_LOAM, 0, 2, 0),           // badger setts
    R(BI_BLUEBELL_WOOD, DK_SCATTER, DW_DRY, 0.06f, B_PORCINI, 0, 1, 3),
    R(BI_FLOWER_MEADOW, DK_SCATTER, DW_DRY, 0.30f, B_POPPY, 0, 20, 5),        // one-colour patches 5-15 across
    R(BI_FLOWER_MEADOW, DK_SCATTER, DW_DRY, 0.30f, B_CORNFLOWER, 0, 20, 5),
    R(BI_FLOWER_MEADOW, DK_SCATTER, DW_DRY, 0.30f, B_DAISY, 0, 20, 5),
    R(BI_FLOWER_MEADOW, DK_SCATTER, DW_DRY, 0.25f, B_ASTER, 0, 16, 5),        // knapweed, scabious
    R(BI_FLOWER_MEADOW, DK_SCATTER, DW_DRY, 0.25f, B_BUTTERCUP, 0, 16, 5),    // trefoil, cowslips
    R(BI_FLOWER_MEADOW, DK_SCATTER, DW_DRY, 0.20f, B_CLOVER, 0, 12, 4),
    R(BI_FLOWER_MEADOW, DK_SCATTER, DW_DRY, 0.02f, B_ORCHID, 0, 1, 2),
    R(BI_FLOWER_MEADOW, DK_BUMPS, DW_DRY, 0.25f, B_ANT_MOUND, 0, 2, 4),       // yellow meadow ant hills
    R(BI_FLOWER_MEADOW, DK_STONE, DW_DRY, 0.01f, B_BUMBLEBEE_NEST, 0, 1, 0),
    R(BI_TALLGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.95f, B_DOUBLE_GRASS, 0, 30, 5), // tall grass on ~90% of the ground
    R(BI_TALLGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.80f, B_DOUBLE_GRASS, 0, 20, 3),
    R(BI_TALLGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.30f, B_SUNFLOWER, 0, 3, 4),  // compass plants, wild sunflowers
    R(BI_TALLGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.30f, B_ASTER, 0, 4, 4),      // coneflower, blazing star
    R(BI_TALLGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.15f, B_LUPINE, 0, 3, 3),     // wild indigo
    R(BI_TALLGRASS_PRAIRIE, DK_PATCH, DW_DRY, 0.012f, B_DIRT, 0, 3, 0),        // bison wallows
    R(BI_TALLGRASS_PRAIRIE, DK_PATCH, DW_DRY, 0.004f, B_ASH, 0, 7, 0),         // burned patches
    R(BI_TALLGRASS_PRAIRIE, DK_POOL, DW_DRY, 0.004f, B_WATER, B_SEDGE, 7, 1),  // prairie potholes
    R(BI_TALLGRASS_PRAIRIE, DK_BOULDER, DW_DRY, 0.002f, B_GRANITE, 0, 1, 1),   // rubbing stones
    R(BI_SHORTGRASS_PRAIRIE, DK_BURROW, DW_DRY, 0.12f, B_DIRT, 0, 3, 0),       // prairie dog towns
    R(BI_SHORTGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.10f, B_CACTUS, 0, 2, 3),    // prickly pear
    R(BI_SHORTGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.08f, B_ALOE, 0, 1, 3),      // soapweed yucca
    R(BI_SHORTGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.20f, B_SAGEBRUSH, 0, 3, 3), // sand sage, rabbitbrush
    R(BI_SHORTGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.12f, B_CALIFORNIA_POPPY, 0, 2, 3), // globemallow, zinnia
    R(BI_SHORTGRASS_PRAIRIE, DK_STONE, DW_DRY, 0.006f, B_BONES, 0, 1, 0),      // bison skulls
    R(BI_SHORTGRASS_PRAIRIE, DK_PATCH, DW_DRY, 0.02f, B_CALCITE, 0, 2, 0),     // caliche
    R(BI_SHORTGRASS_PRAIRIE, DK_POOL, DW_DRY, 0.003f, B_WATER, 0, 10, 1),      // playa lakes
    R(BI_SHORTGRASS_PRAIRIE, DK_SCATTER, DW_DRY, 0.04f, B_DEAD_BUSH, 0, 1, 3), // tumbleweeds
    R(BI_HEATH, DK_SCATTER, DW_DRY, 0.70f, B_HEATHER, 0, 14, 4),
    R(BI_HEATH, DK_SCATTER, DW_DRY, 0.08f, B_GORSE, 0, 10, 3),                 // gorse clumps 3-8 wide
    R(BI_HEATH, DK_SCATTER, DW_DRY, 0.06f, B_BROOM, 0, 6, 3),
    R(BI_HEATH, DK_SCATTER, DW_DRY, 0.15f, B_FERN, 0, 4, 3),
    R(BI_HEATH, DK_SCATTER, DW_DRY, 0.10f, B_BLUEBERRY, 0, 3, 3),
    R(BI_HEATH, DK_PATCH, DW_DRY, 0.015f, B_SAND, 0, 3, 0),                    // sand pits
    R(BI_HEATH, DK_POOL, DW_DRY, 0.006f, B_MUDDY_WATER, B_COTTON_GRASS, 5, 1),
    R(BI_HEATH, DK_PATCH, DW_DRY, 0.015f, B_ASH, 0, 3, 0),                     // burned strips
    R(BI_HEATH, DK_MOUND, DW_DRY, 0.002f, B_DIRT, B_GRASS, 6, 2),              // round barrows
    R(BI_HEATH, DK_CAIRN, DW_DRY, 0.003f, B_COBBLE, 0, 3, 0),
    R(BI_HEATH, DK_SCATTER, DW_DRY, 0.004f, B_FLINT_PEBBLES, 0, 2, 2),         // arrowheads in the sand
    R(BI_CHALK_DOWNS, DK_PATCH, DW_DRY, 0.04f, B_CALCITE, 0, 2, 0),            // chalk where the turf breaks
    R(BI_CHALK_DOWNS, DK_SCATTER, DW_DRY, 0.30f, B_CLOVER, 0, 4, 3),           // thyme, vetch
    R(BI_CHALK_DOWNS, DK_SCATTER, DW_DRY, 0.20f, B_BLUEBELL, 0, 3, 3),         // harebells, bellflowers
    R(BI_CHALK_DOWNS, DK_SCATTER, DW_DRY, 0.20f, B_BUTTERCUP, 0, 3, 3),        // rock rose
    R(BI_CHALK_DOWNS, DK_SCATTER, DW_DRY, 0.04f, B_ORCHID, 0, 1, 2),
    R(BI_CHALK_DOWNS, DK_SCATTER, DW_DRY, 0.08f, B_FIELD_MUSHROOM, 0, 2, 3),   // waxcaps
    R(BI_CHALK_DOWNS, DK_PILE, DW_DRY, 0.008f, B_FLINT_PEBBLES, 0, 5, 0),      // flint piles
    R(BI_CHALK_DOWNS, DK_POOL, DW_DRY, 0.003f, B_WATER, 0, 4, 1),              // dew ponds
    R(BI_CHALK_DOWNS, DK_MOUND, DW_DRY, 0.002f, B_DIRT, B_GRASS, 6, 3),        // long barrows
    R(BI_CHALK_DOWNS, DK_BURROW, DW_DRY, 0.02f, B_CALCITE, 0, 3, 0),           // rabbit warrens
    R(BI_CHALK_DOWNS, DK_SCATTER, DW_DRY, 0.06f, B_HAWTHORN, 0, 2, 3),
    R(BI_LIMESTONE_PAVEMENT, DK_PATCH, DW_DRY, 0.50f, B_LIMESTONE, 0, 4, 0),   // clints
    R(BI_LIMESTONE_PAVEMENT, DK_SLOT, DW_DRY, 0.35f, B_LIMESTONE, 0, 3, 8),    // grykes
    R(BI_LIMESTONE_PAVEMENT, DK_SCATTER, DW_DRY, 0.15f, B_FERN, 0, 3, 3),      // hart's-tongue
    R(BI_LIMESTONE_PAVEMENT, DK_SCATTER, DW_DRY, 0.10f, B_HAWTHORN, 0, 1, 3),  // contorted bushes in grykes
    R(BI_LIMESTONE_PAVEMENT, DK_SCATTER, DW_DRY, 0.06f, B_ORCHID, 0, 1, 3),
    R(BI_LIMESTONE_PAVEMENT, DK_SCATTER, DW_DRY, 0.15f, B_LICHEN, 0, 3, 3),
    R(BI_LIMESTONE_PAVEMENT, DK_TABLE, DW_DRY, 0.005f, B_GRANITE, B_LIMESTONE, 1, 0), // perched erratics
    R(BI_LIMESTONE_PAVEMENT, DK_CRATER, DW_DRY, 0.008f, B_LIMESTONE, 0, 3, 3), // shake holes
    R(BI_LIMESTONE_PAVEMENT, DK_RIDGE, DW_DRY, 0.004f, B_COBBLE, 0, 14, 1),
    R(BI_HEDGEROW, DK_SCATTER, DW_DRY, 0.25f, B_BUTTERCUP, 0, 4, 3),
    R(BI_HEDGEROW, DK_SCATTER, DW_DRY, 0.20f, B_CLOVER, 0, 4, 3),
    R(BI_HEDGEROW, DK_SCATTER, DW_DRY, 0.12f, B_FOXGLOVE, 0, 2, 3),
    R(BI_HEDGEROW, DK_SCATTER, DW_DRY, 0.10f, B_YARROW, 0, 3, 3),              // cow parsley, hogweed
    R(BI_HEDGEROW, DK_SCATTER, DW_DRY, 0.06f, B_FIELD_MUSHROOM, 0, 2, 3),
    R(BI_HEDGEROW, DK_SCATTER, DW_DRY, 0.04f, B_INKCAP, 0, 2, 3),
    R(BI_HEDGEROW, DK_POOL, DW_DRY, 0.004f, B_WATER, B_RUSHES, 4, 1),          // field-corner ponds
    R(BI_TEMPERATE_RAINFOREST, DK_LOG, DW_DRY, 0.20f, B_MOSSY_LOG, 0, 14, 0),  // nurse logs 15-30 long
    R(BI_TEMPERATE_RAINFOREST, DK_SCATTER, DW_DRY, 0.70f, B_FERN, 0, 10, 4),
    R(BI_TEMPERATE_RAINFOREST, DK_BUMPS, DW_DRY, 0.40f, B_MOSS, 0, 6, 3),      // moss on 80-90% of surfaces
    R(BI_TEMPERATE_RAINFOREST, DK_BOULDER, DW_DRY, 0.04f, B_BASALT, B_MOSS, 1, 2),
    R(BI_TEMPERATE_RAINFOREST, DK_SCATTER, DW_DRY, 0.20f, B_BLUEBERRY, 0, 4, 3), // salal, huckleberry
    R(BI_TEMPERATE_RAINFOREST, DK_SCATTER, DW_DRY, 0.10f, B_HAWTHORN, 0, 6, 3),  // devil's club thickets
    R(BI_TEMPERATE_RAINFOREST, DK_SCATTER, DW_DRY, 0.20f, B_CHANTERELLE, 0, 2, 3),
    R(BI_TEMPERATE_RAINFOREST, DK_SCATTER, DW_DRY, 0.15f, B_PORCINI, 0, 2, 3),
    R(BI_TEMPERATE_RAINFOREST, DK_SCATTER, DW_DRY, 0.15f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_FERN_GULLY, DK_SCATTER, DW_DRY, 0.70f, B_FERN, 0, 10, 4),
    R(BI_FERN_GULLY, DK_SCATTER, DW_DRY, 0.25f, B_TREE_FERN_SAPLING, 0, 3, 3),
    R(BI_FERN_GULLY, DK_BUMPS, DW_DRY, 0.30f, B_MOSS, 0, 6, 3),
    R(BI_FERN_GULLY, DK_SCATTER, DW_DRY, 0.15f, B_GHOST_FUNGUS, 0, 2, 3),      // glowing at night
    R(BI_FERN_GULLY, DK_HANG, DW_DRY, 0.15f, B_GLOW_LICHEN, 0, 0, 0),          // glow-worm grottos under overhangs
    R(BI_FERN_GULLY, DK_LOG, DW_DRY, 0.05f, B_MOSSY_LOG, 0, 6, 0),             // log bridges
    R(BI_FERN_GULLY, DK_SCATTER, DW_DRY, 0.10f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_MUSHROOM, DK_SCATTER, DW_DRY, 0.80f, B_FLY_AGARIC, 0, 6, 4),          // a mushroom on one block in five
    R(BI_MUSHROOM, DK_SCATTER, DW_DRY, 0.60f, B_PORCINI, 0, 5, 4),
    R(BI_MUSHROOM, DK_SCATTER, DW_DRY, 0.50f, B_CHANTERELLE, 0, 5, 4),
    R(BI_MUSHROOM, DK_SCATTER, DW_DRY, 0.40f, B_INKCAP, 0, 4, 3),
    R(BI_MUSHROOM, DK_SCATTER, DW_DRY, 0.30f, B_BLUE_GLOWCAP, 0, 3, 3),        // glowing caps
    R(BI_MUSHROOM, DK_SCATTER, DW_DRY, 0.30f, B_SHELF_FUNGUS, 0, 4, 3),
    R(BI_MUSHROOM, DK_SCATTER, DW_DRY, 0.05f, B_PUFFBALL, 0, 1, 3),            // giant puffballs
    R(BI_MUSHROOM, DK_LOG, DW_DRY, 0.12f, B_MOSSY_LOG, 0, 5, 0),               // logs covered in fungi
    R(BI_MUSHROOM, DK_SNAG, DW_DRY, 0.10f, B_LOG, 0, 6, 0),                    // a third of the trees dead
    R(BI_MUSHROOM, DK_RING, DW_DRY, 0.01f, B_FIELD_MUSHROOM, 0, 4, 0),
    R(BI_MUSHROOM, DK_PATCH, DW_DRY, 0.06f, B_MYCELIUM, 0, 3, 0),
    R(BI_FAIRY_MEADOW, DK_RING, DW_DRY, 0.15f, B_FIELD_MUSHROOM, 0, 4, 0),     // 3-6 rings per 100x100
    R(BI_FAIRY_MEADOW, DK_RING, DW_DRY, 0.08f, B_BUTTON_MUSHROOM, 0, 6, 0),
    R(BI_FAIRY_MEADOW, DK_RING, DW_DRY, 0.015f, B_FLY_AGARIC, 0, 3, 0),        // toadstool rings
    R(BI_FAIRY_MEADOW, DK_SCATTER, DW_DRY, 0.30f, B_CLOVER, 0, 4, 3),
    R(BI_FAIRY_MEADOW, DK_SCATTER, DW_DRY, 0.30f, B_DAISY, 0, 4, 3),
    R(BI_FAIRY_MEADOW, DK_SCATTER, DW_DRY, 0.20f, B_BUTTERCUP, 0, 4, 3),
    R(BI_FAIRY_MEADOW, DK_SCATTER, DW_DRY, 0.10f, B_FOXGLOVE, 0, 2, 3),
    R(BI_FAIRY_MEADOW, DK_SCATTER, DW_DRY, 0.10f, B_BLUEBELL, 0, 2, 3),        // harebells
    R(BI_FAIRY_MEADOW, DK_SCATTER, DW_DRY, 0.05f, B_HAWTHORN, 0, 1, 2),
    R(BI_FAIRY_MEADOW, DK_RING, DW_DRY, 0.002f, B_STONE, 0, 7, 0),             // stone circles
    R(BI_FAIRY_MEADOW, DK_STONE, DW_DRY, 0.003f, B_STONE, 0, 3, 0),            // standing stones
    R(BI_FOOTHILLS, DK_PILE, DW_DRY, 0.03f, 0, 0, 6, 0),                       // rock piles
    R(BI_FOOTHILLS, DK_BOULDER, DW_DRY, 0.04f, 0, 0, 1, 2),
    R(BI_FOOTHILLS, DK_PATCH, DW_DRY, 0.03f, B_SCREE, 0, 3, 0),
    R(BI_FOOTHILLS, DK_SCATTER, DW_DRY, 0.30f, B_BUNCHGRASS, 0, 5, 3),
    R(BI_FOOTHILLS, DK_SCATTER, DW_DRY, 0.15f, B_LUPINE, 0, 3, 3),
    R(BI_FOOTHILLS, DK_SCATTER, DW_DRY, 0.12f, B_SUNFLOWER, 0, 2, 3),         // balsamroot
    R(BI_FOOTHILLS, DK_SCATTER, DW_DRY, 0.10f, B_YARROW, 0, 3, 3),
    R(BI_FOOTHILLS, DK_LOG, DW_DRY, 0.02f, B_PINE_LOG, 0, 5, 0),
    R(BI_FOOTHILLS, DK_SCATTER, DW_DRY, 0.03f, B_MOREL, 0, 1, 3),
    R(BI_TEMPERATE_HIGHLAND_FOREST, DK_TOR, DW_DRY, 0.006f, B_GRANITE, 0, 6, 0), // tors through the canopy
    R(BI_TEMPERATE_HIGHLAND_FOREST, DK_BOULDER, DW_DRY, 0.08f, B_GRANITE, B_MOSS, 1, 1),
    R(BI_TEMPERATE_HIGHLAND_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_BLUEBERRY, 0, 5, 3),
    R(BI_TEMPERATE_HIGHLAND_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 4, 3),
    R(BI_TEMPERATE_HIGHLAND_FOREST, DK_SCATTER, DW_DRY, 0.12f, B_PORCINI, 0, 2, 3),
    R(BI_TEMPERATE_HIGHLAND_FOREST, DK_SCATTER, DW_DRY, 0.08f, B_FLY_AGARIC, 0, 1, 3),
    R(BI_TEMPERATE_HIGHLAND_FOREST, DK_LOG, DW_DRY, 0.06f, B_SPRUCE_LOG, 0, 6, 0), // windthrow
    R(BI_TEMPERATE_HIGHLAND_FOREST, DK_MOUND, DW_DRY, 0.02f, B_DIRT, 0, 2, 3),
    R(BI_TEMPERATE_HIGHLAND_FOREST, DK_POOL, DW_DRY, 0.003f, B_WATER, B_COTTON_GRASS, 8, 2), // tarns
    R(BI_RIVER_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.40f, B_DOUBLE_GRASS, 0, 6, 4),
    R(BI_RIVER_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.20f, B_SEDGE, 0, 4, 3),
    R(BI_RIVER_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.15f, B_IRIS, 0, 3, 3),        // yellow flag, loosestrife
    R(BI_RIVER_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.12f, B_MARSH_MARIGOLD, 0, 3, 3),
    R(BI_RIVER_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.15f, B_DWARF_WILLOW, 0, 4, 3), // willow scrub on bars
    R(BI_RIVER_FLOODPLAIN, DK_PILE, DW_DRY, 0.02f, B_DRIFTWOOD, 0, 6, 0),
    R(BI_RIVER_FLOODPLAIN, DK_PATCH, DW_DRY, 0.03f, B_MUD, 0, 3, 0),           // mudflats
    R(BI_RIVER_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.06f, B_INKCAP, 0, 2, 3),
    R(BI_RIVER_FLOODPLAIN, DK_POOL, DW_DRY, 0.006f, B_WATER, B_REEDS, 6, 2),   // flood pools
    R(BI_RIPARIAN_WOODLAND, DK_SCATTER, DW_DRY, 0.25f, B_RUSHES, 0, 4, 3),     // horsetail, butterbur
    R(BI_RIPARIAN_WOODLAND, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 3, 3),
    R(BI_RIPARIAN_WOODLAND, DK_SCATTER, DW_DRY, 0.15f, B_WILD_GRAPES, 0, 2, 3),
    R(BI_RIPARIAN_WOODLAND, DK_SCATTER, DW_DRY, 0.15f, B_OYSTER_MUSHROOM, 0, 2, 3),
    R(BI_RIPARIAN_WOODLAND, DK_LOG, DW_DRY, 0.06f, B_LOG, 0, 5, 0),
    R(BI_RIPARIAN_WOODLAND, DK_SNAG, DW_WET, 0.03f, B_LOG, 0, 2, 0),           // snags in the water
    R(BI_WILD_ORCHARD, DK_SCATTER, DW_DRY, 0.30f, B_DOUBLE_GRASS, 0, 5, 3),
    R(BI_WILD_ORCHARD, DK_SCATTER, DW_DRY, 0.20f, B_BUTTERCUP, 0, 3, 3),       // cowslips
    R(BI_WILD_ORCHARD, DK_SCATTER, DW_DRY, 0.20f, B_DAISY, 0, 3, 3),
    R(BI_WILD_ORCHARD, DK_SCATTER, DW_DRY, 0.25f, B_RASPBERRY, 0, 4, 3),       // brambles, canes
    R(BI_WILD_ORCHARD, DK_SCATTER, DW_DRY, 0.15f, B_BERRY_BUSH, 0, 3, 3),      // elder, gooseberry, strawberries
    R(BI_WILD_ORCHARD, DK_SCATTER, DW_DRY, 0.10f, B_APPLE_SAPLING, 0, 2, 3),
    R(BI_WILD_ORCHARD, DK_SCATTER, DW_DRY, 0.06f, B_FIELD_MUSHROOM, 0, 2, 3),
    R(BI_WILD_ORCHARD, DK_PATCH, DW_DRY, 0.02f, B_DIRT, 0, 2, 0),              // rooted up by boar
    R(BI_WILD_ORCHARD, DK_RIDGE, DW_DRY, 0.004f, B_COBBLE, 0, 10, 1),          // tumbled walls
    R(BI_LOESS_HILLS, DK_SCATTER, DW_DRY, 0.40f, B_BUNCHGRASS, 0, 6, 3),       // bluestem, grama
    R(BI_LOESS_HILLS, DK_SCATTER, DW_DRY, 0.10f, B_ALOE, 0, 1, 3),             // yucca
    R(BI_LOESS_HILLS, DK_SCATTER, DW_DRY, 0.12f, B_WINDFLOWER, 0, 3, 3),       // pasque flowers
    R(BI_LOESS_HILLS, DK_SCATTER, DW_DRY, 0.04f, B_MOREL, 0, 1, 3),
    R(BI_LOESS_HILLS, DK_BURROW, DW_DRY, 0.03f, B_SILT, 0, 4, 0),              // burrows in the silt cliffs
    R(BI_BADLANDS, DK_TABLE, DW_DRY, 0.03f, B_SANDSTONE, B_CLAY, 4, 0),        // hoodoos with caprocks
    R(BI_BADLANDS, DK_SPIRE, DW_DRY, 0.03f, B_CLAY, 0, 3, 10),                 // pinnacles
    R(BI_BADLANDS, DK_STONE, DW_DRY, 0.004f, B_FOSSIL, 0, 1, 0),               // fossil bones weathering out
    R(BI_BADLANDS, DK_STONE, DW_DRY, 0.004f, B_PETRIFIED_WOOD, 0, 1, 0),
    R(BI_BADLANDS, DK_SCATTER, DW_DRY, 0.10f, B_SAGEBRUSH, 0, 2, 3),
    R(BI_BADLANDS, DK_SCATTER, DW_DRY, 0.05f, B_CACTUS, 0, 1, 3),
    R(BI_BADLANDS, DK_PATCH, DW_DRY, 0.03f, B_CLAY, 0, 3, 0),                  // mud-cracked floors
    R(BI_COPPICE_WOOD, DK_SCATTER, DW_DRY, 0.35f, B_HAZEL_SAPLING, 0, 6, 3),   // multi-stem stools
    R(BI_COPPICE_WOOD, DK_SCATTER, DW_DRY, 0.30f, B_BLUEBELL, 0, 6, 4),        // flowers in cut coupes
    R(BI_COPPICE_WOOD, DK_SCATTER, DW_DRY, 0.20f, B_PRIMROSE, 0, 4, 3),
    R(BI_COPPICE_WOOD, DK_SCATTER, DW_DRY, 0.15f, B_FOXGLOVE, 0, 3, 3),
    R(BI_COPPICE_WOOD, DK_SCATTER, DW_DRY, 0.05f, B_ORCHID, 0, 1, 3),
    R(BI_COPPICE_WOOD, DK_PATCH, DW_DRY, 0.006f, B_ASH, 0, 3, 0),              // charcoal hearths
    R(BI_COPPICE_WOOD, DK_PILE, DW_DRY, 0.01f, B_FALLEN_STICKS, 0, 6, 0),      // stacked poles
    R(BI_COPPICE_WOOD, DK_RIDGE, DW_DRY, 0.006f, B_DIRT, 0, 14, 1),            // wood banks
    R(BI_COPPICE_WOOD, DK_SCATTER, DW_DRY, 0.10f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_WET_MEADOW, DK_BUMPS, DW_DRY, 0.40f, B_TUSSOCK, 0, 8, 3),             // tussocks
    R(BI_WET_MEADOW, DK_POOL, DW_DRY, 0.12f, B_WATER, B_IRIS, 3, 1),           // pools every 20-40
    R(BI_WET_MEADOW, DK_SCATTER, DW_DRY, 0.40f, B_RUSHES, 0, 6, 3),
    R(BI_WET_MEADOW, DK_SCATTER, DW_DRY, 0.30f, B_YARROW, 0, 8, 4),            // meadowsweet stands
    R(BI_WET_MEADOW, DK_SCATTER, DW_DRY, 0.20f, B_MARSH_MARIGOLD, 0, 4, 3),
    R(BI_WET_MEADOW, DK_SCATTER, DW_DRY, 0.15f, B_FIREWEED, 0, 3, 3),          // loosestrife, ragged robin
    R(BI_WET_MEADOW, DK_SCATTER, DW_DRY, 0.03f, B_ORCHID, 0, 1, 3),            // marsh orchids
    R(BI_WET_MEADOW, DK_PATCH, DW_DRY, 0.03f, B_MUD, 0, 2, 0),
    R(BI_FEN, DK_BUMPS, DW_DRY, 0.50f, B_PEAT, 0, 8, 3),                       // sedge tussocks
    R(BI_FEN, DK_SCATTER, DW_DRY, 0.60f, B_SEDGE, 0, 10, 4),
    R(BI_FEN, DK_SCATTER, DW_DRY, 0.40f, B_REEDS, 0, 8, 4),
    R(BI_FEN, DK_SCATTER, DW_DRY, 0.05f, B_ORCHID, 0, 1, 3),                   // fen orchids, helleborines
    R(BI_FEN, DK_POOL, DW_DRY, 0.06f, B_WATER, B_SEDGE, 3, 1),                 // peat cuttings and pools
    R(BI_FEN, DK_SLOT, DW_DRY, 0.004f, B_WATER, 0, 2, 40),                     // straight dykes
    R(BI_MARSH, DK_SCATTER, DW_ANY, 0.70f, B_REEDS, 0, 16, 5),                 // cattail stands
    R(BI_MARSH, DK_SCATTER, DW_WET, 0.30f, B_LILY_PAD, 0, 6, 4),
    R(BI_MARSH, DK_MOUND, DW_WET, 0.03f, B_REEDS, 0, 1, 2),                    // muskrat lodges (heaped stems)
    R(BI_MARSH, DK_SCATTER, DW_DRY, 0.15f, B_MARSH_MARIGOLD, 0, 3, 3),
    R(BI_MARSH, DK_SCATTER, DW_DRY, 0.15f, B_FIREWEED, 0, 3, 3),               // loosestrife
    R(BI_MARSH, DK_STONE, DW_DRY, 0.01f, B_BIRD_NEST, 0, 1, 0),
    R(BI_TEMPERATE_SWAMP, DK_LOG, DW_ANY, 0.10f, B_MOSSY_LOG, 0, 6, 0),        // logs as walkways
    R(BI_TEMPERATE_SWAMP, DK_MOUND, DW_DRY, 0.10f, B_MUD, B_MOSS, 2, 1),       // hummocks round the bases
    R(BI_TEMPERATE_SWAMP, DK_SCATTER, DW_DRY, 0.30f, B_FERN, 0, 5, 3),         // cinnamon and royal ferns
    R(BI_TEMPERATE_SWAMP, DK_SCATTER, DW_DRY, 0.20f, B_MARSH_MARIGOLD, 0, 6, 3), // skunk cabbage patches
    R(BI_TEMPERATE_SWAMP, DK_SCATTER, DW_WET, 0.30f, B_LILY_PAD, 0, 5, 3),
    R(BI_TEMPERATE_SWAMP, DK_SNAG, DW_ANY, 0.03f, B_LOG, 0, 8, 0),             // snags with heron nests
    R(BI_TEMPERATE_SWAMP, DK_SCATTER, DW_DRY, 0.10f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_TEMPERATE_SWAMP, DK_SCATTER, DW_DRY, 0.10f, B_BLUEBERRY, 0, 3, 3),    // highbush blueberry
    R(BI_REED_BED, DK_SCATTER, DW_ANY, 0.95f, B_REEDS, 0, 30, 5),              // reeds on 80-90% of blocks
    R(BI_REED_BED, DK_SCATTER, DW_ANY, 0.80f, B_REEDS, 0, 20, 3),
    R(BI_REED_BED, DK_SCATTER, DW_ANY, 0.20f, B_IRIS, 0, 3, 3),
    R(BI_REED_BED, DK_SCATTER, DW_WET, 0.10f, B_DUCKWEED, 0, 4, 3),
    R(BI_REED_BED, DK_STONE, DW_DRY, 0.01f, B_BIRD_NEST, 0, 1, 0),
    R(BI_TEMPERATE_CLIFFS, DK_SCATTER, DW_DRY, 0.30f, B_PRIMROSE, 0, 5, 3),     // thrift, sea campion
    R(BI_TEMPERATE_CLIFFS, DK_SCATTER, DW_DRY, 0.15f, B_GORSE, 0, 3, 3),
    R(BI_TEMPERATE_CLIFFS, DK_SCATTER, DW_DRY, 0.10f, B_BLUEBELL, 0, 3, 3),     // spring squill
    R(BI_TEMPERATE_CLIFFS, DK_BURROW, DW_DRY, 0.05f, 0, 0, 3, 0),               // puffin burrows
    R(BI_TEMPERATE_CLIFFS, DK_STONE, DW_DRY, 0.01f, B_BIRD_NEST, 0, 1, 0),
    R(BI_TEMPERATE_CLIFFS, DK_SCATTER, DW_WET, 0.15f, B_ANEMONE, 0, 3, 3),      // rock pools
    R(BI_TEMPERATE_CLIFFS, DK_PILE, DW_DRY, 0.004f, B_PLANKS, 0, 4, 0),         // shipwreck debris
    R(BI_SALT_MARSH, DK_PATCH, DW_DRY, 0.08f, B_SALT, 0, 4, 0),                 // salt pans
    R(BI_SALT_MARSH, DK_POOL, DW_DRY, 0.05f, B_BRACKISH_WATER, 0, 3, 1),
    R(BI_SALT_MARSH, DK_SLOT, DW_DRY, 0.05f, B_MUD, 0, 3, 16),                  // tidal creeks (dry until the tide)
    R(BI_SALT_MARSH, DK_SCATTER, DW_DRY, 0.50f, B_MARRAM, 0, 8, 4),             // cordgrass
    R(BI_SALT_MARSH, DK_SCATTER, DW_DRY, 0.30f, B_LAVENDER, 0, 6, 4),           // sea lavender
    R(BI_SALT_MARSH, DK_SCATTER, DW_DRY, 0.20f, B_SALTBUSH, 0, 4, 3),           // sea purslane
    R(BI_SALT_MARSH, DK_SCATTER, DW_DRY, 0.15f, B_ASTER, 0, 3, 3),              // sea aster
    R(BI_SALT_MARSH, DK_SCATTER, DW_DRY, 0.06f, B_DRIFTWOOD, 0, 2, 3),          // the wrack line
    R(BI_SALT_MARSH, DK_SCATTER, DW_DRY, 0.06f, B_SHELLS, 0, 3, 3),
    R(BI_COASTAL_DUNES, DK_SCATTER, DW_DRY, 0.60f, B_MARRAM, 0, 10, 4),
    R(BI_COASTAL_DUNES, DK_SCATTER, DW_DRY, 0.10f, B_SHRUB, 0, 5, 3),           // sea buckthorn thickets
    R(BI_COASTAL_DUNES, DK_SCATTER, DW_DRY, 0.15f, B_LICHEN, 0, 4, 3),          // grey dunes
    R(BI_COASTAL_DUNES, DK_SCATTER, DW_DRY, 0.10f, B_BUTTERCUP, 0, 3, 3),       // trefoil, ragwort
    R(BI_COASTAL_DUNES, DK_SCATTER, DW_DRY, 0.06f, B_DRIFTWOOD, 0, 2, 3),
    R(BI_COASTAL_DUNES, DK_SCATTER, DW_DRY, 0.08f, B_SHELLS, 0, 3, 3),
    R(BI_COASTAL_DUNES, DK_CRATER, DW_DRY, 0.01f, B_SAND, 0, 5, 2),             // blowouts
    R(BI_MACHAIR, DK_SCATTER, DW_DRY, 0.60f, B_CLOVER, 0, 8, 4),                // a flower on every 2-3 blocks
    R(BI_MACHAIR, DK_SCATTER, DW_DRY, 0.50f, B_BUTTERCUP, 0, 8, 4),
    R(BI_MACHAIR, DK_SCATTER, DW_DRY, 0.50f, B_DAISY, 0, 8, 4),
    R(BI_MACHAIR, DK_SCATTER, DW_DRY, 0.15f, B_BLUEBELL, 0, 3, 3),              // harebells
    R(BI_MACHAIR, DK_SCATTER, DW_DRY, 0.05f, B_ORCHID, 0, 1, 3),
    R(BI_MACHAIR, DK_PATCH, DW_DRY, 0.06f, B_SAND, 0, 1, 0),                    // rabbit scrapes in the shell sand
    R(BI_MACHAIR, DK_SCATTER, DW_DRY, 0.08f, B_SHELLS, 0, 3, 3),
    R(BI_MACHAIR, DK_POOL, DW_DRY, 0.004f, B_WATER, B_IRIS, 8, 1),              // lochans
    R(BI_MACHAIR, DK_RIDGE, DW_DRY, 0.004f, B_COBBLE, 0, 12, 1),
    // ---------------- warm-temperate and Mediterranean ----------------
    R(BI_WARM_FOREST, DK_SCATTER, DW_DRY, 0.25f, B_RHODODENDRON, 0, 8, 4),   // rhododendron and laurel thickets
    R(BI_WARM_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 4, 3),
    R(BI_WARM_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_WINDFLOWER, 0, 3, 3),     // trillium, mayapple
    R(BI_WARM_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_WILD_GRAPES, 0, 2, 3),    // muscadine and creeper
    R(BI_WARM_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_CHANTERELLE, 0, 2, 3),
    R(BI_WARM_FOREST, DK_SCATTER, DW_DRY, 0.12f, B_OYSTER_MUSHROOM, 0, 2, 3),
    R(BI_WARM_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_SHELF_FUNGUS, 0, 2, 3),   // chicken-of-the-woods
    R(BI_WARM_FOREST, DK_SCATTER, DW_DRY, 0.06f, B_DEATH_CAP, 0, 1, 3),      // amanitas
    R(BI_WARM_FOREST, DK_LOG, DW_DRY, 0.05f, B_HOLLOW_LOG, 0, 4, 0),
    R(BI_WARM_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_CHERRY_SAPLING, 0, 2, 3), // dogwood and redbud
    R(BI_MEDITERRANEAN, DK_SCATTER, DW_DRY, 0.60f, B_ROSEMARY, 0, 8, 4),     // garrigue and maquis
    R(BI_MEDITERRANEAN, DK_SCATTER, DW_DRY, 0.40f, B_LAVENDER, 0, 8, 4),
    R(BI_MEDITERRANEAN, DK_SCATTER, DW_DRY, 0.30f, B_BROOM, 0, 5, 3),
    R(BI_MEDITERRANEAN, DK_SCATTER, DW_DRY, 0.30f, B_SHRUB, 0, 5, 3),        // kermes oak, myrtle, mastic
    R(BI_MEDITERRANEAN, DK_SCATTER, DW_DRY, 0.15f, B_POPPY, 0, 3, 3),
    R(BI_MEDITERRANEAN, DK_SCATTER, DW_DRY, 0.10f, B_WINDFLOWER, 0, 3, 3),   // anemones, asphodel
    R(BI_MEDITERRANEAN, DK_PATCH, DW_DRY, 0.08f, B_LIMESTONE, 0, 2, 0),      // outcrops every 10-20
    R(BI_MEDITERRANEAN, DK_SCATTER, DW_DRY, 0.10f, B_LOOSE_STONES, 0, 3, 3),
    R(BI_MEDITERRANEAN, DK_RIDGE, DW_DRY, 0.02f, B_COBBLE, 0, 14, 1),        // terrace walls
    R(BI_CHAPARRAL, DK_SCATTER, DW_DRY, 0.90f, B_SHRUB, 0, 20, 4),           // chamise, scrub oak: 70-90% of slopes
    R(BI_CHAPARRAL, DK_SCATTER, DW_DRY, 0.50f, B_SAGEBRUSH, 0, 8, 4),        // sage, buckwheat
    R(BI_CHAPARRAL, DK_SCATTER, DW_DRY, 0.20f, B_HOLLY, 0, 4, 3),            // toyon
    R(BI_CHAPARRAL, DK_SCATTER, DW_DRY, 0.10f, B_ALOE, 0, 1, 3),             // chaparral yucca
    R(BI_CHAPARRAL, DK_BOULDER, DW_DRY, 0.05f, B_GRANITE, 0, 1, 2),          // boulder piles on ridges
    R(BI_CHAPARRAL, DK_PATCH, DW_DRY, 0.006f, B_ASH, 0, 8, 0),               // burn patches
    R(BI_CHAPARRAL, DK_SCATTER, DW_DRY, 0.05f, B_CALIFORNIA_POPPY, 0, 12, 5),// poppy carpets after fire
    R(BI_CHAPARRAL, DK_SCATTER, DW_DRY, 0.06f, B_LUPINE, 0, 4, 3),
    R(BI_CORK_OAK, DK_SCATTER, DW_DRY, 0.25f, B_POPPY, 0, 5, 4),
    R(BI_CORK_OAK, DK_SCATTER, DW_DRY, 0.20f, B_DAISY, 0, 4, 3),             // chamomile
    R(BI_CORK_OAK, DK_SCATTER, DW_DRY, 0.15f, B_LUPINE, 0, 3, 3),
    R(BI_CORK_OAK, DK_SCATTER, DW_DRY, 0.15f, B_BROOM, 0, 3, 3),
    R(BI_CORK_OAK, DK_SCATTER, DW_DRY, 0.15f, B_LAVENDER, 0, 3, 3),
    R(BI_CORK_OAK, DK_TOR, DW_DRY, 0.006f, B_GRANITE, 0, 4, 0),              // granite tors
    R(BI_CORK_OAK, DK_BOULDER, DW_DRY, 0.03f, B_GRANITE, 0, 1, 2),
    R(BI_CORK_OAK, DK_SCATTER, DW_DRY, 0.06f, B_PORCINI, 0, 1, 3),
    R(BI_CORK_OAK, DK_SCATTER, DW_DRY, 0.04f, B_FALLEN_STICKS, 0, 2, 3),     // cork bark slabs
    R(BI_CORK_OAK, DK_RIDGE, DW_DRY, 0.004f, B_COBBLE, 0, 12, 1),
    R(BI_LAUREL_FOREST, DK_SCATTER, DW_DRY, 0.60f, B_FERN, 0, 10, 4),        // chain ferns
    R(BI_LAUREL_FOREST, DK_BUMPS, DW_DRY, 0.30f, B_MOSS, 0, 5, 3),
    R(BI_LAUREL_FOREST, DK_BOULDER, DW_DRY, 0.05f, B_BASALT, B_MOSS, 1, 1),
    R(BI_LAUREL_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_FOXGLOVE, 0, 2, 3),     // Canary foxglove
    R(BI_LAUREL_FOREST, DK_SCATTER, DW_DRY, 0.12f, B_BUTTERCUP, 0, 2, 3),
    R(BI_LAUREL_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_MUSHROOMS, 0, 2, 3),
    R(BI_LAUREL_FOREST, DK_LOG, DW_DRY, 0.06f, B_MOSSY_LOG, 0, 5, 0),
    R(BI_SUBTROPICAL_EVERGREEN, DK_SCATTER, DW_DRY, 0.30f, B_FERN, 0, 5, 3),
    R(BI_SUBTROPICAL_EVERGREEN, DK_SCATTER, DW_DRY, 0.15f, B_RHODODENDRON, 0, 3, 3), // camellia, rhododendron
    R(BI_SUBTROPICAL_EVERGREEN, DK_SCATTER, DW_DRY, 0.15f, B_BAMBOO, 0, 6, 3),
    R(BI_SUBTROPICAL_EVERGREEN, DK_SCATTER, DW_DRY, 0.12f, B_OYSTER_MUSHROOM, 0, 2, 3), // shiitake, wood ear
    R(BI_SUBTROPICAL_EVERGREEN, DK_SCATTER, DW_DRY, 0.10f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_SUBTROPICAL_EVERGREEN, DK_BOULDER, DW_DRY, 0.04f, 0, B_MOSS, 1, 2),
    R(BI_SUBTROPICAL_EVERGREEN, DK_SCATTER, DW_DRY, 0.08f, B_TREE_FERN_SAPLING, 0, 2, 3),
    R(BI_BAMBOO_FOREST, DK_SCATTER, DW_DRY, 0.95f, B_BAMBOO, 0, 24, 5),      // groves 1-2 blocks apart
    R(BI_BAMBOO_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_BAMBOO_SHOOTS, 0, 6, 3),// new shoots
    R(BI_BAMBOO_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_FERN, 0, 3, 3),
    R(BI_BAMBOO_FOREST, DK_SCATTER, DW_DRY, 0.06f, B_GHOST_FUNGUS, 0, 1, 3), // veiled lady after rain
    R(BI_BAMBOO_FOREST, DK_PILE, DW_DRY, 0.03f, B_FALLEN_STICKS, 0, 5, 0),   // fallen culms
    R(BI_CYPRESS_SWAMP, DK_SPIRE, DW_ANY, 0.30f, B_CYPRESS_LOG, 0, 1, 2),    // cypress knees
    R(BI_CYPRESS_SWAMP, DK_SCATTER, DW_WET, 0.60f, B_DUCKWEED, 0, 12, 4),    // duckweed carpets
    R(BI_CYPRESS_SWAMP, DK_SCATTER, DW_WET, 0.25f, B_LILY_PAD, 0, 5, 3),
    R(BI_CYPRESS_SWAMP, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 4, 3),
    R(BI_CYPRESS_SWAMP, DK_SCATTER, DW_DRY, 0.20f, B_PALM_SAPLING, 0, 3, 3), // saw palmetto on hammocks
    R(BI_CYPRESS_SWAMP, DK_SCATTER, DW_DRY, 0.02f, B_ORCHID, 0, 1, 3),       // ghost orchids
    R(BI_CYPRESS_SWAMP, DK_SNAG, DW_WET, 0.04f, B_CYPRESS_LOG, 0, 4, 0),     // stumps in the water
    R(BI_BAYOU, DK_SCATTER, DW_WET, 0.60f, B_DUCKWEED, 0, 12, 4),            // hyacinth and duckweed mats
    R(BI_BAYOU, DK_SCATTER, DW_WET, 0.25f, B_LOTUS, 0, 4, 3),
    R(BI_BAYOU, DK_SCATTER, DW_ANY, 0.30f, B_REEDS, 0, 8, 4),                // cattails, cutgrass
    R(BI_BAYOU, DK_SCATTER, DW_DRY, 0.30f, B_PALM_SAPLING, 0, 4, 3),         // dwarf palmetto
    R(BI_BAYOU, DK_SPIRE, DW_ANY, 0.15f, B_CYPRESS_LOG, 0, 1, 2),
    R(BI_BAYOU, DK_SNAG, DW_WET, 0.04f, B_CYPRESS_LOG, 0, 3, 0),
    R(BI_BAYOU, DK_PILE, DW_DRY, 0.004f, B_SHELLS, 0, 8, 0),                 // shell middens
    R(BI_PINE_SAVANNA, DK_SCATTER, DW_DRY, 0.60f, B_BUNCHGRASS, 0, 10, 4),   // wiregrass
    R(BI_PINE_SAVANNA, DK_SCATTER, DW_DRY, 0.25f, B_PALM_SAPLING, 0, 8, 3),  // saw palmetto clumps
    R(BI_PINE_SAVANNA, DK_SCATTER, DW_DRY, 0.30f, B_PINE_SAPLING, 0, 2, 4),  // grass-stage longleaf
    R(BI_PINE_SAVANNA, DK_SCATTER, DW_DRY, 0.20f, B_BLUEBERRY, 0, 3, 3),
    R(BI_PINE_SAVANNA, DK_SCATTER, DW_DRY, 0.15f, B_ASTER, 0, 3, 3),         // blazing star, goldenrod
    R(BI_PINE_SAVANNA, DK_POOL, DW_DRY, 0.008f, B_MUDDY_WATER, B_PITCHER_PLANT, 6, 1), // pitcher-plant bogs
    R(BI_PINE_SAVANNA, DK_SCATTER, DW_DRY, 0.06f, B_PITCHER_PLANT, 0, 4, 3),
    R(BI_PINE_SAVANNA, DK_BURROW, DW_DRY, 0.05f, B_SAND, 0, 1, 0),           // gopher tortoise burrows
    R(BI_PINE_SAVANNA, DK_SNAG, DW_DRY, 0.008f, B_CHARRED_LOG, 0, 10, 0),    // lightning-struck snags
    R(BI_PINE_SAVANNA, DK_PATCH, DW_DRY, 0.03f, B_SAND, 0, 2, 0),
    R(BI_SUBTROPICAL_GRASSLAND, DK_SCATTER, DW_DRY, 0.90f, B_DOUBLE_GRASS, 0, 20, 5), // tussock grass 80-90%
    R(BI_SUBTROPICAL_GRASSLAND, DK_SPIRE, DW_DRY, 0.10f, B_ANT_MOUND, 0, 1, 3),       // termite mounds
    R(BI_SUBTROPICAL_GRASSLAND, DK_SCATTER, DW_DRY, 0.12f, B_HIBISCUS, 0, 2, 3),
    R(BI_SUBTROPICAL_GRASSLAND, DK_SCATTER, DW_DRY, 0.12f, B_ASTER, 0, 3, 3),         // wild cosmos, verbena
    R(BI_SUBTROPICAL_GRASSLAND, DK_POOL, DW_DRY, 0.006f, B_MUDDY_WATER, 0, 5, 1),     // waterholes
    R(BI_SUBTROPICAL_GRASSLAND, DK_PATCH, DW_DRY, 0.02f, B_CLAY, 0, 4, 0),            // cracked clay
    R(BI_SUBTROPICAL_GRASSLAND, DK_PATCH, DW_DRY, 0.008f, B_ASH, 0, 6, 0),
    R(BI_WARM_STEPPE, DK_SCATTER, DW_DRY, 0.50f, B_BUNCHGRASS, 0, 8, 4),     // feather grass
    R(BI_WARM_STEPPE, DK_SCATTER, DW_DRY, 0.30f, B_SAGEBRUSH, 0, 4, 3),
    R(BI_WARM_STEPPE, DK_SCATTER, DW_DRY, 0.15f, B_TULIP, 0, 3, 3),
    R(BI_WARM_STEPPE, DK_SCATTER, DW_DRY, 0.10f, B_IRIS, 0, 2, 3),
    R(BI_WARM_STEPPE, DK_SCATTER, DW_DRY, 0.08f, B_DEAD_BUSH, 0, 1, 3),      // tumbleweeds
    R(BI_WARM_STEPPE, DK_PATCH, DW_DRY, 0.02f, B_CALCITE, 0, 3, 0),          // caliche
    R(BI_WARM_STEPPE, DK_POOL, DW_DRY, 0.003f, B_BRINE, B_SALT, 6, 1),       // salt pans with pink brine
    R(BI_WARM_STEPPE, DK_MOUND, DW_DRY, 0.0015f, B_DIRT, B_DRY_GRASS, 6, 4), // kurgans
    R(BI_WARM_STEPPE, DK_STONE, DW_DRY, 0.005f, B_BONES, 0, 1, 0),
    R(BI_RED_ROCK, DK_SPIRE, DW_DRY, 0.012f, B_RED_SANDSTONE, 0, 10, 30),    // spires
    R(BI_RED_ROCK, DK_TABLE, DW_DRY, 0.01f, B_SANDSTONE, B_RED_SANDSTONE, 4, 0), // balanced rocks
    R(BI_RED_ROCK, DK_HOLES, DW_DRY, 0.03f, 0, B_WATER, 3, 2),               // potholes in the slickrock
    R(BI_RED_ROCK, DK_SCATTER, DW_DRY, 0.20f, B_SAGEBRUSH, 0, 4, 3),         // blackbrush, sage
    R(BI_RED_ROCK, DK_SCATTER, DW_DRY, 0.08f, B_ALOE, 0, 1, 3),              // banana yucca
    R(BI_RED_ROCK, DK_SCATTER, DW_DRY, 0.08f, B_CACTUS, 0, 1, 3),
    R(BI_RED_ROCK, DK_SCATTER, DW_DRY, 0.10f, B_CALIFORNIA_POPPY, 0, 2, 3),  // globemallow
    R(BI_RED_ROCK, DK_SCATTER, DW_DRY, 0.06f, B_JUNIPER_SAPLING, 0, 1, 3),
    R(BI_MESA_COUNTRY, DK_SCATTER, DW_DRY, 0.25f, B_SAGEBRUSH, 0, 4, 3),
    R(BI_MESA_COUNTRY, DK_SCATTER, DW_DRY, 0.15f, B_SALTBUSH, 0, 3, 3),
    R(BI_MESA_COUNTRY, DK_SCATTER, DW_DRY, 0.10f, B_CACTUS, 0, 2, 3),        // cholla
    R(BI_MESA_COUNTRY, DK_SCATTER, DW_DRY, 0.08f, B_ALOE, 0, 1, 3),
    R(BI_MESA_COUNTRY, DK_BOULDER, DW_DRY, 0.03f, B_SANDSTONE, 0, 1, 2),     // fallen caprock
    R(BI_MESA_COUNTRY, DK_SLOT, DW_DRY, 0.01f, B_SAND, 0, 4, 20),            // arroyos
    R(BI_CANYONLANDS, DK_BOULDER, DW_DRY, 0.06f, B_SANDSTONE, 0, 1, 2),      // talus blocks
    R(BI_CANYONLANDS, DK_SPIRE, DW_DRY, 0.015f, B_RED_SANDSTONE, 0, 8, 20),  // needle districts
    R(BI_CANYONLANDS, DK_HOLES, DW_DRY, 0.02f, 0, B_WATER, 3, 2),
    R(BI_CANYONLANDS, DK_SCATTER, DW_DRY, 0.20f, B_SAGEBRUSH, 0, 3, 3),
    R(BI_CANYONLANDS, DK_SCATTER, DW_DRY, 0.06f, B_JUNIPER_SAPLING, 0, 1, 3),
    R(BI_HOODOO_VALLEY, DK_TABLE, DW_DRY, 0.30f, B_SANDSTONE, B_RED_SANDSTONE, 8, 0), // hoodoos with caprocks
    R(BI_HOODOO_VALLEY, DK_SPIRE, DW_DRY, 0.25f, B_RED_SANDSTONE, 0, 5, 24),
    R(BI_HOODOO_VALLEY, DK_SPIRE, DW_DRY, 0.10f, B_SANDSTONE, 0, 5, 16),
    R(BI_HOODOO_VALLEY, DK_PATCH, DW_DRY, 0.15f, B_GRAVEL, 0, 3, 0),          // gravel washes
    R(BI_HOODOO_VALLEY, DK_SCATTER, DW_DRY, 0.15f, B_BUNCHGRASS, 0, 3, 3),
    R(BI_HOODOO_VALLEY, DK_SCATTER, DW_DRY, 0.08f, B_FIREWEED, 0, 2, 3),      // paintbrush, penstemon
    R(BI_JUNIPER_WOODLAND, DK_SCATTER, DW_DRY, 0.40f, B_SAGEBRUSH, 0, 6, 4),
    R(BI_JUNIPER_WOODLAND, DK_SCATTER, DW_DRY, 0.30f, B_BUNCHGRASS, 0, 5, 3),
    R(BI_JUNIPER_WOODLAND, DK_SCATTER, DW_DRY, 0.08f, B_CACTUS, 0, 1, 3),
    R(BI_JUNIPER_WOODLAND, DK_SCATTER, DW_DRY, 0.08f, B_ALOE, 0, 1, 3),
    R(BI_JUNIPER_WOODLAND, DK_SCATTER, DW_DRY, 0.10f, B_LUPINE, 0, 2, 3),
    R(BI_JUNIPER_WOODLAND, DK_SNAG, DW_DRY, 0.03f, B_JUNIPER_LOG, 0, 3, 0),   // silver snags
    R(BI_JUNIPER_WOODLAND, DK_PATCH, DW_DRY, 0.05f, B_GRAVEL, 0, 3, 0),
    R(BI_JUNIPER_WOODLAND, DK_PILE, DW_DRY, 0.02f, B_FALLEN_STICKS, 0, 4, 0), // woodrat middens
    R(BI_JUNIPER_WOODLAND, DK_HOLES, DW_DRY, 0.008f, 0, B_WATER, 2, 2),       // rock tanks
    R(BI_OAK_PINE_HIGHLANDS, DK_TOR, DW_DRY, 0.02f, B_GRANITE, 0, 6, 0),      // granite boulder stacks
    R(BI_OAK_PINE_HIGHLANDS, DK_SCATTER, DW_DRY, 0.30f, B_BUNCHGRASS, 0, 5, 3),
    R(BI_OAK_PINE_HIGHLANDS, DK_SCATTER, DW_DRY, 0.12f, B_ALOE, 0, 2, 3),     // agave and sotol
    R(BI_OAK_PINE_HIGHLANDS, DK_SPIRE, DW_DRY, 0.02f, B_BAMBOO, 0, 3, 5),     // agave flower stalks
    R(BI_OAK_PINE_HIGHLANDS, DK_SCATTER, DW_DRY, 0.10f, B_LUPINE, 0, 3, 3),
    R(BI_OAK_PINE_HIGHLANDS, DK_SCATTER, DW_DRY, 0.06f, B_FLY_AGARIC, 0, 1, 3), // Caesar's mushroom
    R(BI_OAK_PINE_HIGHLANDS, DK_SCATTER, DW_DRY, 0.06f, B_CHANTERELLE, 0, 1, 3),
    R(BI_CLOUD_FOREST, DK_SCATTER, DW_DRY, 0.50f, B_FERN, 0, 8, 4),
    R(BI_CLOUD_FOREST, DK_BUMPS, DW_DRY, 0.40f, B_MOSS, 0, 6, 3),
    R(BI_CLOUD_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_TREE_FERN_SAPLING, 0, 3, 3),
    R(BI_CLOUD_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_BAMBOO, 0, 5, 3),         // Chusquea clumps
    R(BI_CLOUD_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_ORCHID, 0, 2, 3),
    R(BI_CLOUD_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_GHOST_FUNGUS, 0, 2, 3),
    R(BI_CLOUD_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_CLOUD_FOREST, DK_PATCH, DW_DRY, 0.01f, B_LATERITE, 0, 4, 0),         // landslide scars
    R(BI_CLOUD_FOREST, DK_HANG, DW_DRY, 0.15f, B_HANGING_MOSS, 0, 0, 0),
    R(BI_TERRACED_HILLS, DK_RIDGE, DW_DRY, 0.30f, B_COBBLE, 0, 16, 1),        // terrace walls
    R(BI_TERRACED_HILLS, DK_SCATTER, DW_DRY, 0.30f, B_TEA_BUSH, 0, 8, 4),
    R(BI_TERRACED_HILLS, DK_SCATTER, DW_DRY, 0.20f, B_WILD_GRAIN, 0, 8, 4),   // millet
    R(BI_TERRACED_HILLS, DK_POOL, DW_DRY, 0.06f, B_WATER, B_WILD_RICE, 4, 1), // flooded paddies
    R(BI_TERRACED_HILLS, DK_SCATTER, DW_DRY, 0.15f, B_CLOVER, 0, 4, 3),
    R(BI_TERRACED_HILLS, DK_SCATTER, DW_DRY, 0.10f, B_BAMBOO, 0, 6, 3),
    R(BI_KARST_TOWERS, DK_SCATTER, DW_DRY, 0.15f, B_BAMBOO, 0, 6, 3),
    R(BI_KARST_TOWERS, DK_POOL, DW_DRY, 0.02f, B_WATER, B_WILD_RICE, 4, 1),
    R(BI_KARST_TOWERS, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 4, 3),
    R(BI_KARST_TOWERS, DK_HANG, DW_DRY, 0.15f, B_HANGING_ROOTS, 0, 0, 0),     // fig roots down tower faces
    R(BI_KARST_TOWERS, DK_SCATTER, DW_DRY, 0.03f, B_MOREL, 0, 1, 3),
    R(BI_WARM_FLOODPLAIN, DK_SCATTER, DW_ANY, 0.50f, B_REEDS, 0, 12, 4),      // reed beds
    R(BI_WARM_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.30f, B_DOUBLE_GRASS, 0, 6, 3),
    R(BI_WARM_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.15f, B_HIBISCUS, 0, 2, 3),    // swamp mallow
    R(BI_WARM_FLOODPLAIN, DK_SCATTER, DW_WET, 0.20f, B_LILY_PAD, 0, 4, 3),
    R(BI_WARM_FLOODPLAIN, DK_SPIRE, DW_ANY, 0.05f, B_CYPRESS_LOG, 0, 1, 2),   // cypress knees in backswamps
    R(BI_WARM_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.06f, B_OYSTER_MUSHROOM, 0, 1, 3),
    R(BI_WARM_FLOODPLAIN, DK_SCATTER, DW_DRY, 0.06f, B_INKCAP, 0, 2, 3),
    R(BI_OLIVE_HILLS, DK_SCATTER, DW_DRY, 0.20f, B_ROSEMARY, 0, 4, 3),
    R(BI_OLIVE_HILLS, DK_SCATTER, DW_DRY, 0.20f, B_LAVENDER, 0, 3, 3),        // thyme, rockrose
    R(BI_OLIVE_HILLS, DK_SCATTER, DW_DRY, 0.20f, B_POPPY, 0, 4, 3),
    R(BI_OLIVE_HILLS, DK_SCATTER, DW_DRY, 0.10f, B_WINDFLOWER, 0, 3, 3),
    R(BI_OLIVE_HILLS, DK_BOULDER, DW_DRY, 0.05f, B_LIMESTONE, 0, 1, 1),
    R(BI_OLIVE_HILLS, DK_RIDGE, DW_DRY, 0.02f, B_COBBLE, 0, 14, 1),           // terraces
    R(BI_OLIVE_HILLS, DK_SCATTER, DW_DRY, 0.04f, B_PUFFBALL, 0, 1, 3),
    R(BI_WILD_VINES, DK_SCATTER, DW_DRY, 0.80f, B_WILD_GRAPES, 0, 14, 4),     // feral vines everywhere
    R(BI_WILD_VINES, DK_SNAG, DW_DRY, 0.06f, B_FALLEN_STICKS, 0, 2, 0),
    R(BI_WILD_VINES, DK_SCATTER, DW_DRY, 0.20f, B_BROOM, 0, 3, 3),
    R(BI_WILD_VINES, DK_SCATTER, DW_DRY, 0.15f, B_RASPBERRY, 0, 3, 3),        // blackberry brambles
    R(BI_WILD_VINES, DK_SCATTER, DW_DRY, 0.15f, B_CORNFLOWER, 0, 3, 3),       // chicory
    R(BI_WILD_VINES, DK_PATCH, DW_DRY, 0.06f, B_SLATE, 0, 3, 0),              // shattered slate
    R(BI_WILD_VINES, DK_RIDGE, DW_DRY, 0.02f, B_COBBLE, 0, 12, 1),
    R(BI_LAVENDER_FIELDS, DK_RIDGE, DW_DRY, 0.60f, B_LAVENDER, 0, 16, 1),     // long rows
    R(BI_LAVENDER_FIELDS, DK_SCATTER, DW_DRY, 0.60f, B_LAVENDER, 0, 14, 4),   // and loose clumps
    R(BI_LAVENDER_FIELDS, DK_SCATTER, DW_DRY, 0.10f, B_POPPY, 0, 3, 3),
    R(BI_LAVENDER_FIELDS, DK_SCATTER, DW_DRY, 0.10f, B_CORNFLOWER, 0, 3, 3),
    R(BI_LAVENDER_FIELDS, DK_SCATTER, DW_DRY, 0.10f, B_ROSEMARY, 0, 2, 3),    // sage, thyme
    R(BI_LAVENDER_FIELDS, DK_SCATTER, DW_DRY, 0.06f, B_LOOSE_STONES, 0, 3, 3),
    R(BI_SUNFLOWER_PLAINS, DK_SCATTER, DW_DRY, 0.80f, B_SUNFLOWER, 0, 28, 5), // dense stands
    R(BI_SUNFLOWER_PLAINS, DK_SCATTER, DW_DRY, 0.30f, B_WILD_WHEAT, 0, 6, 4),
    R(BI_SUNFLOWER_PLAINS, DK_SCATTER, DW_DRY, 0.20f, B_FLAX, 0, 4, 3),
    R(BI_SUNFLOWER_PLAINS, DK_SCATTER, DW_DRY, 0.15f, B_CORNFLOWER, 0, 3, 3),
    R(BI_SUNFLOWER_PLAINS, DK_SCATTER, DW_DRY, 0.15f, B_POPPY, 0, 3, 3),
    R(BI_SUNFLOWER_PLAINS, DK_SCATTER, DW_DRY, 0.06f, B_FIELD_MUSHROOM, 0, 2, 3),
    R(BI_SUNFLOWER_PLAINS, DK_BOULDER, DW_DRY, 0.002f, B_GRANITE, 0, 1, 1),
    R(BI_WARM_HEATH, DK_SCATTER, DW_DRY, 0.50f, B_HEATHER, 0, 8, 4),          // tree heath, heather
    R(BI_WARM_HEATH, DK_SCATTER, DW_DRY, 0.30f, B_GORSE, 0, 5, 3),
    R(BI_WARM_HEATH, DK_SCATTER, DW_DRY, 0.20f, B_BROOM, 0, 3, 3),
    R(BI_WARM_HEATH, DK_SCATTER, DW_DRY, 0.15f, B_FERN, 0, 3, 3),
    R(BI_WARM_HEATH, DK_SCATTER, DW_DRY, 0.06f, B_ORCHID, 0, 1, 3),
    R(BI_WARM_HEATH, DK_TOR, DW_DRY, 0.006f, B_GRANITE, 0, 4, 0),
    R(BI_WARM_HEATH, DK_POOL, DW_DRY, 0.005f, B_MUDDY_WATER, B_SEDGE, 3, 1),
    R(BI_WARM_COAST, DK_SCATTER, DW_DRY, 0.40f, B_MARRAM, 0, 6, 4),
    R(BI_WARM_COAST, DK_SCATTER, DW_DRY, 0.15f, B_OLEANDER, 0, 3, 3),        // tamarisk, oleander, myrtle
    R(BI_WARM_COAST, DK_SCATTER, DW_DRY, 0.10f, B_SHELLS, 0, 3, 3),
    R(BI_WARM_COAST, DK_SCATTER, DW_WET, 0.10f, B_SEAGRASS_BED, 0, 4, 3),
    R(BI_LAGOON_COAST, DK_SCATTER, DW_WET, 0.60f, B_EELGRASS, 0, 10, 4),     // eelgrass beds
    R(BI_LAGOON_COAST, DK_SCATTER, DW_DRY, 0.30f, B_MARRAM, 0, 6, 4),
    R(BI_LAGOON_COAST, DK_SCATTER, DW_DRY, 0.20f, B_LAVENDER, 0, 4, 3),      // sea lavender
    R(BI_LAGOON_COAST, DK_SCATTER, DW_DRY, 0.20f, B_SALTBUSH, 0, 4, 3),      // glasswort, purslane
    R(BI_LAGOON_COAST, DK_PATCH, DW_DRY, 0.03f, B_SALT, 0, 3, 0),
    R(BI_LAGOON_COAST, DK_SCATTER, DW_DRY, 0.06f, B_SHELLS, 0, 3, 3),
    R(BI_MANGROVE, DK_SPIRE, DW_ANY, 0.40f, B_MANGROVE_LOG, 0, 1, 1),        // pneumatophores
    R(BI_MANGROVE, DK_SCATTER, DW_ANY, 0.25f, B_MANGROVE_SAPLING, 0, 4, 3),  // propagules stuck in the mud
    R(BI_MANGROVE, DK_SCATTER, DW_DRY, 0.15f, B_FERN, 0, 3, 3),              // mangrove fern
    R(BI_MANGROVE, DK_SCATTER, DW_DRY, 0.10f, B_SALTBUSH, 0, 3, 3),          // sea purslane
    R(BI_MANGROVE, DK_PATCH, DW_DRY, 0.10f, B_MUD, 0, 4, 0),
    R(BI_MANGROVE, DK_SCATTER, DW_DRY, 0.06f, B_SHELF_FUNGUS, 0, 1, 3),
    R(BI_ESTUARY_FLATS, DK_PATCH, DW_ANY, 0.20f, B_MUD, 0, 5, 0),            // mudflats
    R(BI_ESTUARY_FLATS, DK_SCATTER, DW_DRY, 0.40f, B_MARRAM, 0, 8, 4),       // cordgrass
    R(BI_ESTUARY_FLATS, DK_SCATTER, DW_DRY, 0.20f, B_LAVENDER, 0, 4, 3),
    R(BI_ESTUARY_FLATS, DK_SCATTER, DW_DRY, 0.15f, B_ASTER, 0, 3, 3),
    R(BI_ESTUARY_FLATS, DK_SCATTER, DW_WET, 0.30f, B_EELGRASS, 0, 6, 4),
    R(BI_ESTUARY_FLATS, DK_SCATTER, DW_WET, 0.20f, B_SEA_LETTUCE, 0, 5, 4),  // algae mats
    R(BI_ESTUARY_FLATS, DK_SCATTER, DW_DRY, 0.10f, B_SHELLS, 0, 4, 3),
    R(BI_SEA_STACK_COAST, DK_SCATTER, DW_DRY, 0.30f, B_PRIMROSE, 0, 5, 3),   // thrift
    R(BI_SEA_STACK_COAST, DK_SCATTER, DW_DRY, 0.15f, B_GORSE, 0, 3, 3),
    R(BI_SEA_STACK_COAST, DK_SCATTER, DW_DRY, 0.20f, B_LICHEN, 0, 4, 3),
    R(BI_SEA_STACK_COAST, DK_STONE, DW_DRY, 0.02f, B_BIRD_NEST, 0, 1, 0),
    R(BI_SEA_STACK_COAST, DK_SPIRE, DW_WET, 0.006f, 0, 0, 12, 30),           // more stacks offshore
    R(BI_SEA_STACK_COAST, DK_SCATTER, DW_WET, 0.30f, B_KELP, 0, 5, 3),
    R(BI_WARM_REEF, DK_SCATTER, DW_WET, 0.50f, B_BRANCH_CORAL, 0, 6, 4),     // staghorn, elkhorn
    R(BI_WARM_REEF, DK_SCATTER, DW_WET, 0.40f, B_FAN_CORAL, 0, 4, 4),
    R(BI_WARM_REEF, DK_SCATTER, DW_WET, 0.30f, B_SOFT_CORAL, 0, 4, 4),
    R(BI_WARM_REEF, DK_BUMPS, DW_WET, 0.30f, B_BRAIN_CORAL, 0, 3, 4),
    R(BI_WARM_REEF, DK_BUMPS, DW_WET, 0.20f, B_TABLE_CORAL, 0, 2, 4),
    R(BI_WARM_REEF, DK_SCATTER, DW_WET, 0.20f, B_TUBE_SPONGE, 0, 2, 3),
    R(BI_WARM_REEF, DK_BUMPS, DW_WET, 0.10f, B_BARREL_SPONGE, 0, 1, 3),
    R(BI_WARM_REEF, DK_SCATTER, DW_WET, 0.30f, B_SEAGRASS_BED, 0, 6, 4),     // sand patches with grass
    R(BI_WARM_REEF, DK_PATCH, DW_WET, 0.10f, B_CORAL_RED, 0, 2, 0),          // coral rubble
    R(BI_SEAGRASS_MEADOW, DK_SCATTER, DW_WET, 0.95f, B_SEAGRASS_BED, 0, 24, 5), // 60-90% of the floor
    R(BI_SEAGRASS_MEADOW, DK_SCATTER, DW_WET, 0.60f, B_EELGRASS, 0, 12, 4),
    R(BI_SEAGRASS_MEADOW, DK_SCATTER, DW_WET, 0.10f, B_SEA_LETTUCE, 0, 3, 3),
    R(BI_SEAGRASS_MEADOW, DK_SCATTER, DW_WET, 0.06f, B_STARFISH, 0, 1, 3),
    R(BI_SEAGRASS_MEADOW, DK_SCATTER, DW_WET, 0.04f, B_GIANT_CLAM, 0, 1, 3),
    R(BI_KELP_FOREST, DK_SCATTER, DW_WET, 0.90f, B_KELP, 0, 14, 4),          // 40-70% of the rock
    R(BI_KELP_FOREST, DK_BOULDER, DW_WET, 0.15f, 0, 0, 1, 2),                // boulder fields
    R(BI_KELP_FOREST, DK_PATCH, DW_WET, 0.10f, B_ENCRUSTING_SPONGE, 0, 2, 0),// pink coralline crusts
    R(BI_KELP_FOREST, DK_SCATTER, DW_WET, 0.15f, B_SEA_URCHIN, 0, 3, 3),
    R(BI_KELP_FOREST, DK_SCATTER, DW_WET, 0.10f, B_STARFISH, 0, 2, 3),
    R(BI_KELP_FOREST, DK_SCATTER, DW_WET, 0.10f, B_ANEMONE, 0, 2, 3),
    R(BI_ROCKY_INTERTIDAL, DK_PATCH, DW_DRY, 0.30f, B_BASALT, 0, 3, 0),      // rock benches
    R(BI_ROCKY_INTERTIDAL, DK_BOULDER, DW_ANY, 0.20f, 0, 0, 1, 1),
    R(BI_ROCKY_INTERTIDAL, DK_POOL, DW_DRY, 0.15f, B_SALT_WATER, B_SHELLS, 2, 1), // tide pools
    R(BI_ROCKY_INTERTIDAL, DK_SCATTER, DW_WET, 0.40f, B_SEA_LETTUCE, 0, 6, 3),// rockweed, Irish moss
    R(BI_ROCKY_INTERTIDAL, DK_SCATTER, DW_WET, 0.25f, B_ANEMONE, 0, 4, 3),
    R(BI_ROCKY_INTERTIDAL, DK_SCATTER, DW_WET, 0.20f, B_STARFISH, 0, 2, 3),
    R(BI_ROCKY_INTERTIDAL, DK_SCATTER, DW_DRY, 0.30f, B_SHELLS, 0, 5, 3),    // barnacles and mussels
    R(BI_ROCKY_INTERTIDAL, DK_SCATTER, DW_DRY, 0.20f, B_LICHEN, 0, 4, 3),    // black lichen in the splash zone
    // ---------------- tropical ----------------
    R(BI_TROPICAL_RAINFOREST, DK_SCATTER, DW_DRY, 0.70f, B_FERN, 0, 10, 4),          // ferns and aroids
    R(BI_TROPICAL_RAINFOREST, DK_SCATTER, DW_DRY, 0.30f, B_JUNGLE_SAPLING, 0, 4, 3),  // seedlings
    R(BI_TROPICAL_RAINFOREST, DK_SCATTER, DW_DRY, 0.20f, B_TREE_FERN_SAPLING, 0, 3, 3),
    R(BI_TROPICAL_RAINFOREST, DK_SCATTER, DW_DRY, 0.20f, B_BIRD_OF_PARADISE, 0, 6, 4),// heliconia in light gaps
    R(BI_TROPICAL_RAINFOREST, DK_SCATTER, DW_DRY, 0.12f, B_ORCHID, 0, 2, 3),
    R(BI_TROPICAL_RAINFOREST, DK_SCATTER, DW_DRY, 0.15f, B_SHELF_FUNGUS, 0, 2, 3),
    R(BI_TROPICAL_RAINFOREST, DK_SCATTER, DW_DRY, 0.08f, B_GLOWCAP, 0, 2, 3),         // glowing mushrooms
    R(BI_TROPICAL_RAINFOREST, DK_LOG, DW_DRY, 0.04f, B_KAPOK_LOG, 0, 12, 0),          // fallen giants
    R(BI_TROPICAL_RAINFOREST, DK_LOG, DW_DRY, 0.06f, B_MOSSY_LOG, 0, 5, 0),
    R(BI_TROPICAL_RAINFOREST, DK_PATCH, DW_DRY, 0.08f, B_LATERITE, 0, 3, 0),
    R(BI_TROPICAL_RAINFOREST, DK_HANG, DW_DRY, 0.20f, B_CAVE_VINES, 0, 0, 0),         // lianas on cliffs
    R(BI_TROPICAL_RAINFOREST, DK_SCATTER, DW_DRY, 0.06f, B_CACAO, 0, 1, 3),
    R(BI_LOWLAND_JUNGLE, DK_SCATTER, DW_DRY, 0.80f, B_FERN, 0, 14, 4),
    R(BI_LOWLAND_JUNGLE, DK_SCATTER, DW_DRY, 0.40f, B_JUNGLE_SAPLING, 0, 6, 3),
    R(BI_LOWLAND_JUNGLE, DK_SCATTER, DW_DRY, 0.30f, B_BANANA_SAPLING, 0, 4, 3),
    R(BI_LOWLAND_JUNGLE, DK_SCATTER, DW_DRY, 0.20f, B_BIRD_OF_PARADISE, 0, 4, 3),
    R(BI_LOWLAND_JUNGLE, DK_HOLES, DW_DRY, 0.05f, B_MUD, B_MUDDY_WATER, 1, 1),        // pig wallows
    R(BI_LOWLAND_JUNGLE, DK_PATCH, DW_DRY, 0.12f, B_MUD, 0, 3, 0),                    // muddy game trails
    R(BI_LOWLAND_JUNGLE, DK_SPIRE, DW_DRY, 0.04f, B_ANT_MOUND, 0, 1, 3),              // termite mounds
    R(BI_LOWLAND_JUNGLE, DK_LOG, DW_DRY, 0.06f, B_HOLLOW_LOG, 0, 6, 0),               // termite-gutted logs
    R(BI_LOWLAND_JUNGLE, DK_SCATTER, DW_DRY, 0.10f, B_OYSTER_MUSHROOM, 0, 2, 3),
    R(BI_LOWLAND_JUNGLE, DK_HANG, DW_DRY, 0.20f, B_CAVE_VINES, 0, 0, 0),
    R(BI_FLOODED_FOREST, DK_SCATTER, DW_WET, 0.40f, B_LILY_PAD, 0, 6, 4),
    R(BI_FLOODED_FOREST, DK_SCATTER, DW_SURFACE, 0.30f, B_DUCKWEED, 0, 10, 4),        // floating meadows
    R(BI_FLOODED_FOREST, DK_SCATTER, DW_ANY, 0.30f, B_PAMPAS, 0, 6, 4),               // canarana grass
    R(BI_FLOODED_FOREST, DK_PATCH, DW_ANY, 0.15f, B_SILT, 0, 4, 0),
    R(BI_FLOODED_FOREST, DK_SNAG, DW_WET, 0.05f, B_JUNGLE_LOG, 0, 4, 0),              // drowned trunks
    R(BI_FLOODED_FOREST, DK_LOG, DW_DRY, 0.04f, B_JUNGLE_LOG, 0, 6, 0),               // debris rafts
    R(BI_FLOODED_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 4, 3),
    R(BI_TROPICAL_SWAMP, DK_MOUND, DW_WET, 0.25f, B_PEAT, B_MOSS, 3, 1),              // hummocks
    R(BI_TROPICAL_SWAMP, DK_PATCH, DW_ANY, 0.20f, B_PEAT, 0, 4, 0),
    R(BI_TROPICAL_SWAMP, DK_SCATTER, DW_DRY, 0.30f, B_PALM_SAPLING, 0, 5, 3),         // pandanus thickets
    R(BI_TROPICAL_SWAMP, DK_SCATTER, DW_DRY, 0.12f, B_PITCHER_PLANT, 0, 3, 3),
    R(BI_TROPICAL_SWAMP, DK_SCATTER, DW_DRY, 0.08f, B_SUNDEW, 0, 2, 3),
    R(BI_TROPICAL_SWAMP, DK_SPIRE, DW_ANY, 0.20f, B_JUNGLE_LOG, 0, 1, 1),             // root tangles
    R(BI_TROPICAL_SWAMP, DK_LOG, DW_ANY, 0.06f, B_MOSSY_LOG, 0, 6, 0),                // half-sunk trees
    R(BI_TROPICAL_SWAMP, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 4, 3),
    R(BI_MONSOON_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_BAMBOO, 0, 8, 3),               // bamboo clumps on slopes
    R(BI_MONSOON_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_DRY_GRASS, 0, 6, 4),            // dry leaf litter
    R(BI_MONSOON_FOREST, DK_SPIRE, DW_DRY, 0.06f, B_ANT_MOUND, 0, 2, 4),              // termite mounds 2-4 tall
    R(BI_MONSOON_FOREST, DK_BOULDER, DW_DRY, 0.04f, B_SANDSTONE, 0, 1, 2),
    R(BI_MONSOON_FOREST, DK_HOLES, DW_DRY, 0.02f, 0, B_WATER, 2, 2),                  // rock pools
    R(BI_MONSOON_FOREST, DK_SNAG, DW_DRY, 0.01f, B_CHARRED_LOG, 0, 3, 0),             // fire scars
    R(BI_MONSOON_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_FERN, 0, 3, 3),
    R(BI_MONSOON_FOREST, DK_SCATTER, DW_DRY, 0.06f, B_TEAK_SAPLING, 0, 2, 3),
    R(BI_TROPICAL_DRY_FOREST, DK_SPIRE, DW_DRY, 0.10f, B_CACTUS, 0, 4, 8),            // organ pipe cacti
    R(BI_TROPICAL_DRY_FOREST, DK_SCATTER, DW_DRY, 0.30f, B_DRY_GRASS, 0, 6, 4),
    R(BI_TROPICAL_DRY_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_THORNBUSH, 0, 4, 3),
    R(BI_TROPICAL_DRY_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_SUCCULENT, 0, 2, 3),
    R(BI_TROPICAL_DRY_FOREST, DK_PATCH, DW_DRY, 0.06f, B_LIMESTONE, 0, 3, 0),          // bare rock
    R(BI_TROPICAL_DRY_FOREST, DK_BOULDER, DW_DRY, 0.05f, 0, 0, 1, 2),
    R(BI_TROPICAL_DRY_FOREST, DK_SCATTER, DW_DRY, 0.06f, B_HIBISCUS, 0, 2, 3),
    R(BI_SAVANNA, DK_SCATTER, DW_DRY, 0.80f, B_TALLGRASS, 0, 18, 5),                  // grass sea
    R(BI_SAVANNA, DK_SPIRE, DW_DRY, 0.05f, B_ANT_MOUND, 0, 2, 5),                     // termite mounds 2-5
    R(BI_SAVANNA, DK_TOR, DW_DRY, 0.003f, B_GRANITE, 0, 10, 0),                       // kopjes
    R(BI_SAVANNA, DK_POOL, DW_DRY, 0.004f, B_MUDDY_WATER, B_MUD, 8, 1),               // waterholes
    R(BI_SAVANNA, DK_STONE, DW_DRY, 0.006f, B_BONES, 0, 1, 0),
    R(BI_SAVANNA, DK_SCATTER, DW_DRY, 0.08f, B_ALOE, 0, 1, 3),
    R(BI_SAVANNA, DK_SCATTER, DW_DRY, 0.06f, B_ACACIA_SAPLING, 0, 1, 3),
    R(BI_TREE_SAVANNA, DK_SCATTER, DW_DRY, 0.60f, B_TALLGRASS, 0, 12, 4),
    R(BI_TREE_SAVANNA, DK_SPIRE, DW_DRY, 0.05f, B_ANT_MOUND, 0, 2, 4),
    R(BI_TREE_SAVANNA, DK_PATCH, DW_DRY, 0.06f, B_LATERITE, 0, 3, 0),                 // ironstone gravel
    R(BI_TREE_SAVANNA, DK_SCATTER, DW_DRY, 0.12f, B_ALOE, 0, 2, 3),
    R(BI_TREE_SAVANNA, DK_SCATTER, DW_DRY, 0.10f, B_TIGER_LILY, 0, 2, 3),
    R(BI_TREE_SAVANNA, DK_LOG, DW_DRY, 0.015f, B_ACACIA_LOG, 0, 6, 0),               // elephant-pushed trees
    R(BI_TREE_SAVANNA, DK_SCATTER, DW_DRY, 0.06f, B_FALLEN_STICKS, 0, 2, 3),
    R(BI_BAOBAB_SAVANNA, DK_SCATTER, DW_DRY, 0.50f, B_DRY_GRASS, 0, 10, 4),
    R(BI_BAOBAB_SAVANNA, DK_SPIRE, DW_DRY, 0.004f, B_BAOBAB_LOG, 0, 6, 10),          // lone giant trunks
    R(BI_BAOBAB_SAVANNA, DK_SPIRE, DW_DRY, 0.04f, B_ANT_MOUND, 0, 2, 4),
    R(BI_BAOBAB_SAVANNA, DK_PATCH, DW_DRY, 0.05f, B_CALCITE, 0, 3, 0),                // calcrete
    R(BI_BAOBAB_SAVANNA, DK_SCATTER, DW_DRY, 0.15f, B_THORNBUSH, 0, 3, 3),            // commiphora
    R(BI_BAOBAB_SAVANNA, DK_BOULDER, DW_DRY, 0.02f, B_GRANITE, 0, 1, 3),
    R(BI_BAOBAB_SAVANNA, DK_SLOT, DW_DRY, 0.006f, B_SAND, 0, 2, 16),                  // sandy dry riverbeds
    R(BI_TERMITE_PLAINS, DK_SPIRE, DW_DRY, 0.45f, B_ANT_MOUND, 0, 2, 6),              // spires
    R(BI_TERMITE_PLAINS, DK_RIDGE, DW_DRY, 0.10f, B_ANT_MOUND, 0, 3, 4),              // slab mounds in rows
    R(BI_TERMITE_PLAINS, DK_MOUND, DW_DRY, 0.15f, B_CLAY, B_GRASS, 2, 1),             // eroded old mounds
    R(BI_TERMITE_PLAINS, DK_PATCH, DW_DRY, 0.20f, B_LATERITE, 0, 3, 0),
    R(BI_TERMITE_PLAINS, DK_SCATTER, DW_DRY, 0.50f, B_DRY_GRASS, 0, 10, 4),
    R(BI_TERMITE_PLAINS, DK_POOL, DW_DRY, 0.02f, B_MUDDY_WATER, 0, 3, 1),
    R(BI_TROPICAL_GRASSLAND, DK_SCATTER, DW_DRY, 0.85f, B_TALLGRASS, 0, 20, 5),
    R(BI_TROPICAL_GRASSLAND, DK_SCATTER, DW_DRY, 0.30f, B_PAMPAS, 0, 6, 4),           // seed heads
    R(BI_TROPICAL_GRASSLAND, DK_PATCH, DW_DRY, 0.006f, B_ASH, 0, 10, 0),              // burnt plains
    R(BI_TROPICAL_GRASSLAND, DK_PATCH, DW_DRY, 0.03f, B_LATERITE, 0, 3, 0),           // hardpan
    R(BI_TROPICAL_GRASSLAND, DK_SPIRE, DW_DRY, 0.015f, B_ANT_MOUND, 0, 2, 3),
    R(BI_TROPICAL_GRASSLAND, DK_POOL, DW_DRY, 0.003f, B_WATER, B_REEDS, 6, 1),
    R(BI_FLOODED_GRASSLAND, DK_SCATTER, DW_ANY, 0.70f, B_REEDS, 0, 14, 4),
    R(BI_FLOODED_GRASSLAND, DK_SCATTER, DW_SURFACE, 0.40f, B_LOTUS, 0, 8, 4),         // water hyacinth
    R(BI_FLOODED_GRASSLAND, DK_SCATTER, DW_WET, 0.30f, B_LILY_PAD, 0, 6, 4),
    R(BI_FLOODED_GRASSLAND, DK_SCATTER, DW_ANY, 0.30f, B_PAPYRUS, 0, 6, 4),
    R(BI_FLOODED_GRASSLAND, DK_SCATTER, DW_DRY, 0.30f, B_TALLGRASS, 0, 8, 4),
    R(BI_FLOODED_GRASSLAND, DK_HOLES, DW_DRY, 0.03f, B_MUD, B_MUDDY_WATER, 2, 1),     // mud wallows
    R(BI_FLOODED_GRASSLAND, DK_STONE, DW_DRY, 0.01f, B_BIRD_NEST, 0, 1, 0),           // jabiru nests
    R(BI_PALM_GROVE, DK_SCATTER, DW_DRY, 0.40f, B_COCONUT_SAPLING, 0, 4, 3),          // sprouting nuts
    R(BI_PALM_GROVE, DK_SCATTER, DW_DRY, 0.30f, B_FALLEN_STICKS, 0, 4, 3),            // frond piles
    R(BI_PALM_GROVE, DK_PATCH, DW_DRY, 0.20f, B_SAND, 0, 4, 0),
    R(BI_PALM_GROVE, DK_BURROW, DW_DRY, 0.10f, B_SAND, 0, 3, 0),                      // crab burrows
    R(BI_PALM_GROVE, DK_SCATTER, DW_DRY, 0.15f, B_SANDY_GRASS, 0, 6, 4),
    R(BI_PALM_GROVE, DK_SCATTER, DW_DRY, 0.06f, B_HIBISCUS, 0, 2, 3),
    R(BI_TROPICAL_COAST, DK_SCATTER, DW_DRY, 0.30f, B_SHELLS, 0, 6, 4),               // cowries, conches
    R(BI_TROPICAL_COAST, DK_SCATTER, DW_DRY, 0.20f, B_DRIFTWOOD, 0, 4, 3),
    R(BI_TROPICAL_COAST, DK_SCATTER, DW_DRY, 0.20f, B_COCONUT_SAPLING, 0, 3, 3),
    R(BI_TROPICAL_COAST, DK_SCATTER, DW_DRY, 0.30f, B_SHRUB, 0, 6, 4),                // scaevola and sea grape hedge
    R(BI_TROPICAL_COAST, DK_SCATTER, DW_DRY, 0.15f, B_SEA_LETTUCE, 0, 4, 3),          // beached seaweed
    R(BI_TROPICAL_COAST, DK_PATCH, DW_DRY, 0.04f, B_BASALT, 0, 3, 0),                 // black rocky points
    R(BI_TROPICAL_COAST, DK_POOL, DW_DRY, 0.02f, B_SALT_WATER, B_SHELLS, 2, 1),       // tide pools
    R(BI_CORAL_ATOLL, DK_PATCH, DW_ANY, 0.30f, B_CORAL_RED, 0, 3, 0),                 // coral rubble
    R(BI_CORAL_ATOLL, DK_PATCH, DW_DRY, 0.10f, B_LIMESTONE, 0, 3, 0),                 // beachrock ledges
    R(BI_CORAL_ATOLL, DK_PATCH, DW_DRY, 0.05f, B_CALCITE, 0, 4, 0),                   // guano-white ground
    R(BI_CORAL_ATOLL, DK_SCATTER, DW_DRY, 0.30f, B_COCONUT_SAPLING, 0, 4, 3),
    R(BI_CORAL_ATOLL, DK_SCATTER, DW_DRY, 0.20f, B_SHELLS, 0, 5, 3),
    R(BI_CORAL_ATOLL, DK_STONE, DW_DRY, 0.06f, B_BIRD_NEST, 0, 1, 0),
    R(BI_CORAL_ATOLL, DK_SCATTER, DW_WET, 0.50f, B_SEAGRASS_BED, 0, 8, 4),            // lagoon seagrass
    R(BI_CORAL_ATOLL, DK_SCATTER, DW_WET, 0.40f, B_BRANCH_CORAL, 0, 5, 4),
    R(BI_CORAL_ATOLL, DK_BUMPS, DW_WET, 0.20f, B_BRAIN_CORAL, 0, 3, 3),
    R(BI_CORAL_REEF, DK_SCATTER, DW_WET, 0.70f, B_BRANCH_CORAL, 0, 8, 4),             // elkhorn crest
    R(BI_CORAL_REEF, DK_SCATTER, DW_WET, 0.50f, B_FAN_CORAL, 0, 6, 4),                // gorgonians
    R(BI_CORAL_REEF, DK_SCATTER, DW_WET, 0.40f, B_SOFT_CORAL, 0, 6, 4),
    R(BI_CORAL_REEF, DK_BUMPS, DW_WET, 0.40f, B_BRAIN_CORAL, 0, 4, 4),
    R(BI_CORAL_REEF, DK_BUMPS, DW_WET, 0.30f, B_TABLE_CORAL, 0, 3, 4),
    R(BI_CORAL_REEF, DK_BUMPS, DW_WET, 0.20f, B_BARREL_SPONGE, 0, 2, 3),
    R(BI_CORAL_REEF, DK_SCATTER, DW_WET, 0.25f, B_TUBE_SPONGE, 0, 3, 3),
    R(BI_CORAL_REEF, DK_PATCH, DW_WET, 0.20f, B_CORAL_YELLOW, 0, 3, 0),               // encrusting coral
    R(BI_CORAL_REEF, DK_RIDGE, DW_WET, 0.20f, B_CORAL_RED, 0, 12, 2),                 // spurs between sand grooves
    R(BI_CORAL_REEF, DK_SCATTER, DW_WET, 0.10f, B_GIANT_CLAM, 0, 2, 3),
    R(BI_CORAL_REEF, DK_SCATTER, DW_WET, 0.10f, B_ANEMONE, 0, 2, 3),
    R(BI_VOLCANIC_JUNGLE, DK_SCATTER, DW_DRY, 0.60f, B_FERN, 0, 10, 4),
    R(BI_VOLCANIC_JUNGLE, DK_SCATTER, DW_DRY, 0.25f, B_TREE_FERN_SAPLING, 0, 4, 3),
    R(BI_VOLCANIC_JUNGLE, DK_PATCH, DW_DRY, 0.02f, B_PAHOEHOE, 0, 10, 0),             // young lava strips
    R(BI_VOLCANIC_JUNGLE, DK_PATCH, DW_DRY, 0.02f, B_AA, 0, 8, 0),
    R(BI_VOLCANIC_JUNGLE, DK_PATCH, DW_DRY, 0.08f, B_BASALT, 0, 3, 0),
    R(BI_VOLCANIC_JUNGLE, DK_PATCH, DW_DRY, 0.03f, B_SULFUR, 0, 2, 0),                // sulfur crusts at vents
    R(BI_VOLCANIC_JUNGLE, DK_POOL, DW_DRY, 0.008f, B_HOT_WATER, B_SULFUR, 3, 1),      // hot springs
    R(BI_VOLCANIC_JUNGLE, DK_SCATTER, DW_DRY, 0.10f, B_PUMICE, 0, 3, 3),
    R(BI_VOLCANIC_JUNGLE, DK_SCATTER, DW_DRY, 0.10f, B_ORCHID, 0, 2, 3),
    R(BI_VOLCANIC_JUNGLE, DK_STONE, DW_DRY, 0.01f, B_OBSIDIAN, 0, 1, 0),
    R(BI_TEPUI, DK_SPIRE, DW_DRY, 0.06f, B_QUARTZITE, 0, 3, 10),                      // rock towers and labyrinths
    R(BI_TEPUI, DK_TABLE, DW_DRY, 0.10f, B_QUARTZITE, B_SANDSTONE, 4, 0),             // mushroom rocks
    R(BI_TEPUI, DK_HOLES, DW_DRY, 0.10f, B_PEAT, B_MUDDY_WATER, 2, 2),                // black pools
    R(BI_TEPUI, DK_PATCH, DW_DRY, 0.30f, B_QUARTZITE, 0, 4, 0),                       // bare rock
    R(BI_TEPUI, DK_PATCH, DW_DRY, 0.10f, B_PEAT, 0, 3, 0),
    R(BI_TEPUI, DK_STONE, DW_DRY, 0.03f, B_CLEAR_QUARTZ, 0, 1, 0),                    // quartz pockets
    R(BI_TEPUI, DK_SCATTER, DW_DRY, 0.20f, B_PITCHER_PLANT, 0, 3, 3),                 // Heliamphora
    R(BI_TEPUI, DK_SCATTER, DW_DRY, 0.15f, B_SUNDEW, 0, 3, 3),
    R(BI_TEPUI, DK_SCATTER, DW_DRY, 0.15f, B_ORCHID, 0, 2, 3),
    R(BI_TEPUI, DK_SCATTER, DW_DRY, 0.15f, B_CUSHION_PLANT, 0, 3, 3),
    R(BI_TROPICAL_HIGHLAND, DK_SCATTER, DW_DRY, 0.40f, B_TUSSOCK, 0, 8, 4),
    R(BI_TROPICAL_HIGHLAND, DK_BOULDER, DW_DRY, 0.06f, B_BASALT, 0, 1, 2),
    R(BI_TROPICAL_HIGHLAND, DK_BURROW, DW_DRY, 0.06f, B_DIRT, 0, 3, 0),               // mole-rat mounds
    R(BI_TROPICAL_HIGHLAND, DK_RIDGE, DW_DRY, 0.02f, B_COBBLE, 0, 14, 1),             // stone walls
    R(BI_TROPICAL_HIGHLAND, DK_SCATTER, DW_DRY, 0.03f, B_GIANT_ROSETTE, 0, 2, 3),     // giant lobelias
    R(BI_TROPICAL_HIGHLAND, DK_SCATTER, DW_DRY, 0.12f, B_CLOVER, 0, 4, 3),
    R(BI_TROPICAL_HIGHLAND, DK_SCATTER, DW_DRY, 0.10f, B_DAISY, 0, 3, 3),
    R(BI_PARAMO, DK_SCATTER, DW_DRY, 0.60f, B_GIANT_ROSETTE, 0, 8, 3),                // frailejones every 3-10
    R(BI_PARAMO, DK_SCATTER, DW_DRY, 0.50f, B_TUSSOCK, 0, 10, 4),
    R(BI_PARAMO, DK_BUMPS, DW_DRY, 0.20f, B_CUSHION_PLANT, 0, 6, 3),                  // cushion bogs
    R(BI_PARAMO, DK_PATCH, DW_DRY, 0.15f, B_PEAT, 0, 5, 0),
    R(BI_PARAMO, DK_POOL, DW_DRY, 0.01f, B_WATER, B_SEDGE, 5, 2),                     // tarns
    R(BI_PARAMO, DK_BOULDER, DW_DRY, 0.03f, B_GRANITE, B_LICHEN, 1, 2),               // erratics
    R(BI_PARAMO, DK_PATCH, DW_DRY, 0.05f, B_SCREE, 0, 3, 0),
    R(BI_PARAMO, DK_SCATTER, DW_DRY, 0.10f, B_GENTIAN, 0, 2, 3),
    R(BI_BAMBOO_HIGHLAND, DK_SCATTER, DW_DRY, 0.95f, B_BAMBOO, 0, 22, 5),             // culms every 1-2 blocks
    R(BI_BAMBOO_HIGHLAND, DK_SCATTER, DW_DRY, 0.30f, B_BAMBOO_SHOOTS, 0, 5, 3),
    R(BI_BAMBOO_HIGHLAND, DK_PILE, DW_DRY, 0.04f, B_FALLEN_STICKS, 0, 5, 0),          // fallen culms
    R(BI_BAMBOO_HIGHLAND, DK_BOULDER, DW_DRY, 0.04f, 0, B_MOSS, 1, 2),
    R(BI_BAMBOO_HIGHLAND, DK_LOG, DW_DRY, 0.03f, B_MOSSY_LOG, 0, 5, 0),
    R(BI_BAMBOO_HIGHLAND, DK_SCATTER, DW_DRY, 0.08f, B_RHODODENDRON, 0, 3, 3),
    R(BI_BAMBOO_HIGHLAND, DK_SCATTER, DW_DRY, 0.004f, B_DEAD_BUSH, 0, 10, 5),         // stands that flowered and died
    R(BI_JUNGLE_RIVER, DK_PATCH, DW_ANY, 0.20f, B_CLAY, 0, 4, 0),                     // red clay banks
    R(BI_JUNGLE_RIVER, DK_PATCH, DW_ANY, 0.10f, B_SAND, 0, 5, 0),                     // sandbars
    R(BI_JUNGLE_RIVER, DK_SNAG, DW_WET, 0.03f, B_JUNGLE_LOG, 0, 3, 0),                // snags every 30-50
    R(BI_JUNGLE_RIVER, DK_LOG, DW_DRY, 0.05f, B_JUNGLE_LOG, 0, 6, 0),
    R(BI_JUNGLE_RIVER, DK_SCATTER, DW_ANY, 0.30f, B_REEDS, 0, 6, 4),
    R(BI_JUNGLE_RIVER, DK_SCATTER, DW_DRY, 0.40f, B_FERN, 0, 6, 4),
    R(BI_JUNGLE_RIVER, DK_SCATTER, DW_DRY, 0.20f, B_BIRD_OF_PARADISE, 0, 3, 3),
    R(BI_JUNGLE_RIVER, DK_HANG, DW_DRY, 0.20f, B_HANGING_ROOTS, 0, 0, 0),             // roots in cutbanks
    R(BI_WATERFALL_GORGE, DK_BOULDER, DW_ANY, 0.15f, 0, B_MOSS, 1, 2),                // mossy boulders
    R(BI_WATERFALL_GORGE, DK_HANG, DW_DRY, 0.40f, B_HANGING_MOSS, 0, 0, 0),           // moss curtains
    R(BI_WATERFALL_GORGE, DK_PATCH, DW_DRY, 0.10f, B_GRAVEL, 0, 3, 0),                // pebble beaches
    R(BI_WATERFALL_GORGE, DK_HOLES, DW_DRY, 0.04f, 0, B_WATER, 2, 2),                 // potholes
    R(BI_WATERFALL_GORGE, DK_SCATTER, DW_DRY, 0.40f, B_FERN, 0, 6, 4),
    R(BI_WATERFALL_GORGE, DK_BUMPS, DW_DRY, 0.20f, B_MOSS, 0, 4, 3),
    R(BI_WATERFALL_GORGE, DK_LOG, DW_ANY, 0.03f, B_MOSSY_LOG, 0, 5, 0),               // jammed logs
    R(BI_CENOTE_JUNGLE, DK_PATCH, DW_DRY, 0.25f, B_LIMESTONE, 0, 4, 0),               // white limestone
    R(BI_CENOTE_JUNGLE, DK_BOULDER, DW_DRY, 0.08f, B_LIMESTONE, 0, 1, 2),
    R(BI_CENOTE_JUNGLE, DK_HOLES, DW_DRY, 0.04f, B_LIMESTONE, 0, 2, 3),               // small dry sinkholes
    R(BI_CENOTE_JUNGLE, DK_HANG, DW_DRY, 0.40f, B_HANGING_ROOTS, 0, 0, 0),            // roots down into cenotes
    R(BI_CENOTE_JUNGLE, DK_SCATTER, DW_DRY, 0.40f, B_FERN, 0, 6, 4),
    R(BI_CENOTE_JUNGLE, DK_SCATTER, DW_DRY, 0.15f, B_JUNGLE_SAPLING, 0, 3, 3),
    R(BI_CENOTE_JUNGLE, DK_STONE, DW_DRY, 0.008f, B_COBBLE, 0, 2, 0),                 // carved stones
    R(BI_KARST_JUNGLE, DK_PATCH, DW_DRY, 0.40f, B_LIMESTONE, 0, 4, 0),                // fluted gray limestone
    R(BI_KARST_JUNGLE, DK_SPIRE, DW_DRY, 0.25f, B_LIMESTONE, 0, 2, 6),                // knife-edged pinnacles
    R(BI_KARST_JUNGLE, DK_HOLES, DW_DRY, 0.06f, B_CLAY, 0, 2, 3),                     // pits with red clay
    R(BI_KARST_JUNGLE, DK_HANG, DW_DRY, 0.30f, B_HANGING_ROOTS, 0, 0, 0),             // roots over boulders
    R(BI_KARST_JUNGLE, DK_SCATTER, DW_DRY, 0.40f, B_FERN, 0, 6, 4),
    R(BI_KARST_JUNGLE, DK_SCATTER, DW_DRY, 0.10f, B_ORCHID, 0, 2, 3),
    R(BI_KARST_JUNGLE, DK_PILE, DW_DRY, 0.02f, B_LIMESTONE, 0, 4, 0),                 // collapse rubble
    R(BI_KERANGAS, DK_PATCH, DW_DRY, 0.40f, B_SILICA_SAND, 0, 4, 0),                  // bleached white sand
    R(BI_KERANGAS, DK_SCATTER, DW_DRY, 0.30f, B_PITCHER_PLANT, 0, 5, 3),
    R(BI_KERANGAS, DK_SCATTER, DW_DRY, 0.20f, B_SUNDEW, 0, 3, 3),
    R(BI_KERANGAS, DK_SCATTER, DW_DRY, 0.30f, B_HEATHER, 0, 6, 4),                    // heathy shrubs
    R(BI_KERANGAS, DK_SCATTER, DW_DRY, 0.15f, B_ORCHID, 0, 2, 3),
    R(BI_KERANGAS, DK_HOLES, DW_DRY, 0.03f, B_PEAT, B_MUDDY_WATER, 2, 1),             // black pools
    R(BI_MANGROVE_DELTA, DK_SPIRE, DW_ANY, 0.50f, B_MANGROVE_LOG, 0, 1, 1),           // pneumatophores
    R(BI_MANGROVE_DELTA, DK_PATCH, DW_ANY, 0.30f, B_MUD, 0, 5, 0),
    R(BI_MANGROVE_DELTA, DK_SCATTER, DW_ANY, 0.25f, B_MANGROVE_SAPLING, 0, 4, 3),
    R(BI_MANGROVE_DELTA, DK_BURROW, DW_DRY, 0.10f, B_MUD, 0, 3, 0),                   // crab-riddled banks
    R(BI_MANGROVE_DELTA, DK_PILE, DW_DRY, 0.005f, B_SHELLS, 0, 6, 0),                 // shell middens
    R(BI_MANGROVE_DELTA, DK_SNAG, DW_WET, 0.02f, B_PLANKS, 0, 2, 0),                  // fish-trap stakes
    R(BI_MANGROVE_DELTA, DK_LOG, DW_ANY, 0.03f, B_MANGROVE_LOG, 0, 5, 0),
    R(BI_TROPICAL_LAGOON, DK_SCATTER, DW_WET, 0.70f, B_SEAGRASS_BED, 0, 12, 4),
    R(BI_TROPICAL_LAGOON, DK_PATCH, DW_WET, 0.10f, B_CORAL_RED, 0, 3, 0),             // rubble ridges
    R(BI_TROPICAL_LAGOON, DK_SCATTER, DW_WET, 0.20f, B_BRANCH_CORAL, 0, 3, 3),        // patch reefs
    R(BI_TROPICAL_LAGOON, DK_SCATTER, DW_WET, 0.10f, B_STARFISH, 0, 2, 3),
    R(BI_TROPICAL_LAGOON, DK_SCATTER, DW_WET, 0.08f, B_GIANT_CLAM, 0, 1, 3),
    R(BI_TROPICAL_LAGOON, DK_SCATTER, DW_DRY, 0.20f, B_SHELLS, 0, 4, 3),              // conches
    R(BI_TROPICAL_LAGOON, DK_PATCH, DW_DRY, 0.10f, B_LIMESTONE, 0, 3, 0),             // beachrock slabs
    R(BI_TROPICAL_LAGOON, DK_RIDGE, DW_WET, 0.01f, B_CORAL_RED, 0, 8, 1),             // fish weirs of coral stones
    R(BI_BLUE_HOLE_SEA, DK_SCATTER, DW_WET, 0.40f, B_SEAGRASS_BED, 0, 8, 4),
    R(BI_BLUE_HOLE_SEA, DK_SCATTER, DW_WET, 0.30f, B_BRANCH_CORAL, 0, 5, 4),
    R(BI_BLUE_HOLE_SEA, DK_BUMPS, DW_WET, 0.20f, B_BRAIN_CORAL, 0, 3, 3),
    R(BI_BLUE_HOLE_SEA, DK_PATCH, DW_WET, 0.15f, B_LIMESTONE, 0, 3, 0),
    R(BI_BLUE_HOLE_SEA, DK_SCATTER, DW_WET, 0.15f, B_FAN_CORAL, 0, 3, 3),
    R(BI_BLUE_HOLE_SEA, DK_STONE, DW_WET, 0.005f, B_BONES, 0, 1, 0),
    R(BI_SPICE_FOREST, DK_SCATTER, DW_DRY, 0.50f, B_FERN, 0, 8, 4),                   // ferns and aroids
    R(BI_SPICE_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_CACAO, 0, 3, 3),
    R(BI_SPICE_FOREST, DK_SCATTER, DW_DRY, 0.20f, B_COFFEE_BUSH, 0, 3, 3),
    R(BI_SPICE_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_GIANT_ROSETTE, 0, 2, 3),          // cardamom and ginger clumps
    R(BI_SPICE_FOREST, DK_SCATTER, DW_DRY, 0.15f, B_TIGER_LILY, 0, 2, 3),
    R(BI_SPICE_FOREST, DK_BOULDER, DW_DRY, 0.04f, 0, B_MOSS, 1, 2),
    R(BI_SPICE_FOREST, DK_RIDGE, DW_DRY, 0.006f, B_COBBLE, 0, 12, 1),                 // old plantation walls
    R(BI_SPICE_FOREST, DK_STONE, DW_DRY, 0.008f, B_RACK, 0, 1, 0),                    // drying racks
    // ---------------- dry ----------------
    R(BI_DESERT, DK_STONE, DW_DRY, 0.006f, B_BONES, 0, 1, 0),                         // bleached bones
    R(BI_DESERT, DK_TABLE, DW_DRY, 0.008f, B_SANDSTONE, B_RED_SANDSTONE, 3, 0),       // rock pedestals
    R(BI_DESERT, DK_PATCH, DW_DRY, 0.05f, B_GRAVEL, 0, 4, 0),                         // desert pavement
    R(BI_DESERT, DK_PATCH, DW_DRY, 0.03f, B_CALCITE, 0, 3, 0),                        // caliche crust
    R(BI_DESERT, DK_SCATTER, DW_DRY, 0.06f, B_DEAD_BUSH, 0, 2, 4),
    R(BI_DESERT, DK_SCATTER, DW_DRY, 0.04f, B_CACTUS, 0, 1, 4),
    R(BI_DESERT, DK_BOULDER, DW_DRY, 0.01f, B_SANDSTONE, 0, 1, 2),                    // wind-carved rocks
    R(BI_DESERT, DK_RING, DW_DRY, 0.0008f, B_COBBLE, 0, 1, 0),                        // abandoned wells
    R(BI_DUNE_SEA, DK_PATCH, DW_DRY, 0.02f, B_GRAVEL, 0, 6, 0),                       // gravel pans between dunes
    R(BI_DUNE_SEA, DK_PATCH, DW_DRY, 0.01f, B_CLAY, 0, 6, 0),                         // clay pans
    R(BI_DUNE_SEA, DK_STONE, DW_DRY, 0.003f, B_BONES, 0, 1, 0),
    R(BI_DUNE_SEA, DK_SCATTER, DW_DRY, 0.02f, B_DEAD_BUSH, 0, 1, 3),
    R(BI_DUNE_SEA, DK_STONE, DW_DRY, 0.001f, B_FULGURITE, 0, 1, 0),
    R(BI_HAMADA, DK_PATCH, DW_DRY, 0.50f, B_SANDSTONE, 0, 5, 0),                      // dark varnished slabs
    R(BI_HAMADA, DK_PATCH, DW_DRY, 0.30f, B_LIMESTONE, 0, 4, 0),
    R(BI_HAMADA, DK_PILE, DW_DRY, 0.20f, B_LOOSE_STONES, 0, 6, 0),                    // shattered blocks
    R(BI_HAMADA, DK_BOULDER, DW_DRY, 0.06f, 0, 0, 1, 1),
    R(BI_HAMADA, DK_TABLE, DW_DRY, 0.01f, B_SANDSTONE, B_LIMESTONE, 3, 0),            // pedestal rocks
    R(BI_HAMADA, DK_CAIRN, DW_DRY, 0.004f, B_COBBLE, 0, 3, 0),
    R(BI_HAMADA, DK_STONE, DW_DRY, 0.004f, B_FOSSIL, 0, 1, 0),                        // fossil shells
    R(BI_REG, DK_PATCH, DW_DRY, 0.60f, B_GRAVEL, 0, 6, 0),                            // desert pavement
    R(BI_REG, DK_SCATTER, DW_DRY, 0.20f, B_LOOSE_STONES, 0, 6, 4),                    // cobbles
    R(BI_REG, DK_RIDGE, DW_DRY, 0.01f, 0, 0, 20, 1),                                  // low bedrock ridges
    R(BI_REG, DK_STONE, DW_DRY, 0.001f, B_MAGNETITE, 0, 1, 0),                        // meteorites
    R(BI_REG, DK_STONE, DW_DRY, 0.003f, B_FLINT_PEBBLES, 0, 1, 0),                    // stone tools
    R(BI_CACTUS_DESERT, DK_SPIRE, DW_DRY, 0.25f, B_CACTUS, 0, 4, 8),                  // saguaros every 10-30
    R(BI_CACTUS_DESERT, DK_SCATTER, DW_DRY, 0.30f, B_CACTUS, 0, 6, 4),                // cholla patches
    R(BI_CACTUS_DESERT, DK_SCATTER, DW_DRY, 0.30f, B_CREOSOTE, 0, 5, 4),
    R(BI_CACTUS_DESERT, DK_SCATTER, DW_DRY, 0.15f, B_DESERT_MARIGOLD, 0, 6, 4),       // spring bloom
    R(BI_CACTUS_DESERT, DK_SCATTER, DW_DRY, 0.10f, B_CALIFORNIA_POPPY, 0, 4, 4),
    R(BI_CACTUS_DESERT, DK_PILE, DW_DRY, 0.03f, B_FALLEN_STICKS, 0, 4, 0),            // packrat nests, saguaro ribs
    R(BI_CACTUS_DESERT, DK_PATCH, DW_DRY, 0.03f, B_CALCITE, 0, 3, 0),
    R(BI_CACTUS_DESERT, DK_BOULDER, DW_DRY, 0.03f, B_GRANITE, 0, 1, 2),
    R(BI_JOSHUA_SCRUB, DK_TOR, DW_DRY, 0.02f, B_GRANITE, 0, 6, 0),                    // boulder piles
    R(BI_JOSHUA_SCRUB, DK_BOULDER, DW_DRY, 0.06f, B_GRANITE, 0, 1, 3),
    R(BI_JOSHUA_SCRUB, DK_SCATTER, DW_DRY, 0.15f, B_JOSHUA_SAPLING, 0, 2, 4),         // young spikes
    R(BI_JOSHUA_SCRUB, DK_SCATTER, DW_DRY, 0.30f, B_CREOSOTE, 0, 4, 4),
    R(BI_JOSHUA_SCRUB, DK_SCATTER, DW_DRY, 0.20f, B_BUNCHGRASS, 0, 4, 3),
    R(BI_JOSHUA_SCRUB, DK_LOG, DW_DRY, 0.01f, B_JOSHUA_LOG, 0, 3, 0),                 // fallen branches
    R(BI_JOSHUA_SCRUB, DK_PATCH, DW_DRY, 0.05f, B_GRAVEL, 0, 3, 0),                   // decomposed granite
    R(BI_JOSHUA_SCRUB, DK_BURROW, DW_DRY, 0.03f, B_SAND, 0, 2, 0),
    R(BI_SAGEBRUSH, DK_SCATTER, DW_DRY, 0.90f, B_SAGEBRUSH, 0, 18, 5),                // shrubs 1-3 apart
    R(BI_SAGEBRUSH, DK_SCATTER, DW_DRY, 0.50f, B_BUNCHGRASS, 0, 10, 4),
    R(BI_SAGEBRUSH, DK_BOULDER, DW_DRY, 0.03f, B_BASALT, 0, 1, 2),
    R(BI_SAGEBRUSH, DK_PATCH, DW_DRY, 0.02f, B_DIRT, 0, 5, 0),                        // lek sites
    R(BI_SAGEBRUSH, DK_SNAG, DW_DRY, 0.008f, B_PLANKS, 0, 2, 0),                      // old fence posts
    R(BI_SAGEBRUSH, DK_SCATTER, DW_DRY, 0.08f, B_LUPINE, 0, 3, 3),
    R(BI_SAGEBRUSH, DK_POOL, DW_DRY, 0.002f, B_MUDDY_WATER, 0, 6, 1),                 // spring playa lakes
    R(BI_SALT_FLAT, DK_RIDGE, DW_DRY, 0.30f, B_SALT, 0, 5, 1),                        // polygon ridges
    R(BI_SALT_FLAT, DK_BUMPS, DW_DRY, 0.20f, B_HALITE, 0, 3, 3),                      // salt crystals
    R(BI_SALT_FLAT, DK_POOL, DW_DRY, 0.02f, B_BRINE, B_SALT, 3, 1),                   // pink brine pools
    R(BI_SALT_FLAT, DK_PATCH, DW_DRY, 0.05f, B_MUD, 0, 3, 0),
    R(BI_SALT_FLAT, DK_MOUND, DW_DRY, 0.005f, B_SALT, 0, 3, 2),                       // salt mounds
    R(BI_PLAYA, DK_RIDGE, DW_DRY, 0.30f, B_SILT, 0, 4, 1),                            // mud-crack edges
    R(BI_PLAYA, DK_PATCH, DW_DRY, 0.08f, B_SALT, 0, 3, 0),                            // salt crust in low spots
    R(BI_PLAYA, DK_PATCH, DW_DRY, 0.03f, B_BORAX, 0, 2, 0),
    R(BI_PLAYA, DK_SLOT, DW_DRY, 0.02f, B_SILT, 0, 1, 18),                            // sliding-rock trails
    R(BI_PLAYA, DK_STONE, DW_DRY, 0.02f, B_BASALT, 0, 1, 0),                          // the sliding rocks
    R(BI_SALT_LAKE, DK_SPIRE, DW_ANY, 0.10f, B_TRAVERTINE, 0, 2, 6),                  // tufa spires
    R(BI_SALT_LAKE, DK_PATCH, DW_DRY, 0.30f, B_SALT, 0, 4, 0),                        // white shores
    R(BI_SALT_LAKE, DK_PATCH, DW_DRY, 0.10f, B_MUD, 0, 3, 0),
    R(BI_SALT_LAKE, DK_STONE, DW_DRY, 0.02f, B_BIRD_NEST, 0, 1, 0),                   // bird colonies
    R(BI_SALT_LAKE, DK_STONE, DW_DRY, 0.005f, B_BONES, 0, 1, 0),
    R(BI_SALT_LAKE, DK_SCATTER, DW_DRY, 0.10f, B_SALTBUSH, 0, 3, 3),
    R(BI_OASIS, DK_SCATTER, DW_DRY, 0.40f, B_LUSH_GRASS, 0, 8, 4),
    R(BI_OASIS, DK_SCATTER, DW_ANY, 0.40f, B_REEDS, 0, 6, 4),
    R(BI_OASIS, DK_SCATTER, DW_ANY, 0.20f, B_PAPYRUS, 0, 4, 3),
    R(BI_OASIS, DK_SCATTER, DW_DRY, 0.15f, B_PALM_SAPLING, 0, 3, 3),
    R(BI_OASIS, DK_SCATTER, DW_WET, 0.20f, B_LOTUS, 0, 3, 3),
    R(BI_OASIS, DK_RING, DW_DRY, 0.004f, B_COBBLE, 0, 1, 0),                          // stone well rings
    R(BI_OASIS, DK_STONE, DW_DRY, 0.005f, B_KILN, 0, 1, 0),                           // clay jars
    R(BI_WADI, DK_PATCH, DW_DRY, 0.40f, B_GRAVEL, 0, 4, 0),                           // gravel and cobble floor
    R(BI_WADI, DK_PATCH, DW_DRY, 0.15f, B_CLAY, 0, 3, 0),                             // cracked mud
    R(BI_WADI, DK_SCATTER, DW_DRY, 0.30f, B_LOOSE_STONES, 0, 5, 4),
    R(BI_WADI, DK_SCATTER, DW_DRY, 0.15f, B_ACACIA_SAPLING, 0, 2, 3),
    R(BI_WADI, DK_SCATTER, DW_DRY, 0.15f, B_OLEANDER, 0, 2, 3),                       // tamarisk, oleander
    R(BI_WADI, DK_PILE, DW_DRY, 0.03f, B_FALLEN_STICKS, 0, 5, 0),                     // flood debris lines
    R(BI_WADI, DK_CAIRN, DW_DRY, 0.004f, B_COBBLE, 0, 2, 0),
    R(BI_DESERT_BADLANDS, DK_SPIRE, DW_DRY, 0.06f, B_RED_SANDSTONE, 0, 4, 12),        // hoodoos
    R(BI_DESERT_BADLANDS, DK_TABLE, DW_DRY, 0.03f, B_SANDSTONE, B_CLAY, 3, 0),        // pedestal rocks
    R(BI_DESERT_BADLANDS, DK_PATCH, DW_DRY, 0.06f, B_LATERITE, 0, 2, 0),              // rust-red iron stain
    R(BI_DESERT_BADLANDS, DK_PATCH, DW_DRY, 0.02f, B_MALACHITE, 0, 1, 0),             // green copper stain
    R(BI_DESERT_BADLANDS, DK_SLOT, DW_DRY, 0.02f, B_SAND, 0, 4, 14),                  // gullies
    R(BI_DESERT_BADLANDS, DK_BOULDER, DW_DRY, 0.03f, B_SANDSTONE, 0, 1, 2),           // fallen caprock
    R(BI_YARDANG_FIELD, DK_RIDGE, DW_DRY, 0.15f, B_SILT, 0, 18, 4),                   // streamlined ridges
    R(BI_YARDANG_FIELD, DK_RIDGE, DW_DRY, 0.05f, B_GYPSUM, 0, 12, 2),
    R(BI_YARDANG_FIELD, DK_PATCH, DW_DRY, 0.30f, B_GRAVEL, 0, 5, 0),                  // gravel lag in corridors
    R(BI_YARDANG_FIELD, DK_BUMPS, DW_DRY, 0.10f, B_SAND, 0, 3, 3),                    // sand ramps
    R(BI_YARDANG_FIELD, DK_STONE, DW_DRY, 0.004f, B_FOSSIL, 0, 1, 0),
    R(BI_YARDANG_FIELD, DK_STONE, DW_DRY, 0.003f, B_FLINT_PEBBLES, 0, 1, 0),
    R(BI_DESERT_MESAS, DK_BOULDER, DW_DRY, 0.03f, B_SANDSTONE, 0, 2, 4),              // house-sized fallen blocks
    R(BI_DESERT_MESAS, DK_PATCH, DW_DRY, 0.10f, B_SHALE, 0, 3, 0),                    // red shale talus
    R(BI_DESERT_MESAS, DK_SCATTER, DW_DRY, 0.15f, B_SAGEBRUSH, 0, 3, 3),
    R(BI_DESERT_MESAS, DK_SCATTER, DW_DRY, 0.08f, B_CACTUS, 0, 1, 3),
    R(BI_DESERT_MESAS, DK_SPIRE, DW_DRY, 0.01f, B_RED_SANDSTONE, 0, 10, 24),          // buttes and spires
    R(BI_RED_DESERT, DK_SPIRE, DW_DRY, 0.05f, B_ANT_MOUND, 0, 2, 4),                  // termite mounds
    R(BI_RED_DESERT, DK_SCATTER, DW_DRY, 0.60f, B_TUSSOCK, 0, 10, 4),                 // spinifex hummocks
    R(BI_RED_DESERT, DK_PATCH, DW_DRY, 0.10f, B_LATERITE, 0, 3, 0),                   // ironstone gravel
    R(BI_RED_DESERT, DK_PATCH, DW_DRY, 0.008f, B_ASH, 0, 6, 0),                       // burned spinifex
    R(BI_RED_DESERT, DK_SCATTER, DW_DRY, 0.10f, B_SALTBUSH, 0, 3, 3),
    R(BI_RED_DESERT, DK_BURROW, DW_DRY, 0.02f, B_SAND, 0, 3, 0),                      // honey-ant nest holes
    R(BI_WHITE_SANDS, DK_STONE, DW_DRY, 0.02f, B_SELENITE, 0, 2, 0),                  // selenite clusters
    R(BI_WHITE_SANDS, DK_PATCH, DW_DRY, 0.10f, B_GYPSUM, 0, 4, 0),
    R(BI_WHITE_SANDS, DK_SCATTER, DW_DRY, 0.08f, B_ALOE, 0, 2, 4),                    // soaptree yucca on pedestals
    R(BI_WHITE_SANDS, DK_SCATTER, DW_DRY, 0.06f, B_DEAD_BUSH, 0, 2, 3),               // exposed roots
    R(BI_WHITE_SANDS, DK_SNAG, DW_DRY, 0.004f, B_PLANKS, 0, 2, 0),                    // half-buried fence posts
    R(BI_BLACK_SANDS, DK_PATCH, DW_DRY, 0.02f, B_SILICA_SAND, 0, 1, 0),               // olivine grains (green-ish sand)
    R(BI_BLACK_SANDS, DK_STONE, DW_DRY, 0.02f, B_SCORIA, 0, 1, 0),                    // lava fragments
    R(BI_BLACK_SANDS, DK_BOULDER, DW_DRY, 0.02f, B_BASALT, 0, 1, 1),                  // volcanic bombs
    R(BI_BLACK_SANDS, DK_STONE, DW_DRY, 0.004f, B_BONES, 0, 1, 0),
    R(BI_BLACK_SANDS, DK_CAIRN, DW_DRY, 0.02f, B_BASALT, 0, 3, 0),                    // route cairns
    R(BI_BLACK_SANDS, DK_BOULDER, DW_DRY, 0.005f, B_GNEISS, 0, 2, 2),                 // glacier-dropped boulders
    R(BI_FOG_DESERT, DK_SCATTER, DW_DRY, 0.30f, B_LICHEN, 0, 8, 4),                   // lichen fields
    R(BI_FOG_DESERT, DK_SCATTER, DW_DRY, 0.10f, B_SUCCULENT, 0, 3, 3),
    R(BI_FOG_DESERT, DK_PATCH, DW_DRY, 0.08f, B_GYPSUM, 0, 3, 0),
    R(BI_FOG_DESERT, DK_BOULDER, DW_DRY, 0.04f, B_GRANITE, B_LICHEN, 1, 2),
    R(BI_FOG_DESERT, DK_SCATTER, DW_DRY, 0.06f, B_WEB, 0, 2, 3),                      // dew-beaded webs
    R(BI_FOG_DESERT, DK_SCATTER, DW_DRY, 0.06f, B_SHELLS, 0, 2, 3),
    R(BI_SKELETON_COAST, DK_PILE, DW_DRY, 0.004f, B_PLANKS, 0, 12, 0),                // wreck timbers
    R(BI_SKELETON_COAST, DK_RIDGE, DW_DRY, 0.003f, B_IRON_ORE, 0, 10, 3),             // rusting hulls
    R(BI_SKELETON_COAST, DK_STONE, DW_DRY, 0.02f, B_BONES, 0, 2, 0),                  // whale ribs and seal bones
    R(BI_SKELETON_COAST, DK_PATCH, DW_DRY, 0.06f, B_ILMENITE_SAND, 0, 3, 0),          // dark mineral streaks
    R(BI_SKELETON_COAST, DK_PATCH, DW_DRY, 0.05f, B_GRAVEL, 0, 3, 0),                 // agate pebble plains
    R(BI_SKELETON_COAST, DK_SCATTER, DW_DRY, 0.10f, B_DRIFTWOOD, 0, 3, 3),
    R(BI_DESERT_CANYONS, DK_BOULDER, DW_DRY, 0.05f, B_SANDSTONE, 0, 1, 2),
    R(BI_DESERT_CANYONS, DK_HOLES, DW_DRY, 0.02f, 0, B_WATER, 2, 2),
    R(BI_DESERT_CANYONS, DK_PILE, DW_DRY, 0.02f, B_FALLEN_STICKS, 0, 5, 0),           // flood log-jams
    R(BI_DESERT_CANYONS, DK_SCATTER, DW_DRY, 0.10f, B_SAGEBRUSH, 0, 3, 3),
    R(BI_DESERT_CANYONS, DK_PATCH, DW_DRY, 0.10f, B_GRAVEL, 0, 3, 0),
    R(BI_SEMI_DESERT, DK_SCATTER, DW_DRY, 0.40f, B_CREOSOTE, 0, 6, 4),
    R(BI_SEMI_DESERT, DK_SCATTER, DW_DRY, 0.30f, B_BUNCHGRASS, 0, 5, 4),
    R(BI_SEMI_DESERT, DK_SCATTER, DW_DRY, 0.10f, B_CACTUS, 0, 2, 3),
    R(BI_SEMI_DESERT, DK_PILE, DW_DRY, 0.02f, B_FALLEN_STICKS, 0, 4, 0),              // packrat middens
    R(BI_SEMI_DESERT, DK_MOUND, DW_DRY, 0.02f, B_ANT_MOUND, B_DIRT, 1, 1),            // harvester-ant mounds
    R(BI_SEMI_DESERT, DK_STONE, DW_DRY, 0.004f, B_BONES, 0, 1, 0),                    // cow skulls
    R(BI_SEMI_DESERT, DK_BOULDER, DW_DRY, 0.02f, B_GRANITE, 0, 1, 2),
    R(BI_SEMI_DESERT, DK_PATCH, DW_DRY, 0.03f, B_CALCITE, 0, 2, 0),
    R(BI_THORNBUSH, DK_SCATTER, DW_DRY, 0.80f, B_THORNBUSH, 0, 14, 5),                // dense thickets
    R(BI_THORNBUSH, DK_SPIRE, DW_DRY, 0.03f, B_ANT_MOUND, 0, 3, 6),                   // termite mounds 3-6
    R(BI_THORNBUSH, DK_SCATTER, DW_DRY, 0.20f, B_DRY_GRASS, 0, 6, 4),
    R(BI_THORNBUSH, DK_SCATTER, DW_DRY, 0.10f, B_ALOE, 0, 2, 3),
    R(BI_THORNBUSH, DK_PATCH, DW_DRY, 0.03f, B_CLAY, 0, 4, 0),                        // black cotton clay
    R(BI_THORNBUSH, DK_PILE, DW_DRY, 0.03f, B_FALLEN_STICKS, 0, 4, 0),                // fallen thorn branches
    R(BI_THORNBUSH, DK_STONE, DW_DRY, 0.004f, B_BONES, 0, 1, 0),
    R(BI_STEPPE, DK_SCATTER, DW_DRY, 0.80f, B_BUNCHGRASS, 0, 16, 5),                  // feather grass waves
    R(BI_STEPPE, DK_SCATTER, DW_DRY, 0.30f, B_DRY_GRASS, 0, 8, 4),
    R(BI_STEPPE, DK_SCATTER, DW_DRY, 0.10f, B_TULIP, 0, 3, 3),
    R(BI_STEPPE, DK_BURROW, DW_DRY, 0.04f, B_DIRT, 0, 3, 0),                          // marmot and suslik mounds
    R(BI_STEPPE, DK_STONE, DW_DRY, 0.0015f, B_GRANITE, 0, 2, 0),                      // balbal statues
    R(BI_STEPPE, DK_CAIRN, DW_DRY, 0.003f, B_COBBLE, 0, 3, 0),
    R(BI_STEPPE, DK_BOULDER, DW_DRY, 0.01f, 0, 0, 1, 1),
    R(BI_STEPPE, DK_PATCH, DW_DRY, 0.008f, B_SALT, 0, 4, 0),                          // saline hollows
    R(BI_COLD_DESERT, DK_PATCH, DW_DRY, 0.50f, B_GRAVEL, 0, 5, 0),                    // stony pavement
    R(BI_COLD_DESERT, DK_PATCH, DW_DRY, 0.15f, B_SILT, 0, 4, 0),
    R(BI_COLD_DESERT, DK_PILE, DW_DRY, 0.10f, B_LOOSE_STONES, 0, 5, 0),               // frost-shattered rubble
    R(BI_COLD_DESERT, DK_BOULDER, DW_DRY, 0.03f, 0, 0, 1, 1),                         // ventifacts
    R(BI_COLD_DESERT, DK_CAIRN, DW_DRY, 0.004f, B_COBBLE, 0, 3, 0),
    R(BI_COLD_DESERT, DK_RING, DW_DRY, 0.001f, B_LOOSE_STONES, 0, 2, 0),              // felt-tent rings
    R(BI_COLD_DESERT, DK_SCATTER, DW_DRY, 0.10f, B_SALTBUSH, 0, 3, 3),
    R(BI_DUST_BOWL, DK_PATCH, DW_DRY, 0.30f, B_DIRT, 0, 5, 0),                        // exhausted dirt
    R(BI_DUST_BOWL, DK_BUMPS, DW_DRY, 0.20f, B_SAND, 0, 4, 4),                        // sand drifts
    R(BI_DUST_BOWL, DK_PATCH, DW_DRY, 0.05f, B_CLAY, 0, 4, 0),                        // reddish blowouts
    R(BI_DUST_BOWL, DK_RIDGE, DW_DRY, 0.01f, B_PLANKS, 0, 14, 1),                     // half-buried fence lines
    R(BI_DUST_BOWL, DK_SCATTER, DW_DRY, 0.10f, B_DEAD_BUSH, 0, 3, 3),                 // tumbleweeds
    R(BI_DUST_BOWL, DK_RING, DW_DRY, 0.001f, B_COBBLE, 0, 1, 0),                      // dry wells
    // ---------------- volcanic ----------------
    R(BI_ACTIVE_VOLCANO, DK_BOULDER, DW_DRY, 0.03f, B_SCORIA, 0, 1, 1),               // volcanic bombs
    R(BI_ACTIVE_VOLCANO, DK_SLOT, DW_DRY, 0.02f, B_HOT_ROCK, 0, 3, 8),                // steaming cracks
    R(BI_ACTIVE_VOLCANO, DK_PATCH, DW_DRY, 0.20f, B_ASH, 0, 4, 0),
    R(BI_ACTIVE_VOLCANO, DK_PATCH, DW_DRY, 0.05f, B_SULFUR, 0, 2, 0),
    R(BI_ACTIVE_VOLCANO, DK_POOL, DW_DRY, 0.004f, B_LAVA, B_HOT_ROCK, 2, 1),          // flank vents
    R(BI_LAVA_FIELD, DK_PATCH, DW_DRY, 0.40f, B_PAHOEHOE, 0, 6, 0),
    R(BI_LAVA_FIELD, DK_PATCH, DW_DRY, 0.30f, B_AA, 0, 5, 0),
    R(BI_LAVA_FIELD, DK_SPIRE, DW_DRY, 0.03f, B_SCORIA, 0, 2, 4),                     // hornitos
    R(BI_LAVA_FIELD, DK_HOLES, DW_DRY, 0.03f, 0, 0, 2, 3),                            // tree molds
    R(BI_LAVA_FIELD, DK_BUMPS, DW_DRY, 0.10f, B_BASALT, 0, 3, 3),                     // squeeze-ups
    R(BI_LAVA_FIELD, DK_SCATTER, DW_DRY, 0.06f, B_FERN, 0, 2, 3),                     // pioneers in cracks
    R(BI_LAVA_FIELD, DK_POOL, DW_DRY, 0.002f, B_LAVA, B_HOT_ROCK, 2, 1),              // glowing flow fronts
    R(BI_ASH_PLAINS, DK_PATCH, DW_DRY, 0.40f, B_ASH, 0, 6, 0),
    R(BI_ASH_PLAINS, DK_SNAG, DW_DRY, 0.04f, B_CHARRED_LOG, 0, 5, 0),                 // dead standing trunks
    R(BI_ASH_PLAINS, DK_LOG, DW_DRY, 0.06f, B_CHARRED_LOG, 0, 8, 0),                  // blown-down logs
    R(BI_ASH_PLAINS, DK_SNAG, DW_DRY, 0.006f, B_PLANKS, 0, 2, 0),                     // buried fences, survey stakes
    R(BI_ASH_PLAINS, DK_SCATTER, DW_DRY, 0.10f, B_FIREWEED, 0, 3, 3),                 // first regrowth
    R(BI_ASH_PLAINS, DK_SCATTER, DW_DRY, 0.06f, B_LUPINE, 0, 3, 3),
    R(BI_ASH_PLAINS, DK_SCATTER, DW_SURFACE, 0.30f, B_DRIFTWOOD, 0, 6, 4),            // log mats on lakes
    R(BI_VOLCANIC_HIGHLAND, DK_SCATTER, DW_DRY, 0.40f, B_TUSSOCK, 0, 8, 4),
    R(BI_VOLCANIC_HIGHLAND, DK_RIDGE, DW_DRY, 0.02f, B_BASALT, 0, 14, 1),             // drystone walls
    R(BI_VOLCANIC_HIGHLAND, DK_RING, DW_DRY, 0.002f, B_BASALT, 0, 2, 0),              // herders' shelters
    R(BI_VOLCANIC_HIGHLAND, DK_BOULDER, DW_DRY, 0.04f, B_BASALT, B_MOSS, 1, 2),
    R(BI_VOLCANIC_HIGHLAND, DK_COLUMNS, DW_DRY, 0.004f, B_COLUMN_BASALT, 0, 5, 2),
    R(BI_VOLCANIC_HIGHLAND, DK_CRATER, DW_DRY, 0.002f, B_SCORIA, 0, 6, 3),            // grassed-over craters
    R(BI_GEYSER_BASIN, DK_POOL, DW_DRY, 0.10f, B_HOT_WATER, B_TRAVERTINE, 3, 2),      // scalding pools
    R(BI_GEYSER_BASIN, DK_STONE, DW_DRY, 0.04f, B_GEYSER, 0, 1, 0),                   // spouters
    R(BI_GEYSER_BASIN, DK_PATCH, DW_DRY, 0.03f, B_CINNABAR, 0, 2, 0),                 // red mercury ore round the vents
    R(BI_FUMAROLE_FIELD, DK_PATCH, DW_DRY, 0.04f, B_CINNABAR, 0, 2, 0),
    R(BI_RED_DESERT, DK_STONE, DW_DRY, 0.008f, B_OPAL, 0, 1, 0),                      // opal float on the gibber plain
    R(BI_DESERT_CANYONS, DK_STONE, DW_DRY, 0.006f, B_TURQUOISE, 0, 1, 0),             // turquoise nuggets
    R(BI_CHALK_DOWNS, DK_PATCH, DW_DRY, 0.12f, B_CHALK, 0, 4, 0),                     // chalk showing through the turf
    R(BI_VOLCANIC_HIGHLAND, DK_STONE, DW_DRY, 0.03f, B_ANDESITE, 0, 2, 0),            // andesite blocks
    R(BI_GEYSER_BASIN, DK_PATCH, DW_DRY, 0.40f, B_TRAVERTINE, 0, 5, 0),               // sinter terraces
    R(BI_GEYSER_BASIN, DK_MOUND, DW_DRY, 0.02f, B_TRAVERTINE, 0, 3, 2),               // geyser cones
    R(BI_GEYSER_BASIN, DK_LOG, DW_DRY, 0.02f, B_PETRIFIED_WOOD, 0, 4, 0),             // sinter-encrusted logs
    R(BI_GEYSER_BASIN, DK_RIDGE, DW_DRY, 0.004f, B_PLANKS, 0, 10, 1),                 // boardwalk pieces
    R(BI_GEYSER_BASIN, DK_STONE, DW_DRY, 0.004f, B_BONES, 0, 1, 0),                   // bison skeletons
    R(BI_FUMAROLE_FIELD, DK_PATCH, DW_DRY, 0.30f, B_SULFUR, 0, 3, 0),
    R(BI_FUMAROLE_FIELD, DK_STONE, DW_DRY, 0.08f, B_SULFUR_CRYSTAL, 0, 1, 0),
    R(BI_FUMAROLE_FIELD, DK_SPIRE, DW_DRY, 0.05f, B_SULFUR, 0, 1, 3),                 // vent chimneys
    R(BI_FUMAROLE_FIELD, DK_PATCH, DW_DRY, 0.15f, B_KAOLIN, 0, 3, 0),                 // bleached altered rock
    R(BI_FUMAROLE_FIELD, DK_HOLES, DW_DRY, 0.02f, B_HOT_ROCK, 0, 2, 3),               // collapses onto hot rock
    R(BI_FUMAROLE_FIELD, DK_RING, DW_DRY, 0.001f, B_COBBLE, 0, 2, 0),                 // miners' stone hut
    R(BI_MUD_POT_FLATS, DK_POOL, DW_DRY, 0.15f, B_MUD_POOL, B_MUD, 2, 1),             // mud pots
    R(BI_MUD_POT_FLATS, DK_PATCH, DW_DRY, 0.30f, B_CLAY, 0, 4, 0),                    // splatter rings
    R(BI_MUD_POT_FLATS, DK_PATCH, DW_DRY, 0.10f, B_KAOLIN, 0, 3, 0),                  // paint pots
    R(BI_MUD_POT_FLATS, DK_SLOT, DW_DRY, 0.02f, B_HOT_ROCK, 0, 2, 6),                 // gas cracks
    R(BI_MUD_POT_FLATS, DK_BOULDER, DW_DRY, 0.02f, 0, B_MUD, 1, 1),
    R(BI_MUD_POT_FLATS, DK_SNAG, DW_DRY, 0.005f, B_PLANKS, 0, 2, 0),                  // warning posts
    R(BI_CALDERA_LAKE, DK_SCATTER, DW_SURFACE, 0.15f, B_PUMICE, 0, 5, 4),             // pumice rafts
    R(BI_CALDERA_LAKE, DK_SPIRE, DW_DRY, 0.02f, B_TUFF, 0, 5, 12),                    // spires on inner walls
    R(BI_CALDERA_LAKE, DK_PATCH, DW_DRY, 0.10f, B_PUMICE, 0, 3, 0),
    R(BI_CALDERA_LAKE, DK_SCATTER, DW_DRY, 0.20f, B_BUNCHGRASS, 0, 4, 3),
    R(BI_CALDERA_LAKE, DK_SNAG, DW_WET, 0.002f, B_LOG, 0, 2, 0),                      // the floating upright log
    R(BI_BASALT_COLUMNS, DK_COLUMNS, DW_ANY, 0.30f, B_COLUMN_BASALT, 0, 6, 3),        // organ pipes
    R(BI_BASALT_COLUMNS, DK_PATCH, DW_DRY, 0.40f, B_COLUMN_BASALT, 0, 4, 0),          // stepping-stone tops
    R(BI_BASALT_COLUMNS, DK_LOG, DW_DRY, 0.04f, B_COLUMN_BASALT, 0, 4, 0),            // fallen column segments
    R(BI_BASALT_COLUMNS, DK_SCATTER, DW_DRY, 0.15f, B_LICHEN, 0, 4, 3),
    R(BI_BASALT_COLUMNS, DK_SCATTER, DW_DRY, 0.10f, B_PRIMROSE, 0, 3, 3),             // thrift
    R(BI_OBSIDIAN_FIELDS, DK_PATCH, DW_DRY, 0.40f, B_OBSIDIAN, 0, 5, 0),
    R(BI_OBSIDIAN_FIELDS, DK_RIDGE, DW_DRY, 0.06f, B_OBSIDIAN, 0, 10, 3),             // flow ridges
    R(BI_OBSIDIAN_FIELDS, DK_PATCH, DW_DRY, 0.10f, B_PUMICE, 0, 3, 0),                // perlite and pumice banks
    R(BI_OBSIDIAN_FIELDS, DK_PILE, DW_DRY, 0.05f, B_OBSIDIAN, 0, 4, 0),               // knapping debris, Apache tears
    R(BI_OBSIDIAN_FIELDS, DK_STONE, DW_DRY, 0.01f, B_CLEAR_QUARTZ, 0, 1, 0),          // crystal-lined cavities
    R(BI_VOLCANIC_ISLAND, DK_PATCH, DW_ANY, 0.20f, B_BLACK_SAND, 0, 5, 0),
    R(BI_VOLCANIC_ISLAND, DK_PATCH, DW_DRY, 0.20f, B_PAHOEHOE, 0, 4, 0),
    R(BI_VOLCANIC_ISLAND, DK_POOL, DW_DRY, 0.03f, B_SALT_WATER, B_SHELLS, 2, 1),      // tide pools
    R(BI_VOLCANIC_ISLAND, DK_SCATTER, DW_DRY, 0.30f, B_FERN, 0, 5, 4),
    R(BI_VOLCANIC_ISLAND, DK_SCATTER, DW_DRY, 0.15f, B_COCONUT_SAPLING, 0, 2, 3),
    R(BI_VOLCANIC_ISLAND, DK_SCATTER, DW_WET, 0.20f, B_SEA_URCHIN, 0, 3, 3),
    R(BI_CINDER_FIELD, DK_PATCH, DW_DRY, 0.40f, B_SCORIA, 0, 5, 0),
    R(BI_CINDER_FIELD, DK_STONE, DW_DRY, 0.04f, B_BASALT, 0, 1, 0),                   // spindle bombs
    R(BI_CINDER_FIELD, DK_RIDGE, DW_DRY, 0.02f, B_SCORIA, 0, 8, 2),                   // spatter ramparts
    R(BI_CINDER_FIELD, DK_PATCH, DW_DRY, 0.15f, B_ASH, 0, 4, 0),
    R(BI_CINDER_FIELD, DK_SCATTER, DW_DRY, 0.10f, B_BUNCHGRASS, 0, 3, 3),
    R(BI_CINDER_FIELD, DK_SCATTER, DW_DRY, 0.06f, B_CALIFORNIA_POPPY, 0, 3, 3),       // dwarf monkeyflowers
    // ---------------- ocean ----------------
    R(BI_SHALLOW_SEA, DK_SCATTER, DW_WET, 0.30f, B_SHELLS, 0, 5, 4),                  // shells and sand dollars
    R(BI_SHALLOW_SEA, DK_SCATTER, DW_WET, 0.30f, B_SEAGRASS_BED, 0, 6, 4),
    R(BI_SHALLOW_SEA, DK_SCATTER, DW_WET, 0.10f, B_STARFISH, 0, 2, 3),
    R(BI_SHALLOW_SEA, DK_HOLES, DW_WET, 0.05f, B_SAND, 0, 2, 1),                      // ray feeding pits
    R(BI_SHALLOW_SEA, DK_PILE, DW_WET, 0.002f, B_PLANKS, 0, 8, 0),                    // sunken rowboats
    R(BI_SHALLOW_SEA, DK_SNAG, DW_WET, 0.003f, B_LOG, 0, 2, 0),                       // old pier pilings
    R(BI_SANDBAR_SHOALS, DK_SCATTER, DW_ANY, 0.30f, B_SHELLS, 0, 5, 4),
    R(BI_SANDBAR_SHOALS, DK_SCATTER, DW_DRY, 0.15f, B_DRIFTWOOD, 0, 3, 3),
    R(BI_SANDBAR_SHOALS, DK_PILE, DW_DRY, 0.02f, B_SHELLS, 0, 6, 0),                  // shell piles
    R(BI_SANDBAR_SHOALS, DK_SNAG, DW_WET, 0.01f, B_PLANKS, 0, 2, 0),                  // channel markers, weir stakes
    R(BI_SANDBAR_SHOALS, DK_RIDGE, DW_ANY, 0.002f, B_PLANKS, 0, 10, 2),               // wreck ribs
    R(BI_SANDBAR_SHOALS, DK_SCATTER, DW_WET, 0.20f, B_EELGRASS, 0, 4, 3),
    R(BI_CONTINENTAL_SHELF, DK_PATCH, DW_WET, 0.20f, B_GRAVEL, 0, 5, 0),
    R(BI_CONTINENTAL_SHELF, DK_SCATTER, DW_WET, 0.15f, B_SEA_URCHIN, 0, 3, 3),
    R(BI_CONTINENTAL_SHELF, DK_SCATTER, DW_WET, 0.10f, B_STARFISH, 0, 2, 3),
    R(BI_CONTINENTAL_SHELF, DK_SNAG, DW_WET, 0.006f, B_LOG, 0, 2, 0),                 // drowned stumps
    R(BI_CONTINENTAL_SHELF, DK_PILE, DW_WET, 0.002f, B_PLANKS, 0, 10, 0),             // wrecks
    R(BI_CONTINENTAL_SHELF, DK_STONE, DW_WET, 0.003f, B_KILN, 0, 1, 0),               // amphorae
    R(BI_CONTINENTAL_SLOPE, DK_BOULDER, DW_WET, 0.05f, 0, 0, 1, 2),
    R(BI_CONTINENTAL_SLOPE, DK_PATCH, DW_WET, 0.20f, B_SILT, 0, 6, 0),                // landslide scars
    R(BI_CONTINENTAL_SLOPE, DK_BUMPS, DW_WET, 0.10f, B_BRANCH_CORAL, 0, 3, 3),        // cold-water coral mounds
    R(BI_CONTINENTAL_SLOPE, DK_PATCH, DW_WET, 0.05f, B_CORAL_RED, 0, 3, 0),           // rubble fans
    R(BI_ABYSSAL_PLAIN, DK_PATCH, DW_WET, 0.40f, B_SILT, 0, 6, 0),                    // ooze
    R(BI_ABYSSAL_PLAIN, DK_HOLES, DW_WET, 0.05f, B_SILT, 0, 3, 1),                    // burrow holes
    R(BI_ABYSSAL_PLAIN, DK_STONE, DW_WET, 0.01f, B_BONES, 0, 1, 0),                   // shark teeth, earbones
    R(BI_ABYSSAL_PLAIN, DK_SCATTER, DW_WET, 0.05f, B_NODULES, 0, 3, 3),
    R(BI_ABYSSAL_PLAIN, DK_STONE, DW_WET, 0.001f, B_IRON_ORE, 0, 2, 0),               // lost container
    R(BI_OCEAN_TRENCH, DK_BOULDER, DW_WET, 0.06f, 0, 0, 1, 2),                        // rockfall
    R(BI_OCEAN_TRENCH, DK_PATCH, DW_WET, 0.20f, B_SILT, 0, 5, 0),
    R(BI_OCEAN_TRENCH, DK_SCATTER, DW_WET, 0.04f, B_GIANT_CLAM, 0, 2, 3),             // seep clams on ledges
    R(BI_OCEAN_TRENCH, DK_MOUND, DW_WET, 0.006f, B_MUD, 0, 3, 2),                     // mud volcanoes
    R(BI_OCEAN_TRENCH, DK_STONE, DW_WET, 0.003f, B_BONES, 0, 2, 0),
    R(BI_MID_OCEAN_RIDGE, DK_SPIRE, DW_WET, 0.10f, B_BASALT, B_SULFUR, 3, 15),        // black smokers
    R(BI_MID_OCEAN_RIDGE, DK_SPIRE, DW_WET, 0.05f, B_CALCITE, 0, 3, 8),               // white smokers
    R(BI_MID_OCEAN_RIDGE, DK_MOUND, DW_WET, 0.03f, B_SPHALERITE, B_COPPER_ORE, 3, 2), // sulfide mounds
    R(BI_MID_OCEAN_RIDGE, DK_PATCH, DW_WET, 0.30f, B_PILLOW_BASALT, 0, 5, 0),
    R(BI_MID_OCEAN_RIDGE, DK_SLOT, DW_WET, 0.02f, B_HOT_ROCK, 0, 3, 12),              // fresh fissures
    R(BI_MID_OCEAN_RIDGE, DK_SCATTER, DW_WET, 0.10f, B_GIANT_CLAM, 0, 3, 3),          // vent clams
    R(BI_MID_OCEAN_RIDGE, DK_SCATTER, DW_WET, 0.08f, B_TUBE_SPONGE, 0, 3, 3),         // tube worms
    R(BI_SEAMOUNT, DK_SCATTER, DW_WET, 0.40f, B_FAN_CORAL, 0, 5, 4),                  // coral gardens
    R(BI_SEAMOUNT, DK_SCATTER, DW_WET, 0.30f, B_SOFT_CORAL, 0, 4, 3),
    R(BI_SEAMOUNT, DK_BUMPS, DW_WET, 0.20f, B_BARREL_SPONGE, 0, 2, 3),
    R(BI_SEAMOUNT, DK_SPIRE, DW_WET, 0.03f, B_BASALT, 0, 3, 8),                       // pinnacles
    R(BI_SEAMOUNT, DK_PILE, DW_WET, 0.002f, B_PLANKS, 0, 10, 0),                      // ancient wreck
    R(BI_NODULE_FIELD, DK_SCATTER, DW_WET, 0.80f, B_NODULES, 0, 12, 5),
    R(BI_NODULE_FIELD, DK_PATCH, DW_WET, 0.10f, B_MANGANESE, 0, 4, 0),                // crusted knolls
    R(BI_NODULE_FIELD, DK_SLOT, DW_WET, 0.006f, B_SILT, 0, 1, 24),                    // collector tracks
    R(BI_NODULE_FIELD, DK_SCATTER, DW_WET, 0.10f, B_TUBE_SPONGE, 0, 2, 3),            // glass sponges
    R(BI_NODULE_FIELD, DK_STONE, DW_WET, 0.006f, B_BONES, 0, 1, 0),
    R(BI_COLD_SEEP, DK_SCATTER, DW_WET, 0.40f, B_GIANT_CLAM, 0, 6, 4),                // clam and mussel beds
    R(BI_COLD_SEEP, DK_SCATTER, DW_WET, 0.20f, B_TUBE_SPONGE, 0, 4, 3),               // tube worm bushes
    R(BI_COLD_SEEP, DK_SPIRE, DW_WET, 0.05f, B_LIMESTONE, 0, 2, 5),                   // carbonate chimneys
    R(BI_COLD_SEEP, DK_PATCH, DW_WET, 0.20f, B_LIMESTONE, 0, 4, 0),                   // carbonate pavement
    R(BI_COLD_SEEP, DK_POOL, DW_WET, 0.01f, B_BRINE, 0, 4, 1),                        // brine pools
    R(BI_COLD_SEEP, DK_CRATER, DW_WET, 0.004f, B_SILT, 0, 5, 3),                      // blowout craters
    R(BI_COLD_SEEP, DK_PATCH, DW_WET, 0.05f, B_SULFUR, 0, 2, 0),
    R(BI_SUBMARINE_CANYON, DK_BOULDER, DW_WET, 0.06f, 0, 0, 1, 2),
    R(BI_SUBMARINE_CANYON, DK_PATCH, DW_WET, 0.20f, B_SILT, 0, 5, 0),
    R(BI_SUBMARINE_CANYON, DK_SCATTER, DW_WET, 0.20f, B_KELP, 0, 4, 3),               // drifted debris in bends
    R(BI_SUBMARINE_CANYON, DK_PILE, DW_WET, 0.003f, B_PLANKS, 0, 6, 0),
    R(BI_WARM_OCEAN, DK_SCATTER, DW_WET, 0.20f, B_ANEMONE, 0, 3, 3),
    R(BI_WARM_OCEAN, DK_SCATTER, DW_WET, 0.20f, B_FAN_CORAL, 0, 3, 3),
    R(BI_WARM_OCEAN, DK_SCATTER, DW_WET, 0.20f, B_SEAGRASS_BED, 0, 5, 4),
    R(BI_WARM_OCEAN, DK_PATCH, DW_WET, 0.05f, B_CALCITE, 0, 3, 0),                    // bleached coral
    R(BI_WARM_OCEAN, DK_PILE, DW_WET, 0.0015f, B_PLANKS, 0, 10, 0),                   // coral-covered wrecks
    R(BI_COLD_OCEAN, DK_SCATTER, DW_WET, 0.40f, B_KELP, 0, 8, 4),
    R(BI_COLD_OCEAN, DK_SCATTER, DW_WET, 0.30f, B_SEA_URCHIN, 0, 6, 4),               // urchin barrens
    R(BI_COLD_OCEAN, DK_SLOT, DW_WET, 0.01f, B_GRAVEL, 0, 1, 20),                     // iceberg grooves
    R(BI_COLD_OCEAN, DK_BOULDER, DW_WET, 0.04f, 0, 0, 1, 2),                          // scoured rocks
    R(BI_COLD_OCEAN, DK_STONE, DW_WET, 0.006f, B_BONES, 0, 1, 0),                     // whale bones
    R(BI_COLD_OCEAN, DK_SCATTER, DW_SURFACE, 0.05f, B_KELP, 0, 4, 3),                 // floating kelp rafts
    R(BI_WHALE_FALL_GROUNDS, DK_RIDGE, DW_WET, 0.04f, B_BONES, 0, 12, 1),             // vertebrae in curving lines
    R(BI_WHALE_FALL_GROUNDS, DK_COLUMNS, DW_WET, 0.02f, B_BONES, 0, 5, 2),            // ribcage arches
    R(BI_WHALE_FALL_GROUNDS, DK_STONE, DW_WET, 0.10f, B_BONES, 0, 1, 0),              // teeth, baleen
    R(BI_WHALE_FALL_GROUNDS, DK_PATCH, DW_WET, 0.30f, B_SILT, 0, 5, 0),
    R(BI_WHALE_FALL_GROUNDS, DK_SCATTER, DW_WET, 0.10f, B_GIANT_CLAM, 0, 2, 3),
    // ---------------- rare ----------------
    R(BI_ROCK_SPIKES, DK_SPIRE, DW_DRY, 0.30f, 0, 0, 6, 26),                          // more spikes of the local rock
    R(BI_ROCK_SPIKES, DK_TABLE, DW_DRY, 0.03f, 0, 0, 6, 0),                           // balanced boulders
    R(BI_ROCK_SPIKES, DK_LOG, DW_DRY, 0.03f, B_STONE, 0, 6, 0),                       // fallen spike segments
    R(BI_ROCK_SPIKES, DK_PILE, DW_DRY, 0.06f, B_LOOSE_STONES, 0, 5, 0),
    R(BI_ROCK_SPIKES, DK_SCATTER, DW_DRY, 0.10f, B_LICHEN, 0, 4, 3),
    R(BI_PETRIFIED_FOREST, DK_LOG, DW_DRY, 0.15f, B_PETRIFIED_WOOD, 0, 8, 0),         // broken logs
    R(BI_PETRIFIED_FOREST, DK_SNAG, DW_DRY, 0.03f, B_PETRIFIED_WOOD, 0, 3, 0),        // upright stumps
    R(BI_PETRIFIED_FOREST, DK_PILE, DW_DRY, 0.15f, B_PETRIFIED_WOOD, 0, 5, 0),        // chips like coloured gravel
    R(BI_PETRIFIED_FOREST, DK_STONE, DW_DRY, 0.01f, B_AMETHYST, 0, 1, 0),             // amethyst hollows
    R(BI_PETRIFIED_FOREST, DK_STONE, DW_DRY, 0.01f, B_FOSSIL, 0, 1, 0),
    R(BI_PETRIFIED_FOREST, DK_PATCH, DW_DRY, 0.20f, B_CLAY, 0, 4, 0),                 // banded clay
    R(BI_CRATER_FIELD, DK_CRATER, DW_DRY, 0.03f, B_REGOLITH, 0, 7, 3),                // small craters
    R(BI_CRATER_FIELD, DK_PATCH, DW_DRY, 0.15f, B_REGOLITH, 0, 5, 0),                 // ejecta rays
    R(BI_CRATER_FIELD, DK_STONE, DW_DRY, 0.02f, B_MAGNETITE, 0, 1, 0),                // meteorite fragments
    R(BI_CRATER_FIELD, DK_STONE, DW_DRY, 0.02f, B_IMPACT_GLASS, 0, 1, 0),
    R(BI_CRATER_FIELD, DK_BOULDER, DW_DRY, 0.03f, 0, 0, 1, 2),                        // shatter-cone rocks
    R(BI_CRATER_FIELD, DK_POOL, DW_DRY, 0.0005f, B_LAVA, B_HOT_ROCK, 1, 1),           // a fresh smoking crater
    R(BI_CRYSTAL_FLATS, DK_SPIRE, DW_DRY, 0.15f, B_CLEAR_QUARTZ, 0, 2, 7),            // prisms (clear most often)
    R(BI_CRYSTAL_FLATS, DK_SPIRE, DW_DRY, 0.05f, B_AMETHYST, 0, 2, 5),
    R(BI_CRYSTAL_FLATS, DK_SCATTER, DW_DRY, 0.30f, B_CRYSTAL_SHARD, 0, 6, 4),
    R(BI_CRYSTAL_FLATS, DK_SCATTER, DW_DRY, 0.10f, B_CRYSTAL_FLOWER, 0, 3, 3),
    R(BI_CRYSTAL_FLATS, DK_CRATER, DW_DRY, 0.006f, B_AMETHYST, 0, 3, 2),              // half-open geodes
    R(BI_CRYSTAL_FLATS, DK_LOG, DW_DRY, 0.02f, B_CLEAR_QUARTZ, 0, 4, 0),              // toppled prisms
    R(BI_CRYSTAL_FLATS, DK_PATCH, DW_DRY, 0.20f, B_SALT, 0, 4, 0),
    R(BI_GLASS_DESERT, DK_PATCH, DW_DRY, 0.30f, B_IMPACT_GLASS, 0, 5, 0),             // fused glass sheets
    R(BI_GLASS_DESERT, DK_STONE, DW_DRY, 0.10f, B_FULGURITE, 0, 2, 0),                // fulgurite tubes
    R(BI_GLASS_DESERT, DK_RIDGE, DW_DRY, 0.03f, B_IMPACT_GLASS, 0, 10, 2),            // molten-looking ridges
    R(BI_GLASS_DESERT, DK_BUMPS, DW_DRY, 0.08f, B_IMPACT_GLASS, 0, 3, 3),             // glass blisters
    R(BI_SINKHOLE_FOREST, DK_HANG, DW_DRY, 0.50f, B_HANGING_ROOTS, 0, 0, 0),          // root curtains from the rim
    R(BI_SINKHOLE_FOREST, DK_SCATTER, DW_DRY, 0.60f, B_FERN, 0, 8, 4),
    R(BI_SINKHOLE_FOREST, DK_LOG, DW_DRY, 0.05f, B_MOSSY_LOG, 0, 8, 0),               // fallen giants
    R(BI_SINKHOLE_FOREST, DK_SPIRE, DW_DRY, 0.03f, B_LIMESTONE, 0, 3, 8),             // pinnacles
    R(BI_SINKHOLE_FOREST, DK_BUMPS, DW_DRY, 0.30f, B_MOSS, 0, 4, 3),
    R(BI_SINKHOLE_FOREST, DK_SCATTER, DW_DRY, 0.10f, B_GLOW_FERN, 0, 2, 3),
    R(BI_FOSSIL_BADLANDS, DK_RIDGE, DW_DRY, 0.008f, B_FOSSIL, 0, 10, 1),              // vertebrae chains
    R(BI_FOSSIL_BADLANDS, DK_COLUMNS, DW_DRY, 0.004f, B_BONES, 0, 4, 2),              // exposed ribcages
    R(BI_FOSSIL_BADLANDS, DK_STONE, DW_DRY, 0.05f, B_FOSSIL, 0, 1, 0),                // ammonites in boulders
    R(BI_FOSSIL_BADLANDS, DK_PILE, DW_DRY, 0.04f, B_BONES, 0, 4, 0),                  // fragments in gullies
    R(BI_FOSSIL_BADLANDS, DK_LOG, DW_DRY, 0.02f, B_PETRIFIED_WOOD, 0, 5, 0),
    R(BI_FOSSIL_BADLANDS, DK_STONE, DW_DRY, 0.02f, B_SEPTARIAN, 0, 1, 0),             // concretions
    R(BI_FOSSIL_BADLANDS, DK_SPIRE, DW_DRY, 0.03f, B_RED_SANDSTONE, 0, 3, 8),
    R(BI_TAR_PIT_PLAIN, DK_POOL, DW_DRY, 0.06f, B_TAR_POOL, B_TAR, 3, 1),             // tar pits
    R(BI_TAR_PIT_PLAIN, DK_PATCH, DW_DRY, 0.15f, B_TAR, 0, 3, 0),                     // oily seeps
    R(BI_TAR_PIT_PLAIN, DK_STONE, DW_DRY, 0.03f, B_BONES, 0, 1, 0),                   // tusks and bones
    R(BI_TAR_PIT_PLAIN, DK_SNAG, DW_DRY, 0.003f, B_PLANKS, 0, 6, 0),                  // old derricks
    R(BI_TAR_PIT_PLAIN, DK_SCATTER, DW_DRY, 0.30f, B_DRY_GRASS, 0, 6, 4),
    R(BI_REACTOR_VALLEY, DK_PATCH, DW_DRY, 0.03f, B_REACTOR_ORE, 0, 2, 0),            // glowing ground
    R(BI_REACTOR_VALLEY, DK_SCATTER, DW_DRY, 0.30f, B_DEAD_BUSH, 0, 5, 4),
    R(BI_REACTOR_VALLEY, DK_SNAG, DW_DRY, 0.03f, B_CHARRED_LOG, 0, 4, 0),             // dead trees
    R(BI_REACTOR_VALLEY, DK_RIDGE, DW_DRY, 0.004f, B_IRON_ORE, 0, 6, 2),              // rusted vehicles
    R(BI_REACTOR_VALLEY, DK_SCATTER, DW_DRY, 0.10f, B_BLIGHT, 0, 3, 3),
    R(BI_BONSAI_CLIFFS, DK_SCATTER, DW_DRY, 0.30f, B_MOSS, 0, 5, 3),
    R(BI_BONSAI_CLIFFS, DK_SCATTER, DW_DRY, 0.20f, B_PINE_SAPLING, 0, 2, 3),          // twisted little pines
    R(BI_BONSAI_CLIFFS, DK_SCATTER, DW_DRY, 0.20f, B_FERN, 0, 3, 3),
    R(BI_BONSAI_CLIFFS, DK_SCATTER, DW_DRY, 0.10f, B_RHODODENDRON, 0, 2, 3),          // azaleas
    R(BI_BONSAI_CLIFFS, DK_STONE, DW_DRY, 0.008f, B_COBBLE, 0, 2, 0),      // stone lanterns
    R(BI_BONSAI_CLIFFS, DK_HANG, DW_DRY, 0.30f, B_HANGING_MOSS, 0, 0, 0),
    R(BI_BONSAI_CLIFFS, DK_SPIRE, DW_WET, 0.01f, 0, 0, 4, 12),                        // pillars standing in lakes
    R(BI_FLOATING_ROCKS, DK_HANG, DW_DRY, 0.50f, B_HANGING_ROOTS, 0, 0, 0),           // vines under the islands
    R(BI_FLOATING_ROCKS, DK_PILE, DW_DRY, 0.10f, B_LOOSE_STONES, 0, 8, 0),            // rubble rings below
    R(BI_FLOATING_ROCKS, DK_BOULDER, DW_DRY, 0.05f, 0, B_MOSS, 1, 2),
    R(BI_FLOATING_ROCKS, DK_STONE, DW_DRY, 0.01f, B_CLEAR_QUARTZ, 0, 1, 0),           // fallen crystal pieces
    R(BI_FLOATING_ROCKS, DK_SCATTER, DW_DRY, 0.40f, B_LUSH_GRASS, 0, 6, 4),
    R(BI_GLOW_MUSHROOM_MARSH, DK_SCATTER, DW_ANY, 0.60f, B_GLOWCAP, 0, 8, 4),
    R(BI_GLOW_MUSHROOM_MARSH, DK_SCATTER, DW_DRY, 0.40f, B_BLUE_GLOWCAP, 0, 6, 4),
    R(BI_GLOW_MUSHROOM_MARSH, DK_BUMPS, DW_DRY, 0.30f, B_GLOW_MOSS, 0, 5, 3),
    R(BI_GLOW_MUSHROOM_MARSH, DK_LOG, DW_DRY, 0.06f, B_MOSSY_LOG, 0, 6, 0),           // logs covered in glowing fungi
    R(BI_GLOW_MUSHROOM_MARSH, DK_SCATTER, DW_DRY, 0.20f, B_GLOW_FERN, 0, 4, 3),
    R(BI_GLOW_MUSHROOM_MARSH, DK_RIDGE, DW_ANY, 0.006f, B_PLANKS, 0, 10, 1),          // rotting boardwalk
    R(BI_GLOW_MUSHROOM_MARSH, DK_SCATTER, DW_WET, 0.30f, B_DUCKWEED, 0, 6, 4),
    R(BI_RAINBOW_HILLS, DK_SPIRE, DW_DRY, 0.01f, B_RED_SANDSTONE, 0, 4, 10),          // lone hoodoos on crests
    R(BI_RAINBOW_HILLS, DK_STONE, DW_DRY, 0.03f, B_SELENITE, 0, 1, 0),                // gypsum crystals
    R(BI_RAINBOW_HILLS, DK_STONE, DW_DRY, 0.02f, B_FOSSIL, 0, 1, 0),
    R(BI_RAINBOW_HILLS, DK_SLOT, DW_DRY, 0.02f, 0, 0, 4, 14),                         // gullies into deeper bands
    R(BI_RAINBOW_HILLS, DK_SCATTER, DW_DRY, 0.06f, B_BUNCHGRASS, 0, 2, 3),
    R(BI_GIANT_TREE_GROVE, DK_LOG, DW_DRY, 0.03f, B_REDWOOD_LOG, 0, 20, 0),           // fallen giants
    R(BI_GIANT_TREE_GROVE, DK_SCATTER, DW_DRY, 0.70f, B_FERN, 0, 12, 4),              // sword fern carpets
    R(BI_GIANT_TREE_GROVE, DK_SCATTER, DW_DRY, 0.30f, B_BLUEBERRY, 0, 4, 3),          // huckleberry
    R(BI_GIANT_TREE_GROVE, DK_SCATTER, DW_DRY, 0.20f, B_SPRUCE_SAPLING, 0, 3, 3),     // young hemlocks on nurse logs
    R(BI_GIANT_TREE_GROVE, DK_BUMPS, DW_DRY, 0.30f, B_MOSS, 0, 5, 3),
    R(BI_GIANT_TREE_GROVE, DK_SCATTER, DW_DRY, 0.15f, B_WINDFLOWER, 0, 3, 3),         // redwood sorrel, trillium
    R(BI_GIANT_TREE_GROVE, DK_SNAG, DW_DRY, 0.01f, B_CHARRED_LOG, 0, 6, 0),           // burn-scarred snags
    // ---------------- still pools in the wetlands (v62) ----------------
    R(BI_MARSH, DK_POOL, DW_DRY, 0.05f, B_WATER, B_RUSHES, 4, 2),  // still pools: lotus, duckweed and lily pads float on them
    R(BI_BAYOU, DK_POOL, DW_DRY, 0.05f, B_WATER, B_RUSHES, 4, 2),  // still pools: lotus, duckweed and lily pads float on them
    R(BI_TROPICAL_SWAMP, DK_POOL, DW_DRY, 0.05f, B_WATER, B_RUSHES, 4, 2),  // still pools: lotus, duckweed and lily pads float on them
    R(BI_TEMPERATE_SWAMP, DK_POOL, DW_DRY, 0.05f, B_WATER, B_RUSHES, 4, 2),  // still pools: lotus, duckweed and lily pads float on them
    R(BI_CYPRESS_SWAMP, DK_POOL, DW_DRY, 0.04f, B_WATER, B_RUSHES, 4, 2),  // still pools: lotus, duckweed and lily pads float on them
    R(BI_REED_BED, DK_POOL, DW_DRY, 0.05f, B_WATER, B_RUSHES, 3, 2),  // still pools: lotus, duckweed and lily pads float on them
    R(BI_FLOODED_FOREST, DK_POOL, DW_DRY, 0.04f, B_WATER, B_RUSHES, 4, 2),  // still pools: lotus, duckweed and lily pads float on them
    R(BI_WARM_FLOODPLAIN, DK_POOL, DW_DRY, 0.03f, B_WATER, B_RUSHES, 4, 2),  // still pools: lotus, duckweed and lily pads float on them
    R(BI_JUNGLE_RIVER, DK_POOL, DW_DRY, 0.02f, B_WATER, B_RUSHES, 3, 2),  // still pools: lotus, duckweed and lily pads float on them
    R(BI_OASIS, DK_POOL, DW_DRY, 0.03f, B_WATER, B_RUSHES, 3, 2),  // still pools: lotus, duckweed and lily pads float on them
};
#undef R

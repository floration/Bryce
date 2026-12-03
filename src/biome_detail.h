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
};
#undef R

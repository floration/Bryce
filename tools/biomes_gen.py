#!/usr/bin/env python3
# Writes src/biomes.h: the biome ids and the table of what each is made of. The picking is code (Gen::biome in
# gen.cpp). Each biome has a base: one of the first 15 (the old biomes), whose ways it shares (marsh reeds and
# willows, desert sand, savanna acacias, heath heather...). Run: python3 tools/biomes_gen.py
import hashlib, os
BASES = {
 'MEADOW':      dict(rgb=(140,200,90), top='B_GRASS', sub='B_DIRT', soil=-1, trees=0.3, leaf='0', grass=0.45, mush=0, sticks=True, spawn=True),
 'FOREST':      dict(rgb=(50,130,50), top='B_GRASS', sub='B_DIRT', soil=-1, trees=1.0, leaf='0', grass=0.26, mush=0.012, sticks=True, spawn=True),
 'TAIGA':       dict(rgb=(40,90,70), top='B_GRASS', sub='B_DIRT', soil=-1, trees=1.05, leaf='B_NEEDLES', grass=0.1, mush=0.012, sticks=True, spawn=False),
 'HEATH':       dict(rgb=(150,120,150), top='B_GRASS', sub='B_SAND', soil=-1, trees=0.5, leaf='B_NEEDLES', grass=0.14, mush=0, sticks=True, spawn=True),
 'MARSH':       dict(rgb=(90,110,70), top='B_GRASS', sub='B_MUD', soil=-1, trees=0.35, leaf='B_BIRCH_LEAVES', grass=0.2, mush=0, sticks=True, spawn=False),
 'SAVANNA':     dict(rgb=(200,180,90), top='B_DRY_GRASS', sub='B_DIRT', soil=-1, trees=0.2, leaf='B_ACACIA_LEAVES', grass=0.32, mush=0, sticks=False, spawn=False),
 'DESERT':      dict(rgb=(230,210,140), top='B_SAND', sub='B_SAND', soil=5, trees=0, leaf='0', grass=0.26, mush=0, sticks=True, spawn=False),
 'TUNDRA':      dict(rgb=(235,240,245), top='B_SNOW', sub='B_DIRT', soil=2, trees=0, leaf='0', grass=0.26, mush=0, sticks=True, spawn=False),
 'WARM_FOREST': dict(rgb=(30,150,60), top='B_GRASS', sub='B_DIRT', soil=-1, trees=1.2, leaf='B_LEAVES', grass=0.26, mush=0.012, sticks=True, spawn=False),
 'MUSHROOM':    dict(rgb=(200,60,170), top='B_GRASS', sub='B_DIRT', soil=-1, trees=0.75, leaf='B_MUSH_CAP_RED', grass=0.26, mush=0.16, sticks=True, spawn=False),
 'FOOTHILLS':   dict(rgb=(160,185,100), top='B_GRASS', sub='B_DIRT', soil=-1, trees=0.4, leaf='0', grass=0.4, mush=0, sticks=True, spawn=True),
 'HIGHLAND':    dict(rgb=(120,140,95), top='B_GRASS', sub='B_DIRT', soil=2, trees=0.3, leaf='B_NEEDLES', grass=0.35, mush=0, sticks=True, spawn=False),
 'ALPINE':      dict(rgb=(170,210,140), top='B_GRASS', sub='B_DIRT', soil=1, trees=0.05, leaf='B_NEEDLES', grass=0.5, mush=0, sticks=False, spawn=False),
 'ROCKY_PEAKS': dict(rgb=(150,145,140), top='0', sub='0', soil=0, trees=0, leaf='0', grass=0, mush=0, sticks=False, spawn=False),
 'SNOWY_PEAKS': dict(rgb=(245,248,255), top='B_SNOW', sub='B_SNOW', soil=1, trees=0, leaf='0', grass=0, mush=0, sticks=False, spawn=False),
}
OLD = ['MEADOW','FOREST','TAIGA','HEATH','MARSH','SAVANNA','DESERT','TUNDRA','WARM_FOREST','MUSHROOM','FOOTHILLS','HIGHLAND','ALPINE','ROCKY_PEAKS','SNOWY_PEAKS']
OLDNAMES = ['meadow','forest','taiga','heath','marsh','savanna','desert','tundra','warm forest','mushroom','foothills','highland','alpine meadow','rocky peaks','snowy peaks']
L = []  # (ENUM, name, base, overrides)
def B(e, name, base, **o): L.append((e, name, base, o))
for e, n in zip(OLD, OLDNAMES): B(e, n, e)
# 1. polar and nival
B('ICE_SHEET','ice sheet','TUNDRA', top='B_PACKED_ICE', sub='B_PACKED_ICE', soil=6, grass=0)
B('POLAR_DESERT','polar desert','TUNDRA', top='B_GRAVEL', sub='B_REGOLITH', soil=2, grass=0.05)
B('FROST_HEAVE','frost-heave tundra','TUNDRA', top='B_GRAVEL', sub='B_PERMAFROST', soil=2, grass=0.15)
B('WET_TUNDRA','wet tundra','TUNDRA', top='B_PEAT', sub='B_PERMAFROST', soil=3, grass=0.4)
B('SHRUB_TUNDRA','shrub tundra','TUNDRA', top='B_GRASS', sub='B_PERMAFROST', soil=2, trees=0.05, leaf='B_BIRCH_LEAVES', grass=0.45)
B('TUNDRA_STEPPE','tundra steppe','TUNDRA', top='B_DRY_GRASS', sub='B_SILT', soil=3, grass=0.5)
B('LICHEN_WOODLAND','lichen woodland','TAIGA', top='B_LICHEN', sub='B_SAND', trees=0.3, pure=True, grass=0.05)
B('PINGO_FIELD','pingo field','TUNDRA', top='B_GRASS', sub='B_PERMAFROST', soil=3, grass=0.3)
B('THERMOKARST','thermokarst lakes','TUNDRA', top='B_PEAT', sub='B_MUD', soil=3, grass=0.35)
B('GLACIER','glacier','SNOWY_PEAKS', top='B_PACKED_ICE', sub='B_BLUE_ICE', soil=6)
B('GLACIER_FOREFIELD','glacier forefield','TUNDRA', top='B_GRAVEL', sub='B_GRAVEL', soil=3, grass=0.12)
B('SNOWFIELD','snowfield','SNOWY_PEAKS', soil=3)
B('ICE_SPIKES','ice spikes','TUNDRA', top='B_SNOW', sub='B_PACKED_ICE', grass=0)
B('FROZEN_SEA','frozen sea','TUNDRA')
B('ICE_SHELF','ice shelf','TUNDRA')
B('ICEBERG_SEA','iceberg sea','TUNDRA')
B('POLAR_COAST','polar coast','TUNDRA', top='B_GRAVEL', sub='B_GRAVEL', grass=0.05)
B('NUNATAK','nunatak range','ROCKY_PEAKS')
B('FROZEN_BOG','frozen bog','MARSH', top='B_PEAT', sub='B_PERMAFROST', trees=0.05, grass=0.3)
B('PERMAFROST_FOREST','permafrost forest','TAIGA', sub='B_PERMAFROST', leaf='B_GOLD_LEAVES', trees=0.7, pure=True)
B('COLD_DUNES','cold desert dunes','DESERT', grass=0.03)
B('FJORDLAND','fjordland','TAIGA', trees=0.6)
B('ICE_CAVE_VALLEY','ice cave valley','SNOWY_PEAKS', top='B_BLUE_ICE', sub='B_BLUE_ICE')
B('CRYOCONITE','cryoconite fields','SNOWY_PEAKS', top='B_PACKED_ICE', sub='B_PACKED_ICE')
B('ROCK_GLACIER','rock glacier','ROCKY_PEAKS', top='B_SCREE', sub='B_SCREE', soil=3)
B('SCREE_ALPINE','scree alpine','ALPINE', top='B_SCREE', sub='B_SCREE', soil=2, trees=0, grass=0.12)
B('ALPINE_TUNDRA','alpine tundra','ALPINE', top='B_LICHEN', trees=0, grass=0.3)
B('SHATTERED_SUMMIT','frost-shattered summit','ROCKY_PEAKS', top='B_SCREE', sub='B_GRAVEL', soil=1)
# 2. boreal and cool
B('SNOWY_TAIGA','snowy taiga','TAIGA', top='B_SNOW')
B('LARCH_TAIGA','larch taiga','TAIGA', leaf='B_GOLD_LEAVES', pure=True)
B('PINE_BARRENS','pine barrens','HEATH', top='B_SANDY_GRASS', sub='B_SAND', trees=0.7, pure=True)
B('SPRUCE_FIR','spruce-fir forest','TAIGA', top='B_MOSS', trees=1.2, pure=True)
B('MUSKEG','muskeg','MARSH', top='B_PEAT', sub='B_PEAT', leaf='B_NEEDLES', trees=0.3)
B('STRING_BOG','string bog','MARSH', top='B_PEAT', sub='B_PEAT', trees=0.02, leaf='B_NEEDLES')
B('BOREAL_LAKES','boreal lake district','TAIGA', trees=0.9)
B('BURNED_TAIGA','burned taiga','TAIGA', top='B_ASH', trees=0.05, grass=0.3)
B('ASPEN_PARKLAND','aspen parkland','MEADOW', sub='B_LOAM', leaf='B_BIRCH_LEAVES', trees=0.35, pure=True)
B('BIRCH_FOREST','birch forest','FOREST', leaf='B_BIRCH_LEAVES', pure=True)
B('OLD_TAIGA','old-growth taiga','TAIGA', top='B_MOSS', trees=1.3, mush=0.02)
B('COOL_RAINFOREST','cool rainforest','TAIGA', top='B_MOSS', trees=1.4, mush=0.03, grass=0.35)
B('COOL_FEN','cool fen','MARSH', top='B_PEAT', trees=0.08)
B('COOL_HEATH','cool heath','HEATH', top='B_SANDY_GRASS', trees=0.15)
B('MOORLAND','moorland','HEATH', top='B_PEAT', sub='B_PEAT', trees=0.03)
B('COOL_STEPPE','cool steppe','MEADOW', top='B_DRY_GRASS', sub='B_SILT', trees=0.02, grass=0.55, spawn=False)
B('COLD_MOUNTAIN_FOREST','cold mountain forest','HIGHLAND', trees=0.9, pure=True)
B('KRUMMHOLZ','krummholz','ALPINE', trees=0.3, leaf='B_NEEDLES', top='B_GRAVEL', grass=0.25)
B('SUBALPINE_MEADOW','subalpine meadow','ALPINE', grass=0.6, trees=0.08)
B('BOREAL_FLOODPLAIN','boreal floodplain','TAIGA', sub='B_SILT', leaf='B_WILLOW_LEAVES', trees=0.5)
B('COLD_COAST_HEATH','cold coast heath','HEATH', top='B_SANDY_GRASS', trees=0.02)
B('COLD_KELP_COAST','cold kelp coast','TUNDRA', top='B_GRAVEL', sub='B_GRAVEL', grass=0.05)
B('BOREAL_KARST','boreal karst','TAIGA', sub='B_LIMESTONE', trees=0.8)
B('DRUMLIN_FIELD','drumlin field','MEADOW', trees=0.15, leaf='B_BIRCH_LEAVES', spawn=False)
B('ESKER_FOREST','esker forest','TAIGA', sub='B_GRAVEL', trees=0.9, pure=True)
B('ERRATIC_PLAIN','erratic plain','MEADOW', trees=0.05, spawn=False)
B('COLD_CANYONLANDS','cold canyonlands','DESERT', top='B_DRY_GRASS', sub='B_SANDSTONE', soil=2, trees=0.08, leaf='B_NEEDLES', grass=0.3)
B('FROST_HOLLOW','frost hollow valley','MEADOW', top='B_DRY_GRASS', trees=0.05, spawn=False)
# 3. temperate
B('MIXED_FOREST','mixed forest','FOREST')
B('BEECH_FOREST','beech forest','FOREST', leaf='B_LEAVES', trees=1.15, grass=0.08, pure=True)
B('OAK_SAVANNA','oak savanna','MEADOW', leaf='B_LEAVES', trees=0.25, top='B_DRY_GRASS', pure=True)
B('MAPLE_FOREST','maple forest','FOREST', leaf='B_AUTUMN_LEAVES', pure=True)
B('OLD_FOREST','old-growth forest','FOREST', top='B_MOSS', trees=1.3, mush=0.03)
B('BLUEBELL_WOOD','bluebell wood','FOREST', grass=0.5)
B('FLOWER_MEADOW','flower meadow','MEADOW', sub='B_LOAM', grass=0.65, trees=0.1)
B('TALLGRASS_PRAIRIE','tallgrass prairie','MEADOW', sub='B_LOAM', grass=0.75, trees=0.02)
B('SHORTGRASS_PRAIRIE','shortgrass prairie','MEADOW', top='B_DRY_GRASS', sub='B_SILT', grass=0.35, trees=0.01, spawn=False)
B('CHALK_DOWNS','chalk downland','MEADOW', sub='B_LIMESTONE', soil=1, trees=0.05, grass=0.35)
B('LIMESTONE_PAVEMENT','limestone pavement','HEATH', top='B_LIMESTONE', sub='B_LIMESTONE', soil=0, trees=0.05, grass=0.1, spawn=False)
B('HEDGEROW','hedgerow country','MEADOW', trees=0.35, grass=0.45)
B('TEMPERATE_RAINFOREST','temperate rainforest','FOREST', top='B_MOSS', leaf='B_NEEDLES', trees=1.4, mush=0.03, grass=0.35, spawn=False)
B('FERN_GULLY','fern gully','FOREST', top='B_MOSS', trees=0.9, grass=0.6, spawn=False)
B('FAIRY_MEADOW','fairy-ring meadow','MEADOW', mush=0.05)
B('TEMPERATE_HIGHLAND_FOREST','temperate highland forest','HIGHLAND', leaf='B_LEAVES', trees=0.9)
B('RIVER_FLOODPLAIN','river floodplain','MEADOW', sub='B_SILT', leaf='B_WILLOW_LEAVES', trees=0.25, grass=0.5)
B('RIPARIAN_WOODLAND','riparian woodland','FOREST', sub='B_SILT', leaf='B_WILLOW_LEAVES', trees=0.8)
B('WILD_ORCHARD','wild orchard','MEADOW', sub='B_LOAM', leaf='B_LEAVES', trees=0.4)
B('LOESS_HILLS','loess hills','MEADOW', sub='B_SILT', soil=6, trees=0.05, top='B_DRY_GRASS', spawn=False)
B('BADLANDS','badlands','DESERT', top='B_CLAY', sub='B_SHALE', soil=2, grass=0.05)
B('COPPICE_WOOD','coppice wood','FOREST', trees=1.2)
B('WET_MEADOW','wet meadow','MEADOW', sub='B_CLAY', top='B_LUSH_GRASS', grass=0.6, trees=0.05, spawn=False)
B('FEN','fen','MARSH', top='B_PEAT', trees=0.1)
B('TEMPERATE_SWAMP','temperate swamp','MARSH', leaf='B_WILLOW_LEAVES', trees=0.9, top='B_MUD')
B('REED_BED','reed bed','MARSH', top='B_MUD', trees=0.02, grass=0.5)
B('TEMPERATE_CLIFFS','temperate coast cliffs','MEADOW', trees=0.02, grass=0.3, spawn=False)
B('SALT_MARSH','salt marsh','MARSH', top='B_MUD', sub='B_SILT', trees=0)
B('COASTAL_DUNES','coastal dunes','DESERT', soil=4, grass=0.3)
B('MACHAIR','machair','MEADOW', sub='B_SAND', grass=0.6, trees=0, spawn=False)
# 4. warm and subtropical
B('MEDITERRANEAN','mediterranean scrub','SAVANNA', top='B_GRASS', sub='B_CLAY_SOIL', leaf='B_LEAVES', trees=0.25, grass=0.3)
B('CHAPARRAL','chaparral','SAVANNA', top='B_DRY_GRASS', sub='B_REGOLITH', leaf='B_LEAVES', trees=0.12, grass=0.45)
B('CORK_OAK','cork oak woodland','SAVANNA', top='B_DRY_GRASS', sub='B_SAND', leaf='B_LEAVES', trees=0.45, pure=True)
B('LAUREL_FOREST','laurel forest','WARM_FOREST', top='B_MOSS', trees=1.3, mush=0.02)
B('SUBTROPICAL_EVERGREEN','subtropical evergreen forest','WARM_FOREST', trees=1.3)
B('BAMBOO_FOREST','bamboo forest','WARM_FOREST', leaf='B_JUNGLE_LEAVES', trees=1.4, grass=0.1)
B('CYPRESS_SWAMP','cypress swamp','MARSH', top='B_MUD', leaf='B_NEEDLES', trees=0.9, pure=True)
B('BAYOU','bayou','MARSH', top='B_MUD', leaf='B_WILLOW_LEAVES', trees=0.6)
B('PINE_SAVANNA','pine savanna','SAVANNA', top='B_SANDY_GRASS', sub='B_SAND', leaf='B_NEEDLES', trees=0.3, pure=True)
B('SUBTROPICAL_GRASSLAND','subtropical grassland','SAVANNA', top='B_GRASS', trees=0.05, grass=0.6)
B('WARM_STEPPE','warm steppe','SAVANNA', top='B_DRY_GRASS', sub='B_SILT', trees=0.01, grass=0.45)
B('RED_ROCK','red rock country','DESERT', top='B_RED_SANDSTONE', sub='B_RED_SANDSTONE', soil=1, grass=0.1)
B('MESA_COUNTRY','mesa country','DESERT', top='B_RED_SANDSTONE', sub='B_SANDSTONE', soil=1, grass=0.08)
B('CANYONLANDS','canyonlands','DESERT', top='B_SANDSTONE', sub='B_SANDSTONE', soil=1, grass=0.08)
B('HOODOO_VALLEY','hoodoo valley','DESERT', top='B_CLAY', sub='B_SANDSTONE', soil=1, grass=0.05)
B('JUNIPER_WOODLAND','juniper woodland','SAVANNA', top='B_DRY_GRASS', sub='B_REGOLITH', leaf='B_NEEDLES', trees=0.25, pure=True)
B('OAK_PINE_HIGHLANDS','oak-pine highlands','HIGHLAND', leaf='0', trees=0.9)
B('CLOUD_FOREST','cloud forest','WARM_FOREST', top='B_MOSS', trees=1.3, mush=0.03, grass=0.4)
B('TERRACED_HILLS','terraced hills','MEADOW', top='B_LUSH_GRASS', sub='B_CLAY_SOIL', trees=0.1, grass=0.6, spawn=False)
B('KARST_TOWERS','karst towers','WARM_FOREST', trees=1.0)
B('WARM_FLOODPLAIN','warm floodplain','WARM_FOREST', sub='B_SILT', leaf='B_WILLOW_LEAVES', trees=0.4, grass=0.45)
B('OLIVE_HILLS','olive hills','SAVANNA', top='B_DRY_GRASS', sub='B_LIMESTONE', soil=1, leaf='B_LEAVES', trees=0.2)
B('WILD_VINES','wild vineyard slopes','SAVANNA', top='B_GRASS', sub='B_REGOLITH', leaf='B_LEAVES', trees=0.1)
B('LAVENDER_FIELDS','lavender fields','SAVANNA', top='B_DRY_GRASS', sub='B_LIMESTONE', trees=0.02, grass=0.6)
B('SUNFLOWER_PLAINS','sunflower plains','MEADOW', sub='B_LOAM', trees=0.02, grass=0.6, spawn=False)
B('WARM_HEATH','warm heath','HEATH', top='B_SANDY_GRASS', leaf='B_NEEDLES', trees=0.2)
B('WARM_COAST','warm coast','DESERT', soil=4, leaf='B_PALM_LEAVES', trees=0.1, grass=0.2)
B('LAGOON_COAST','lagoon coast','DESERT', soil=4, leaf='B_PALM_LEAVES', trees=0.05)
B('MANGROVE','mangrove forest','MARSH', top='B_MUD', sub='B_SILT', leaf='B_WILLOW_LEAVES', trees=1.1)
B('ESTUARY_FLATS','estuary flats','MARSH', top='B_MUD', sub='B_SILT', trees=0)
B('SEA_STACK_COAST','sea-stack coast','MEADOW', trees=0, grass=0.2, spawn=False)
B('WARM_REEF','warm reef shallows','MEADOW', spawn=False)
B('SEAGRASS_MEADOW','seagrass meadow','MEADOW', spawn=False)
B('KELP_FOREST','kelp forest','MEADOW', spawn=False)
B('ROCKY_INTERTIDAL','rocky intertidal','MEADOW', top='B_GRAVEL', trees=0, spawn=False)
# 5. tropical
B('TROPICAL_RAINFOREST','tropical rainforest','WARM_FOREST', sub='B_LATERITE', leaf='B_JUNGLE_LEAVES', trees=1.5, grass=0.35)
B('LOWLAND_JUNGLE','lowland jungle','WARM_FOREST', leaf='B_JUNGLE_LEAVES', trees=1.3)
B('FLOODED_FOREST','flooded forest','MARSH', top='B_MUD', leaf='B_JUNGLE_LEAVES', trees=1.0)
B('TROPICAL_SWAMP','tropical swamp forest','MARSH', top='B_PEAT', leaf='B_PALM_LEAVES', trees=0.8)
B('MONSOON_FOREST','monsoon forest','WARM_FOREST', leaf='B_LEAVES', trees=1.0, top='B_DRY_GRASS')
B('TROPICAL_DRY_FOREST','tropical dry forest','SAVANNA', top='B_DRY_GRASS', sub='B_CLAY_SOIL', leaf='B_LEAVES', trees=0.6)
B('TREE_SAVANNA','tree savanna','SAVANNA', trees=0.4)
B('BAOBAB_SAVANNA','baobab savanna','SAVANNA', sub='B_CLAY_SOIL', trees=0.12)
B('TERMITE_PLAINS','termite mound plains','SAVANNA', sub='B_CLAY_SOIL', trees=0.06)
B('TROPICAL_GRASSLAND','tropical grassland','SAVANNA', top='B_GRASS', trees=0.08, grass=0.6)
B('FLOODED_GRASSLAND','flooded grassland','MARSH', top='B_MUD', trees=0.02, grass=0.55)
B('PALM_GROVE','palm grove','DESERT', top='B_SANDY_GRASS', soil=4, leaf='B_PALM_LEAVES', trees=0.6, grass=0.3)
B('TROPICAL_COAST','tropical coast','DESERT', soil=4, leaf='B_PALM_LEAVES', trees=0.15)
B('CORAL_ATOLL','coral atoll','DESERT', soil=4, leaf='B_PALM_LEAVES', trees=0.3)
B('CORAL_REEF','coral reef','MEADOW', spawn=False)
B('VOLCANIC_JUNGLE','volcanic jungle','WARM_FOREST', sub='B_ASH', leaf='B_JUNGLE_LEAVES', trees=1.3)
B('TEPUI','tepui','HIGHLAND', top='B_SANDSTONE', sub='B_SANDSTONE', soil=1, leaf='B_JUNGLE_LEAVES', trees=0.3)
B('TROPICAL_HIGHLAND','tropical highland','HIGHLAND', leaf='B_JUNGLE_LEAVES', trees=0.8)
B('PARAMO','paramo','ALPINE', top='B_DRY_GRASS', sub='B_PEAT', grass=0.6, trees=0)
B('BAMBOO_HIGHLAND','bamboo highland','HIGHLAND', leaf='B_JUNGLE_LEAVES', trees=1.2)
B('JUNGLE_RIVER','jungle river','WARM_FOREST', top='B_MUD', sub='B_SILT', leaf='B_JUNGLE_LEAVES', trees=1.0)
B('WATERFALL_GORGE','waterfall gorge','WARM_FOREST', top='B_MOSS', trees=0.8)
B('CENOTE_JUNGLE','cenote jungle','WARM_FOREST', sub='B_LIMESTONE', leaf='B_JUNGLE_LEAVES', trees=1.2)
B('KARST_JUNGLE','karst jungle','WARM_FOREST', sub='B_LIMESTONE', leaf='B_JUNGLE_LEAVES', trees=1.2)
B('KERANGAS','tropical heath','HEATH', top='B_SAND', sub='B_SAND', leaf='B_JUNGLE_LEAVES', trees=0.3)
B('MANGROVE_DELTA','mangrove delta','MARSH', top='B_MUD', sub='B_SILT', leaf='B_WILLOW_LEAVES', trees=1.0)
B('TROPICAL_LAGOON','tropical lagoon','DESERT', soil=4, leaf='B_PALM_LEAVES', trees=0.1)
B('BLUE_HOLE_SEA','blue hole sea','MEADOW', spawn=False)
B('SPICE_FOREST','spice forest','WARM_FOREST', leaf='B_JUNGLE_LEAVES', trees=1.2)
# 6. dry lands
B('DUNE_SEA','dune sea','DESERT', grass=0.02)
B('HAMADA','rocky desert','DESERT', top='0', sub='0', soil=0, grass=0.04)
B('REG','gravel desert','DESERT', top='B_GRAVEL', sub='B_SAND', soil=2, grass=0.04)
B('CACTUS_DESERT','cactus desert','DESERT', grass=0.3)
B('JOSHUA_SCRUB','joshua scrub','DESERT', top='B_GRAVEL', sub='B_SAND', soil=3, grass=0.25)
B('SAGEBRUSH','sagebrush steppe','DESERT', top='B_DRY_GRASS', sub='B_SILT', soil=3, grass=0.45)
B('SALT_FLAT','salt flat','DESERT', top='B_SALT', sub='B_SAND', soil=2, grass=0)
B('PLAYA','playa','DESERT', top='B_CLAY', sub='B_SILT', soil=3, grass=0)
B('SALT_LAKE','salt lake','DESERT', top='B_SALT', sub='B_CLAY', soil=2, grass=0)
B('OASIS','oasis','DESERT', top='B_GRASS', sub='B_SAND', soil=4, leaf='B_PALM_LEAVES', trees=0.6, grass=0.4)
B('WADI','wadi','DESERT', top='B_GRAVEL', sub='B_SAND', soil=3, grass=0.2)
B('DESERT_BADLANDS','desert badlands','DESERT', top='B_CLAY', sub='B_SHALE', soil=2, grass=0.02)
B('YARDANG_FIELD','yardang field','DESERT', grass=0.01)
B('DESERT_MESAS','desert mesas','DESERT', top='B_SANDSTONE', sub='B_RED_SANDSTONE', soil=1, grass=0.03)
B('RED_DESERT','red desert','DESERT', sub='B_RED_SANDSTONE', grass=0.05)
B('WHITE_SANDS','white sand desert','DESERT', top='B_GYPSUM', sub='B_GYPSUM', soil=4, grass=0.02)
B('BLACK_SANDS','black sand desert','DESERT', top='B_BLACK_SAND', sub='B_BLACK_SAND', soil=4, grass=0.02)
B('FOG_DESERT','fog desert','DESERT', grass=0.15)
B('SKELETON_COAST','skeleton coast','DESERT', grass=0.02)
B('DESERT_CANYONS','desert canyons','DESERT', top='B_SANDSTONE', sub='B_SANDSTONE', soil=1, grass=0.03)
B('SEMI_DESERT','semi-desert scrub','DESERT', top='B_GRAVEL', sub='B_SAND', soil=3, grass=0.4)
B('THORNBUSH','thornbush','SAVANNA', top='B_DRY_GRASS', sub='B_CLAY_SOIL', trees=0.15, grass=0.4)
B('STEPPE','steppe','MEADOW', top='B_DRY_GRASS', sub='B_SILT', trees=0.01, grass=0.6, spawn=False)
B('COLD_DESERT','cold desert','DESERT', top='B_GRAVEL', sub='B_SAND', soil=3, grass=0.1)
B('DUST_BOWL','dust bowl plains','DESERT', top='B_SILT', sub='B_SILT', soil=5, grass=0.05)
# 7. volcanic
B('ACTIVE_VOLCANO','active volcano','ROCKY_PEAKS', top='B_SCORIA', sub='B_SCORIA', soil=2)
B('LAVA_FIELD','lava field','DESERT', top='B_PAHOEHOE', sub='B_AA', soil=3, grass=0)
B('ASH_PLAINS','ash plains','DESERT', top='B_ASH', sub='B_ASH', soil=4, grass=0.1)
B('VOLCANIC_HIGHLAND','volcanic highland','HIGHLAND', sub='B_TUFF')
B('GEYSER_BASIN','geyser basin','DESERT', top='B_TRAVERTINE', sub='B_TRAVERTINE', soil=2, grass=0.05)
B('FUMAROLE_FIELD','fumarole field','DESERT', top='B_SULFUR', sub='B_TUFF', soil=2, grass=0)
B('MUD_POT_FLATS','mud pot flats','MARSH', top='B_MUD', sub='B_CLAY', trees=0)
B('CALDERA_LAKE','caldera lake','FOREST', sub='B_TUFF', spawn=False)
B('BASALT_COLUMNS','basalt columns','HEATH', top='B_COLUMN_BASALT', sub='B_BASALT', soil=0, trees=0.05, grass=0.1, spawn=False)
B('OBSIDIAN_FIELDS','obsidian fields','DESERT', top='B_PUMICE', sub='B_OBSIDIAN', soil=2, grass=0)
B('VOLCANIC_ISLAND','volcanic island','WARM_FOREST', sub='B_ASH', leaf='B_PALM_LEAVES', trees=0.5)
B('CINDER_FIELD','cinder cone field','DESERT', top='B_SCORIA', sub='B_SCORIA', soil=3, grass=0.05)
# 8. ocean
B('SHALLOW_SEA','shallow sea','MEADOW', spawn=False)
B('SANDBAR_SHOALS','sandbar shoals','DESERT')
B('CONTINENTAL_SHELF','continental shelf','MEADOW', spawn=False)
B('CONTINENTAL_SLOPE','continental slope','MEADOW', spawn=False)
B('ABYSSAL_PLAIN','abyssal plain','MEADOW', spawn=False)
B('OCEAN_TRENCH','ocean trench','MEADOW', spawn=False)
B('MID_OCEAN_RIDGE','mid-ocean ridge','MEADOW', spawn=False)
B('SEAMOUNT','seamount','MEADOW', spawn=False)
B('NODULE_FIELD','nodule field','MEADOW', spawn=False)
B('COLD_SEEP','cold seep','MEADOW', spawn=False)
B('SUBMARINE_CANYON','submarine canyon','MEADOW', spawn=False)
B('WARM_OCEAN','warm ocean','MEADOW', spawn=False)
B('COLD_OCEAN','cold ocean','MEADOW', spawn=False)
B('WHALE_FALL_GROUNDS','whale-fall grounds','MEADOW', spawn=False)
# 9. rare and strange
B('ROCK_SPIKES','weird rock spikes','ROCKY_PEAKS')
B('PETRIFIED_FOREST','petrified forest','DESERT', top='B_DRY_GRASS', sub='B_ASH', soil=3, grass=0.1)
B('CRATER_FIELD','crater field','DESERT', top='B_GRAVEL', sub='B_IMPACT_GLASS', soil=2, grass=0.05)
B('CRYSTAL_FLATS','crystal flats','DESERT', top='B_SELENITE', sub='B_GYPSUM', soil=2, grass=0)
B('GLASS_DESERT','glass desert','DESERT', top='B_SAND', sub='B_IMPACT_GLASS', grass=0)
B('SINKHOLE_FOREST','giant sinkhole forest','WARM_FOREST', top='B_MOSS', leaf='B_JUNGLE_LEAVES', trees=1.3)
B('FOSSIL_BADLANDS','fossil badlands','DESERT', top='B_CLAY', sub='B_SHALE', soil=2, grass=0.03)
B('TAR_PIT_PLAIN','tar pit plain','SAVANNA', top='B_DRY_GRASS', sub='B_DIRT', trees=0.03)
B('REACTOR_VALLEY','reactor valley','DESERT', top='B_SAND', sub='B_SANDSTONE', soil=2, grass=0.05)
B('BONSAI_CLIFFS','bonsai cliffs','HIGHLAND', top='B_MOSS', trees=0.4)
B('FLOATING_ROCKS','floating-rock highlands','HIGHLAND', top='B_MOSS', trees=0.3)
B('GLOW_MUSHROOM_MARSH','glowing mushroom marsh','MUSHROOM', top='B_MYCELIUM', sub='B_MUD', trees=0.6)
B('RAINBOW_HILLS','rainbow hills','DESERT', top='B_RED_SANDSTONE', sub='B_CLAY', soil=2, grass=0.02)
B('GIANT_TREE_GROVE','giant tree grove','FOREST', top='B_MOSS', leaf='B_NEEDLES', trees=1.5, spawn=False)

assert len(L) < 255
def colour(e, name, base):
    r, g, b = BASES[base]['rgb']
    if e in OLD: return r, g, b
    hv = hashlib.md5(name.encode()).digest()
    j = lambda c, k: max(0, min(255, c + (hv[k] % 61) - 30))
    return j(r, 0), j(g, 1), j(b, 2)
out = ['#pragma once',
 '// Generated by tools/biomes_gen.py: do not edit by hand (edit the list there and run it).',
 '// The biomes: ids and what each is made of. Gen::biome (gen.cpp) picks one by climate, height zone, coast,',
 '// wetland, volcanism, rock and the rare districts. Each has a base, one of the first 15 (the original biomes),',
 "// whose ways it shares in the generator (marsh reeds and willows, desert sand, savanna acacias, heath heather...).",
 '// Ground: top and sub blocks (0 = the bedrock shows), soil depth (-1 = default 3-4), trees (density multiplier,',
 '// leaf block or 0 = mixed oak/birch; pure: no other kinds mixed in), grass cover, floor mushrooms, sticks.',
 '#include "blocks.h"', '#include <cstdint>', '',
 'enum Biome : uint8_t {']
ids = [e for e, *_ in L]
for i in range(0, len(ids), 6): out.append('    ' + ', '.join('BI_' + e for e in ids[i:i + 6]) + ',')
out += ['    BI_COUNT', '};', '',
 'enum BiomeGate : uint8_t { GATE_NONE, GATE_RARE };', '',
 'struct BiomeDef {', '    uint8_t id;', '    const char* name;', '    uint8_t r, g, b;  // map colour',
 '    float tLo, tHi, mLo, mHi, hLo, hHi;  // (unused since the picking became code; kept for the tools)',
 '    uint8_t gate;', '    uint8_t top, sub;', '    int8_t soil;', '    float trees;', '    uint8_t leaf;',
 '    float grass, mushrooms;', '    bool sticks;', '    bool spawnOk;  // the start may be here', '    uint8_t base;  // the original biome whose ways it shares',
 '    bool pure;     // its trees are all its own kind', '};', '',
 'constexpr float BI_ANY_LO = -1e9f, BI_ANY_HI = 1e9f;', '',
 'inline const BiomeDef BIOME_RULES[] = {']
for e, name, base, o in L:
    d = dict(BASES[base]); d.update(o)
    r, g, b = colour(e, name, base)
    f = lambda v: (repr(v) + 'f') if isinstance(v, float) else str(v)
    out.append('    {BI_%s, "%s", %d, %d, %d, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, BI_ANY_LO, BI_ANY_HI, GATE_NONE, %s, %s, %d, %s, %s, %s, %s, %s, %s, BI_%s, %s},' % (
        e, name, r, g, b, d['top'], d['sub'], d['soil'], f(float(d['trees'])), d['leaf'], f(float(d['grass'])), f(float(d['mush'])),
        'true' if d['sticks'] else 'false', 'true' if d['spawn'] else 'false', base, 'true' if d.get('pure') else 'false'))
out += ['};', 'constexpr int BIOME_RULE_COUNT = sizeof(BIOME_RULES) / sizeof(BIOME_RULES[0]);', '',
 '// One definition per biome id.', 'inline const BiomeDef& biomeDef(int id) {',
 '    if (id < 0 || id >= BI_COUNT) id = BI_MEADOW;', '    return BIOME_RULES[id];', '}',
 "// The original biome whose ways this one shares", 'inline int biomeBase(int id) { return biomeDef(id).base; }', '']
p = os.path.join(os.path.dirname(__file__), '..', 'src', 'biomes.h')
open(p, 'w').write('\n'.join(out))
print('wrote %s: %d biomes' % (p, len(L)))

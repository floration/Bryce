# The plant roster added in v48: tree species (bark and foliage), shrubs and flowers.
# Run: python tools/plants.py  -> rewrites the marked plant sections of src/blocks.h and src/blocks.cpp.
# tools/atlas.py imports this file to paint the textures (tiles from PLANT_TILE0 on).
import os, re
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PLANT_TILE0 = 256
# (tiles 484-943 hold the mob textures and icons, so the names from N_TILE1 on start again at PLANT_TILE2)
N_TILE1 = 228
PLANT_TILE2 = 944
def tile_of(i): return PLANT_TILE0 + i if i < N_TILE1 else PLANT_TILE2 + i - N_TILE1

# bark: (id, name, base texture 'log' or 'birch', colour ramp dark..light)
BARK = [
    ('SPRUCE', 'Spruce log', 'log', [(52, 40, 34), (72, 56, 46), (94, 74, 60)]),
    ('CEDAR', 'Cedar log', 'log', [(110, 56, 40), (138, 74, 52), (164, 96, 68)]),
    ('REDWOOD', 'Redwood log', 'log', [(96, 36, 24), (128, 52, 34), (156, 70, 46)]),
    ('CYPRESS', 'Cypress log', 'log', [(96, 84, 72), (122, 108, 94), (146, 132, 116)]),
    ('MAPLE', 'Maple log', 'log', [(78, 66, 56), (102, 88, 74), (126, 110, 94)]),
    ('BEECH', 'Beech log', 'birch', [(120, 120, 114), (142, 142, 136), (164, 164, 158), (180, 180, 174)]),
    ('CHERRY', 'Cherry log', 'birch', [(70, 34, 32), (96, 48, 44), (122, 64, 56), (144, 84, 72)]),
    ('OLIVE', 'Olive log', 'log', [(90, 88, 78), (116, 112, 100), (140, 136, 122)]),
    ('CORK', 'Cork oak log', 'log', [(150, 90, 50), (176, 112, 66), (200, 136, 86)]),
    ('EUCALYPTUS', 'Eucalyptus log', 'birch', [(170, 160, 140), (196, 188, 168), (216, 210, 194), (232, 228, 214)]),
    ('BAOBAB', 'Baobab log', 'birch', [(126, 110, 104), (148, 132, 124), (168, 152, 142), (184, 170, 160)]),
    ('MANGROVE', 'Mangrove log', 'log', [(64, 50, 40), (86, 68, 54), (108, 86, 68)]),
    ('JOSHUA', 'Joshua tree log', 'log', [(84, 70, 50), (110, 94, 66), (136, 118, 86)]),
    ('DRAGON', 'Dragon tree log', 'birch', [(150, 146, 130), (172, 168, 152), (190, 186, 170), (204, 200, 186)]),
    ('MAHOGANY', 'Mahogany log', 'log', [(86, 40, 26), (112, 56, 36), (138, 74, 48)]),
    ('ASPEN', 'Aspen log', 'birch', [(150, 160, 140), (190, 200, 184), (214, 222, 208), (232, 238, 226)]),
    ('JUNIPER', 'Juniper log', 'log', [(100, 60, 44), (128, 80, 58), (152, 100, 74)]),
    ('RUBBER', 'Rubber tree log', 'birch', [(110, 100, 84), (132, 122, 104), (152, 142, 122), (168, 158, 138)]),
    ('TEAK', 'Teak log', 'log', [(96, 70, 44), (122, 92, 58), (148, 114, 74)]),
    ('KAPOK', 'Kapok log', 'birch', [(120, 126, 110), (142, 148, 130), (160, 166, 148), (176, 182, 164)]),
    ('BANANA', 'Banana stem', 'birch', [(70, 110, 50), (90, 132, 62), (110, 152, 76), (130, 170, 92)]),
    ('POPLAR', 'Poplar log', 'birch', [(110, 116, 100), (136, 142, 124), (160, 166, 148), (180, 186, 168)]),
    ('ALDER', 'Alder log', 'log', [(64, 60, 56), (86, 80, 74), (108, 102, 94)]),
    ('APPLE', 'Apple log', 'log', [(80, 60, 46), (104, 80, 62), (128, 100, 78)]),
    ('HAZEL', 'Hazel log', 'birch', [(96, 76, 58), (118, 96, 74), (138, 114, 90), (156, 132, 106)]),
]
# foliage: (id, name, base texture 'leaves' or 'needles', ramp)
LEAF = [
    ('SPRUCE_NEEDLES', 'Spruce needles', 'needles', [(20, 52, 44), (30, 68, 56), (40, 84, 68), (52, 100, 80)]),
    ('FIR_NEEDLES', 'Fir needles', 'needles', [(16, 60, 34), (24, 78, 44), (34, 96, 54), (46, 112, 64)]),
    ('LARCH_NEEDLES', 'Larch needles', 'needles', [(84, 126, 44), (104, 148, 56), (124, 168, 70), (146, 186, 86)]),
    ('CEDAR_LEAVES', 'Cedar foliage', 'needles', [(48, 80, 70), (62, 98, 86), (78, 116, 100), (96, 134, 116)]),
    ('REDWOOD_NEEDLES', 'Redwood needles', 'needles', [(26, 64, 30), (36, 82, 38), (48, 100, 46), (62, 116, 56)]),
    ('CYPRESS_LEAVES', 'Cypress foliage', 'needles', [(46, 66, 30), (60, 82, 38), (76, 100, 48), (92, 116, 60)]),
    ('MAPLE_LEAVES', 'Maple leaves', 'leaves', [(50, 110, 30), (66, 132, 38), (84, 152, 48), (104, 170, 60), (124, 186, 74)]),
    ('BEECH_LEAVES', 'Beech leaves', 'leaves', [(70, 120, 30), (90, 142, 38), (112, 162, 48), (134, 180, 60), (154, 196, 76)]),
    ('CHERRY_BLOSSOM', 'Cherry blossom', 'leaves', [(186, 110, 140), (210, 140, 168), (230, 170, 192), (244, 198, 214), (252, 222, 232)]),
    ('OLIVE_LEAVES', 'Olive leaves', 'leaves', [(84, 96, 70), (106, 118, 90), (128, 140, 112), (150, 160, 134), (170, 178, 156)]),
    ('EUCALYPTUS_LEAVES', 'Eucalyptus leaves', 'leaves', [(60, 96, 90), (78, 116, 108), (98, 136, 126), (120, 154, 144), (142, 172, 162)]),
    ('MANGROVE_LEAVES', 'Mangrove leaves', 'leaves', [(24, 72, 30), (34, 92, 38), (46, 110, 48), (60, 128, 58), (76, 144, 70)]),
    ('JOSHUA_LEAVES', 'Joshua tree spikes', 'needles', [(90, 110, 50), (110, 130, 62), (130, 150, 76), (150, 168, 92)]),
    ('DRAGON_LEAVES', 'Dragon tree leaves', 'needles', [(30, 70, 40), (42, 88, 50), (56, 106, 62), (72, 122, 76)]),
    ('ASPEN_LEAVES', 'Aspen leaves', 'leaves', [(90, 140, 50), (110, 160, 62), (132, 178, 76), (152, 194, 92), (172, 208, 110)]),
    ('JUNIPER_LEAVES', 'Juniper foliage', 'needles', [(50, 84, 78), (64, 100, 92), (80, 116, 106), (100, 134, 122)]),
    ('TREE_FERN_FRONDS', 'Tree fern fronds', 'leaves', [(40, 120, 40), (56, 142, 50), (74, 162, 62), (94, 180, 76), (116, 196, 92)]),
    ('RUBBER_LEAVES', 'Rubber tree leaves', 'leaves', [(18, 64, 30), (26, 84, 40), (36, 102, 50), (50, 120, 62), (66, 138, 76)]),
    ('TEAK_LEAVES', 'Teak leaves', 'leaves', [(70, 100, 30), (88, 120, 40), (108, 140, 50), (128, 158, 62), (146, 172, 76)]),
    ('BANANA_LEAVES', 'Banana leaves', 'leaves', [(60, 140, 40), (80, 162, 52), (100, 180, 64), (124, 196, 80), (146, 210, 98)]),
    ('POPLAR_LEAVES', 'Poplar leaves', 'leaves', [(60, 110, 40), (78, 130, 50), (98, 150, 62), (120, 168, 76), (140, 184, 92)]),
    ('ALDER_LEAVES', 'Alder leaves', 'leaves', [(30, 80, 30), (42, 98, 40), (56, 116, 50), (72, 132, 62), (90, 148, 76)]),
    ('APPLE_LEAVES', 'Apple leaves', 'leaves', [(50, 100, 34), (66, 120, 44), (84, 140, 54), (104, 158, 66), (124, 174, 80)]),
    ('HAZEL_LEAVES', 'Hazel leaves', 'leaves', [(66, 112, 36), (84, 132, 46), (104, 150, 58), (124, 168, 72), (144, 182, 88)]),
    ('COCONUT_FRONDS', 'Coconut palm fronds', 'leaves', [(60, 120, 30), (76, 142, 40), (94, 160, 52), (114, 178, 66), (134, 192, 82)]),
]
# shrubs: (id, name, kind, colours, dots)  kind: bush (rounded), twigs (upright strands), spikes, rosette, dome, reeds
SHRUB = [
    ('GORSE', 'Gorse', 'bush', [(56, 96, 40), (70, 112, 48), (46, 82, 34)], [(250, 210, 40), (240, 190, 30)]),
    ('BROOM', 'Broom', 'twigs', [(70, 120, 40), (86, 140, 50), (60, 104, 36)], [(250, 220, 50)]),
    ('ROSEMARY', 'Rosemary', 'twigs', [(90, 110, 90), (110, 130, 106), (76, 96, 78)], [(140, 150, 220)]),
    ('LAVENDER', 'Lavender', 'spikes', [(110, 130, 100), (96, 116, 88)], [(150, 110, 200), (130, 90, 180), (170, 130, 220)]),
    ('SAGEBRUSH', 'Sagebrush', 'bush', [(140, 150, 130), (160, 170, 150), (120, 130, 112)], None),
    ('CREOSOTE', 'Creosote bush', 'twigs', [(90, 104, 50), (108, 122, 60), (78, 90, 44)], [(240, 220, 60)]),
    ('BLUEBERRY', 'Blueberry', 'bush', [(50, 100, 46), (64, 118, 56), (40, 86, 40)], [(60, 70, 160), (80, 90, 190)]),
    ('HAWTHORN', 'Hawthorn', 'bush', [(56, 104, 40), (70, 120, 50), (46, 90, 34)], [(250, 250, 240), (240, 230, 230)]),
    ('HOLLY', 'Holly', 'bush', [(24, 70, 34), (32, 86, 42), (18, 58, 28)], [(210, 30, 30)]),
    ('RHODODENDRON', 'Rhododendron', 'bush', [(30, 80, 40), (40, 96, 50), (24, 66, 34)], [(210, 60, 150), (230, 100, 180), (190, 50, 130)]),
    ('SALTBUSH', 'Saltbush', 'bush', [(130, 150, 150), (150, 170, 168), (112, 130, 130)], None),
    ('THORNBUSH', 'Thornbush', 'twigs', [(110, 86, 60), (130, 104, 74), (90, 70, 48)], [(90, 120, 50)]),
    ('DWARF_WILLOW', 'Dwarf willow', 'dome', [(90, 130, 60), (106, 146, 72), (76, 114, 50)], [(230, 220, 160)]),
    ('GIANT_ROSETTE', 'Giant rosette', 'rosette', [(150, 170, 140), (170, 188, 160), (130, 150, 120)], [(240, 210, 60)]),
    ('CUSHION_PLANT', 'Cushion plant', 'dome', [(60, 120, 50), (76, 136, 60), (50, 104, 42)], [(250, 250, 250), (240, 180, 220)]),
    ('PAPYRUS', 'Papyrus', 'reeds', [(80, 140, 50), (96, 158, 60), (66, 120, 42)], [(130, 180, 70)]),
    ('TEA_BUSH', 'Tea bush', 'bush', [(30, 90, 36), (42, 108, 46), (24, 76, 30)], None),
    ('BAMBOO', 'Bamboo', 'reeds', [(110, 160, 60), (130, 178, 72), (94, 140, 50)], [(70, 130, 40)]),
    ('RASPBERRY', 'Raspberry canes', 'twigs', [(70, 120, 50), (86, 140, 60), (60, 100, 44)], [(220, 40, 70), (200, 30, 60)]),
    ('BLACKBERRY', 'Bramble', 'bush', [(40, 90, 36), (54, 108, 46), (34, 76, 30)], [(40, 20, 50), (90, 20, 40)]),
    ('CRANBERRY', 'Cranberry', 'dome', [(60, 100, 50), (76, 116, 60), (50, 86, 42)], [(200, 20, 40)]),
    ('HIBISCUS', 'Hibiscus', 'bush', [(40, 110, 40), (54, 128, 50), (32, 96, 34)], [(230, 40, 80), (250, 90, 120)]),
    ('OLEANDER', 'Oleander', 'bush', [(60, 100, 60), (76, 118, 72), (50, 86, 50)], [(250, 160, 190), (250, 250, 250)]),
    ('ALOE', 'Aloe', 'rosette', [(90, 140, 110), (110, 160, 126), (76, 120, 96)], [(240, 120, 40)]),
]
# flowers: (id, name, kind, petal colours, stem)  kind: cups (round heads), spikes (tall racemes), bells, big (one large head), tufts, low
FLOWER = [
    ('POPPY', 'Poppies', 'cups', [(220, 40, 30), (240, 60, 40)]),
    ('CORNFLOWER', 'Cornflowers', 'cups', [(70, 110, 230), (90, 130, 240)]),
    ('BLUEBELL', 'Bluebells', 'bells', [(90, 90, 210), (110, 110, 230)]),
    ('DAISY', 'Daisies', 'cups', [(250, 250, 250), (240, 240, 236)]),
    ('LUPINE', 'Lupines', 'spikes', [(120, 90, 210), (150, 110, 230), (200, 120, 200)]),
    ('SUNFLOWER', 'Sunflowers', 'big', [(250, 200, 30), (240, 180, 20)]),
    ('ORCHID', 'Orchids', 'cups', [(230, 120, 200), (250, 160, 220)]),
    ('EDELWEISS', 'Edelweiss', 'low', [(230, 230, 220), (210, 210, 200)]),
    ('GENTIAN', 'Gentians', 'bells', [(40, 60, 200), (60, 80, 220)]),
    ('DESERT_MARIGOLD', 'Desert marigolds', 'cups', [(250, 200, 40), (250, 170, 30)]),
    ('FIREWEED', 'Fireweed', 'spikes', [(220, 60, 150), (240, 90, 170)]),
    ('COTTON_GRASS', 'Cotton grass', 'tufts', [(250, 250, 250), (236, 236, 230)]),
    ('TULIP', 'Wild tulips', 'bells', [(230, 50, 50), (250, 200, 50)]),
    ('BUTTERCUP', 'Buttercups', 'low', [(250, 220, 30), (240, 200, 20)]),
    ('FOXGLOVE', 'Foxgloves', 'spikes', [(200, 90, 170), (220, 120, 190)]),
    ('MARSH_MARIGOLD', 'Marsh marigolds', 'low', [(250, 210, 30), (250, 190, 20)]),
    ('SAXIFRAGE', 'Saxifrage', 'low', [(250, 230, 240), (240, 170, 200)]),
    ('BIRD_OF_PARADISE', 'Birds of paradise', 'big', [(250, 130, 30), (70, 90, 220)]),
    ('PROTEA', 'Proteas', 'big', [(230, 120, 150), (210, 90, 120)]),
    ('IRIS', 'Irises', 'bells', [(120, 70, 200), (150, 100, 220)]),
    ('CLOVER', 'Clover', 'low', [(240, 200, 220), (250, 250, 250)]),
    ('CALIFORNIA_POPPY', 'Golden poppies', 'cups', [(250, 150, 20), (250, 170, 40)]),
    ('ASTER', 'Asters', 'cups', [(170, 120, 230), (190, 140, 240)]),
    ('TIGER_LILY', 'Tiger lilies', 'bells', [(250, 120, 30), (240, 100, 20)]),
    ('PEONY', 'Peonies', 'big', [(240, 150, 180), (250, 190, 210)]),
    ('FORGET_ME_NOT', 'Forget-me-nots', 'low', [(110, 160, 250), (140, 180, 250)]),
    ('PRIMROSE', 'Primroses', 'low', [(250, 240, 150), (250, 230, 120)]),
    ('WINDFLOWER', 'Windflowers', 'cups', [(250, 250, 250), (210, 160, 230)]),
    ('YARROW', 'Yarrow', 'tufts', [(240, 236, 220), (230, 200, 210)]),
    ('HEATH_ORCHID', 'Spotted orchids', 'spikes', [(220, 170, 230), (200, 140, 210)]),
]

# saplings: one per foliage (id, name, foliage colour, stem colour)
SAPLING = [
    ('OAK_SAPLING', 'Oak sapling', (70, 120, 40), (90, 66, 40)), ('BIRCH_SAPLING', 'Birch sapling', (110, 146, 54), (200, 200, 190)),
    ('PINE_SAPLING', 'Pine sapling', (40, 90, 50), (90, 66, 40)), ('ACACIA_SAPLING', 'Acacia sapling', (120, 140, 52), (120, 104, 90)),
    ('JUNGLE_SAPLING', 'Jungle sapling', (40, 112, 36), (84, 62, 34)), ('WILLOW_SAPLING', 'Willow sapling', (134, 162, 76), (90, 66, 40)),
    ('PALM_SAPLING', 'Palm sapling', (72, 156, 50), (150, 122, 80)), ('SPRUCE_SAPLING', 'Spruce sapling', (30, 68, 56), (72, 56, 46)),
    ('FIR_SAPLING', 'Fir sapling', (24, 78, 44), (72, 56, 46)), ('LARCH_SAPLING', 'Larch sapling', (104, 148, 56), (90, 66, 40)),
    ('CEDAR_SAPLING', 'Cedar sapling', (62, 98, 86), (138, 74, 52)), ('REDWOOD_SAPLING', 'Redwood sapling', (36, 82, 38), (128, 52, 34)),
    ('CYPRESS_SAPLING', 'Cypress sapling', (60, 82, 38), (122, 108, 94)), ('MAPLE_SAPLING', 'Maple sapling', (84, 152, 48), (102, 88, 74)),
    ('BEECH_SAPLING', 'Beech sapling', (112, 162, 48), (142, 142, 136)), ('CHERRY_SAPLING', 'Cherry sapling', (230, 170, 192), (96, 48, 44)),
    ('OLIVE_SAPLING', 'Olive sapling', (128, 140, 112), (116, 112, 100)), ('CORK_SAPLING', 'Cork oak sapling', (70, 120, 40), (176, 112, 66)),
    ('EUCALYPTUS_SAPLING', 'Eucalyptus sapling', (98, 136, 126), (196, 188, 168)), ('BAOBAB_SAPLING', 'Baobab sapling', (120, 140, 52), (148, 132, 124)),
    ('MANGROVE_SAPLING', 'Mangrove propagule', (46, 110, 48), (86, 68, 54)), ('JOSHUA_SAPLING', 'Joshua tree sapling', (130, 150, 76), (110, 94, 66)),
    ('DRAGON_SAPLING', 'Dragon tree sapling', (56, 106, 62), (172, 168, 152)), ('MAHOGANY_SAPLING', 'Mahogany sapling', (40, 112, 36), (112, 56, 36)),
    ('ASPEN_SAPLING', 'Aspen sapling', (132, 178, 76), (190, 200, 184)), ('JUNIPER_SAPLING', 'Juniper sapling', (80, 116, 106), (128, 80, 58)),
    ('TREE_FERN_SAPLING', 'Tree fern sporeling', (74, 162, 62), (90, 70, 40)), ('RUBBER_SAPLING', 'Rubber tree sapling', (36, 102, 50), (132, 122, 104)),
    ('TEAK_SAPLING', 'Teak sapling', (108, 140, 50), (122, 92, 58)), ('KAPOK_SAPLING', 'Kapok sapling', (40, 112, 36), (142, 148, 130)),
    ('BANANA_SAPLING', 'Banana sucker', (100, 180, 64), (90, 132, 62)), ('POPLAR_SAPLING', 'Poplar sapling', (98, 150, 62), (136, 142, 124)),
    ('ALDER_SAPLING', 'Alder sapling', (56, 116, 50), (86, 80, 74)), ('APPLE_SAPLING', 'Apple sapling', (84, 140, 54), (104, 80, 62)),
    ('HAZEL_SAPLING', 'Hazel sapling', (104, 150, 58), (118, 96, 74)), ('COCONUT_SAPLING', 'Coconut sprout', (94, 160, 52), (150, 120, 80)),
]
# grasses: (id, name, kind, colours, dots)
GRASS = [
    ('SHORT_GRASS', 'Short grass', 'short', [(70, 130, 40), (86, 150, 50), (60, 116, 34)], None),
    ('DOUBLE_GRASS', 'Tall grass (lower)', 'tall', [(70, 130, 40), (86, 150, 50), (60, 116, 34)], None),
    ('DOUBLE_GRASS_TOP', 'Tall grass (upper)', 'tallTop', [(70, 130, 40), (86, 150, 50), (96, 160, 56)], [(170, 160, 100)]),
    ('TUSSOCK', 'Tussock grass', 'tussock', [(150, 150, 80), (130, 130, 66), (170, 166, 96)], None),
    ('SEDGE', 'Sedge', 'blades', [(80, 120, 50), (96, 136, 60), (66, 104, 42)], [(120, 90, 50)]),
    ('PAMPAS', 'Pampas grass', 'plumes', [(110, 130, 70), (96, 116, 60)], [(240, 230, 210), (230, 216, 190)]),
    ('RUSHES', 'Rushes', 'blades', [(50, 100, 40), (60, 116, 46), (44, 90, 36)], [(110, 80, 40)]),
    ('MARRAM', 'Marram grass', 'tussock', [(140, 160, 110), (124, 146, 96), (160, 176, 126)], None),
    ('BUNCHGRASS', 'Bunchgrass', 'tussock', [(170, 150, 90), (150, 132, 76), (186, 166, 104)], None),
    ('WILD_GRAIN', 'Wild grain', 'grain', [(110, 140, 60), (96, 124, 50)], [(220, 196, 110), (200, 176, 90)]),
    ('BAMBOO_SHOOTS', 'Bamboo shoots', 'shoots', [(120, 160, 70), (100, 140, 56)], [(200, 190, 120)]),
]
# wild crops: (id, name, kind, colours, dots)
CROP = [
    ('WILD_WHEAT', 'Wild wheat', 'grain', [(120, 140, 60), (104, 124, 50)], [(220, 190, 100), (230, 206, 120)]),
    ('WILD_BARLEY', 'Wild barley', 'grain', [(110, 136, 64), (96, 120, 54)], [(200, 186, 120), (214, 200, 136)]),
    ('FLAX', 'Flax', 'cups', [(70, 120, 50)], [(120, 150, 240)]),
    ('WILD_COTTON', 'Wild cotton', 'bush', [(70, 110, 50), (84, 126, 60), (60, 96, 44)], [(250, 250, 250), (240, 240, 236)]),
    ('WILD_POTATO', 'Wild potato', 'bush', [(60, 110, 46), (74, 128, 56), (50, 96, 40)], [(240, 236, 250), (200, 180, 230)]),
    ('WILD_CARROT', 'Wild carrot', 'tufts', [(240, 240, 230), (230, 226, 214)]),
    ('WILD_BEANS', 'Wild beans', 'twigs', [(60, 120, 46), (76, 136, 56), (50, 104, 40)], [(110, 140, 60), (240, 240, 250)]),
    ('WILD_RICE', 'Wild rice', 'grain', [(80, 140, 60), (66, 124, 50)], [(190, 180, 110)]),
    ('WILD_MAIZE', 'Wild maize', 'maize', [(90, 140, 50), (76, 124, 42)], [(240, 200, 60), (220, 170, 90)]),
    ('WILD_SQUASH', 'Wild squash', 'squash', [(50, 110, 40), (64, 126, 50)], [(240, 150, 30), (230, 130, 20)]),
    ('SUGAR_CANE', 'Sugar cane', 'reeds', [(140, 180, 90), (120, 164, 76), (156, 194, 104)], [(110, 150, 60)]),
    ('COFFEE_BUSH', 'Coffee bush', 'bush', [(30, 90, 36), (40, 106, 44), (24, 76, 30)], [(200, 30, 30), (130, 20, 20)]),
    ('CACAO', 'Cacao', 'bush', [(40, 100, 40), (52, 116, 50), (32, 86, 34)], [(200, 140, 40), (160, 90, 30)]),
    ('WILD_GRAPES', 'Wild grapes', 'twigs', [(70, 110, 46), (86, 126, 56), (96, 76, 50)], [(90, 40, 110), (110, 50, 130)]),
    ('HOPS', 'Hops', 'twigs', [(70, 130, 50), (86, 146, 60), (60, 116, 44)], [(170, 210, 110), (190, 220, 130)]),
]
# water: (id, name, shape, kind, colours, dots) shape CROSS: under water; FLAT: on the water's surface (or the floor); CUBE: on the sea floor
WATER = [
    ('LOTUS', 'Lotus', 'FLAT', 'lotus', [(50, 130, 60), (60, 146, 70)], [(250, 170, 200), (250, 220, 230)]),
    ('DUCKWEED', 'Duckweed', 'FLAT', 'duckweed', [(90, 170, 50), (110, 186, 60), (76, 150, 44)], None),
    ('KELP', 'Kelp', 'CROSS', 'kelp', [(110, 100, 40), (130, 118, 50), (96, 86, 34)], [(150, 130, 60)]),
    ('EELGRASS', 'Eelgrass', 'CROSS', 'blades', [(50, 120, 60), (60, 136, 70), (40, 104, 50)], None),
    ('SEA_LETTUCE', 'Sea lettuce', 'CROSS', 'lettuce', [(110, 190, 80), (130, 206, 96), (90, 170, 66)], None),
    ('POND_WEED', 'Pondweed', 'CROSS', 'blades', [(70, 110, 40), (86, 126, 50), (60, 96, 34)], [(110, 90, 50)]),
    ('HORNWORT', 'Hornwort', 'CROSS', 'whorl', [(40, 100, 40), (54, 118, 50), (34, 86, 34)], None),
    ('BRANCH_CORAL', 'Branching coral', 'CROSS', 'branch', [(220, 120, 160), (240, 150, 180), (200, 100, 140)], None),
    ('FAN_CORAL', 'Sea fan', 'CROSS', 'fan', [(170, 60, 160), (190, 80, 180), (150, 50, 140)], None),
    ('SOFT_CORAL', 'Soft coral', 'CROSS', 'soft', [(240, 150, 80), (250, 170, 100), (220, 130, 70)], [(250, 230, 200)]),
    ('TUBE_SPONGE', 'Tube sponge', 'CROSS', 'tubes', [(200, 170, 60), (220, 190, 80), (180, 150, 50)], None),
    ('ANEMONE', 'Anemone', 'CROSS', 'anemone', [(230, 90, 120), (250, 120, 150)], [(120, 200, 120)]),
    ('SEA_URCHIN', 'Sea urchin', 'CROSS', 'urchin', [(70, 30, 90), (90, 40, 110), (50, 20, 70)], None),
    ('GIANT_CLAM', 'Giant clam', 'CROSS', 'clam', [(180, 170, 150), (200, 190, 170)], [(60, 120, 200), (100, 60, 180)]),
    ('STARFISH', 'Starfish', 'FLAT', 'star', [(230, 110, 50), (240, 130, 70)], None),
    ('BRAIN_CORAL', 'Brain coral', 'CUBE', 'brain', [(170, 160, 90), (190, 180, 110), (150, 140, 76), (206, 196, 128)], None),
    ('TABLE_CORAL', 'Table coral', 'CUBE', 'table', [(140, 170, 160), (160, 190, 180), (120, 150, 140), (180, 206, 196)], None),
    ('BARREL_SPONGE', 'Barrel sponge', 'CUBE', 'barrel', [(150, 80, 50), (170, 96, 62), (130, 66, 40), (186, 112, 76)], None),
    ('ENCRUSTING_SPONGE', 'Encrusting sponge', 'CUBE', 'encrust', [(230, 120, 40), (240, 140, 60), (210, 100, 30), (250, 170, 90)], None),
]
# underground plants: (id, name, shape, kind, colours, dots, light)
CAVE = [
    ('BLIND_FERN', 'Pale cave fern', 'CROSS', 'fern', [(180, 190, 170), (200, 206, 190), (160, 170, 150)], None, 0),
    ('GLOW_FERN', 'Glowing fern', 'CROSS', 'fern', [(80, 200, 190), (110, 220, 210), (60, 170, 170)], None, 6),
    ('CRYSTAL_FLOWER', 'Crystal flower', 'CROSS', 'crystalFlower', [(170, 220, 250), (210, 240, 250)], [(250, 250, 250)], 7),
    ('ROOT_NODULES', 'Root nodules', 'CUBE', 'nodules', [(110, 84, 56), (130, 100, 68), (92, 70, 46), (150, 120, 84)], [(200, 170, 120)], 0),
    ('GLOW_LICHEN', 'Glow lichen', 'FLAT', 'lichenFlat', [(120, 220, 140), (90, 190, 120)], None, 5),
]
# mushrooms: (id, name, kind, cap, stem/dots, light)  kind: mush (round caps), tall (inkcaps), morel, shelfm (oyster), flat
MUSHROOM = [
    ('BUTTON_MUSHROOM', 'Button mushrooms', 'mush', [(236, 226, 210), (220, 210, 194)], (240, 234, 222), 0),
    ('FIELD_MUSHROOM', 'Field mushrooms', 'mush', [(220, 206, 186), (200, 186, 166)], (236, 230, 220), 0),
    ('MOREL', 'Morels', 'morel', [(150, 120, 80), (120, 94, 60)], (230, 220, 200), 0),
    ('CHANTERELLE', 'Chanterelles', 'mush', [(250, 180, 40), (240, 160, 30)], (250, 196, 70), 0),
    ('PORCINI', 'Porcini', 'mush', [(130, 80, 40), (110, 66, 32)], (220, 206, 170), 0),
    ('OYSTER_MUSHROOM', 'Oyster mushrooms', 'shelfm', [(200, 196, 186), (180, 176, 166)], (220, 216, 206), 0),
    ('INKCAP', 'Inkcaps', 'tall', [(230, 226, 220), (60, 56, 60)], (240, 236, 230), 0),
    ('FLY_AGARIC', 'Fly agaric', 'mush', [(220, 30, 30), (200, 20, 20)], (250, 250, 250), 0),
    ('DEATH_CAP', 'Death caps', 'mush', [(170, 186, 140), (150, 168, 120)], (230, 232, 220), 0),
    ('BLUE_GLOWCAP', 'Blue glowcaps', 'mush', [(60, 120, 250), (90, 150, 250)], (170, 200, 240), 9),
    ('DEEP_PURPLECAP', 'Deep purplecaps', 'tall', [(140, 60, 200), (110, 40, 170)], (190, 170, 210), 4),
    ('GHOST_FUNGUS', 'Ghost fungus', 'shelfm', [(200, 240, 210), (170, 220, 190)], (220, 250, 230), 6),
]
# giant mushroom caps (cube): (id, name, colours ramp, light)
GIANT_CAP = [
    ('MUSH_CAP_BLUE', 'Blue glowing cap', [(30, 70, 170), (40, 90, 200), (60, 120, 230), (90, 150, 250)], 10),
    ('MUSH_CAP_PURPLE', 'Purple cap', [(80, 30, 110), (100, 40, 136), (124, 56, 160), (150, 80, 186)], 0),
    ('MUSH_CAP_WHITE', 'Pale cap', [(200, 196, 186), (216, 212, 202), (230, 226, 218), (244, 240, 234)], 0),
]

# small world features (v49): bee nests, animal homes, mossy logs. (id, name, shape, kind, colours)
FEATURE = [
    ('BEE_NEST', 'Wild bee nest', 'CUBE', 'comb', [(150, 100, 30), (200, 150, 40), (230, 180, 60), (110, 70, 20)]),
    ('HANGING_HIVE', 'Paper hive', 'CUBE', 'paper', [(150, 146, 136), (170, 166, 156), (190, 186, 176), (120, 116, 108)]),
    ('BUMBLEBEE_NEST', 'Bumblebee nest', 'CUBE', 'mossyHole', [(70, 110, 40), (90, 130, 50), (110, 146, 60), (40, 30, 20)]),
    ('CLIFF_HONEYCOMB', 'Cliff honeycomb', 'CUBE', 'comb', [(170, 120, 40), (220, 170, 50), (240, 196, 80), (130, 90, 30)]),
    ('ANT_MOUND', 'Ant mound', 'CUBE', 'speckle', [(110, 80, 50), (130, 96, 60), (150, 114, 72), (90, 64, 40)]),
    ('BIRD_NEST', 'Bird nest', 'FLAT', 'nest', [(120, 90, 50), (150, 116, 70), (100, 74, 40)]),
    ('BEAVER_DAM', 'Beaver dam', 'CUBE', 'woven', [(96, 70, 44), (120, 90, 58), (140, 108, 70), (70, 50, 30)]),
    ('MOSSY_LOG', 'Mossy log', 'CUBE', 'mossyLog', [(70, 56, 40), (92, 74, 54), (70, 120, 40), (90, 140, 50)]),
    ('HOLLOW_LOG', 'Hollow log', 'CUBE', 'hollowLog', [(80, 62, 44), (104, 82, 60), (128, 100, 74), (30, 22, 16)]),
    ('BURROW', 'Burrow mouth', 'FLAT', 'hole', [(40, 30, 22), (24, 18, 14), (90, 70, 50)]),
    ('CHARRED_LOG', 'Charred log', 'CUBE', 'speckle', [(24, 22, 20), (36, 32, 30), (50, 46, 42), (14, 12, 12)]),
    ('WATERMELON_SNOW', 'Watermelon snow', 'CUBE', 'speckle', [(236, 206, 210), (240, 176, 186), (250, 226, 230), (214, 130, 150)]),
    ('HANGING_MOSS', 'Hanging moss', 'CROSS', 'strands', [(120, 140, 90), (150, 166, 110), (96, 114, 72)]),
    ('SUNDEW', 'Sundews', 'CROSS', 'rosette', [(176, 44, 44), (214, 90, 70), (90, 130, 50)]),
    ('PITCHER_PLANT', 'Pitcher plants', 'CROSS', 'pitcher', [(110, 146, 56), (168, 56, 56), (136, 166, 76)]),
    # rare natural sights (v57): skeletons, fossil beds, meteorites
    ('BONE_BLOCK', 'Bleached bone', 'CUBE', 'bone', [(196, 190, 172), (216, 210, 192), (232, 228, 214), (160, 150, 130)]),
    ('FOSSIL_BONE', 'Fossil bone', 'CUBE', 'bone', [(110, 84, 62), (134, 104, 78), (156, 126, 96), (78, 58, 44)]),
    ('IVORY', 'Mammoth ivory', 'CUBE', 'ivory', [(206, 190, 150), (222, 208, 170), (236, 224, 190), (170, 150, 110)]),
    ('AMMONITE', 'Ammonite stone', 'CUBE', 'ammonite', [(120, 116, 106), (140, 136, 124), (204, 182, 140), (70, 64, 56)]),
    ('AMBER', 'Amber', 'CUBE', 'amber', [(170, 90, 20), (206, 120, 30), (236, 160, 50), (40, 26, 16)]),
    ('METEORITE', 'Meteoric iron', 'CUBE', 'meteor', [(44, 40, 38), (62, 58, 54), (90, 84, 78), (130, 120, 108)]),
    # crafted lights (v61): glow sacs in a jar, a beeswax candle
    ('GLOW_JAR', 'Glow jar', 'CROSS', 'jar', [(150, 110, 70), (200, 240, 120), (240, 255, 170), (90, 60, 40)]),
    ('CANDLE', 'Beeswax candle', 'CROSS', 'candle', [(230, 200, 120), (250, 226, 150), (255, 200, 60), (60, 40, 20)]),
]
# what the features above drop when broken (default: nothing); the rest of them drop themselves
FEATURE_DROP = {'BONE_BLOCK': ('IT_BONE', 3), 'ANT_MOUND': ('IT_CLAY', 3), 'BEE_NEST': ('IT_HONEYCOMB', 2), 'CLIFF_HONEYCOMB': ('IT_HONEYCOMB', 3), 'BUMBLEBEE_NEST': ('IT_HONEYCOMB', 1), 'HANGING_HIVE': ('IT_PAPER', 2), 'GLOW_JAR': ('blockItem(B_GLOW_JAR)', 1), 'CANDLE': ('blockItem(B_CANDLE)', 1)}
for _n in ('FOSSIL_BONE', 'IVORY', 'AMMONITE', 'AMBER', 'METEORITE'): FEATURE_DROP[_n] = ('blockItem(B_%s)' % _n, 1)
FEATURE_EMIT = {'GLOW_JAR': 12, 'CANDLE': 11}

# geodiversity round 3 (v68): the rocks, soils, gemstones and ores the world still lacked.
# (id, name, kind, colours, hardness, tool) kinds: rock, porph (fine rock with crystals), grain (coarse crystals),
# layer (thin beds), soil, gem (crystals in host rock), vein, ore (metallic grains), shells, nodules, gravel
GEO = [
    # igneous: the volcanic arc's andesite, dacite and rhyolite; diorite, mantle peridotite, pegmatite dikes
    ('ANDESITE', 'Andesite', 'porph', [(92, 90, 92), (106, 104, 106), (120, 118, 118), (196, 192, 184)], 12.0, 'HAMMER'),
    ('DACITE', 'Dacite', 'porph', [(140, 132, 124), (156, 148, 140), (170, 162, 154), (236, 232, 222)], 12.0, 'HAMMER'),
    ('RHYOLITE', 'Rhyolite', 'porph', [(176, 128, 116), (192, 146, 132), (206, 162, 148), (240, 220, 206)], 12.0, 'HAMMER'),
    ('DIORITE', 'Diorite', 'grain', [(40, 40, 42), (190, 190, 186), (226, 226, 222), (100, 100, 100)], 13.0, 'HAMMER'),
    ('PERIDOTITE', 'Peridotite', 'grain', [(70, 96, 52), (96, 124, 64), (124, 150, 76), (40, 44, 36)], 14.0, 'HAMMER'),
    ('PEGMATITE', 'Pegmatite', 'grain', [(226, 196, 186), (240, 236, 228), (56, 52, 50), (200, 160, 150)], 13.0, 'HAMMER'),
    # sedimentary: chalk, chert, mudstone, siltstone, marl, coquina, banded iron, lignite, anthracite, oil shale
    ('CHALK', 'Chalk', 'rock', [(222, 220, 210), (232, 230, 222), (242, 240, 234), (210, 206, 194)], 2.5, 'HAMMER'),
    ('CHERT', 'Chert', 'nodules', [(70, 62, 58), (96, 84, 76), (124, 110, 98), (150, 136, 122)], 14.0, 'HAMMER'),
    ('MUDSTONE', 'Mudstone', 'rock', [(98, 86, 76), (110, 98, 86), (122, 110, 98), (88, 76, 68)], 4.0, 'HAMMER'),
    ('SILTSTONE', 'Siltstone', 'layer', [(142, 128, 104), (156, 142, 116), (170, 156, 130), (124, 112, 92)], 5.0, 'HAMMER'),
    ('MARL', 'Marl', 'layer', [(176, 170, 146), (190, 184, 160), (204, 198, 176), (150, 146, 126)], 3.0, 'HAMMER'),
    ('COQUINA', 'Coquina', 'shells', [(196, 172, 128), (214, 192, 146), (232, 214, 172), (160, 136, 98)], 4.0, 'HAMMER'),
    ('BANDED_IRON', 'Banded iron', 'layer', [(150, 40, 36), (60, 56, 60), (180, 60, 48), (110, 106, 110)], 13.0, 'HAMMER'),
    ('LIGNITE', 'Lignite (brown coal)', 'layer', [(64, 46, 30), (80, 58, 38), (96, 72, 48), (52, 38, 26)], 4.0, 'HAMMER'),
    ('ANTHRACITE', 'Anthracite', 'ore', [(22, 22, 26), (32, 32, 38), (44, 44, 52), (150, 150, 166)], 10.0, 'HAMMER'),
    ('OIL_SHALE', 'Oil shale', 'layer', [(60, 50, 40), (74, 62, 50), (88, 74, 60), (48, 40, 32)], 5.0, 'HAMMER'),
    # soils: loess, black earth, podzol, caliche hardpan, terra rossa
    ('LOESS', 'Loess', 'soil', [(196, 170, 122), (208, 182, 134), (220, 196, 148), (182, 156, 110)], 0.7, 'DIGGER'),
    ('CHERNOZEM', 'Black earth', 'soil', [(36, 30, 26), (46, 38, 32), (58, 48, 40), (72, 60, 48)], 0.8, 'DIGGER'),
    ('PODZOL', 'Podzol', 'soil', [(92, 64, 38), (108, 76, 46), (124, 90, 56), (170, 160, 150)], 0.8, 'DIGGER'),
    ('CALICHE', 'Caliche', 'rock', [(206, 196, 176), (218, 208, 190), (230, 222, 206), (190, 178, 156)], 3.0, 'HAMMER'),
    ('TERRA_ROSSA', 'Terra rossa', 'soil', [(150, 58, 34), (170, 72, 42), (188, 88, 54), (130, 48, 28)], 0.8, 'DIGGER'),
    # gemstones, each in its host rock (host colours first, then the crystal's)
    ('RUBY', 'Ruby in marble', 'gem', [(214, 214, 208), (230, 230, 224), (190, 20, 50), (240, 80, 110)], 16.0, 'HAMMER'),
    ('SAPPHIRE', 'Sapphire in basalt', 'gem', [(54, 54, 58), (70, 70, 74), (30, 60, 190), (100, 140, 240)], 16.0, 'HAMMER'),
    ('EMERALD', 'Emerald in schist', 'gem', [(104, 110, 104), (128, 134, 124), (20, 150, 80), (90, 220, 140)], 16.0, 'HAMMER'),
    ('AQUAMARINE', 'Aquamarine in pegmatite', 'gem', [(230, 210, 200), (244, 240, 232), (90, 190, 210), (170, 236, 244)], 15.0, 'HAMMER'),
    ('TOPAZ', 'Topaz in pegmatite', 'gem', [(230, 210, 200), (244, 240, 232), (220, 150, 50), (250, 200, 110)], 15.0, 'HAMMER'),
    ('TOURMALINE', 'Tourmaline in pegmatite', 'gem', [(230, 210, 200), (244, 240, 232), (210, 60, 130), (60, 160, 90)], 15.0, 'HAMMER'),
    ('OPAL', 'Opal in sandstone', 'vein', [(186, 140, 96), (204, 160, 112), (120, 220, 230), (250, 160, 200)], 8.0, 'HAMMER'),
    ('JADE', 'Jade', 'rock', [(40, 120, 70), (60, 146, 88), (86, 170, 110), (130, 200, 150)], 15.0, 'HAMMER'),
    ('LAPIS', 'Lapis lazuli', 'vein', [(214, 214, 208), (30, 50, 150), (40, 70, 180), (220, 190, 90)], 12.0, 'HAMMER'),
    ('TURQUOISE', 'Turquoise', 'vein', [(150, 100, 70), (176, 124, 88), (60, 180, 170), (110, 220, 200)], 9.0, 'HAMMER'),
    ('AGATE', 'Agate in basalt', 'gem', [(54, 54, 58), (70, 70, 74), (200, 120, 70), (236, 220, 200)], 14.0, 'HAMMER'),
    ('JASPER', 'Jasper', 'nodules', [(150, 40, 30), (176, 56, 40), (200, 80, 56), (120, 30, 24)], 14.0, 'HAMMER'),
    ('GEM_GRAVEL', 'Gem-bearing gravel', 'gravel', [(120, 116, 110), (146, 140, 132), (200, 40, 70), (60, 100, 220)], 1.2, 'DIGGER'),
    # ores the catalog lacked: mercury, antimony, cobalt, platinum, barium, bismuth
    ('CINNABAR', 'Cinnabar (mercury ore)', 'vein', [(170, 150, 130), (190, 170, 150), (190, 30, 30), (230, 60, 50)], 9.0, 'HAMMER'),
    ('STIBNITE', 'Stibnite (antimony ore)', 'ore', [(140, 136, 130), (160, 156, 150), (90, 94, 104), (190, 196, 210)], 9.0, 'HAMMER'),
    ('COBALTITE', 'Cobaltite (cobalt ore)', 'ore', [(110, 110, 116), (130, 130, 136), (200, 190, 200), (220, 120, 180)], 12.0, 'HAMMER'),
    ('PLATINUM', 'Native platinum', 'ore', [(70, 96, 52), (96, 124, 64), (190, 190, 196), (240, 240, 246)], 14.0, 'HAMMER'),
    ('BARITE', 'Barite', 'grain', [(220, 214, 206), (236, 230, 224), (200, 180, 170), (250, 248, 244)], 7.0, 'HAMMER'),
    ('BISMUTH', 'Bismuth ore', 'ore', [(130, 126, 122), (150, 146, 140), (200, 150, 210), (120, 210, 200)], 9.0, 'HAMMER'),
]

# more trees (v69): appended as runs of their own so the earlier ids stay put
BARK2 = [
    ('ASH', 'Ash log', 'birch', [(110, 110, 104), (132, 132, 124), (150, 150, 142), (168, 168, 160)]),
    ('ELM', 'Elm log', 'log', [(70, 58, 48), (92, 78, 64), (114, 98, 82)]),
    ('LINDEN', 'Linden log', 'log', [(84, 76, 66), (106, 98, 86), (128, 120, 106)]),
    ('CHESTNUT', 'Chestnut log', 'log', [(78, 56, 40), (100, 74, 54), (122, 92, 68)]),
    ('WALNUT', 'Walnut log', 'log', [(52, 42, 36), (70, 58, 48), (90, 76, 64)]),
    ('YEW', 'Yew log', 'log', [(110, 50, 38), (140, 70, 52), (166, 92, 70)]),
    ('HEMLOCK', 'Hemlock log', 'log', [(76, 52, 42), (98, 70, 56), (118, 88, 70)]),
    ('GINKGO', 'Ginkgo log', 'log', [(96, 90, 80), (118, 112, 100), (140, 134, 120)]),
    ('MONKEY_PUZZLE', 'Monkey puzzle log', 'log', [(90, 80, 72), (112, 100, 90), (134, 122, 110)]),
    ('BANYAN', 'Banyan log', 'birch', [(120, 116, 100), (142, 138, 120), (160, 156, 138), (176, 172, 154)]),
    ('DATE_PALM', 'Date palm log', 'log', [(110, 84, 54), (138, 108, 70), (162, 130, 88)]),
    ('BRISTLECONE', 'Bristlecone pine log', 'birch', [(150, 120, 90), (178, 150, 116), (204, 180, 146), (222, 204, 176)]),
    ('EBONY', 'Ebony log', 'log', [(30, 26, 24), (44, 38, 34), (60, 52, 46)]),
]
LEAF2 = [
    ('ASH_LEAVES', 'Ash leaves', 'leaves', [(54, 100, 40), (68, 120, 50), (84, 138, 62), (102, 154, 76), (120, 170, 90)]),
    ('ELM_LEAVES', 'Elm leaves', 'leaves', [(44, 90, 30), (56, 108, 38), (70, 126, 48), (86, 142, 60), (102, 156, 74)]),
    ('LINDEN_LEAVES', 'Linden leaves', 'leaves', [(70, 120, 40), (88, 140, 50), (108, 158, 62), (128, 174, 76), (156, 190, 96)]),
    ('CHESTNUT_LEAVES', 'Chestnut leaves', 'leaves', [(40, 84, 26), (52, 102, 34), (66, 120, 44), (82, 136, 56), (150, 160, 80)]),
    ('WALNUT_LEAVES', 'Walnut leaves', 'leaves', [(50, 96, 34), (64, 114, 44), (80, 132, 56), (98, 148, 70), (116, 162, 86)]),
    ('YEW_NEEDLES', 'Yew needles', 'needles', [(14, 40, 24), (20, 54, 32), (28, 68, 40), (36, 80, 48)]),
    ('HEMLOCK_NEEDLES', 'Hemlock needles', 'needles', [(22, 60, 40), (30, 76, 50), (40, 92, 60), (54, 108, 72)]),
    ('GINKGO_LEAVES', 'Ginkgo leaves', 'leaves', [(120, 150, 50), (146, 170, 60), (170, 188, 74), (194, 204, 92), (214, 218, 110)]),
    ('MONKEY_PUZZLE_LEAVES', 'Monkey puzzle scales', 'needles', [(26, 70, 36), (36, 88, 44), (48, 106, 54), (62, 122, 66)]),
    ('BANYAN_LEAVES', 'Banyan leaves', 'leaves', [(28, 84, 30), (36, 102, 38), (46, 120, 48), (60, 136, 60), (76, 150, 74)]),
    ('DATE_PALM_FRONDS', 'Date palm fronds', 'leaves', [(80, 110, 70), (98, 130, 84), (118, 148, 98), (138, 164, 114), (158, 178, 130)]),
    ('BRISTLECONE_NEEDLES', 'Bristlecone needles', 'needles', [(30, 64, 50), (40, 80, 62), (52, 96, 74), (66, 112, 88)]),
    ('EBONY_LEAVES', 'Ebony leaves', 'leaves', [(24, 70, 30), (32, 88, 38), (42, 106, 48), (54, 122, 60), (68, 138, 74)]),
]
SAPLING2 = [
    ('ASH_SAPLING', 'Ash sapling', (84, 138, 62), (150, 150, 142)), ('ELM_SAPLING', 'Elm sapling', (70, 126, 48), (92, 78, 64)),
    ('LINDEN_SAPLING', 'Linden sapling', (108, 158, 62), (106, 98, 86)), ('CHESTNUT_SAPLING', 'Chestnut sapling', (66, 120, 44), (100, 74, 54)),
    ('WALNUT_SAPLING', 'Walnut sapling', (80, 132, 56), (70, 58, 48)), ('YEW_SAPLING', 'Yew sapling', (28, 68, 40), (140, 70, 52)),
    ('HEMLOCK_SAPLING', 'Hemlock sapling', (40, 92, 60), (98, 70, 56)), ('GINKGO_SAPLING', 'Ginkgo sapling', (170, 188, 74), (118, 112, 100)),
    ('MONKEY_PUZZLE_SAPLING', 'Monkey puzzle sapling', (48, 106, 54), (112, 100, 90)), ('BANYAN_SAPLING', 'Banyan sapling', (46, 120, 48), (142, 138, 120)),
    ('DATE_PALM_SAPLING', 'Date palm sprout', (118, 148, 98), (138, 108, 70)), ('BRISTLECONE_SAPLING', 'Bristlecone sapling', (52, 96, 74), (178, 150, 116)),
    ('EBONY_SAPLING', 'Ebony sapling', (42, 106, 48), (44, 38, 34)),
]

def tex_names():
    return ([b[0] + '_BARK' for b in BARK] + [l[0] for l in LEAF] + [x[0] for x in SHRUB] + [f[0] for f in FLOWER] + [x[0] for x in SAPLING] +
            [x[0] for x in GRASS] + [x[0] for x in CROP] + [x[0] for x in WATER] + [x[0] for x in CAVE] + [x[0] for x in MUSHROOM] + [x[0] for x in GIANT_CAP] + [x[0] for x in FEATURE] + [x[0] for x in GEO] +
            [b[0] + '_BARK' for b in BARK2] + [l[0] for l in LEAF2] + [x[0] for x in SAPLING2])
def runs():  # the enum runs, in order: (first..last ids of each)
    return [('LOGS', ['%s_LOG' % b[0] for b in BARK]), ('LEAVES', [l[0] for l in LEAF]), ('SHRUBS', [x[0] for x in SHRUB]), ('FLOWERS', [f[0] for f in FLOWER]),
            ('SAPLINGS', [x[0] for x in SAPLING]), ('GRASSES', [x[0] for x in GRASS]), ('CROPS', [x[0] for x in CROP]), ('WATER_PLANTS', [x[0] for x in WATER]),
            ('CAVE_PLANTS', [x[0] for x in CAVE]), ('MUSHROOMS', [x[0] for x in MUSHROOM]), ('GIANT_CAPS', [x[0] for x in GIANT_CAP]), ('FEATURES', [x[0] for x in FEATURE]), ('GEO_ROCKS', [x[0] for x in GEO[:16]]), ('SOILS', [x[0] for x in GEO[16:21]]), ('GEMS', [x[0] for x in GEO[21:34]]), ('GEO_ORES', [x[0] for x in GEO[34:]]),
            ('LOGS2', ['%s_LOG' % b[0] for b in BARK2]), ('LEAVES2', [l[0] for l in LEAF2]), ('SAPLINGS2', [x[0] for x in SAPLING2])]

def write_sources():
    names = tex_names()
    # Tex enum
    p = os.path.join(ROOT, 'src', 'blocks.h'); s = open(p).read()
    tx = '    // plants (tools/plants.py)\n    ' + ', '.join('TX_%s%s' % (n, ' = %d' % tile_of(i) if i in (0, N_TILE1) else '') for i, n in enumerate(names)) + ',\n'
    s = re.sub(r'    // plants \(tools/plants\.py\)\n    TX_[^\n]*\n', '', s)
    s = s.replace('    TX_COUNT\n', tx + '    TX_COUNT\n', 1)
    bl = '    // plants (tools/plants.py): each kind a contiguous run (see the B_*_FIRST / _LAST marks after B_COUNT)\n'
    for nm, ids in runs(): bl += '    ' + ', '.join('B_' + i for i in ids) + ',\n'
    s = re.sub(r'    // plants \(tools/plants\.py\)[^\n]*\n(    B_(?!COUNT)[^\n]*\n)+', '', s)
    s = s.replace('\n    B_COUNT', '\n' + bl.rstrip('\n') + '\n    B_COUNT', 1)
    marks = '    B_COUNT,\n    // (marks: the plant runs)\n    ' + ', '.join('B_%s_FIRST = B_%s, B_%s_LAST = B_%s' % (nm, ids[0], nm, ids[-1]) for nm, ids in runs()) + '\n};'
    s = re.sub(r'    B_COUNT(,\n    // \(marks: the plant runs\)\n[^\n]*)?\n\};', marks, s, count=1)
    open(p, 'w').write(s)
    # BLOCKS rows
    p = os.path.join(ROOT, 'src', 'blocks.cpp'); s = open(p).read()
    rows = ['    // plants (tools/plants.py)']
    for b in BARK: rows.append('    {"%s", SH_CUBE, TX_LOG_TOP, TX_%s_BARK, TX_LOG_TOP, 9.0f, TOOL_AXE, TOOL_AXE, IT_LOG, 1, true},' % (b[1], b[0]))
    for l in LEAF: rows.append('    {"%s", SH_CUBE, TX_%s, TX_%s, TX_%s, 0.4f, TOOL_KNIFE, TOOL_NONE, IT_STICK, 1, true},' % (l[1], l[0], l[0], l[0]))
    for x in SHRUB: rows.append('    {"%s", SH_CROSS, TX_%s, TX_%s, TX_%s, 0.3f, TOOL_KNIFE, TOOL_NONE, IT_FIBER, 1, true},' % (x[1], x[0], x[0], x[0]))
    for f in FLOWER: rows.append('    {"%s", SH_CROSS, TX_%s, TX_%s, TX_%s, 0.1f, TOOL_KNIFE, TOOL_NONE, -1, 0, false},' % (f[1], f[0], f[0], f[0]))
    for x in SAPLING: rows.append('    {"%s", SH_CROSS, TX_%s, TX_%s, TX_%s, 0.1f, TOOL_NONE, TOOL_NONE, blockItem(B_%s), 1, true},' % (x[1], x[0], x[0], x[0], x[0]))
    for x in GRASS: rows.append('    {"%s", SH_CROSS, TX_%s, TX_%s, TX_%s, 0.1f, TOOL_KNIFE, TOOL_NONE, IT_FIBER, 1, true},' % (x[1], x[0], x[0], x[0]))
    for x in CROP: rows.append('    {"%s", SH_CROSS, TX_%s, TX_%s, TX_%s, 0.2f, TOOL_KNIFE, TOOL_NONE, blockItem(B_%s), 1, true},' % (x[1], x[0], x[0], x[0], x[0]))
    for x in WATER: rows.append('    {"%s", SH_%s, TX_%s, TX_%s, TX_%s, %s, TOOL_KNIFE, TOOL_NONE, -1, 0, false},' % (x[1], x[2], x[0], x[0], x[0], '1.5f' if x[2] == 'CUBE' else '0.1f'))
    for x in CAVE: rows.append('    {"%s", SH_%s, TX_%s, TX_%s, TX_%s, %s, TOOL_KNIFE, TOOL_NONE, -1, 0, false},' % (x[1], x[2], x[0], x[0], x[0], '1.0f' if x[2] == 'CUBE' else '0.1f'))
    for x in MUSHROOM: rows.append('    {"%s", SH_CROSS, TX_%s, TX_%s, TX_%s, 0.1f, TOOL_NONE, TOOL_NONE, blockItem(B_%s), 1, false},' % (x[1], x[0], x[0], x[0], x[0]))
    for x in GIANT_CAP: rows.append('    {"%s", SH_CUBE, TX_%s, TX_%s, TX_%s, 0.6f, TOOL_KNIFE, TOOL_NONE, -1, 0, true},' % (x[1], x[0], x[0], x[0]))
    for x in FEATURE:
        dr, dn = FEATURE_DROP.get(x[0], ('IT_LOG' if 'LOG' in x[0] else ('IT_STICK' if x[0] in ('BEAVER_DAM', 'BIRD_NEST') else '-1'), 1))
        rows.append('    {"%s", SH_%s, TX_%s, TX_%s, TX_%s, %s, %s, TOOL_NONE, %s, %d, true},' % (x[1], x[2], x[0], x[0], x[0], '2.0f' if x[2] == 'CUBE' else '0.3f', 'TOOL_AXE' if 'LOG' in x[0] or x[0] == 'BEAVER_DAM' else 'TOOL_NONE', dr, dn))
    for x in GEO:
        rows.append('    {"%s", SH_CUBE, TX_%s, TX_%s, TX_%s, %.1ff, TOOL_%s, TOOL_%s, blockItem(B_%s), 1, %s},' % (x[1], x[0], x[0], x[0], x[4], x[5], x[5] if x[5] == 'HAMMER' else 'NONE', x[0], 'true' if x[0] == 'LIGNITE' else 'false'))
    for b in BARK2: rows.append('    {"%s", SH_CUBE, TX_LOG_TOP, TX_%s_BARK, TX_LOG_TOP, 9.0f, TOOL_AXE, TOOL_AXE, IT_LOG, 1, true},' % (b[1], b[0]))
    for l in LEAF2: rows.append('    {"%s", SH_CUBE, TX_%s, TX_%s, TX_%s, 0.4f, TOOL_KNIFE, TOOL_NONE, IT_STICK, 1, true},' % (l[1], l[0], l[0], l[0]))
    for x in SAPLING2: rows.append('    {"%s", SH_CROSS, TX_%s, TX_%s, TX_%s, 0.1f, TOOL_NONE, TOOL_NONE, blockItem(B_%s), 1, true},' % (x[1], x[0], x[0], x[0], x[0]))
    s = re.sub(r'    // plants \(tools/plants\.py\)\n(    \{[^\n]*\n)*', '', s)
    i = s.index('};', s.index('const BlockDef BLOCKS[B_COUNT]'))
    s = s[:i] + '\n'.join(rows) + '\n' + s[i:]
    open(p, 'w').write(s)
    # light: the glowing plants
    p = os.path.join(ROOT, 'src', 'blocks.h'); s = open(p).read()
    glow = [(x[0], x[6]) for x in CAVE if x[6]] + [(x[0], x[5]) for x in MUSHROOM if x[5]] + [(x[0], x[3]) for x in GIANT_CAP if x[3]] + sorted(FEATURE_EMIT.items())
    line = 'inline int plantEmit(BlockId b) { switch (b) { ' + ' '.join('case B_%s: return %d;' % g for g in glow) + ' default: return 0; } }  // (tools/plants.py)'
    s = re.sub(r'inline int plantEmit\(BlockId b\)[^\n]*\n', '', s)
    s = s.replace('inline int blockEmit(BlockId b) {', line + '\ninline int blockEmit(BlockId b) {\n    if (int e = plantEmit(b)) return e;', 1) if 'if (int e = plantEmit(b)) return e;' not in s else s.replace('inline int blockEmit(BlockId b) {', line + '\ninline int blockEmit(BlockId b) {', 1)
    open(p, 'w').write(s)
    assert tile_of(len(names) - 1) <= 1023, 'atlas full'
    print('plants: %d blocks, tiles %d-%d and %d-%d' % (len(names), PLANT_TILE0, tile_of(N_TILE1 - 1), PLANT_TILE2, tile_of(len(names) - 1)))

if __name__ == '__main__':
    write_sources()

# Biome list (draft for review)

The world today has 15 biomes (meadow, forest, taiga, heath, marsh, savanna, desert, tundra, warm forest, mushroom,
foothills, highland, alpine meadow, rocky peaks, snowy peaks). This is the full list to build toward: about 200.

How a biome is picked, following the design doc ("climate biomes, landforms and habitat overlays are different
data"):

- **Climate biome**: from temperature x moisture (the climate fields), then refined by the other layers: soil
  (sand/clay/nutrients), pH, salt, age, vegetation, fungi, volcanism, weirdness.
- **Height zone**: lowland, upland, montane, subalpine, alpine, nival. Each climate biome has a montane form
  where it makes sense (e.g. temperate rainforest, cloud forest), so mountains stop being one generic biome.
- **Landform and water overlays**: coasts, rivers, wetlands, lakes, ocean, volcanic, karst. These win over the
  climate biome where they apply.
- **Rare biomes**: gated by the weirdness or rarity districts, at most about 0.1-1% of land each.

Every biome names its ground (top, sub, soil depth), trees (species and density), ground cover and small
decorations, and its wildlife habitat group. That is what step 5 of the roadmap fills in. Temperature bands:
polar < boreal < cool < temperate < warm < tropical. Moisture bands: arid < dry < semi-dry < moist < wet < very wet.

Columns: **Where** is when it's picked; **Ground** is the surface and soil; **Life** is trees, plants and animal
habitat. **Now** marks the 15 existing biomes.

## 1. Polar and nival (32)

| # | Biome | Where | Ground | Life |
|---|---|---|---|---|
| 1 | Ice sheet | polar, any moisture, land | deep packed ice over rock | none; occasional birds |
| 2 | Polar desert | polar, arid | gravel, frost-shattered rock, salt patches | lichen |
| 3 | Frost-heave tundra | polar/boreal, dry | patterned ground (stone circles, polygons) | moss, lichen, cold grazers |
| 4 | Tundra (**now**) | polar/boreal, semi-dry | snow, thin soil, permafrost | sedge, dwarf willow |
| 5 | Wet tundra | boreal, wet, flat | peat, thaw ponds, permafrost | cotton grass, waterfowl |
| 6 | Shrub tundra | boreal, moist | thin soil, permafrost | dwarf birch, berries, caribou-type grazers |
| 7 | Tundra steppe | boreal, dry, old | loess, grass | tough grasses, big cold grazers |
| 8 | Lichen woodland | boreal edge, dry | sand, lichen carpet | sparse spruce |
| 9 | Pingo field | polar/boreal, wet, flat | ice-cored mounds | moss |
| 10 | Thermokarst lakes | boreal, wet, warming | slumped ground, many small lakes | sedge, waterfowl |
| 11 | Glacier | nival, any | blue ice, crevasses, moraines | none |
| 12 | Glacier forefield | below glaciers | raw gravel, outwash, meltwater braids | pioneer moss, fireweed |
| 13 | Snowfield | nival | snow over rock | none |
| 14 | Snowy peaks (**now**) | nival peaks | snow | none |
| 15 | Ice spikes | polar, rare district | packed ice spires | none |
| 16 | Frozen sea | polar ocean | sea ice, pressure ridges | seals, polar bears (habitat) |
| 17 | Ice shelf | polar coast | flat ice over sea, ice cliffs | birds |
| 18 | Iceberg sea | polar/boreal ocean | open water, bergs | whales, seabirds |
| 19 | Polar coast | polar coast | gravel beach, sea ice | seals, birds |
| 20 | Nunatak range | peaks through ice sheets | bare rock islands in ice | lichen |
| 21 | Frozen bog | boreal, wet, cold | peat, ice | sphagnum |
| 22 | Permafrost forest | boreal, moist | permafrost, drunken trees | larch |
| 23 | Cold desert dunes | boreal/polar, arid | sand, snow drifts | none |
| 24 | Fjordland | cold coast mountains | cliffs, deep inlets | conifer, seabirds |
| 25 | Ice cave valley | glacier edges | ice caves, blue ice | none |
| 26 | Cryoconite fields | glacier surfaces | dark dust holes in ice | none |
| 27 | Rock glacier | nival slopes | moving rubble tongues | lichen |
| 28 | Scree alpine | alpine, dry | scree, talus | cushion plants, mountain goats |
| 29 | Alpine meadow (**now**) | alpine, moist | grass, thin soil | flowers, marmot-type |
| 30 | Alpine tundra | alpine, cold | thin soil | moss, lichen |
| 31 | Rocky peaks (**now**) | alpine/nival peaks | bare rock | none |
| 32 | Frost-shattered summit | high peaks, old | block fields | lichen |

## 2. Boreal and cool (30)

| # | Biome | Where | Ground | Life |
|---|---|---|---|---|
| 33 | Taiga (**now**) | boreal, moist | needle litter, podzol | spruce, pine, moose-type |
| 34 | Snowy taiga | boreal, moist, cold | snow | spruce |
| 35 | Larch taiga | boreal, dry, continental | podzol | larch (gold in autumn) |
| 36 | Pine barrens | boreal/cool, dry, sandy | sand | pine, blueberry |
| 37 | Spruce-fir forest | cool, wet, montane | moss | spruce, fir |
| 38 | Muskeg | boreal, wet, flat | peat, pools | black spruce, sphagnum |
| 39 | String bog | boreal, very wet | peat ridges and pools | sedge |
| 40 | Boreal lake district | boreal, glaciated | many lakes, eskers | spruce, loons |
| 41 | Burned taiga | boreal, burn scar | ash, char | fireweed, young aspen |
| 42 | Aspen parkland | cool, semi-dry | grass, black soil | aspen groves |
| 43 | Birch forest | cool, moist | leaf litter | birch |
| 44 | Old-growth taiga | boreal, moist, old | thick moss, deadfall | giant spruce |
| 45 | Cool rainforest (temperate rainforest) | cool, very wet, coast | moss, ferns | giant cedar, fir |
| 46 | Cool fen | cool, wet, alkaline | peat | sedge, orchids |
| 47 | Cool heath | cool, semi-dry, acid | sand, peat | heather, gorse |
| 48 | Moorland | cool, wet, upland, acid | peat, rock | heather, grouse |
| 49 | Cool steppe | cool, dry | loess | grasses |
| 50 | Cold mountain forest | montane, cool | rock, needles | pine, fir |
| 51 | Krummholz | subalpine treeline | rock | twisted dwarf trees |
| 52 | Subalpine meadow | subalpine, moist | grass | flowers |
| 53 | Boreal floodplain | boreal rivers | silt, gravel bars | willow, alder |
| 54 | Highland (**now**) | upland, cool | grass, rock | conifer patches |
| 55 | Cold coast heath | cool coast | sand, rock | heather, seabirds |
| 56 | Cold kelp coast | cool coast, rocky | rock, kelp | otters, seals |
| 57 | Boreal karst | boreal, limestone | sinkholes, limestone pavement | spruce |
| 58 | Drumlin field | glaciated lowland | streamlined hills | grass, birch |
| 59 | Esker forest | glaciated | gravel ridges | pine |
| 60 | Erratic plain | glaciated | boulder-strewn grass | grass |
| 61 | Cold canyonlands | cool, dry, layered rock | canyon walls | juniper |
| 62 | Frost hollow valley | cool valleys | cold pooled air, frost | grass, sedge |

## 3. Temperate (36)

| # | Biome | Where | Ground | Life |
|---|---|---|---|---|
| 63 | Meadow (**now**) | temperate, moist | grass, loam | flowers, rabbits, deer |
| 64 | Forest (**now**) | temperate, moist | litter | oak, birch |
| 65 | Mixed forest | temperate, moist | litter | oak, maple, pine |
| 66 | Beech forest | temperate, moist, limestone | litter | beech |
| 67 | Oak savanna | temperate, semi-dry | grass | scattered oak |
| 68 | Maple forest | temperate, moist | litter | maple (red in autumn) |
| 69 | Old-growth forest | temperate, old | deadfall, moss | giant oak |
| 70 | Bluebell wood | temperate, moist, rare | litter | blue flowers |
| 71 | Flower meadow | temperate, moist, rich | loam | dense flowers, bees |
| 72 | Tallgrass prairie | temperate, semi-dry | black soil | tall grass, bison-type |
| 73 | Shortgrass prairie | temperate, dry | loess | short grass, prairie dogs |
| 74 | Heath (**now**) | temperate, semi-dry, acid | sand | heather |
| 75 | Chalk downland | temperate, chalk | thin soil over chalk | short turf, orchids |
| 76 | Limestone pavement | temperate, karst | bare clints and grikes | ferns |
| 77 | Hedgerow country | temperate, rich, rare | fields, hedges | hawthorn, birds |
| 78 | Temperate rainforest | temperate, very wet | moss | giant conifers, ferns |
| 79 | Fern gully | temperate, wet ravines | moss | tree ferns |
| 80 | Mushroom woods (**now**: mushroom) | temperate, wet, rare | mycelium | giant mushrooms |
| 81 | Fairy-ring meadow | temperate, fungi-rich | grass | rings of mushrooms |
| 82 | Foothills (**now**) | upland edge | grass | mixed trees |
| 83 | Temperate highland forest | montane, temperate | rock | beech, fir |
| 84 | River floodplain | temperate rivers | silt | willow, poplar |
| 85 | Riparian woodland | river edges | silt | alder, willow |
| 86 | Orchard grove (wild fruit) | temperate, rich, rare | loam | wild apple, pear |
| 87 | Loess hills | temperate, dry, old | loess, gullies | grass |
| 88 | Badlands (temperate) | semi-dry, soft rock | gullies, hoodoos | sparse |
| 89 | Coppice wood | temperate, rare | litter | hazel |
| 90 | Wet meadow | temperate, wet, flat | clay | rushes |
| 91 | Fen | temperate, wet, alkaline | peat | reeds |
| 92 | Marsh (**now**) | temperate, wet, low | mud | reeds, ducks |
| 93 | Temperate swamp | temperate, very wet | mud | swamp trees |
| 94 | Reed bed | lake edges | mud | reeds |
| 95 | Temperate coast cliffs | temperate coast | chalk or rock | seabirds |
| 96 | Salt marsh | temperate coast, tidal | mud | glasswort |
| 97 | Coastal dunes | temperate coast | sand | marram grass |
| 98 | Machair | cool coast, shell sand | grass | flowers |

## 4. Warm and subtropical (36)

| # | Biome | Where | Ground | Life |
|---|---|---|---|---|
| 99 | Warm forest (**now**) | warm, moist | litter | broadleaf |
| 100 | Mediterranean scrub | warm, semi-dry | red soil, rock | rosemary-type shrubs, olive |
| 101 | Chaparral | warm, dry | rock, dry soil | dense shrubs |
| 102 | Cork oak woodland | warm, semi-dry | sand | cork oak |
| 103 | Laurel forest | warm, wet, montane | moss | laurels |
| 104 | Subtropical evergreen forest | warm, wet | litter | evergreen broadleaf |
| 105 | Bamboo forest | warm, wet | litter | bamboo, pandas-type |
| 106 | Cypress swamp | warm, very wet | mud | cypress, knees |
| 107 | Bayou | warm, wet, delta | mud, channels | cypress, gators |
| 108 | Pine savanna | warm, semi-dry, sandy | sand | longleaf pine |
| 109 | Subtropical grassland | warm, semi-dry | grass | grazers |
| 110 | Warm steppe | warm, dry | loess | grass |
| 111 | Red rock country | warm, dry, red beds | red sandstone | juniper |
| 112 | Mesa country | warm, dry, layered | mesas, buttes | sparse |
| 113 | Canyonlands | warm, dry, plateaus | slot canyons, arches | juniper |
| 114 | Hoodoo valley | warm, dry, soft rock | hoodoos | sparse |
| 115 | Juniper woodland | warm, dry, upland | rock | juniper |
| 116 | Oak-pine highlands | warm, montane | litter | oak, pine |
| 117 | Cloud forest | warm/tropical, very wet, montane | moss | mossy trees, orchids |
| 118 | Terraced hills | warm, wet, steep, rare | natural terraces | rice-type grass |
| 119 | Karst towers | warm, wet, limestone | tower karst, rivers | jungle on towers |
| 120 | Warm floodplain | warm rivers | silt | poplar, reeds |
| 121 | Olive hills | warm, semi-dry, limestone | thin soil | olive |
| 122 | Vineyard slopes (wild vines) | warm, semi-dry, rare | rock | wild grapes |
| 123 | Lavender fields | warm, dry, rare | chalk | lavender |
| 124 | Sunflower plains | warm, semi-dry, rare | loam | sunflowers |
| 125 | Warm heath | warm, acid | sand | heather, gorse |
| 126 | Warm coast | warm coast | sand, rock | palms |
| 127 | Lagoon coast | warm coast, barrier | lagoons, sand | birds |
| 128 | Mangrove forest | warm/tropical, tidal | mud, brackish | mangroves |
| 129 | Estuary flats | river mouths | tidal mud, brackish water | waders |
| 130 | Sea-stack coast | eroding cliffs | stacks, arches | seabirds |
| 131 | Warm reef shallows | warm sea, shallow | sand, coral | fish |
| 132 | Seagrass meadow | warm sea, shallow | sand | seagrass, turtles |
| 133 | Kelp forest | cool sea, shallow | rock | kelp |
| 134 | Rocky intertidal | rocky coast | rock pools | crabs |

## 5. Tropical (30)

| # | Biome | Where | Ground | Life |
|---|---|---|---|---|
| 135 | Tropical rainforest | tropical, very wet | laterite | jungle giants, vines |
| 136 | Lowland jungle | tropical, wet | litter | jungle trees |
| 137 | Flooded forest (varzea) | tropical rivers | mud | flooded trees |
| 138 | Tropical swamp forest | tropical, very wet, flat | peat | swamp palms |
| 139 | Monsoon forest | tropical, semi-dry | litter | teak-type |
| 140 | Tropical dry forest | tropical, dry | red soil | deciduous trees |
| 141 | Savanna (**now**) | warm/tropical, dry | dry grass | acacia |
| 142 | Tree savanna | tropical, semi-dry | grass | scattered trees |
| 143 | Baobab savanna | tropical, dry, rare | red soil | baobabs |
| 144 | Termite mound plains | tropical, dry | red soil, mounds | grass |
| 145 | Tropical grassland | tropical, moist, flat | grass | grazers, giants (elephants, hippos) |
| 146 | Flooded grassland | tropical, wet, flat | mud, water | reeds, hippos |
| 147 | Palm grove | tropical coast or oasis | sand | palms |
| 148 | Tropical coast | tropical coast | white sand | palms |
| 149 | Coral atoll | tropical ocean, sunken volcano | coral sand, lagoon | palms, reef |
| 150 | Coral reef | tropical sea, shallow | coral | reef fish |
| 151 | Volcanic jungle | tropical, volcanic | ash soil | jungle |
| 152 | Tepui | tropical plateau tops | sandstone tables | strange endemics |
| 153 | Tropical highland | montane, tropical | rock | tree ferns |
| 154 | Paramo | alpine, tropical, wet | tussock | giant rosettes |
| 155 | Bamboo highland | tropical montane | litter | bamboo |
| 156 | Jungle river | tropical rivers | mud | vines, river life |
| 157 | Waterfall gorge | tropical, steep, wet | rock, mist | mosses |
| 158 | Cenote jungle | tropical, karst | sinkholes | jungle |
| 159 | Karst jungle | tropical, limestone | towers, caves | jungle |
| 160 | Tropical heath (kerangas) | tropical, sandy, acid | white sand | pitcher plants |
| 161 | Mangrove delta | tropical delta | mud | mangroves |
| 162 | Tropical lagoon | tropical coast | sand, warm water | fish |
| 163 | Blue hole sea | tropical shallow, rare | deep circular hole | reef |
| 164 | Spice forest | tropical, wet, rare | litter | aromatic trees |

## 6. Dry lands (26)

| # | Biome | Where | Ground | Life |
|---|---|---|---|---|
| 165 | Desert (**now**) | arid | sand | none |
| 166 | Dune sea (erg) | arid, sand supply | crescent, linear, star dunes | none |
| 167 | Rocky desert (hamada) | arid, rock | bare rock plateau | none |
| 168 | Gravel desert (reg) | arid, flat | desert pavement | none |
| 169 | Cactus desert | warm arid | sand, gravel | cacti, succulents |
| 170 | Joshua scrub | warm arid, upland | gravel | tree yucca |
| 171 | Sagebrush steppe | cool, dry | grey soil | sagebrush |
| 172 | Salt flat | arid basin | salt crust, polygons | none |
| 173 | Playa | arid basin | dry mud, cracks | none |
| 174 | Salt lake | arid basin, water | brine | brine shrimp, flamingos |
| 175 | Oasis | arid, spring | water, grass | palms |
| 176 | Wadi | arid, washes | gravel channel | shrubs |
| 177 | Desert badlands | arid, soft rock | gullies | none |
| 178 | Yardang field | arid, windy | wind-carved ridges | none |
| 179 | Desert mesas | arid, layered | mesas | none |
| 180 | Red desert | arid, red beds | red sand | none |
| 181 | White sand desert | arid, gypsum | gypsum dunes | none |
| 182 | Black sand desert | arid, volcanic | basalt sand | none |
| 183 | Fog desert | arid coast, cold current | sand, fog | lichen, succulents |
| 184 | Skeleton coast | arid coast | sand, wrecks | seals |
| 185 | Desert canyons | arid plateau | slot canyons | none |
| 186 | Semi-desert scrub | semi-arid | gravel | thorn scrub |
| 187 | Thornbush | warm, semi-arid | red soil | acacia thorn |
| 188 | Steppe | cool, dry | grass | grass, horses |
| 189 | Cold desert | cool, arid | gravel, sand | sparse |
| 190 | Dust bowl plains | dry, windy, old | loess drifts | none |

## 7. Volcanic and geothermal (12)

| # | Biome | Where | Ground | Life |
|---|---|---|---|---|
| 191 | Active volcano | volcanism high | scoria, lava, ash | none |
| 192 | Lava field | young lava | pahoehoe, aa | none |
| 193 | Ash plains | volcanic, recent | ash | pioneer grass |
| 194 | Volcanic highland | volcanic upland | tuff | grass |
| 195 | Geyser basin | volcanic, water | sinter, geysers, hot springs | thermophile mats |
| 196 | Fumarole field | volcanic | sulfur crust, vents | none |
| 197 | Mud pot flats | volcanic, wet | mud pools | none |
| 198 | Caldera lake | old caldera | lake, cliffs | forest on rim |
| 199 | Basalt columns | flood basalt | columns, causeways | moss |
| 200 | Obsidian fields | volcanic, rhyolite | obsidian, pumice | none |
| 201 | Volcanic island | ocean hot spot | black sand, cone | palms |
| 202 | Cinder cone field | volcanic plain | cones, cinders | sparse |

## 8. Ocean (14)

| # | Biome | Where | Ground | Life |
|---|---|---|---|---|
| 203 | Shallow sea | shelf | sand | fish |
| 204 | Sandbar shoals | shelf, waves | sand banks | birds |
| 205 | Continental shelf | shelf | mud, sand | fish |
| 206 | Continental slope | shelf edge | mud, canyons | deep fish |
| 207 | Abyssal plain | deep ocean | ooze | deep life |
| 208 | Ocean trench | plate edges | very deep | strange life |
| 209 | Mid-ocean ridge | spreading edges | pillow basalt, black smokers | vent life |
| 210 | Seamount | ocean hot spots | volcanic peak | reef top |
| 211 | Nodule field | abyssal plain | manganese nodules | sparse |
| 212 | Cold seep | slope | carbonate, brine pools | mussels, tube worms |
| 213 | Submarine canyon | slope | canyon | deep fish |
| 214 | Warm ocean | open sea, warm | water | turtles, dolphins |
| 215 | Cold ocean | open sea, cold | water | whales |
| 216 | Whale-fall grounds | abyssal, rare | bones | scavengers |

## 9. Rare and strange (14), each at most ~0.1-0.5% of land

| # | Biome | Where | Ground | Life |
|---|---|---|---|---|
| 217 | Weird rock spikes | weirdness districts | stone spires | none |
| 218 | Petrified forest | old, volcanic ash | petrified wood | sparse |
| 219 | Crater field | impact sites | glass, breccia | none |
| 220 | Crystal flats | evaporite, rare | selenite crystals | none |
| 221 | Glass desert | arid, impact or fulgurite | glass | none |
| 222 | Giant sinkhole forest | karst, rare | sinkhole floor jungle | endemics |
| 223 | Fossil badlands | old sediments | bones in rock | none |
| 224 | Tar pit plain | oil basins | tar pools | trapped bones |
| 225 | Reactor valley | uranium sandstone | glowing ore | none |
| 226 | Bonsai cliffs | wet cliffs, rare | rock | tiny twisted trees |
| 227 | Floating-rock highlands | weirdness, very rare | arches, overhangs | moss |
| 228 | Glowing mushroom marsh | wet, fungi-rich, rare | mycelium, water | glowing fungi |
| 229 | Rainbow hills | layered colourful clay, rare | striped clay | none |
| 230 | Giant tree grove | very wet, old, rare | moss | giant trees |

## Notes

- That's 230 entries. Some will merge when built (e.g. warm/cold ocean become one ocean with water temperature).
  Expect about 200 real biome ids.
- Cave biomes are separate. The cave themes already exist (31 types); they stay their own list.
- Order of work (roadmap step 4): first split the existing 15 into the climate grid (sections 1-6, about 120
  biomes, mostly ground and tree changes). Then the landform and water biomes (coasts, wetlands, volcanic,
  ocean), which already have their landforms from geodiversity round 2. Then the rare biomes.
- Step 5 (small biome decorations): each biome gets its own ground-cover mix, fallen logs, rocks, flowers, shrubs,
  nests, mounds and similar, from the plant-community blocks plus new ones.

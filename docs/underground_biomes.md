# Underground biomes by depth (draft)

The 29 cave types stay; this adds about 50 deeper underground biomes, so the world changes as you go down. They
follow the five hardness layers (about 680 blocks each, then a thinner bottom one over bedrock) and the four lava
kinds. Each layer has its own look, light, rock, liquids, ores and danger, and a few biomes that only exist there.
The shallow cave types (moss, root, vine, ice and so on) keep the top layer close to the surface world.

Each entry names: where it's picked, what it looks like (rock, floor, light, liquids) and what it's for
(resources, danger and creatures for the cave habitat table). Like the surface, every one of these must exist
within the 128 km square around the spawn.

## Layer 1: the near underground (surface to ~680 down). Sediments, water, roots, the familiar.

| Biome | Where | Looks like | For |
|---|---|---|---|
| Aquifer caves | under wet land, sandstone | dripping walls, water-filled lower passages, wet sand | water, clay; blind fish |
| Flooded karst | limestone, under rivers | flooded tunnels, sumps, underground river | fish, dripstone; diving |
| Coal-seam galleries | coal basins | black seam walls, firedamp pockets | coal, gas danger |
| Clay pits | under floodplains | soft clay chambers, muddy water | clay, fireclay |
| Bone caves | old sediments | bone floors, fossils in the walls | fossils, bones |
| Tar seeps | oil basins, shallow | tar pools, oil-soaked walls | tar, crude oil; trapped bones |
| Root labyrinth | under old forests | thick roots through tunnels | wood, fungi |
| Bat roosts | any, shallow | high domes, guano floors | guano (fertiliser); bats |

## Layer 2: the middle deep (~680-1,360). Metamorphic rock, fungus country, the first heat.

| Biome | Where | Looks like | For |
|---|---|---|---|
| Fungal forest | moist, under forests | giant mushrooms, mycelium floors, spore haze | food, fibre; fungal creatures |
| Glowcap hollows | damp | blue-green glowing caps light the caves | light source; spore creatures |
| Marble halls | marble bands | white polished chambers, tall columns | marble; quiet, beautiful |
| Schist slots | schist bands | narrow tilted slots, mica glitter | mica, garnet |
| Underground lakes | large caves | still black lakes with islands | water; aquatic creatures |
| Underground rivers | karst and faults | fast rivers, waterfalls into chambers | travel routes |
| Vein galleries | fault zones | quartz veins with ore in the walls | ores (lead-zinc, silver, gold) |
| Salt halls | evaporite bands | white salt walls, brine pools | salt, potash, lithium brine |
| Gas pockets | over gas reservoirs | sealed chambers, no light, bad air | gas; danger |
| Warm springs | over the first magma | hot water pools, mineral terraces | hot water, sulfur |

## Layer 3: the hot deep (~1,360-2,040). Granite and gneiss, crystals, real heat.

| Biome | Where | Looks like | For |
|---|---|---|---|
| Crystal depths | granite, pegmatite | huge quartz and amethyst crystals, refracted light | crystals, lithium; crystal creatures |
| Geode fields | volcanic rock | many geodes, hollow chambers | gems |
| Selenite caverns | gypsum, hot | giant crystal beams across chambers | selenite; heat danger |
| Gneiss canyons | gneiss bands | banded walls, deep chasms | building stone |
| Steam vents | over magma | steam jets, scalding pools, mineral crusts | sulfur; heat |
| Magma-lit chambers | lava kind 2 | red glow from lava pools and falls | light; heat creatures |
| Obsidian halls | where lava met water | glassy black walls, cooled flows | obsidian |
| Deep fungal forest | moist, deep | dark purple giant fungi, bioluminescence | rare fungi |
| Pegmatite pockets | granite contacts | giant crystals of feldspar, mica, tourmaline | lithium, tin, rare gems |
| Ore caverns | rich districts | walls dense with ore | ore; guarded |

## Layer 4: the deep (~2,040-2,720). Gabbro and ultramafic rock, lava everywhere, the dangerous world.

| Biome | Where | Looks like | For |
|---|---|---|---|
| Lava sea shores | big chambers | lava lakes with shores and islands | heat creatures; deep ores |
| Basalt column halls | gabbro, cooled lava | hexagon columns, black sand | basalt |
| Serpentine galleries | ultramafic | green waxy rock, asbestos-like fibres | nickel, chrome, magnesite |
| Chromite seams | ultramafic | black banded seams | chrome, platinum-group |
| Sulfur vents | volcanic | yellow crystals, acid pools, sour gas | sulfur; acid danger |
| Abyss chasms | faults | bottomless-looking rifts, bridges of rock | travel danger |
| Infested depths | deep, isolated | nests, webs, blight across whole chambers | many creatures; loot |
| Diamond pipes | kimberlite | blue-grey pipe rock in a vertical shaft | diamonds |
| Hot-rock tunnels | geothermal | glowing hot walls | geothermal power |
| Petrified forest (buried) | old ash layers | stone trees in ash | petrified wood |

## Layer 5: the floor (~2,720 to bedrock, thinner). The hottest, hardest, strangest.

| Biome | Where | Looks like | For |
|---|---|---|---|
| Magma ocean | deepest lava kind | huge chambers of white-hot magma | end-game heat |
| Bedrock shelves | just over bedrock | ledges of hardest rock over magma | the floor |
| Mantle windows | rare | green peridotite, glowing cracks | rare deep ores |
| Deep crystal cathedral | very rare | gigantic crystal chambers | end-game gems |
| Pressure caves | deep | dense, crushed rock, small tight caves | hard rock |
| Ancient voids | very rare | huge empty dark chambers | discovery |
| Iron-nickel depths | deep iron | metallic native iron | native iron/nickel |
| Ember fields | lava 4 | floors of cooling cinders and embers | heat creatures |

## Notes

- That's 46 new underground biomes plus the existing 29 cave types, about 75 in all.
- Light changes with depth: dark near the top, fungal glow in the middle, lava glow below. That makes each layer
  readable at a glance.
- The surface still drives the shallow layers (moss under forest, ice under glaciers). Rock and lava drive the deep
  ones.
- Mob spawning (roadmap step 7) reads these through the cave habitat query, with danger rising by layer.

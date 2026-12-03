# Final pass (2026-12-03, build v75)

Three checks the owner asked for: everything planned is in, the quality matches the plan, and the Bryce folder is
rebuilt with seasons, optimization and weather.

## 1. Planned vs implemented

**In the game**

| Area | Status |
|---|---|
| Surface biomes (docs/biomes.md) | 230 / 230, all present within 128 km |
| Biome descriptions as the build reference (docs/biome_descriptions.md) | built section by section |
| Underground depth biomes (docs/underground_biomes.md) | 46 / 46 (aquifer caves ... ember fields) |
| Older cave themes (29) and the weird / lining cave types | 14 of the 36 extra types (the weird set, glow-worm grotto, frozen waterfall) |
| Deep world: 5 hardness layers, tilted dithered bands, lumps, 4 lava kinds, lava 5% per 500 down | in |
| Geodiversity round 1 (folds, faults, intrusions, karst, hydrothermal, rock families, plants ...) | 29 / 29 |
| Geodiversity round 2 (glacial, desert, volcanic, river, coast, ocean floor, rock detail, spectacles) | 66 of 70 named features |
| Liquids (sea, brackish, muddy, mud, tar, crude oil, brine, slush, hot water, quicksand, acid) | 11 / 11 |
| Ores and resources (catalog) | 54 / 54 catalog items have blocks |
| Gemstones (ruby, sapphire, emerald, aquamarine, topaz, tourmaline, opal, jade, lapis, turquoise, agate, jasper, amber, diamond) | 14 / 14 |
| Rare natural sights and special sites | 19 / 19 within 10 km |
| Creatures: roster, models, textures, spawning (surface and caves) | 320 species, 320 / 320 can spawn |
| Drops: shared parts, unique drop per creature, pelts, horns, ivory, wool, insect products, knife bonus | in |
| Seasons (leaves, snow, ice, HUD) | in |
| Weather and sound (v73, separate thread) | in |
| Field guide (J) and survey (G) | in |

**Not built yet**

- 22 of the 36 extra cave types: the cave shapes (spiral shafts, pits, tube networks, natural bridges, skylight
  caves, stepped rimstone pools, maze, cathedral) and several linings (gypsum flowers, cave pearls, helictites,
  mineral rainbow, echo, wind, mud, guano, ochre).
- Coastal spits and tombolos; varved lake clays and turbidite beds.
- Termite-mound clay (from mound blocks).
- Farmable spawn conditions (design note in docs/README.md only).
- Field guide pages (habitat, food, drops, farming needs per creature).

## 2. Quality against the plan

- Completeness (docs/verify): biomes 230/230, sites 19/19, creatures 320/320. Blocks 465 of 506 seen in the
  sampled chunks; never seen: the new trees (elm, walnut, monkey puzzle, date palm, bristlecone) and some older ones
  (cherry, Joshua tree, aspen, apple), 11 saplings, the new minerals (gem gravel, stibnite, native platinum, barite)
  and REE/Nb ores, carbonatite, dolostone, graphite, brine rock, hops, beaver dams. Some may only be rarer than the
  sample reaches; a direct placement query per tree and mineral would settle it.
- Biome look-alikes: 1 pair left (warm reef shallows ~ coral reef); 227 of 229 distinct.
- Creature models, blind check: 261 / 320 identified (82%), up from 39% and 77% (docs/model_review_round3.md).
- Landmarks in game (docs/shots/views/v75c_landmarks.jpg): the gorge, needle, great sinkhole and volcano read well.
  The dune sea still shows flat sand with no dune ridges. Flat white patches show in the far distance in several
  angled views; worth a look (distant terrain or water drawn without colour).
- Cave types: geodes and the 4 tube kinds can't be confirmed by the cave census (they aren't cave themes).

## 3. Rebuild

The Bryce folder is on the latest shared branch (v75) with seasons (mine), optimization (world generation on worker
threads, frame-time stats; merged from the optimization thread) and weather and sound (v73, merged from the
creatures thread). It builds and the tests pass (pottery 72, core 289). Fixed on the way: screenshot runs now wait
until the background generator has finished (shots captured half-loaded worlds after the threading change), and the
shot scripts allow enough frames for a fast build to load. The measurement-only perf-baseline branch is not merged.

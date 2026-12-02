# Design reference

**docs/design-master.md is the single design reference** (the owner's combined document: handoff, world generation
and winter, ore and fluids, terrain/volcanoes/glass/transport, raw materials by stage, worldgen resource catalog,
farming and ecology, and the day-by-day estimate). It replaces the separate design files that used to live here.

## Owner decisions on top of the master doc (2026-12-02)

- World height: 4,096 layers, Y -3071 to +1024, sea at Y 0 (as in the master doc). Terrain heights follow its
  height-target table: valleys +20..75, uplands +75..300, ridges +300..550, large ranges +550..750, rare summits +800..930.
- Riding horses: added to the animal roster (developed-homestead transport: riding, pack gear, wagons).
- Glider: added (precision era onward; scouting and light cargo from high ground).
- Obsidian: usable for sharp things only (cutting and stabbing: knives, blades, spear and arrow points, scrapers).
  Never for digging of any kind: no obsidian picks, shovels, hoes or other digging tools.
- Pacing: the ~270-hour typical first clear from the day-by-day estimate.
- Big animals (owner, 2026-12-02): add megafauna such as elephants (savanna and warm forest) and hippos (warm rivers
  and lakes), which the master doc's roster doesn't have.

## World-gen notes for later

- Biome edges from the air (owner, 2026-12-02): on flat land, biomes read as hard coloured discs from above (the
  white tundra/snow ovals are the worst). Acceptable for now, but add more blending between biomes later:
  wider ragged transition zones (dithered/noisy borders over tens of blocks instead of ~8), surface-block and
  grass/leaf tint gradients across the border, and mixed trees in the overlap.
- Rivers (owner, 2026-12-02): the valleys rivers carve are too extreme (deep dark trenches from the air), all rivers
  are one size, and there are no small streams or tributaries feeding them. Later: a range of river sizes, shallow
  valleys for small ones, and tributary branches that join the main rivers.
- Ocean floor (owner, 2026-12-02): make it more interesting later: continental shelves and slopes, abyssal plains,
  mid-ocean ridges and trenches you can see, seamounts, submarine canyons off river mouths, reefs in warm shallows,
  kelp, sand ripples, vents.
- Mycological layer (owner, 2026-12-02): add a fungal noise layer of its own: where mushrooms, fungal growth,
  mycelium ground and mushroom forests occur (and later underground fungal caverns and fungus resources/mobs),
  instead of mushrooms only coming from one biome.
- Age layer (owner, 2026-12-02): geological age in four bands, deeper finds bigger (huge dinosaur skeletons and large
  oil reservoirs deep; small bones at the surface):
  older: tar pits, geysers, big underground oil, deep fossils; old: some oil, geysers, hot springs, medium-depth
  fossils; aged: rare oil, shallow fossils, surface bones; recent: no oil, rare shallow fossils, more surface bones.

Screenshots from builds are in docs/shots/.

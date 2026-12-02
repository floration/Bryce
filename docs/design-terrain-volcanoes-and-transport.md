# Bryce · Terrain, volcanoes, glass, and transport

These are design options to keep alongside the current world-generation specification. The current baseline has sea level at Y 0, a floor at Y −1024, natural peaks around +200, and a build ceiling at +383. This proposal tests taller ranges and a greater role for transport. Treat the new numbers as tuning targets.

## Continental geography

Start on a **large continent with coherent rivers, mountain ranges, and coastlines**. The starter valley should support the early game, and the home continent should have viable routes to all mandatory industry. Use inland seas, real oceans, peninsulas, and island chains to create worthwhile marine routes. Try **60–70% land over the broad starter-region map**, including the surrounding coasts. Individual continental interiors can be almost entirely land. A map intended for seafaring can use a different preset.

Give every transport era a reason to exist. Footpaths cross rough terrain, horses range across the countryside, a short rail spur solves an ore-haul problem, roads connect several destinations, and coastal ports exchange bulk goods. Put passes and river corridors between most starting and industrial regions. Save terrain that requires a major tunnel or long sea crossing for rewarding alternate routes and late expansion.

## Height targets

Use **local relief**, the rise from a neighboring valley, as the scale that makes a pass, waterfall, or launch ledge matter. The vertical budget above sea level serves those jobs. The budget below sea level serves geological bodies and long-lived industrial sites.

| Terrain | Proposed natural elevation | Intended role |
|---|---:|---|
| Beaches and coastal flats | Y 0–25 | Port sites, tidal margins, and gentle grades. |
| Starter valley floors and terraces | Y +20–75 | An accessible camp, farmland, and room for an early workshop and rail yard. |
| Rolling hills and ordinary uplands | Y +75–180 | Short climbs, quarries, streams, and small watershed divides. |
| Common mountain ridges | Y +180–300 | Visible ranges with passes, winter exposure, and distinct high-country resources. |
| Large ranges | Y +300–450 | Major regional terrain, long slopes, tunnel choices, and room for useful glider descents. |
| Rare alpine summits or major volcanoes | Y +500–650 | Occasional landmarks. A local +450 can still look enormous when it rises from a low valley. |

Prototype typical ranges to **+300–450** before deciding on rare +650 peaks. If the +650 variant ships, raise the build ceiling to **Y +767** to keep real build space above summits. Keep the **−1024 floor** already written into the mining plan. A future −2048 experiment can use these same surface ranges. Sparse vertical sections keep a deeper address range from turning into a full column of loaded voxels.

## Terrain generation

Use several coherent fields, with some calculated from others. Keep generation deterministic across chunks, and work at a scale larger than a visible chunk before adding local detail.

| Field or pass | Function |
|---|---|
| Continentalness | Broad landmass, shelf, coast, continental interior, and ocean. Generate the form at low frequency. |
| Uplift and ridge direction | Coherent mountain belts, low ridges, broad plateaus, and shallower border hills. Keep passes possible. |
| Erosion and local relief | Smooth lowlands, cut valleys through uplift, create terrace benches and cliffs, and vary slopes along freight corridors. |
| Terrain variation | A low-weight mask for badlands, isolated spires, rocky knobs, and unusual local terrain that should remain uncommon. |
| Drainage | Derive main rivers, lakes, and outlets from the regional elevations and catchments. Carve connecting channels before chunk-scale rocks and habitat. |
| Temperature | Use broad climate zones, then modify by elevation, season, and local conditions. |
| Moisture | Use regional rainfall, prevailing winds or a simple rain-shadow proxy, and wetness near drainage. Select forest, grassland, or desert against temperature. |
| Geology | Overlay bedrock provinces, sedimentary basins, intrusions, and localized volcanic systems. Erosion exposes their strata. Ore generation uses the host rock. |
| Surface detail and validation | Add gravel, soil, caves, habitat, plants, and small shapes. Validate starting water, cover, early ores, routes, and a viable freight and resource envelope. |

## Volcanoes and volcanic materials

Generate extinct and dormant volcanic districts more often than active ones. An extinct district can give players a basalt plateau, caldera lake, eroded lava tubes, and old glass flows to explore. An active district can add localized vents, visible lava, geothermal water, and hot rock. Surface volcanoes connect to the geological system described in the ore specification. A full eruption system is a possible later feature. It can use local warnings and predictable affected areas if developed.

Use the same local thermal systems already planned for underground workings and winter. A workshop near geothermal heat can use that heat to keep equipment warm, while freight routes still need room around stable hot areas and vents.

| Material | Where it fits in Bryce |
|---|---|
| Basalt | Old and new flow fields. Bulk building stone, crusher aggregate, pavers, and some native copper host rock. |
| Andesite | Slopes, plugs, and older flows around certain volcanic ranges. General quarry stone, with its own texture and material grade. |
| Rhyolite | Silicic flow and dome districts. Decorative or usable quarry stock, and a prospecting clue for natural glass nearby. |
| Obsidian | Volcanic glass in specific cooled flows. Early sharp but brittle cutting edges, precision scraping, and decoration. Flint works for the same early progression; steel handles picks, impact tools, and machine loads. |
| Pumice | Light porous volcanic material. An optional lightweight aggregate or mild abrasive. |
| Scoria | Vesicular material in cinder fields. An optional drainage fill or lightweight road and construction aggregate. |
| Tuff | Consolidated ash beds useful as quarry stone where suitable. Some characterized volcanic material can become an optional binder additive. |

Start with basalt flows, cooled volcanic terrain, and obsidian. Andesitic and rhyolitic sites can use authored flow forms and a shared fluid model before any wider eruption simulation. [USGS on obsidian](https://volcanoes.usgs.gov/vsc/glossary/obsidian.html) · [National Park Service on igneous rocks](https://www.nps.gov/subjects/geology/igneous.htm) · [National Park Service on volcanic eruptions](https://www.nps.gov/subjects/volcanoes/volcanic-eruptions.htm)

## Manufactured glass

| Family | Player-facing uses and progression |
|---|---|
| Ordinary clear glass | Early kiln-derived glassworks produce windows, jars, light covers, and eventually greenhouse panes. Cast and shape it before making higher-grade equipment. |
| Heat-resistant glass | A later borate-compatible line produces rugged lab vessels, selected instrument covers, and other thermal-cycling parts. |
| Tube and electrical glass | Electronics recipes specify test-passed glass for sound seals and suitable electrical behavior. This can be a recipe and grade within the specialty glass item family. Use separate matched metal feedthroughs and ceramics where the device requires them. |
| Optical blanks and polished optics | Use selected clear stock and grinding to make survey lenses, measuring instruments, and later fab optics. A useful early lens can make prospecting and inspection more informative. |
| High-purity silica glass | Late material for optical fiber and suitable UV or clean-process equipment. Requires a verified silica stream and controlled fabrication. Reserve fab quartz and fiber feedstocks for the grades that actually need them. |
| Decorative variants | Clear, colored, patterned, and frosted finishes. Share basic glass recipes and add optional finishing steps when different appearance is the purpose. |

The automation seed only needs to reproduce the glass recipes used by its own equipment. Treat high-volume panes, heat-resistant parts, and optical grades as separate orders so a shortage can be diagnosed.

## Transportation ladder

| Unlock window | Mode | Job it solves |
|---|---|---|
| Start | Walking and footpaths | Scouting, foraging, short trips, and marked safe paths back to shelter. |
| Homestead | Handcart, raft or simple boat | Move clay, fuel, or cobbles along prepared paths. Use rivers and lakes as early crossings or local routes. |
| Developed homestead | Horse or other draft animal, pack gear and wagon | Fast overland scouting and moderate freight on roads. Add husbandry, tack, a pen, water, and feed. A horse for riding is a proposed addition to the current roster. Existing planned draft cattle can pull a wagon. |
| Ironworks | Short rail, minecarts, rope or mechanical hoist | Haul high volumes reliably along a fixed route. A mine spur, siding, ramp, or shaft gives rail a clear first job. |
| Steam and early electrical industry | Powered rail and a road vehicle | Rail carries consistent bulk output along good grades. A powered truck can branch among several mines, carry repair parts, or open a site while track is still being built. Start with one viable drivetrain before adding vehicle variants. |
| Precision era onward | Glider | Scout from high ground, descend into remote valleys, or return quickly from a summit. Carry the pilot and light cargo. Use clear launch and landing constraints and a separate return or lift plan. |
| Mature industry | Trains, cargo vessels, powered lifts and more capable vehicles | Long-distance bulk freight, intercoastal or island trade, deep mines, and regular movement between production sites. |
| Computing and autonomy | Remote dispatch and automated logistics | Trains, vehicles, ore lifts and material pipelines run scheduled routes, reserve capacity, and react to failures. Late aircraft for survey or urgent deliveries can be an optional extension. |

Horses, carts, gliders, roads, rails, and ships handle different travel patterns. Preserve a useful job for each. In the first terrain playtest, compare walking, horse, cart, and rail on the same loop. Then compare a direct mountain route with a gentler pass, a tunnel, and one glider descent. Test whether the mountain and coastline are far enough apart to justify changing transport and close enough to route freight without tedium.

## Existing design references

- [Bryce-World-Generation-and-Winter.md](https://chatgpt.com/library?file_id=libfile_c55f8e76b3808191888f42440f3dca5d&account_id=personal)
- [Bryce-Ore-Generation-and-Fluid-Extraction.md](https://chatgpt.com/library?file_id=libfile_db942f71d56081918f02259dcc3a65be&account_id=personal)
- [Bryce-Farming-and-Ecology.md](https://chatgpt.com/library?file_id=libfile_ff979f69156c8191b7fa0b22251cb716&account_id=personal)

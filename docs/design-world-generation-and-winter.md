# Bryce · World generation, materials, and winter

Bryce generates terrain, drainage, climate, habitats, and geology as overlapping layers. A forest tells you something about trees, food, and weather. A visible bed of limestone tells you where to look for chert or a suitable quarry. A river ties the two together by carrying gravel and mineral clues, exposing clay in its banks, and giving the player a route and power site.

This is a proposed generation specification. The depths, distances, material counts, and winter multipliers are starting points for playtests. Use the detailed resource catalog to define individual deposits and the ecology plan for species and harvests.

## Winter

| System | Proposed rule |
|---|---|
| Crops | Use crop-specific temperature tolerance and the temperature of the growing space. Frost-sensitive crops stop growing in cold soil and may die after sustained frost. Hardy crops can persist in dormancy or ripen more slowly where conditions allow. Protected, warm growing spaces can continue production. |
| Dirt | Frozen dirt costs more digging time and tool wear. Apply the effect to the soil or sediment cell using its local temperature and moisture. Wet loam and clay feel much harder once frozen. Dry sand gets a smaller penalty. Below the local frost zone, or under an enclosure that stays warm, use the normal material properties. |
| Exposed machinery | Machines exposed to sustained cold wear faster while operating and are easier to break, especially under high load or when already worn. Use the temperature at the machine. An indoor machine in a completely cold shed can still be cold, while an insulated and warmed machine can operate normally. |
| Player | Outside cold lowers body temperature. Shelter and clothing change exposure. A fire or other warm interior restores warmth. A cold morning gives a reason to prioritize the hearth, indoor work, and warm gear. |

**Starting balance.** Try about 1.5–2× digging time in frozen moist soil and 1.25–1.75× operating wear in persistently cold machines. These are gameplay multipliers. Let the existing wear system make cold failures more common as condition falls. Show *cold*, *warming*, and *warm* on the machine status and display the wear effect. A machine sitting idle in a cold yard does no operating work. Keep seasonal rules to the four effects above for the first pass.

**Temperature propagation.** Store a coarse regional temperature for distant sites, modified by season and elevation. A loaded site's enclosure, installed heat, and machine conditions modify that temperature. Track cold exposure over time so a brief dusk dip does not toggle failure risk every few seconds. Treat broken heat supply and the return of heat as events during distant simulation. Apply the same wear conditions to player-built and autonomous sites when simulated nearby or far away. Autonomous sites can maintain their enclosures or heat systems and schedule lower-risk work.

## The starting valley

Build each starter valley around a **small watershed**, with a river terrace, woodland edge, meadow, marsh fringe, and one reachable rocky cut. The shape, compass directions, side stream, and forest mix vary by seed.

| From spawn | What to guarantee |
|---|---|
| Within roughly 2–5 minutes on foot | A drinkable spring or river access, roughly 6 easy-to-find flint or chert pieces with a larger local supply, deadfall for a starter fire, fiber and tinder, forage, and a bank, overhang, or similar place usable as first-night cover. Make at least one viable shelter option obvious before the first night in a 24-minute day. |
| Within roughly 5–10 minutes | An above-flood terrace large enough for camp and the first shop, decent loam, wild wheat or another early seed source, timber, reeds, sand and gravel, a common-clay cut, coherent building stone, and some suitable early food habitat. A chicken group can live at the meadow or woodland edge. |
| Within a short prospecting trip | One findable copper exposure, river placer tin or accessible hard-rock tin, a reachable refractory-clay exposure, limestone, and at least one viable mechanical-power site. Spread these among connected directions, with surface clues pointing toward each source. |
| First industrial district | Shallow starter iron above standing water, a bulk extension, an abrasive source, and space for a haul road or rail connection. Larger bodies and more demanding extraction methods arrive after the player has relevant tools. |

These are route times to test in-game. A flat valley can have resources farther away in blocks than a broken valley at the same travel time. Validate the actual route over terrain, water, and crossings. Spawn during the growing part of the year, with sufficient time for the first hardy crop and early preparations before regular frost.

## Surface biomes

Treat **climate biomes**, **landforms**, and **habitat overlays** as different data. Mountains, rivers, and coasts are landforms. A mountain can be forested below treeline and alpine above it. A river can cross forest, grassland, marsh, and desert. Rainforest and temperate woodland are climate and vegetation zones.

| Surface biome | Terrain and natural resources | Plants, animals, or habitat |
|---|---|---|
| Temperate meadow and prairie | Open build sites, loam, ribs of bare rock, alluvial soils in low spots | Wild wheat, flax, clover, meadow flowers, rabbits, deer, grazing habitats |
| Temperate mixed forest | Timber stands, duff and forest soil, stream cuts, deadfall | Oak, maple, birch, hazel, berries, bees and deer where habitat fits |
| Dry pine woodland and sandy heath | Sandy loam, exposed ridges, dry streams, recoverable timber | Pine resin, straight poles, berries in favorable patches, rabbits along edges |
| Cool conifer forest and taiga | Forest floor, cool streams, rocky cuts, frost-prone workplaces | Spruce, pine, birch or cedar by region, berries, deer and cold-water fish |
| Warm wet forest and rainforest | Dense vegetation, wet channels, thick weathered profiles where geology supports them | Rubber trees where supported, resins, fiber and dense timber. Warm valleys support some cultivated crops. |
| Dry grassland and savanna | Open freight routes, seasonal water, productive soil at the right sites | Tough grasses, oilseed, grazing stock by habitat, sheltered warm crops near water |
| Desert and scrub | Exposed rock and gravel, dunes, dry washes, occasional springs | Sparse forage and fiber plants. Flooded washes can concentrate gravel. Rocky exposures improve visibility for prospecting. |
| Salt flat and playa | Salt crust, dry mud, brine, gypsum or borate bodies where present | Salt-tolerant fringe plants and sparse animal use. Water for industrial plants may need its own supply. |
| Freshwater marsh, bog and swamp | Peat or organic mud, common clay, some shallow bog iron, drainage and flood constraints | Reeds, willow, aquatic forage, ducks, carp or catfish where appropriate |
| River floodplain and terraces | Fertile surfaces, clay cutbanks, sand, gravel, pebbles and connected placers | Grain and pasture sites above floods, reeds near the water, perch or carp in suitable slow reaches |
| Rocky upland and alpine slope | Cliffs and scree, exposed bedding or veins, fast headwaters and wind sites | Upland goats where habitat fits, cooler conifers below treeline, trout in suitable streams |
| Tundra and snowfields | Thin soils, frost, scree, snow cover, occasional exposed outcrops | Low biomass and seasonal forage. More useful as a transit or resource district than as the default spawn. |
| Coast, dunes and estuary | Sand, gravels, tidal mud, brackish water, heavy-mineral layers in selected shorelines | Coastal fishing, reed beds, herring schools where appropriate |
| Open ocean and offshore shelf | Saltwater, submerged shelves and transit between coasts | Marine harvesting in suitable water. Offshore extraction can wait until equipped freight and marine gameplay call for it. |

Assign species to habitat conditions, including food, water, temperature, and cover. Bee nests belong in suitable old trees, wheat in the right open ground, and fish to connected water with the right conditions. Animals can roam across boundaries. Generate the few species needed to start within reliable reach. Other populations and plants can be regional.

## Landforms, water, and underground districts

Generate region-scale ridges and basins before rivers. Derive larger rivers from connected catchments. Let regional river paths establish valleys, terrace benches, springs, wetland margins, terraces, gravel bars, and lake or coastal outlets before fine terrain carving. A player should be able to follow a gravel clue upstream to a parent district on a sensible map.

| Geologic district | Main resource jobs | What the player sees |
|---|---|---|
| Carbonate hills and karst | Limestone, dolostone, chert, and selected lead-zinc, silver, indium or fluorite | Bedded walls, springs and swallow holes, limestone bluffs, chert float, selective vein exposures |
| Iron ridge and adjacent basin | Hematite and magnetite, possible shallow bog iron nearby, plus sedimentary coal, fireclay, and other regional beds | Colored ironstone, ridges, iron-stained seeps, coal or clay bands in cutbanks |
| Granite upland and pegmatites | Tin, tungsten, mica, feldspar, ordinary quartz, selected high-purity quartz and optional spodumene | Coarse veins, contact zones, and heavy gravel traces farther downstream |
| Copper intrusive district | Native or oxidized starter copper, bulk chalcopyrite, possible molybdenum, gold or silver | An oxidized cap, stained fractures, or a small workable exposure over a deeper source |
| Mafic and ultramafic belt | Nickel-copper, cobalt credits, chromite, magnesite, and some nickel laterites where climate and rock agree | Mafic outcrops, bands, mapped contacts, weathered caps over the right rock |
| Metamorphic belt | Graphite, garnet or emery, slate, schist, gneiss, marble, and hard aggregate | Foliated or banded stone, folded beds, and particular abrasive or graphitic seams |
| Sedimentary petroleum and coal basin | Coal, oil, gas, gas or oil byproducts, and selected sandstone-hosted uranium | Seams in cuttings, seeps, surface samples, and surveyed reservoir prospects |
| Closed evaporite basin and sedimentary belt | Halite, salt or lithium brines, gypsum, borates, trona, potash, and separate phosphate targets | Salt crusts, springs, pale strata, brine wells, and chemically distinct beds |
| Weathered plateau and bauxite fields | Bauxite, kaolin in suitable parent materials, and selected warm-weather nickel deposits on different host rock | Distinct weathered caps and assay targets |
| Ancient or active heavy-mineral coast | Ilmenite and rutile, suitable silica sand, and selected co-product minerals | Dark heavy bands or unusually clean isolated sand bodies |
| Rare intrusive district | Optional rare earths, niobium, and industrial diamond in suitable distinct bodies | Regional geologic clues and late survey targets. Give these their own formation rules. |

A wet climate can help form a weathered cap over appropriate rock. It does not make every warm wet biome a bauxite zone. A gravel bar may carry placer material if the upstream catchment actually drains a suitable source. Use one deterministic deposit body to generate the mineable blocks, surface float, samples, and nearby clues. Thick coherent layers supply bulk building material. Dikes, veins, placer lenses, caps, and reservoirs use varied geometry.

## Depth and underground structure

**World bounds are Y −3071 through +1024 inclusive**, for **4,096 addressable Y coordinates**. The top ocean water block is **Y 0**. There are 3,071 layers below it, 1,024 above it, and the Y 0 layer itself. The bottom eight layers, **Y −3071 through −3064**, are unmineable basal rock. **Y −3063** is the deepest mineable voxel. Use local overburden and host geology for ore placement. Lava follows local volcanic systems and can vent at the surface.

The [ore generation and fluid extraction specification](https://chatgpt.com/library?file_id=libfile_db942f71d56081918f02259dcc3a65be&account_id=personal) lists the host, depth, shape, and rarity of each ore, raw mineral and reservoir. It also defines the well and injection systems.

| Layer or elevation | Gameplay |
|---|---|
| Ordinary valley and lowland surfaces, roughly Y +15 to +80 | Fishable water, starter clay, gravel, agriculture and easy freight routes |
| Uplands and foothills, roughly Y +75 to +300 | Cross-sections, quarries, passes, and small watersheds. |
| Ordinary to major ranges, Y +300 to +750 | Headwaters, glider launch sites, tunnel opportunities, and larger height changes. |
| Exceptional alpine peaks or volcanoes, Y +800 to +930 | Rare landmarks with build space above them below +1024. |
| 0–4 blocks below local ground | Grass or litter cover, topsoil, shallow clay or organic sediment depending on position |
| About 2–18 below ground where present | Subsoil, alluvium, sand and gravel lenses, weathered rock, and small surface-connected deposits |
| Roughly 8–60 below ground | Early adits, quarries, weathered ore, reachable coal or iron and the first wet workings |
| Roughly 40–150 below ground | Bulk veins and beds, larger mining levels, varied water access, and reasons to invest in lifts or longer haul routes |
| Roughly 150–450 below ground | Selected mechanized deposits, with powered drainage, lifts, and freight. |
| Roughly 350–950 below ground | Large bulk extensions, industrial wells, and multi-level automated mines. |
| Roughly 800–1,800 below ground | Deep mining districts reached through surveyed shafts or long drill runs. More heat in many regions and larger underground rooms at selected sites. |
| Roughly 1,650–2,700 below ground | Exceptional industrial targets, rare deep pipes, and some major thermal fields. |
| Roughly 2,600–3,000 below ground where the absolute floor permits | Rare outer-tier projects tied to a viable deposit, connected cave or reservoir. The player can operate these from a surface station or use an express lift for visits. |
| Near the lower generation bound | Mostly competent host rock with a clear excavation limit |

Depth bands are priorities, and overlap deliberately. Exposed strata may outcrop because a valley or mountain cuts through them. Use access difficulty, geology and grade to distinguish starter ores and late bulk projects. Deeper ores can pay for larger infrastructure through quantity. Every mandatory feedstock needs at least one path reachable before the upgrade it makes. A player should never need their first pump to drain the only iron needed for that pump.

A player can prospect at depth with core samples, then commission a powered borer and ride a lift to the new working. Let construction and bulk excavation proceed unattended after setup. Mandatory starter sources stay within reach of early tools and transport.

Use **sparse vertical subchunks** so the full height is not allocated in every surface column. For compact bounded voxel Y values, use **Y + 3071** to map the world to unsigned values **0–4095**. The inverse subtracts 3071. A 32-voxel vertical section gives **128 addressable sections** when indexed from this biased floor. Keep the occupied sections sparse and version the encoding in saves. Undisturbed solid rock should be resolved from the regional generator on demand. Distant mines can track extracted volumes and section changes without loading the full shaft. Resolve base geology lazily, mesh exposed or modified sections, and save excavation and factory changes separately. Larger seams cross chunk boundaries deterministically. Industry and distant mining should track actual stock and work even when the visual chunks are unloaded.

## Cave environments and underground temperature

Apply a rising geothermal baseline with **local overburden**. Add volcanic and hot-water anomalies, ventilation through surface-connected openings, and season or ice effects where applicable. A deep ordinary mine gets warmer with depth. A shallow cave can be colder than its surface entrance. Choose cave profiles with host rock, relief, moisture, and thermal conditions, and let their boundaries follow caverns and passages.

| Cave environment | Placement and content | Gameplay |
|---|---|---|
| Ordinary fractured rock and karst | Main caves, with varied cracks, shafts, stream passages, rock shelters, and occasional large rooms. Limestone zones can have distinct formations. | Familiar exploration, early shelter or passage, water clues, and access to deeper workings. |
| Mushroom cave | Moist passages connected to groundwater and sources of organic matter. Usually shallow to middle depth, with isolated deeper pockets where there is a source of nutrients. | Fungi, soft organic patches, and water clues. Flavor and food-related exploration can use the existing biological resource systems. |
| Ice cave | Rare high-country cavities or shallow cold traps with ventilation and a persistent cold environment. Generate with cold surface climate and local cave shape. | Ice, slick surfaces, cold exposure, and interesting seasonal access. |
| Geode chamber | Rare mineralized cavities inside appropriate mineral districts, from small pockets to large rooms. Can occur at several depths. | Exposed quartz, calcite, or amethyst zones. Distinct mineral faces and banding signal the local geology. |
| Flooded aquifer cavern | Water-bearing fractures and cavities connected to regional groundwater. | Geological clue, water source, or an obstacle that can justify route changes or pumping. |
| Hot and volcanic caverns | Local thermal fields with hot rock or water. Some volcanic districts have lava tubes and large connected molten pools. | Heat for machinery where useful, alternate routes around hot areas, and optional high-grade or bulk resource projects nearby. |

Rooms and corridors receive these profiles independently of global elevation bands. The same mountain can have a shallow ice cavity and deeper hot workings. A volcanic lake can exist at the surface, and a deep bedrock site can contain dry rock throughout.

## High lakes and inland seas

Ocean water tops out at **Y 0**. Rivers can connect higher water bodies to the sea through channels and drops. A separate freshwater or saline basin can keep a water surface above sea level. Set the water level from its catchment, outlet or spill point, and water balance. Keep its shoreline horizontal, including across chunks. A basin can have a seasonally variable surface within its tested capacity.

- **Valley lakes, about Y +25 to +120.** River or spring-fed bodies with connected outlets, starter fisheries, and lowland settlements.
- **Plateau lakes and endorheic inland seas, about Y +120 to +500.** Wide basins that can support ports and major internal freight routes. Give a closed saline basin an outlet-free water balance. A freshwater lake with a rim outlet can feed major rivers.
- **Alpine tarns and crater lakes, about Y +350 to +800 on suitable terrain.** Smaller high basins, seasonal ice, springs, and interesting routes. A lake with a high spill point can produce a waterfall or a viable source of falling water for industry.

A lake owns its stored water and inflow. Changes from dams, pumps, underground breaches, and overtopping should use the same water stock rather than recreating a full lake when a chunk loads. Bottom geography determines the basin, with layer and climate rules providing fish habitat and geological markers.

## Natural blocks, harvests, and manufactured variants

Yes to soil texture, named stone, and multiple aggregate sizes. Give the variants gameplay or construction distinctions and let multiple materials satisfy a general recipe. A workshop foundation can take appropriate local stone. A clay body or a purification step cares much more about the specific input.

| Group | Initial roster and distinctions |
|---|---|
| Soil | Dirt or generic fill for earthworks, loam as good starter agricultural soil, sandy loam for fast drainage, silt loam on richer floodplains, clay-rich soil for slow drainage, and organic soil or peat in marshes. Add barren subsoil or weathered regolith for fills and exposed sites. |
| Soil state | Grassy, tilled, moist, waterlogged, or frozen are states on the underlying material. Fertility and moisture change independently. Turf sits on soil and can be replaced or regrown. |
| Natural clay | Common pottery clay, refractory fireclay, and cleaner kaolin. A clay-rich garden soil can exist separately from a diggable clay seam. Grades can share a few visual clues and be differentiated by sample tests. |
| Loose sediment | Fine silt and mud, ordinary sand, clean silica sand, gravel beds, individual pebbles, hard cobbles, and scree. Gravel is a deposit and bulk aggregate. Pebbles are small loose harvests, with a knapping edge only if the actual stone is suitable. Cobbles make better early hammerstones and building material. |
| Sedimentary bedrock | Sandstone, siltstone or shale, limestone, dolostone, and conglomerate. Sandstone can be a wall block and selected clean bodies can feed silica processing. Limestone can be architecture, lime feedstock, or flux where suitable. |
| Igneous bedrock | Granite, basalt, and one coarse mafic rock such as gabbro. Use a few distinct textures, strengths, and aggregate grades. Preserve their role as host rocks for deposit rules. |
| Metamorphic bedrock | Slate, schist, gneiss, quartzite, and marble. Slate can give slabs, quartzite can be hard aggregate or suitable abrasive stock, and marble can be finished decor or carbonate feedstock where appropriate. |
| Surface and fluids | Weathered stone, snow/ice cover, freshwater, brackish and seawater, brines, seeps, and a few shallow and deep water sources. Snow cover and frozen soil have separate states. |
| Factories and roads | Packed earth, compacted gravel, cobble pavement, cut stone, brick, mortar, concrete, and asphalt. Concrete and asphalt are built products. A natural bitumen seep may be an optional resource clue. The playable early road sequence can be earth, graded gravel, and then engineered pavement. |

For the first implementation, target **6–7 soil families, 5–7 sediment and loose-rock classes, 10–13 named common rock types, and the 3 distinct clay feedstocks**, with shared material tags for basic purposes. Ore bodies, organisms, and harvestable items add breadth. An oak is one generatable organism with wood, leaf litter, possible acorns, and other useful outputs. A chicken is one population asset with eggs, feathers, manure, and meat. A copper body is one source whose ore forms and co-products depend on composition and processing. This supports hundreds of meaningful resources and products without requiring a separate terrain ID for each item or grade.

Keep a **source ledger** with source ID, region/environment constraints, observable clues, material/quality distribution, first usable method, outputs, and replenishment or depletion rules. Give biological resources a similar record for habitat, reproduction, harvest yield, and substitutes. Surface clues go in the player notebook. Later surveys refine body geometry and inventory estimates.

## Generation order and progression validation

1. Generate regional elevation, climate, bedrock provinces, and drainage.
2. Resolve geological district templates and deposit bodies from the world seed.
3. Resolve soils, loose sediment, water, caves, outcrops, and downstream clues against the regional ground.
4. Populate vegetation and animals by habitat. Place workable camp sites and openings in the starter watershed.
5. Pick a spawn that satisfies the route constraints. Validate every mandatory early material before accepting the valley.
6. Validate progressively larger reachable resource envelopes. Check the early hand-carried route, the cart/rail industrial route, and the late multi-district supply route. Verify both resources and the access method needed at each step.
7. For the final autonomous lineage, test regions for the full seed bill of materials, water and power access, space, and feasible routes. A seed can connect several districts to source its inputs, but the new factory must build those links and supply itself. Generate viable candidate regions beyond the existing frontier. Keep specialized optional inputs from becoming single points of failure for the required replication route.

**Pacing.** The existing duration estimate assumes a viable seed and ordinary upkeep. Winter adds explicit downtime, alternate work, or preparation depending on where the player builds. The 24-minute day also makes the first-night shelter route important. Before revising the overall timeline, test time-to-cover and time-to-copper over several seeds, the first winter on a modest farm, a warm versus exposed shop with identical machines, and a factory seed placed in two contrasting regions. Use those results to time, rather than assume, the new delays.

## Related design files

- [Bryce-Worldgen-Resource-Catalog.md](https://chatgpt.com/library?file_id=libfile_fbac3ad0a82c8191b312b10ee90bda9b&account_id=personal)
- [Bryce-Farming-and-Ecology.md](https://chatgpt.com/library?file_id=libfile_ff979f69156c8191b7fa0b22251cb716&account_id=personal)
- [Bryce-Raw-Materials-Ledger.md](https://chatgpt.com/library?file_id=libfile_08cff3b13bf48191ab9fc1487fa3fbb2&account_id=personal)
- [Bryce-Bottom-Up-Day-by-Day.md](https://chatgpt.com/library?file_id=libfile_8cb4497facf08191a5d4644932ce1333&account_id=personal)

# Bryce · Ore generation, wells, and the deep world

This specification gives every ore and underground mineral in the resource catalog a host, depth, geometry, rarity, and player-facing way to find and extract it. Dimensions and spawn chances are gameplay proposals. Real deposit families provide the shapes and associations. A single seed gets coherent geological regions, with some deposits exposed and others concealed.

## Coordinates and the world floor

- **Y 0** is the top ocean water block. The world spans **Y −3071 through +1024 inclusive**, with **4,096 coordinate layers**. Ordinary tall ranges reach **+300 to +550**, major ranges reach **+550 to +750**, and exceptional peaks or cones target **+800 to +930**.
- Use **Y −3071 through −3064** as a solid, unmineable basal rock boundary. **Y −3063** is the deepest mineable elevation. Visually the mined rock above the boundary remains crustal host rock. Geothermal fields can warm the deep workings. The world floor represents the edge of the playable crust model. Actual mantle rock is mostly solid, so a universal molten layer would also be misleading. [USGS on the mantle](https://www.usgs.gov/faqs/are-tectonic-plates-floating-magma)
- **D** means blocks below the local undisturbed ground surface, or below the seabed in offshore terrain. As a first approximation, a deposit at **D 160** is at **Y −125 under a valley at Y +35** and **Y +40 under a peak at Y +200**. Height above sea level mainly helps a player navigate. Host geology and overburden determine discovery difficulty.
- Minimum depths describe typical examples. Erosion can cut across a deep bed and expose one end. Store a deposit in world space and intersect it with terrain to determine actual overburden. Do not populate every column independently with the same depth table. Change the placement or select a new candidate if a deep body would intersect the floor. Keep a recoverable mass and a readable shape after boundaries and erosion are applied.
- Early pockets stay at **D 0–45**, first industrial deposits often at **D 35–200**, and machine-assisted mining at **D 150–450**. Bulk industrial roots can extend through **D 350–950**. Deep projects often target **D 800–1,800** and some exceptional outer-tier projects extend to **D 1,650–2,700** or **D 2,600–3,000**. Depth is overburden. Clip candidate ranges using the absolute floor before choosing coherent bodies.

**How deep should rare ore be?** Rare by geography can be shallow. Heavy-mineral beaches and bauxite caps are examples. Keep the per-resource tables below as the standard occurrence rules, then apply the deep-deposit variants in the next table. A primary diamond pipe, nickel-copper root, or niobium intrusion can justify a deep industrial shaft. Guarantee usable sources for required metals and fab feedstocks at the tool and transport tier where the player first needs them.

## Deep occurrences and access

Deep variants only spawn in regions where the host and deposit geometry support the depth. These are separate placement ranges or extensions to the existing bodies. The per-ore table still applies to ordinary prospects. Test both the local overburden and the absolute floor before choosing a center or cutting access levels.

| Late prospect | Depth below ground | Placement and payoff |
|---|---:|---|
| Ironstone, copper stockwork and selected graphite extensions | 170–950 | Connected bulk beds and intrusive shells justify automated haulage and multiple levels. Rare host-supported roots can persist to around D 1,400. |
| Nickel-copper and cobalt-bearing roots | 250–1,650 | Larger lenses along the lower contacts of a suitable body, with a lower-grade halo around some richer zones. |
| Tungsten and tin veins | 170–780 | Selected vein extensions. Core readings help the player choose a lateral level instead of following every little vein downward. |
| Rare-earth and niobium intrusions | 450–2,200 | Selected deeper cores under suitable provinces. High-tonnage bodies reward a purpose-built mine after a surveyed shallow route already exists for core progression. |
| Primary diamond | 350–2,700 | Deep pipe roots in the right province. Core sampling identifies promising pockets and helps place the stops on the shaft. Gravel placer diamonds can still occur near the surface. |
| Petroleum and major brines | 200–1,800 | Rare deep compatible reservoirs identified by a surface drill. Use the same well and finite stock mechanics. |
| High-output geothermal reservoirs and exceptional deep fluid targets | 800–3,000 | Limited to suitable connected thermal or sedimentary systems. The deepest cap rock, pressure, and water return requirements reward a specialized surface well network. |

**How you mine it.** Begin with hand workings and carts. Precision machinery and reliable power enable a pilot core rig, then a powered shaft borer or tunnel borer. The player picks a surveyed target and supplies power, cutters, supports, and a way to clear spoil. As the cut extends, the equipment can install lining or supports, access ladders, and lift guides. A hoist can move a freight cage and a rideable elevator can take the player to a chosen working level. Use powered links and loading stations for automated haulage. Pumps and long-distance signals can serve multiple working levels from headquarters. Some late fields only need a wellhead and pipeline at the surface.

**Player time.** Require one station setup per access project and occasional meaningful interventions such as changing a target or cutting head. Let boring and construction advance while the player works aboveground. Give a player direct access to deep workings through the completed lift. Use 30–60 seconds as a provisional one-way travel target for an upgraded lift on a clear run of roughly 1,000 blocks. A deepest vein can be optional for the first clear, and an autonomous factory can choose a shallower eligible source or operate the same equipment itself. Depth should buy useful tonnage, production alternatives, or a distinctive engineering challenge.

## Lava and underground heat

The world gets **local volcanic systems**, with most terrain outside a volcanic province free of active molten rock. In generator terms, lava is molten rock at an open surface or exposed in a playable fissure or chamber. Buried feeder bodies can be solid dikes, cooled intrusions, or rare active magma inside a declared system.

| Variant | Where it appears in Bryce | Gameplay |
|---|---|---|
| Basaltic | Open vents and fissures in active mafic districts. Rare surface lava lakes at supported volcanic vents. Exposed underground pools from shallow conduits to deep chambers where the system supports them. | The main flowing lava type. It takes low routes and can form a cooling crust. Old flow fields leave basalt. |
| Andesitic | Local stratovolcanic districts. Short flow lobes, plugs, and occasional exposed hot fractures from the surface to around D 130. | Shorter, slower flows. These can launch as a visual and material variant of the same solver. |
| Rhyolitic and obsidian-bearing | Selected silicic volcanic sites. Dome-like extrusions, glassy flow margins and old glass deposits. Mainly near the surface, with shallow feeder features. | Short blocky flows and useful obsidian at some cooled margins. It can be a small set of authored shapes rather than another expensive fluid simulation. |
| Geothermal hot rock and water | Fractured rock and sealed reservoirs. Smaller supplies can be accessible around D 90–350, with high-output deep systems in the ranges above. | Heat or hot-water production. Useful below ground even when there is no exposed melt. |

Give active provinces a rare chance of a surface lava lake roughly 12–55 blocks across. A deep volcanic district can have an exceptional 40–180 block pool or lake occupying part of a large chamber, with basalt shelves and cooler sections around it. Use one feature-owning cell for these events, with outlets, overflow paths, and stock attached to the local volcanic system. Lava composition follows the host volcanic system, so crossing a depth cutoff never changes every lava block. Implement basaltic flow first. Increase heat around thermal districts and deep active conduits. Lava movement can use the same blocked and exposed flow rules across depth, with composition adjusting movement and cooling. This takes inspiration from real differences in lava flow behavior and uses compressed game geography. [NPS on basaltic lava](https://www.nps.gov/subjects/volcanoes/basaltic-lava-flows.htm) · [NPS on lava domes](https://www.nps.gov/subjects/volcanoes/volcanic-eruptions.htm)

## Rarity, shape, and sampling

A **prospective sector** is a horizontal **1,024 × 1,024 block** geology sampling area with the appropriate host. Chance figures are initial tuning values per *suitable* sector after terrain, host, and boundary checks. A candidate body has one origin sector, even when later blocks cross a border. Surface mineral float and co-products are derived from that parent body.

| Tag | Initial baseline | How to use it |
|---|---|---|
| G · guaranteed access | Regional validation | Put a reachable source on each viable start or designated progression corridor. An alternate mineral route can satisfy the same requirement. |
| C · common in host | 65–90% of prospective sectors | Found regularly while prospecting the right host. Some hosts remain geographically limited. |
| U · uncommon | 30–60% | Usually takes a few readable prospects. Core uses need a separate reachable-source guarantee. |
| R · rare | 10–25% | Deposit worth locating from regional clues or instruments. |
| V · very rare | 2–8% | Usually supports an optional specialty project. |
| B · byproduct | Row-specific share of qualifying parent bodies | Roll with the parent metal or reservoir. Recovery appears in samples and assay results. |

Body sizes below are approximate **length × width × thickness** in blocks or the listed shape dimensions, before terrain clips them. Veins give lengths and true widths. Ore grade is a separate property of the host material in the body. A broad disseminated body includes lots of lower-grade rock and barren bands. A tiny high-grade pocket can be valuable even if its total stock is small. Use flood-fill or a connected body field to keep seams traceable. Record actual stock, grade and accessibility so shafts, quarries, wells and automated rigs act on the same finite source.

## Metallic ores and specialty minerals

| Ore or feedstock | Host and spawn geometry | Typical depth D | Rarity and discovery | Gameplay extraction |
|---|---|---:|---|---|
| Native copper | Vesicles and joints in old basalt flows. Discontinuous **4–18 long × 1–3 thick** pockets and stringers. | 0–45 | U, or G copper alternative. Loose metallic float below exposed rock. | Hand mine the rich pieces. |
| Malachite and azurite | Weathered cap over a copper body. Irregular **8–35 × 4–16 × 1–5** paired oxide lenses along a fracture or slope. | 0–30 | U, or G copper alternative. Green and blue stains point toward the cap. | Shallow hand or small quarry operation, then starter processing. |
| Chalcopyrite | Disseminated copper stockwork around an intrusion. **55–180 × 35–100 × 25–100** zone with graded shell and many little veinlets. | 25–175 | U in copper district. An oxide cap or altered rocks can guide a core drill. | Bulk crushing and concentration. A suitable permeable oxide sub-zone can use the late abstract injection route. |
| Cassiterite placer | Gravel bars, terraces, or bedrock traps in streams downstream of tin veins. **10–45 × 2–10 × 1–3** streaks. | 0–8 | C downstream of a productive lode, or G tin alternative. Pan successive gravel samples. | Pan early, wash mechanically later. |
| Cassiterite lode | Quartz veins in or near granite. Branching **15–75 long × 1–5 thick** lode. | 10–115 | U in tin-bearing uplands, or G tin alternative. Trace placer or vein float upstream. | Drive an adit along the veins and screen or concentrate ore. |
| Bog iron | Seep-fed marsh margins. Patchy **4–24 × 3–16 × 1–3** nodular accumulations. | 0–8 | U in favorable wetland, or G iron alternative. Orange-brown seep and visible nodules. | Shallow digging. Good early supply with limited tonnage. |
| Hematite ironstone | Bedded iron ridge. **55–210 × 25–100 × 3–15** folded or tilted beds with enriched exposures. | 0–150 | C in iron belt, or G iron alternative. Reddish streak and colored bands. | Hand-mine an outcrop, then develop a bulk bench or adit. |
| Magnetite ironstone | Dark lenses and layers in selected iron formations. **35–135 × 18–70 × 3–16**. | 12–175 | U in iron belt. Magnet response and dark veins or bands. | Bulk mine and magnetically separate with the right machinery. |
| Sphalerite | Carbonate replacement or other suitable host. **18–75 × 10–45 × 2–12** lenses or clusters near bedding and faults. | 25–170 | U in lead-zinc district. Color plus an assay. | Mine, crush and concentrate zinc ore. |
| Galena | Shared lead-zinc body or crosscutting vein. **12–55 long × 1–8 thick** internal zones. | 18–160 | U in lead-zinc district. Dense fragments and assay. | Ore sorting and lead recovery. Some bodies have silver credit. |
| Silver-bearing galena | Enriched bands within a galena body. Irregular **3–14** block pockets or ribbons. | Parent depth | B in roughly **20%** of galena bodies. Assay reveals enriched concentrate. | Recover at a compatible lead refinery. |
| Standalone silver veins | Selected crosscutting veins in favorable intrusive or carbonate districts. **12–60 long × 1–3 thick**. | 25–170 | R in suitable host. Vein samples matter more than surface appearance. | Narrow adit and selective mining. |
| Native gold placer | Heavy channel concentrates downstream from a lode. **8–40 × 2–8 × 1–2** streaks. | 0–7 | R in suitable drainage. Confirm by panning. | Pan or wash gravel. |
| Gold lode | Quartz vein, or co-product in bulk copper. Standalone lodes **15–75 long × 1–5 thick** with small rich shoots. | 20–185 | R standalone. B in roughly **15%** of copper stockworks. Follow float or assay concentrate. | Selective vein mining or downstream recovery. |
| Nickel-copper sulfide | Pentlandite-bearing body at a mafic or ultramafic contact. **25–110 × 12–55 × 3–22** elongated lenses. | 35–190 | U in favorable belt, G nickel alternative. Rusty weathering is a clue. Confirm with a sample. | Drill, bulk mine and concentrate. |
| Nickel laterite | Weathering cap over appropriate ultramafic rock in a warm region. **40–155 × 25–95 × 3–18** shallow cap. | 0–30 | U where climate and host agree, G nickel alternative. Layered soil profile and assays. | Strip and selectively grade shallow layers. |
| Cobalt-bearing concentrate | Credit in selected nickel-copper sulfide or nickel laterite zones. No separate cube needed. | Parent depth | B in roughly **25%** of nickel bodies. Found by assaying ore or concentrate. | Separate refinery output from qualifying material. |
| Scheelite | Pods or lenses along granite–carbonate contacts. **10–55 × 6–25 × 2–10**. | 15–155 | U in suitable contact zones, G tungsten alternative. Contact geology and optional late detector. | Mine and concentrate tungsten ore. |
| Wolframite | Narrow veins tied to granite. **16–70 long × 1–5 thick**. | 18–160 | U in tungsten-bearing uplands, G tungsten alternative. Core samples and vein float. | Follow veins and concentrate. |
| Bauxite | Weathered cap over favorable parent ground or pockets on karst. Caps **35–140 × 20–80 × 2–12**, pockets smaller. | 0–30 | U in favorable weathered regions. G aluminum access within regional reach. Claylike pellets and an assay. | Strip-mine or quarry at low depth. |
| Magnesite | Carbonate seams or alteration near ultramafic rock. **12–60 × 8–32 × 2–10**. | 15–130 | U in qualifying host. Compare carbonate samples. | Quarry and refine. See magnesium-rich brine for the liquid alternative. |
| Chromite | Banded or pod-shaped segregations in ultramafic rock. **12–85 × 5–30 × 1–10**. | 30–180 | U in the right belt. Heavy dark grains and an assay. | Selective ore mining. |
| Manganese oxides | Weathered nodules or sedimentary beds. **18–85 × 10–55 × 1–7** discrete bands. | 5–105 | U in favorable host. Dark staining and sample checks. | Shallow quarrying or selective underground mining. |
| Molybdenite | Selected part of a copper stockwork or intrusion. **8–45** block enrichment zones. | 25–175 | B in roughly **20%** of suitable copper bodies. Distinct sample and assay. | Recover from a bulk plant stream. |
| Spodumene | Coarse granite pegmatite dikes. **16–85 long × 2–10 thick**, with lithium concentrated in selected inner zones. | 15–145 | R in pegmatite districts. Look for coarse textures and test samples. | Hard-rock lithium route. |
| Bastnäsite-bearing rare earths | Carbonatite or related intrusive bodies. **22–95 × 12–55 × 6–35**, sometimes concentric zones. | 45–190 | R in suitable intrusive rock. Survey and confirm by assay. | Quarry or mine and refine a light rare-earth stream, principally neodymium and praseodymium for Stage 15. |
| Monazite concentrate | Heavy-mineral sand layers or a suitable hard-rock accessory mineral. **12–75 × 4–25 × 1–5** for placer geometry. | 0–35 for placers | R in favorable districts. A dark heavy concentrate needs an assay. | Alternative light rare-earth supply. Ore handling and refining are represented as enclosed industrial processes. |
| Xenotime and selected rare-earth-rich weathered clays | Xenotime-rich heavy-mineral sand pockets or a suitable weathered clay profile. **8–55 × 3–22 × 1–6** placers or **20–100 × 15–65 × 2–12** clay lenses. | 0–60 | R with a reachable heavy-stream option on the campaign route. Assay for yttrium and useful heavy rare earths. | Separate a heavy stream for yttrium and either dysprosium or terbium. Selected lots also yield optional erbium. |
| Ilmenite | Active or fossil shoreline heavy-mineral placer. **22–115 × 5–24 × 1–5** layered streaks. | 0–30 | U in a heavy-mineral district. Persistent dark heavy sand. | Wash and separate suitable sand. |
| Rutile | Selected high-titanium bands in heavy-mineral sands or smaller distinct lenses. **10–60 × 3–15 × 1–4**. | 0–35 | R independently or B in roughly **25%** of titanium-sand bodies. Test concentrate. | Separate a titanium-rich stream. |
| Indium-bearing sphalerite | Trace credit in qualifying zinc concentrate. Enrichment follows the parent ore geometry. | Parent depth | B in roughly **12%** of suitable zinc bodies. Assay only. | Recover at the zinc refinery. |
| Niobium-bearing pyrochlore | Selected carbonatite intrusions, sometimes beside a rare-earth zone. **18–75 × 10–45 × 6–30** lenses or core zones. | 60–215 | R in favorable carbonatite. Survey and core. | Precision mining and concentration. |
| Uranium-bearing sandstone | Permeable sandstone basin, with curved mineralization fronts in bedding. **24–120 × 12–50 × 1–7** crescent or ribbon. | 45–190 | R in a qualifying sandstone basin. Survey and core; no depth-only indicator. | Abstract specialized ore or licensed-field gameplay. Compatible flow bodies can use sealed reagent modules and monitored injection and return wells. |

The uranium placement uses a sedimentary front as the visual reference. Ore associations and dimensions are game designs informed by broad models for copper stockworks, nickel sulfides, sedimentary ores, and placers. [USGS mineral deposit models](https://pubs.usgs.gov/publication/sir20105070) · [USGS porphyry copper](https://www.usgs.gov/publications/porphyry-copper-deposit-model) · [USGS sandstone uranium](https://pubs.usgs.gov/bul/b1693/html/bull1ghh.htm)

## Nonmetallic deposits, raw minerals, and fuel seams

| Resource | Host and shape | Typical depth D | Rarity and clue | Gameplay extraction |
|---|---|---:|---|---|
| Flint and chert | Nodules in carbonate bedding, plus eroded surface float. **8–55 long × 1–4 thick** nodule-bearing bands. | 0–35 | C in suitable carbonate, G starter surface pieces. | Gather loose pieces, later dig a band. |
| Building stone and hard cobbles | Continuous coherent beds or intrusions and rounded clasts on gravel bars. | 0–160+ | C and G. Rock face or bar. | Hand collect loose cobbles and quarry coherent rock. |
| Common clay | Floodplain, lake-margin, and backwater lenses. **12–65 × 8–45 × 1–6**. | 0–16 | C in suitable water margins, G starter. Read a cutbank. | Dig by hand or strip at scale. |
| Fireclay | Favorable refractory clay beds, including some basin seams. **15–90 × 7–50 × 1–6**. | 3–65 | U within suitable host, G early refractory source. Sample a surface-connected seam. | Dig and sort. |
| Kaolin | Weathered felsic rock or redeposited beds. **18–75 × 10–40 × 2–10**. | 2–60 | U. Pale profile and test firing. G kaolin or mica insulation route. | Shallow excavation and processing. |
| Muscovite mica | Large mica plates in coarse pegmatite or mica-rich rock. **12–62 long × 2–10 thick**. | 6–120 | U, G when the intended electronics route first needs it. Test coarse samples. | Selective mining and splitting. |
| Limestone | Extensive carbonate beds. **80–300+ × 40–150+ × 6–45**. | 0–150 | C, G early lime source. Read bedding and bluffs. | Quarry or adit. |
| Dolostone | Separate carbonate beds, sometimes continuous across sectors. **50–220 × 25–120 × 4–25**. | 8–150 | C in appropriate basin. Assay distinguishes it from other carbonate. | Quarry. |
| Sand and gravel | Active bars, old terraces, and buried lenses. **18–120 × 6–44 × 1–10**. | 0–26 | C and G early access. Visible sorting and loose clasts. | Dig, grade, or wash. |
| Clean silica sand and sandstone | Selected well-sorted sand bodies or quartz-rich rock bands. **20–130 × 8–60 × 2–16**. | 0–75 | U suitable purity, G for the relevant glass route. Check sample quality. | Dig or quarry and process. |
| Ordinary quartz | Veins and pegmatite cores. **10–85 long × 1–12 thick**. | 0–150 | C in vein districts. White outcrops or float. | Mine, sort and use as general silica stock where appropriate. |
| High-purity quartz | Selected clean bodies or zones inside larger veins. **12–80 long × 2–12 thick**. | 10–145 | U within the selected uplands, G for chip feedstock. Verify by assay. | Selectively mine and keep separate from common quartz. |
| Feldspar | Coarse grains and masses in granite and pegmatite. **10–65 long × 2–14 thick**. | 4–115 | C in qualifying host. Coarse sample. | Mine and separate. |
| Garnet or emery | Garnet-bearing metamorphic beds, selected placers, or emery lenses. **12–65 × 6–30 × 1–7**. | 0–115 | U, G for one workable abrasive route. Compare concentrated grains or chips. | Quarry or wash gravel. |
| Flake graphite | Graphitic schist layers. **22–110 × 8–45 × 2–12**. | 14–150 | U, G when brushes become required. Sample a dark streak or cut. | Mine and concentrate. |
| Halite | Evaporite bed. **45–210 × 25–120 × 3–30** with occasional pinching. | 15–165 | C in evaporite basins. Briny spring or exposed salt. | Dry-mine accessible salt or inject water into a suitable deep bed and recover brine. |
| Borates | Playa beds or altered basin sediments. **15–85 × 8–45 × 1–8**. | 0–65 | U, G for regional fab access. Light crust or test samples. | Mine beds or process qualifying brine. |
| Phosphorite | Bedded nodules and seams in suitable sedimentary districts. **25–100 × 12–60 × 1–8**. | 12–120 | U, G for regional fab access. Inspect sample and stratigraphy. | Strip or mine a bed. |
| Fluorite | Narrow veins or replacement zones in suitable carbonate and granite-related districts. **14–70 long × 1–6 thick**. | 14–140 | U with G access to an acceptable fluoride source. Assay crystalline vein samples. | Selective mining and concentration. |
| Native sulfur | Small bodies in volcanic, sedimentary or geothermal districts. **6–32 × 4–20 × 1–8**. | 0–80 | R as native sulfur, G through a reachable source or processing route. | Shallow mining, late optional abstract hot-fluid field, or byproduct recovery from suitable gas and sulfide streams. |
| Gypsum | Pale layered evaporite. **25–145 × 12–75 × 2–12**. | 4–100 | C in basin. Inspect soft pale beds. | Quarry or mine. |
| Trona or other soda-ash feedstock | Alkaline lake sediments or buried beds. **20–110 × 10–60 × 2–10**. | 5–105 | U in favorable alkaline basin. Test bed or crust. | Mine a bed. Plant ash can cover some early alkali recipes. |
| Potash salts | Deeper evaporite layers, or a selected brine resource. **25–145 × 15–85 × 2–14**. | 40–190 | U in appropriate basin. Sample and assay. | Mine or use a late water-to-brine loop where compatible. |
| Primary industrial diamond | Rare tapering kimberlite pipe with heterogeneous grade. **10–34 top diameter × 55–140 deep** body. | 60–235 for most useful pockets | V even in candidate geologic provinces. Prospect with regional clues and cores. | Bulk mine and sort host material. |
| Secondary industrial diamond | Derived heavy gravel downstream of an appropriate parent. **6–30 × 2–9 × 1–2**. | 0–8 | V in general, conditional downstream of a suitable source. | Wash selected gravel. |
| Coal | Sedimentary seam in a basin, folded or cut by erosion. **55–260 × 25–145 × 2–14**. | 8–175 | C in coal-bearing basin. Thin exposed tail may lead into a much broader seam. | Mine by bench or drive. Some seams are better for coking. |

## Pumping, liquid resources, and gas

Use four mechanically distinct jobs. **Dewatering** pumps unwanted water out of a mine. **Production wells** lift fluids that already exist underground. **Water injection for oil** boosts recovery in a field with compatible reservoir properties. **Solution mining** dissolves selected resources and returns the result as a fluid. In the game, early solid mining and simple production wells lead to these later pipelines. Real waterfloods and solution mining use different injection networks. [DOE on oil waterflooding](https://www.energy.gov/documents/2-18oilproductiontechnpaperpdf#page=8) · [EPA on solution mining](https://www.epa.gov/uic/class-iii-injection-wells-solution-mining)

| Resource body | Host and shape | Typical depth D and rarity | How the gameplay loop works |
|---|---|---|---|
| Freshwater aquifer | Connected porous bed or fractured rock; **40–200 × 20–100 × 2–18**. | 8–145, C under suitable terrains. Springs may reveal it. | Drill and pump water. Track finite usable draw rate and recharge independent of storage. |
| Mine inflow | An opening connects a working to a water-bearing layer or void. Individual channels derive from the same source. | Most noticeable D 15–150 in wet geology. | Sump and drain early, pump later. Pipe water to a usable destination or treatment where needed. |
| Crude oil | Porous sealed sandstone or carbonate trap. **45–170 × 25–100 × 5–24** lens, with subzones and possible gas cap. | 55–200, U in basins with suitable trap. Seep, survey and drill core clues. | Drill one production well first. Natural productivity decreases with extraction. An optional water injector sweeps more oil toward a producer, trading pumped water and power for more oil plus a growing water return to separate. |
| Natural gas | Sealed porous trap or cap in a mixed field, **35–155 × 18–85 × 3–20**. | 65–215, U in qualifying basin. | Drill and connect a captured gas stream to conditioning and storage or the grid. Independent gas reservoirs need their own production plans. |
| Helium-bearing gas | A trace credit in selected sealed gas reservoirs, using the parent reservoir geometry and stock. | Parent depth. B, with one qualifying reservoir reachable before the quantum lab. | Assay a gas sample, then recover a helium product in a gas separation plant. Supply the quantum laboratory and recover the working fluid during normal operation. |
| Salt and saline brine | Saline aquifer or evaporite-associated body, **30–140 × 18–80 × 2–20**. | 10–165, C in saline basin. Salt springs can expose it. | Pump natural brine, or use water with a compatible salt bed and pump the concentrated return. The chemical plant processes the salt or brine. |
| Lithium brine | Selected flat-bottom basin strata connected to a closed basin. **45–170 × 24–100 × 3–24**. | 30–180, R in appropriate dry basins. Assay verifies enrichment. | Pump natural brine. Return depleted fluid where supported by the game's water rules. Keep this distinct from the spodumene mining chain. |
| Magnesium-rich brine | Selected evaporite-associated or alkaline aquifers. **25–125 × 16–70 × 3–18**. | 20–155, U in suitable basins. | Pump and assay. Process as an alternative to mining magnesite. |
| Geothermal hot water | Fault-fed permeable reservoir or pocket. **30–130 × 12–55 × 4–20**. | 90–235, R in mapped thermal fields. Hot springs or warm rock are clues. | Extract heat and return cooled fluid when the reservoir supports it. Use useful heat for winterized equipment or an optional generation line. |

**What to inject.** Use **water** for an oil waterflood, salt solution mining, and suitable potash beds. For selected permeable copper or uranium deposits, model an abstract **ore-compatible leach fluid** from a sealed process module, and keep the mineral-bearing return in its own line. If the sulfur branch needs a distinct mining mechanic, use a hot-fluid module. **Chlorine belongs at the chemical works**, where salt or brine is a relevant feedstock. Give it a role as a contained downstream chemical for selected refinery recipes if needed. Keep the injection puzzle focused on selecting the right fluid class for a particular body, available water and power, return capacity, and detecting a bad flow path. [USGS salt commodity summary](https://pubs.usgs.gov/periodicals/mcs2025/mcs2025-salt.pdf) · [EPA on solution mining](https://www.epa.gov/uic/class-iii-injection-wells-solution-mining)

### One well system for all of the above

- Each reservoir is a **single stock-owning body**, with a few connected zones. Store volume, grade or concentration, pressure class, connectivity, productivity, and competing claims. Wells attach to those zones. Multiple wells never create independent copies of the same stock.
- Model **water or reagent in**, **oil/brine/loaded solution out**, pump power, and a return or treatment line. Keep ordinary refinery leaching of mined material separate from injection into a deposit. Keep liquid reservoirs separate from voxel lava.
- Starting player loop is **surface clue → survey → pilot well → production → optional injector or return well → separation or treatment**. Make a blocked return, loss of power, low output, or unsuitable connection visible. Use the same state for player-owned and autonomous industry.
- A core route can prefer a dry mine or ordinary production well until it has fluid machinery. Late fluid extraction can improve recovery, create a new supply option, or open a higher-throughput field. If a seed recipe ever requires a field, the generation validator checks a reachable field, the correct water supply, and a route that gets the factory through bootstrap.
- During unloaded simulation, step at depletion, shutdown, capacity, power, or restart events. Record which reservoir created dumped or delivered output. This preserves extraction mass and progression when the player leaves.

**Stage 15 validation.** Guarantee a viable light rare-earth route, a heavy or yttrium-bearing route with a supported high-temperature magnet additive, an assayed helium-bearing field, and a niobium source on the accessible home-world network. These can share freight corridors. Reserve the deepest bodies for alternate supply and scale. [USGS rare-earth and yttrium commodity summaries](https://pubs.usgs.gov/periodicals/mcs2025/mcs2025.pdf) · [USGS helium commodity summary](https://pubs.usgs.gov/periodicals/mcs2026/mcs2026.pdf#page=100)

## Tests

1. Generate a valley scene at Y +35 and a mountain scene rising to +900. Draw a cross-section and check coherent bodies across terrain and section seams. Bore one deep working, ride a lift, dispatch a freight cage, and exercise the −3071 boundary and +1024 ceiling.
2. Check deposit spawning conditioned on the correct host. Validate required sources on several viable seeds and verify that guaranteed opportunities do not overwrite optional rarity everywhere.
3. Follow animal or plant habitats on the surface as designed separately. For mineral prospecting, follow one real placer trail to the lode and one copper oxide cap to the deeper stockwork.
4. Test an ordinary dry metal mine, a dewatered mine, a natural brine well, a paired salt injection field, and an oil production field with and without a waterflood. Compare output, return volume, and depletion before and after unloading.
5. Verify that natural volcanic systems can vent at any appropriate elevation and the floor remains solid outside and below them. Count fluids and ore generated and mined across chunk borders.

## Related design

- [Bryce-World-Generation-and-Winter.md](https://chatgpt.com/library?file_id=libfile_c55f8e76b3808191888f42440f3dca5d&account_id=personal)
- [Bryce-Worldgen-Resource-Catalog.md](https://chatgpt.com/library?file_id=libfile_fbac3ad0a82c8191b312b10ee90bda9b&account_id=personal)
- [Bryce-Raw-Materials-Ledger.md](https://chatgpt.com/library?file_id=libfile_08cff3b13bf48191ab9fc1487fa3fbb2&account_id=personal)

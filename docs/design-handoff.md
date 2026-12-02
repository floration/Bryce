# Bryce · Game design and implementation handoff

## Start here

Build the industrial survival campaign inside [floration/Bryce](https://github.com/floration/Bryce). Bryce starts with a first-person walk along a riverbank and ends when an industrial network surveys, builds, and commissions another working site. Over that span the player builds physical tools, learns which materials work, establishes a homestead, and turns workshops into factories. Familiar voxel controls are a good starting point. The world, materials, art, and progression should have their own identity.

**Your first deliverable is one native clay-to-pot loop in Bryce.** Open the companion `Bryce-Clay-to-Pot.html` in a browser to play the reference and intentionally run a failed trial. Use it to judge the number of actions, parallel jobs, feedback, and the move from one piece to a batch. The web UI, durations, starting inventory, and abstract “Gather wood” and “Dig clay” buttons are prototype choices. Translate those actions into Bryce's real terrain, world props, inventory, and controls. The browser prototype runs independently of the C++ game.

Complete increment A first. The campaign table and appendices guide later increments. Use provisional 16×16 block textures and reusable UI while the art direction is open. Run native verification on Windows when available. Keep the pottery state and inventory-transfer tests runnable without a window or GPU.

## Decisions to carry into implementation

- Single-player procedural voxel survival and industry is the primary campaign. There are 14 capability stages. Aim for a first clear around 125 hours, with a proposed 110–140 hour band for the main route. Optional projects can extend this to roughly 150–200 hours. These estimates need playtesting.
- Technology has physical materials and mechanisms. No fantasy materials, magic, dimensions, or boss gates in the industrial campaign. Speculative industrial fusion and autonomous construction fit the setting. Wildlife can be heightened, including unusually large spiders.
- Players learn by putting a field notebook and samples on a table, testing a plausible use, and recording what works. Early ruins can show elementary construction or techniques. Later structures hold landmarks, shelter, site clues, or visible geology. Never grant advanced recipes or finished machines as exploration loot.
- Death drops every carried and equipped item, including bags and any papers the player is carrying. Respawn at the active spawnpoint or at world spawn if unset. The items stay together in a persistent, recoverable pile. Home copies of research survive because they are physical items at home.
- Hunger is replenished by food. Water, thermal exposure, salt, vitamins, and air quality matter. Aim for first sleep on night two or three after a dry bedroll, cover, and a working hearth are possible.
- Break multiblocks into their actual parts and rebuild at the new location. Nearby machines use full simulation. Distant working networks can use rate-based production with the same stock, capacities, orders, and failure conditions.
- The endgame network gets permission to expand into surveyed territory within a player-set boundary and materials budget. It should explain site choices, shortages, stops, and failures. After the win, the same world stays playable.

## Existing repo and safest first change

The checkout reviewed for this handoff was `a594b74`. Re-read the current branch and repository instructions before coding. At this snapshot, README and theme docs describe an earlier combat/crystal campaign. Treat the goal above as the design for the new industrial route. Preserve old save compatibility where feasible. A new world under the industrial rules should not inherit legacy boss gates or fantasy loot. Keep existing stable IDs and append new IDs, or write an explicit versioned migration where IDs must change. Keep legacy behavior available during the transition if possible. Avoid letting a campaign rewrite, renderer refactor, or asset overhaul block pottery.

| Area | Existing starting points |
|---|---|
| Terrain, biomes, mining and streaming | `src/world.h`, `src/world.cpp`, and harvesting/input in `src/main.cpp` |
| Blocks, pieces, items, entities | `src/world.h`, `src/game.h`, `src/entities.cpp` |
| Placeable stations, recipes, save logic | `src/building.cpp` and related declarations in `src/game.h` |
| Inventory, interaction, and display | `src/inventory.cpp`, `src/main.cpp`, `src/draw.cpp` |
| Machines, transport, and liquids | `src/automation.cpp`, `src/liquids.cpp` |
| Renderer, generated textures, sound | `src/vkr.cpp`, `src/textures.cpp`, `src/audio.cpp`, `src/sky.cpp`, `shaders/` |

The project uses Win32, MinGW-w64 C++17, Vulkan, and generated assets. The existing entry points are `build.bat` and `build\Bryce.exe`. The current executable accepts `-smoke N` for unattended frames and `-validate` for Vulkan validation. The smoke path uses a generated test world, skips normal save loading and writing, and exercises the renderer. Use a separate executable directory for manual save/reload tests because `save.dat` lives next to the executable. This handoff did not build or run the Win32 executable. Verify the current compiler, Vulkan SDK location, and smoke options locally. Avoid picking up the software in `notice/` when building the game.

## First native increment · one pot and a repeatable batch

1. Seed a reachable bank with mineable clay for the test world. Collect wood and clay through normal play. Make a study surface, bench, drying rack, and rough stone-and-clay kiln placeable from starter materials. The kiln must work before the player has fired bricks, metal tools, or charcoal. Provide the starter notebook and enough blank paper for a wall copy and a book, whether through starting supplies or an early craft. A separate quick-start fixture can supply the stations for shorter test runs.
2. Put a field notebook and a clay sample on the table. **Study** quickly adds a unique clay page and returns the items. If inventory is full, leave the items safely in the table. The page records visible properties and suggests pots, bricks, and kiln lining. Studying again can reopen the entry. It costs no sample and never grants a finished recipe.
3. Shape one pot from one unit of clay. Put it on a rack to dry. Make dryness visible in the world and at the station, and keep the elapsed state when you leave or reload. Load a pot, add fuel, select steady or hard firing, and open the kiln after the cycle. The player can do other work while it runs.
4. Permit bad experiments. A damp pot or excessive early firing gives a crack or uneven-heat cue and yields shards with a reason. A fully dried pot with steady heat produces an intact vessel. These are simplified game states. The first build needs readable feedback more than a simulated heat curve.
5. An intact pot must hold water to confirm it. Record the sample, drying condition, firing choice, and result when the player makes that observation. Allow an experienced player to carry out the physical process before studying clay. A player can make and use a working pot without a notebook. Preserve enough information with the result to let them record the method later, including after a reload.
6. Copy the verified note onto a page, pin it beside the kiln, and open it in-world. Bind a book with the clay observation and confirmed recipe, generate a table of contents, and place the book in the workshop. Keep the copied information fixed as of writing. In the full version, loose pages can copy any entry and books can select multiple entries.
7. Make a simple former and use it to shape three pots at once after working out a repeatable method. The repeat action requires a verified entry in the notebook or a verified copy at the station. Reading a copy gives access to the repeat action there. Copying it into the notebook makes it portable. Existing gear, fuel, capacity, and drying conditions still apply to the batch.

**Completion check.** From a fresh test save, harvest clay, study it with no net sample loss, intentionally crack one pot, successfully fire and water-test a second, copy and pin the verified method, bind a book, and make a batch. Reload between drying and firing and again before unloading. Count clay, wood, surviving pots, shards, and paper to verify every input and output, including when inventory is full or the kiln is dismantled. Return after traveling outside loaded range. The job can mature while away, and the output appears exactly once. Confirm that a knowledgeable player can craft pottery without opening the study UI. Verify that an on-site written copy enables the repeat action after a death drops the notebook. Report the native hands-on check and the smoke result independently.

**Prototype values.** One clay per pot, one wood per firing, three pots in a batch, 12 real seconds to dry, and 12 seconds for steady firing in the browser. These make it fast to test the experience. Choose native durations using overlapping work and the length of a game day. Bricks and kiln lining are observations in the reference. Pottery is the only complete craft route in it.

## Research, notebooks, and knowledge ownership

Represent an observation, hypothesis, trial result, and verified method as distinct entries, with stable keys and clear player-readable text. Observation keys identify a material family or a meaningful variant. Trial records include input, station, method parameters, result, and any measured properties that help the player act. Repeated identical results can increment a count. A book or wall page carries an ordered copy or an immutable reference to the exact recorded revisions, independent of later edits or death.

Study materials once for practical uses. Additional studies matter for unknown ores, unfamiliar species, unusual samples, or new instruments. Basic tools expose basic traits. A hand lens helps inspect grain, a streak plate and assay distinguish ores, a meter lets you study electrical behavior, and computers help compare and test models. Show plausible next experiments in the notebook. Physical equipment and usable inputs are what constrain manual experimentation. A tested and recorded process enables a shorthand for repetition and later machine programming. This approach avoids forcing a returning player to rediscover the order of familiar crafting inputs by clicking every material.

Study can cover plants, mushrooms and wildlife clues at a game-design level, in addition to stone, clays, metals, coatings, fuels, and electrical components. Outputs can suggest fiber, food, fuel, dye, mulch, ore recovery, or a processing test. Support a penciled local map and player annotations. Early maps and ruins can point toward useful starter sites, and the player can find later surveys or physical traces without obtaining technology from them. Build one notebook platform shared by research, cartography, construction notes, and later instrumentation.

## Campaign progression

Stage order describes the normal capability path. Optional branches and successful alternative implementations can overlap. Validate capabilities through working equipment or observable results. Ship no manual item turn-in ladder. There should be something useful to make or improve during each stage. Before implementing a stage, trace each mandatory input to at least one source and processing route reachable with the previous capabilities. Pay special attention to the first refractory lining, first steel tooling, first dynamo, and first tube vacuum pump.

| Stage and pacing target | What the player builds | Demonstration that the stage works |
|---|---|---|
| **1. Stone Age · 0.5h · 0.5h total** | Flint or chert tools, hafting, tinder, hand gathering, quick shelter, small fire, field notebook, sample table. | Make a durable hand tool and establish a fire near water. |
| **2. Homestead · 2h · 2.5h total** | Dry bedroll, roof and hearth, canteen or basic carrier, storage, simple workbench, handcart, seed plot or another early food source. | First sleep around night two or three. Can safely eat, drink, store materials, and restart the fire. Avoid a required wait for the first crop or hatch. |
| **3. Pottery and Fuel · 2.5h · 5h total** | Drying rack, camp kiln, charcoal mound or retort, clay vessels, simple molds, mortar and refractory parts. | Make useful fired pottery and a fuel supply strong enough to support early metal work. |
| **4. Copper and Bronze · 3h · 8h total** | Prospecting tools, small smelter, crucible, casting, copper stock, a workable tin source and bronze bushings or fittings. | Source metal, cast a useful part, and fit a durable bushing or bearing. |
| **5. Mechanical Power · 6h · 14h total** | Wind or water prime mover, shafts, gear ratios, belts, clutch, sawmill or gristmill, powered crusher, pump or hoist; cart handling. | Drive a machine under load and switch or distribute mechanical power. |
| **6. Ironworks · 9h · 23h total** | Iron prospect, bloomery and bellows, hammer, forge and simple steel route, minecart, rail and drainage as needed. | Sustain iron and common steel output and use it to improve production equipment. |
| **7. Precision Machining · 11h · 34h total** | Lathe, tooling, gauges, durable bearings, pumps, valves, shaft seals and repeatable plate or tubing work. | Make repeatable interchangeable parts that let a machine assemble or run reliably. |
| **8. Steam · 11h · 45h total** | Boiler, treated feedwater, valves, piston engine, fuel supply, pressure and stop controls, condensate as scale justifies. | Run a steam-driven machine and stop or restart it safely using game controls. |
| **9. Local DC · 10h · 55h total** | Wire drawing, windings, insulation, dynamo, short DC distribution, motor drives, brush or switchgear parts, local conveyors. | Retrofit a mechanical machine to a motor and operate it from a working local circuit. |
| **10. AC and Electrical Control · 9h · 64h total** | Alternator, transformer, distribution, protection, relays, remote pump/line, optional stationary storage and fuel generation. | Feed and protect a separate site and have it run unattended within set limits. |
| **11. Electronics · 12h · 76h total** | Vacuum pump, tube bench, tube materials and passives, sensor circuits, test rack, small logic units. | A working circuit makes a control decision using a measured signal. |
| **12. Computing · 14h · 90h total** | Tube computer, paper tape, storage and human-readable output, telemetry, simulation, first fixed gantry, dispatch. | Run a measured process or test scenario automatically, and use readings to improve it. |
| **13. Chips and Automated Construction · 18h · 108h total** | Silicon and chemicals supply, wafer and fab steps, packaging, compact controllers, construction gantry or mobile rig, rail dispatch. | Manufacture controller stock and use a construction system to commission a site the player selects. |
| **14. Self-Expanding Industry · 17h · 125h total** | Data center, power and cooling, training on survey and telemetry data, field testing, constrained autonomous freight and construction. | An authorized site is surveyed, planned, built and commissioned. The outpost recovers from a normal operational fault and initiates construction of a successor using the network’s stock where needed. The successor comes online, produces an output, and makes its first useful delivery back. |

Support mechanical or electrified wind and hydro, small steam through utility turbines, diesel, pipeline gas, optional LNG terminals, combined-cycle plants, biomass, biogas, biodiesel, PV, storage, and late optional fission or speculative fusion. A modest required route can use conventional grid and fuel options. Abstract specialized plant internals into game resources and operating states. Treat waterworks, ventilation, ash and tailings, depots, scheduled freight, and maintenance spares as real supporting infrastructure. Make distant bulk sources cheaper per unit but more work to connect.

## World, ecology, and survival

Guarantee reachable starting water, food, wood and fiber, knappable rock, and a starter clay site. Avoid seed-dependent shortcuts or traps in required early ores. Make veins and grade vary by geology. Generate outcrops and clues with each body and use stable IDs. Survey hand samples and surface signs first. Add cores, maps of grade, historical measurements, instrumented surveys, and telemetry as the tools support them. Starter pockets are worth hand work. Later bulk deposits justify crushers, wash plants, yards, rail, and tailings. Flooding, cold, bad air, mountain passes, and resource distance should alter viable plans.

Design time and seasons around opportunities. Begin with enough growing time to establish a homestead. Winter shifts work toward indoor crafting and maintenance and rewards reserves. Tie water demand to exertion and heat, thermal exposure to shelter and clothing, air quality to visible smoke or dust and ventilation. Salt responds over several days and nutrition over a longer window, with simple explanations and warnings. Avoid six permanent bars. Show hunger and water routinely, air and temperature in context, and diet trends on request. Death should preserve a way back into play after a bad start. Spawn with ordinary starter materials in reach so the player can make replacements.

Forestry begins with logs and branches from ordinary felling. Let players deliberately collect deadfall sticks, bark, leaf litter, resin, sap, nuts, seeds, fruit, cuttings, or flexible rods. Match the extra harvest to the species and action. Pine resin, maple sap, and optional rubber latex have separate uses. Rare honeybee colonies live in old hollow trees. Managed forestry can use replanting, coppice, and selected old trees for habitat. Late sawmills and forestry rigs should still depend on local regrowth. The ecology appendix supplies tree, animal, fish, insect, and crop coverage. Use wheat, chickens, berry shrubs, oak, and pine as the starting ecology set. Add carp and an apiary as the related systems become playable. Make wildlife cues readable: spiders defend a site, social insects defend nests, cats stalk, birds raid crops, and wolves or bears can pressure exposed homesteads. Keep the survival route viable with building design and land-use choices.

**Inventory proposals.** Begin with eight hotbar and 16 pack slots, then offer 32 and 40 total carried slots through better bags, with equipment positions separate. Stack small seeds and fasteners to 64, planks, bricks, stone, charcoal, ingots and common parts to 32, large logs, loose ore and grain sacks to 16, fresh food to eight, filled jars to four, and tools, buckets, equipment and machines to one. Consider local workstation storage, crates and carts before a personal weight meter. Replacement heads and handles keep tool wear distinct without requiring full replacement. Preserve surplus when adapting old saves with a bigger hotbar.

## Multiblocks, network simulation, and recovery

Use oriented footprints and clear ports for inputs, outputs, mechanical power, electrical, gases or liquids, and control as needed. Preview assembly validity and missing parts. Make backward compatibility a design goal: the hand-fed crusher can take a chute and a power retrofit. Runtime data belongs to the machine identity at its anchor. Component blocks always stay physical. On teardown, stop work, reconcile reserved inputs and outputs once, return parts and contents to the relevant blocks or world drops, and require drainage to preserve fluids. Keep this safe under repeated inputs and chunk-border changes.

Local detailed ticks and distant production advance the same authoritative state in disjoint time ranges. Distant simulation should advance to relevant events such as a fuel shortage, storage limit, shipment arrival, fault, or repair as needed to preserve throughput and inventories. Use average rates only within valid operating intervals. Start with bounded buffers and one delivery route before larger grids. Persist inventories, reservations, fractional carry for rate rounding, shipment ownership and ETAs, timestamps or simulation ticks, run state, and stop causes. Weather or a broken connection only affects the times and sites where it actually applies. For the first native implementation, advance jobs only while world time runs. A loaded save resumes from its saved simulation tick. Jobs outside loaded range still advance while the world runs. The browser prototype uses wall-clock time so its short demo is easy to replay.

Show local throughput and the immediate cause of idling. Make causes traceable upstream to the actual fault, and add trend history and remote alarms with instruments and computers. Test a black start after a stalled steam plant, recovery from a flooded mine, return to distant machinery with a full output bin, competing claims on one shipment, and fuel arriving after a shutdown. Preserve common workshop gear and allow seed and fuel reserves to help the player recover.

For autonomous industry, use explicit survey, proposal, approval, supply, build, commission, operate, and report states. The plan identifies site limits, required parts, allowances, a power source, and expected output. Reserve stock and land against a bounded budget so two plans cannot both use the same inventory. Player can pause, cancel, mark exclusion zones, or correct priorities. Recovery from a routine fault should use the same sensors, resets, spares, and dispatch that a human player can use. The first valid self-expanding network can request specialty chips and chemicals. Full material independence is a stretch goal. The data center consumes power and cooling while it uses surveyed terrain and telemetry to simulate candidate plans and produce a controller. Test the controller on a site it has yet to encounter, with a topology or supply fault it can diagnose using normal instruments. Treat training as a deterministic, inspectable game system so the native game can reproduce a trial from the same save.

## Build sequence for Claude

| Increment | Acceptance |
|---|---|
| **A · Pottery** | Play the reference, implement the first native slice, verify inventory conservation and repeat play from the normal controls. Report which Windows tests ran. |
| **B · Reliable homestead** | Make a deterministic playable start through night three, death and full recovery, water, verified shelter, food and one farm loop. Verify cold, smoke, and spawn availability with multiple seeds. |
| **C · From workshop to remote mine** | Reach bronze and mechanical power through play, then make iron, steel, and the first set of precision parts for steam. Relocate a machine, ship bulk ore, leave its region, return and trace a shortage. Check that unloading and reload never create stock. |
| **D · Steam to controlled AC** | Commission a steam plant, motor retrofit, protected electrical feeder and one unattended remote site. Show throughput and verify recovery after stock and power interruptions. |
| **E · Electronics, computing and chips** | Build measurable control, automated process replay, and a first chip line and construction rig. Reuse stations, sample studies, and recipes across increasing scale. |
| **F · Industry that expands** | In a running data center, train a controller, test it on an unfamiliar site, and demonstrate a fault it can recover from. Commission the first and successor outposts, receive the successor’s first useful delivery, and demonstrate pause, traceability, and save/reload of a partial build. |

Start by mapping existing code to increment A and shipping the shortest playable implementation through the normal game entry point. Reuse existing input, UI primitives, terrain, machines, and inventory. Add a focused test for duplication, job reload, or another regression that is difficult to see by hand. Keep design targets in data as they need to change during playtesting. Preserve accessibility through text/UI scale, remapping, visible focus, shape plus color for material and machine state, and visual alternatives to important sound cues. Leave comparisons of final art to the owner.

## Art direction

Bryce uses low-resolution pixel graphics. Start with simple in-engine 16×16 terrain textures and readable inventory icons. The first native increment can reuse the existing procedural texture and UI paths with provisional graphics. Keep texture choices separate from block IDs and keep visual sampling appropriate for pixel art. The style exploration packs are drafts. The owner has yet to choose a final palette, tile set, or interface treatment.

## Detailed reference appendices

These appendices preserve the resource and ecology planning. Stage requirements and the increment sequence above govern implementation. Early ruins may show elementary methods. A later note or survey can help locate raw materials. Late recipes and equipment come from the player’s own experiments and infrastructure.


---

# Bryce raw materials ledger

This is the material roster for the 14-stage industrial campaign, from the first shelter to a trained outpost controller. Technology uses real materials and identifiable physical processes. Speculative projects such as grid-scale fusion and autonomous industrial expansion are in scope. The tables show when players first **need** a source. Players can discover and map a deposit earlier. Previously introduced resources remain available at later stages.

A **raw source** is something harvested, quarried, mined, pumped, or drawn from the environment. Each stage also lists processed forms that explain why the raw inputs are there. Steel, charcoal, wafers, diesel, and LNG enter the game through production. The **main route** supports a modest workshop and a networked self-expanding base. Optional branches need their own inputs when selected.

## 1–8 · From a campsite to steam

| Stage | New raw sources on the main route | What earlier sources still do | New raw sources for branches |
|---|---|---|---|
| **1. Stone Age** | Loose flint or chert, hard cobbles, branches and deadwood, wild plant fiber, dry tinder, fresh water, and edible forage. | Knapping uses the hard cobble and flint. Wood and fiber become handles, lashing, shelter, and fuel. | Fish or small game for food. Clay can be spotted and marked ahead of the pottery stage. |
| **2. Homestead** | Standing timber, reeds or long grass for roofing and bedding, and ordinary clay or building stone for a permanent hearth. | Hand-cut timber, cordage, and firewood keep a dry bedroll and hearth working. Aim for first sleep on night two or three. | Seed grain, productive soil, fish, hides, wool, and animal fat. Seed grain covers farming. A player living off fishing or foraging can still establish a home. |
| **3. Pottery and Fuel** | Fireclay, sand for temper, and limestone. | Wood becomes charcoal. Clay becomes vessels and casting molds. Crushed fired pottery becomes grog. Limestone becomes lime for mortar. | A high-grade clay deposit supports a larger ceramic works. Burned wood and ash can feed later alkali production. |
| **4. Copper and Bronze** | Copper-bearing ore or native copper, and tin ore such as cassiterite. | Charcoal, fireclay, sand, and water feed the smelting and casting shop. Tin bronze gives the first mill durable bushings. | Zinc ore for brass begins a side branch for valves and fittings. |
| **5. Mechanical Power** | Oilseed or another reliable plant-oil source, and a candidate stream or exposed wind site. | Timber and bronze become wheels, shafts, and bushings. Fiber becomes rope and sailcloth. Oil lubricates the first machine. | Leather belts or rendered fat. A river mill can use a diversion channel and stone spillway. |
| **6. Ironworks** | Iron ore, such as hematite, magnetite, or accessible bog iron. | Charcoal, fireclay, water, and the existing mechanical drive support a bloomery, bellows, and hammer. Forge the bloom into usable iron stock. | Magnesite for a later high-temperature magnesia lining. Choose a lining suited to the furnace. Coal opens a bulk-fuel branch. |
| **7. Precision Machining** | Hard abrasive minerals, with garnet or emery as starter sources. | Iron and carbon become hardenable tool steel. Oil, copper, and bronze supply cutting fluid, gauges, bearings, and tooling. The first lathe starts with hand-forged cutters. | Graphite for industrial carbon products, plus manganese, chromium, or molybdenum ores for tougher or more corrosion-resistant alloys. A later alumina-abrasive line can draw from bauxite. |
| **8. Steam** | No new mandatory deposit. Choose a site with a workable water source. | Plate, tubing, valves, refractory brick, lubricants, treated feedwater, and fiber or graphite packing feed the boiler and piston engine. Start with charcoal. | Coal for sustained firing and coke production. Clay, limestone, and aggregate supply heavier foundations. Gypsum joins the binder branch if Bryce models Portland-style cement. |

## 9–14 · From a local circuit to self-expanding industry

| Stage | New raw sources on the main route | What earlier sources still do | New raw sources for branches |
|---|---|---|---|
| **9. Local DC** | Graphite ore and a suitable electrical clay or mica source. The starter circuit can use **kaolin porcelain or mica** for terminal and support insulation. | Draw copper wire through steel dies, wind it around iron cores, and use carbon brushes. Fiber and plant-derived varnish insulate windings. The steam engine drives the first dynamo. | Lead ore and sulfur support lead-acid batteries. Water and wind sites can drive separate generators. Zinc can supply protective coatings. |
| **10. AC and Electrical Control** | No new mandatory metal. | Soft iron or laminated electrical steel and copper make the alternator and transformers. Ceramic or mica supports insulate buswork. Paper and varnish insulate windings. Copper-alloy contacts, tin-based solder, and resin flux support the first relays. | Silver ore for high-cycle contacts. Crude petroleum for diesel and refinery feedstocks. Natural gas for gas turbines. Farm waste and oilseed support biogas and biodiesel. |
| **11. Electronics** | Nickel-bearing ore, tungsten ore, and clean silica for seal-compatible tube glass. Make mica obtainable by this stage if players used porcelain at stage 9. | Nickel–iron feedthroughs, tungsten filaments, copper wire, mica supports, carbon resistors, foil capacitors, and clean glass feed the tube bench. A precision-built vacuum pump precedes the first tube. | Borate minerals for specialty glass. Barium mineral feedstock for an improved cathode branch if modeled. Gold ore for plated connectors. Petroleum or plant-derived resin supports molded electrical parts. |
| **12. Computing** | No new mandatory deposit. | Tube racks use the existing metals, glass, and insulation. Refined iron oxide supplies magnetic coating for drum memory. Copper coils, steel, and iron magnets support a flip-dot display. Plant fiber becomes program tape. | A CRT variant adds display glass, phosphor materials, and more vacuum work. Ferrite core memory can draw from iron oxide and the zinc or manganese branches. |
| **13. Chips and Automated Construction** | High-purity quartz, borate minerals, phosphate rock, bauxite, a fluoride feedstock such as fluorspar or a cryolite source, and salt or brine plus sulfur for the shared chemical works. Secure a source of water for purification. | Quartz and carbon feed silicon production. Borates and phosphates feed dopant production. Bauxite and the aluminum electrolyte chain supply metallization for Bryce’s first planar chips. Existing copper, tin, ceramics, carbon, resins, and abrasives make packages, boards, masks, optics, and finishing supplies. Steel and cables build the gantry. | Gold bonding wire, petroleum-derived package resins, stronger tooling, and silicon photovoltaic cells. PV shares the silicon works and uses its own cell and module assembly branch. |
| **14. Self-Expanding Industry** | No universal new deposit. Survey usable land and identify a power site or grid connection and a source of cooling water, or build an air-cooled installation. | The data center consumes chips, memory, copper, steel, glass, circuit boards, cooling equipment, and power. Outposts consume regular construction stock and spares. Survey logs and field trials supply training data as the last non-material dependency. | Lithium brine or ore, rare-earth ore for neodymium, titanium ore, indium-bearing concentrate, cobalt-bearing ore, uranium ore, magnesium minerals or brine, and industrial diamond feed distinct branches below. |

## Power and supporting industries

| Branch | Raw sources to account for | What the plant or equipment needs |
|---|---|---|
| **Small steam to turbine station** | Wood or coal, water, iron ore, refractory clay, sand, and limestone. Graphite or plant fiber for packing. | Boiler and piston engine first. At scale, add a fuel yard, staged boilers, turbine, condenser, and a water-treatment or return loop. |
| **Wind and hydro** | Wind or flowing water, plus timber, iron ore, copper ore, clay, limestone, and aggregate. | Fabric, gearing, and shafts at first. Add generator windings, insulation, concrete, and a transmission feeder as output grows. |
| **Diesel** | Crude oil, with water and sulfur-handling capacity for the refinery branch. | Pumped crude becomes diesel at the refinery. The genset needs steel, copper, lubricant, a fuel tank, and cooling. |
| **Natural gas and LNG** | Gas field, with water and common construction inputs. | Processing supplies pipeline gas. Optional liquefaction adds electricity, insulation, and cold-rated tanks. A remote terminal regasifies LNG for the same gas turbines. Combined cycle adds a heat-recovery boiler and steam turbine. |
| **Biomass, biogas, and biodiesel** | Timber offcuts, crop residues, farm waste, or oilseed. A biodiesel branch can share alcohol or chemical feedstocks with the chemical works. | Burn dry residues in a boiler, digest suitable wet waste for biogas, or process crop oil into fuel for compatible engines. |
| **Solar PV** | High-purity quartz, borates and phosphates, common glass sand, copper ore, and resin or polymer feedstock. Bauxite for aluminum frames and optional silver for contacts. | Silicon cells, glass, sealed backing, wiring, frames, and an inverter or charge controller. |
| **Fission** | Uranium ore, water, common metals and construction materials, and borate feedstock if used for shielding or absorption components. | A specialized fuel service supplies sealed fuel assemblies as game items. The playable site includes the reactor building, cooling works, turbine hall, grid connection, and spent-fuel storage. |
| **Fusion** | Water as the source of deuterium and lithium feedstock for a proposed D–T blanket. The high-field magnet branch can use niobium with titanium. | A speculative endgame plant with external startup power, a dedicated cooling loop, magnet systems, and a game-level fuel supply. |
| **Lead-acid and lithium storage** | Lead ore and sulfur for stationary storage. Lithium, iron, phosphate, graphite, copper, bauxite, and electrolyte and separator feedstock for the proposed lithium iron phosphate branch. | Form plates or electrodes, install separators and electrolyte, and enclose the cells. The lead bank can stay at the substation. The light pack is useful on mobile equipment. |
| **Corrosion protection, light frames, and tooling** | Magnesite or magnesium-bearing brine, bauxite, zinc ore, chromium ore, manganese ore, molybdenum ore, titanium ore, tungsten ore, and cobalt-bearing ore. | Magnesium supports sacrificial anodes and aluminum alloys. Zinc supports coatings, chromium supports stainless steel, manganese and molybdenum support specialty steels, and tungsten carbide with a cobalt binder supports long-service tooling. Titanium pays off where conditions justify corrosion-resistant parts. |
| **Compact drives and terminals** | Rare-earth ore, borates, iron ore, and indium-bearing concentrate. | Neodymium–iron–boron magnets support lightweight drives. Indium recovered from zinc-processing streams can support transparent conductive coatings for flat displays. |
| **Surveying and communications** | Copper and iron ores, high-purity silica, and optional industrial diamond from natural deposits or a later synthetic route. | Resistivity and seismic surveys narrow down drilling targets. Core samples verify the material and grade. Optional diamond-tipped bits improve drilling in hard rock. Buried fiber links carry sensor logs and model updates between outposts. |

## Placement and reuse

- **Near the starting map:** Put knappable stone, wood, fiber, food, water, clay, and at least one workable site for a sheltered camp within reach. The worn book and first ruins can point toward clay and copper.
- **The first mining region:** Make copper, tin, and iron deliberately findable. Tin can send the player on a trip without trapping bronze behind a single rare deposit. Lime, fireclay, and abrasives are worth mapping early because they recur across the campaign.
- **The industrial region:** Nickel, tungsten, bauxite, high-purity quartz, borates, phosphate rock, and fluoride feedstock should have prospecting clues or survey leads. The first powered pump or lift can open a new resource site. Crude oil, gas, uranium, and optional diamond deposits can support distinct outpost routes.
- **The data center and its successor:** A first outpost makes bulky parts and commissions local power, then requests packaged controllers and specialty chemicals from the network. The next outpost must be buildable from produced or delivered stock. An independent colony that also makes its own chips is a larger optional project.
- **Track the common utilities as resources.** Boiler feedwater, fab rinse water, and cooling water have different jobs. Wind, sunlight, and moving water are site conditions. Construction drawings, blueprints, and training data are information the player can recover or produce. Give each its own kind of inventory or map entry.

## Technical references

The ledger uses real material relationships and compresses their production into game systems.

- [The Aluminum Association on primary aluminum production](https://www.aluminum.org/primary-production-101)
- [USGS on industrial minerals and metals](https://www.usgs.gov/programs/mineral-resources-program/science/about-2025-list-critical-minerals)
- [ASML on wafer processing and lithography](https://www.asml.com/en/technology/all-about-microchips/how-microchips-are-made)
- [Computer History Museum on early planar chips](https://www.computerhistory.org/siliconengine/first-planar-integrated-circuit-is-fabricated/) and [magnetic and other memory technologies](https://www.computerhistory.org/timeline/memory-storage/)
- [U.S. Department of Energy on silicon PV manufacturing](https://www.energy.gov/cmei/systems/solar-photovoltaic-manufacturing-basics) and [biomass energy routes](https://www.energy.gov/cmei/fuels/biopower-energy-heat-and-electricity)
- [U.S. Energy Information Administration on LNG](https://www.eia.gov/energyexplained/natural-gas/liquefied-natural-gas.php) and [combined cycle](https://www.eia.gov/tools/glossary/index.php?id=Combined+Cycle)
- [IAEA on the proposed fuel and heat roles of a fusion blanket](https://nucleus.iaea.org/sites/connect/FUSEpublic/SitePages/Tritium-Breeding.aspx)
- [University of Texas Bureau of Economic Geology on near-surface surveying](https://www.beg.utexas.edu/research/programs/near-surface-observatory/geophysics)
- [USGS on industrial diamond](https://www.usgs.gov/centers/national-minerals-information-center/industrial-diamond-statistics-and-information)
- [Corning on glass optical fiber](https://www.corning.com/worldwide/en/innovation/the-glass-age/science-of-glass/creating-optical-fiber.html)


---

# Bryce worldgen resource catalog

Generate named deposits, not generic pockets of metal. The first copper can be a few pieces of native copper in an exposed outcrop. An industrial copper mine can be a broad chalcopyrite body with a crusher, concentrator, and freight yard. Both produce copper, and they play differently.

Stages refer to the earliest proposed practical use. **Core** means a source for a required capability. Rows marked **either** provide alternative sources for that capability. **Branch** supports an optional technology. **Byproduct** is recovered from an existing stream. The deposit placements are proposals for Bryce grounded in real mineral associations. The stage timing, visual signs, and availability rules are game design. Resource generation uses real materials. Speculative endgame technology builds on identifiable physical processes.

## 1. Metal deposits

| Deposit to generate | Where it belongs | What the player can notice or test | Output and first use | Role |
|---|---|---|---|---|
| **Native copper** | Shallow pockets and seams in exposed basalt, with loose fragments below weathered faces. | A reddish metallic fragment in scree. A sample shows hammer marks and a metal-colored interior. | Small copper batches for first tools and fittings, stage 4. | Core starter route, either this or oxidized copper. |
| **Malachite and azurite** | Weathered cap above a copper body, often exposed in ravines or old workings. | Green or blue stains and vein fragments. A worn prospecting note can lead here. | Small-batch copper for stage 4. | Core starter route, either this or native copper. |
| **Chalcopyrite** | Broad disseminated copper body in an intrusive district, with occasional richer seams. | A stockwork of small veins, brassy samples, and an oxidized surface cap. Assay confirms grade. | Bulk copper after crushing and concentration. An industrial smelter handles the sulfide route. Copper supply for stage 9 onward. | Branch and major scale route. |
| **Cassiterite placer** | Heavy sand and gravel caught in the bedrock cracks and gravel bars of streams draining tin-bearing granite. | Panning leaves dark heavy grains. Following stronger samples leads upstream. | Starter tin for bronze in stage 4, then solder. | Core, either placer or lode. |
| **Cassiterite lode** | Quartz veins and altered granite near the source of tin-bearing streams. | Quartz-vein float and the upstream trail of heavy grains. | Bulk tin concentrate and solder stock. Can share a district with tungsten and mica. | Core alternative and bulk source. |
| **Bog iron** | Small iron-rich patches in marsh margins and seeps. | Orange-brown sediment and earthy nodules. Verify by sample. | A small first bloomery charge, stage 6. | Core starter alternative. |
| **Hematite and magnetite ironstone** | Layered iron-rich beds in ridges and escarpments, with shallow outcrops and deeper extensions. | Red streak for hematite, simple magnet test for magnetite. Survey estimates thickness. | Bulk iron for rails, steel, and motors. Magnetic separation can upgrade suitable magnetite ores. | Core, with starter exposures and industrial bodies. |
| **Sphalerite and galena** | A shared lead-zinc district in fractured carbonate beds or polymetallic veins. | Dark resinous sphalerite, dense galena with blocky cleavage, and assay tags from an old mine. | Zinc for brass or protective coatings, lead for batteries. Some bodies also supply silver or indium streams. | Branch, stages 4–10. |
| **Silver-bearing galena or silver-rich veins** | Selected lead-zinc bodies and separate pockets in a polymetallic district. | Richness comes from an assay or old workings, with visual clues guiding where to sample. | Silver concentrate or smelter byproduct for relay contacts and PV contacts. | Branch, stages 10 and 13. |
| **Native gold and gold-bearing lodes** | Sparse heavy grains in river gravels and rare rich seams in the upstream bedrock. Copper concentrate can carry some gold. | Panning reveals a few persistent bright grains. Old adits indicate a lode. | Plated connectors and optional bonding wire. | Branch, stages 11–13. |
| **Pentlandite-bearing nickel–copper sulfide** | Mafic or ultramafic intrusive district, with small rich samples around a deeper body. | Rusty weathered rock and a mineralized outcrop. A sample test distinguishes nickel-bearing ore from ordinary iron sulfide. | Nickel for tube electrodes and glass-to-metal feedthroughs. Some bodies yield cobalt. | Core nickel route, stage 11. |
| **Nickel–cobalt laterite** | Deep weathering profile in a warm district over suitable host rock. | A layered iron-rich profile. The surface color alone gives little information about grade. | Alternative bulk nickel and cobalt through a separate refinery route. | Branch and nickel redundancy. |
| **Scheelite and wolframite** | Scheelite in a granite–carbonate contact zone or vein. Wolframite in granite-related quartz veins. | A mapped contact or documented vein. A later UV prospecting tool can identify fluorescent scheelite samples. | Tungsten for tube filaments, then carbide tooling. | Core tungsten route, stage 11. Either mineral works. |
| **Bauxite** | Residual weathering caps on suitable uplands, or pockets over karst limestone. | Claylike red or pale material with rounded pellets in some exposures. Assay distinguishes usable bauxite. | Alumina for ceramics and aluminum for early chip metallization and light structures. | Core small batch by stage 13. Bulk aluminum is a branch. |
| **Magnesite and magnesium-rich brine** | Magnesite bodies in carbonate or altered ultramafic districts. Brine beneath a separate evaporite basin. | Pale heavy carbonate seams or a brine well sample. | Magnesite to magnesia refractories. A later refinery route produces magnesium metal for anodes and light alloys. | Branch, furnace lining from stage 6 onward as kiln capacity permits. |
| **Chromite** | Dark bands or pods in an ultramafic district. | Heavy dark grains and a mapped mineralized layer. Assay confirms chromium grade. | Chromium for stainless and corrosion-resistant alloys. | Branch, stages 7–10. |
| **Manganese oxides** | Bedded or weathered manganese deposits. | Black coatings and nodules. Mineral assay distinguishes useful ore from dark waste rock. | Manganese for wear-resistant steel and optional battery or ferrite recipes. | Branch, stage 7 onward. |
| **Molybdenite** | Selected intrusive deposits, sometimes associated with bulk copper. | Gray flakes in veins or a copper district assay. | Molybdenum for high-duty steel. | Branch, stage 7 onward. |
| **Cobalt-bearing concentrates** | Some nickel–copper sulfide or nickel laterite bodies. | Assay sheet lists a cobalt credit. The refinery exposes the recovery option. | Cobalt binder for long-life tungsten carbide cutters. | Byproduct, stage 13. |
| **Spodumene and lithium brine** | Spodumene in coarse granite pegmatites. Lithium-rich brine in suitable closed basins. | Pegmatite dikes or a sampled brine well. Many similar-looking bodies contain little lithium. | Lithium compounds for compact batteries and the speculative fusion branch. | Branch, stages 13–14. |
| **Bastnäsite-bearing rare-earth ore** | A distinct carbonate-rich intrusive district. | Unusual mapped bedrock and a survey assay. | Mixed rare-earth concentrate, then recovered neodymium for compact drives. | Branch, stages 13–14. |
| **Ilmenite and rutile** | Heavy mineral placers on coastal or ancient shorelines, with a bedrock alternative. | Dark heavy sand layers in exposed banks. A concentrate test identifies titanium minerals. | Titanium feedstock for specialized parts. | Branch, stage 14. |
| **Indium-bearing sphalerite** | Selected zinc deposits. | Listed on an assay as a secondary recovery credit. | Indium for transparent coatings on thin displays. | Byproduct, stage 14. |
| **Niobium-bearing pyrochlore** | Some carbonatite districts, potentially near the rare-earth option. | An assay identifies a niobium-rich zone. | High-field magnet materials for the proposed fusion plant. | Branch, stage 14. |
| **Uranium-bearing sandstone** | A distinct sedimentary district with buried mineralized fronts and old prospecting works. | A recovered survey or late-game detector marks prospects. | Supports the optional fission site through the specialized fuel service in the materials plan. | Branch, stage 14. |

## 2. Clays, ceramics, aggregates, and chemical minerals

| Raw source | Where it belongs | What it supplies | First use |
|---|---|---|---|
| **Flint or chert** | Nodules in suitable limestone or chalk, plus gravel and surface float weathered out below the source. | Knapping blanks, cutting edges, early fire-starting components. | Core, stage 1. |
| **Hard cobbles and building stone** | Stream bars, scree, and ordinary cliffs. Quarry stone from coherent beds rather than loose gravel. | Hammerstones, foundations, retaining walls, and durable construction blocks. | Core, stages 1–2. |
| **Common clay** | River cutbanks, floodplain pockets, and lake-margin sediments. | Hearth work, pots, and structural brick. | Core, stages 2–3. |
| **Fireclay** | Local clay-rich beds, including suitable seams near coal-bearing strata, or a mapped secondary deposit. Give it a reachable starter exposure. | Crucibles, ceramic air nozzles, and refractory linings. Distinguish it from building clay in sample tests. | Core, stage 3. |
| **Kaolin** | Pale residual pockets over deeply altered rock or clean redeposited clay beds. | Porcelain insulators and later ceramic components. | Stage 9 insulation route or branch. |
| **Muscovite mica** | Coarse pegmatites and mica-rich rock within suitable districts. | Sheet insulation and tube supports. Muscovite can share uplands with quartz and tin even when the deposit bodies are separate. | Stage 9 insulation route, core by stage 11 with the proposed tube design. |
| **Limestone** | Extensive carbonate beds, bluff exposures, and hills around older quarry ruins. | Lime mortar, water treatment, and some glass and chemical processes. | Core, stage 3. |
| **Dolostone** | Carbonate beds set apart from the common limestone layers. | An optional feedstock for lime or magnesia products and a useful flux where a process calls for it. | Branch, stages 6–8. |
| **Sand and gravel** | Active and old river bars, terraces, and suitable coastal deposits. | Temper, molds, aggregate, filtration beds, and bulk building material. | Core sand from stage 3, bulk aggregate as building grows. |
| **Clean silica sand or sandstone** | Pale, well-sorted sand bodies or quartz-rich sandstone. The glassworks can reject iron-stained batches. | Glass for windows and suitable feeds for specialty glassworks. | Core glass feed by stage 11. |
| **High-purity quartz** | Selected clean vein or pegmatite bodies. Verify with a late assay. Most white quartz should still be ordinary. | Silicon works for wafers and PV cells. | Core, stage 13. |
| **Feldspar** | Coarse granite pegmatites, with recovery during quartz or mica mining where appropriate. | Porcelain and glass formulations in expanded ceramic recipes. | Supporting, stages 9–13. |
| **Garnet or emery** | Garnet-bearing metamorphic rock and selected heavy sands, or a separate emery body. | Grinding wheels and abrasive powder. Choose one dependable early source. | Core, stage 7. |
| **Flake graphite** | Graphitic schist and other mapped metamorphic deposits. | Brushes, electrodes, crucible mixes, carbon materials, and battery anodes. | Optional packing earlier, core by stage 9. |
| **Halite and salt brine** | Bedded salt in a sedimentary basin, salt springs, or saline wells. | Food preservation if modeled, then shared industrial chemistry. | Optional for the homestead, core by stage 13. |
| **Borates** | Playas, closed dry lake basins, and associated sedimentary beds. Use borax or another borate as the named item. | Specialty glass and boron feedstock for semiconductor doping. Also feeds optional magnets. | Optional glass branch at stage 11, core by stage 13. |
| **Phosphorite** | Sedimentary phosphate beds with an identifiable outcrop or old prospect. | Fertilizer, phosphorus feedstock for dopants, and optional iron-phosphate batteries. | Optional farming branch, core by stage 13. |
| **Fluorite** | Veins in carbonate or granite districts. Can be part of the same regional freight loop as tin, tungsten, or lead-zinc. | Industrial fluoride feedstock for the aluminum electrolyte chain and relevant industrial chemistry. | Core feedstock for the proposed chip supply chain, stage 13. |
| **Native sulfur and sulfur-rich processing streams** | Rare visible native sulfur in a suitable district, plus industrial recovery from gas treatment or sulfide processing where selected. | Shared chemical works, batteries, and refining. Give players a findable starter source they can use before operating a full refinery. | Optional earlier, core by stage 13. |
| **Gypsum** | Evaporite beds associated with sedimentary basins. | Plaster and cement set control if the expanded cement recipe is enabled. | Branch, stage 8 onward. |
| **Trona or other soda-ash feedstock** | Selected alkaline lake basins. Plant ash-based alkali supplies a simpler early alternative for appropriate recipes. | Glass and the chemical works. | Branch, stages 9–13. |
| **Potash salts** | Deep evaporite beds or selected brine fields. | Optional fertilizer for a large food or biofuel operation. | Branch, whenever the farming system can use it. |
| **Natural diamond** | Rare kimberlite pipes and some downstream gravel placers. | Industrial-grade abrasives and hard-rock core bits. Later, an industrial diamond press can supply consistent tooling from carbon feedstock. | Branch, stages 13–14. |

## 3. Fuels, fluids, and living resources

| Raw source or occurrence | Generation | Job |
|---|---|---|
| **Coal** | Generate continuous sedimentary seams, shallow exposed starts, and deeper bulk seams. If coke quality matters, mark coking-grade regions separately. | Steam fuel and an optional coke supply. The first boiler remains viable on charcoal. |
| **Crude oil** | Give each field a reservoir footprint and finite recoverable stock. One seep or old well can provide a lead. | Diesel, industrial lubricants, and polymer feedstocks. |
| **Natural gas** | Separate gas fields and associated gas in some oil districts. | Local turbines, pipeline supply, or a later LNG freight branch. |
| **Freshwater and saline water** | Rivers, springs, lakes, shallow aquifers, coastal or basin brines. Track salinity separately from the amount of usable water. | Farming, washing, boiler feedwater, fab water treatment, and cooling have different quality or volume requirements. |
| **Deadwood and standing timber** | Deadwood close to spawn. Distinguish mixed forest, coppice opportunities, and sites with large structural timber. | Tinder, shelter, charcoal, shafts, lumber, and renewable process heat. |
| **Reeds and wild fiber plants** | Wet margins and open ground, with a few guaranteed starter patches. | Thatch, cordage, insulation, woven belts, and paper tape. |
| **Wild grain and oilseed** | Meadows and disturbed soil near the starting district, plus regional alternatives. | Seeds, food, feed, plant oil, early lubrication, and later biodiesel. |
| **Forage and fish** | Seasonal patches and suitable water. Place enough local food for the first few days. | Alternative homestead supply before gardens or a flock mature. |
| **Passive breeding stock** | A reliable local species such as ground fowl, plus regional grazing animals and suitable forage. | Eggs and manure early. Later hides, wool, fat, and digester feed if those branches are built. |
| **Resin, latex, and animal oils** | Resin-producing trees, optional latex-bearing vegetation in suitable regions, and animal-fat sources. | Varnish, flux, flexible seals, and alternate lubrication. Petroleum supports the larger synthetic-materials route. |


## 4. Deposit families to generate together

| District family | Likely packages | Placement job |
|---|---|---|
| **Starter valley** | Flint-bearing gravel, flint or chert float, ordinary clay, sand, timber, fiber, food, water, and a suitable animal habitat. Copper float or an exposure lies in a nearby prospecting area. | Several viable camps. The player can find first-night supplies without committing to one spawn point. |
| **Granite upland and drainages** | Cassiterite lodes and downstream placer tin, tungsten-bearing zones, mica, feldspar, ordinary quartz, and selected high-purity quartz. Lithium pegmatites can be an optional find in a separate suitable body. | One region worth surveying repeatedly from bronze through computing. |
| **Iron ridge and basin** | Ironstone, limestone, graphite in suitable nearby metamorphic rock, and coal or fireclay in adjacent sedimentary layers where appropriate. | A shallow starter iron source plus a bulk mine with a haulage or drainage problem. |
| **Copper intrusive district** | A visible oxidized cap over bulk chalcopyrite. Some bodies carry molybdenum, gold, or silver. | An early prospect can later justify a concentrator and sustained freight. |
| **Lead-zinc carbonate district** | Sphalerite and galena, selected silver or indium credits, limestone, and occasional fluorite veins. | One processing region supplies alloys, stationary storage, contact materials, and chemical feedstock. |
| **Mafic and ultramafic district** | Nickel–copper sulfides with cobalt credits, separate chromite bodies, and local magnesite where suitable. Weathered regions can offer nickel laterite. | A reason to establish a refinery-side outpost before mass electronics and alloy tooling. |
| **Dry basin and sedimentary belt** | Salt or brine, gypsum, borates, selected potash or lithium brines, and separate phosphorite beds within the wider belt. | A chemical freight district where a player can source several fab inputs in one expedition. |
| **Weathered plateau and heavy mineral coast** | Bauxite caps or pockets inland. Ilmenite and rutile in suitable heavy sands on another site. | Reliable aluminum access by the chip stage and a separate titanium branch. |
| **Fuel basin and rare-mineral district** | Regional oil, gas, or coal options. Rare-earth, uranium, and diamond prospects each have their own placement family. | Optional industrial destinations. A viable local or regional power route exists even when a particular optional fuel is scarce. |

Shared districts mean shared transport. Individual bodies can occur at different elevations and along different routes.

## 5. How each deposit behaves

- Give each body a stable ID, source mineral or mixture, three-dimensional bounds, grade zones, and an estimated recoverable quantity. Samples narrow the grade and boundary uncertainty.
- Generate the **body and its clues together**. Place float downslope, placer samples downstream of a source, outcrops where erosion reaches the body, and ruin annotations only where there is something to find. Late resistivity and seismic surveys add indirect evidence. Drill cores confirm mineral and grade. Outposts can send measurements over wired links or glass optical fiber.
- Use **three economic shapes** for the first prototype. A rich starter pocket suits hand work. A medium prospect can justify a cart or small shaft. A much larger lower-grade body makes concentration, stockpiles, tailings space, and scheduled freight pay off.
- Make surface float finite. Show the player that a surveyed deposit has remaining stock. Let a quarry meet barren rock, ore, or mixed material according to the actual body geometry.
- Keep byproducts tied to the source lots that contain them. Copper with molybdenum, zinc with indium, and nickel with cobalt can use shared mines. Recovery becomes possible when the player has matching equipment.
- Water and mineral surfaces should be readable at distance. Use shape and local clues alongside color. Make player assays and journal notes carry information needed for later exploration.
- Track first-processing availability in world validation. Starter copper must work in the early furnace. At least one starter iron prospect must be accessible before the player has a powered drainage pump. Tin needs a findable placer or vein before the first bronze bearing.
- Guarantee a plausible route to the required late inputs across the reachable region, with multiple clues or alternate prospects for essential metals. A player can transport concentrate and chemicals between districts. An optional stretch route can depend on a rarer input.
- Generate the district plan and deposit positions deterministically from the world seed so chunk load order leaves the map and physical veins consistent.

## References

- [USGS mineral-deposit models](https://pubs.usgs.gov/publication/sir20105070)
- [USGS table of mineral systems and associated commodities](https://pubs.usgs.gov/of/2020/1042/ofr20201042_table1.pdf)
- [USGS mineral models for lithium pegmatites](https://www.usgs.gov/publications/mineral-deposit-model-lithium-cesium-tantalum-pegmatites)
- [USGS mineral systems for magnesium, fluorspar, uranium, and other commodities](https://pubs.usgs.gov/publication/ofr20191023D/full)
- [USGS bauxite and alumina](https://www.usgs.gov/centers/national-minerals-information-center/bauxite-and-alumina-statistics-and-information)
- [University of Texas Bureau of Economic Geology on near-surface surveying](https://www.beg.utexas.edu/research/programs/near-surface-observatory/geophysics)
- [USGS on industrial diamond](https://www.usgs.gov/centers/national-minerals-information-center/industrial-diamond-statistics-and-information)
- [Corning on glass optical fiber](https://www.corning.com/worldwide/en/innovation/the-glass-age/science-of-glass/creating-optical-fiber.html)


---

# Bryce farming and ecology

Start with a garden, a coop, and a manual fishing spot. By the endgame the player can operate a mill farm, greenhouse, fish hatchery, orchard, and managed forest using the same pumps, conveyors, relays, sensors, and programmable controllers they built for industry.

This is a proposed roster. It has **6 farmable land animals, 2 wildlife-only land animals, 5 fish, 3 functional insect groups, 11 field or greenhouse crops, 9 trees, and 6 wild plant groups**. The first playable build can use a subset while the shared behaviors are being developed.

## 1. Land animals

| Animal | Wild habitat and acquisition | What you build | What it produces |
|---|---|---|---|
| **Chicken** | Edge habitat and scrub near the starting valley. Lure with seed grain. | Coop, nests, run, feeder, trough. | Eggs, feathers, meat, and manure. Eggs give the first return before a new generation matures. |
| **Rabbit** | Meadow edges and scrub. Trap or lure with greens. | Hutch or enclosed run. | Meat and small hides. A lower-footprint option for an early homestead. |
| **Goat** | Rocky uplands. Lure with browse or grain. | Secure pen and a milking stand. | Milk after kidding, hides, meat, and manure. Makes upland settlement attractive. |
| **Sheep** | Open hills or grasslands. Lead with grain. | Pasture, shelter, and a shearing station when the flock grows. | Wool, meat, and manure. Wool goes into bedding, textiles, and insulation. |
| **Pig** | Woodland edges and wet scrub. Lure using roots or grain. | Sturdy pen, shelter, and a feed trough. | Meat, rendered fat, and manure. Lets a mixed farm use suitable crop surplus. |
| **Cattle** | Open fertile plains. Lead with fodder. | Large pasture, hay storage, trough, barn, and yoke or milking stand. | Milk after calving, leather, meat, manure, and optional draft work. Cattle can pull an early wagon before engines. |
| **Deer** | Woodland and meadow edges. Observe or hunt. | No domestication workflow in this roster. | A reason to explore and read animal signs. Optional game and hides. |
| **Duck** | Reed beds, ponds, and marshes. Observe or hunt. | No domestication workflow in this roster. | Wetland wildlife and optional game. |

Use one husbandry loop across species. **Acquire a small breeding group, provide suitable feed, water, shelter, and space, then let it reproduce on a species-specific timer.** Reproduction stops at the pen's healthy capacity. Crowding and short feed interruptions reduce output and pause reproduction. The player can read the cause on the trough or pen panel. Prolonged neglect can have consequences with clear warning.

Store the count, age cohorts, and time to reproduction for distant managed pens. Spawn individual animals for rendering and interaction when the player is nearby. Keep individual identities for named or actively handled animals. Treat capture, escapes, births, and slaughter as transfers against the same population so unloading a chunk cannot duplicate animals or reset production.

## 2. Fishing and fish farming

| Fish | Where it generates | What it offers |
|---|---|---|
| **Perch** | Lakes and slow river stretches. | Common early catch and simple pond stock. |
| **Trout** | Cool, flowing upland streams. | A distinct catch for players based near faster rivers. An upgraded raceway is the farming route. |
| **Carp** | Warm ponds, lake margins, and broad lowland rivers. | The introductory pond-farming fish. |
| **Catfish** | Deep, slow pools and warm lowland waterways. | A fish for larger warm-water ponds and tank production. |
| **Herring** | Coastal schools. | Batch catches for coastal settlements, smoking, and optional fish oil. |

Fishing progresses from a line or spear to a **placed trap, then a fishery**. Track one stock per connected fishery or managed tank. A trap shares the local stock with hand fishing. Show catch trends or dwindling schools before an area is depleted. A farm starts with transferred live stock or fingerlings, then adds controlled spawning, feed, and scheduled harvest. Treat a hand-caught food fish and live breeding stock as distinct inventory states.

At mechanical power, allow simple gravity-fed ponds or a raceway at the right site. Electricity brings circulation, powered aeration, feeders, and tank farms. A late hatchery sorts stock by life stage so automated harvest leaves a breeding population.

## 3. Insects

| Group | What you see | What the system does |
|---|---|---|
| **Managed honeybees** | Wild nests in tree cavities and placed apiaries with visible activity. | Provide honey and wax. Nearby flowering habitat supports colony output and pollination. Manage the hive as a colony. |
| **Wild pollinators** | Bumblebees, solitary bees, and butterflies around suitable flowers. | A local pollination score helps orchards and suitable fruiting crops. Flowers, hedges, and open greenhouse vents can support it. |
| **Crop pests** | Aphids or caterpillars as occasional visible signs on leaves. | A regional pressure value can reduce yield. Crop diversity, rotation, and protected growing spaces give players responses. |

Make most insect visuals ambient. Track colony and local pressure values per growing area. Wheat and other staple crops stay productive without an apiary. Put the strongest pollination mechanics on apples and squash. For a greenhouse, let the player open vents, provide managed pollination, or pollinate a small number of plants by hand. [Utah State University Extension on vegetable pollination](https://extension.usu.edu/vegetableguide/production/pollination)

## 4. Crops

| Crop | Where it starts | What it does |
|---|---|---|
| **Wheat** | Wild stands in open ground around the starter region. | Grain, flour, bread, and straw. Reserve part of a harvest for seed. The gristmill turns the same plot into a larger food supply. |
| **Corn (maize)** | Seed from a warmer valley or an old farm plot. Grow grain corn in outdoor blocks of rows. | Meal, livestock feed, silage, starch, corn oil, ethanol, and fermentation feedstock. Its bulk makes it a good crop for mechanized harvest, silos, and freight. |
| **Barley** | A regional alternative on drier ground. | Grain and animal feed, with malting and fermentation available as branches. |
| **Potato** | Seed tubers in a regional patch or starter settlement garden. | Bulk food, cellar storage, and replanting from tubers. |
| **Carrot** | Wild or abandoned garden seed. | Root vegetables, stored food, and feed for suitable animals. |
| **Pea** | Sheltered meadows or settlement gardens. | A pulse crop and a rotation option when paired with suitable soil conditions. |
| **Squash** | Warmer valleys. | A long-keeping fruiting crop that makes pollination matter. |
| **Lettuce** | Garden seed from a sheltered region. | A quick fresh crop and the first good demonstration crop for hydroponics. |
| **Tomato** | Warm regional sites or recovered seed. | Greenhouse and hydroponic crops with a reason to manage temperature and trellising. |
| **Flax** | Open grassland and old field margins. | Fiber, cloth, and seed oil. It gives agriculture an industrial customer. |
| **Rapeseed** | A separate regional seed source. | Bulk oil for lubrication and the optional biodiesel industry. |

Give a field moisture, fertility, temperature suitability, and a growth stage. Let the journal describe broad conditions such as dry, depleted, or too cold. Early farming is planting, watering when necessary, harvest, seed saving, and storage. Use irrigation and crop rotation to support expansion. Treat greenhouse space and winter production as engineering opportunities.

### Corn as an industrial crop

- **Homestead and mechanical stages.** Save kernels for seed, grind dried grain into meal, and use cracked grain in animal feed. Chopped whole-plant corn can become silage for a larger cattle operation. A gristmill and bin reduce handwork.
- **Electric and steam-powered processing.** Route dried grain to either a dry mill and distillery for ethanol and distillers grains, or a wet mill for starch, germ, and feed fractions. Reuse the boiler, waterworks, screens, tanks, and conveyors from the industrial tree. Press or extract oil from the germ as an optional branch.
- **Chemicals and polymers.** Use starch directly for paper and textile sizing and for simple adhesives. Convert starch into fermentable sugars for ethanol or lactic acid. An optional polymer line upgrades lactic acid into PLA for suitable packaging or printed parts.
- **Fuel and farm residues.** Ethanol has a job as a solvent or fuel for compatible engines. Corn oil can be routed to a compatible biodiesel process. Stalks and cobs from grain harvest can go to bedding or a biomass boiler. Reserve some residue in the field if soil cover is modeled.

Give corn its own harvest tradeoff. Harvest the plant early for silage, or let the ears mature for dry grain, seed, and mill feedstock. Reuse existing fermentation and chemical equipment with other suitable starch or sugar crops. Corn is one way to supply that equipment.

[U.S. EPA on corn wet milling](https://www.epa.gov/sites/default/files/2020-10/documents/c9s09-7.pdf) · [U.S. DOE on ethanol and mill coproducts](https://www.energy.gov/eere/bioenergy/articles/current-state-us-ethanol-industry) · [U.S. DOE workshop on agriculturally derived polymers](https://www.energy.gov/documents/beto-02-plastics-wkshp-dec-2019-ortspdf)

## 5. Trees, timber, and wild plants

| Tree | Worldgen habitat | Wood or non-timber use |
|---|---|---|
| **Oak** | Temperate woodland | Dense hardwood for joinery, pegs, durable fittings, and decorative beams. |
| **Birch** | Cool, disturbed ground and forest edges | Pale hardwood for furniture and panels. Bark can be a tinder resource. |
| **Pine** | Dry slopes and sandy soils | General softwood lumber. Resin supplies varnish or flux. |
| **Spruce** | Cool uplands and moist high country | Straight softwood for beams and long structural stock. |
| **Willow** | Streambanks and wetlands | Flexible rods for baskets and fencing. Managed stands can supply small wood repeatedly. |
| **Cedar** | Suitable forest stands | Outdoor cladding, shingles, and visibly distinct exterior work. |
| **Maple** | Temperate mixed forest | Pale, hard-wearing interior wood and decorative furniture. |
| **Apple** | Volunteer trees around old farms and deliberate orchards | Seasonal fruit, graft stock, and orchard pruning. Use a small decorative wood yield if felled. |
| **Rubber tree** | Optional warm humid district | Latex for a natural rubber branch. A synthetic polymer route supports worlds built away from that region. |

Use four shared material classes internally: **structural softwood, dense hardwood, flexible rods, and general wood**. Each species has its own color, bark, crown, and products. Generic planks work for generic building. Use a material class only when it matters to the recipe. Manage forests through saplings, regrowth, and optional coppicing. Tree rings, fallen logs, and young growth should tell the player whether the site is being harvested faster than it recovers.

| Wild plant group | Example use |
|---|---|
| **Berry shrubs** | Blackberries or blueberries, seasonal forage, and transplantable hedges. |
| **Hazel shrubs** | Nuts, flexible rods, and coppice growth. |
| **Reeds and cattails** | Thatch, fiber, mats, and wetland edges. |
| **Nettles and other fiber herbs** | Cordage and paper feedstock from an early wild source. |
| **Meadow flowers and clover** | Pollinator habitat. Clover also provides a rotation and fodder option. |
| **Tall grasses and sedges** | Bedding, fodder, tinder when dry, and clues to site moisture. |

## 6. Automation through the existing stages

| Stage | A useful agricultural project |
|---|---|
| **1–2 · Stone Age and Homestead** | Hand-tended grain plot, coop, fishing line, and harvest storage. Aim for sleep on night 2 or 3. The first harvest or hatch can happen after that milestone. |
| **3–6 · Kilns, casting, mechanical power, ironworks** | Pots and storage vessels, irrigation ditch, handcart, gravity-fed trough, mechanical gristmill, sawmill, and improved hand tools. |
| **7–8 · Precision and steam** | Adjustable seed drill, better pump, hauled grain, barn handling equipment, or a heated soil greenhouse. |
| **9–10 · Electricity and controls** | Electric irrigation, harvest and reseeding tools, egg collection, feeders, cold storage, and hydroponic circulation. Relays automate water levels, dosing, fans, or lights. |
| **11–12 · Electronics and computing** | Instrumented greenhouses and fish tanks. Schedule batches and alarms. Use records to compare crops or improve water and energy costs. |
| **13–14 · Chips and autonomous industry** | Mobile planters, harvesters, orchard and forestry rigs, coordinated freight, automatic greenhouse and fishery control, and a controller that can commission another production site. |

**Hydroponics** starts as a tank, pump, growing channels or trays, nutrient concentrate, and drainage. Lettuce and tomatoes are the first candidates. Show water level, flow, nutrient concentration, and pH. A simple solar greenhouse already works where climate suits it. Supplemental lights and climate control should add throughput or winter capability. Outdoor soil fields remain an attractive way to grow bulk wheat, corn, feed, and oilseed.

**Aquaponics** adds a fish tank, solids removal, a biological filter, aeration, and plant beds. The plants can use nutrients from the fish system after processing. Keep makeup water, supplemental nutrients when needed, and the fish's temperature and oxygen requirements in the loop. The in-game panel should make faults readable. A flow or aeration alarm is a real reason to build backup power. [University of Arizona Cooperative Extension on aquaponics](https://extension.arizona.edu/publication/aquaponics-basics-how-fish-plants-and-microbes-work-together)

## Ecology implementation checks

For increment B, establish the gathering and farming loop with a few local species such as wheat, chickens, berry shrubs, oak, and pine. Carp and apiaries can follow once their habitat and storage systems work. Later increments can test a powered irrigation pump, one automated feed or harvest task, and a fish farm through a power interruption. Scale the roster once stocking, regrowth, storage, and distant production work consistently.

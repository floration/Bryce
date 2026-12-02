# Bryce · Game design and implementation handoff

## Start here

Build Bryce as a new desktop game from a clean repository. Implement the industrial survival campaign and the playable pottery loop described here. Bryce starts with a first-person walk along a riverbank. The campaign ends when the player sends a factory seed aboard a faster-than-light ship to another star system and the seed starts productive work from the resources of a new planet. The autonomous factory makes it possible to industrialize a world from one shipload of equipment. Over that span the player builds physical tools, learns which materials work, establishes a homestead, and turns workshops into factories. Familiar voxel controls are a good starting point. The world, materials, art, and progression should have their own identity.

**Your first playable deliverable is a desktop clay-to-pot loop.** Open the companion [Bryce-Clay-to-Pot.html](https://chatgpt.com/library?file_id=libfile_2d04ebf6ee9481919e929afec6cf036a&account_id=personal) in a browser to play the reference and intentionally run a failed trial. Use it to judge the number of actions, parallel jobs, feedback, and the move from one piece to a batch. The web UI, durations, starting inventory, and abstract “Gather wood” and “Dig clay” buttons are prototype choices. Translate those actions into Bryce's real terrain, world props, inventory, and controls. The browser reference provides the interaction and feedback to reproduce in the desktop game.

Start with the greenfield bootstrap and increment A below. Use provisional 16×16 block textures and reusable UI while the art direction is open. Verify the desktop executable on Windows when available. Keep the pottery state and inventory-transfer tests runnable without a window or GPU.

## Decisions to carry into implementation

- Single-player procedural voxel survival and industry is the primary campaign. There are 15 capability stages. The old 150-hour sketch was an initial pacing target. The later 124-package model estimates completion of Stage 14 at about 272 running hours, with the first seed deployment around 220 hours. It uses the 24-minute world day and a real-time upkeep assumption. Stage 15 adds advanced research, shipbuilding, and interstellar deployment and has yet to be estimated. Winter, travel and freight, inventory limits, and detailed endgame recipes still need calibration.
- Technology uses physical materials and mechanisms. The setting stays grounded through terrestrial industry and autonomous construction. Late speculative technology includes industrial fusion and an explicitly fictional FTL drive. The destination is another planet in the same physical setting. Wildlife can be heightened, including unusually large spiders.
- Players learn by putting a field notebook and samples on a table, testing a plausible use, and recording what works. Early ruins can show elementary construction or techniques. Later structures hold landmarks, shelter, site clues, or visible geology. Never grant advanced recipes or finished machines as exploration loot.
- Death drops every carried and equipped item, including bags and any papers the player is carrying. Respawn at the active spawnpoint or at world spawn if unset. The items stay together in a persistent, recoverable pile. Home copies of research survive because they are physical items at home.
- Hunger is replenished by food. Water, thermal exposure, salt, vitamins, and air quality matter. Aim for first sleep on night two or three after a dry bedroll, cover, and a working hearth are possible.
- Break multiblocks into their actual parts and rebuild at the new location. Nearby machines use full simulation. Distant working networks can use rate-based production with the same stock, capacities, orders, and failure conditions.
- The player assembles, places, and starts one portable factory seed kit. From that point it surveys, chooses sites, sources inputs, makes its own construction equipment and controllers, installs power and communications, and expands without player intervention. Optional pause, boundaries, and diagnostics are available after startup. The world stays playable after the win.

## Design packet

Start with the handoff and the pottery reference. Use the detailed documents when implementing their corresponding systems. The current world rules and victory condition are in this handoff. Numeric height bands, spawn ranges and production times remain tuning values where the referenced documents say so.

| Reference | When to use it |
|---|---|
| [Bryce-Clay-to-Pot.html](https://chatgpt.com/library?file_id=libfile_2d04ebf6ee9481919e929afec6cf036a&account_id=personal) | First playable loop and expected inventory, testing, and recipe behavior. |
| [Bryce-World-Generation-and-Winter.md](https://chatgpt.com/library?file_id=libfile_c55f8e76b3808191888f42440f3dca5d&account_id=personal) | Terrain, climate, soil, caves, elevated waters, winter, and starter-region validation. |
| [Bryce-Ore-Generation-and-Fluid-Extraction.md](https://chatgpt.com/library?file_id=libfile_db942f71d56081918f02259dcc3a65be&account_id=personal) | Detailed deposit shapes, depths, rarity, wells, injection and return streams, and local volcanic systems. |
| [Bryce-Terrain-Volcanoes-and-Transport-Proposal.md](https://chatgpt.com/library?file_id=libfile_d3cd88718ea48191b216048ec427125d&account_id=personal) | Continental terrain and travel options, glass tiers, volcanic materials, and vehicle progression. These are design proposals for playtesting. |
| [Bryce-Bottom-Up-Day-by-Day.md](https://chatgpt.com/library?file_id=libfile_8cb4497facf08191a5d4644932ce1333&account_id=personal) | Reference schedule for the 24-minute day, task allowances, alternative runs, and upkeep sensitivity. Main-route estimate rather than a mission script. |

The appendices below include the raw materials, resource catalog, and farming and ecology plan. Use the linked ore and world-generation specifications for the newer depth, climate, and extraction details.

## Greenfield foundation

Build a new first-person desktop executable. Treat the prior prototype as a behavioral reference. Choose a small toolchain before starting. A practical default is C++20 and CMake, a cross-platform window/input library, and a Vulkan renderer. Use a separate simulation library with a headless executable exercising the same code as the game. The selected rendering backend, sound integration, and asset packaging are implementation choices.

Start with a reproducible build, one desktop application target, one headless test target, a local launch command, and a versioned save directory. Set up automated builds and a smoke path that opens a world, ticks it, then exits. Keep saves for tests and manual development separate. Develop against a small deterministic scene and an independently generated starter valley.

**Agree on the first contracts before parallel implementation.**
- Define coordinate and section keys, block and item IDs, terrain query and edit operations, and save version and seed identity. Use inclusive Y −3071 to +1024, with Y 0 as the top ocean block. Allocate sparse sections.
- Define a fixed simulation tick with an explicit day clock. The simulation owns inventory, player actions, recipe jobs, world edits and job completion. The renderer and UI show state and submit commands.
- Define a block and material registry, item stacks, inventory transfer rules, and the first station and notebook data formats. Start with the handful of items and recipes needed for pottery.
- Agree on generated-region inputs, editable voxel outputs, and stable IDs. Use that same contract with a deterministic hand-built test scene and a generated valley. Include a debug overlay or export to inspect regions, sections, and job state.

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

### Canvas walls

Build a wall-sized surface from joined framed paper or canvas panels. Treat a joined run as one canvas so strokes, maps, and text can span panel seams. A small slate or paper panel can establish the interaction early. Larger surfaces give a workshop space for a regional map, its current work, and several recipes side by side.

- **Draw and write by hand.** Let players step close and scribble with charcoal or ink, type a label, draw lines and arrows, erase, and undo. Freehand marks can go directly on top of a map or printed finding. Keep annotation strokes and text separate from the object they annotate so a map can be refreshed without losing the marks.
- **Print from the journal.** At the notebook, map, or worktable, select a known finding, map extent, biome entry, tested recipe, or sketch and choose **Print to canvas**. Drop it at a position and choose its size. For the early game this is transferring a written or traced copy onto the wall. A mechanical or powered printer can automate the same action later if it has a useful production role.
- **Show the evidence.** An ore guide sheet can describe likely host rock, typical depth, and prospecting clues already recorded. A survey map can mark actual sampled or confirmed sites, give a date or revision, and show unconfirmed prospects differently. The map can print a local district or the discovered portion of the world. Unmapped areas stay blank. Verified recipes can show inputs, outputs, tools, and the method version. Biome sheets can include recorded species and resources.
- **Keep the result in the world.** At a distance the wall is a visible workshop object. Up close, an inspect view makes small text and details readable. Save the contents with the wall. Printed findings are deliberate snapshots. Refresh one section when you return with new information. Retain freehand annotations linked to world coordinates when an updated map changes scale or bounds, and let the player move or erase their own notes.
- **First implementation.** Start with a flat multi-panel canvas, freehand strokes and labels, one verified recipe print, and one explored map excerpt. The initial pottery loop can still post a single paper recipe. Store readable strokes, labels, and placed entries as canvas data. Only repaint dirty sections for display. Verify that a stroke crosses a seam, a map refresh keeps player marks, and the wall's contents survive a save and reload.

### Wall screens

Computing introduces a small readout. Mature electronics add powered display panels that join into one wall screen. Use the same canvas layout and annotation tools so a wall map, handwritten labels, and verified recipes can carry forward into the digital version. The player chooses which parts show reference copies and which show live information.

Use displays for explored maps, survey findings, train positions, power, stockpiles, machinery faults, and autonomous expansion. Each live view reads from connected instruments or telemetry the player has access to. Show the last update and mark a feed stale when its link drops. Power loss blanks the screen and preserves the saved layout and annotations. On restart, the display reconnects and refreshes available feeds. Reading a display is optional for factory operation.

Start with one wall screen that opens a saved canvas layout beside one working power or freight feed. Verify that the panels join without seams, separate signals update independently, and a disconnect preserves the layout and labels.

## Campaign progression

Stage order describes the normal capability path. Optional branches and successful alternative implementations can overlap. Validate capabilities through working equipment or observable results. Ship no manual item turn-in ladder. There should be something useful to make or improve during each stage. Before implementing a stage, trace each mandatory input to at least one source and processing route reachable with the previous capabilities. Pay special attention to the first refractory lining, first steel tooling, first dynamo, and first tube vacuum pump.

| Stage | What the player builds | Demonstration that the stage works |
|---|---|---|
| **1. Stone Age** | Flint or chert tools, hafting, tinder, hand gathering, quick shelter, small fire, field notebook, sample table. | Make a durable hand tool and establish a fire near water. |
| **2. Homestead** | Dry bedroll, roof and hearth, canteen or basic carrier, storage, simple workbench, handcart, seed plot or another early food source. | First sleep around night two or three. Can safely eat, drink, store materials, and restart the fire. Avoid a required wait for the first crop or hatch. |
| **3. Pottery and Fuel** | Drying rack, camp kiln, charcoal mound or retort, clay vessels, simple molds, mortar and refractory parts. | Make useful fired pottery and a fuel supply strong enough to support early metal work. |
| **4. Copper and Bronze** | Prospecting tools, small smelter, crucible, casting, copper stock, a workable tin source and bronze bushings or fittings. | Source metal, cast a useful part, and fit a durable bushing or bearing. |
| **5. Mechanical Power** | Wind or water prime mover, shafts, gear ratios, belts, clutch, sawmill or gristmill, powered crusher, pump or hoist; cart handling. | Drive a machine under load and switch or distribute mechanical power. |
| **6. Ironworks** | Iron prospect, bloomery and bellows, hammer, forge and simple steel route, minecart, rail and drainage as needed. | Sustain iron and common steel output and use it to improve production equipment. |
| **7. Precision Machining** | Lathe, tooling, gauges, durable bearings, pumps, valves, shaft seals and repeatable plate or tubing work. | Make repeatable interchangeable parts that let a machine assemble or run reliably. |
| **8. Steam** | Boiler, treated feedwater, valves, piston engine, fuel supply, pressure and stop controls, condensate as scale justifies. | Run a steam-driven machine and stop or restart it safely using game controls. |
| **9. Local DC** | Wire drawing, windings, insulation, dynamo, short DC distribution, motor drives, brush or switchgear parts, local conveyors. | Retrofit a mechanical machine to a motor and operate it from a working local circuit. |
| **10. AC and Electrical Control** | Alternator, transformer, distribution, protection, relays, remote pump/line, optional stationary storage and fuel generation. | Feed and protect a separate site and have it run unattended within set limits. |
| **11. Electronics** | Vacuum pump, tube bench, tube materials and passives, sensor circuits, test rack, small logic units. | A working circuit makes a control decision using a measured signal. |
| **12. Computing** | Tube computer, paper tape, storage and human-readable output, telemetry, simulation, first fixed gantry, dispatch. | Run a measured process or test scenario automatically, and use readings to improve it. |
| **13. Chips and Automated Construction** | Silicon and chemicals supply, wafer and fab steps, packaging, compact controllers, construction gantry or mobile rig, rail dispatch. | Manufacture controller stock and use a construction system to commission a site the player selects. |
| **14. Self-Replicating Industry** | Data center, training and field trials, bootstrap kit, autonomous prospecting, extraction, refining, electronics, construction, maintenance, and freight. | Place one kit and start it. The seed builds a complete industrial network from local resources, manufactures and deploys a replacement seed from its own output, and that descendant independently repeats the cycle. |
| **15. Interstellar Seed Mission** | Physics institute and test stand, quantum laboratory, advanced AI training and validation, rare-earth refinery, cryogenic infrastructure, shipyard, FTL drive, and seed delivery hardware. | Qualify the drive and interstellar controller. Build and launch a ship carrying a factory-made seed. Deliver it to a different star system and verify that it produces its first independent batch from local materials. |

Support mechanical or electrified wind and hydro, small steam through utility turbines, diesel, pipeline gas, optional LNG terminals, combined-cycle plants, biomass, biogas, biodiesel, PV, storage, and late optional fission or speculative fusion. A modest required route can use conventional grid and fuel options. Abstract specialized plant internals into game resources and operating states. Treat waterworks, ventilation, ash and tailings, depots, scheduled freight, and maintenance spares as real supporting infrastructure. Make distant bulk sources cheaper per unit but more work to connect.

## World, ecology, and survival

Use the [world generation and winter specification](https://chatgpt.com/library?file_id=libfile_c55f8e76b3808191888f42440f3dca5d&account_id=personal) for starting-valley validation, the Y −3071 to +1024 vertical bounds, underground cave environments, elevated lake basins, material families, and detailed winter behavior. Y 0 is the top ocean block. Use sparse sections and a 12-bit biased Y value where compact storage is appropriate. The deep mining path starts with survey cores and uses powered borers, material hoists, and rideable lifts. Keep each first required ore reachable with the equipment available before the next tier.

Guarantee reachable starting water, food, wood and fiber, knappable rock, and a starter clay site. Avoid seed-dependent shortcuts or traps in required early ores. Make veins and grade vary by geology. Generate outcrops and clues with each body and use stable IDs. Survey hand samples and surface signs first. Add cores, maps of grade, historical measurements, instrumented surveys, and telemetry as the tools support them. Starter pockets are worth hand work. Later bulk deposits justify crushers, wash plants, yards, rail, and tailings. Flooding, cold, bad air, mountain passes, and resource distance should alter viable plans.

Use a 24-minute world day and begin with enough growing time to establish a homestead. Winter affects crop growth and frost damage, hardens frozen dirt, cools the exposed player, and accelerates wear and breakdown risk when exposed machinery operates cold and unwarmed. Use local conditions to tell an outdoor site, an unheated shelter, and a warmed enclosure apart. Apply the same cold wear to autonomous sites and advance it during distant simulation. Use local environmental conditions for individual survival needs. Spawn with ordinary starter materials in reach so the player can recover after a setback.

Forestry begins with logs and branches from ordinary felling. Let players deliberately collect deadfall sticks, bark, leaf litter, resin, sap, nuts, seeds, fruit, cuttings, or flexible rods. Match the extra harvest to the species and action. Pine resin, maple sap, and optional rubber latex have separate uses. Rare honeybee colonies live in old hollow trees. Managed forestry can use replanting, coppice, and selected old trees for habitat. Late sawmills and forestry rigs should still depend on local regrowth. The ecology appendix supplies tree, animal, fish, insect, and crop coverage. Use wheat, chickens, berry shrubs, oak, and pine as the starting ecology set. Add carp and an apiary as the related systems become playable. Make wildlife cues readable: spiders defend a site, social insects defend nests, cats stalk, birds raid crops, and wolves or bears can pressure exposed homesteads. Keep the survival route viable with building design and land-use choices.

**Inventory proposals.** Begin with eight hotbar and 16 pack slots, then offer 32 and 40 total carried slots through better bags, with equipment positions separate. Stack small seeds and fasteners to 64, planks, bricks, stone, charcoal, ingots and common parts to 32, large logs, loose ore and grain sacks to 16, fresh food to eight, filled jars to four, and tools, buckets, equipment and machines to one. Consider local workstation storage, crates and carts before a personal weight meter. Replacement heads and handles keep tool wear distinct without requiring full replacement. Preserve surplus when adapting old saves with a bigger hotbar.

### Wildlife populations and encounters

Generate wildlife from habitat at the region scale. Store a persistent population or group record with a home range, age or count, seasonal movement, recent disturbance, and links to feeding, water, nesting, and cover. Biome and temperature set candidate species. Local water, vegetation, prey, and shelter determine whether a population can establish. Reproduction and movement from a connected habitat replenish hunted areas with a delay. Keep separate budgets for ambient creatures, resident wildlife, and managed stock.

- **Instantiate animals from their existing group.** Simulate nearby animals individually. At distance, update group activities, births, losses, migration, and domestic needs in coarse steps. Allocate individuals once from the recorded group. Unloading, death, or reload preserves those counts and state. Hunting, trapping, or taming transfers an animal out of the wild population into a harvest or managed pen. Fish use a connected-water stock. Ambient insects can remain lightweight unless they represent a colony or another interacting resource.
- **Give animals reasons to move.** Herds forage and seek water. Wolves may patrol connected forest or ridge territory. Bears can investigate exposed food or waste if their range reaches a homestead. Large spiders occupy suitable caves or nest sites. Birds raid exposed crops and social insects defend their nests. Set activity windows by species. Dusk or darkness can increase activity for some predators while keeping encounters tied to their territories.
- **Create encounters through movement.** When loading nearby wildlife, use habitat points away from immediate player reach and obvious sightlines. Animals that approach the player, livestock, or a base do so through movement. Assign dens, nests and herds to real world positions. Avoid instant respawns at kill sites, inside closed structures, or next to the player when a threat becomes active. Give readable warning where appropriate with tracks, noises, disturbance, or a visible animal.
- **Validate the starter watershed.** Guarantee at least one reachable early food source and suitable early passive habitat. One small chicken group near a meadow or woodland edge is sufficient for the starter ecology route. A starter valley may border one wolf territory. Keep the shortest route between spawn, water, cover, and the first raw materials outside the den or most active hunting corridor. Place first-night cover within reach at the 24-minute clock. Doors, fencing, stored food, and covered waste can limit approaches naturally.
- **Respect die-and-recover and progression.** A predator may stay in its territory while the player's items remain recoverable. Keep the basic water and replacement-tool loop viable from spawn. Manufactured lighting and late monitors should help observe wildlife without becoming universal spawn controls. The day-night cycle changes where and when animals meet the player. The player can plan around tracks, season, terrain, and shelter.

**Candidate wildlife after the starter slice.** Foxes and rats can test coop and food-store defenses. Wild boar and migrating herds can use existing animal behaviors. Beavers, bats, warm-water crocodiles, crabs, and other regional options can add habitat and travel encounters. For deep caves, try a vibration-sensitive centipede or a flooded-cavern salamander only where the cave can support it. A ridge eagle or solitary snow leopard can give exposed alpine routes a distinct encounter. These are roster options. Select and test one behavior at a time.

### Survival balance on a 24-minute day

These are first-pass gameplay values to measure. Use unpaused simulation time. Keep ordinary walking, crafting, eating, and travel viable with food and water carried from an established base.

| Need | First-pass timing | Recovery and consequences |
|---|---|---|
| Hunger | 0–100. Use about **2 points per real minute** of normal activity and test more drain during heavy work or sustained cold. A normal meal restores about **50 points**, enough to cover roughly 24 minutes of normal hunger drain. Expect roughly one substantial meal per day plus occasional snacks or a second meal on harder days. | At low hunger, reduce stamina recovery first. At empty, allow a short grace window before attrition. Reward better meals and carryable rations with longer productive shifts. |
| Thirst | 0–100. Use about **4 points per real minute** in normal active conditions. A normal drink restores about **50 points**, so two drinks cover roughly a normal day. Aim for roughly **two drinks per normal day**, with higher demand during sustained digging, heat or sprinting. A refillable carrier can hold more than one drink. | Show thirst early, then reduced stamina or work pace, then attrition if empty persists. Early sources and stored drink should be distinguishable in the UI. A reliable home supply and packed water should reduce time spent on refills. |
| Air | A local hazard from smoke, poor mine ventilation, or process fumes. A working hearth and normal shallow cut can have good air if they have a usable opening. Use room, shaft, and ventilation connections so doors, shafts and fans affect the correct places. | Show smoke, coughing, dust or hazard cues before damage. Brief exposure should allow retreat. As a tuning trial, clearly warn within seconds, and give roughly **30–90 seconds** in a genuinely hazardous pocket before severe effects depending on grade. Leaving restores the breathing state. Underwater breath can use its own fast contextual indicator. |
| Temperature | Track personal exposure over the span of a trip. Combine local air, wind, wet clothing, insulation, exertion, and available radiant or room heat. Tune so fast weather transitions show a warning before significant loss. | Warm clothing and sheltered routes extend safe work. A heated shelter restores warmth. Cold or heat first slows work or raises food and water needs. Severe exposure takes sustained neglect. Use the same local weather inputs that affect crops and machines while keeping player exposure separate from machinery wear. |
| Vitamins and diet | Use a **rolling 5–7 world-day** diet score across staples, protein-rich foods, and produce or forage. Preserve calories and food variety as distinct benefits. Aggregate it into a readable nutrition state. | A narrow diet slowly reduces recovery or work endurance. A diverse diet built from early forage and later farm foods restores it. Ordinary healthy living should cover it through food choices without a pill or daily checklist. |
| Salt | Track salt as a slower diet or exposure condition. Target **several days** of hard hot work or consistently poor diet before deficiency matters. At moderate activity, ordinary meals cover the requirement. | Salted provisions or varied meals restore the condition. Show a specific hint when it affects work. Preserve thirst as its own need. |

Show hunger and thirst in the regular HUD. Surface **air and temperature in context** during exposure. Put vitamins and salt in the nutrition details and show a warning when a trend matters. Present food, water and environmental warnings in stages. Avoid stacking several simultaneous penalties so sharply that the player loses the means to recover. Later storage, irrigation, water distribution and ventilation reduce chores. They preserve the usefulness of preparation and well-planned sites.

Test the first three nights on several seeds, including a late search for cover. Check an ordinary home day, a long hot mine shift, a winter trip, a smoky shelter, a ventilated and unventilated shaft, and a week on a narrow diet. Record how much real time the player spends on needs and what warning they see before serious consequences. Revisit the campaign pacing assumptions once these hazards and upkeep loops can be measured.

### Terrain-to-industry connections

Generate continental shape, uplifts and ridges, erosion, watersheds, climate and host geology together so a pass, river crossing, mine and harbor make sense on the same map. Give the starting continent enough viable resources to complete the campaign. Generate elevated freshwater and saline basins, mushroom and ice caves, large geodes, and localized lava lakes and underground pools. Depth broadens resource options after boring, hoists and rideable lifts. First required ores remain accessible with the earlier technology.

Use four fluid-extraction jobs with shared reservoir stock. Drain mines, pump native oil or brine, flood compatible oil fields with water, and use solution wells on compatible deposits. A downstream chemical works handles chemical production. Basalt and other volcanic rock can serve as local stone and aggregate, while obsidian is a brittle tool or decoration option. The glass line progresses from panes and vessels through heat-resistant and tube glass to optics and fiber.

A starting transport sequence is footpaths, handcarts and small boats, optional horses and draft wagons, minecarts and hoists, then powered rail, trucks and lifts. Gliders give high ground a scouting and light-cargo use. Cargo ships serve distant coasts. Mature dispatch moves bulk goods across routes and reports positions and failures to wall displays. Use the terrain proposal to choose which modes each location actually needs.

## Multiblocks, network simulation, and recovery

Use oriented footprints and clear ports for inputs, outputs, mechanical power, electrical, gases or liquids, and control as needed. Preview assembly validity and missing parts. Make backward compatibility a design goal: the hand-fed crusher can take a chute and a power retrofit. Runtime data belongs to the machine identity at its anchor. Component blocks always stay physical. On teardown, stop work, reconcile reserved inputs and outputs once, return parts and contents to the relevant blocks or world drops, and require drainage to preserve fluids. Keep this safe under repeated inputs and chunk-border changes.

Local detailed ticks and distant production advance the same authoritative state in disjoint time ranges. Distant simulation should advance to relevant events such as a fuel shortage, storage limit, shipment arrival, fault, or repair as needed to preserve throughput and inventories. Use average rates only within valid operating intervals. Start with bounded buffers and one delivery route before larger grids. Persist inventories, reservations, fractional carry for rate rounding, shipment ownership and ETAs, timestamps or simulation ticks, run state, and stop causes. Weather or a broken connection only affects the times and sites where it actually applies. For the first native implementation, advance jobs only while world time runs. A loaded save resumes from its saved simulation tick. Jobs outside loaded range still advance while the world runs. The browser prototype uses wall-clock time so its short demo is easy to replay.

Show local throughput and the immediate cause of idling. Make causes traceable upstream to the actual fault, and add trend history and remote alarms with instruments and computers. Test a black start after a stalled steam plant, recovery from a flooded mine, return to distant machinery with a full output bin, competing claims on one shipment, and fuel arriving after a shutdown. Preserve common workshop gear and allow seed and fuel reserves to help the player recover.

## Stage 14 milestone · self-replicating factory

**Start the home-world replication proof.** Place and activate one seed kit on suitable undeveloped land. The kit may carry an initial controller and local copy of the plans, startup energy, one bootstrap machine or construction rig, and finite starter parts. It starts disconnected from the player’s freight, power, fluids, and communications. The player supplies zero items, builds zero utility links, and approves zero further jobs after activation. The original data center can train and provision the first kit. The deployed lineage runs and reproduces independently of that data center.

**Close every required production loop.** The kit must automatically prospect, extract, process and transport real world inputs, assemble machines and tooling, build fuel or generation capacity, run power and communications links, and repair or replace the tools that do this work. Record an explicit bill of materials for the complete kit and a dependency graph for making its parts. For every consumed item and every required machine or tool, verify that a descendant can produce its own replacement, including controllers and chips, chemical inputs, lubricants, spares, generation and storage hardware, and construction equipment. A factory can spread across several sites and use the network it built. To count as a complete descendant, its new seed must bootstrap separately from its parent’s ongoing support. Compiled plans and controller software are copied to the newly manufactured hardware locally. Any compute hardware or training capacity required for ongoing operation must also be within the reproducible supply chain.

**Stage 14 proof.** The original player seed builds a functioning factory from the land. That factory manufactures all components of Seed 1 from world inputs, transports and deploys it at a separate viable site, and commissions it. Seed 1, isolated from external supplies and its parent’s stock and utilities, grows its own factory, manufactures Seed 2, and deploys it automatically. Stage 14 passes when Seed 2 starts commissioning using its prescribed finite bootstrap load. This qualifies the design for the interstellar mission. Record zero player interventions after the original start. Later generations use the same rules without a generation cap. Local depletion, terrain, and throughput can slow or redirect expansion. Generate viable regions beyond the current frontier and allow automatic prospecting and relocation. Validate generations through material provenance and save/reload tests, including a recoverable fault and unloaded chunks.

For implementation, use explicit survey, plan, reserve, supply, build, commission, operate, repair, and report states. Choose sites by resource access, terrain, and mass and energy budgets. Reserve stock and land to avoid double commitments. Allow optional pause, exclusion zones and priority changes. The data center uses surveyed terrain and telemetry to simulate candidate plans and train the controller. Keep training deterministic and inspectable so the game can replay a trial from a save. Use the same sensors, spares and dispatch that a player would use for recovery.

## Stage 15 finale · interstellar seed mission

The campaign builds toward sending a complete, self-sufficient industrial system in one ship's cargo. Stage 14 proves the seed can replicate on the home world. Stage 15 proves that the ship can deliver it and the seed can work in a different environment. The player chooses the destination and launches the mission. The shipped seed handles the factory startup.

### Required projects that can run in parallel

| Project | Build and supply | Output that advances the mission |
|---|---|---|
| Rare-earth supply and specialty materials | Prospect light and heavy rare-earth sources. Build an assay bench and a separation line for concentrates. Source niobium, high-purity silica, and a helium-rich gas supply. Make neodymium–praseodymium magnets with a dysprosium or terbium additive and yttrium-bearing optical stock. | Accept production lots for flight actuators, lab instruments, and the drive test stand. |
| Experimental physics | Build a precision vacuum stand, electromagnetic test fixtures, interferometry or equivalent measurement equipment, and calibrated sensors. Research materials, field control, and the fictional drive effect by running distinct experiments. | Produce reproducible measurements and a tested field model. Measurements constrain the drive design. The final gate is a measured, bounded prototype effect. |
| Quantum computing | Adapt the chip fab for superconducting qubit dies and niobium-bearing device and control components. Add a cryostat, recovered-helium refrigeration loop, room-temperature control electronics, signal harness, and instrument calibration. Demonstrate a repeatable logical operation before assigning research jobs. | Provide a quantum materials-simulation result used to qualify a candidate drive material. The player compares the prediction to a physical coupon test. |
| Advanced AI | Expand the classical data center and train the mission controller on surveyed terrain and simulated changes in gravity, weather, power, resource availability, and equipment faults. Test offline operation on a held-out destination scenario. | Issue a controller package that can choose a viable site, adapt the seed's startup order, recover from a missing input, and complete an independent commissioning run. The deployed seed can carry and execute the qualified package on local classical hardware. |

The physics and AI teams can begin with existing instruments and data while the refinery, quantum lab, and shipyard are built. The physics stand supplies measurements to the drive model. The quantum lab and materials test supply one qualified component. A later integrated drive test uses the model and component together. Planetary operating tests qualify the seed software in parallel. Hull construction and navigation preparation can proceed before the drive passes.

Classical computers run the ship and the seed. The quantum lab is one home-world research facility with a defined simulation job. The FTL effect and the importance of that simulated material to it are fictional rules of Bryce. Quantum computing, AI, or a generic research currency does not bypass the requirement to build and test working equipment.

### From launch preparation to victory

1. **Qualify the payload.** Complete the home-world replication proof, then have the autonomous network manufacture a fresh copy of the proven seed. Install the qualified mission controller and plans. Package its tools, startup power, and finite stock. Check the manifest and deployment hardware.
2. **Survey a destination.** Identify a planet in a different star system and choose a workable landing region. Check terrain, temperature, accessible raw materials, energy and water against the seed's requirements. Give the first mission a validated destination.
3. **Build and test the ship.** Make the hull, avionics, qualified FTL drive, electrical and thermal systems, cargo mount, and landing or release equipment. Run a bounded drive test and verify that the ship can navigate and carry the seed. Fusion stays an optional power route.
4. **Launch and jump.** Verify power, navigation, cargo, and the destination. The player can accompany the payload. For the first implementation, connect a launch and jump sequence to a separately seeded destination world. Persist mission and cargo state through the transition.
5. **Deploy and verify.** Deliver the seed intact. It surveys the landing region, starts local power, and uses that power to process an extracted local input into the first verified usable batch. Store the destination, seed identity, input provenance, output, and power source on the production event. That event grants victory once. A delivery, unpacking event, or batch from carried stock does not satisfy it. The seed can continue toward reproduction with the same operating rules used at home. The player can keep playing after victory.

The minimum campaign needs one playable extrasolar destination, one bounded voyage and one successful independent startup using actual local inventory. Simulate home and destination as separate persistent world identities under the same save. Preserve launch, in-flight, landing, delivery, and commissioning states. Verify these transitions across save and reload, including a blocked landing site and a mission retry.

The superconducting lab and magnet supply families use current technology as inspiration. [NIST on superconducting quantum processors](https://www.nist.gov/ctl/quantum-communications-division/scalable-quantum-computing-group) · [DOE on critical materials for magnets](https://www.energy.gov/sites/default/files/2023-07/doe-critical-material-assessment_07312023.pdf) · [USGS on helium and rare-earth commodities](https://pubs.usgs.gov/periodicals/mcs2026/mcs2026.pdf)

## Greenfield build order

Build in playable increments. The stage table above is the player's progression. This section orders development work. Each milestone has an integration gate that exercises the real app or the shared headless simulation.

| Order | Critical path | Parallel work after contracts exist | Finish when |
|---|---|---|---|
| **0 · Bootstrap** | Create the project, build targets, input and application skeleton, and versioned content and save contracts. Agree on world coordinates, stable IDs, simulation clock and commands. | Set up build checks and smoke runner. Create provisional textures, UI sketches, a pottery fixture and first validation seeds. | A fresh checkout builds the app and headless runner, opens a test scene, and reports its build and seed. |
| **1 · A small editable world** | Render voxel sections from a tiny fixture. Add streaming and remeshing, first-person movement, collision, block targeting, mining, placing, and pickup. Persist edited sections and player state. | Build the inventory and station UI against sample state. Produce an offline preview of deterministic terrain, rivers, and starter resource placement. Implement item transfers and save round-trip tests headlessly. | Walk the scene, mine a block, see the inventory change, place a block, leave the section, reload and see the same state. |
| **2 · A · Pottery slice** | Hook up the real inventory and generated valley. Implement the study table, one timed job framework, rack, kiln, water testing, journal entry, page copy, and a batch. | Worldgen tunes the spawn and bare resources. UI builds journal, inventory and station views. Simulation runs failure cases, conservation and chunk boundary tests. Art and audio provide cues for clay, heat and drying. | Start a fresh seed and complete the clay loop using normal controls. Fail one firing, test a successful pot, reuse a written method, and pass the save and inventory checks. |
| **3 · B · Survival and world** | Build a deterministic reachable start through the first nights. Add time, water, food, shelter, death and recovery, first crops and hens. Integrate one cold-weather scenario. | Expand terrain atlas, biomes, elevation, lakes, caves and deposit placement. Iterate on UI and canvas tools away from the main integration. Tune wildlife signs and starter travel independently. | Multiple seeds provide water, cover, food, fire, clay and ore clues. The player can establish a homestead, recover dropped items, and resume a job after loading. |
| **4 · C · Metallurgy and logistics** | Deliver bronze, rotary power, iron, steel, and precision parts. Connect machines to physical freight, supports and local water. Add one validated deep access path. | Build optional transport, regional surveys, powered drilling and logistics fixtures. Expand the distant simulation model and exercise it against recorded local events. | A mine and workshop produce useful parts through normal play. Freight and plant stock reconcile when the sites unload and reload. |
| **5 · D · Steam and electrical networks** | Build the boiler, engine, dynamo, motor and protected AC feeder. Integrate pipes, power, control signals, limits and failures across a real remote mine or pump station. | Develop power and freight inspectors, short and long route tests, and optional generation routes. Prototype a wall readout using instrument data. | Commission a remote site. Unload it, interrupt supply, recover, and reconcile the exact stocks, reservations and deliveries. |
| **6 · E · Electronics and construction** | Build sensors, a tube control circuit, computing, the chip chain, and a construction rig. Connect the controller to real machine commands, reservations, layouts and communications. | UI adds powered wall screens and overlays. Worldgen builds late survey and bore scenarios. Simulation runs a minimal closed-loop factory test on real simulated production rules. | A controller drives measured work and a chip-equipped rig builds a useful outpost with freight, utilities and materials accounted for. |
| **7 · F · Autonomous replication** | Add site selection, survey, reservation, supply, deployment, repair and reporting. Close the bill of materials for every seed component and required input. | Generate contrasting acceptance regions, test distant simulation and restarts, audit stock, and tune throughput and diagnostic displays. | Deploy one disconnected seed. It produces and deploys a complete daughter, which bootstraps by itself and produces and deploys the next seed. Verify zero required interventions, including across save and reload. |
| **8 · G · Interstellar delivery** | Build and qualify physics and quantum labs, specialty material production, the mission controller, and the FTL ship. Persist transit and seed delivery to a distinct world. | Develop the research stand, cryogenic and rare-earth production, and planetary simulation as separate workstreams. In parallel, worldgen prepares a viable destination and UI and art build navigation and a jump sequence. | Qualify the material, drive and controller through distinct tests. Launch with a factory-made seed, save and reload during transit, and win when the landed seed produces its first local batch autonomously. |
| **9 · Whole-game verification** | Run fresh campaigns, test opening nights and winter, time labor and freight, balance recipes, and profile surface and deep terrain with multiple sites active. | Final art and sound, accessibility, optional branches, and scenario tests for bad weather, broken links, failed deliveries and exhaustion of local resources. | Representative seeds complete the route with valid saves, readable failure states, and the unassisted home-world replication proof and the interstellar campaign victory. |

### Integration boundaries

- **Engine and world generation can run in parallel.** The engine can render a fixture through the agreed section interface while worldgen validates offline previews. Join them in milestone 2 for the first generated playable valley. Keep broad regional plans independent of the camera's draw distance.
- **UI and simulation can run in parallel.** Prototype with sample inventory, journal and station records. Replace sample data with real state at integration. Mouse and controller actions use the same commands as tests. UI never owns inventory or completes a job.
- **Art and audio can run in parallel with gameplay.** Use provisional content and stable asset keys. Set performance budgets for terrain meshing, lighting, sky and clouds when profiling representative scenes.
- **Autonomy can be explored early in a small headless scenario.** Once state, inventory and jobs are stable, try a complete minimal reproduce-and-restart loop with tiny fixtures. The full feature joins after network, machine, survey and construction interfaces are available.
- **Integrate through the main game path at every gate.** Keep few distinct contracts, test inventory conservation and saves at the point they become real, and let workers integrate vertically before building many alternate content paths. After milestone 2, give every major system a playable example before scaling its catalog.

## Voxel engine performance plan

Bryce has 4,096 addressable Y layers, deep excavations, long views, and machines that can operate far away. Budget **rendering, terrain residency, and simulation separately**. Looking away, going underground, or reducing draw distance must preserve the simulation rules for a working mine, factory, or train.

### Build these into the first playable world

| Technique | How to apply it in Bryce |
|---|---|
| Sparse section storage | Index the world by sections. Start with 32-block vertical sections and choose horizontal bounds after benchmarking edits and streaming. Encode uniform air or solid sections cheaply. Materialize detailed blocks when generation, queries, collision, or edits need them. Save edited sections and persistent site state separately from regenerable terrain and derived meshes. |
| Hidden-face removal and greedy meshing | Emit faces where the neighbor permits a visible interface. Merge adjacent faces with compatible material, texture repetition, direction, lighting and ambient occlusion. Use a simple face-culling mesher first so correctness can be tested against it. Keep opaque, cutout, and translucent geometry in appropriate render passes. |
| Section culling and batching | Frustum-cull section bounds before submission and skip empty meshes. Cull entities and repeated objects by suitable bounds. Batch terrain by material pass and share textures and buffers where useful. Apply stricter budgets to shadow passes and transparent water. |
| Worker-built meshes and streaming | Generate and mesh immutable section snapshots off the render thread. Take the needed border data from neighboring sections. When neighbors appear or a border changes, rebuild affected meshes. Coalesce edits and reject job results with stale revisions. Prioritize nearby collision and visible sections, and cap upload work and in-flight jobs. |
| Local invalidation | Change one block or machine and dirty its section and only affected neighbors. Rebuild the affected mesh, lighting cells, or collision region. Keep the old valid render mesh until its replacement is ready where possible. Avoid rebuilding an entire vertical column for a local mining edit. |

The simple path needs a predictable frame cost before adding GPU-driven rendering. Add camera-relative render coordinates as needed for long distances while keeping authoritative world coordinates and save keys stable.

### Add only after the basic path is measured

| Technique | Use and failure case |
|---|---|
| Long-distance terrain LOD | Keep full voxel meshes close to the player. Use coarser terrain meshes farther out, with a very distant heightfield or simplified landform mesh if appropriate. Preserve major ridge silhouettes, Y 0 coastlines, high lakes, and landmark volcanoes. Keep full voxel cave mouths and editable foreground terrain where players can see or interact with them. A far mesh is a visual cache derived from authoritative terrain and relevant edits. |
| LOD transitions and updates | Use a shared border profile, explicit stitching or visually acceptable skirts to close cracks. Use hysteresis when crossing a distance threshold so sections do not oscillate. Update affected far tiles asynchronously after large quarries, dam changes, or major construction. Keep the horizon stable when the player changes speed, enters a lift, or changes elevation. |
| Conservative occlusion | Start with cheap section frustum culling. If profiles show many sections behind ridges or rock walls, add conservative cave visibility through known open faces or a GPU depth-pyramid pass after identifying useful occluders. Treat unknown or changed visibility as visible. Invalidate cached results after fast camera moves, digging a new opening, or world transitions. Test entrances, thin walls, and elevators. |
| GPU-driven submission | Group terrain draws and reusable objects. When render-thread submission dominates in measured scenes, try GPU visibility, indirect draws, or indirect-count buffers for the opaque or cutout path. Keep the simple submission path as a correctness reference while testing. |
| Adaptive surface detail | Instance repeated props and use simpler distant vegetation and machine geometry. Put animation, cosmetics, shadows and particles on distance or screen-size budgets. Use fog or atmosphere to soften the far transition. Track high-water or underwater passes independently from the rest of the scene. |
| Local lighting and fluids | Give lighting and fluid updates explicit work queues. Refresh the neighborhood changed by a new opening, torch, or fluid move. Activate fine fluid steps where the rules need them. Large lakes and deep reservoirs should keep persistent aggregate stock and structural connectivity independently of the rendered surface. |
| Resident data and distant simulation | Configure collision, block detail, mesh detail and distant work separately. Store distant jobs as exact state with scheduled events and bounded catch-up. Compare results against loaded runs for fuel shortages, queue limits, water changes, shipments, wear and machine faults. Base rendering and simulation residency on their own needs. |

### Measure at each milestone

- **Milestones 0–2.** Add timings and queue counts before the first editable valley. Test mining and placing at section boundaries and time camera movement through newly streamed terrain. Compare the simple and merged meshes for exposed faces, texture repetition, transparent boundaries, and light seams.
- **Milestones 3–4.** Profile a broad summit view, a descent into a deep mine, and repeated edits in a busy quarry. Choose section size, worker budgets, culling scope and far-terrain detail from those traces. Test elevated lakes and draw-distance changes for seams.
- **Milestones 5–9.** Profile a working multi-site industrial save while traveling by rail and lift, and load and unload a remote factory repeatedly. Track simulation cost and frame cost independently. Test the ship transition and factory commissioning with caches cold.
- **Report tail latency and resource use.** Record CPU and GPU frame times including p95 and p99, peak resident memory, queue depth, generated and remeshed sections, uploaded bytes and draw counts. Add before-and-after scenes and settings to each optimization result. Establish target hardware, render distance and iteration budgets from a playable baseline.

[0 FPS on voxel meshing](https://0fps.net/2012/06/30/meshing-in-a-minecraft-game/) · [Voxel Tools performance documentation](https://voxel-tools.readthedocs.io/en/latest/performance/) · [Distant Horizons terrain LOD](https://gitlab.com/distant-horizons-team/distant-horizons) · [Khronos Vulkan indirect rendering sample](https://docs.vulkan.org/samples/latest/samples/performance/multi_draw_indirect/README.html)

## Decisions to validate in playable builds

The handoff is ready to start milestone 0 and the pottery slice. Resolve detailed content and balance as the matching increments become playable. The items below identify open engineering and design work and the evidence that should settle it.

| When | Main risk | Check that resolves it |
|---|---|---|
| First playable build | Greenfield stack and controls. The browser prototype covers pottery interactions, and the desktop engine, input feel, rendering, and save path still need verification. | A fresh checkout builds and launches. A player completes the real pottery loop without debug commands. A failed firing, full inventory, unload, and reload preserve the actual ingredients and products. |
| First homestead and winter | The older pacing model placed the first built shelter on day 2 and the first bedroll rest on day 10. That opening misses the first-night cover and second- or third-night sleep targets. | Play through the first nights across several starter seeds. Time water, first cover and first protected sleep. Tune the starting distance, useful natural cover, and starter craft effort. Track normal survival actions and winter work alongside industrial progress. |
| First end-to-end industry chain | The appendices list resources and capabilities. Exact recipe quantities, rates, tools, consumables, and dependencies are still design work for many machines. That can hide circular requirements or untenable freight. | For each stage, build one complete route from a reachable raw source to a useful output. Record the required tools, parts, inputs, power, rates, and salvage. Keep the recipe data checked for a viable bootstrap and test interruptions with finite stock. |
| Remote networks and autonomous seed | The proposed simulation must preserve finite stocks and work across multiple sites. A fast forward simulation with averaged rates can accidentally create stock or skip job failures. | Run the same measured site both locally and unloaded. Check consumed raw material, delivered stock, energy, state and failure events. Prove the two home-world generations in a small reproducible acceptance world before scaling the content or region count. |
| Interstellar finale | The exact ship bill of materials, final lab challenges and playable destination behavior need a prototype. The earlier duration estimate ends after terrestrial replication. | Make one small drive research fixture and one landing region that exercises actual geology and utilities. Run the payload through launch, jump, reload and landing. Award victory only on the independently produced local batch and then observe that the seed can continue advancing. |
| Before release | Target hardware, graphics budgets, broader wildlife behavior, vehicle feel and the campaign duration all need iteration. | Profile a starter valley and mature multi-site save on named hardware. Run longer campaigns on several seeds and update the estimate from measured play rather than locking the old allowance. |

## Art direction

Bryce uses low-resolution pixel graphics. Start with simple in-engine 16×16 terrain textures and readable inventory icons. The first native increment can reuse the existing procedural texture and UI paths with provisional graphics. Keep texture choices separate from block IDs and keep visual sampling appropriate for pixel art. The style exploration packs are drafts. The owner has yet to choose a final palette, tile set, or interface treatment.

## Detailed reference appendices

These appendices preserve the resource and ecology planning. Stage requirements and the increment sequence above govern implementation. Early ruins may show elementary methods. A later note or survey can help locate raw materials. Late recipes and equipment come from the player’s own experiments and infrastructure.


---

# Bryce raw materials ledger

This is the material roster for the 15-stage industrial campaign, from the first shelter to interstellar seed deployment. Production uses real materials and identifiable industrial processes. Grid-scale fusion, autonomous industrial expansion, and a fictional FTL drive are the late speculative projects. The tables show when players first **need** a source. Players can discover and map a deposit earlier. Previously introduced resources remain available at later stages.

A **raw source** is something harvested, quarried, mined, pumped, or drawn from the environment. Each stage also lists processed forms that explain why the raw inputs are there. Steel, charcoal, wafers, diesel, and LNG enter the game through production. The **main route** supports a modest workshop that ultimately makes a factory able to reproduce its own power, logistics, tooling, parts, electronics, and seed equipment. Optional branches need their own inputs when selected.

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

## 9–15 · From a local circuit to interstellar industry

| Stage | New raw sources on the main route | What earlier sources still do | New raw sources for branches |
|---|---|---|---|
| **9. Local DC** | Graphite ore and a suitable electrical clay or mica source. The starter circuit can use **kaolin porcelain or mica** for terminal and support insulation. | Draw copper wire through steel dies, wind it around iron cores, and use carbon brushes. Fiber and plant-derived varnish insulate windings. The steam engine drives the first dynamo. | Lead ore and sulfur support lead-acid batteries. Water and wind sites can drive separate generators. Zinc can supply protective coatings. |
| **10. AC and Electrical Control** | No new mandatory metal. | Soft iron or laminated electrical steel and copper make the alternator and transformers. Ceramic or mica supports insulate buswork. Paper and varnish insulate windings. Copper-alloy contacts, tin-based solder, and resin flux support the first relays. | Silver ore for high-cycle contacts. Crude petroleum for diesel and refinery feedstocks. Natural gas for gas turbines. Farm waste and oilseed support biogas and biodiesel. |
| **11. Electronics** | Nickel-bearing ore, tungsten ore, and clean silica for seal-compatible tube glass. Make mica obtainable by this stage if players used porcelain at stage 9. | Nickel–iron feedthroughs, tungsten filaments, copper wire, mica supports, carbon resistors, foil capacitors, and clean glass feed the tube bench. A precision-built vacuum pump precedes the first tube. | Borate minerals for specialty glass. Barium mineral feedstock for an improved cathode branch if modeled. Gold ore for plated connectors. Petroleum or plant-derived resin supports molded electrical parts. |
| **12. Computing** | No new mandatory deposit. | Tube racks use the existing metals, glass, and insulation. Refined iron oxide supplies magnetic coating for drum memory. Copper coils, steel, and iron magnets support a flip-dot display. Plant fiber becomes program tape. | A CRT variant adds display glass, phosphor materials, and more vacuum work. Ferrite core memory can draw from iron oxide and the zinc or manganese branches. |
| **13. Chips and Automated Construction** | High-purity quartz, borate minerals, phosphate rock, bauxite, a fluoride feedstock such as fluorspar or a cryolite source, and salt or brine plus sulfur for the shared chemical works. Secure a source of water for purification. | Quartz and carbon feed silicon production. Borates and phosphates feed dopant production. Bauxite and the aluminum electrolyte chain supply metallization for Bryce’s first planar chips. Existing copper, tin, ceramics, carbon, resins, and abrasives make packages, boards, masks, optics, and finishing supplies. Steel and cables build the gantry. | Gold bonding wire, petroleum-derived package resins, stronger tooling, and silicon photovoltaic cells. PV shares the silicon works and uses its own cell and module assembly branch. |
| **14. Self-Replicating Industry** | No universal new deposit. Each seed must reach a set of deposits and renewable or replaceable energy sources sufficient to recreate its bill of materials. Its own network must source any required water and cooling. | The initial data center consumes chips, memory, copper, steel, glass, circuit boards, cooling equipment, and power. The deployed factory makes its own bulk construction stock, precision parts, electronics, chemicals, tools, and spares from world resources. Survey logs and field trials support the initial training. | Lithium brine or ore, rare-earth ore for neodymium, titanium ore, indium-bearing concentrate, cobalt-bearing ore, uranium ore, magnesium minerals or brine, and industrial diamond feed distinct branches below. |
| **15. Interstellar Seed Mission** | A light rare-earth concentrate for neodymium and praseodymium, a heavy rare-earth or yttrium-bearing concentrate for yttrium and a high-temperature magnet additive, helium-bearing gas, and niobium feedstock. Scale existing silica, aluminum, copper, steel, ceramics, chemicals, and chip supply. | Separate rare-earth streams, make qualified magnets and optical stock, recover working helium, fabricate qubit and control hardware, and produce instrumentation, the drive test stand, ship systems, and a complete seed. Use dysprosium or terbium for the selected magnet grade. | Erbium for enhanced fiber links, lanthanum and cerium for specialty glass or polishing, titanium for optional ship designs, and fusion as an alternative power source. |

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
- **The seed and its descendants.** A factory can organize extraction and processing across several regions linked by freight and utilities it builds itself. Every required material stream, including packaged controllers and specialty chemicals, must come from its own raw-resource supply chain. Generate reachable alternatives or multiple prospects for materials needed to repeat the cycle. A descendant must be able to start on its finite kit and reproduce without its parent’s ongoing supply.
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
| **Bastnäsite-bearing rare-earth ore** | A distinct carbonate-rich intrusive district. | Unusual mapped bedrock and a survey assay. | Neodymium and praseodymium for compact drives and the later flight and research line. | Stage 13–14 branch, Stage 15 core supply with a monazite alternative. |
| **Monazite concentrate** | Suitable heavy-mineral sands or selected hard-rock sources. | Test an isolated heavy concentrate. | Alternative light rare-earth feed. | Stage 15 core alternative. |
| **Xenotime or rare-earth-rich weathered clay** | Selected heavy-mineral sand or strongly weathered deposits. | Assay for yttrium and heavy rare-earth content. | Yttrium and a dysprosium or terbium stream, with optional erbium recovery. | Stage 15 core feed. |
| **Ilmenite and rutile** | Heavy mineral placers on coastal or ancient shorelines, with a bedrock alternative. | Dark heavy sand layers in exposed banks. A concentrate test identifies titanium minerals. | Titanium feedstock for specialized parts. | Branch, stage 14. |
| **Indium-bearing sphalerite** | Selected zinc deposits. | Listed on an assay as a secondary recovery credit. | Indium for transparent coatings on thin displays. | Byproduct, stage 14. |
| **Niobium-bearing pyrochlore** | Some carbonatite districts, potentially near the rare-earth option. | An assay identifies a niobium-rich zone. | High-field magnet materials for optional fusion, and components for the Stage 15 quantum equipment. | Stage 14 branch, Stage 15 core supply. |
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
| **Helium-bearing gas** | A trace credit in selected sealed gas fields. | Assay a gas sample and separate its useful streams. | Helium for the Stage 15 cryogenic loop. |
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

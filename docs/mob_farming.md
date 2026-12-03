# Farming every creature

**Rule (owner, 2026-12-03):** every creature must be farmable somehow. The player can always build the conditions where it spawns, and then it will spawn (or settle) there. No creature may depend on a condition the player cannot recreate.

## What this means for the game

- **Spawns come from conditions, not places.** A creature's spawn check reads things the player can change: ground cover, plants, water type and depth, light, enclosure, temperature, depth below ground, and nearby blocks such as nests, dung, rotting wood or flowers. Biome and climate only set the default conditions.
- **A built habitat counts like a natural one.** If a fenced paddock of grass in a warm dry place matches what a zebra needs, zebras can arrive there. The same goes for a dug cave room with mycelium and glowcaps, which counts as a fungal cave.
- **Seeding.** Where a creature would never reach a built habitat on its own (an island, an underground room), the player can start it with something caught: a live capture, eggs, larvae, spawn, a queen, or a breeding pair. After that the habitat keeps it going.
- **Climate can be built too, later on.** Heated or cooled rooms, greenhouses, salt-water tanks and lit or dark rooms let the player farm creatures from other climates. Early on, the player farms what fits the local climate.
- **Each farm yields its creature's own drop.** The signature drops (v62) give each farm a reason to exist: castoreum from a beaver pond, royal jelly from hives, carmine from cactus with cochineal, silk from silkworm moths on mulberry, ink from an octopus tank.
- **Limits.** A farm has a carrying capacity from its size and food, so it cannot be packed endlessly. Overcrowding, the wrong food or disturbance lowers spawns.
- **Danger stays.** Farming a hostile creature (giant ants, cave spiders, ember wyrms) means keeping something dangerous: it needs walls, light control or a lure pit.

## How to farm each kind of creature

- **quad:** Fence a paddock of the right ground cover; grazers need open grass, browsers need shrubs or saplings, burrowers need loose soil to dig.
- **hop:** Fenced open scrub or grass.
- **primate:** Planted canopy trees in the right climate, with fruit or leaves.
- **bird:** Open ground with grass or shrubs and somewhere to nest; a coop for ground birds.
- **wader:** Shallow water with reeds or mud margins.
- **soar:** High perches (cliffs, tall dead trees) over open hunting ground.
- **bat:** A dark roofed space, at least 3 blocks high, near open air.
- **lizard:** Warm, dry, sunny rock or sand with crevices.
- **snake:** Warm cover: rocks, logs or tall grass.
- **croc:** Warm still water with a muddy bank.
- **turtle:** Water with a sandy bank to lay on.
- **frog:** Fresh shallow water with plants, kept damp.
- **fish:** A pond or tank of the right water (fresh, salt or brackish) and depth, with plants or reef.
- **shark:** Deep, wide salt water, stocked with fish.
- **ray:** Salt water over sand.
- **eel:** Water with rock crevices.
- **octopus:** Salt water with rocks or shells to den in.
- **jelly:** Open salt water, warm or temperate.
- **dolphin:** Large connected water, stocked with fish.
- **whale:** Ocean only: open deep sea within reach of krill or fish.
- **seal:** Cold salt water with an ice or rock haul-out.
- **crab:** Wet sand, rock pools or cave water.
- **slug:** Damp, shaded ground with plants or fungus.
- **bug:** The right plants and ground in the right climate; many come to rotting wood, dung or flowers.
- **moth:** Flowers or host plants, and for night fliers a light source.

## Every creature and the conditions to build

Generated from src/mob_data.h (v62). Surface animals list their main biomes, and the farm recreates that ground and climate. Underground creatures list their depth below the surface and cave type. Surface insects list their climate (T temperature, M moisture, 0 to 1).

| Creature | Kind | Spawns in | Farm by building |
|---|---|---|---|
| moose | quad, browse | reactor valley, boreal floodplain, thermokarst, taiga (+12 more) | A fenced paddock with shrubs, saplings or young trees. |
| elk | quad, graze | temperate rainforest, tallgrass prairie, subalpine meadow, oak savanna (+10 more) | A fenced paddock of open grass in its climate. |
| red deer | quad, graze | volcanic highland, temperate highland forest, moorland, mixed forest (+5 more) | A fenced paddock of open grass in its climate. |
| roe deer | quad, browse | reactor valley, meadow, forest, drumlin field (+4 more) | A fenced paddock with shrubs, saplings or young trees. |
| white-tailed deer | quad, browse | temperate rainforest, warm forest, spruce fir, pine savanna (+7 more) | A fenced paddock with shrubs, saplings or young trees. |
| deer | quad, browse | wild orchard, wet meadow, warm floodplain, tropical highland (+19 more) | A fenced paddock with shrubs, saplings or young trees. |
| mule deer | quad, browse | subalpine meadow, sagebrush, red rock, mesa country (+5 more) | A fenced paddock with shrubs, saplings or young trees. |
| muntjac | quad, browse | monsoon forest, subtropical evergreen, larch taiga, bamboo highland (+2 more) | A fenced paddock with shrubs, saplings or young trees. |
| reindeer | quad, graze | wet tundra, tundra steppe, tundra, pingo field (+7 more) | A fenced paddock of open grass in its climate. |
| musk ox | quad, graze | tundra steppe | A fenced paddock of open grass in its climate. |
| bison | quad, graze | tallgrass prairie, terraced hills, shortgrass prairie, oak savanna (+6 more) | A fenced paddock of open grass in its climate. |
| cattle | quad, graze | machair, highland, hedgerow, floating rocks (+3 more) | A fenced paddock of open grass in its climate. |
| sheep | quad, graze | olive hills, chalk downs, wadi, volcanic highland (+22 more) | A fenced paddock of open grass in its climate. |
| mountain goat | quad, graze | olive hills, volcanic highland, snowy peaks, snowfield (+13 more) | A fenced paddock of open grass in its climate. |
| pronghorn | quad, graze | sagebrush, tallgrass prairie, shortgrass prairie, petrified forest (+5 more) | A fenced paddock of open grass in its climate. |
| saiga | quad, graze | tree savanna, warm steppe, wadi, tundra steppe (+14 more) | A fenced paddock of open grass in its climate. |
| wildebeest | quad, graze | savanna | A fenced paddock of open grass in its climate. |
| zebra | quad, graze | tree savanna, savanna, baobab savanna | A fenced paddock of open grass in its climate. |
| wild horse | quad, graze | seagrass meadow, reactor valley, warm steppe, tundra steppe (+9 more) | A fenced paddock of open grass in its climate. |
| camel | quad, graze | white sands, oasis, cold dunes, cold desert (+2 more) | A fenced paddock of open grass in its climate. |
| giraffe | quad, browse | tree savanna, thornbush, savanna, baobab savanna | A fenced paddock with shrubs, saplings or young trees. |
| elephant | quad, browse | tree savanna, baobab savanna, thornbush, savanna (+2 more) | A fenced paddock with shrubs, saplings or young trees. |
| mammoth | quad, graze | tundra steppe, tar pit plain | A fenced paddock of open grass in its climate. |
| woolly rhinoceros | quad, graze | tundra steppe | A fenced paddock of open grass in its climate. |
| tapir | quad, browse | tropical rainforest, paramo (night) | A fenced paddock with shrubs, saplings or young trees. |
| llama | quad, graze | not placed yet (needs a habitat) | A fenced paddock of open grass in its climate. |
| capybara | quad, graze | flooded grassland, warm floodplain, tropical grassland, subtropical grassland (+1 more) | A fenced paddock of open grass in its climate. |
| wild boar | quad, graze | tree savanna, reactor valley, wild vines, tropical dry forest (+11 more) | A fenced paddock of open grass in its climate. |
| rabbit | quad, small | warm heath, meadow, chalk downs, wild vines (+22 more) | Ground cover (tall grass, shrubs, logs) to hide in. |
| hare | quad, small | tropical highland, tundra, taiga, sunflower plains (+32 more) | Ground cover (tall grass, shrubs, logs) to hide in. |
| squirrel | quad, climb | warm forest, temperate highland forest, taiga, spruce fir (+15 more) | Trees or rock to climb, with cover. |
| ground squirrel | quad, burrow | warm steppe, volcanic highland, tundra steppe, tar pit plain (+33 more) | Loose soil or a bank it can dig into, with plants nearby. |
| pika | quad, burrow | subalpine meadow, shattered summit, scree alpine, rock glacier (+5 more) | Loose soil or a bank it can dig into, with plants nearby. |
| lemming | quad, small | wet meadow, tropical highland, desert, white sands (+24 more) (night) | Ground cover (tall grass, shrubs, logs) to hide in. |
| beaver | quad, small | warm floodplain, thermokarst, temperate swamp, taiga (+9 more) (water) | Ground cover (tall grass, shrubs, logs) to hide in. |
| muskrat | quad, small | thermokarst, reed bed, marsh, fen (+2 more) (water) | Ground cover (tall grass, shrubs, logs) to hide in. |
| otter | quad, swim | jungle river, flooded forest, waterfall gorge, tropical swamp (+15 more) (water) | A pond or river bank with plants. |
| badger | quad, small | wild orchard, tallgrass prairie, sagebrush, oak savanna (+5 more) (night) | Ground cover (tall grass, shrubs, logs) to hide in. |
| hedgehog | quad, small | wild orchard, hedgerow, hamada (night) | Ground cover (tall grass, shrubs, logs) to hide in. |
| porcupine | quad, small | maple forest, karst jungle, boreal karst (night) | Ground cover (tall grass, shrubs, logs) to hide in. |
| armadillo | quad, small | tropical dry forest, warm forest, tropical grassland, termite plains (+2 more) (night) | Ground cover (tall grass, shrubs, logs) to hide in. |
| raccoon | quad, small | tropical dry forest, warm forest, temperate swamp, subtropical evergreen (+12 more) (night) | Ground cover (tall grass, shrubs, logs) to hide in. |
| marten | quad, small | temperate swamp, temperate highland forest, spruce fir, shattered summit (+8 more) | Ground cover (tall grass, shrubs, logs) to hide in. |
| skunk | quad, small | not placed yet (needs a habitat) (night) | Ground cover (tall grass, shrubs, logs) to hide in. |
| aardvark | quad, small | tropical grassland, termite plains, subtropical grassland (night) | Ground cover (tall grass, shrubs, logs) to hide in. |
| kangaroo | hop, graze | semi desert, red desert, playa, cactus desert | Fenced open scrub or grass. |
| meerkat | quad, burrow | savanna, termite plains | Loose soil or a bank it can dig into, with plants nearby. |
| hyrax | quad, burrow | wadi, volcanic highland | Loose soil or a bank it can dig into, with plants nearby. |
| tree shrew | quad, climb | tree savanna, kerangas, hedgerow, coppice wood (+1 more) (night) | Trees or rock to climb, with cover. |
| monkey | primate, climb | monsoon forest, karst jungle, tropical highland, lowland jungle (+13 more) | Planted canopy trees in the right climate, with fruit or leaves. |
| golden monkey | primate, climb | bamboo highland | Planted canopy trees in the right climate, with fruit or leaves. |
| proboscis monkey | primate, climb | tropical swamp, mangrove | Planted canopy trees in the right climate, with fruit or leaves. |
| sloth | primate, climb | tropical rainforest, flooded forest | Planted canopy trees in the right climate, with fruit or leaves. |
| giant ground sloth | quad, browse | tar pit plain | A fenced paddock with shrubs, saplings or young trees. |
| wolf | quad, hunt | tundra steppe, tundra, tropical grassland, tar pit plain (+15 more) | A large enclosure stocked with its prey. |
| coyote | quad, hunt | white sands, tropical grassland, tar pit plain, tallgrass prairie (+21 more) (night) | A large enclosure stocked with its prey. |
| fox | quad, hunt | desert, yardang field, wild vines, wild orchard (+27 more) (night) | A large enclosure stocked with its prey. |
| arctic fox | quad, hunt | frozen bog, wet tundra, tundra, polar coast (+4 more) | A large enclosure stocked with its prey. |
| bear | quad, hunt | wild orchard, snowy taiga, old forest, giant tree grove (+2 more) | A large enclosure stocked with its prey. |
| brown bear | quad, hunt | taiga, shrub tundra, permafrost forest, larch taiga (+4 more) | A large enclosure stocked with its prey. |
| black bear | quad, hunt | warm forest, temperate rainforest, subalpine meadow, spruce fir (+7 more) | A large enclosure stocked with its prey. |
| polar bear | quad, hunt | polar coast, ice spikes, frozen sea | A large enclosure stocked with its prey. |
| panda | quad, browse | bamboo highland | A fenced paddock with shrubs, saplings or young trees. |
| red panda | quad, climb | bamboo forest | Trees or rock to climb, with cover. |
| lynx | quad, hunt | tropical dry forest, temperate highland forest, taiga, snowy taiga (+9 more) (night) | A large enclosure stocked with its prey. |
| cougar | quad, hunt | temperate rainforest, oak pine highlands, foothills, chaparral (night) | A large enclosure stocked with its prey. |
| wolverine | quad, hunt | snowy taiga, old taiga | A large enclosure stocked with its prey. |
| snow leopard | quad, hunt | cold desert, snowy peaks, cold dunes | A large enclosure stocked with its prey. |
| leopard | quad, hunt | ice shelf, tree savanna, monsoon forest (night) | A large enclosure stocked with its prey. |
| jaguar | quad, hunt | tropical dry forest, tropical rainforest, mangrove delta, jungle river (+2 more) (night) | A large enclosure stocked with its prey. |
| tiger | quad, hunt | coastal dunes, tropical rainforest, monsoon forest, mangrove delta | A large enclosure stocked with its prey. |
| lion | quad, hunt | thornbush, oak pine highlands, foothills, chaparral (+3 more) | A large enclosure stocked with its prey. |
| cheetah | quad, hunt | savanna | A large enclosure stocked with its prey. |
| hyena | quad, scav | termite plains, skeleton coast, savanna, fog desert (night) | An enclosure with carcasses or scraps left out. |
| saber-toothed cat | quad, hunt | tar pit plain | A large enclosure stocked with its prey. |
| grouse | bird, flock | sagebrush, olive hills, heath, warm heath (+47 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| white ptarmigan | bird, flock | snowy taiga, shrub tundra, krummholz, frost heave (+1 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| golden pheasant | bird, flock | subtropical evergreen, bamboo forest | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| peacock | bird, flock | monsoon forest | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| turkey | bird, flock | warm forest, pine savanna, oak savanna, oak pine highlands (+1 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| chicken | bird, flock | oak savanna, meadow, forest, flower meadow (+1 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| duck | bird, swim | terraced hills, muskeg, flooded grassland, temperate swamp (+14 more) (water) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| goose | bird, flock | flooded grassland, wet tundra, tundra, termite plains (+6 more) (water) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| swan | bird, swim | tundra, pingo field (water) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| penguin | bird, flock | iceberg sea (water) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| emperor penguin | bird, flock | ice shelf (water) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| ostrich | bird, graze | karst jungle, cool heath, warm forest, tropical grassland (+17 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| bustard | bird, flock | sagebrush, reg, warm steppe, tropical grassland (+3 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| roadrunner | bird, flock | white sands, semi desert, chaparral, cactus desert | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| lyrebird | bird, flock | fern gully | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| hoatzin | bird, flock | flooded forest | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| heron | wader, flock | tropical swamp, terraced hills, salt lake, lagoon coast (+46 more) (water) | Shallow water with reeds or mud margins. |
| flamingo | wader, flock | salt lake, lagoon coast, salt flat, crystal flats (water) | Shallow water with reeds or mud margins. |
| white stork | wader, flock | sunflower plains, cypress swamp, cork oak, reactor valley | Shallow water with reeds or mud margins. |
| eagle | soar, soar | warm steppe, volcanic highland, tundra steppe, tropical highland (+24 more) | High perches (cliffs, tall dead trees) over open hunting ground. |
| vulture | soar, soar | warm steppe, tar pit plain, savanna, desert badlands (+4 more) | High perches (cliffs, tall dead trees) over open hunting ground. |
| hawk | soar, soar | limestone pavement, wet meadow, warm ocean, tropical grassland (+29 more) | High perches (cliffs, tall dead trees) over open hunting ground. |
| owl | soar, soar | temperate swamp, warm forest, temperate rainforest, taiga (+20 more) (night) | High perches (cliffs, tall dead trees) over open hunting ground. |
| snowy owl | soar, soar | tundra, pingo field, ice spikes, frost heave | High perches (cliffs, tall dead trees) over open hunting ground. |
| raven | soar, soar | limestone pavement, white sands, wadi, volcanic highland (+60 more) | High perches (cliffs, tall dead trees) over open hunting ground. |
| seabird | soar, soar | warm coast, temperate cliffs, sea stack coast, lagoon coast (+28 more) (water) | High perches (cliffs, tall dead trees) over open hunting ground. |
| puffin | bird, flock | temperate cliffs, sea stack coast, polar coast, cold ocean (+2 more) (water) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| songbird | bird, fly | waterfall gorge, temperate swamp, sunflower plains, kerangas (+96 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| woodpecker | bird, fly | warm forest, taiga, pine savanna, old taiga (+12 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| kingfisher | bird, fly | warm floodplain, waterfall gorge, termite plains, river floodplain (+6 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| hummingbird | bird, fly | tepui, subalpine meadow, paramo, oak pine highlands | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| parrot | bird, fly | volcanic jungle, tropical dry forest, spice forest, red desert (+5 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| toucan | bird, fly | monsoon forest, karst jungle, volcanic jungle, thornbush (+9 more) | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| bird of paradise | bird, fly | spice forest | Open ground with grass or shrubs and somewhere to nest; a coop for ground birds. |
| bat | bat, fly | karst jungle, cenote jungle, volcanic jungle, tropical dry forest (+12 more) (night) | A dark roofed space, at least 3 blocks high, near open air. |
| lizard | lizard, small | palm grove, olive hills, mediterranean, karst jungle (+50 more) | Warm, dry, sunny rock or sand with crevices. |
| iguana | lizard, small | tropical dry forest, cenote jungle | Warm, dry, sunny rock or sand with crevices. |
| monitor lizard | lizard, hunt | tropical swamp, termite plains, red desert, mangrove delta (+2 more) | Warm, dry, sunny rock or sand with crevices. |
| gila monster | lizard, small | cactus desert | Warm, dry, sunny rock or sand with crevices. |
| tortoise | turtle, small | mediterranean, pine savanna, warm steppe, semi desert (+3 more) | Water with a sandy bank to lay on. |
| turtle | turtle, swim | warm floodplain, temperate swamp, marsh, flooded grassland (+11 more) (water) | Water with a sandy bank to lay on. |
| sea turtle | turtle, swim | tropical lagoon, warm ocean, volcanic island, shallow sea (+6 more) (water) | Water with a sandy bank to lay on. |
| snake | snake, small | wet meadow, tropical swamp, warm heath, heath (+43 more) | Warm cover: rocks, logs or tall grass. |
| anaconda | snake, hunt | jungle river, flooded grassland, flooded forest (water) | Warm cover: rocks, logs or tall grass. |
| crocodile | croc, hunt | flooded grassland, jungle river, tropical swamp, mangrove delta (+1 more) (water) | Warm still water with a muddy bank. |
| alligator | croc, hunt | flooded grassland, jungle river, flooded forest, cypress swamp (+3 more) (water) | Warm still water with a muddy bank. |
| frog | frog, hop | wet meadow, tropical swamp, terraced hills, temperate swamp (+32 more) | Fresh shallow water with plants, kept damp. |
| poison dart frog | frog, hop | lowland jungle, tropical rainforest | Fresh shallow water with plants, kept damp. |
| salamander | lizard, small | temperate swamp, temperate rainforest, spruce fir, sinkhole forest (+6 more) | Warm, dry, sunny rock or sand with crevices. |
| giant salamander | lizard, small | subtropical evergreen (water) | Warm, dry, sunny rock or sand with crevices. |
| fish | fish, school | tropical swamp, salt lake, reactor valley, mangrove delta (+55 more) (water) | A pond or tank of the right water (fresh, salt or brackish) and depth, with plants or reef. |
| reef fish | fish, school | warm reef, warm ocean, coral reef, coral atoll (+5 more) (water) | A pond or tank of the right water (fresh, salt or brackish) and depth, with plants or reef. |
| clownfish | fish, school | coral reef, warm ocean, warm reef (water) | A pond or tank of the right water (fresh, salt or brackish) and depth, with plants or reef. |
| piranha | fish, school | jungle river, flooded forest, flooded grassland (water) | A pond or tank of the right water (fresh, salt or brackish) and depth, with plants or reef. |
| arapaima | fish, swim | jungle river, flooded forest (water) | A pond or tank of the right water (fresh, salt or brackish) and depth, with plants or reef. |
| tuna | fish, school | seamount, coral reef, blue hole sea (water) | A pond or tank of the right water (fresh, salt or brackish) and depth, with plants or reef. |
| shark | shark, hunt | coral atoll, tropical lagoon, warm ocean, shallow sea (+7 more) (water) | Deep, wide salt water, stocked with fish. |
| great shark | shark, hunt | whale fall grounds, submarine canyon, seamount, blue hole sea (water) | Deep, wide salt water, stocked with fish. |
| tiger shark | shark, hunt | warm ocean, coral reef, warm reef, coral atoll, tropical lagoon (water) | Deep, wide salt water, stocked with fish. |
| bull shark | shark, hunt | jungle river, mangrove, mangrove delta, estuary flats, warm ocean (water) | Deep salt or brackish water joined to a river, stocked with fish. |
| hammerhead | shark, hunt | seamount (water) | Deep, wide salt water, stocked with fish. |
| mako | shark, hunt | warm ocean, cold ocean, continental shelf (water) | Deep, wide salt water, stocked with fish. |
| whale shark | shark, swim | warm ocean, coral reef, seamount (water) | Huge warm open water with krill or shrimp. |
| swordfish | fish, swim | warm ocean, continental shelf, seamount, cold ocean (water) | Deep open salt water stocked with fish. |
| barracuda | fish, hunt | warm ocean, coral reef, warm reef, coral atoll, tropical lagoon (water) | A reef or warm salt water stocked with small fish. |
| gar | fish, swim | bayou, cypress swamp, floodplains, marsh (water) | Warm, slow fresh water with weeds. |
| lionfish | fish, bottom | coral reef, warm reef, coral atoll (water) | A warm reef tank with rock. |
| electric eel | eel, bottom | jungle river, flooded forest, tropical swamp (water) | Warm, muddy fresh water with roots to hide in. |
| water snake | snake, swim | marsh, swamps, bayou, floodplains (water) | Fresh water with reeds and a sunny bank. |
| sea snake | snake, swim | coral reef, warm reef, tropical lagoon, mangrove (water) | A warm reef or lagoon. |
| snapping turtle | turtle, bottom | marsh, bayou, swamps (water) | A muddy fresh pond with a soft bank to lay eggs in. |
| box jellyfish | jelly, swim | warm ocean, coral reef, tropical lagoon, mangrove (water) | Warm, shallow salt water. |
| man o' war | jelly, swim | warm ocean, shallow sea, continental shelf (water) | Open warm salt water. |
| ray | ray, swim | tropical lagoon, warm reef, warm ocean, shallow sea (+6 more) (water) | Salt water over sand. |
| moray eel | eel, bottom | warm ocean, coral reef, blue hole sea, warm reef (water) | Water with rock crevices. |
| octopus | octopus, bottom | whale fall grounds, warm reef, warm ocean, warm coast (+12 more) (water) | Salt water with rocks or shells to den in. |
| squid | octopus, school | submarine canyon, continental slope (water) | Salt water with rocks or shells to den in. |
| giant squid | octopus, swim | ocean trench (water) | Salt water with rocks or shells to den in. |
| jellyfish | jelly, swim | warm ocean, cold ocean, shallow sea, coral reef (+4 more) (water) | Open salt water, warm or temperate. |
| dolphin | dolphin, swim | warm ocean, tropical coast, shallow sea, sea stack coast (+5 more) (water) | Large connected water, stocked with fish. |
| river dolphin | dolphin, swim | jungle river, mangrove delta, flooded forest (water) | Large connected water, stocked with fish. |
| orca | whale, hunt | ice shelf, hamada, cold ocean (water) | Ocean only: open deep sea within reach of krill or fish. |
| whale | whale, swim | submarine canyon, iceberg sea, continental slope, cold ocean (+1 more) (water) | Ocean only: open deep sea within reach of krill or fish. |
| narwhal | whale, swim | frozen sea (water) | Ocean only: open deep sea within reach of krill or fish. |
| manatee | whale, swim | shallow sea, seagrass meadow (water) | Ocean only: open deep sea within reach of krill or fish. |
| seal | seal, swim | kelp forest, volcanic island, temperate cliffs, skeleton coast (+15 more) (water) | Cold salt water with an ice or rock haul-out. |
| walrus | seal, swim | polar coast, frozen sea, cold ocean (water) | Cold salt water with an ice or rock haul-out. |
| sea otter | quad, swim | kelp forest, cold kelp coast (water) | A pond or river bank with plants. |
| crab | crab, small | warm coast, tropical coast, rocky intertidal, mangrove delta (+22 more) | Wet sand, rock pools or cave water. |
| coconut crab | crab, small | coral atoll, volcanic island, palm grove | Wet sand, rock pools or cave water. |
| lobster | crab, bottom | whale fall grounds, warm reef, warm ocean, kelp forest (+4 more) (water) | Wet sand, rock pools or cave water. |
| shrimp | crab, school | salt lake, mangrove delta, whale fall grounds, submarine canyon (+16 more) (water) | Wet sand, rock pools or cave water. |
| sea cucumber | slug, bottom | tropical lagoon, ocean trench, nodule field, coral reef (+1 more) (water) | Damp, shaded ground with plants or fungus. |
| anglerfish | fish, bottom | whale fall grounds, continental slope, cold seep, abyssal plain (water) | A pond or tank of the right water (fresh, salt or brackish) and depth, with plants or reef. |
| seahorse | fish, bottom | seagrass meadow, shallow sea (water) | A pond or tank of the right water (fresh, salt or brackish) and depth, with plants or reef. |
| slug | slug, small | temperate rainforest, mushroom, giant tree grove, cool rainforest | Damp, shaded ground with plants or fungus. |
| snail | slug, small | rocky intertidal, karst jungle, mushroom, laurel forest (+15 more) | Damp, shaded ground with plants or fungus. |
| leech | slug, small | tropical swamp, fern gully, bamboo forest | Damp, shaded ground with plants or fungus. |
| beetle | bug, small | tropical grassland, termite plains, olive hills, lowland jungle (+52 more) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| scorpion | bug, small | wadi, hamada, desert, cactus desert (+2 more) (night) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| tarantula | bug, small | semi desert, chaparral, cactus desert (night) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| army ants | bug, small | lowland jungle, tropical rainforest | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| butterfly | moth, swarm | meadow, flower meadow, wild orchard, white sands (+25 more) (summer only) | Flowers or host plants, and for night fliers a light source. |
| bee | moth, swarm | sunflower plains, lavender fields, flower meadow, meadow (+12 more) (summer only) | Flowers or host plants, and for night fliers a light source. |
| dragonfly | moth, swarm | tropical swamp, wet meadow, waterfall gorge, terraced hills (+10 more) (summer only) | Flowers or host plants, and for night fliers a light source. |
| mosquito | moth, swarm | tropical swamp, salt lake, muskeg, lowland jungle (+21 more) (summer only) | Flowers or host plants, and for night fliers a light source. |
| firefly | moth, swarm | lowland jungle, warm forest, mangrove delta, mangrove (+5 more) (night, summer only) | Flowers or host plants, and for night fliers a light source. |
| mole | quad, burrow | 0 to 150 blocks deep; any cave | A dark room at that depth |
| star-nosed mole | quad, burrow | 0 to 600 blocks deep; wet caves (standing water, dripstone), any cave | A dark room at that depth |
| naked mole-rat | quad, burrow | 0 to 600 blocks deep; any cave, nests and infested caves (bonus) | A dark room at that depth |
| cave rat | quad, small | 0 to 1200 blocks deep; any cave, nests and infested caves (bonus) | A dark room at that depth |
| earthworm | snake, burrow | 0 to 150 blocks deep; any cave | A dark room at that depth |
| giant earthworm | snake, burrow | 0 to 600 blocks deep; fungal caves (mycelium, glowcaps), any cave | A dark room at that depth |
| cave cricket | bug, hop | 0 to 1200 blocks deep; any cave | A dark room at that depth |
| giant pill bug | bug, small | 0 to 1200 blocks deep; wet caves (standing water, dripstone), fungal caves (mycelium, glowcaps) | A dug room at that depth, dressed as wet caves, fungal caves |
| giant millipede | bug, small | 0 to 1200 blocks deep; fungal caves (mycelium, glowcaps) | A dug room at that depth, dressed as fungal caves |
| horseshoe bat | bat, fly | 0 to 600 blocks deep; flyer caves (high open chambers) | A dug room at that depth, dressed as flyer caves |
| long-eared bat | bat, fly | 0 to 1200 blocks deep; flyer caves (high open chambers) | A dug room at that depth, dressed as flyer caves |
| blind cave fish | fish, school | 0 to 2400 blocks deep; wet caves (standing water, dripstone) (water) | A dug room at that depth, dressed as wet caves |
| cave salamander | lizard, swim | 0 to 1800 blocks deep; wet caves (standing water, dripstone) (water) | A dug room at that depth, dressed as wet caves |
| ice beetle | bug, hunt | 0 to 2400 blocks deep; cold caves (ice, frost) | A dug room at that depth, dressed as cold caves |
| giant dung beetle | bug, small | 150 to 1200 blocks deep; beast lairs (bones, wide chambers), any cave | A dark room at that depth |
| giant rhinoceros beetle | bug, small | 150 to 1800 blocks deep; fungal caves (mycelium, glowcaps), beast lairs (bones, wide chambers) | A dug room at that depth, dressed as fungal caves, beast lairs |
| giant stag beetle | bug, small | 150 to 1200 blocks deep; beast lairs (bones, wide chambers) | A dug room at that depth, dressed as beast lairs |
| bombardier beetle | bug, small | 150 to 1800 blocks deep; hot caves (magma, sulfur), any cave | A dark room at that depth |
| giant ant worker | bug, swarm | 150 to 1800 blocks deep; beast lairs (bones, wide chambers), nests and infested caves (bonus) | A dug room at that depth, dressed as beast lairs |
| giant ant soldier | bug, hunt | 150 to 1800 blocks deep; beast lairs (bones, wide chambers), nests and infested caves (bonus) | A dug room at that depth, dressed as beast lairs |
| cave spider | bug, hunt | 150 to 1800 blocks deep; beast lairs (bones, wide chambers), nests and infested caves (bonus) | A dug room at that depth, dressed as beast lairs |
| giant centipede | bug, hunt | 150 to 1800 blocks deep; beast lairs (bones, wide chambers) | A dug room at that depth, dressed as beast lairs |
| giant scorpion | bug, hunt | 150 to 2400 blocks deep; hot caves (magma, sulfur), beast lairs (bones, wide chambers) | A dug room at that depth, dressed as hot caves, beast lairs |
| glow-worm | slug, small | 150 to 1200 blocks deep; wet caves (standing water, dripstone), fungal caves (mycelium, glowcaps) | A dug room at that depth, dressed as wet caves, fungal caves |
| olm | lizard, swim | 150 to 1800 blocks deep; wet caves (standing water, dripstone) (water) | A dug room at that depth, dressed as wet caves |
| fungal crawler | bug, hunt | 150 to 2400 blocks deep; fungal caves (mycelium, glowcaps) | A dug room at that depth, dressed as fungal caves |
| crystal mite | bug, swarm | 150 to 2400 blocks deep; crystal caves | A dug room at that depth, dressed as crystal caves |
| cave stalker | quad, hunt | 150 to 1800 blocks deep; beast lairs (bones, wide chambers) | A dug room at that depth, dressed as beast lairs |
| giant cave mantis | bug, hunt | 600 to 1800 blocks deep; fungal caves (mycelium, glowcaps), beast lairs (bones, wide chambers) | A dug room at that depth, dressed as fungal caves, beast lairs |
| giant cockroach | bug, swarm | 600 to 1800 blocks deep; any cave, nests and infested caves (bonus) | A dark room at that depth |
| rock worm | snake, burrow | 600 to 2400 blocks deep; any cave | A dark room at that depth |
| crystal beetle | bug, small | 600 to 2400 blocks deep; crystal caves | A dug room at that depth, dressed as crystal caves |
| spore moth | moth, swarm | 600 to 1800 blocks deep; flyer caves (high open chambers), fungal caves (mycelium, glowcaps) | A dug room at that depth, dressed as flyer caves, fungal caves |
| giant tick | bug, hunt | 600 to 1800 blocks deep; beast lairs (bones, wide chambers) | A dug room at that depth, dressed as beast lairs |
| giant leech | slug, hunt | 150 to 1800 blocks deep; wet caves (standing water, dripstone) (water) | A dug room at that depth, dressed as wet caves |
| magma slug | slug, hunt | 600 to 3100 blocks deep; hot caves (magma, sulfur) | A dug room at that depth, dressed as hot caves |
| giant termite soldier | bug, hunt | 1200 to 2400 blocks deep; beast lairs (bones, wide chambers), nests and infested caves (bonus) | A dug room at that depth, dressed as beast lairs |
| giant termite queen | bug, small | 1200 to 2400 blocks deep; nests and infested caves (bonus) | A dark room at that depth |
| lava beetle | bug, small | 1200 to 3100 blocks deep; hot caves (magma, sulfur) | A dug room at that depth, dressed as hot caves |
| ash crawler | bug, hunt | 1200 to 2400 blocks deep; hot caves (magma, sulfur) | A dug room at that depth, dressed as hot caves |
| deep stalker | quad, hunt | 1200 to 3100 blocks deep; beast lairs (bones, wide chambers) | A dug room at that depth, dressed as beast lairs |
| giant cave snail | slug, small | 1200 to 2400 blocks deep; wet caves (standing water, dripstone), fungal caves (mycelium, glowcaps) | A dug room at that depth, dressed as wet caves, fungal caves |
| blind cave crab | crab, bottom | 600 to 2400 blocks deep; wet caves (standing water, dripstone) | A dug room at that depth, dressed as wet caves |
| ember wyrm | snake, hunt | 2400 to 3100 blocks deep; hot caves (magma, sulfur) | A dug room at that depth, dressed as hot caves |
| obsidian beetle | bug, small | 1800 to 3100 blocks deep; hot caves (magma, sulfur), crystal caves | A dug room at that depth, dressed as hot caves, crystal caves |
| magma eel | eel, hunt | 1800 to 3100 blocks deep; hot caves (magma, sulfur) | A dug room at that depth, dressed as hot caves |
| ancient giant mole | quad, burrow | 1800 to 3100 blocks deep; any cave | A dark room at that depth |
| deep crystal mite | bug, swarm | 1800 to 3100 blocks deep; crystal caves, nests and infested caves (bonus) | A dug room at that depth, dressed as crystal caves |
| grasshopper | bug, hop | dry land, T 0.3-0.9, M 0.1-0.7, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| field cricket | bug, hop | dry land, T 0.35-0.95, M 0.2-0.8, not in winter (night) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| ladybird | bug, small | dry land, T 0.3-0.8, M 0.3-0.9, not in winter (summer only) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| ground beetle | bug, small | dry land, T 0.2-0.9, M 0.3-1.0, not in winter (night) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| stag beetle | bug, small | dry land, T 0.4-0.8, M 0.4-1.0, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| rhinoceros beetle | bug, small | dry land, T 0.65-1.0, M 0.5-1.0, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| scarab beetle | bug, small | dry land, T 0.55-1.0, M 0.0-0.5, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| dung beetle | bug, small | dry land, T 0.5-1.0, M 0.1-0.6, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| praying mantis | bug, hunt | dry land, T 0.5-1.0, M 0.3-0.9, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| stick insect | bug, small | dry land, T 0.55-1.0, M 0.5-1.0, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| wolf spider | bug, hunt | dry land, T 0.3-1.0, M 0.1-0.9, not in winter (night) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| ant column | bug, swarm | dry land, T 0.3-1.0, M 0.1-0.9, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| desert scorpion | bug, hunt | dry land, T 0.65-1.0, M 0.0-0.3, not in winter (night) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| jungle centipede | bug, hunt | dry land, T 0.7-1.0, M 0.5-1.0, not in winter (night) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| millipede | bug, small | dry land, T 0.3-1.0, M 0.5-1.0, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| woodlouse | bug, small | dry land, T 0.2-0.9, M 0.5-1.0, not in winter (night) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| earwig | bug, small | dry land, T 0.3-0.8, M 0.4-1.0, not in winter (night) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| garden snail | slug, small | dry land, T 0.25-0.85, M 0.5-1.0, not in winter (night) | Damp, shaded ground with plants or fungus. |
| bumblebee | moth, swarm | dry land, T 0.2-0.75, M 0.3-0.9, not in winter (summer only) | Flowers or host plants, and for night fliers a light source. |
| hornet | moth, swarm | dry land, T 0.4-0.9, M 0.2-0.9, not in winter (summer only) | Flowers or host plants, and for night fliers a light source. |
| locust swarm | moth, swarm | dry land, T 0.6-1.0, M 0.0-0.4, not in winter | Flowers or host plants, and for night fliers a light source. |
| cicada | moth, swarm | dry land, T 0.5-1.0, M 0.2-0.9, not in winter (summer only) | Flowers or host plants, and for night fliers a light source. |
| paper wasp | moth, swarm | dry land, T 0.35-0.95, M 0.1-0.8, not in winter (summer only) | Flowers or host plants, and for night fliers a light source. |
| water strider | bug, small | dry land, T 0.3-0.95, M 0.75-1.0, not in winter (summer only) | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| termite column | bug, swarm | dry land, T 0.7-1.0, M 0.2-0.9, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| cochineal bug | bug, small | dry land, T 0.6-1.0, M 0.0-0.4, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| lac bug | bug, small | dry land, T 0.65-1.0, M 0.4-1.0, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| silkworm moth | moth, swarm | dry land, T 0.45-0.85, M 0.4-0.9, not in winter (night) | Flowers or host plants, and for night fliers a light source. |
| giant beetle | bug, small | dry land, T 0.4-1.0, M 0.3-1.0, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| giant ant | bug, hunt | dry land, T 0.45-1.0, M 0.1-0.9, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| giant mantis | bug, hunt | dry land, T 0.55-1.0, M 0.4-1.0, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| giant desert scorpion | bug, hunt | dry land, T 0.65-1.0, M 0.0-0.3, not in winter | The right plants and ground in the right climate; many come to rotting wood, dung or flowers. |
| giant dragonfly | moth, swarm | dry land, T 0.4-1.0, M 0.7-1.0, not in winter | Flowers or host plants, and for night fliers a light source. |

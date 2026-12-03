# The animals of every biome, from docs/biome_descriptions.md: a catalog of species (body plan, size, colours,
# habits) and, for each biome, which of them live there and how common they are. Writes src/mob_data.h.
#
# Each catalog line:  name | match | plan | len,height | colour,colour | group lo-hi | way | flags
#   match: a regex run (case-insensitive) over each biome's "Animals" text
#   plan:  the body the game draws and moves (quad, bird, wader, soar, fish, ...)
#   way:   graze browse prey hunt scav small fly soar flock swim school bottom swarm climb hop burrow
#   flags: n night, d dawn/dusk, h hostile (attacks on sight), p provoked (fights back), v venomous bite,
#          r rare, a aquatic, s summer only, g glows, w winter coat (white in snow)
import re, os, sys

CATALOG = r"""
# ---- deer, cattle, antelope, horses: the grazers and browsers
moose | moose | quad | 3.0,2.1 | 4a3a2a,2e2218 | 1-2 | browse | p
elk | \belk\b|wapiti|roosevelt elk | quad | 2.4,1.6 | 8a6a46,4a3424 | 3-10 | graze | d
red deer | red deer|deer herds | quad | 2.0,1.3 | 8c5a36,d8c0a0 | 3-10 | graze | d
roe deer | roe deer|roe and red | quad | 1.2,0.8 | a06a40,f0e8d8 | 1-3 | browse | d
white-tailed deer | white-tailed deer|coues|black-tailed deer | quad | 1.8,1.1 | 9a7050,f4ece0 | 2-5 | browse | d
deer | \bdeer\b | quad | 1.6,1.0 | 9a7050,f0e8d8 | 2-5 | browse | d
mule deer | mule deer | quad | 1.8,1.1 | 8a7a66,e8e0d0 | 2-6 | browse | d
muntjac | muntjac|musk deer|marsh deer|chital|sambar | quad | 1.0,0.6 | a0602e,e0c8a0 | 1-3 | browse | d
reindeer | reindeer|caribou | quad | 2.0,1.2 | 8a8070,e8e4dc | 5-20 | graze |
musk ox | musk ox | quad | 2.2,1.4 | 3a2c22,c8b898 | 6-15 | graze | p
bison | bison|buffalo|gaur | quad | 3.0,1.9 | 4a3020,2a1c14 | 8-30 | graze | p
cattle | cattle|cows | quad | 2.4,1.4 | 7a4a2a,f0e8e0 | 3-8 | graze |
sheep | \bsheep\b|bighorn|ibex|barbary sheep|snow sheep | quad | 1.4,0.9 | e0d8c8,6a5a4a | 3-8 | graze |
mountain goat | mountain goat|wild goat|\bgoats?\b|chamois|takin | quad | 1.4,1.0 | f0ece4,6a5e50 | 2-6 | graze |
pronghorn | pronghorn | quad | 1.4,0.9 | c08a50,f8f4ec | 4-12 | graze |
saiga | saiga|antelope|gazelle|springbok|impala|kudu|oryx|dik-dik|gerenuk | quad | 1.3,0.9 | c89a60,f4ecd8 | 5-20 | graze |
wildebeest | wildebeest | quad | 2.2,1.4 | 5a5650,2a2a28 | 10-30 | graze |
zebra | zebra | quad | 2.2,1.4 | f4f4f0,1a1a1a | 5-15 | graze |
wild horse | wild horse|przewalski|ponies|kulan|wild ass|khulan|horses | quad | 2.2,1.5 | a07a4a,3a2a1e | 5-15 | graze |
camel | camel | quad | 3.0,2.0 | c0a070,8a7050 | 2-6 | graze |
giraffe | giraffe | quad | 3.0,4.5 | d8a058,7a4a24 | 2-6 | browse |
elephant | elephant | quad | 5.0,3.0 | 8a8580,6a6560 | 3-8 | browse | p
mammoth | mammoth | quad | 5.0,3.2 | 6a4a2c,3a2816 | 2-6 | graze | p
woolly rhinoceros | woolly rhino | quad | 3.6,1.8 | 7a5a3a,4a3420 | 1-2 | graze | p
tapir | tapir | quad | 2.0,1.0 | 3a3a3a,d8d8d0 | 1-1 | browse | n
llama | llama|guanaco|vicu | quad | 1.8,1.6 | c8a070,f0e8d8 | 3-8 | graze |
capybara | capybara | quad | 1.2,0.6 | 8a6442,6a4a30 | 4-10 | graze |
wild boar | wild boar|\bboars?\b|wild pig|black pig|peccar|javelina|warthog | quad | 1.5,0.9 | 4a3a30,2a2018 | 3-8 | graze | p
# ---- small mammals
rabbit | rabbit|cottontail | quad | 0.4,0.3 | 8a7660,f0ece4 | 1-4 | small | d
hare | \bhares?\b|jackrabbit|snowshoe | quad | 0.6,0.4 | 9a8060,e8e0d0 | 1-3 | small | dw
squirrel | \bsquirrels?\b|red squirrel|grey squirrel|fox squirrel|flying squirrel | quad | 0.35,0.2 | b05a2a,f0e0c8 | 1-2 | climb |
ground squirrel | ground squirrel|chipmunk|suslik | quad | 0.5,0.3 | a08050,e8d8b8 | 3-10 | burrow |
pika | pika | quad | 0.25,0.18 | 9a8a72,c8b8a0 | 2-6 | burrow |
lemming | lemming|hamster|jerboa|gerbil|jird|kangaroo rat|mole rat|bamboo rat|cane rat|woodrat|\brats?\b|small rodent | quad | 0.2,0.12 | 8a6a4a,d8c8b0 | 2-5 | small | n
beaver | beaver | quad | 1.0,0.4 | 6a4428,3a2416 | 1-4 | small | da
muskrat | muskrat|nutria|water vole | quad | 0.5,0.25 | 6a4a30,4a3420 | 1-3 | small | a
otter | otter | quad | 1.2,0.35 | 5a3e28,a08a70 | 1-4 | swim | a
badger | badger | quad | 0.8,0.35 | 9a9a98,1a1a1a | 1-2 | small | n
hedgehog | hedgehog | quad | 0.3,0.18 | 7a6650,c8b8a0 | 1-1 | small | n
porcupine | porcupine | quad | 0.8,0.45 | 4a4038,c8c0b0 | 1-1 | small | np
armadillo | armadillo | quad | 0.7,0.3 | 8a7a6a,6a5a4a | 1-1 | small | n
raccoon | raccoon|opossum|coati|ringtail|civet|cuscus | quad | 0.8,0.35 | 7a7068,2a2622 | 1-6 | small | n
marten | marten|sable|ermine|stoat|mink|weasel | quad | 0.55,0.2 | 6a4026,e8d8b8 | 1-1 | small |
skunk | skunk | quad | 0.6,0.3 | 1a1a1a,f0f0f0 | 1-1 | small | n
aardvark | aardvark | quad | 1.6,0.7 | 7a6a5a,3a3028 | 1-1 | small | n
kangaroo | kangaroo|wallab | hop | 1.4,1.5 | b05a34,e8d0b0 | 2-6 | graze | d
meerkat | meerkat | quad | 0.4,0.3 | b09a70,4a3a2a | 3-10 | burrow |
hyrax | hyrax | quad | 0.5,0.3 | 7a6a58,4a4036 | 3-8 | burrow |
tree shrew | tree shrew|bush bab|slow loris|dormice|dormouse | quad | 0.25,0.12 | 8a6a4a,c8b090 | 1-2 | climb | n
# ---- primates
monkey | monkey|macaque|langur|howler|capuchin|colobus|uakari|vervet | primate | 0.7,0.7 | 6a5440,c8b090 | 4-12 | climb |
golden monkey | golden monkey | primate | 0.7,0.7 | d8902a,6a8aa8 | 4-10 | climb |
proboscis monkey | proboscis | primate | 0.8,0.8 | c87a3a,e8d8c0 | 4-10 | climb |
sloth | sloth | primate | 0.7,0.5 | 7a6a52,4a4034 | 1-1 | climb |
giant ground sloth | giant ground sloth | quad | 5.0,2.5 | 6a5030,4a3820 | 1-1 | browse | r
# ---- predators
wolf | \bwol(f|ves)\b|dire wol | quad | 1.6,0.85 | 7a7a78,e0dcd4 | 3-8 | hunt | hdw
coyote | coyote|jackal|maned wol | quad | 1.2,0.6 | a08560,e8dcc8 | 1-3 | hunt | n
fox | \bfox(es)?\b|fennec|kit fox|corsac|swift fox | quad | 0.8,0.4 | c8642a,f4ece0 | 1-2 | hunt | n
arctic fox | arctic fox | quad | 0.8,0.4 | eceae4,9a9690 | 1-2 | hunt | w
bear | \bbears?\b | quad | 2.2,1.2 | 5a3c24,3a2616 | 1-2 | hunt | p
brown bear | brown bear|grizzl | quad | 2.4,1.3 | 6a4426,4a2e18 | 1-2 | hunt | p
black bear | black bear|spectacled bear | quad | 1.8,1.0 | 1e1a18,8a7a6a | 1-2 | hunt | p
polar bear | polar bear | quad | 2.6,1.5 | f0ece0,c8c0b0 | 1-1 | hunt | h
panda | giant panda|pandas | quad | 1.6,0.9 | f4f0e8,1a1a1a | 1-1 | browse |
red panda | red panda | quad | 0.6,0.3 | b84a1e,2a1a14 | 1-1 | climb |
lynx | lynx|bobcat|wildcat|fishing cat|jaguarundi | quad | 1.0,0.6 | b08a60,f0e4d0 | 1-1 | hunt | n
cougar | cougar|mountain lion | quad | 2.2,0.8 | b88a58,e8dcc8 | 1-1 | hunt | hn
wolverine | wolverine | quad | 1.0,0.45 | 3a2a1e,a08060 | 1-1 | hunt | h
snow leopard | snow leopard | quad | 2.0,0.65 | e0dcd0,4a4a48 | 1-1 | hunt | hr
leopard | \bleopards?\b | quad | 2.0,0.7 | d8a050,2a2018 | 1-1 | hunt | hn
jaguar | jaguar | quad | 2.2,0.75 | d8a040,1e1a14 | 1-1 | hunt | hnr
tiger | tiger | quad | 3.0,1.0 | e08030,1a1410 | 1-1 | hunt | hr
lion | (?<!sea )\blions?\b | quad | 2.8,1.2 | c89a58,7a5028 | 2-6 | hunt | h
cheetah | cheetah | quad | 2.2,0.8 | e0b060,2a2018 | 1-2 | hunt |
hyena | hyena|aardwol | quad | 1.6,0.85 | a08a62,3a3024 | 3-8 | scav | hn
saber-toothed cat | saber-toothed | quad | 2.6,1.1 | b08850,5a4024 | 1-1 | hunt | hr
# ---- birds that walk (and flush when you come close)
grouse | grouse|capercaillie|ptarmigan|prairie chicken|partridge|quail|francolin|pheasant|guineafowl|bobwhite|corncrake | bird | 0.4,0.35 | 7a6040,c8b090 | 3-12 | flock |
white ptarmigan | white-tailed ptarmigan|willow ptarmigan|rock ptarmigan | bird | 0.4,0.35 | f4f2ec,8a7a62 | 4-20 | flock | w
golden pheasant | golden pheasant|lady amherst|silver pheasant | bird | 0.6,0.4 | d82a1a,f0c030 | 1-3 | flock |
peacock | peacock|peafowl | bird | 1.0,0.8 | 2050a8,30a060 | 1-4 | flock |
turkey | turkey(?! vulture) | bird | 1.0,0.8 | 3a2a1e,a83020 | 3-10 | flock |
chicken | (?<!prairie )chickens?|junglefowl | bird | 0.5,0.45 | f2ece0,d8a040 | 3-6 | flock |
duck | \bducks?\b|mallard|teal|wigeon|eider|merganser|wood duck|long-tailed duck|coot|moorhen|grebe|loon|nene | bird | 0.55,0.4 | 6a5a40,3a7a40 | 3-12 | swim | a
goose | \bgeese\b|goose | bird | 0.8,0.6 | 8a8070,1e1e1e | 4-20 | flock | a
swan | swan | bird | 1.4,1.0 | f8f8f4,e0a030 | 2-6 | swim | a
penguin | penguin | bird | 0.8,0.9 | 1a1a1e,f4f4f0 | 20-80 | flock | a
emperor penguin | emperor penguin | bird | 1.1,1.2 | 1a1a1e,f0c040 | 40-120 | flock | a
ostrich | ostrich | bird | 1.8,2.2 | 2a2422,e8e0d8 | 2-8 | graze | p
bustard | bustard|seriema|sage grouse|courser | bird | 0.9,0.8 | b0905a,e8dcc8 | 2-8 | flock |
roadrunner | roadrunner | bird | 0.55,0.35 | 7a6a50,3a5a6a | 1-1 | flock |
lyrebird | lyrebird | bird | 0.9,0.5 | 6a4a30,4a3420 | 1-1 | flock |
hoatzin | hoatzin | bird | 0.65,0.5 | 9a6a40,c85020 | 2-6 | flock |
# ---- wading birds
heron | heron|egret|bittern|stork|\bibis|ibises|spoonbill|jabiru|flamingo|avocet|(?<!-)\bstilts?\b|godwit|curlew|sandpiper|plover|lapwing|oystercatcher|redshank|snipe|turnstone|dunlin|phalarope|whimbrel|yellowlegs|killdeer|rail\b|rails\b|dotterel|wader|shorebird | wader | 0.8,1.1 | 9a9ca0,f0f0ec | 1-8 | flock | a
flamingo | flamingo | wader | 1.2,1.4 | f08aa0,1a1a1a | 10-60 | flock | a
white stork | white stork|wood stork|storks? nest | wader | 1.0,1.2 | f4f4f0,1a1a1a | 1-4 | flock |
# ---- soaring birds and hawks
eagle | eagle(?! ray)|lammergeier|condor | soar | 1.0,0.6 | 4a3424,d8c8a8 | 1-1 | soar |
vulture | vulture | soar | 1.0,0.6 | 2a2420,d8c8b8 | 2-6 | soar |
hawk | hawk|harrier|buzzard|osprey|kite\b|kites\b | soar | 0.6,0.4 | 7a5a3a,e8d8c0 | 1-1 | soar |
owl | \bowls?\b|great grey|tawny|barn owl|snowy owl|burrowing owl | soar | 0.5,0.45 | 8a7860,e8e0d0 | 1-1 | soar | n
snowy owl | snowy owl | soar | 0.6,0.5 | f8f6f0,2a2a2a | 1-1 | soar |
raven | raven|chough|jays?\b|magpie|nutcracker|skua | soar | 0.55,0.35 | 1a1a1e,3a3a44 | 1-4 | soar |
seabird | \bterns?\b|fulmar|gannet|petrel|shearwater|booby|boobies|noddies|frigatebird|cormorant|anhinga|seabird|auk|guillemot|razorbill|murrelet | soar | 0.8,0.4 | f4f4f0,6a6e74 | 3-20 | soar | a
puffin | puffin | bird | 0.35,0.35 | 1a1a1e,f08020 | 4-20 | flock | a
# ---- small birds (in flocks, flitting)
songbird | songbird|thrush|robin|wren|warbler|finch|sparrow|lark|bunting|pipit|wheatear|chat\b|stonechat|tit\b|tits\b|chickadee|nuthatch|redpoll|crossbill|blackbird|starling|swallow|swifts?\b(?! fox)|swiftlet|martin\b|wagtail|dipper|accentor|wallcreeper|cuckoo|nightjar|whip-poor-will|yellowhammer|linnet|nightingale|blackcap|chiffchaff|goldcrest|chaffinch|meadowlark|dickcissel|bluebird|solitaire|titmice|wrentit|bulbul|laughingthrush|myna|goldfinch|sunbird|honeycreeper|cardinal|hoopoe|bee-eater|roller|motmot|trogon|flicker|tanager|small birds?|songbirds | bird | 0.2,0.15 | 7a6a50,c8a870 | 2-10 | fly |
woodpecker | woodpecker | bird | 0.3,0.2 | 1a1a1a,d82020 | 1-1 | fly |
kingfisher | kingfisher | bird | 0.2,0.15 | 2a80c0,e07830 | 1-1 | fly |
hummingbird | hummingbird|hillstar | bird | 0.1,0.08 | 2aa060,d02060 | 1-2 | fly |
parrot | \bparrots?\b|macaw|parakeet|budgerigar | bird | 0.5,0.3 | 2ab040,e0302a | 2-8 | fly |
toucan | toucan|hornbill | bird | 0.6,0.35 | 1a1a1a,f0a020 | 1-4 | fly |
bird of paradise | birds? of paradise | bird | 0.4,0.3 | 3a2a1a,f0d040 | 1-2 | fly |
# ---- bats
bat | \bbats?\b|fruit bat|flying fox | bat | 0.3,0.15 | 3a2e28,5a4a40 | 4-20 | fly | n
# ---- reptiles and amphibians
lizard | lizard|skink|anole|agama|chuckwalla|horned lizard|thorny devil|sand fish|sandfish | lizard | 0.3,0.1 | 8a8a50,5a5a30 | 1-3 | small |
iguana | iguana | lizard | 1.4,0.35 | 4a8a3a,8a8a50 | 1-3 | small |
monitor lizard | monitor|goanna | lizard | 2.0,0.4 | 5a5a40,3a3a28 | 1-1 | hunt | p
gila monster | gila monster | lizard | 0.5,0.15 | e07040,1a1a1a | 1-1 | small | vr
tortoise | tortoise | turtle | 0.5,0.3 | 7a6a4a,4a4030 | 1-1 | small |
turtle | turtle | turtle | 0.4,0.2 | 4a5a3a,8a7a50 | 1-4 | swim | a
snapping turtle | snapping turtles?|alligator snapping | turtle | 0.6,0.25 | 3a3a2a,5a5a40 | 1-1 | bottom | ap
sea turtle | sea turtle|green turtle|hawksbill | turtle | 1.2,0.4 | 5a6a3a,c8b080 | 1-2 | swim | a
snake | snake | snake | 1.2,0.1 | 6a5a3a,c8b080 | 1-1 | small | v
water snake | water snakes?|cottonmouths?|water moccasin | snake | 1.1,0.1 | 4a4030,8a7050 | 1-1 | swim | av
sea snake | sea snakes?|sea krait | snake | 1.3,0.08 | 3a4a6a,d8d8c0 | 1-2 | swim | av
anaconda | anaconda | snake | 6.0,0.35 | 4a5a2a,1a1a14 | 1-1 | hunt | hra
crocodile | crocodile|false gharial | croc | 4.5,0.6 | 4a5030,7a7a4a | 1-3 | hunt | ha
alligator | alligator | croc | 3.5,0.5 | 2a2e22,5a5a40 | 1-4 | hunt | ha
frog | frog|peeper|bullfrog | frog | 0.12,0.08 | 4a7a2a,c8c070 | 2-8 | hop |
poison dart frog | poison dart|poison frog | frog | 0.06,0.04 | 20a0e0,1a1a1a | 1-3 | hop | v
salamander | salamander | lizard | 0.2,0.06 | 2a2a2a,e0a020 | 1-3 | small |
giant salamander | giant salamander | lizard | 1.4,0.2 | 4a3e30,2a2420 | 1-1 | small | a
# ---- fish and the sea
fish | \bfish\b|whitefish|chub|bowfin|tilapia|minnow|eels?\b|bettas|rasboras|gouramis|snakeheads|tambaqui|archerfish|mudskipper|mackerel|flounder|flatfish|mullet|bonefish|needlefish|sculpin|gob(y|ies)|rockfish|lingcod|garibaldi|hake|grenadier|rattail|lanternfish|cusk-eel|snailfish|eelpout|orange roughy|alfonsino|jacks\b|killifish | fish | 0.4,0.15 | 8a9aa0,d8e0e0 | 3-12 | school | a
reef fish | reef fish|parrotfish|damselfish|butterflyfish|angelfish|wrasse|surgeonfish|blue tang|snapper|grouper | fish | 0.35,0.2 | 2a8ad8,f0d030 | 4-20 | school | a
clownfish | clownfish | fish | 0.12,0.06 | f07020,f8f8f8 | 2-6 | school | a
piranha | piranha | fish | 0.3,0.18 | 8a8a90,d03020 | 6-20 | school | ah
arapaima | arapaima | fish | 2.5,0.5 | 4a5a4a,c03020 | 1-1 | swim | a
tuna | tuna | fish | 1.5,0.4 | 2a3a5a,c8d0d8 | 3-12 | school | a
barracuda | barracuda | fish | 1.4,0.25 | 8a9098,d8dce0 | 1-6 | hunt | a
swordfish | swordfish|marlin|sailfish | fish | 3.0,0.6 | 2a3a5a,c8d0e0 | 1-1 | swim | ap
gar | \bgars?\b|alligator gar|longnose gar | fish | 1.8,0.3 | 6a6a40,c8c0a0 | 1-2 | swim | ap
lionfish | lionfish|scorpionfish|stonefish | fish | 0.35,0.2 | c04a2a,f0e0d0 | 1-2 | bottom | av
shark | shark|blacktip|whitetip | shark | 2.2,0.5 | 7a8088,e8ece8 | 1-3 | hunt | a
great shark | great white|great shark|sleeper shark|sixgill | shark | 3.5,0.7 | 6a7078,e0e4e0 | 1-3 | hunt | ha
tiger shark | tiger shark | shark | 4.0,0.8 | 6a7060,d8dcd0 | 1-1 | hunt | ha
bull shark | bull shark | shark | 3.0,0.7 | 8a8a88,e8e8e4 | 1-2 | hunt | ha
hammerhead | hammerhead | shark | 3.5,0.6 | 7a8088,e8ece8 | 3-15 | hunt | pa
mako | mako | shark | 3.0,0.6 | 3a4a7a,f0f0f0 | 1-1 | hunt | ha
whale shark | whale shark | shark | 12.0,2.0 | 3a4a5a,e8e8e8 | 1-1 | swim | ar
ray | \brays?\b|stingray|manta|eagle ray | ray | 1.6,0.2 | 3a3e44,e8e8e8 | 1-3 | swim | a
moray eel | moray | eel | 1.4,0.15 | 6a6a2a,3a3a18 | 1-1 | bottom | ap
electric eel | electric eel | eel | 2.0,0.2 | 3a3a2a,c87030 | 1-1 | bottom | ap
octopus | octopus|cuttlefish | octopus | 0.7,0.4 | b04a3a,e08a6a | 1-1 | bottom | a
squid | squid | octopus | 0.8,0.3 | d08070,f0c0b0 | 4-20 | school | a
giant squid | giant squid | octopus | 10.0,1.0 | c05040,f0b0a0 | 1-1 | swim | ar
jellyfish | jellyfish|jelly\b | jelly | 0.4,0.4 | e0c0f0,f0e0f8 | 3-10 | swim | agv
box jellyfish | box jelly|sea wasp | jelly | 0.4,0.45 | e8f4fc,c8e0f0 | 2-8 | swim | av
man o' war | man o' war|portuguese man|siphonophore | jelly | 0.5,0.3 | 8a7ad8,c0a0f0 | 2-8 | swim | av
dolphin | dolphin|porpoise | dolphin | 2.2,0.6 | 6a7480,d8dce0 | 3-8 | swim | a
river dolphin | river dolphin | dolphin | 2.2,0.6 | e8a0a8,f0c8c8 | 1-3 | swim | a
orca | orca | whale | 7.0,1.6 | 1a1a1e,f4f4f0 | 3-6 | hunt | a
whale | whales?\b|humpback|minke|fin whale|gray whale|blue whale|sperm whale | whale | 14.0,3.0 | 3a4450,c8ccd0 | 1-3 | swim | ar
narwhal | narwhal|beluga | whale | 4.5,1.0 | d8d8d0,7a7a78 | 2-8 | swim | a
manatee | manatee|dugong | whale | 3.0,1.0 | 7a7a78,5a5a58 | 1-3 | swim | a
seal | \bseals?\b|sea lion|harbour seal|harbor seal|grey seal|harp seal|monk seal|fur seal|leopard seal|weddell | seal | 1.8,0.6 | 6a6a6a,a8a8a0 | 2-12 | swim | a
walrus | walrus | seal | 3.0,1.0 | 9a6a4a,f0e8d8 | 4-20 | swim | ap
sea otter | sea otter | quad | 1.2,0.35 | 4a3a2a,c8b8a0 | 1-6 | swim | a
crab | \bcrabs?\b|fiddler|ghost crab|hermit|yeti crab|coconut crab|king crab|horseshoe crab|squat lobster | crab | 0.3,0.12 | c04a2a,e88a60 | 2-10 | small |
coconut crab | coconut crab | crab | 0.8,0.3 | 3a3aa0,d07030 | 1-1 | small | p
lobster | lobster | crab | 0.5,0.15 | 3a2a5a,c04020 | 1-3 | bottom | a
shrimp | shrimp|krill|amphipod|isopod|brine shrimp|fairy shrimp | crab | 0.08,0.04 | f0b0a0,e08a7a | 8-30 | school | a
sea cucumber | sea cucumber|sea pig | slug | 0.4,0.15 | 8a3a3a,d08a8a | 1-6 | bottom | a
anglerfish | anglerfish|tripod fish|hagfish|chimaera | fish | 0.6,0.25 | 3a2a2a,6a5a5a | 1-2 | bottom | ag
seahorse | seahorse|pipefish | fish | 0.15,0.15 | e0b040,c08a30 | 1-3 | bottom | a
# ---- slugs, snails, worms
slug | banana slug|\bslugs?\b | slug | 0.25,0.08 | e8d040,a08a20 | 1-1 | small |
snail | snail|land snail|periwinkle|limpet|conch | slug | 0.08,0.06 | a08060,6a5040 | 2-6 | small |
leech | leech | slug | 0.06,0.02 | 2a2a1e,4a3a28 | 2-6 | small |
# ---- invertebrates on the ground
beetle | beetle|weevil|cricket|grasshopper|locust|cicada|stick insect|millipede|tarantula|scorpion|spiders?\b|centipede|\bants?\b|termite|dung beetle|darkling | bug | 0.06,0.03 | 2a2418,4a3a28 | 2-8 | small |
scorpion | scorpion | bug | 0.15,0.05 | 8a6a3a,5a4428 | 1-1 | small | vn
tarantula | tarantula | bug | 0.15,0.06 | 3a2a20,8a5a3a | 1-1 | small | vn
army ants | army ants|leaf-cutter | bug | 0.03,0.02 | 6a2a14,3a1a0a | 20-40 | small |
# ---- flying insects (swarms and single flutters)
butterfly | butterfl(y|ies)\b|morpho|swallowtail|fritillar|admiral|brimstone|monarch|apollo|\bmoths?\b|burnet | moth | 0.08,0.06 | f0a020,3a2a1e | 1-4 | swarm | s
bee | \bbees?\b|bumblebee|honeybee|hoverfl|wasp | moth | 0.03,0.02 | e8b020,1a1a1a | 2-8 | swarm | s
dragonfly | dragonfl|damselfl | moth | 0.1,0.02 | 3a8ad0,2a5a8a | 1-4 | swarm | s
mosquito | mosquito|midge|\bflies\b|black flies|blackflies|brine flies|ephydrid|tsetse | moth | 0.02,0.02 | 2a2a2a,4a4a4a | 10-30 | swarm | s
firefly | firefl|glow-worm | moth | 0.02,0.02 | e0f060,a0c030 | 6-20 | swarm | ngs
# ---- v70: the groups the audit found missing
salmon | salmon | fish | 0.8,0.2 | 9a8a90,e88a6a | 3-10 | school | a
trout | trout | fish | 0.5,0.15 | 6a7a50,e0b0a0 | 1-4 | swim | a
carp | \bcarp\b|koi | fish | 0.6,0.25 | a08a40,d8c080 | 2-6 | bottom | a
catfish | catfish | fish | 0.9,0.2 | 4a4a3a,c8c0a0 | 1-2 | bottom | an
pike | \bpike\b|muskellunge|muskie | fish | 0.9,0.15 | 5a7a40,d8d8a0 | 1-1 | hunt | a
perch | \bperch\b | fish | 0.3,0.12 | 8a9a40,e8a040 | 3-10 | school | a
cod | \bcod\b|haddock|pollock | fish | 0.9,0.25 | 8a7a5a,e8e0d0 | 3-12 | school | a
herring | herring|sardine|anchov | fish | 0.3,0.08 | 6a8aa8,e8eef0 | 10-30 | school | a
sturgeon | sturgeon|paddlefish | fish | 2.0,0.3 | 6a6a60,d8d4c8 | 1-1 | bottom | ar
rattlesnake | rattlesnake|sidewinder|copperhead | snake | 1.2,0.1 | a08a5a,5a4a30 | 1-1 | small | v
cobra | cobra|mamba|krait | snake | 1.8,0.12 | 4a3a2a,d8c080 | 1-1 | small | v
viper | viper|\badders?\b | snake | 0.7,0.1 | 7a7a6a,2a2a2a | 1-1 | small | v
python | python|\bboas?\b | snake | 4.0,0.25 | 8a7040,3a2a18 | 1-1 | hunt | r
gecko | gecko | lizard | 0.15,0.05 | c8b070,7a6a3a | 1-3 | climb | n
chameleon | chameleon | lizard | 0.3,0.15 | 5aa040,e0d050 | 1-1 | climb |
komodo dragon | komodo | lizard | 2.8,0.6 | 5a5440,8a7a5a | 1-1 | hunt | hrv
gorilla | gorilla | primate | 1.6,1.6 | 2a2a2c,5a5a5e | 2-6 | browse | p
chimpanzee | chimp | primate | 1.0,1.1 | 2a2420,c8a888 | 4-12 | climb | p
orangutan | orangutan | primate | 1.2,1.2 | b8582a,6a3018 | 1-2 | climb |
lemur | lemur|sifaka|aye-aye | primate | 0.5,0.4 | 8a8a88,f0f0ec | 3-10 | climb |
baboon | baboon|gelada|mandrill | primate | 1.0,0.8 | 8a7a5a,c8805a | 6-20 | graze | p
koala | koala | quad | 0.7,0.6 | 9a9a98,e8e4de | 1-1 | climb |
platypus | platypus | quad | 0.5,0.15 | 5a3e2a,8a6a4a | 1-1 | swim | av
wombat | wombat | quad | 1.0,0.5 | 7a6a58,5a4c3e | 1-1 | burrow | n
emu | \bemus?\b|rhea | bird | 1.7,1.9 | 4a3e34,2a2420 | 2-6 | graze |
cassowary | cassowar | bird | 1.6,1.7 | 1a1a1a,2a50c0 | 1-1 | browse | p
echidna | echidna | quad | 0.4,0.2 | 3a2e24,e8dcc0 | 1-1 | small | n
dingo | dingo | quad | 1.2,0.6 | d0904a,f0e0c8 | 2-6 | hunt |
hippopotamus | hippo | quad | 4.0,1.5 | 7a6a70,d0a090 | 3-12 | graze | pa
okapi | okapi | quad | 2.0,1.5 | 4a2a20,f0ece4 | 1-1 | browse | r
pangolin | pangolin | quad | 0.8,0.3 | 8a6a40,5a4428 | 1-1 | small | n
giant anteater | anteater|tamandua | quad | 2.0,0.9 | 4a4440,e8e4dc | 1-1 | small |
mongoose | mongoose | quad | 0.5,0.2 | 8a7a62,5a4a3a | 1-4 | hunt |
african wild dog | wild dog|painted dog|dhole | quad | 1.1,0.7 | 6a5030,e0c890 | 4-12 | hunt |
crow | \bcrows?\b|jackdaw|rook\b | bird | 0.45,0.3 | 1a1a1e,3a3a44 | 2-10 | flock |
pigeon | pigeon|\bdoves?\b | bird | 0.33,0.25 | 8a8a98,c890a0 | 4-20 | flock |
gull | \bgulls?\b|kittiwake | soar | 0.6,0.35 | f4f4f0,8a8e94 | 3-20 | soar | a
falcon | falcon|peregrine|kestrel|merlin | soar | 0.45,0.3 | 5a6070,e8dcc8 | 1-1 | soar |
crane | \bcranes?\b | wader | 1.3,1.4 | c8c8c8,c01a1a | 2-10 | graze |
pelican | pelican | wader | 1.6,1.2 | f4f0ea,e8b040 | 3-12 | swim | a
albatross | albatross | soar | 1.0,0.4 | f4f4f0,3a3a3e | 1-2 | soar | a
mouse | \bmice\b|\bmouse\b | quad | 0.12,0.07 | 9a7a5a,e8dcc8 | 2-6 | small | n
vole | (?<!water )vole | quad | 0.15,0.08 | 6a5040,a08a70 | 2-6 | small |
weasel | weasel|stoat|ermine|\bmink\b|ferret|polecat | quad | 0.35,0.12 | 8a5a30,f4ece0 | 1-1 | hunt | w
marmot | marmot|woodchuck|groundhog | quad | 0.6,0.35 | 8a6a4a,c8a880 | 2-6 | burrow |
prairie dog | prairie dog | quad | 0.4,0.3 | b08a5a,e0c8a0 | 6-20 | burrow |
toad | \btoads?\b|spadefoot | frog | 0.15,0.1 | 7a6040,c8b890 | 1-3 | hop | n
newt | newt | lizard | 0.15,0.05 | 4a5030,f07020 | 1-3 | small | a
axolotl | axolotl | lizard | 0.25,0.08 | f0b8c0,e06080 | 1-3 | swim | ar
caiman | caiman | croc | 2.2,0.4 | 3a3e2a,8a8a6a | 1-4 | hunt | ha
pig | (?<!wild )\bpigs?\b|domestic pig | quad | 1.2,0.8 | e8b0a0,d89a8a | 2-6 | graze |
yak | \byaks?\b | quad | 2.8,1.8 | 2a2420,e8e4dc | 3-12 | graze | pw
water buffalo | water buffalo|carabao | quad | 2.8,1.6 | 3a3a3e,5a5a60 | 3-10 | graze | pa
donkey | donkey|\bass\b|onager|kiang|wild ass | quad | 1.8,1.3 | 8a8478,e8e4dc | 2-6 | graze |
"""

PLANS = ['quad', 'bird', 'wader', 'soar', 'bat', 'primate', 'hop', 'lizard', 'snake', 'croc', 'turtle', 'frog', 'fish', 'shark',
         'ray', 'eel', 'octopus', 'jelly', 'dolphin', 'whale', 'seal', 'crab', 'slug', 'bug', 'moth']
WAYS = ['graze', 'browse', 'small', 'burrow', 'climb', 'hop', 'flock', 'fly', 'soar', 'swim', 'school', 'bottom', 'swarm', 'hunt', 'scav', 'prey']
FLAGS = {'n': 1, 'd': 2, 'h': 4, 'p': 8, 'v': 16, 'r': 32, 'a': 64, 's': 128, 'g': 256, 'w': 512}

# Underground creatures (v58): spawned in caves by depth and cave type (Gen::spawnCave), not by biome.
# name | plan | len,height | c1,c2 | group | way | flags | layers lo-hi | habitat | hp,damage,temper
# layers: 0 the shallow ground (0-150 down), 1 to 600, 2 to 1200, 3 to 1800, 4 to 2400, 5 to the floor.
# habitat letters (Gen::CMOB_*): f flyer caves, a wet (pools, streams), u fungal, c cold, h hot, x crystal, b beast lairs,
# * anywhere; n: many more in nests and infested caves.
CAVE = r"""
# ---- the shallow ground: burrowers, worms, small things
mole | quad | 0.35,0.2 | 3a3436,c89a8a | 1-1 | burrow | | 0-0 | * | 6,1,SKITTISH
star-nosed mole | quad | 0.4,0.2 | 2a2426,e07a8a | 1-2 | burrow | | 0-1 | a* | 6,1,SKITTISH
naked mole-rat | quad | 0.3,0.15 | e0a8a0,c08880 | 4-12 | burrow | | 0-1 | *n | 3,1,SKITTISH
badger | quad | 0.9,0.4 | 6a6a6a,f0f0f0 | 1-3 | burrow | p | 0-0 | * | 18,6,NEUTRAL
cave rat | quad | 0.4,0.2 | 5a4e44,a08a7a | 2-6 | small | | 0-2 | *n | 4,1,SKITTISH
earthworm | snake | 0.3,0.05 | c07a6a,a05a4e | 3-10 | burrow | | 0-0 | * | 1,0,PASSIVE
giant earthworm | snake | 3.0,0.5 | c0786a,8a4e44 | 1-2 | burrow | | 0-1 | *u | 40,0,PASSIVE
cave cricket | bug | 0.5,0.4 | b09a70,6a5a40 | 3-10 | hop | | 0-2 | * | 4,0,SKITTISH
giant pill bug | bug | 1.0,0.5 | 7a7a80,4a4a52 | 1-4 | small | | 0-2 | ua | 20,0,PASSIVE
giant millipede | bug | 2.0,0.3 | 3a1e14,c06020 | 1-1 | small | pv | 0-2 | u | 25,5,NEUTRAL
horseshoe bat | bat | 0.1,0.05 | 6a5444,8a7058 | 6-20 | fly | | 0-1 | f | 3,0,FLYING
long-eared bat | bat | 0.12,0.05 | 8a6a50,a88a70 | 4-12 | fly | | 0-2 | f | 3,0,FLYING
blind cave fish | fish | 0.3,0.1 | f0d8d0,e0b0b0 | 3-8 | school | a | 0-4 | a | 3,0,SWIMMING
cave salamander | lizard | 0.5,0.15 | e6c0c0,f09a9a | 1-3 | swim | a | 0-3 | a | 3,0,SKITTISH
ice beetle | bug | 0.8,0.45 | 99ccf2,4c7399 | 2-4 | hunt | h | 0-4 | c | 18,6,HOSTILE
# ---- layers 1-2: giant beetles, ant colonies, hunters
giant dung beetle | bug | 1.0,0.6 | 2a2420,4a3a2a | 1-2 | small | | 1-2 | b* | 25,0,PASSIVE
giant rhinoceros beetle | bug | 1.6,0.8 | 3a2414,6a4a2a | 1-1 | small | p | 1-3 | ub | 45,8,NEUTRAL
giant stag beetle | bug | 1.4,0.7 | 4a2416,8a4a24 | 1-2 | small | p | 1-2 | b | 35,9,NEUTRAL
bombardier beetle | bug | 0.9,0.5 | d07a20,1a2a3a | 1-3 | small | p | 1-3 | h* | 18,7,NEUTRAL
giant ant worker | bug | 1.0,0.5 | 6a2a14,3a1a0a | 3-8 | swarm | p | 1-3 | bn | 15,4,NEUTRAL
giant ant soldier | bug | 1.4,0.7 | 7a2010,2a0e06 | 1-4 | hunt | h | 1-3 | bn | 30,9,HOSTILE
cave spider | bug | 0.9,0.5 | 2e2828,8c1a1a | 2-5 | hunt | hv | 1-3 | bn | 14,7,HOSTILE
giant centipede | bug | 2.4,0.35 | 8a2a10,e0a030 | 1-1 | hunt | hv | 1-3 | bau | 35,11,HOSTILE
giant scorpion | bug | 1.6,0.6 | 6a4a24,2a1a10 | 1-2 | hunt | hv | 1-4 | hb | 40,12,HOSTILE
glow-worm | slug | 0.15,0.05 | 60e0a0,a0f0c0 | 6-20 | small | g | 1-2 | ua | 1,0,PASSIVE
olm | lizard | 0.3,0.06 | f0c8c0,e09090 | 1-3 | swim | a | 1-3 | a | 3,0,SKITTISH
fungal crawler | bug | 1.0,0.5 | 8c6699,66e6b2 | 1-3 | hunt | hg | 1-4 | u | 16,6,HOSTILE
crystal mite | bug | 0.35,0.25 | bf8cf2,e6d9ff | 3-8 | swarm | hg | 1-4 | x | 4,3,HOSTILE
cave stalker | quad | 1.8,1.6 | 26262e,b2d9f2 | 1-1 | hunt | h | 1-3 | b | 50,15,HOSTILE
# ---- layers 2-3
giant cave mantis | bug | 2.0,1.4 | b0c8b8,6a8a7a | 1-1 | hunt | h | 2-3 | ub | 45,13,HOSTILE
giant cockroach | bug | 1.2,0.4 | 6a3a1a,a06a30 | 3-10 | swarm | | 2-3 | *n | 12,2,SKITTISH
rock worm | snake | 4.0,0.8 | 6a6460,4a4440 | 1-1 | burrow | p | 2-4 | * | 80,12,NEUTRAL
crystal beetle | bug | 1.0,0.6 | a080e0,e0d0ff | 2-5 | small | gp | 2-4 | x | 30,6,NEUTRAL
spore moth | moth | 1.2,0.4 | a09070,e0d0a0 | 2-6 | swarm | g | 2-3 | uf | 6,0,FLYING
giant tick | bug | 0.8,0.6 | 4a2a20,8a5a40 | 1-3 | hunt | h | 1-3 | bau | 18,6,HOSTILE
giant leech | slug | 1.5,0.2 | 2a2a1e,6a3a28 | 1-2 | hunt | ha | 1-3 | a | 20,6,HOSTILE
magma slug | slug | 1.0,0.4 | 331e1a,ff7319 | 1-3 | hunt | hg | 2-5 | h | 20,10,HOSTILE
# ---- layers 3-4
giant termite soldier | bug | 1.6,0.8 | e0c890,7a3a10 | 2-6 | hunt | h | 3-4 | bn | 35,10,HOSTILE
giant termite queen | bug | 5.0,1.6 | f0e0c0,a06a30 | 1-1 | small | r | 3-4 | n | 200,0,PASSIVE
lava beetle | bug | 1.2,0.6 | 2a1a14,ff6a10 | 1-3 | small | gp | 3-5 | h | 40,10,NEUTRAL
ash crawler | bug | 1.8,0.4 | 5a5450,a09a90 | 1-3 | hunt | h | 3-4 | h | 40,11,HOSTILE
deep stalker | quad | 2.2,1.6 | 1a1a20,a0d0f0 | 1-1 | hunt | h | 3-5 | b | 80,20,HOSTILE
giant cave snail | slug | 1.6,1.2 | b0a890,6a5a48 | 1-3 | small | | 3-4 | ua | 50,0,PASSIVE
blind cave crab | crab | 1.0,0.5 | f0ece0,d0c0b0 | 1-4 | bottom | p | 2-4 | a | 25,6,NEUTRAL
# ---- layer 5 and the hot deep
ember wyrm | snake | 10.0,1.6 | 3a1a10,ff7a20 | 1-1 | hunt | hgr | 5-5 | h | 300,30,HOSTILE
obsidian beetle | bug | 1.6,0.8 | 1a141e,6a4aa0 | 1-3 | small | p | 4-5 | hx | 70,14,NEUTRAL
magma eel | eel | 2.5,0.4 | 2a1410,ff8a20 | 1-2 | hunt | hg | 4-5 | h | 50,14,HOSTILE
ancient giant mole | quad | 4.0,2.0 | 2a2426,e08a8a | 1-1 | burrow | pr | 4-5 | * | 220,24,NEUTRAL
deep crystal mite | bug | 0.5,0.3 | c090ff,ffffff | 8-20 | swarm | hg | 4-5 | xn | 6,3,HOSTILE
"""
LAYERS = [(0, 150), (150, 600), (600, 1200), (1200, 1800), (1800, 2400), (2400, 3100)]
HAB = {'f': 1, 'a': 2, 'u': 4, 'c': 8, 'h': 16, 'x': 32, 'b': 64, '*': 128, 'n': 256}


def parse_cave():
    out = []
    for line in CAVE.strip().split('\n'):
        line = line.strip()
        if not line or line.startswith('#'): continue
        f = [x.strip() for x in re.split(r'\s*\|\s*', line)]
        name, plan, size, cols, grp, way, flags, lay, hab, st = f
        L, H = [float(v) for v in size.split(',')]
        c1, c2 = cols.split(',')
        lo, hi = [int(v) for v in grp.split('-')]
        assert plan in PLANS and way in WAYS, name
        fl = 0
        for ch in flags: fl |= FLAGS[ch]
        a, b = [int(v) for v in lay.split('-')]
        hm = 0
        for ch in hab: hm |= HAB[ch]
        hp, dmg, tm = st.split(',')
        out.append(dict(name=name, match=None, plan=plan, L=L, H=H, c1=int(c1, 16), c2=int(c2, 16), lo=lo, hi=hi, way=way, fl=fl,
                        dLo=LAYERS[a][0], dHi=LAYERS[b][1], hab=hm, st=(int(hp), int(dmg), tm)))
    return out


# Surface insects and other small things (v59), not tied to a biome: by the climate (temperature T and moisture M,
# 0..1, the generator's scales), on dry land, out of the cold season. A little bigger than life so they can be seen.
# name | plan | len,height | c1,c2 | group | way | flags | Tlo-Thi | Mlo-Mhi | hp,damage,temper
SURFACE_BUGS = r"""
grasshopper | bug | 0.3,0.2 | 6a9a3a,a0c060 | 2-6 | hop | | 0.3-0.9 | 0.1-0.7 | 2,0,SKITTISH
field cricket | bug | 0.25,0.15 | 2a2420,6a4a2a | 2-5 | hop | n | 0.35-0.95 | 0.2-0.8 | 2,0,SKITTISH
ladybird | bug | 0.15,0.12 | d02a1a,1a1a1a | 2-6 | small | s | 0.3-0.8 | 0.3-0.9 | 1,0,PASSIVE
ground beetle | bug | 0.3,0.15 | 2a1e3a,5a3a7a | 1-3 | small | n | 0.2-0.9 | 0.3-1.0 | 3,0,SKITTISH
stag beetle | bug | 0.6,0.3 | 4a2a16,8a4a24 | 1-1 | small | dp | 0.4-0.8 | 0.4-1.0 | 6,3,NEUTRAL
rhinoceros beetle | bug | 0.7,0.35 | 3a2414,7a5030 | 1-1 | small | p | 0.65-1.0 | 0.5-1.0 | 8,3,NEUTRAL
scarab beetle | bug | 0.4,0.25 | 2a7a4a,a0d070 | 1-3 | small | | 0.55-1.0 | 0.0-0.5 | 3,0,PASSIVE
dung beetle | bug | 0.3,0.2 | 1a1a1a,3a3020 | 1-2 | small | | 0.5-1.0 | 0.1-0.6 | 3,0,PASSIVE
praying mantis | bug | 0.5,0.4 | 6aa04a,a0d070 | 1-1 | hunt | p | 0.5-1.0 | 0.3-0.9 | 4,2,NEUTRAL
stick insect | bug | 0.6,0.1 | 7a6a3a,5a7a3a | 1-1 | small | | 0.55-1.0 | 0.5-1.0 | 2,0,PASSIVE
wolf spider | bug | 0.3,0.15 | 5a4a3a,8a7a60 | 1-1 | hunt | nv | 0.3-1.0 | 0.1-0.9 | 4,2,NEUTRAL
ant column | bug | 0.15,0.08 | 7a2a14,3a1a0a | 10-30 | swarm | p | 0.3-1.0 | 0.1-0.9 | 1,1,NEUTRAL
desert scorpion | bug | 0.3,0.12 | c0a060,6a5030 | 1-1 | hunt | nhv | 0.65-1.0 | 0.0-0.3 | 4,4,HOSTILE
jungle centipede | bug | 0.6,0.1 | a02a14,e0a030 | 1-1 | hunt | nv | 0.7-1.0 | 0.5-1.0 | 6,5,NEUTRAL
millipede | bug | 0.4,0.1 | 2a1e1a,8a4a20 | 1-2 | small | | 0.3-1.0 | 0.5-1.0 | 3,0,PASSIVE
woodlouse | bug | 0.15,0.08 | 6a6a70,9a9aa0 | 2-6 | small | n | 0.2-0.9 | 0.5-1.0 | 1,0,PASSIVE
earwig | bug | 0.15,0.06 | 6a3a1a,a06a30 | 1-4 | small | n | 0.3-0.8 | 0.4-1.0 | 1,0,PASSIVE
garden snail | slug | 0.2,0.15 | a08060,c0a888 | 1-3 | small | n | 0.25-0.85 | 0.5-1.0 | 2,0,PASSIVE
bumblebee | moth | 0.2,0.15 | e8b020,1a1a1a | 1-4 | swarm | sp | 0.2-0.75 | 0.3-0.9 | 1,1,NEUTRAL
hornet | moth | 0.25,0.15 | d0a020,6a2a10 | 2-6 | swarm | spv | 0.4-0.9 | 0.2-0.9 | 3,4,NEUTRAL
dragonfly | moth | 0.4,0.1 | 3a8ad0,2a5a8a | 1-3 | swarm | s | 0.3-1.0 | 0.6-1.0 | 1,0,FLYING
locust swarm | moth | 0.3,0.2 | b0a060,7a6a3a | 15-40 | swarm | r | 0.6-1.0 | 0.0-0.4 | 1,0,FLYING
cicada | moth | 0.3,0.15 | 5a6a3a,9ab070 | 1-3 | swarm | s | 0.5-1.0 | 0.2-0.9 | 1,0,FLYING
paper wasp | moth | 0.25,0.12 | e0c020,3a2a10 | 2-6 | swarm | spv | 0.35-0.95 | 0.1-0.8 | 2,3,NEUTRAL
water strider | bug | 0.3,0.06 | 4a4a3a,8a8a6a | 2-6 | small | s | 0.3-0.95 | 0.75-1.0 | 1,0,SKITTISH
termite column | bug | 0.15,0.08 | e0d0b0,a06a30 | 10-30 | swarm | | 0.7-1.0 | 0.2-0.9 | 1,1,NEUTRAL
# ---- the giant ones: rare, wild, dangerous
cochineal bug | bug | 0.25,0.12 | e8e0e0,a01020 | 3-8 | small | | 0.6-1.0 | 0.0-0.4 | 1,0,PASSIVE
lac bug | bug | 0.25,0.12 | b04a20,e09040 | 3-8 | small | | 0.65-1.0 | 0.4-1.0 | 1,0,PASSIVE
silkworm moth | moth | 0.4,0.2 | f0ece0,c0b8a0 | 1-3 | swarm | n | 0.45-0.85 | 0.4-0.9 | 2,0,FLYING
giant beetle | bug | 1.4,0.7 | 2a2a3a,6a5a8a | 1-1 | small | rp | 0.4-1.0 | 0.3-1.0 | 40,8,NEUTRAL
giant ant | bug | 1.2,0.6 | 6a1a0a,2a0a04 | 3-6 | hunt | rh | 0.45-1.0 | 0.1-0.9 | 25,7,HOSTILE
giant mantis | bug | 1.8,1.4 | 5a9a3a,a0d070 | 1-1 | hunt | rh | 0.55-1.0 | 0.4-1.0 | 45,12,HOSTILE
giant centipede | bug | 2.2,0.3 | 8a1a0a,e0a030 | 1-1 | hunt | rhv | 0.65-1.0 | 0.5-1.0 | 35,11,HOSTILE
giant desert scorpion | bug | 1.6,0.6 | c0a060,6a5030 | 1-1 | hunt | rhv | 0.65-1.0 | 0.0-0.3 | 40,12,HOSTILE
giant dragonfly | moth | 1.5,0.3 | 2a8ab0,6ac0e0 | 1-1 | swarm | r | 0.4-1.0 | 0.7-1.0 | 10,2,FLYING
"""


def parse_bugs():
    out = []
    for line in SURFACE_BUGS.strip().split('\n'):
        line = line.strip()
        if not line or line.startswith('#'): continue
        f = [x.strip() for x in re.split(r'\s*\|\s*', line)]
        name, plan, size, cols, grp, way, flags, tr, mr, st = f
        L, H = [float(v) for v in size.split(',')]
        c1, c2 = cols.split(',')
        lo, hi = [int(v) for v in grp.split('-')]
        assert plan in PLANS and way in WAYS, name
        fl = 0
        for ch in flags: fl |= FLAGS[ch]
        hp, dmg, tm = st.split(',')
        out.append(dict(name=name, match=None, plan=plan, L=L, H=H, c1=int(c1, 16), c2=int(c2, 16), lo=lo, hi=hi, way=way, fl=fl,
                        T=[float(v) for v in tr.split('-')], M=[float(v) for v in mr.split('-')], st=(int(hp), int(dmg), tm)))
    return out

# extra placements the descriptions leave out: (species, biome enums, weight)
EXTRA = [('chicken', ['BI_MEADOW', 'BI_FLOWER_MEADOW', 'BI_FOREST', 'BI_OAK_SAVANNA', 'BI_ASPEN_PARKLAND'], 1.0),
         ('sturgeon', ['BI_RIVER_FLOODPLAIN', 'BI_BOREAL_FLOODPLAIN', 'BI_ESTUARY_FLATS', 'BI_COLD_OCEAN'], 0.3),
         ('cobra', ['BI_TROPICAL_DRY_FOREST', 'BI_MONSOON_FOREST', 'BI_SAVANNA', 'BI_THORNBUSH', 'BI_TERRACED_HILLS'], 0.5),
         ('chameleon', ['BI_TROPICAL_RAINFOREST', 'BI_CLOUD_FOREST', 'BI_TROPICAL_DRY_FOREST', 'BI_SPICE_FOREST'], 0.5),
         ('komodo dragon', ['BI_VOLCANIC_ISLAND', 'BI_TROPICAL_DRY_FOREST'], 0.3),
         ('gorilla', ['BI_CLOUD_FOREST', 'BI_TROPICAL_RAINFOREST', 'BI_LOWLAND_JUNGLE'], 0.4),
         ('chimpanzee', ['BI_TROPICAL_RAINFOREST', 'BI_LOWLAND_JUNGLE', 'BI_MONSOON_FOREST'], 0.5),
         ('orangutan', ['BI_TROPICAL_SWAMP', 'BI_LOWLAND_JUNGLE', 'BI_KERANGAS'], 0.4),
         ('koala', ['BI_WARM_FOREST', 'BI_FERN_GULLY', 'BI_SUBTROPICAL_EVERGREEN'], 0.6),
         ('pelican', ['BI_ESTUARY_FLATS', 'BI_SALT_MARSH', 'BI_MANGROVE', 'BI_TROPICAL_COAST', 'BI_MANGROVE_DELTA', 'BI_LAGOON_COAST', 'BI_TROPICAL_LAGOON'], 0.6),
         ('platypus', ['BI_FERN_GULLY', 'BI_WARM_FOREST', 'BI_RIPARIAN_WOODLAND'], 0.3),
         ('wombat', ['BI_WARM_FOREST', 'BI_WARM_HEATH', 'BI_FERN_GULLY'], 0.5),
         ('cassowary', ['BI_TROPICAL_RAINFOREST', 'BI_CLOUD_FOREST'], 0.3),
         ('hippopotamus', ['BI_SAVANNA', 'BI_FLOODED_GRASSLAND', 'BI_WARM_FLOODPLAIN', 'BI_RIVER_FLOODPLAIN'], 0.6),
         ('okapi', ['BI_TROPICAL_RAINFOREST', 'BI_LOWLAND_JUNGLE'], 0.3),
         ('african wild dog', ['BI_SAVANNA', 'BI_TREE_SAVANNA', 'BI_BAOBAB_SAVANNA', 'BI_THORNBUSH'], 0.4),
         ('albatross', ['BI_COLD_OCEAN', 'BI_POLAR_COAST', 'BI_SEA_STACK_COAST', 'BI_SKELETON_COAST'], 0.4),
         ('weasel', ['BI_FOREST', 'BI_MEADOW', 'BI_HEDGEROW', 'BI_TUNDRA', 'BI_TAIGA'], 0.4),
         ('axolotl', ['BI_CALDERA_LAKE', 'BI_TROPICAL_HIGHLAND', 'BI_CENOTE_JUNGLE'], 0.3),
         ('yak', ['BI_ALPINE', 'BI_ALPINE_TUNDRA', 'BI_HIGHLAND', 'BI_COOL_STEPPE', 'BI_COLD_DESERT'], 0.8),
         ('donkey', ['BI_SEMI_DESERT', 'BI_OLIVE_HILLS', 'BI_WARM_STEPPE', 'BI_MEDITERRANEAN'], 0.4),
         ('pig', ['BI_HEDGEROW', 'BI_COPPICE_WOOD', 'BI_OAK_SAVANNA'], 0.6),
         ('herring', ['BI_COLD_OCEAN', 'BI_CONTINENTAL_SHELF', 'BI_KELP_FOREST', 'BI_FJORDLAND'], 1.0),
         ('cod', ['BI_COLD_OCEAN', 'BI_CONTINENTAL_SHELF', 'BI_COLD_KELP_COAST'], 0.8),
         ('salmon', ['BI_FJORDLAND', 'BI_BOREAL_FLOODPLAIN', 'BI_TEMPERATE_RAINFOREST'], 0.6),
         ('gorilla', ['BI_BAMBOO_HIGHLAND'], 0.3),
         # (kinds no biome description names, or only names in a biome too rare or watery for them to turn up)
         ('llama', ['BI_PARAMO', 'BI_ALPINE', 'BI_HIGHLAND', 'BI_COOL_STEPPE', 'BI_TROPICAL_HIGHLAND', 'BI_SUBALPINE_MEADOW'], 1.0),
         ('skunk', ['BI_FOREST', 'BI_MIXED_FOREST', 'BI_MEADOW', 'BI_TALLGRASS_PRAIRIE', 'BI_SHORTGRASS_PRAIRIE', 'BI_HEDGEROW', 'BI_MAPLE_FOREST'], 0.5),
         ('jellyfish', ['BI_WARM_OCEAN', 'BI_COLD_OCEAN', 'BI_SHALLOW_SEA', 'BI_CONTINENTAL_SHELF', 'BI_TROPICAL_LAGOON', 'BI_LAGOON_COAST', 'BI_CORAL_REEF', 'BI_KELP_FOREST'], 1.0),
         # (sea and river life the descriptions leave out)
         ('swordfish', ['BI_WARM_OCEAN', 'BI_CONTINENTAL_SHELF', 'BI_SEAMOUNT', 'BI_COLD_OCEAN'], 0.5),
         ('tiger shark', ['BI_WARM_OCEAN', 'BI_CORAL_REEF', 'BI_WARM_REEF', 'BI_CORAL_ATOLL', 'BI_TROPICAL_LAGOON'], 0.5),
         ('bull shark', ['BI_JUNGLE_RIVER', 'BI_MANGROVE', 'BI_MANGROVE_DELTA', 'BI_ESTUARY_FLATS', 'BI_WARM_OCEAN'], 0.4),
         ('mako', ['BI_WARM_OCEAN', 'BI_COLD_OCEAN', 'BI_CONTINENTAL_SHELF'], 0.3),
         ('whale shark', ['BI_WARM_OCEAN', 'BI_CORAL_REEF', 'BI_SEAMOUNT'], 0.25),
         ('electric eel', ['BI_JUNGLE_RIVER', 'BI_FLOODED_FOREST', 'BI_TROPICAL_SWAMP'], 0.6),
         ('box jellyfish', ['BI_WARM_OCEAN', 'BI_CORAL_REEF', 'BI_WARM_REEF', 'BI_CORAL_ATOLL', 'BI_TROPICAL_LAGOON', 'BI_MANGROVE'], 0.6),
         ('man o\' war', ['BI_WARM_OCEAN', 'BI_SHALLOW_SEA', 'BI_CONTINENTAL_SHELF'], 0.5),
         ('lionfish', ['BI_CORAL_REEF', 'BI_WARM_REEF', 'BI_CORAL_ATOLL'], 0.8),
         ('gar', ['BI_BAYOU', 'BI_CYPRESS_SWAMP', 'BI_WARM_FLOODPLAIN', 'BI_RIVER_FLOODPLAIN', 'BI_MARSH'], 0.8),
         ('water snake', ['BI_MARSH', 'BI_TEMPERATE_SWAMP', 'BI_RIVER_FLOODPLAIN', 'BI_WARM_FLOODPLAIN'], 0.5),
         ('sea snake', ['BI_CORAL_REEF', 'BI_WARM_REEF', 'BI_TROPICAL_LAGOON', 'BI_MANGROVE'], 0.5),
         ('barracuda', ['BI_WARM_OCEAN', 'BI_CORAL_REEF', 'BI_WARM_REEF', 'BI_CORAL_ATOLL', 'BI_TROPICAL_LAGOON'], 0.6),
         ('penguin', ['BI_POLAR_COAST', 'BI_FROZEN_SEA', 'BI_COLD_KELP_COAST', 'BI_SKELETON_COAST', 'BI_ROCKY_INTERTIDAL'], 2.0),
         ('emperor penguin', ['BI_POLAR_COAST', 'BI_FROZEN_SEA', 'BI_ICE_SHEET'], 1.0),
         ('gila monster', ['BI_DESERT', 'BI_SEMI_DESERT', 'BI_JOSHUA_SCRUB', 'BI_SAGEBRUSH', 'BI_DESERT_CANYONS', 'BI_RED_ROCK'], 0.5),
         ('poison dart frog', ['BI_TROPICAL_RAINFOREST', 'BI_CLOUD_FOREST', 'BI_KARST_JUNGLE', 'BI_CENOTE_JUNGLE', 'BI_VOLCANIC_JUNGLE', 'BI_JUNGLE_RIVER'], 2.0)]


def parse():
    out = []
    for line in CATALOG.strip().split('\n'):
        line = line.strip()
        if not line or line.startswith('#'): continue
        f = [x.strip() for x in re.split(r'\s\|\s|\s\|$', line)]
        name, match, plan, size, cols, grp, way = f[:7]
        flags = f[7] if len(f) > 7 else ''
        L, H = [float(v) for v in size.split(',')]
        c1, c2 = cols.split(',')
        lo, hi = [int(v) for v in grp.split('-')]
        assert plan in PLANS, (name, plan)
        assert way in WAYS, (name, way)
        fl = 0
        for ch in flags: fl |= FLAGS[ch]
        if plan in ('bug', 'moth', 'slug'): L, H = max(L, 0.25), max(H, 0.12)  # (big enough to see in a block world)
        out.append(dict(name=name, match=re.compile(match, re.I), plan=plan, L=L, H=H, c1=int(c1, 16), c2=int(c2, 16), lo=lo, hi=hi, way=way, fl=fl))
    return out


def stats(sp):
    # speed, health, damage and temper from the body, the way of life and the flags
    L, H, plan, way, fl = sp['L'], sp['H'], sp['plan'], sp['way'], sp['fl']
    mass = L * max(H, 0.1) * max(min(L, H), 0.1)  # (a rough bulk, blocks cubed)
    hp = int(max(1, min(400, 2 + 18 * mass ** 0.75)))
    if plan in ('moth', 'bug', 'slug'): hp = max(1, min(hp, 3))
    spd = {'quad': 4 + 4 * min(1.5, L / 1.5), 'bird': 3, 'wader': 2.5, 'soar': 9, 'bat': 6, 'primate': 5, 'hop': 7, 'lizard': 3, 'snake': 2,
           'croc': 3.5, 'turtle': 0.8, 'frog': 2.5, 'fish': 3, 'shark': 6, 'ray': 3, 'eel': 2, 'octopus': 2, 'jelly': 0.6, 'dolphin': 8,
           'whale': 5, 'seal': 5, 'crab': 1.5, 'slug': 0.2, 'bug': 1.0, 'moth': 2.5}[plan]
    if way in ('graze', 'prey') and plan == 'quad': spd *= 1.15  # (prey runs)
    if 'cheetah' in sp['name'] or 'pronghorn' in sp['name']: spd = 16
    if plan in ('turtle',) and 'tortoise' in sp['name']: spd = 0.4
    dmg = 0
    if way in ('hunt', 'scav') or fl & (4 | 8 | 16):
        dmg = int(max(1, min(35, 3 + 6 * mass ** 0.5)))
        if fl & 16: dmg = max(dmg, 6)  # (venom)
    if fl & 4: tm = 'HOSTILE'
    elif fl & (8 | 16) or way in ('hunt', 'scav'): tm = 'NEUTRAL'
    elif way in ('swim', 'school', 'bottom') or (fl & 64 and plan in ('fish', 'shark', 'ray', 'eel', 'octopus', 'jelly', 'dolphin', 'whale')): tm = 'SWIMMING'
    elif way in ('soar', 'fly', 'swarm') or plan in ('soar', 'bat', 'moth'): tm = 'FLYING'
    elif way == 'burrow': tm = 'BURROWING'
    elif way == 'graze' and sp['hi'] >= 5: tm = 'HERDING'
    elif way in ('small', 'flock', 'hop', 'browse', 'climb', 'graze'): tm = 'SKITTISH'
    else: tm = 'PASSIVE'
    if plan in ('slug', 'jelly') or (plan == 'bug' and not fl & 16): tm = 'PASSIVE'
    return round(spd, 1), hp, dmg, tm


def biome_texts(root):
    s = open(os.path.join(root, 'docs', 'biome_descriptions.md'), encoding='utf-8').read()
    parts = re.split(r'\n## ', s)
    res = []
    for p in parts[1:]:
        name = p.split('\n')[0].strip()
        m = re.search(r'\*?\*?(Animals|Fauna|Wildlife)[^:\n]*:\*?\*?\s*(.*?)(?:\n|Details:|\*\*[A-Z])', p, re.S)
        res.append((name, m.group(2) if m else ''))
    return res


def biome_enum(root):
    # the display names in BIOME_RULES and their enum names, to tie each description to its biome
    s = open(os.path.join(root, 'src', 'biomes.h'), encoding='utf-8').read()
    return {m.group(2).lower(): m.group(1) for m in re.finditer(r'\{(BI_[A-Z_0-9]+), "([^"]+)"', s)}


ALIASES = {'cool rainforest (temperate rainforest)': 'cool rainforest', 'flooded forest (varzea)': 'flooded forest', 'dune sea (erg)': 'dune sea',
           'rocky desert (hamada)': 'rocky desert', 'gravel desert (reg)': 'gravel desert', 'tropical heath (kerangas)': 'tropical heath',
           'badlands (temperate)': 'badlands', 'warm reef shallows': 'warm reef shallows', 'mushroom woods': 'mushroom woods'}


def main():
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
    cat = parse()
    ns = len(cat)
    texts = biome_texts(root)
    enums = biome_enum(root)
    rows = []  # (enum, species index, weight)
    unmatched = []
    for name, txt in texts:
        key = ALIASES.get(name.lower(), name.lower())
        en = enums.get(key)
        if not en:
            # loose match: the description heading's first words
            cands = [v for k, v in enums.items() if k.startswith(key.split(' (')[0]) or key.startswith(k)]
            en = cands[0] if cands else None
        if not en:
            unmatched.append(name); continue
        if not txt: continue
        seen = {}
        for i, sp in enumerate(cat):
            for m in sp['match'].finditer(txt):
                w = 1.0
                after = txt[m.end():m.end() + 45].lower()
                before = txt[max(0, m.start() - 25):m.start()].lower()
                if re.search(r'very common|abundant|extremely common|huge|dense|large herds|signature', after + before): w = 3.0
                elif re.search(r'\bcommon\b', after): w = 2.0
                if re.search(r'\brare\b|very rare|extremely rare|occasional', after + before): w = 0.25
                elif re.search(r'uncommon', after): w = 0.5
                seen[i] = max(seen.get(i, 0), w)
        # the more specific of overlapping kinds wins (an "arctic fox" is not also a plain "fox")
        names = {cat[i]['name'] for i in seen}
        for i in list(seen):
            n = cat[i]['name']
            if any(o != n and o.endswith(' ' + n) and o in names for o in names): del seen[i]
        for i, w in seen.items(): rows.append((en, i, w))
    if unmatched: print('no biome for:', unmatched, file=sys.stderr)

    def col(c): return '{%d, %d, %d}' % (c >> 16, (c >> 8) & 255, c & 255)
    o = ['// Generated by tools/mobs.py from docs/biome_descriptions.md: every animal the biomes are described with.',
         '#pragma once', '#include <cstdint>', '',
         'enum MobPlan : uint8_t { ' + ', '.join('MP_' + p.upper() for p in PLANS) + ', MP_N };',
         'enum MobWay : uint8_t { ' + ', '.join('MW_' + w.upper() for w in WAYS) + ', MW_N };',
         'enum MobFlag : uint16_t { MF_NIGHT = 1, MF_DUSK = 2, MF_HOSTILE = 4, MF_PROVOKED = 8, MF_VENOM = 16, MF_RARE = 32, MF_AQUATIC = 64, MF_SUMMER = 128, MF_GLOW = 256, MF_WHITE_WINTER = 512 };',
         '// The behaviour in one word, for the AI: passive (ignores you), skittish (flees), neutral (fights back when hit), hostile',
         '// (attacks on sight), herding (moves as a herd, flees together), burrowing (bolts to a hole), flying, swimming.',
         'enum MobTemper : uint8_t { MT_PASSIVE, MT_SKITTISH, MT_NEUTRAL, MT_HOSTILE, MT_HERDING, MT_BURROWING, MT_FLYING, MT_SWIMMING };',
         '// len, height: blocks (1 block = 1 m); c1 body, c2 belly or markings; speed: blocks a second at a run; hp: health',
         '// (the player has 100); damage: per bite or blow (0: harmless); flags: MF_*.',
         'struct Species { const char* name; uint8_t plan, way; float len, height; uint8_t c1[3], c2[3]; uint8_t groupLo, groupHi; uint16_t flags; float speed; uint16_t hp; uint8_t damage, temper; };',
         'inline const Species SPECIES[] = {']
    cave = parse_cave()
    bugs = parse_bugs()
    nc = ns + len(cave)
    cat = cat + cave + bugs
    for nm, ens, w in EXTRA:
        i = [k for k, sp in enumerate(cat) if sp['name'] == nm][0]
        for en in ens:
            if not any(r[0] == en and r[1] == i for r in rows): rows.append((en, i, w))
    for sp in cat:
        spd, hp, dmg, tm = stats(sp)
        if 'st' in sp:
            hp, dmg, tm = sp['st']
            if sp['plan'] == 'bug': spd = round(1.5 + 2 * min(sp['L'], 2.0), 1)  # (giant insects run)
            if sp['plan'] == 'snake' and sp['L'] > 2: spd = 2.5
        o.append('    {"%s", MP_%s, MW_%s, %.2ff, %.2ff, %s, %s, %d, %d, %d, %.1ff, %d, %d, MT_%s},' % (sp['name'], sp['plan'].upper(), sp['way'].upper(), sp['L'], sp['H'], col(sp['c1']), col(sp['c2']), sp['lo'], sp['hi'], sp['fl'], spd, hp, dmg, tm))
    o.append('};')
    o.append('constexpr int SPECIES_N = %d;' % len(cat))
    o.append('constexpr int SURFACE_SPECIES_N = %d;  // (then the underground ones, CAVE_MOBS)' % ns)
    o.append('struct BiomeMob { int16_t biome; uint16_t species; float weight; };')
    o.append('inline const BiomeMob BIOME_MOBS[] = {')
    for en, i, w in rows: o.append('    {%s, %d, %.2ff},  // %s' % (en, i, w, cat[i]['name']))
    o.append('};')
    o.append('// Underground: each kind, its depth below the ground (blocks), the cave habitats it lives in (bits: 1 flyer caves,')
    o.append('// 2 wet, 4 fungal, 8 cold, 16 hot, 32 crystal, 64 beast lairs, 128 anywhere; 256 swarms in nests and infested caves).')
    o.append('struct CaveMob { uint16_t species; int16_t depthLo, depthHi; uint16_t habitat; };')
    o.append('inline const CaveMob CAVE_MOBS[] = {')
    for i, sp in enumerate(cave): o.append('    {%d, %d, %d, %d},  // %s' % (ns + i, sp['dLo'], sp['dHi'], sp['hab'], sp['name']))
    o.append('};')
    o.append('constexpr int CAVE_MOBS_N = %d;' % len(cave))
    o.append('// Surface insects, by climate (Gen temperature and moisture 0..1) on dry land, not by biome.')
    o.append('struct SurfaceBug { uint16_t species; float tLo, tHi, mLo, mHi; };')
    o.append('inline const SurfaceBug SURFACE_BUGS[] = {')
    for i, sp in enumerate(bugs): o.append('    {%d, %.2ff, %.2ff, %.2ff, %.2ff},  // %s' % (nc + i, sp['T'][0], sp['T'][1], sp['M'][0], sp['M'][1], sp['name']))
    o.append('};')
    o.append('constexpr int SURFACE_BUGS_N = %d;' % len(bugs))
    open(os.path.join(root, 'src', 'mob_data.h'), 'w', encoding='utf-8').write('\n'.join(o) + '\n')
    # each creature's own drop (tools/uniques.py): src/unique_data.h for the game, tools/unique_icons.json for atlas.py
    import json, uniques
    un = uniques.parse()
    order, first = [], {}
    for i, sp in enumerate(cat):
        if sp['name'] not in first: first[sp['name']] = len(order); order.append(i)
    u = ['// Generated by tools/mobs.py from tools/uniques.py: each creature\'s own signature drop (item ID_UNIQUE + index).',
         '#pragma once', '#include <cstdint>',
         'struct UniqueDrop { const char* name; const char* use; const char* desc; uint16_t species; float chance; };',
         'inline const UniqueDrop UNIQUE_DROPS[] = {']
    icons = []
    for i in order:
        sp = cat[i]
        name, shape, use, desc = un[sp['name']]
        ch = 1.0 if sp['L'] >= 0.5 or sp['fl'] & 32 or i >= ns else 0.5  # (common small creatures: half the time)
        u.append('    {"%s", "%s", "%s", %d, %.1ff},' % (name, use, desc.replace('"', "'"), i, ch))
        c = lambda v: (v >> 16, (v >> 8) & 255, v & 255)
        icons.append({'name': name, 'shape': shape, 'c1': c(sp['c1']), 'c2': c(sp['c2'])})
    u.append('};')
    u.append('constexpr int UNIQUE_N = %d;' % len(order))
    u.append('inline const uint16_t UNIQUE_OF[] = {  // species -> its drop')
    u.append('    ' + ', '.join(str(first[sp['name']]) for sp in cat))
    u.append('};')
    open(os.path.join(root, 'src', 'unique_data.h'), 'w', encoding='utf-8').write('\n'.join(u) + '\n')
    json.dump(icons, open(os.path.join(root, 'tools', 'unique_icons.json'), 'w'), indent=0)
    used = {i for _, i, _ in rows}
    print('wrote src/mob_data.h: %d species (%d placed), %d biome entries' % (len(cat), len(used), len(rows)))
    for i, sp in enumerate(cat[:ns]):
        if i not in used: print('  unused:', sp['name'])
    print('  + %d underground kinds, %d surface insects' % (len(cave), len(bugs)))


if __name__ == '__main__':
    main()

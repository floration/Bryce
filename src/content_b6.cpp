// Tech tree chunk B6 (content.h): the gap fixes from the adversarial review (v104). The missing refined materials
// between raw ore and the late machines (tungsten powder, niobium, platinum, rare-earth oxide, the uranium fuel
// chain, zirconium, ferroalloys, pig iron, titanium tetrachloride), gases from the air, base chemicals (chlorine
// gas, hydrofluoric acid, phosphorus, benzene, phenol, ethylene), the electronics middle (polysilicon, dopants,
// photoresist, germanium, transistors, circuit boards, dry cells), latex and wood products, fruit and brewing,
// medicines, and a use for every world block and creature drop that had none. Items 5300-5399, blocks 4000-4009.
// Tree ids here are what the older chunks and tools/b5gen now refer to (wpowder, niobium, pigiron, cl2, ...).
#include "content.h"
#include "build.h"
#include "unique_data.h"
#include <cstring>
#include <deque>
#include <string>
#include <vector>

enum : int {
    WPOWDER = 5300, NIOBIUM, PLATINUM, REEOXIDE, THORIUM, YELLOWCAKE, UF6, ENRICHED, ZIRCON, ZIRCONIUM, CONTROLRODS, PLUTONIUM,
    HEAVYWATER, TRITIUM, PIGIRON, FERROMANG, FERROCHROME, FERROMOLY, TICL4, ROASTCU, CRYOLITE, SODIUM, HELIUM_RSV,
    NITROGEN, OXYGEN, ARGON, NEON, XENON, CL2, HF, PHOSPHORUS, KCLO3, BENZENE, PHENOL, ETHYLENE, ACRYLFIBRE, ARAMIDFIBRE,
    POLYSILICON, QUARTZCRYSTAL, DOPANTS, PHOTORESIST, GERMANIUM, TRANSISTORS, PCB, PHOSPHOR, DRYCELL, LATEX, LATEX_TAP,
    PINERESIN, CORK, HARDWOOD, BAMBOO, APPLEJUICE, DRIEDFRUIT, WORT, COCOMILK, PENMOULD, LAUDANUM, ASPIRIN, CATGUT, ORS,
    POPPY, ALUM, SPINDLE, PHOTOPLATE, PHOTOFILM, PLOUGH, PRICKLYPEAR, SPONGE, URCHINROE, LOTUSROOT, DRILLMUD,
};
enum : int { BK_LATEX_TAP = 4000 };

// older chunks' items (ids are stable: content.h)
constexpr int MERCURY = 5652, ZINC = 5640, NICKEL_I = 5644, COBALT_I = 5645, INDIUM = 5662, GEM_POLISHED = 5655, NECKLACE = 5625;
constexpr int SPIRITS = 5834, MORTAR = 5800, PHARMACY = 5828, BANDAGE = 5807, YARN = 5728, LINEN_THREAD = 5729, CLOTH = 5727;
constexpr int FLAX_FIBRE = 5902, COTTON_BOLLS = 5903, COTTON_THREAD = 5904, MORDANT = 5874, CARVED = 5885, PERFUME = 5889, GLUE = 5882;
constexpr int VENOM_ARROWS = 5774, DYE_RED = 5860, DYE_YELLOW = 5861, DYE_GREEN = 5863, DYE_PURPLE = 5864, DYE_ORANGE = 5867, DYE_BROWN = 5869;
constexpr int STILL = 5609, GRINDSTONE = 5610, WASH_PLANT = 5661, JEWEL_BENCH = 5688, GEM_WHEEL = 5689, CRUCIBLE = 5693, TANNING_PIT = 5879;
constexpr int KILN = 5070, RETORT = 5079, CAULDRON = 6205, CROCK = 6226, FRUITPRESS = 6251, DRYFRAME = 6256, BREWERY = 7015;
constexpr int FORGE = 6852, BLASTFURN = 7101, ROASTER = 7074, BRINEPOND = 7118, ELECTROLYSIS = 7416, ARCFURNACE = 7439;
constexpr int WELDER = 7442, TUBEBENCH = 7482, CHEMWORKS = 7540, FAB = 7544, AIRSEP = 7645, WELLS = 7725, BREEDER = 7706, ROCKETFUEL = 7630;
constexpr int TALLOW = 6232, BONEMEAL = 6233, FEED = 6318, BOILED_EGG = 6258, EGG = 6407, TROPHY = 6419, SLAG = 7075, PLASTER = 5135, ADOBE = 5164;
constexpr int ICE_BLOCK = 5005, FOSSIL_DISPLAY = 5220, SCAFFOLD = 5154, RAFT = 7141, REED_MAT = 5026, INSULATION = 6524, PARQUET = 5236;
constexpr int TABLE = 5202, CHAIR = 5201, WARDROBE = 5203, PIANO = 5241, FIREWORK = 5231, BOTTLE = 5105, ABRASIVE = 6910;
constexpr uint32_t METAL = 0xa8acb0, GASC = 0xd8e8f0, CHEMC = 0xe8e0c8;

static CItem withFood(CItem c, surv::Food f) { c.food = f; return c; }

static const CItem ITEMS[] = {
    // ---------------- refined rare metals and the nuclear chain ----------------
    cMat(WPOWDER, "wpowder", "Tungsten powder", IC_POWDER, 0x606068, "Scheelite or wolframite leached with acid and reduced: filaments, carbide and X-ray targets"),
    cMat(NIOBIUM, "niobium", "Niobium ingot", IC_INGOT, 0x9098b0, "Pyrochlore reduced with aluminium in the arc furnace: superconducting wire"),
    cMat(PLATINUM, "platinum", "Platinum ingot", IC_INGOT, 0xd8dce0, "Native platinum melted clean in the arc furnace: catalysts, fuel cells and contacts"),
    cMat(REEOXIDE, "reeoxide", "Rare-earth oxide", IC_POWDER, 0xd8c8b0, "Bastnasite, monazite or ionic clay leached with acid: magnets, lasers and phosphors"),
    cMat(THORIUM, "thorium", "Thorium nitrate", IC_POWDER, 0xe8e0d8, "Monazite's other prize: gas mantles, and a breeder turns it into fuel"),
    cMat(YELLOWCAKE, "yellowcake", "Yellowcake", IC_POWDER, 0xe0d040, "Uranium ore leached with sulfuric acid: the start of every fuel rod"),
    cMat(UF6, "uf6", "Uranium hexafluoride", IC_BOTTLE, 0xd8e8d0, "Yellowcake with hydrofluoric acid: a gas the centrifuges can enrich"),
    cMat(ENRICHED, "enricheu", "Enriched uranium", IC_LUMP, 0x60d060, "Spun up in the centrifuges: fuel rods for a fission plant"),
    cMat(ZIRCON, "zircon", "Zircon sand", IC_POWDER, 0xc8a890, "Heavy sand that comes with rutile, ilmenite and monazite: zirconium, and a hard abrasive"),
    cMat(ZIRCONIUM, "zirconium", "Zirconium", IC_INGOT, 0xa0a4a8, "Zircon reduced with magnesium: fuel cladding that lets neutrons through"),
    cMat(CONTROLRODS, "controlrods", "Control rods", IC_ROD, 0x8a8a90, "Silver, indium and boron: they soak up neutrons and keep a reactor tame"),
    cMat(PLUTONIUM, "plutonium", "Plutonium", IC_LUMP, 0x707a60, "Bred from spent fuel: warms a radioisotope generator for decades").stack(16),
    cMat(HEAVYWATER, "heavywater", "Heavy water", IC_BOTTLE, 0xc8d8f0, "Deuterium oxide, left behind by long electrolysis: moderates a reactor and feeds fusion"),
    cMat(TRITIUM, "tritium", "Tritium", IC_BOTTLE, 0xc0f0c0, "Heavy hydrogen made in the accelerator or a fusion blanket: fusion fuel").stack(16),
    // ---------------- iron and steel ----------------
    cMat(PIGIRON, "pigiron", "Pig iron", IC_INGOT, 0x4a4a50, "Cast iron from the blast furnace: cast into stoves and pans, blown to steel, or puddled to wrought iron"),
    cMat(FERROMANG, "ferromang", "Ferromanganese", IC_LUMP, 0x8a8078, "Manganese ore smelted with iron: tough manganese steel"),
    cMat(FERROCHROME, "ferrochrome", "Ferrochrome", IC_LUMP, 0x9a9ca8, "Chromite smelted with iron: chrome and stainless steels"),
    cMat(FERROMOLY, "ferromoly", "Ferromolybdenum", IC_LUMP, 0x8a8a98, "Molybdenite smelted with iron: chrome-moly steel"),
    cMat(TICL4, "ticl4", "Titanium tetrachloride", IC_BOTTLE, 0xe8e8d0, "Ilmenite or rutile roasted with coke in chlorine: reduced with magnesium it gives titanium"),
    cMat(ROASTCU, "roastcu", "Roasted copper ore", IC_LUMP, 0x7a4a3a, "Chalcopyrite roasted to drive off its sulfur: smelts to copper"),
    cMat(CRYOLITE, "cryolite", "Cryolite", IC_POWDER, 0xf0f0f8, "Fluorite, alumina and soda ash: dissolves alumina so it can be split cheaply"),
    cMat(SODIUM, "sodium", "Sodium", IC_LUMP, 0xd8d8c8, "Split from molten salt: sodium lamps, and a coolant for breeders").stack(16),
    // ---------------- gases from the air and base chemicals ----------------
    cMat(NITROGEN, "nitrogen", "Nitrogen", IC_BOTTLE, GASC, "Liquid air's largest part: cold for cryo pods, and ammonia").stack(16),
    cMat(OXYGEN, "oxygen", "Oxygen", IC_BOTTLE, 0xd0e0ff, "Bottled oxygen from liquid air: cutting torches, rockets and steel").stack(16),
    cMat(ARGON, "argon", "Argon", IC_BOTTLE, 0xe0d0f0, "An idle gas: fills lamps and shields welds").stack(16),
    cMat(NEON, "neongas", "Neon", IC_BOTTLE, 0xff8060, "A rare gas from liquid air: glows red in a sign").stack(16),
    cMat(XENON, "xenon", "Xenon", IC_BOTTLE, 0xc0d0ff, "The rarest gas in the air: bright lamps and ion beams").stack(16),
    cMat(CL2, "cl2", "Chlorine gas", IC_BOTTLE, 0xd8e890, "Split from salt: PVC, titanium, bleach and acids").stack(16),
    cMat(HF, "hf", "Hydrofluoric acid", IC_BOTTLE, 0xe0f0e0, "Fluorite and sulfuric acid: etches glass and silicon, and makes uranium a gas").stack(16),
    cMat(PHOSPHORUS, "phosphorus", "Phosphorus", IC_POWDER, 0xc84030, "Phosphate rock baked with coke in the arc furnace: match strikers, batteries and dopants"),
    cMat(KCLO3, "kclo3", "Potassium chlorate", IC_POWDER, 0xf8f8f0, "Potash and chlorine: match heads and bright fireworks"),
    cMat(BENZENE, "benzene", "Benzene", IC_BOTTLE, 0xe8e0a0, "From coal tar or cracked oil: dyes, nylon, explosives and phenol").stack(16),
    cMat(PHENOL, "phenol", "Phenol", IC_BOTTLE, 0xf0e8e0, "Benzene oxidised: Bakelite, photoresist and aspirin").stack(16),
    cMat(ETHYLENE, "ethylene", "Ethylene", IC_BOTTLE, 0xe0f0f8, "Cracked from oil or gas: polyethylene, PVC and acrylic fibre").stack(16),
    cMat(ACRYLFIBRE, "acrylfibre", "Acrylic fibre", IC_COIL, 0xf0f0f8, "Spun from acrylonitrile: knitting yarn, and charred it is carbon fibre"),
    cMat(ARAMIDFIBRE, "aramidfibre", "Aramid fibre", IC_COIL, 0xd8c050, "A stiff golden fibre: stops blades and bullets"),
    // ---------------- the electronics middle ----------------
    cMat(POLYSILICON, "polysilicon", "Polysilicon", IC_LUMP, 0x6a7080, "Silicon from quartz in the arc furnace, purified: grown into crystals for chips and solar cells"),
    cMat(QUARTZCRYSTAL, "quartzcrystal", "Quartz crystal", IC_GEM, 0xf0f0f8, "A clear quartz crystal cut true: seeds silicon crystals and keeps time in radios").stack(16),
    cMat(DOPANTS, "dopants", "Dopants", IC_POWDER, 0xa0a0c0, "Boron and phosphorus in exact traces: what makes silicon switch"),
    cMat(PHOTORESIST, "photoresist", "Photoresist", IC_BOTTLE, 0xd0a060, "A light-hardened lacquer: prints circuits onto wafers and boards"),
    cMat(GERMANIUM, "germanium", "Germanium", IC_LUMP, 0x9098a0, "Recovered from zinc ore: the first transistors"),
    cMat(TRANSISTORS, "transistors", "Transistors", IC_NUTS, 0x3a3a40, "Small switches of germanium or silicon: radios, logic and controllers"),
    cMat(PCB, "pcb", "Circuit board", IC_SHEET, 0x3a7a3a, "Copper etched on a Bakelite board: parts solder onto it"),
    cMat(PHOSPHOR, "phosphor", "Phosphor powder", IC_POWDER, 0xf0f0d0, "Glows when struck: fluorescent tubes and screens"),
    cMat(DRYCELL, "drycell", "Dry cell", IC_BAR, 0xc0a030, "Zinc, manganese and carbon in a paper tube: torches and radios").stack(32),
    // ---------------- plants and wood ----------------
    cMat(LATEX, "latex", "Latex", IC_JAR, 0xf8f8f0, "Tapped from a rubber tree: cured with sulfur, it is rubber").stack(16),
    cPlace(LATEX_TAP, "latextap", "Latex tap", BK_LATEX_TAP, "A spiral cut and a cup: set it against a rubber tree's trunk and put in a bowl"),
    cMat(PINERESIN, "pineresin", "Pine resin", IC_LUMP, 0xc89a40, "Bled from a conifer when you fell it: pitch, turpentine, varnish and torches"),
    cMat(CORK, "cork", "Cork", IC_BLOCK, 0xb08860, "Bark stripped from a cork oak: floats, insulates, seals bottles"),
    cMat(HARDWOOD, "hardwood", "Seasoned hardwood", IC_PLANK, 0x7a4a2a, "Dense timber from oak, mahogany, teak, ebony, walnut and their kin: fine furniture and tools").group("hardwood"),
    cMat(BAMBOO, "bamboo", "Bamboo cane", IC_ROD, 0xb0c060, "Light, hollow and strong: scaffolds, rafts, rods and pipes"),
    cDrink(APPLEJUICE, "applejuice", "Pot of apple juice", IC_POT, 0xd8b040, food(4, 30, 0, 0, 6), "Pressed apples: drink it, or ferment it to cider").left(IT_POT).stack(4),
    cFood(DRIEDFRUIT, "driedfruit", "Dried fruit", IC_FOOD, 0x8a4a2a, food(14, 0, 2, 0, 10), "Apples, cherries, dates or bananas dried in the sun: keeps for a journey"),
    cDrink(WORT, "wort", "Pot of wort", IC_POT, 0xa07a30, food(4, 20, 4, 0, 0), "Malt boiled with hops: ferment it to ale").left(IT_POT).stack(4),
    cDrink(COCOMILK, "cocomilk", "Coconut milk", IC_SHELL, 0xf8f4e8, food(6, 25, 0, 2, 4), "Cracked from a coconut: sweet and filling"),
    // ---------------- medicine ----------------
    cMat(PENMOULD, "penmould", "Mould culture", IC_JAR, 0x6a9a6a, "Blue-green mould grown on bread or mushrooms: purified, it is penicillin"),
    cMed(LAUDANUM, "laudanum", "Laudanum", IC_BOTTLE, 0x8a3a2a, surv::S_WOUND, "Poppy in spirits: dulls the pain of a bad wound while it heals").left(BOTTLE),
    cMed(ASPIRIN, "aspirin", "Aspirin", IC_NUTS, 0xf8f8f8, surv::S_FEVER, "Willow's medicine made pure: breaks a fever"),
    cMat(CATGUT, "catgut", "Catgut sutures", IC_COIL, 0xe0d0b0, "Gut or sinew twisted fine: stitches a wound closed (surgical kits)"),
    withFood(cMed(ORS, "ors", "Rehydration salts", IC_POWDER, 0xf0f0f0, surv::S_FOOD_POISON, "Salt and sugar stirred in clean water: ends food poisoning"), food(0, 30)),
    cMat(POPPY, "poppy", "Poppy heads", IC_LEAF, 0x7a8a5a, "Seed heads of the poppy: laudanum"),
    cMat(ALUM, "alum", "Alum", IC_POWDER, 0xf0f0f8, "Clay and sulfur boiled: a mordant for dyes, taws leather white, clears water"),
    // ---------------- crafts and tools ----------------
    cMat(SPINDLE, "spindle", "Drop spindle", IC_TOOL, 0x9a7048, "A weighted stick: spins wool, flax and cotton by hand (needed in your pack, not used up)").stack(1),
    cMat(PHOTOPLATE, "photoplate", "Photographic plate", IC_SHEET, 0x4a4a4a, "Glass coated with silver salts: the first photographs"),
    cMat(PHOTOFILM, "photofilm", "Photographic film", IC_COIL, 0x2a2a2a, "Celluloid coated with silver salts: cameras and X-rays"),
    cMat(PLOUGH, "plough", "Plough", IC_TOOL, 0x6a6a70, "An iron share on a hardwood beam: pulled by a team or a tractor"),
    // ---------------- food from the wild ----------------
    cFood(PRICKLYPEAR, "pricklypear", "Prickly pear", IC_FOOD, 0xc04060, food(8, 15, 0, 0, 8), "Cactus fruit with the spines rubbed off: sweet and wet"),
    cMat(SPONGE, "sponge", "Sea sponge", IC_LUMP, 0xd8b060, "A soft sponge from the reef: washing, and dressing wounds"),
    cFood(URCHINROE, "urchinroe", "Sea urchin roe", IC_FOOD, 0xe09030, food(8, 0, 0, 8, 0, 2), "Golden roe from a sea urchin: rich, eaten raw"),
    cFood(LOTUSROOT, "lotusroot", "Lotus root", IC_FOOD, 0xe0d0c0, food(10, 4, 6, 1, 4), "The starchy root of the lotus: crisp, sweet, fills you"),
    cMat(DRILLMUD, "drillmud", "Drilling mud", IC_JAR, 0x8a8a90, "Barite stirred in clay and water: keeps an oil well from blowing out, and drills faster"),
};

static const CBlock BLOCKS_[] = {
    {BK_LATEX_TAP, LATEX_TAP, "Latex tap", CF_SMALL, CT(CT_SMOOTH, 0xf0f0e8), CT(CT_PLANKS, 0x8a6a40), 0.5f, TOOL_NONE, 0, CU_STATION},
};

static const CStation STATIONS_[] = {
    {LATEX_TAP, ST_PROCESS, "Latex tap", "Set it against a rubber tree's trunk and put an empty bowl in it: latex drips in.", 1, false, 0, NEED_BLOCK, B_RUBBER_LOG, "Needs a rubber tree trunk beside it"},
};

#define B(x) blockItem(x)
static const CRecipe RECIPES_[] = {
    // ---------------- refined metals and the nuclear chain ----------------
    {"Tungsten powder", WPOWDER, 2, {{"tung", 2}, {"hcl", 1}}, CHEMWORKS},
    {"Tungsten powder (wolframite)", WPOWDER, 2, {{B(B_WOLFRAMITE), 2}, {"hcl", 1}}, CHEMWORKS},
    {"Platinum (aqua regia)", PLATINUM, 2, {{"plat", 3}, {"nitric", 1}, {"hcl", 1}}, CHEMWORKS},
    {"Rare-earth oxide", REEOXIDE, 2, {{"ree", 2}, {"sulfacid", 1}}, CHEMWORKS},
    {"Rare-earth oxide (monazite)", REEOXIDE, 2, {{B(B_MONAZITE_SAND), 3}, {"sulfacid", 1}}, CHEMWORKS},
    {"Rare-earth oxide (ionic clay)", REEOXIDE, 1, {{B(B_REE_CLAY), 4}, {"ammonia", 1}}, CHEMWORKS},
    {"Thorium nitrate", THORIUM, 1, {{B(B_MONAZITE_SAND), 2}, {"nitric", 1}}, CHEMWORKS},
    {"Yellowcake", YELLOWCAKE, 2, {{"uran", 2}, {"sulfacid", 1}}, CHEMWORKS},
    {"Yellowcake (glowing ore)", YELLOWCAKE, 3, {{B(B_REACTOR_ORE), 2}, {"sulfacid", 1}}, CHEMWORKS},
    {"Uranium hexafluoride", UF6, 2, {{YELLOWCAKE, 2}, {HF, 1}}, CHEMWORKS},
    {"Uranium fuel rods", 7686, 2, {{ENRICHED, 2}, {ZIRCONIUM, 1}}, WELDER},
    {"Control rods", CONTROLRODS, 2, {{IT_SILVER_INGOT, 2}, {INDIUM, 1}, {"borax", 1}, {ZIRCONIUM, 1}}, WELDER},
    {"Titanium tetrachloride", TICL4, 2, {{"titan", 2}, {"coke", 1}, {CL2, 1}}, CHEMWORKS},
    {"Titanium tetrachloride (rutile)", TICL4, 3, {{B(B_RUTILE), 2}, {"coke", 1}, {CL2, 1}}, CHEMWORKS},
    {"Cryolite", CRYOLITE, 2, {{"fluor", 2}, {"alumina", 1}, {"sodaash", 1}}, CHEMWORKS},
    // ---------------- air and chemicals ----------------
    {"Nitrogen", NITROGEN, 2, {{BOTTLE, 2}}, AIRSEP},
    {"Oxygen", OXYGEN, 2, {{BOTTLE, 2}}, AIRSEP},
    {"Argon", ARGON, 1, {{BOTTLE, 4}}, AIRSEP},
    {"Neon", NEON, 1, {{BOTTLE, 8}}, AIRSEP},
    {"Xenon", XENON, 1, {{BOTTLE, 16}}, AIRSEP},
    {"Ammonia (from nitrogen)", "ammonia", 3, {{"h2", 3}, {NITROGEN, 1}}, AIRSEP, TOOL_NONE, 0, "catalyst"},
    {"Hydrofluoric acid", HF, 2, {{"fluor", 2}, {"sulfacid", 1}}, CHEMWORKS},
    {"Hydrochloric acid (burnt chlorine)", "hcl", 2, {{"h2", 1}, {CL2, 1}}, CHEMWORKS},
    {"Bleach (chlorine gas)", "chlorine", 2, {{CL2, 1}, {"lye", 1}}, CHEMWORKS},
    {"Potassium chlorate", KCLO3, 2, {{"potash", 1}, {CL2, 1}}, CHEMWORKS},
    {"Phenol", PHENOL, 2, {{BENZENE, 1}, {"sulfacid", 1}}, CHEMWORKS},
    {"Acrylic fibre", ACRYLFIBRE, 2, {{ETHYLENE, 1}, {"ammonia", 1}}, CHEMWORKS},
    {"Aramid fibre", ARAMIDFIBRE, 1, {{BENZENE, 1}, {"ammonia", 1}, {"sulfacid", 1}}, CHEMWORKS},
    {"Dopants", DOPANTS, 4, {{"borax", 1}, {PHOSPHORUS, 1}}, CHEMWORKS},
    {"Photoresist", PHOTORESIST, 4, {{PHENOL, 1}, {"formaldehyde", 1}}, CHEMWORKS},
    {"Germanium", GERMANIUM, 1, {{"zincore", 4}, {"hcl", 1}}, CHEMWORKS},
    {"Phosphor powder", PHOSPHOR, 4, {{"phos", 1}, {REEOXIDE, 1}}, CHEMWORKS},
    {"Phosphor powder (zinc)", PHOSPHOR, 2, {{ZINC, 1}, {"sulfur", 1}}, CHEMWORKS},
    {"Lithium carbonate (spodumene)", "lithm", 2, {{"lith", 2}, {"sulfacid", 1}, {"sodaash", 1}}, CHEMWORKS},
    {"Activated carbon (coconut)", "actcarbon", 2, {{IT_COCONUT, 2}}, CHEMWORKS},
    // ---------------- electronics ----------------
    {"Quartz crystal", QUARTZCRYSTAL, 1, {{B(B_CLEAR_QUARTZ), 2}}, GEM_WHEEL},
    {"Quartz crystal (vein quartz)", QUARTZCRYSTAL, 1, {{"quartz", 4}}, GEM_WHEEL},
    {"Point-contact transistors", TRANSISTORS, 4, {{GERMANIUM, 1}, {"wire", 1}, {"passives", 1}}, AT_BENCH, TOOL_NONE, 0, "lens"},
    {"Silicon transistors", TRANSISTORS, 8, {{"silicon", 1}, {DOPANTS, 1}, {"wire", 1}}, FAB},
    {"Circuit boards", PCB, 4, {{"bakelite", 1}, {IT_COPPER_INGOT, 1}, {"hcl", 1}}, AT_BENCH},
    {"Circuit boards (printed)", PCB, 6, {{"epoxy", 1}, {IT_COPPER_INGOT, 1}, {PHOTORESIST, 1}}, AT_BENCH},
    {"Chips (photolithography)", "chips", 6, {{"wafer", 1}, {PHOTORESIST, 1}, {DOPANTS, 1}, {IT_GOLD_INGOT, 1}, {HF, 1}}, FAB},
    {"Logic (transistor)", "logic", 3, {{TRANSISTORS, 4}, {PCB, 1}, {"solder", 1}}, AT_BENCH},
    {"Transistor radio", "radio", 1, {{TRANSISTORS, 2}, {PCB, 1}, {DRYCELL, 1}, {"wire", 1}}, AT_BENCH},
    {"Crystal radio", "radio", 1, {{QUARTZCRYSTAL, 1}, {"wire", 4}, {IT_PLANKS, 1}}, AT_BENCH},
    {"Controllers (transistor)", "controller", 2, {{TRANSISTORS, 6}, {PCB, 2}, {"solder", 1}}, AT_BENCH},
    {"Dry cells", DRYCELL, 4, {{ZINC, 1}, {"mang", 1}, {"graphite", 1}, {IT_PAPER, 1}}, AT_BENCH},
    {"Dry cells (nodules)", DRYCELL, 4, {{ZINC, 1}, {B(B_NODULES), 1}, {"graphite", 1}, {IT_PAPER, 1}}, AT_BENCH},
    {"Electric torch (dry cells)", 7498, 1, {{DRYCELL, 2}, {"bulb", 1}, {"brass", 1}}, AT_BENCH},
    {"Sodium lamp (sodium)", 7500, 2, {{SODIUM, 1}, {"tubeglass", 2}, {"wire", 1}}, TUBEBENCH},
    {"Gas mantle lamp (thoria)", 6991, 2, {{THORIUM, 1}, {"brass", 1}, {"#cloth", 1}, {IT_GLASS, 1}}, AT_BENCH},
    {"Photographic plates", PHOTOPLATE, 4, {{IT_GLASS, 2}, {IT_SILVER_INGOT, 1}, {"nitric", 1}}, AT_BENCH},
    {"Photographic film", PHOTOFILM, 4, {{"celluloid", 1}, {IT_SILVER_INGOT, 1}, {"nitric", 1}}, AT_BENCH},
    {"Camera (plates)", "camera", 1, {{PHOTOPLATE, 2}, {"optblank", 1}, {"#planks", 2}}, AT_BENCH},
    {"Camera (film)", "camera", 1, {{PHOTOFILM, 1}, {"optblank", 1}, {"brass", 1}}, AT_BENCH},
    {"X-ray bench (film)", "xray", 1, {{"tubes", 2}, {WPOWDER, 1}, {PHOTOFILM, 2}, {IT_LEAD_INGOT, 2}}, AT_BENCH},
    // ---------------- latex, wood, plants ----------------
    {"Latex tap", LATEX_TAP, 1, {{"bowls", 1}, {IT_STICK, 1}, {IT_CORDAGE, 1}}, AT_HAND, TOOL_KNIFE},
    {"Rubber balls", 5228, 2, {{LATEX, 1}}, AT_HAND},
    {"Pitch (pine resin)", "tarpaper", 2, {{PINERESIN, 1}, {IT_CHARCOAL, 1}}, AT_HAND},
    {"Resin varnish (pine)", "varnish", 2, {{PINERESIN, 2}, {"oil", 1}}, AT_BENCH},
    {"Resin torches", IT_TORCH, 6, {{PINERESIN, 1}, {IT_STICK, 6}}, AT_HAND},
    {"Cork insulation", INSULATION, 4, {{CORK, 4}, {IT_PLANKS, 2}}, AT_BENCH, TOOL_AXE},
    {"Cork board", B(B_PINBOARD), 1, {{CORK, 2}, {IT_STICK, 2}}, AT_BENCH},
    {"Cork floats and net", IT_CAST_NET, 1, {{CORK, 2}, {IT_CORDAGE, 4}}, AT_BENCH},
    {"Hardwood table", TABLE, 1, {{HARDWOOD, 3}}, AT_BENCH, TOOL_AXE, 0, IT_SAW},
    {"Hardwood chair", CHAIR, 2, {{HARDWOOD, 3}}, AT_BENCH, TOOL_AXE, 0, IT_SAW},
    {"Hardwood wardrobe", WARDROBE, 1, {{HARDWOOD, 5}, {"nails", 2}}, AT_BENCH, TOOL_AXE, 0, IT_SAW},
    {"Hardwood parquet", PARQUET, 8, {{HARDWOOD, 3}, {"glue", 1}}, AT_BENCH, TOOL_AXE, 0, IT_SAW},
    {"Hardwood piano", PIANO, 1, {{HARDWOOD, 8}, {"springs", 2}, {"ivorycarve", 1}}, AT_BENCH, TOOL_AXE, 0, IT_SAW},
    {"Hardwood bow", IT_BOW, 1, {{HARDWOOD, 1}, {IT_SINEW, 2}}, AT_HAND, TOOL_KNIFE},
    {"Plough", PLOUGH, 1, {{IT_IRON_INGOT, 2}, {HARDWOOD, 2}, {IT_CORDAGE, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Ard (wooden plough)", PLOUGH, 1, {{HARDWOOD, 3}, {IT_BRONZE_INGOT, 1}}, AT_BENCH, TOOL_AXE},
    {"Bamboo scaffolding", SCAFFOLD, 6, {{BAMBOO, 6}, {IT_CORDAGE, 2}}, AT_HAND},
    {"Bamboo raft", RAFT, 1, {{BAMBOO, 10}, {IT_CORDAGE, 4}}, AT_BENCH, TOOL_AXE},
    {"Bamboo fishing rod", IT_FISHING_ROD, 1, {{BAMBOO, 1}, {IT_CORDAGE, 1}}, AT_HAND, TOOL_KNIFE},
    {"Bamboo mat", REED_MAT, 2, {{BAMBOO, 3}}, AT_HAND, TOOL_KNIFE},
    {"Bamboo pipes", "pipes", 4, {{BAMBOO, 4}, {"tarpaper", 1}}, AT_BENCH, TOOL_KNIFE},
    {"Shelled nuts", 5000, 1, {{IT_NUTS, 1}}, AT_HAND},
    {"Coconut milk", COCOMILK, 1, {{IT_COCONUT, 1}}, AT_HAND, TOOL_KNIFE},
    {"Prickly pears", PRICKLYPEAR, 2, {{B(B_CACTUS), 1}}, AT_HAND, TOOL_KNIFE},
    {"Lotus roots", LOTUSROOT, 2, {{B(B_LOTUS), 1}}, AT_HAND, TOOL_KNIFE},
    // ---------------- textiles ----------------
    {"Drop spindle", SPINDLE, 1, {{IT_STICK, 1}, {IT_CLAY, 1}}, AT_HAND, TOOL_KNIFE},
    {"Spin wool yarn", YARN, 2, {{IT_WOOL, 2}}, AT_HAND, TOOL_NONE, 0, SPINDLE},
    {"Spin linen thread", LINEN_THREAD, 2, {{FLAX_FIBRE, 2}}, AT_HAND, TOOL_NONE, 0, SPINDLE},
    {"Spin cotton thread", COTTON_THREAD, 2, {{COTTON_BOLLS, 2}}, AT_HAND, TOOL_NONE, 0, SPINDLE},
    {"Cotton bolls from wild cotton", COTTON_BOLLS, 2, {{B(B_WILD_COTTON), 1}}, AT_HAND},  // (v130: the wild plant led nowhere)
    {"Acrylic knit", CLOTH, 2, {{ACRYLFIBRE, 2}}, "loom"},
    {"Alum mordant", MORDANT, 3, {{ALUM, 1}}, AT_HAND},
    {"Alum (clay and sulfur)", ALUM, 2, {{IT_CLAY, 2}, {"sulfur", 1}, {IT_POT_WATER, 1}}, AT_HAND, TOOL_NONE, 0, IT_POT},
    // ---------------- medicine ----------------
    {"Catgut sutures", CATGUT, 4, {{IT_GUTS, 2}}, AT_HAND, TOOL_KNIFE},
    {"Sinew sutures", CATGUT, 2, {{IT_SINEW, 2}}, AT_HAND, TOOL_KNIFE},
    {"Aspirin", ASPIRIN, 4, {{PHENOL, 1}, {"vinegar", 1}}, PHARMACY},
    {"Willow-bark aspirin", ASPIRIN, 2, {{"bark", 3}, {"vinegar", 1}}, PHARMACY},
    {"Rehydration salts", ORS, 3, {{"#salt", 1}, {"syrup", 1}}, MORTAR},
    {"Rehydration salts (honey)", ORS, 2, {{"#salt", 1}, {IT_HONEYCOMB, 1}}, MORTAR},
    {"Iodine antiseptic", "antiseptic", 3, {{"iodine", 1}, {SPIRITS, 1}}, MORTAR},
    {"Moss dressing", BANDAGE, 2, {{B(B_MOSS), 2}}, AT_HAND},
    {"Sponge dressing", BANDAGE, 2, {{SPONGE, 1}}, AT_HAND, TOOL_KNIFE},
    // ---------------- the world's unused blocks ----------------
    {"Adobe from mud", ADOBE, 3, {{B(B_MUD), 3}, {IT_FIBER, 1}}, AT_HAND},
    {"Adobe from loess", ADOBE, 3, {{B(B_LOESS), 3}, {IT_FIBER, 1}}, AT_HAND},
    {"Gravel from cinders", IT_GRAVEL, 2, {{B(B_SCORIA), 1}}, AT_HAND, TOOL_HAMMER},
    {"Gravel from lava rock", IT_GRAVEL, 2, {{B(B_PAHOEHOE), 1}}, AT_HAND, TOOL_HAMMER},
    {"Gravel from clinker", IT_GRAVEL, 2, {{B(B_AA), 1}}, AT_HAND, TOOL_HAMMER},
    {"Gravel from scree", IT_GRAVEL, 2, {{B(B_SCREE), 1}}, AT_HAND, TOOL_HAMMER},
    {"Basalt from columns", B(B_BASALT), 2, {{B(B_COLUMN_BASALT), 1}}, AT_HAND, TOOL_HAMMER},
    {"Basalt from pillows", B(B_BASALT), 2, {{B(B_PILLOW_BASALT), 1}}, AT_HAND, TOOL_HAMMER},
    {"Sand from regolith", IT_SAND, 2, {{B(B_REGOLITH), 1}}, AT_HAND, TOOL_DIGGER},
    {"Clay from clay soil", IT_CLAY, 2, {{B(B_CLAY_SOIL), 2}}, AT_HAND, TOOL_DIGGER},
    {"Clay from silt", IT_CLAY, 1, {{B(B_SILT), 2}}, AT_HAND, TOOL_DIGGER},
    {"Clay from saprolite", IT_CLAY, 2, {{B(B_SAPROLITE), 2}}, AT_HAND, TOOL_DIGGER},
    {"Dirt from loam", IT_DIRT, 2, {{B(B_LOAM), 1}}, AT_HAND, TOOL_DIGGER},
    {"Dirt from podzol", IT_DIRT, 1, {{B(B_PODZOL), 1}}, AT_HAND, TOOL_DIGGER},
    {"Dirt from permafrost", IT_DIRT, 1, {{B(B_PERMAFROST), 1}}, AT_HAND, TOOL_HAMMER},
    {"Compost from black earth", IT_COMPOST, 1, {{B(B_CHERNOZEM), 2}}, AT_HAND, TOOL_DIGGER},
    {"Compost from blight", IT_COMPOST, 1, {{B(B_BLIGHT), 2}}, AT_HAND, TOOL_DIGGER},
    {"Red ochre", DYE_RED, 2, {{B(B_TERRA_ROSSA), 2}}, MORTAR},
    {"Malachite green", DYE_GREEN, 3, {{B(B_MALACHITE), 1}}, MORTAR},
    {"Lichen purple", DYE_PURPLE, 2, {{B(B_LICHEN), 2}}, MORTAR},
    {"Purplecap dye", DYE_PURPLE, 2, {{B(B_DEEP_PURPLECAP), 2}}, MORTAR},
    {"Fly agaric dye", DYE_ORANGE, 2, {{B(B_FLY_AGARIC), 2}}, MORTAR},
    {"Lichen fodder", FEED, 1, {{B(B_LICHEN), 3}}, AT_HAND},
    {"Seagrass fibre", IT_FIBER, 2, {{B(B_SEAGRASS_BED), 2}}, AT_HAND, TOOL_KNIFE},
    {"Ice from blue ice", ICE_BLOCK, 2, {{B(B_BLUE_ICE), 1}}, AT_HAND, TOOL_HAMMER},
    {"Flint from nodules", IT_FLINT, 3, {{B(B_FLINT_BAND), 1}}, AT_HAND, TOOL_HAMMER},
    {"Abrasive (pumice)", ABRASIVE, 2, {{B(B_PUMICE), 1}}, AT_HAND, TOOL_HAMMER},
    {"Abrasive (zircon)", ABRASIVE, 2, {{ZIRCON, 2}}, AT_HAND, TOOL_HAMMER},
    {"Glow jar (glow moss)", B(B_GLOW_JAR), 1, {{B(B_GLOW_MOSS), 2}, {IT_JAR, 1}}, AT_HAND},
    {"Glow jar (glowcaps)", B(B_GLOW_JAR), 1, {{B(B_BLUE_GLOWCAP), 2}, {IT_JAR, 1}}, AT_HAND},
    {"Glow jar (ghost fungus)", B(B_GLOW_JAR), 1, {{B(B_GHOST_FUNGUS), 2}, {IT_JAR, 1}}, AT_HAND},
    {"Death-cap arrows", VENOM_ARROWS, 6, {{B(B_DEATH_CAP), 1}, {IT_ARROW, 6}}, AT_HAND, TOOL_KNIFE},
    {"Polished crystal", GEM_POLISHED, 1, {{B(B_CRYSTAL_SHARD), 2}}, GEM_WHEEL},
    {"Polished septarian", GEM_POLISHED, 1, {{B(B_SEPTARIAN), 1}}, GEM_WHEEL},
    {"Polished petrified wood", CARVED, 1, {{B(B_PETRIFIED_WOOD), 1}}, GEM_WHEEL},
    {"Coral necklace", NECKLACE, 1, {{B(B_CORAL_RED), 2}, {IT_SILVER_INGOT, 1}}, JEWEL_BENCH},
    {"Coral beads", NECKLACE, 1, {{B(B_CORAL_YELLOW), 3}, {IT_CORDAGE, 1}}, AT_HAND, TOOL_KNIFE},
    {"Fossil display (fossil)", FOSSIL_DISPLAY, 1, {{B(B_FOSSIL), 1}, {IT_PLANKS, 2}, {IT_GLASS, 1}}, AT_BENCH},
    {"Fossil display (bones)", FOSSIL_DISPLAY, 1, {{B(B_FOSSIL_BONE), 1}, {IT_PLANKS, 2}, {IT_GLASS, 1}}, AT_BENCH},
    {"Fossil display (ammonite)", FOSSIL_DISPLAY, 1, {{B(B_AMMONITE), 1}, {IT_PLANKS, 2}, {IT_GLASS, 1}}, AT_BENCH},
    {"Saltpetre from caliche", "saltpetre", 2, {{B(B_CALICHE), 3}, {IT_POT_WATER, 1}}, AT_BENCH},
    {"Drilling mud", DRILLMUD, 4, {{B(B_BARITE), 2}, {IT_CLAY, 2}, {IT_POT_WATER, 1}}, AT_HAND},
    {"Frosted glass (hydrofluoric)", "formic", 4, {{IT_GLASS, 4}, {HF, 1}}, AT_BENCH},
    {"Fireworks (chlorate)", FIREWORK, 4, {{IT_PAPER, 2}, {KCLO3, 1}, {"#dye", 1}}, AT_BENCH},
    {"Safety matches", "fuels", 20, {{IT_STICK, 2}, {KCLO3, 1}, {PHOSPHORUS, 1}}, AT_BENCH},
    {"Oxy-acetylene torch", "acetylene", 1, {{OXYGEN, 2}, {"carbide", 1}, {"brass", 1}}, AT_BENCH},
};

static const CProc PROCS_[] = {
    // ores
    {AT_SMELTER, {{B(B_LATERITE), 1}}, NICKEL_I, 1, 25, 2, -1, 0, "Nickel (laterite)"},
    {AT_SMELTER, {{ROASTCU, 1}}, IT_COPPER_INGOT, 1, 20, 2, -1, 0, "Copper (roasted ore)"},
    {AT_SMELTER, {{B(B_GOSSAN), 1}}, IT_IRON_BLOOM, 1, 25, 2, -1, 0, "Iron (gossan)"},
    {CRUCIBLE, {{B(B_LATERITE), 3}}, NICKEL_I, 1, 40, 3, COBALT_I, 1, "Nickel and cobalt (laterite)"},
    {ROASTER, {{"cuore", 2}}, ROASTCU, 2, 30, 1, -1, 0, "Roast chalcopyrite"},
    {BLASTFURN, {{"mang", 2}, {"coke", 1}}, FERROMANG, 2, 30, 3, SLAG, 1, "Ferromanganese"},
    {BLASTFURN, {{B(B_NODULES), 3}, {"coke", 1}}, FERROMANG, 2, 30, 3, SLAG, 1, "Ferromanganese (nodules)"},
    {BLASTFURN, {{"chrome", 2}, {"coke", 1}}, FERROCHROME, 2, 30, 3, SLAG, 1, "Ferrochrome"},
    {BLASTFURN, {{"moly", 2}, {"coke", 1}}, FERROMOLY, 2, 30, 3, SLAG, 1, "Ferromolybdenum"},
    {FORGE, {{PIGIRON, 2}, {IT_CHARCOAL, 1}}, IT_IRON_INGOT, 2, 25, 3, SLAG, 1, "Puddle pig iron"},
    {WASH_PLANT, {{B(B_DIAMOND_GRAVEL), 2}}, "indu", 1, 40, 0, IT_SAND, 1, "Diamonds"},
    {WASH_PLANT, {{B(B_GEM_GRAVEL), 2}}, B(B_RUBY), 1, 40, 0, IT_SAND, 1, "Gems"},
    {WASH_PLANT, {{B(B_RUTILE), 2}}, B(B_RUTILE), 2, 40, 0, ZIRCON, 1, "Rutile and zircon"},
    {WASH_PLANT, {{B(B_ILMENITE_SAND), 2}}, "titan", 2, 40, 0, ZIRCON, 1, "Ilmenite and zircon"},
    {WASH_PLANT, {{B(B_MONAZITE_SAND), 2}}, B(B_MONAZITE_SAND), 2, 40, 0, ZIRCON, 1, "Monazite and zircon"},
    {BRINEPOND, {{B(B_BRINE_ROCK), 2}}, 5012, 2, 90, 0, "lith", 1, "Leach brine rock"},
    // fission, breeding, gases, wells
    {BREEDER, {{THORIUM, 2}}, 7686, 1, 1500, 0, -1, 0, "Breed thorium"},
    {ROCKETFUEL, {{"h2", 2}, {OXYGEN, 1}}, 7631, 3, 60, 0, -1, 0, "Liquid oxygen propellant"},
    {WELLS, {{DRILLMUD, 1}}, "oil", 3, 60, 0, "gas", 1, "Drill with mud"},
    // kilns and fires
    {KILN, {{B(B_FULGURITE), 2}}, IT_GLASS, 2, 30, 2, -1, 0, "Glass from fulgurite"},
    {KILN, {{B(B_IMPACT_GLASS), 2}}, IT_GLASS, 2, 30, 2, -1, 0, "Glass from impact glass"},
    {KILN, {{B(B_SELENITE), 2}}, PLASTER, 3, 30, 1, -1, 0, "Plaster from selenite"},
    {AT_CAMPFIRE, {{B(B_TAR), 1}}, "asphalt", 1, 25, 0, -1, 0, "Bitumen from tar"},
    {AT_CAMPFIRE, {{PINERESIN, 1}}, "turpentine", 1, 20, 0, -1, 0, "Turpentine (pine)"},
    {RETORT, {{B(B_OIL_SHALE), 2}}, 5660, 1, 40, 1, -1, 0, "Lamp oil from shale"},
    {STILL, {{"fishoil", 2}}, 5660, 2, 40, 1, -1, 0, "Lamp oil (fish oil)"},
    {STILL, {{"whaleoil", 2}}, 5660, 3, 40, 1, -1, 0, "Lamp oil (whale oil)"},
    {STILL, {{POPPY, 3}, {SPIRITS, 1}}, LAUDANUM, 2, 40, 1, -1, 0, "Laudanum"},
    {STILL, {{"potash", 1}, {"chlorine", 1}}, KCLO3, 2, 45, 1, -1, 0, "Potassium chlorate"},
    // plants, fruit, brewing, medicine
    {LATEX_TAP, {{"bowls", 1}}, LATEX, 1, 90, 0, -1, 0, "Latex"},
    {FRUITPRESS, {{IT_APPLE, 4}, {IT_POT, 1}}, APPLEJUICE, 1, 20, 0, -1, 0, "Apple juice"},
    {FRUITPRESS, {{IT_CHERRIES, 6}, {IT_POT, 1}}, 6252, 1, 20, 0, -1, 0, "Cherry juice"},
    {FRUITPRESS, {{IT_OLIVES, 6}}, 6324, 2, 20, 0, -1, 0, "Olive oil"},
    {CROCK, {{APPLEJUICE, 1}}, 6225, 1, 240, 0, -1, 0, "Cider"},
    {CROCK, {{WORT, 1}}, 6223, 1, 240, 0, -1, 0, "Ale from wort"},
    {CROCK, {{IT_BREAD, 1}}, PENMOULD, 1, 300, 0, -1, 0, "Mould culture"},
    {CROCK, {{"#mushroom", 2}}, PENMOULD, 1, 300, 0, -1, 0, "Mould culture (mushrooms)"},
    {CROCK, {{B(B_MYCELIUM), 1}}, PENMOULD, 1, 300, 0, -1, 0, "Mould culture (mycelium)"},
    {BREWERY, {{WORT, 2}}, 6223, 3, 120, 1, -1, 0, "Ale from wort"},
    {CAULDRON, {{"malt", 1}, {"brewp", 1}}, WORT, 1, 40, 0, -1, 0, "Boil wort"},
    {DRYFRAME, {{IT_APPLE, 2}}, DRIEDFRUIT, 2, 120, 0, -1, 0, "Dried apples"},
    {DRYFRAME, {{IT_CHERRIES, 3}}, DRIEDFRUIT, 2, 120, 0, -1, 0, "Dried cherries"},
    {DRYFRAME, {{IT_DATES, 3}}, DRIEDFRUIT, 3, 120, 0, -1, 0, "Dried dates"},
    {DRYFRAME, {{IT_BANANA, 2}}, DRIEDFRUIT, 2, 120, 0, -1, 0, "Dried bananas"},
    {TANNING_PIT, {{IT_HIDE, 1}, {ALUM, 1}}, "leather", 1, 90, 0, -1, 0, "Alum-tawed leather"},
};

// Breaking blocks: resin from conifers, hardwood from the dense trees, cork from cork oaks, canes from bamboo, poppy
// heads, sponges and urchin roe from the reef, zircon in the heavy sands, flint from flint bands.
static const CDrop DROPS_[] = {
    {B_PINE_LOG, 0, TOOL_AXE, -1, PINERESIN, 1, 0.35f, false}, {B_SPRUCE_LOG, 0, TOOL_AXE, -1, PINERESIN, 1, 0.35f, false},
    {B_CEDAR_LOG, 0, TOOL_AXE, -1, PINERESIN, 1, 0.3f, false}, {B_REDWOOD_LOG, 0, TOOL_AXE, -1, PINERESIN, 1, 0.25f, false},
    {B_CYPRESS_LOG, 0, TOOL_AXE, -1, PINERESIN, 1, 0.25f, false}, {B_JUNIPER_LOG, 0, TOOL_AXE, -1, PINERESIN, 1, 0.25f, false},
    {B_HEMLOCK_LOG, 0, TOOL_AXE, -1, PINERESIN, 1, 0.3f, false}, {B_BRISTLECONE_LOG, 0, TOOL_AXE, -1, PINERESIN, 1, 0.4f, false},
    {B_MONKEY_PUZZLE_LOG, 0, TOOL_AXE, -1, PINERESIN, 1, 0.3f, false},
    {B_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.25f, false}, {B_MAHOGANY_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.5f, false},
    {B_TEAK_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.5f, false}, {B_EBONY_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.6f, false},
    {B_WALNUT_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.4f, false}, {B_ASH_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.3f, false},
    {B_MAPLE_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.3f, false}, {B_BEECH_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.3f, false},
    {B_CHESTNUT_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.3f, false}, {B_CHERRY_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.3f, false},
    {B_ELM_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.3f, false}, {B_OLIVE_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.4f, false},
    {B_YEW_LOG, 0, TOOL_AXE, -1, HARDWOOD, 1, 0.4f, false},
    {B_CORK_LOG, 0, TOOL_NONE, -1, CORK, 2, 1.0f, false},
    {B_BAMBOO, 0, TOOL_NONE, -1, BAMBOO, 2, 1.0f, false},
    {B_POPPY, 0, TOOL_NONE, -1, POPPY, 1, 0.6f, false}, {B_CALIFORNIA_POPPY, 0, TOOL_NONE, -1, POPPY, 1, 0.4f, false},
    {B_TUBE_SPONGE, 0, TOOL_NONE, -1, SPONGE, 1, 1.0f, false}, {B_BARREL_SPONGE, 0, TOOL_NONE, -1, SPONGE, 2, 1.0f, false},
    {B_ENCRUSTING_SPONGE, 0, TOOL_NONE, -1, SPONGE, 1, 0.6f, false},
    {B_SEA_URCHIN, 0, TOOL_NONE, -1, URCHINROE, 1, 1.0f, false},
    {B_LOTUS, 0, TOOL_NONE, -1, LOTUSROOT, 1, 0.6f, false},
    {B_CACTUS, 0, TOOL_KNIFE, -1, PRICKLYPEAR, 1, 0.5f, false},
    {B_RUTILE, 0, TOOL_NONE, -1, ZIRCON, 1, 0.3f, false}, {B_ILMENITE_SAND, 0, TOOL_NONE, -1, ZIRCON, 1, 0.25f, false},
    {B_MONAZITE_SAND, 0, TOOL_NONE, -1, ZIRCON, 1, 0.25f, false},
    {B_FLINT_BAND, 0, TOOL_HAMMER, -1, IT_FLINT, 1, 0.5f, false},
};

CONTENT_CHUNK(b6, CONTENT_ARR(ITEMS), CONTENT_ARR(BLOCKS_), CONTENT_ARR(RECIPES_), CONTENT_ARR(STATIONS_), CONTENT_ARR(PROCS_));
CONTENT_DROPS(b6, DROPS_);

// ---------------- every creature's signature drop gets a use (unique_data.h) ----------------
// B2 already gives medicine, dye and armour drops, and fangs and teeth, their uses. The rest are sorted here by the
// words in their names: pelts are tanned, hard parts carved or ground to bone meal, feathers and hair plucked, fat
// rendered, glands distilled to perfume, eggs and meat cooked, wings, silk, dung, crystals and venoms each to their
// own; anything left is mounted as a trophy. Built once at start-up from the table.
static bool w(const UniqueDrop& u, const char* s) { return strstr(u.name, s) != nullptr; }
static bool anyw(const UniqueDrop& u, std::initializer_list<const char*> l) { for (auto s : l) if (w(u, s)) return true; return false; }
static bool b2Handles(const UniqueDrop& u) {
    if (!strcmp(u.use, "medicine") || !strcmp(u.use, "dye")) return true;
    if (!strcmp(u.use, "armour")) return true;
    if ((!strcmp(u.use, "tool") || !strcmp(u.use, "craft")) && (strstr(u.name, "fang") || strstr(u.name, "tusk") || strstr(u.name, "tooth") ||
        strstr(u.name, "teeth") || strstr(u.desc, "fang") || strstr(u.desc, "tusk") || strstr(u.desc, "tooth") || strstr(u.desc, "teeth")))
        return true;
    return false;
}
struct SigOut { std::vector<CRecipe> rec; std::vector<CProc> proc; };
static SigOut buildSig() {
    static std::deque<std::string> names;
    SigOut o;
    auto R = [&](int id, const char* what, const char* nm, CRef out, int n, CRef at, uint8_t tool, CIn extra = CIn{}) {
        names.push_back(std::string(what) + " (" + nm + ")");
        CRecipe r; r.name = names.back().c_str(); r.out = out; r.outN = n; r.in[0] = CIn{CRef(id), 1};
        if (extra.n > 0) r.in[1] = extra;
        r.at = at; r.tool = tool; o.rec.push_back(r);
    };
    auto P = [&](int id, CRef at, CRef out, int n, float secs, CIn extra = CIn{}, const char* nm = nullptr) {
        CProc p; p.at = at; p.in[0] = CIn{CRef(id), 1}; if (extra.n > 0) p.in[1] = extra;
        p.out = out; p.outN = n; p.secs = secs; p.name = nm; o.proc.push_back(p);
    };
    for (int i = 0; i < UNIQUE_N; i++) {
        const UniqueDrop& u = UNIQUE_DROPS[i];
        if (b2Handles(u)) continue;
        int id = ID_UNIQUE + i;
        const char* nm = u.name;
        if (anyw(u, {"pelt", "fur", "Fur", "skin", "hide", "Ermine", "sable", "mantle", "stripes"})) {
            P(id, CRef(TANNING_PIT), CRef("leather"), 2, 150, CIn{"bark", 2}, nm);
            R(id, "Fur trim", nm, CRef(IT_FUR_PELT), 1, CRef(AT_HAND), TOOL_KNIFE);
        } else if (anyw(u, {"feather", "plume", "down", "Down", "fan", "gorget", "crest", "quill", "Quill"}) && !anyw(u, {"Porcupine", "Echidna"})) {
            R(id, "Pluck", nm, CRef(IT_FEATHER), 4, CRef(AT_HAND), TOOL_NONE);
        } else if (anyw(u, {"hair", "Hair", "wool", "fibre", "fuzz", "beard", "whisker", "brush", "bristle", "tufts", "mane", "Silverback"})) {
            R(id, "Spin", nm, CRef(IT_WOOL), 2, CRef(AT_HAND), TOOL_NONE);
        } else if (anyw(u, {"fat", "hump", "belly", "blubber"})) {
            P(id, CRef(AT_CAMPFIRE), CRef(TALLOW), 2, 25, CIn{}, nm);
        } else if (anyw(u, {"gland", "scent", "Musk", "musk"})) {
            P(id, CRef(STILL), CRef(PERFUME), 2, 40, CIn{CRef(SPIRITS), 1}, nm);
        } else if (anyw(u, {"egg", "Egg", "roe", "caviar", "larva", "eggs"})) {
            P(id, CRef(AT_CAMPFIRE), CRef(anyw(u, {"roe", "caviar"}) ? IT_COOKED_FISH : BOILED_EGG), 2, 15, CIn{}, nm);
        } else if (anyw(u, {"locust", "Locust", "Cricket leg", "Grasshopper", "Beetle leg", "Escargot", "Stick insect"})) {
            P(id, CRef(AT_CAMPFIRE), CRef(IT_ROAST_GRUBS), 2, 15, CIn{}, nm);
        } else if (anyw(u, {"legs", "Lobster", "Shrimp", "Trepang", "Tuna", "Crab", "squid"})) {
            P(id, CRef(AT_CAMPFIRE), CRef(anyw(u, {"Frog"}) ? IT_COOKED_MEAT : IT_COOKED_FISH), 2, 15, CIn{}, nm);
        } else if (anyw(u, {"wing", "Wing", "wing case"})) {
            R(id, "Wing panes", nm, CRef(IT_WING), 2, CRef(AT_HAND), TOOL_KNIFE);
        } else if (anyw(u, {"silk", "Silk", "thread", "cocoon"})) {
            R(id, "Unreel", nm, CRef(IT_SILK), 2, CRef(AT_HAND), TOOL_NONE);
        } else if (anyw(u, {"Lac"})) {
            R(id, "Shellac", nm, CRef(IT_SHELLAC), 2, CRef(AT_HAND), TOOL_KNIFE);
        } else if (anyw(u, {"dung", "Dung", "castings", "guano", "pellet"})) {
            R(id, "Compost", nm, CRef(IT_COMPOST), 2, CRef(AT_HAND), TOOL_NONE);
        } else if (anyw(u, {"slime", "Slime"})) {
            P(id, CRef(AT_CAMPFIRE), CRef(GLUE), 2, 25, CIn{}, nm);
        } else if (anyw(u, {"paper", "comb"})) {
            R(id, "Wax and paper", nm, CRef(anyw(u, {"paper"}) ? IT_PAPER : IT_BEESWAX), 2, CRef(AT_HAND), TOOL_NONE);
        } else if (anyw(u, {"clay", "Termite stick", "grit"})) {
            R(id, "Clay", nm, CRef(IT_CLAY), 2, CRef(AT_HAND), TOOL_NONE);
        } else if (anyw(u, {"lantern", "lure", "Glow"})) {
            R(id, "Glow sac", nm, CRef(IT_GLOW_SAC), 1, CRef(AT_HAND), TOOL_KNIFE);
        } else if (anyw(u, {"crystal", "Crystal", "pearl", "heart", "Heart", "Ember", "Obsidian", "shell", "Scarab", "Rattle"}) && !anyw(u, {"Snail", "Cicada", "Frost"})) {
            R(id, "Polish", nm, CRef(GEM_POLISHED), 1, CRef(GRINDSTONE), TOOL_NONE);
        } else if (anyw(u, {"poison", "Poison", "stinger", "barb", "Bombardier", "Electric"})) {
            R(id, "Venom arrows", nm, CRef(VENOM_ARROWS), 6, CRef(AT_HAND), TOOL_KNIFE, CIn{CRef(IT_ARROW), 6});
        } else if (anyw(u, {"Seed", "haypile"})) {
            R(id, "Fodder", nm, CRef(FEED), 2, CRef(AT_HAND), TOOL_NONE);
        } else if (anyw(u, {"antler", "horn", "Horn", "tusk", "claw", "Claw", "talon", "jaw", "beak", "bill", "Bill", "bone", "spine", "spines",
                            "quill", "shell", "scale", "plate", "ossicone", "casque", "tine", "crown", "rib", "Baleen", "pincer", "sheath",
                            "blade", "head", "ring", "pincers", "Snail", "Cicada", "Frost", "pouch", "snout", "nose", "fin", "cephalofoil", "beak"})) {
            R(id, "Carve", nm, CRef(CARVED), 1, CRef(AT_BENCH), TOOL_KNIFE);
            R(id, "Grind", nm, CRef(BONEMEAL), 2, CRef(MORTAR), TOOL_NONE);
        } else {
            R(id, "Mount", nm, CRef(TROPHY), 1, CRef(AT_BENCH), TOOL_KNIFE, CIn{"#planks", 2});
        }
    }
    return o;
}
static const SigOut SIG6 = buildSig();
static ContentReg s_contentReg_b6sig(ContentChunk{"b6sig", CONTENT_NONE, CONTENT_NONE, SIG6.rec.data(), (int)SIG6.rec.size(), CONTENT_NONE,
                                                  SIG6.proc.data(), (int)SIG6.proc.size()});

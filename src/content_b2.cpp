// Tech tree chunk B2 (content.h): copper, bronze and iron goods (m), weapons, armour and clothing (w), medicine (r),
// textiles, dyes and crafts (v), the ore ladder, alloys and the tool tiers past iron (o). Items 5600-6199, blocks
// 3200-3399. Earliest first within each part. The game hooks for weapons, ranged weapons and mending are at the
// bottom (content_b2.h); signature drops get their uses from tables built at start-up from unique_data.h.
#include "content.h"
#include "content_b2.h"
#include "build.h"
#include "unique_data.h"
#include <cstring>
#include <deque>
#include <string>
#include <vector>

// colours
constexpr uint32_t WOOD = 0x9a7048, DARKWOOD = 0x6a4a2c, STONE = 0x8e8a84, CLOTHC = 0xc8b48a, HIDEC = 0xa07a50;
constexpr uint32_t COPPER = 0xc07850, BRONZE = 0xc08a48, IRON = 0x6a6a70, STEEL = 0xa8b0b8, GOLD = 0xe0b840, SILVER = 0xd0d4d8;
constexpr uint32_t BRASS = 0xd8b850, LEAD = 0x707888, LEATHERC = 0x8a5a34, WOOL = 0xd8d0c0, LINEN = 0xd8ccaa, GLASSC = 0xb8dce0;

// A signature drop by name (unique_data.h): its item id, -1 if there is none (the recipe then waits, listed).
static int sig(const char* name) {
    for (int i = 0; i < UNIQUE_N; i++) if (strcmp(UNIQUE_DROPS[i].name, name) == 0) return ID_UNIQUE + i;
    return -1;
}
static CItem withFood(CItem c, surv::Food f) { c.food = f; return c; }

// ---------------- ids ----------------
enum : int {
    // m: copper, bronze, iron goods
    BUSHING = 5600, ORE_BIN, SMITH_HAMMER, NAILS, BELL, CANDLESTICK, SCONCE, METEOR_KNIFE, CU_PIPE, STILL, GRINDSTONE, SCALES,
    GOLD_RING, BROOCH, CIRCLET, REFLECTOR, FOIL, MINT, COIN_CU, COIN_AG, COIN_AU, COIN_DIE, PEAT_SPADE, TOOL_RACK, PEAT_BRICK, NECKLACE,
    // o: ore ladder, alloys, tiers
    ZINC = 5640, BRASS_I, LEAD_SHEET, SILVERWARE, NICKEL_I, COBALT_I, WC, CRNI, MAGNESIUM, TITANIUM, LITHIUM, TYPE_METAL, MERCURY,
    AMALGAM, BISMUTH_I, GEM_POLISHED, GEM_FACETED, DIAMOND_GRIT, BLAST_POWDER, MATCHES, LAMP_OIL, WASH_PLANT, INDIUM, PEWTER,
    PEWTER_WARE, ELECTRUM, BELL_METAL, DAMASCUS,
    STEEL_KNIFE = 5668, ALLOY_KNIFE = 5672, CARBIDE_KNIFE = 5676, DIAMOND_KNIFE = 5680, TITAN_KNIFE = 5684,  // (knife, axe, pick, shovel each)
    JEWEL_BENCH = 5688, GEM_WHEEL, CARBIDE, TORCH_ACET, STAINLESS, CRUCIBLE_FURNACE, OBSIDIAN_SHARD,
    // w: weapons, armour, clothing
    SHIELD_ARMADILLO = 5720, SHIELD_SCUTE, WOOL_COAT, WOOL_CAP, WOOL_TROUSERS, FELT_BOOTS, LEATHER_I, CLOTH, YARN, LINEN_THREAD,
    SAILCLOTH, LOOM, SLING, JAVELIN, CLUB, MACE, DAGGER_OBS, DAGGER_BZ, DAGGER_FE, HALBERD, PIKE, CROSSBOW, BOLTS, QUIVER,
    SHIELD_WOOD, SHIELD_BZ, SCALE_MAIL, CHAIN_MAIL, MAIL_COIF, STEEL_CUIRASS, STEEL_HELM, STEEL_GREAVES, STEEL_SABATONS,
    GAMBESON, FEATHER_CLOAK, GOGGLES, SUN_HAT, OILSKIN, BOOTS, SNOWSHOES, CRAMPONS, ICE_AXE, BEE_VEIL, BEE_SMOKER, GAS_MASK,
    HEAT_SUIT, DIVE_HELM, SNARE, BEAR_TRAP, TRIPWIRE, BACKPACK, STEEL_SWORD, STEEL_SPEAR, DAMASCUS_SWORD, VENOM_ARROWS, FANG_ARROWS,
    // r: medicine
    MORTAR = 5800, REMEDY, SETTLING_TEA, CHAR_POWDER, CHAR_DRAUGHT, WILLOW_TEA, SALVE, BANDAGE, SPLINT, ANTIVENOM, POULTICE,
    FEVER_DRAUGHT, RESTORING_TONIC, COOLING_GEL, SOAP, FILTER, DIET_TONIC, ANTISEPTIC, MEDKIT, SICKBED, STERILIZER, ANTIBIOTIC,
    VACCINE, SPECTACLES, QUININE, IODINE, ETHER, SURGICAL_KIT, PHARMACY, VITAMINS, STETHOSCOPE, PROSTHETIC, INFIRMARY, NANOMED,
    SPIRITS, COOLING_DRAUGHT,
    // v: textiles, dyes, crafts
    DYE_RED = 5860, DYE_YELLOW, DYE_BLUE, DYE_GREEN, DYE_PURPLE, DYE_BLACK, DYE_WHITE, DYE_ORANGE, DYE_PINK, DYE_BROWN,
    PETALS_RED, PETALS_YELLOW, PETALS_BLUE, PETALS_WHITE, MORDANT, DYED_CLOTH, FELT, JUMPER, KNIT_NEEDLES, TANNING_PIT, PARCHMENT,
    LEATHER_BOOK, GLUE, VARNISH, CHITIN_PLATE, IVORY_FIGURE, MANDIBLE_BLADE, WING_PANE, ETCHED_GLASS, PERFUME, CANDLE_MOULD, NET,
    SILK_CLOTH, COTTON_CLOTH, TAPESTRY, WICKER_CHAIR, HAMPER, BUTTONS, PITCH, TARPAPER, RETTING_POND, FLAX_STALKS, FLAX_FIBRE,
    COTTON_BOLLS, COTTON_THREAD,
};
// blocks
enum : int {
    BK_ORE_BIN = 3200, BK_BELL, BK_CANDLESTICK, BK_SCONCE, BK_STILL, BK_GRINDSTONE, BK_SCALES, BK_REFLECTOR, BK_MINT, BK_TOOL_RACK,
    BK_SILVERWARE, BK_WASH_PLANT, BK_PEWTER_WARE, BK_JEWEL_BENCH, BK_GEM_WHEEL, BK_CRUCIBLE_FURNACE,
    BK_LOOM = 3220, BK_SNARE, BK_BEAR_TRAP, BK_TRIPWIRE, BK_BACKPACK,
    BK_MORTAR = 3230, BK_FILTER, BK_SICKBED, BK_STERILIZER, BK_PHARMACY, BK_INFIRMARY,
    BK_TANNING_PIT = 3240, BK_LEATHER_BOOK, BK_IVORY_FIGURE, BK_WING_PANE, BK_ETCHED_GLASS, BK_TAPESTRY, BK_WICKER_CHAIR, BK_HAMPER,
    BK_TARPAPER, BK_RETTING_POND,
};

static const CItem ITEMS[] = {
    // ================= m: copper, bronze and iron goods =================
    cMat(BUSHING, "bushing", "Bronze bushing", IC_GEAR, BRONZE, "A cast bronze bearing sleeve: shafts, wheels and mills turn in it"),
    cPlace(ORE_BIN, "bins", "Ore bin", BK_ORE_BIN, "A weatherproof bin for sorting ore: keeps 16 stacks"),
    cTool(SMITH_HAMMER, "mhammer", "Bronze smith's hammer", IC_TOOL, BRONZE, TOOL_HAMMER, 3, 900, "A smith's hammer: works like a bronze pick, and wears half as fast"),
    cMat(NAILS, "nails", "Nails", IC_NEEDLE, IRON, "Nails and rivets: joinery, doors and boats"),
    cPlace(BELL, "bell", "Bronze bell", BK_BELL, "A cast bell: right-click to ring it. It rings by itself when something hostile comes within 12 blocks of it"),
    cPlace(CANDLESTICK, "candlestick", "Candlestick", BK_CANDLESTICK, "A bronze candlestick: a steady light").stack(16),
    cPlace(SCONCE, "", "Wall sconce", BK_SCONCE, "An iron bracket holding a candle on a wall").stack(16),
    cTool(METEOR_KNIFE, "meteorblade", "Meteoric iron knife", IC_BLADE, 0x8a8a90, TOOL_KNIFE, 4, 600, "Iron from the sky, cold-hammered: an iron knife before the bloomery"),
    cMat(CU_PIPE, "cupipe", "Copper pipe", IC_PIPE, COPPER, "Rolled copper tube: stills, water lines and heaters"),
    cPlace(STILL, "still", "Copper still", BK_STILL, "A pot still over a fire: spirits, medicines, lamp oil and essences"),
    cPlace(GRINDSTONE, "grindstone", "Grindstone", BK_GRINDSTONE, "A sandstone wheel on a frame: polishes gems and grinds hard things. Right-click holding a worn blade or axe to sharpen it (a third of its wear off)"),
    cPlace(SCALES, "scales", "Balance scales", BK_SCALES, "Bronze pans on a beam: right click it holding ore for an assay (how much metal, and what it smelts to)"),
    cMat(GOLD_RING, "jewel", "Gold ring", IC_COIL, GOLD, "A plain gold band: a keepsake or a gift").group("jewellery").stack(16),
    cMat(BROOCH, "", "Brooch", IC_GEM, SILVER, "A silver or gilt brooch: a keepsake or a gift").group("jewellery").stack(16),
    cWear(CIRCLET, "", "Gold circlet", IC_COIL, GOLD, 0, 0.0f, 0, "A gold band for the brow: worn on the head (for show: no protection)"),
    cPlace(REFLECTOR, "reflector", "Reflector lamp", BK_REFLECTOR, "An oil lamp before a mirror in a brass hood: the brightest lamp"),
    cMat(FOIL, "foil", "Metal foil", IC_SHEET, GOLD, "Beaten gold leaf and tin foil: gilding and wrapping"),
    cPlace(MINT, "mint", "Mint", BK_MINT, "A screw press with coin dies: strikes many coins from each ingot"),
    cMat(COIN_CU, "", "Copper coin", IC_NUTS, COPPER, "Struck copper coins: keepsakes and trophies (trade comes with traders)").group("coin"),
    cMat(COIN_AG, "", "Silver coin", IC_NUTS, SILVER, "Struck silver coins: keepsakes and trophies (trade comes with traders)").group("coin"),
    cMat(COIN_AU, "", "Gold coin", IC_NUTS, GOLD, "Struck gold coins: keepsakes and trophies (trade comes with traders)").group("coin"),
    cMat(COIN_DIE, "", "Coin die", IC_GEAR, IRON, "An engraved iron die pair: strike coins at the anvil (needed in your pack)").stack(1),
    cTool(PEAT_SPADE, "peatspade", "Peat spade", IC_TOOL, IRON, TOOL_DIGGER, 4, 700, "A narrow iron spade: digs like an iron shovel, and cuts peat into neat bricks"),
    cPlace(TOOL_RACK, "toolbox", "Tool rack", BK_TOOL_RACK, "A wall rack and box for tools: keeps 8 stacks (tools leaving the pack is not built)"),
    cFuel(PEAT_BRICK, "", "Peat brick", IC_BRICK, 0x3a2a1a, 90, 1, "Peat cut with a peat spade and dried: a long, slow fire"),
    cMat(NECKLACE, "", "Gem necklace", IC_GEM, 0xc04060, "Polished gems on a silver chain: a keepsake or a gift").group("jewellery").stack(16),

    // ================= o: the ore ladder, alloys, tiers past iron =================
    cMat(ZINC, "zinc", "Zinc ingot", IC_INGOT, 0xa0a8b0, "Smelted from sphalerite: alloyed with copper it makes brass"),
    cMat(BRASS_I, "brass", "Brass ingot", IC_INGOT, BRASS, "Copper and zinc: fittings, hinges, lamps and instruments"),
    cMat(LEAD_SHEET, "leadware", "Lead sheet", IC_SHEET, LEAD, "Beaten lead: flashing, pipe and weights"),
    cPlace(SILVERWARE, "silverware", "Silver tableware", BK_SILVERWARE, "Silver plates and a cup set out on a table"),
    cMat(NICKEL_I, "nickelm", "Nickel ingot", IC_INGOT, 0xc0c4b8, "From pentlandite, in a forced fire: stainless steel and plating"),
    cMat(COBALT_I, "", "Cobalt ingot", IC_INGOT, 0x6070a0, "From cobaltite, in a forced fire: the binder for carbide"),
    cMat(WC, "tungm", "Tungsten carbide", IC_GEM, 0x505058, "Tungsten ore and cobalt sintered: the hardest tool tips"),
    cMat(CRNI, "chromem", "Chrome-nickel alloy", IC_INGOT, 0xb8c0c8, "Chromite and nickel melted together: added to steel it never rusts"),
    cMat(MAGNESIUM, "magm", "Magnesium ingot", IC_INGOT, 0xd8dcd8, "A light metal from magnesite: anodes, and it frees titanium"),
    cMat(TITANIUM, "titm", "Titanium ingot", IC_INGOT, 0x9098a0, "Ilmenite reduced with magnesium in a white-hot fire: light and never rusts"),
    cMat(LITHIUM, "lithm", "Lithium carbonate", IC_POWDER, 0xf0f0f0, "Roasted from spodumene: batteries and glazes"),
    cMat(TYPE_METAL, "amalgam", "Type metal", IC_INGOT, 0x8890a0, "Lead hardened with antimony or bismuth: castings that melt low and set sharp"),
    cMat(MERCURY, "", "Mercury", IC_JAR, 0xc8ccd0, "Quicksilver roasted from cinnabar: gilding amalgam and thermometers").stack(16),
    cMat(AMALGAM, "", "Gold amalgam", IC_JAR, 0xd8c070, "Gold dissolved in mercury: fire-gilding paste").stack(16),
    cMat(BISMUTH_I, "", "Bismuth ingot", IC_INGOT, 0xd0a8c0, "A brittle, low-melting metal: type metal"),
    cMat(GEM_POLISHED, "gems", "Polished gem", IC_GEM, 0xd04060, "A gem ground smooth on the grindstone: jewellery and inlays"),
    cMat(GEM_FACETED, "", "Faceted gem", IC_GEM, 0x60c0e0, "A gem cut with flat facets on the wheel: it flashes"),
    cMat(DIAMOND_GRIT, "indu", "Industrial diamond", IC_POWDER, 0xe8f0f8, "Crushed kimberlite diamonds: tips for the fastest tools"),
    cMat(BLAST_POWDER, "powder", "Blasting powder", IC_POWDER, 0x303030, "Charcoal, sulfur and saltpetre: right click rock with it to set a charge (a 4 second fuse, then rock and ore within 2 blocks break)"),
    cMat(MATCHES, "fuels", "Matches", IC_ROD, 0xc83a30, "Sulfur-tipped sticks: strike one to light a campfire (each is used up)").group("firestarter match").stack(32),
    cFuel(LAMP_OIL, "", "Lamp oil", IC_BOTTLE, 0xd8c060, 150, 1, "Crude oil distilled clean: fills lamps, and burns long"),
    cPlace(WASH_PLANT, "concentrator", "Wash plant", BK_WASH_PLANT, "A crusher, jig and sluice by water: three ores out of every two put in"),
    cMat(INDIUM, "indium", "Indium", IC_INGOT, 0xc8c8d0, "A soft metal won from zinc refining: coatings and screens"),
    cMat(PEWTER, "pewter", "Pewter ingot", IC_INGOT, 0xa8acb0, "Tin with a little lead: tableware"),
    cPlace(PEWTER_WARE, "", "Pewter tableware", BK_PEWTER_WARE, "Pewter plates and tankards set out on a table"),
    cMat(ELECTRUM, "electrum", "Electrum ingot", IC_INGOT, 0xe0d080, "Gold and silver: jewellery and gilding"),
    cMat(BELL_METAL, "bellmetal", "Bell metal ingot", IC_INGOT, 0xc89a58, "Bronze rich in tin: bells ring louder"),
    cMat(DAMASCUS, "damascus", "Pattern-welded steel", IC_BAR, 0x8890a0, "Steel and iron folded and welded: beautiful, tough blades"),
    // the tiers past iron: 5 steel, 6 alloy steel and titanium, 7 carbide, 8 diamond (toolSpeed, tierNeeded, wear: blocks.cpp)
    cTool(STEEL_KNIFE + 0, "steeltier", "Steel knife", IC_BLADE, STEEL, TOOL_KNIFE, 5, 1400, "Tier 5: steel. Cuts faster, lasts longer than iron"),
    cTool(STEEL_KNIFE + 1, "", "Steel axe", IC_TOOL, STEEL, TOOL_AXE, 5, 1400, "Tier 5: steel"),
    cTool(STEEL_KNIFE + 2, "", "Steel pick", IC_TOOL, STEEL, TOOL_HAMMER, 5, 1400, "Tier 5: steel. Breaks the deepest rock and every ore"),
    cTool(STEEL_KNIFE + 3, "", "Steel shovel", IC_TOOL, STEEL, TOOL_DIGGER, 5, 1400, "Tier 5: steel"),
    cTool(ALLOY_KNIFE + 0, "alloytier", "Alloy steel knife", IC_BLADE, 0x9098b0, TOOL_KNIFE, 6, 2200, "Tier 6: alloy steel. Wears slowly"),
    cTool(ALLOY_KNIFE + 1, "", "Alloy steel axe", IC_TOOL, 0x9098b0, TOOL_AXE, 6, 2200, "Tier 6: alloy steel. Wears slowly"),
    cTool(ALLOY_KNIFE + 2, "", "Alloy steel pick", IC_TOOL, 0x9098b0, TOOL_HAMMER, 6, 2200, "Tier 6: alloy steel. Wears slowly"),
    cTool(ALLOY_KNIFE + 3, "", "Alloy steel shovel", IC_TOOL, 0x9098b0, TOOL_DIGGER, 6, 2200, "Tier 6: alloy steel. Wears slowly"),
    cTool(CARBIDE_KNIFE + 0, "carbidetier", "Carbide-tipped knife", IC_BLADE, 0x50505a, TOOL_KNIFE, 7, 3000, "Tier 7: tungsten carbide edge"),
    cTool(CARBIDE_KNIFE + 1, "", "Carbide-tipped axe", IC_TOOL, 0x50505a, TOOL_AXE, 7, 3000, "Tier 7: tungsten carbide edge"),
    cTool(CARBIDE_KNIFE + 2, "", "Carbide-tipped pick", IC_TOOL, 0x50505a, TOOL_HAMMER, 7, 3000, "Tier 7: cuts the hardest rock fast"),
    cTool(CARBIDE_KNIFE + 3, "", "Carbide-tipped shovel", IC_TOOL, 0x50505a, TOOL_DIGGER, 7, 3000, "Tier 7: tungsten carbide edge"),
    cTool(DIAMOND_KNIFE + 0, "diamondtier", "Diamond-edged knife", IC_BLADE, 0xd8e8f0, TOOL_KNIFE, 8, 3500, "Tier 8: diamond grit set in steel. The fastest"),
    cTool(DIAMOND_KNIFE + 1, "", "Diamond-edged axe", IC_TOOL, 0xd8e8f0, TOOL_AXE, 8, 3500, "Tier 8: the fastest"),
    cTool(DIAMOND_KNIFE + 2, "", "Diamond-tipped pick", IC_TOOL, 0xd8e8f0, TOOL_HAMMER, 8, 3500, "Tier 8: the fastest digging there is"),
    cTool(DIAMOND_KNIFE + 3, "", "Diamond-edged shovel", IC_TOOL, 0xd8e8f0, TOOL_DIGGER, 8, 3500, "Tier 8: the fastest"),
    cTool(TITAN_KNIFE + 0, "titaniumtier", "Titanium knife", IC_BLADE, 0x9098a0, TOOL_KNIFE, 6, 4000, "Light and rustless: lasts longest of all"),
    cTool(TITAN_KNIFE + 1, "", "Titanium axe", IC_TOOL, 0x9098a0, TOOL_AXE, 6, 4000, "Light and rustless: lasts longest of all"),
    cTool(TITAN_KNIFE + 2, "", "Titanium pick", IC_TOOL, 0x9098a0, TOOL_HAMMER, 6, 4000, "Light and rustless: lasts longest of all"),
    cTool(TITAN_KNIFE + 3, "", "Titanium shovel", IC_TOOL, 0x9098a0, TOOL_DIGGER, 6, 4000, "Light and rustless: lasts longest of all"),
    cPlace(JEWEL_BENCH, "jewbench", "Jeweller's bench", BK_JEWEL_BENCH, "A bench with a lens and fine tools: rings, circlets and settings"),
    cPlace(GEM_WHEEL, "gemcut", "Gem cutting wheel", BK_GEM_WHEEL, "A powered lap with abrasive: cuts facets on polished gems"),
    cMat(CARBIDE, "carbide", "Calcium carbide", IC_LUMP, 0x707070, "Lime and coke fused white-hot: makes acetylene with water"),
    cMat(TORCH_ACET, "acetylene", "Acetylene torch", IC_DEVICE, BRASS, "Carbide gas burned in a brass torch: cuts and welds steel and titanium (needed in your pack)").stack(1),
    cMat(STAINLESS, "stainless", "Stainless steel ingot", IC_INGOT, 0xc8d0d8, "Steel with chrome and nickel: it never rusts"),
    cPlace(CRUCIBLE_FURNACE, "", "Crucible furnace", BK_CRUCIBLE_FURNACE, "A refractory furnace with a bellows (one step hotter than its fuel) and two crucibles: alloys and the hard metals"),
    cMat(OBSIDIAN_SHARD, "", "Obsidian shard", IC_BLADE, 0x201828, "Volcanic glass knocked off with a hammer: the sharpest edge there is, and brittle"),

    // ================= w: weapons, armour, clothing =================
    cWear(SHIELD_ARMADILLO, "shield", "Armadillo shield", IC_SHELL, 0xb0a080, -1, 0.08f, 0, "Hold it in your hand: cuts the damage you take by 8%").group("shield"),
    cWear(SHIELD_SCUTE, "", "Scute shield", IC_SHELL, 0x7a6a4a, -1, 0.09f, 0, "Shell plates on a frame. Hold it: cuts the damage you take by 9%").group("shield"),
    cWear(WOOL_COAT, "clothes", "Wool coat", IC_CLOTH, 0x7a6a5a, 1, 0.01f, 5, "Warm clothing for the body: keeps you warm for longer in the cold"),
    cWear(WOOL_CAP, "", "Wool cap", IC_CLOTH, 0x8a4a3a, 0, 0, 2, "A knitted cap: warm"),
    cWear(WOOL_TROUSERS, "", "Wool trousers", IC_CLOTH, 0x5a5a6a, 2, 0.01f, 3, "Warm trousers"),
    cWear(FELT_BOOTS, "", "Felt boots", IC_CLOTH, 0x6a5a4a, 3, 0.01f, 2, "Thick felt boots with hide soles: warm feet"),
    cMat(LEATHER_I, "leather", "Leather", IC_SHEET, LEATHERC, "Hide tanned in a pit: belts, boots, bellows and tack"),
    cMat(CLOTH, "cloth", "Cloth", IC_CLOTH, LINEN, "Woven on the loom from wool yarn or linen thread").group("fabric cloth"),
    cMat(YARN, "", "Wool yarn", IC_COIL, WOOL, "Wool spun on the loom's wheel: weave or knit it"),
    cMat(LINEN_THREAD, "", "Linen thread", IC_COIL, 0xc8bc98, "Flax fibre spun fine: weave it into cloth or sailcloth"),
    cMat(SAILCLOTH, "", "Sailcloth", IC_CLOTH, 0xe0d8c0, "Heavy, tight linen: sails, tents and bags").group("fabric"),
    cPlace(LOOM, "loom", "Loom", BK_LOOM, "A spinning wheel and a loom: yarn and thread, cloth, sailcloth and silk"),
    cTool(SLING, "sling", "Sling", IC_ROPE, HIDEC, TOOL_NONE, 1, 200, "Hold right click to whirl, let go to loose a stone from your pack"),
    cMat(JAVELIN, "javelin", "Throwing spear", IC_ROD, 0x8a7048, "Hold right click to aim, let go to throw it; pick it up again. Strikes like a spear too").group("javelin").stack(8),
    cTool(CLUB, "club", "Club", IC_ROD, DARKWOOD, TOOL_NONE, 1, 150, "A heavy knotted club: hits harder than a knife"),
    cTool(MACE, "", "Bronze mace", IC_TOOL, BRONZE, TOOL_NONE, 3, 450, "A flanged bronze head: hard, slow blows"),
    cTool(DAGGER_OBS, "dagger", "Obsidian dagger", IC_BLADE, 0x201828, TOOL_KNIFE, 2, 90, "Razor sharp and quick, but it chips: cuts like a copper knife"),
    cTool(DAGGER_BZ, "", "Bronze dagger", IC_BLADE, BRONZE, TOOL_KNIFE, 3, 450, "Quick strikes: cuts like a bronze knife"),
    cTool(DAGGER_FE, "", "Iron dagger", IC_BLADE, IRON, TOOL_KNIFE, 4, 800, "Quick strikes: cuts like an iron knife"),
    cTool(HALBERD, "polearm", "Iron halberd", IC_TOOL, IRON, TOOL_NONE, 4, 800, "An axe blade on a long pole: the longest reach and heavy blows"),
    cTool(PIKE, "", "Iron pike", IC_ROD, IRON, TOOL_NONE, 4, 800, "A long spear: keep big animals at bay"),
    cTool(CROSSBOW, "crossbow", "Crossbow", IC_TOOL, WOOD, TOOL_NONE, 4, 600, "Hold right click to span it, let go to shoot a bolt: hits far harder than a bow"),
    cMat(BOLTS, "", "Crossbow bolts", IC_ROD, IRON, "Short iron-headed bolts for the crossbow; pick them up again").group("bolt"),
    cMat(QUIVER, "quiver", "Quiver", IC_BAG, LEATHERC, "Keep it in your pack: you draw a bow or sling half again as fast").stack(1),
    cWear(SHIELD_WOOD, "woodshield", "Wooden shield", IC_SHELL, WOOD, -1, 0.06f, 0, "Planks faced with hide. Hold it: cuts the damage you take by 6%").group("shield"),
    cWear(SHIELD_BZ, "bzshield", "Bronze shield", IC_SHELL, BRONZE, -1, 0.12f, 0, "Bronze over wood. Hold it: cuts the damage you take by 12%").group("shield"),
    cWear(SCALE_MAIL, "scalemail", "Scale mail", IC_CLOTH, 0x8a9a8a, 1, 0.11f, 0.5f, "Scales sewn overlapping on leather: body armour between chitin and bronze"),
    cWear(CHAIN_MAIL, "chainmail", "Chain mail shirt", IC_CLOTH, IRON, 1, 0.14f, 0, "Riveted iron rings: better than an iron cuirass"),
    cWear(MAIL_COIF, "", "Mail coif", IC_CLOTH, IRON, 0, 0.08f, 0, "A hood of iron rings"),
    cWear(STEEL_CUIRASS, "plate2", "Steel cuirass", IC_SHEET, STEEL, 1, 0.16f, 0, "Steel plate armour for the body: the best there is"),
    cWear(STEEL_HELM, "", "Steel helm", IC_SHEET, STEEL, 0, 0.16f, 0, "Steel plate armour for the head"),
    cWear(STEEL_GREAVES, "", "Steel greaves", IC_SHEET, STEEL, 2, 0.16f, 0, "Steel plate armour for the legs"),
    cWear(STEEL_SABATONS, "", "Steel sabatons", IC_SHEET, STEEL, 3, 0.16f, 0, "Steel plate armour for the feet"),
    cWear(GAMBESON, "gambeson", "Padded gambeson", IC_CLOTH, 0xc8b890, 1, 0.06f, 3, "Quilted cloth stuffed with wool: light armour, and warm"),
    cWear(FEATHER_CLOAK, "featcloak", "Feather cloak", IC_CLOTH, 0x6a5a4a, 1, 0.02f, 2, "Feathers sewn in rows: worn, the rain runs off and you stay dry").group("rainproof"),
    cWear(GOGGLES, "goggles", "Snow goggles", IC_FRAME, 0xe8e0c8, 0, 0, 0.5f, "Bone with slits against the glare: worn, the sun off snow and ice does not hurt your eyes").group("goggles"),
    cWear(SUN_HAT, "sunhat", "Straw sun hat", IC_CLOTH, 0xd8c080, 0, 0, -4, "Shade for the head: you feel cooler in the heat (and in the cold)"),
    cWear(OILSKIN, "oilskin", "Oilskin coat", IC_CLOTH, 0x6a6a3a, 1, 0.02f, 1, "Oiled cloth: worn, the rain doesn't soak you").group("rainproof"),
    cWear(BOOTS, "boots", "Leather boots", IC_CLOTH, LEATHERC, 3, 0.03f, 1, "Greased leather boots: warm, dry feet"),
    cWear(SNOWSHOES, "snowshoes", "Snowshoes", IC_FRAME, 0x9a7a4a, 3, 0, 0.5f, "Woven frames for deep snow: worn, winter snow doesn't slow you").group("snowshoes"),
    cWear(CRAMPONS, "crampons", "Crampons", IC_GEAR, IRON, 3, 0.02f, 0, "Iron spikes strapped under boots: worn, you keep your footing on ice").group("crampons"),
    cTool(ICE_AXE, "", "Ice axe", IC_TOOL, IRON, TOOL_HAMMER, 3, 500, "A light iron pick: breaks ice and rock like a bronze pick"),
    cWear(BEE_VEIL, "beeveil", "Bee veil", IC_CLOTH, 0xe0e0d0, 0, 0, 0.5f, "Fine cloth over a hat brim: wild bees can't sting you when you take their nest or net a swarm").group("beeveil"),
    cMat(BEE_SMOKER, "", "Bee smoker", IC_DEVICE, COPPER, "A bellows and a fire box: kept in your pack, its smoke calms wild bees so they don't sting").stack(1),
    cWear(GAS_MASK, "gasmask", "Gas mask", IC_FRAME, 0x4a5a4a, 0, 0.02f, 0, "Charcoal filter and glass eyes: worn, bad air and smoke drain your air a quarter as fast").group("gasmask"),
    cWear(HEAT_SUIT, "heatsuit", "Heat suit", IC_CLOTH, 0xc0c0b0, 1, 0.04f, -12, "Mica-lined cloth: worn, the heat of lava and furnaces is bearable (and the cold is worse)"),
    cWear(DIVE_HELM, "divehelm", "Diving helmet", IC_FRAME, COPPER, 0, 0.05f, 0, "A copper helmet with a glass port: worn, you hold your breath five times as long under water").group("divehelm"),
    cPlace(SNARE, "snare", "Snare", BK_SNARE, "A cord noose on a bent stick: now and then it catches small game (look in it)"),
    cPlace(BEAR_TRAP, "beartrap", "Bear trap", BK_BEAR_TRAP, "Iron jaws: catches big game now and then (meat and a pelt)"),
    cPlace(TRIPWIRE, "tripwire", "Tripwire bell", BK_TRIPWIRE, "A cord and a bell: right-click to ring it. At night it jangles when something hostile comes within 3 blocks"),
    cPlace(BACKPACK, "backpack", "Backpack", BK_BACKPACK, "Carried in your pack it holds 18 more stacks (right-click with it in hand to open your bags). Crouch and right-click to set it down as a stash"),
    cTool(STEEL_SWORD, "", "Steel sword", IC_BLADE, STEEL, TOOL_NONE, 5, 1400, "The hardest-hitting sword"),
    cTool(STEEL_SPEAR, "", "Steel spear", IC_ROD, STEEL, TOOL_NONE, 5, 1400, "A long reach and a steel head"),
    cTool(DAMASCUS_SWORD, "", "Damascus sword", IC_BLADE, 0x8890a0, TOOL_NONE, 5, 2200, "Pattern-welded steel: strikes like steel, lasts much longer"),
    cMat(VENOM_ARROWS, "poison", "Venom arrows", IC_ROD, 0x5a8a3a, "Tipped with venom: hit harder than plain arrows (the bow takes them first)").group("arrow"),
    cMat(FANG_ARROWS, "", "Fang-tipped arrows", IC_ROD, 0xe8e0c8, "Tipped with fangs and teeth: hit harder than flint (the bow takes them first)").group("arrow"),

    // ================= r: medicine =================
    cPlace(MORTAR, "mortar2", "Mortar and pestle", BK_MORTAR, "A stone bowl and pestle: grind herbs, charcoal and drops into medicine"),
    cMed(REMEDY, "remedy", "Herbal remedy", IC_JAR, 0x6a9a4a, surv::S_UPSET, "Ground herbs: settles an upset stomach"),
    withFood(cMed(SETTLING_TEA, "", "Settling tea", IC_POT, 0x8aa060, surv::S_MUSH_MILD, "Herbs steeped in boiled water: clears the head after a bad mushroom"), food(0, 20)).left(IT_POT).stack(4),
    cMed(CHAR_POWDER, "charpowder", "Charcoal powder", IC_POWDER, 0x202020, surv::S_FOOD_POISON, "Charcoal ground fine: ends food poisoning"),
    withFood(cMed(CHAR_DRAUGHT, "", "Charcoal draught", IC_POT, 0x303030, surv::S_MUSH_SEVERE, "Charcoal powder in boiled water: stops a poisonous mushroom"), food(0, 15)).left(IT_POT).stack(4),
    withFood(cMed(WILLOW_TEA, "willowtea", "Willow bark tea", IC_POT, 0xa07a40, surv::S_FEVER, "Bitter willow bark steeped in boiled water: breaks a fever"), food(0, 20)).left(IT_POT).stack(4),
    cMed(SALVE, "salve", "Aloe and honey salve", IC_JAR, 0xc8b050, surv::S_WOUND, "Herbs, honey and fat: dress a wound and it stops going bad"),
    cMed(BANDAGE, "bandage", "Bandage", IC_CLOTH, 0xf0ece0, surv::S_WOUND, "Clean cloth: bind a wound and it stops going bad"),
    cMed(SPLINT, "splint", "Splint", IC_ROD, 0xb09060, surv::S_WOUND, "Sticks bound tight: set a bad wound or break and it stops going bad"),
    cMed(ANTIVENOM, "antivenom", "Antivenom", IC_BOTTLE, 0x80c0a0, surv::S_VENOM, "Venom distilled and tempered: ends venom at once").left(5105),
    cMed(POULTICE, "medsig", "Healing poultice", IC_JAR, 0x8a6a8a, surv::S_BLOOD_POISON, "Ground from rare healing drops: draws out blood poisoning"),
    cMed(FEVER_DRAUGHT, "", "Fever draught", IC_JAR, 0xa06a4a, surv::S_FEVER, "Ground from an old remedy drop: breaks a fever"),
    withFood(cMed(RESTORING_TONIC, "", "Restoring tonic", IC_JAR, 0xc0a040, -1, "Ground from a rich tonic drop: fills out a narrow diet"), food(0, 0, 25, 25, 25)),
    cMed(COOLING_GEL, "", "Cooling gel", IC_JAR, 0xa0d0e0, surv::S_HEATSTROKE, "A soothing gel from a jelly: ends heatstroke"),
    cMat(SOAP, "soap", "Soap", IC_BRICK, 0xe8e0c0, "Fat and ash lye: sickbeds, medical kits and laundry. Right-click near water to wash: it cleans an infected wound and settles an upset stomach"),
    cPlace(FILTER, "filter", "Water filter", BK_FILTER, "Sand and charcoal in clay: a pot of any water comes out safe to drink"),
    withFood(cMed(DIET_TONIC, "tonic", "Diet tonic", IC_BOTTLE, 0xc04060, -1, "Berries and herbs distilled: helps a narrow diet for a while"), food(0, 10, 10, 10, 30)),
    cMed(ANTISEPTIC, "antiseptic", "Antiseptic", IC_BOTTLE, 0xd0e0d0, surv::S_WOUND, "Spirits with herbs: clean a wound and it stops going bad"),
    cMed(MEDKIT, "medkit", "Medical kit", IC_BAG, 0xc03030, surv::S_BLOOD_POISON, "Bandages, salve and antiseptic: treats blood poisoning"),
    cPlace(SICKBED, "sickbed", "Sickbed", BK_SICKBED, "A clean bed: lie on it to rest, and get over a stomach upset, food poisoning, mild mushroom poisoning or heatstroke"),
    cPlace(STERILIZER, "sterilizer", "Steam sterilizer", BK_STERILIZER, "A boiler and a tray: boils water clean and turns cloth into sterile bandages"),
    cMed(ANTIBIOTIC, "antibiotic", "Antibiotics", IC_BOTTLE, 0xf0f0e0, surv::S_BLOOD_POISON, "Mould culture purified: ends blood poisoning").left(5105),
    cMed(VACCINE, "vaccine", "Vaccine", IC_BOTTLE, 0xe0f0f8, surv::S_FEVER, "Ends a fever").left(5105),
    cWear(SPECTACLES, "spectacles", "Spectacles", IC_FRAME, BRASS, 0, 0, 0, "Lenses in a brass frame (no longer made)"),
    cMed(QUININE, "quinine", "Fever bark tincture", IC_BOTTLE, 0xa05a30, surv::S_FEVER, "Bitter bark in spirits: breaks swamp fevers"),
    cMed(IODINE, "iodine", "Iodine", IC_BOTTLE, 0x7a3020, surv::S_WOUND, "Distilled from kelp ash: paint a wound and it stops going bad"),
    cMat(ETHER, "anesthesia", "Ether", IC_BOTTLE, 0xe8f0f0, "Spirits and sulfur distilled: puts a patient under for surgery"),
    cMed(SURGICAL_KIT, "surgery", "Surgical kit", IC_BAG, STEEL, surv::S_BLOOD_POISON, "Steel instruments, ether and antiseptic: cut out a bad wound"),
    cPlace(PHARMACY, "pharmacy", "Pharmacy", BK_PHARMACY, "Exact measures and clean glass: medicines made two and three at a time"),
    withFood(cMed(VITAMINS, "vitamins", "Vitamins", IC_JAR, 0xe0a030, -1, "Measured tablets: a narrow diet made good"), food(0, 0, 40, 40, 40)),
    cMat(STETHOSCOPE, "stethoscope", "Stethoscope", IC_DEVICE, BRASS, "A brass chest piece and rubber tubes: needed to set up an infirmary").stack(1),
    cMat(PROSTHETIC, "prosthetic", "Prosthetic limb", IC_ROD, 0xc8ccd0, "A sprung aluminium limb: keep it in your pack and hard landings hurt half as much").stack(1),
    cPlace(INFIRMARY, "hospital", "Infirmary ward", BK_INFIRMARY, "Beds, a sterilizer and an X-ray: lie down and be nursed through any sickness (once a minute)"),
    cMed(NANOMED, "nanomed", "Medical nanobots", IC_BOTTLE, 0x60e0f0, surv::S_BLOOD_POISON, "Ends every sickness at once").group("cureall").left(5105),
    cMat(SPIRITS, "", "Raw spirits", IC_BOTTLE, 0xe0e8e0, "Fermented berries, honey or drinks run through the still: medicine, varnish and perfume").group("spirits"),
    withFood(cMed(COOLING_DRAUGHT, "", "Cooling draught", IC_POT, 0x9ac0d0, surv::S_HEATSTROKE, "Salted boiled water: ends heatstroke"), food(0, 30, 0, 0, 0, 5)).left(IT_POT).stack(4),

    // ================= v: textiles, dyes, crafts =================
    cMat(DYE_RED, "", "Madder red dye", IC_POWDER, 0xb02a2a, "Red dye: cloth, wool, glass and paint").group("dyes"),
    cMat(DYE_YELLOW, "", "Yellow dye", IC_POWDER, 0xe0c020, "Yellow dye").group("dyes"),
    cMat(DYE_BLUE, "", "Blue dye", IC_POWDER, 0x2a4ab0, "Blue dye").group("dyes"),
    cMat(DYE_GREEN, "", "Green dye", IC_POWDER, 0x3a8a3a, "Green dye: yellow and blue").group("dyes"),
    cMat(DYE_PURPLE, "", "Purple dye", IC_POWDER, 0x7a2a8a, "Purple dye: red and blue").group("dyes"),
    cMat(DYE_BLACK, "", "Black dye", IC_POWDER, 0x202024, "Black dye: charcoal and ink").group("dyes"),
    cMat(DYE_WHITE, "", "White dye", IC_POWDER, 0xf0f0ec, "White dye: chalk and lime").group("dyes"),
    cMat(DYE_ORANGE, "", "Orange dye", IC_POWDER, 0xe07a20, "Orange dye: red and yellow").group("dyes"),
    cMat(DYE_PINK, "", "Pink dye", IC_POWDER, 0xe080a0, "Pink dye: red and white").group("dyes"),
    cMat(DYE_BROWN, "", "Brown dye", IC_POWDER, 0x6a4a2a, "Brown dye: bark and sepia").group("dyes"),
    cMat(PETALS_RED, "", "Red petals", IC_LEAF, 0xc03030, "Picked from poppies, tulips and peonies: red dye, or a vase").group("flower"),
    cMat(PETALS_YELLOW, "", "Yellow petals", IC_LEAF, 0xe0c030, "Picked from sunflowers, buttercups and marigolds: yellow dye").group("flower"),
    cMat(PETALS_BLUE, "", "Blue petals", IC_LEAF, 0x4060c0, "Picked from cornflowers, bluebells and irises: blue dye").group("flower"),
    cMat(PETALS_WHITE, "", "White petals", IC_LEAF, 0xf0f0e8, "Picked from daisies, clover and edelweiss: a vase, or perfume").group("flower"),
    cMat(MORDANT, "mordant", "Mordant", IC_POWDER, 0xd0d0c0, "Ash lye or iron water: fixes dye so the colour lasts"),
    cMat(DYED_CLOTH, "dyedcloth", "Dyed cloth", IC_CLOTH, 0xa03a5a, "Cloth dyed fast: tapestry and fine clothes").group("fabric"),
    cMat(FELT, "felt", "Felt", IC_CLOTH, 0x8a7a6a, "Wool wetted and pressed: hats, boots, hammers for pianos"),
    cWear(JUMPER, "knit", "Knitted jumper", IC_CLOTH, 0x4a6a8a, 1, 0, 5, "Wool yarn knitted thick: very warm for the body"),
    cMat(KNIT_NEEDLES, "", "Knitting needles", IC_NEEDLE, 0xc8a060, "Knit yarn into clothes (needed in your pack, not used up)").stack(1),
    cPlace(TANNING_PIT, "tannin", "Tanning pit", BK_TANNING_PIT, "A clay-lined pit by water: hide and bark (or salt) slowly turn to leather"),
    cMat(PARCHMENT, "parchment", "Parchment", IC_PAPER, 0xe8dcc0, "Limed, scraped and stretched hide: writes better than reed paper"),
    cPlace(LEATHER_BOOK, "leatherbook", "Leather-bound book", BK_LEATHER_BOOK, "Parchment bound in leather: set it down and right-click to read the cover (rain and fire don't harm books yet)"),
    cMat(GLUE, "glue", "Hide glue", IC_JAR, 0xc8a060, "Hide and bone boiled down: bows, books, furniture"),
    cMat(VARNISH, "shellacvar", "Shellac varnish", IC_JAR, 0xb06a20, "Lac dissolved in spirits: a hard shine on wood"),
    cMat(CHITIN_PLATE, "chitinplate", "Chitin plate", IC_SHEET, 0x5a4a3a, "Insect chitin cut and flattened: light armour, and a bowl").group("bowl"),
    cPlace(IVORY_FIGURE, "ivorycarve", "Carved figure", BK_IVORY_FIGURE, "A small figure carved from ivory, amber or bone"),
    cTool(MANDIBLE_BLADE, "mandible", "Mandible blade", IC_BLADE, 0x3a2a1a, TOOL_KNIFE, 2, 220, "A giant insect's jaw on a handle: cuts like a copper knife"),
    cPlace(WING_PANE, "wingglass", "Wing pane", BK_WING_PANE, "A moth wing stretched in a frame: a thin, cloudy window"),
    cPlace(ETCHED_GLASS, "formic", "Etched glass", BK_ETCHED_GLASS, "Glass frosted with formic acid: lets light in, hides the view"),
    cMat(PERFUME, "perfume", "Perfume", IC_BOTTLE, 0xd080c0, "Flowers and herbs distilled in spirits: a gift, or for a dressing table").stack(16),
    cMat(CANDLE_MOULD, "candlemould", "Candle mould", IC_BOX, BRONZE, "A row of bronze tubes: candles by the dozen (needed in your pack)").stack(1),
    cMat(NET, "netmaking", "Net", IC_FRAME, 0xb89a60, "Knotted cord: hammocks and cargo nets"),
    cMat(SILK_CLOTH, "silkcloth", "Silk cloth", IC_CLOTH, 0xf0e8f0, "Spider silk woven: light and strong").group("fabric"),
    cMat(COTTON_CLOTH, "cottoncloth", "Cotton cloth", IC_CLOTH, 0xf4f0e8, "Cool cloth for hot places: does for cloth anywhere").group("fabric cloth"),
    cPlace(TAPESTRY, "embroidery", "Tapestry", BK_TAPESTRY, "A picture embroidered in dyed thread: hang it on a wall"),
    cPlace(WICKER_CHAIR, "basketry", "Wicker chair", BK_WICKER_CHAIR, "Woven rods: sit to rest a moment"),
    cPlace(HAMPER, "", "Wicker hamper", BK_HAMPER, "A lidded wicker hamper: keeps 10 stacks"),
    cMat(BUTTONS, "buttons", "Buttons and buckles", IC_NUTS, 0xd8d0b8, "Bone buttons and bronze buckles: coats and packs"),
    cFuel(PITCH, "tarpaper", "Pitch", IC_JAR, 0x201810, 40, 1, "Resin boiled down: waterproofs boats and roofs"),
    cPlace(TARPAPER, "", "Tar-paper roofing", BK_TARPAPER, "Paper soaked in pitch: a cheap roof that sheds rain").stack(64),
    cPlace(RETTING_POND, "retting", "Retting pond", BK_RETTING_POND, "A pool by water where flax stalks soak until the fibre comes free"),
    cMat(FLAX_STALKS, "", "Flax stalks", IC_STRIPS, 0xa8a060, "Pulled from flax plants: ret them in a pond for linen fibre"),
    cMat(FLAX_FIBRE, "", "Flax fibre", IC_STRIPS, 0xd8d0a8, "Retted and scutched flax: spin it into linen thread on the loom"),
    cMat(COTTON_BOLLS, "", "Cotton bolls", IC_NUTS, 0xf8f8f4, "Picked from wild cotton: spin it into thread on the loom"),
    cMat(COTTON_THREAD, "", "Cotton thread", IC_COIL, 0xf4f0e8, "Spun cotton: weave it into cotton cloth"),
};

static const CBlock BLOCKS_[] = {
    // m
    {BK_ORE_BIN, ORE_BIN, "Ore bin", CF_BOX, CT(CT_CRATE, WOOD), CT(CT_CRATE, WOOD), 1.2f, TOOL_AXE, 0, CU_STORAGE, 16, true, true},
    {BK_BELL, BELL, "Bronze bell", CF_SMALL, CT(CT_METAL, BRONZE), CT(CT_METAL, BRONZE), 2.0f, TOOL_HAMMER, 0, CU_MUSIC},
    {BK_CANDLESTICK, CANDLESTICK, "Candlestick", CF_SMALL, CT(CT_LAMP, 0xf0d080), CT(CT_METAL, BRONZE), 0.4f, TOOL_NONE, 12},
    {BK_SCONCE, SCONCE, "Wall sconce", CF_PANEL, CT(CT_LAMP, 0xf0d080), CT(CT_METAL, IRON), 0.4f, TOOL_NONE, 12, CU_NONE, 0, false},
    {BK_STILL, STILL, "Copper still", CF_STATION, CT(CT_METAL, COPPER), CT(CT_METAL, COPPER), 2.5f, TOOL_HAMMER, 0, CU_STATION},
    {BK_GRINDSTONE, GRINDSTONE, "Grindstone", CF_STATION, CT(CT_SMOOTH, 0xb8a890), CT(CT_PLANKS, WOOD), 2.0f, TOOL_HAMMER, 0, CU_STATION},
    {BK_SCALES, SCALES, "Balance scales", CF_SMALL, CT(CT_METAL, BRONZE), CT(CT_METAL, BRONZE), 0.8f, TOOL_NONE, 0, CU_TEXT},
    {BK_REFLECTOR, REFLECTOR, "Reflector lamp", CF_BOX, CT(CT_LAMP, 0xfff0b0), CT(CT_METAL, BRASS), 1.0f, TOOL_NONE, 15},
    {BK_MINT, MINT, "Mint", CF_STATION, CT(CT_METAL, IRON), CT(CT_METAL, IRON), 3.0f, TOOL_HAMMER, 0, CU_STATION},
    {BK_TOOL_RACK, TOOL_RACK, "Tool rack", CF_BOX, CT(CT_PLANKS, WOOD), CT(CT_SHELF, WOOD), 1.0f, TOOL_AXE, 0, CU_STORAGE, 8, true, true},
    // o
    {BK_SILVERWARE, SILVERWARE, "Silver tableware", CF_SMALL, CT(CT_METAL, SILVER), CT(CT_METAL, SILVER), 0.4f, TOOL_NONE},
    {BK_WASH_PLANT, WASH_PLANT, "Wash plant", CF_CUBE, CT(CT_GRID, IRON), CT(CT_METAL, IRON), 4.0f, TOOL_HAMMER, 0, CU_STATION},
    {BK_PEWTER_WARE, PEWTER_WARE, "Pewter tableware", CF_SMALL, CT(CT_METAL, SILVER), CT(CT_METAL, SILVER), 0.4f, TOOL_NONE},
    {BK_JEWEL_BENCH, JEWEL_BENCH, "Jeweller's bench", CF_STATION, CT(CT_PANEL, DARKWOOD), CT(CT_PLANKS, DARKWOOD), 1.5f, TOOL_AXE, 0, CU_STATION, 0, true, true},
    {BK_GEM_WHEEL, GEM_WHEEL, "Gem cutting wheel", CF_STATION, CT(CT_METAL, STEEL), CT(CT_METAL, IRON), 2.5f, TOOL_HAMMER, 0, CU_STATION},
    {BK_CRUCIBLE_FURNACE, CRUCIBLE_FURNACE, "Crucible furnace", CF_CUBE, CT(CT_LAMP, 0xe07030), CT(CT_BRICK, 0xd8c8a0), 4.0f, TOOL_HAMMER, 8, CU_STATION},
    // w
    {BK_LOOM, LOOM, "Loom", CF_STATION, CT(CT_WEAVE, LINEN), CT(CT_PLANKS, WOOD), 1.5f, TOOL_AXE, 0, CU_STATION, 0, true, true},
    {BK_SNARE, SNARE, "Snare", CF_SMALL, CT(CT_WEAVE, 0xb89a60), CT(CT_WEAVE, 0xb89a60), 0.2f, TOOL_NONE, 0, CU_STATION, 0, false, true},
    {BK_BEAR_TRAP, BEAR_TRAP, "Bear trap", CF_CARPET, CT(CT_GRID, IRON), CT(CT_GRID, IRON), 2.0f, TOOL_HAMMER, 0, CU_STATION, 0, false},
    {BK_TRIPWIRE, TRIPWIRE, "Tripwire bell", CF_POST, CT(CT_METAL, BRONZE), CT(CT_PLANKS, WOOD), 0.3f, TOOL_NONE, 0, CU_MUSIC, 0, true, true},
    {BK_BACKPACK, BACKPACK, "Backpack", CF_SMALL, CT(CT_CLOTH, LEATHERC), CT(CT_CLOTH, LEATHERC), 0.4f, TOOL_NONE, 0, CU_STORAGE, 18, true, true},
    // r
    {BK_MORTAR, MORTAR, "Mortar and pestle", CF_SMALL, CT(CT_SMOOTH, 0x6a8a4a), CT(CT_SMOOTH, STONE), 1.5f, TOOL_HAMMER, 0, CU_STATION},
    {BK_FILTER, FILTER, "Water filter", CF_BOX, CT(CT_SPECKLE, 0x4a6a8a), CT(CT_SMOOTH, 0xb06a48), 1.0f, TOOL_NONE, 0, CU_STATION},
    {BK_SICKBED, SICKBED, "Sickbed", CF_SLAB, CT(CT_CLOTH, CLOTHC), CT(CT_PLANKS, WOOD), 0.8f, TOOL_AXE, 0, CU_SIT, 0, true, true},
    {BK_STERILIZER, STERILIZER, "Steam sterilizer", CF_STATION, CT(CT_METAL, STEEL), CT(CT_METAL, IRON), 3.0f, TOOL_HAMMER, 0, CU_STATION},
    {BK_PHARMACY, PHARMACY, "Pharmacy", CF_TALL, CT(CT_SMOOTH, 0xf0ece4), CT(CT_SHELF, WOOD), 1.5f, TOOL_AXE, 0, CU_STATION, 0, true, true},
    {BK_INFIRMARY, INFIRMARY, "Infirmary ward", CF_SLAB, CT(CT_CLOTH, CLOTHC), CT(CT_METAL, STEEL), 2.0f, TOOL_HAMMER, 0, CU_SIT},
    // v
    {BK_TANNING_PIT, TANNING_PIT, "Tanning pit", CF_SLAB, CT(CT_SMOOTH, 0x5a3a20), CT(CT_SMOOTH, 0xb06a48), 1.0f, TOOL_DIGGER, 0, CU_STATION},
    {BK_LEATHER_BOOK, LEATHER_BOOK, "Leather-bound book", CF_SMALL, CT(CT_PANEL, LEATHERC), CT(CT_PANEL, LEATHERC), 0.2f, TOOL_NONE, 0, CU_TEXT, 0, true, true},
    {BK_IVORY_FIGURE, IVORY_FIGURE, "Carved figure", CF_SMALL, CT(CT_SMOOTH, 0xf0e8d0), CT(CT_SMOOTH, 0xf0e8d0), 0.5f, TOOL_NONE},
    {BK_WING_PANE, WING_PANE, "Wing pane", CF_PANEL, CT(CT_PANEL, 0xd8d0b0), CT(CT_PANEL, 0xd8d0b0), 0.3f, TOOL_NONE},
    {BK_ETCHED_GLASS, ETCHED_GLASS, "Etched glass", CF_PANEL, CT(CT_GLASS, 0xe0eef0), CT(CT_GLASS, 0xe0eef0), 0.3f, TOOL_NONE},
    {BK_TAPESTRY, TAPESTRY, "Tapestry", CF_PANEL, CT(CT_WEAVE, 0xa03a5a), CT(CT_WEAVE, 0xa03a5a), 0.2f, TOOL_NONE, 0, CU_NONE, 0, false, true},
    {BK_WICKER_CHAIR, WICKER_CHAIR, "Wicker chair", CF_CHAIR, CT(CT_WEAVE, 0x9a8a50), CT(CT_WEAVE, 0x9a8a50), 0.5f, TOOL_AXE, 0, CU_SIT, 0, true, true},
    {BK_HAMPER, HAMPER, "Wicker hamper", CF_BOX, CT(CT_WEAVE, 0x9a8a50), CT(CT_WEAVE, 0x9a8a50), 0.5f, TOOL_NONE, 0, CU_STORAGE, 10, true, true},
    {BK_TARPAPER, TARPAPER, "Tar-paper roofing", CF_SLAB, CT(CT_ROUGH, 0x302820), CT(CT_ROUGH, 0x302820), 0.6f, TOOL_AXE, 0, CU_NONE, 0, true, true},
    {BK_RETTING_POND, RETTING_POND, "Retting pond", CF_SLAB, CT(CT_SMOOTH, 0x4a6a5a), CT(CT_SMOOTH, 0xb06a48), 1.0f, TOOL_DIGGER, 0, CU_STATION},
};

constexpr int BOTTLE = 5105, CLAY_LAMP_EMPTY = 5099, CLAY_LAMP = 5100, HAMMOCK = 5213;
static const CRecipe RECIPES_[] = {
    // ================= m =================
    {"Bronze bushings", BUSHING, 4, {{IT_BRONZE_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER, 0, "mould", "Cast in a clay mould (needed in your pack) and trued on the anvil."},
    {"Ore bin", ORE_BIN, 1, {{"#planks", 6}, {IT_STICK, 2}}, AT_BENCH, TOOL_AXE},
    {"Bronze smith's hammer", SMITH_HAMMER, 1, {{IT_BRONZE_INGOT, 2}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Copper nails", NAILS, 4, {{IT_COPPER_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Bronze nails", NAILS, 6, {{IT_BRONZE_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Iron nails", NAILS, 10, {{IT_IRON_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Bronze bell", BELL, 1, {{IT_BRONZE_INGOT, 4}, {IT_CORDAGE, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Bell (bell metal)", BELL, 1, {{BELL_METAL, 3}, {IT_CORDAGE, 1}}, AT_ANVIL, TOOL_HAMMER, 0, -1, "Bell metal rings louder and costs less."},
    {"Candlesticks", CANDLESTICK, 2, {{IT_BRONZE_INGOT, 1}, {"candle", 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Wall sconces", SCONCE, 2, {{IT_IRON_INGOT, 1}, {"candle", 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Meteoric iron knife", METEOR_KNIFE, 1, {{"meteor", 2}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER, 0, -1, "Cold-hammer a lump of meteoric iron: an iron knife before you can smelt iron."},
    {"Copper pipe", CU_PIPE, 2, {{IT_COPPER_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Copper still", STILL, 1, {{IT_COPPER_INGOT, 5}, {CU_PIPE, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Grindstone", GRINDSTONE, 1, {{IT_STONE, 3}, {"#planks", 2}, {IT_STICK, 2}}, AT_BENCH, TOOL_HAMMER},
    {"Balance scales", SCALES, 1, {{IT_BRONZE_INGOT, 2}, {IT_CORDAGE, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Gold rings", GOLD_RING, 2, {{IT_GOLD_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Silver brooches", BROOCH, 2, {{IT_SILVER_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Gilt brooches", BROOCH, 3, {{IT_BRONZE_INGOT, 1}, {AMALGAM, 1}}, AT_ANVIL, TOOL_HAMMER, 0, -1, "Fire-gilt bronze: gold amalgam painted on and the mercury burned off."},
    {"Gold circlet", CIRCLET, 1, {{IT_GOLD_INGOT, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Reflector lamp", REFLECTOR, 1, {{"mirror", 1}, {"oillamp", 1}, {BRASS_I, 1}}, AT_BENCH},
    {"Tin foil", FOIL, 4, {{IT_TIN_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Copper foil", FOIL, 4, {{IT_COPPER_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Gold leaf", FOIL, 8, {{IT_GOLD_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Coin die", COIN_DIE, 1, {{IT_IRON_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER, 0, IT_CHISEL, "Engraved with a chisel (needed in your pack)."},
    {"Strike copper coins", COIN_CU, 8, {{IT_COPPER_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER, 0, COIN_DIE},
    {"Strike silver coins", COIN_AG, 8, {{IT_SILVER_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER, 0, COIN_DIE},
    {"Strike gold coins", COIN_AU, 8, {{IT_GOLD_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER, 0, COIN_DIE},
    {"Mint", MINT, 1, {{"press", 1}, {IT_BRONZE_INGOT, 2}, {COIN_DIE, 1}}, AT_BENCH, TOOL_HAMMER},
    {"Copper coins", COIN_CU, 16, {{IT_COPPER_INGOT, 1}}, MINT},
    {"Silver coins", COIN_AG, 16, {{IT_SILVER_INGOT, 1}}, MINT},
    {"Gold coins", COIN_AU, 16, {{IT_GOLD_INGOT, 1}}, MINT},
    {"Peat spade", PEAT_SPADE, 1, {{IT_IRON_INGOT, 1}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Tool rack", TOOL_RACK, 1, {{"#planks", 4}, {IT_IRON_INGOT, 1}}, AT_BENCH, TOOL_AXE},
    // ================= o =================
    {"Crucible furnace", CRUCIBLE_FURNACE, 1, {{"refract", 6}, {"crucible", 2}, {IT_HIDE, 2}, {IT_PLANKS, 2}}, AT_BENCH, TOOL_HAMMER, 0, -1, "Refractory brick, two crucibles and a hide bellows."},
    {"Lead sheet", LEAD_SHEET, 2, {{IT_LEAD_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Silver tableware", SILVERWARE, 1, {{IT_SILVER_INGOT, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Gold amalgam", AMALGAM, 2, {{MERCURY, 1}, {IT_GOLD_INGOT, 1}}, AT_HAND},
    {"Pewter tableware", PEWTER_WARE, 1, {{PEWTER, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Industrial diamond", DIAMOND_GRIT, 1, {{"diamond", 2}}, AT_BENCH, TOOL_HAMMER, 3, -1, "Crush kimberlite and pick out the diamonds (a bronze hammer or better)."},
    {"Blasting powder", BLAST_POWDER, 3, {{IT_CHARCOAL, 1}, {"sulfur", 1}, {"saltpetre", 2}}, AT_HAND, TOOL_HAMMER},
    {"Matches", MATCHES, 10, {{IT_STICK, 2}, {"sulfur", 1}, {"kclo3", 1}}, AT_HAND, TOOL_KNIFE},
    {"Fill clay lamps (lamp oil)", CLAY_LAMP, 2, {{CLAY_LAMP_EMPTY, 2}, {LAMP_OIL, 1}, {IT_FIBER, 2}}, AT_HAND},
    {"Wash plant", WASH_PLANT, 1, {{"crusher", 1}, {"conveyor", 1}, {"#planks", 4}}, AT_BENCH, TOOL_HAMMER},
    {"Pattern-welded steel", DAMASCUS, 1, {{"steel", 2}, {IT_IRON_INGOT, 2}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Steel knife", STEEL_KNIFE + 0, 1, {{"steel", 1}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Steel axe", STEEL_KNIFE + 1, 1, {{"steel", 2}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Steel pick", STEEL_KNIFE + 2, 1, {{"steel", 3}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Steel shovel", STEEL_KNIFE + 3, 1, {{"steel", 1}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Alloy steel knife", ALLOY_KNIFE + 0, 1, {{"alloysteel", 1}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Alloy steel axe", ALLOY_KNIFE + 1, 1, {{"alloysteel", 2}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Alloy steel pick", ALLOY_KNIFE + 2, 1, {{"alloysteel", 3}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Alloy steel shovel", ALLOY_KNIFE + 3, 1, {{"alloysteel", 1}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Carbide-tipped knife", CARBIDE_KNIFE + 0, 1, {{WC, 1}, {"steel", 1}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Carbide-tipped axe", CARBIDE_KNIFE + 1, 1, {{WC, 1}, {"steel", 2}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Carbide-tipped pick", CARBIDE_KNIFE + 2, 1, {{WC, 2}, {"steel", 2}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Carbide-tipped shovel", CARBIDE_KNIFE + 3, 1, {{WC, 1}, {"steel", 1}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Diamond-edged knife", DIAMOND_KNIFE + 0, 1, {{DIAMOND_GRIT, 1}, {"steel", 1}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Diamond-edged axe", DIAMOND_KNIFE + 1, 1, {{DIAMOND_GRIT, 2}, {"steel", 2}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Diamond-tipped pick", DIAMOND_KNIFE + 2, 1, {{DIAMOND_GRIT, 3}, {"steel", 2}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Diamond-edged shovel", DIAMOND_KNIFE + 3, 1, {{DIAMOND_GRIT, 1}, {"steel", 1}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5},
    {"Titanium knife", TITAN_KNIFE + 0, 1, {{TITANIUM, 1}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER, 5, TORCH_ACET},
    {"Titanium axe", TITAN_KNIFE + 1, 1, {{TITANIUM, 2}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5, TORCH_ACET},
    {"Titanium pick", TITAN_KNIFE + 2, 1, {{TITANIUM, 3}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5, TORCH_ACET},
    {"Titanium shovel", TITAN_KNIFE + 3, 1, {{TITANIUM, 1}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 5, TORCH_ACET},
    {"Jeweller's bench", JEWEL_BENCH, 1, {{"#planks", 4}, {BRASS_I, 1}, {"lens", 1}}, AT_BENCH, TOOL_AXE},
    {"Jeweller's bench (glass loupe)", JEWEL_BENCH, 1, {{"#planks", 4}, {BRASS_I, 1}, {"optblank", 1}}, AT_BENCH, TOOL_AXE},
    {"Gem cutting wheel", GEM_WHEEL, 1, {{"abrasive", 2}, {"shafts", 1}, {"#planks", 2}}, AT_BENCH, TOOL_HAMMER},
    {"Acetylene torch", TORCH_ACET, 1, {{CARBIDE, 2}, {BRASS_I, 2}}, AT_ANVIL, TOOL_HAMMER},
    // the grindstone, the gem wheel, the jeweller's bench
    {"Polish a gem", GEM_POLISHED, 1, {{"#gem", 1}, {IT_SAND, 2}}, GRINDSTONE},
    {"Obsidian shards (ground)", OBSIDIAN_SHARD, 3, {{blockItem(B_OBSIDIAN), 1}}, GRINDSTONE},
    {"Facet a gem", GEM_FACETED, 1, {{GEM_POLISHED, 1}, {"abrasive", 1}}, GEM_WHEEL},
    {"Gem necklace", NECKLACE, 1, {{IT_SILVER_INGOT, 1}, {GEM_POLISHED, 2}}, JEWEL_BENCH},
    {"Faceted necklace", NECKLACE, 2, {{ELECTRUM, 1}, {GEM_FACETED, 2}}, JEWEL_BENCH},
    {"Jewelled circlet", CIRCLET, 1, {{IT_GOLD_INGOT, 1}, {GEM_POLISHED, 1}}, JEWEL_BENCH},
    {"Gold rings", GOLD_RING, 4, {{IT_GOLD_INGOT, 1}}, JEWEL_BENCH},
    {"Electrum brooches", BROOCH, 4, {{ELECTRUM, 1}}, JEWEL_BENCH},
    // ================= w =================
    {"Armadillo shield", SHIELD_ARMADILLO, 1, {{sig("Armadillo shell"), 1}, {IT_HIDE, 1}}, AT_BENCH, TOOL_KNIFE},
    {"Wool cap", WOOL_CAP, 1, {{YARN, 3}}, AT_HAND, TOOL_NONE, 0, KNIT_NEEDLES},
    {"Wool coat", WOOL_COAT, 1, {{"#cloth", 4}, {IT_WOOL, 2}, {BUTTONS, 1}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Fleece-lined coat", WOOL_COAT, 1, {{"#cloth", 2}, {sig("Fleece"), 1}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Qiviut coat", WOOL_COAT, 1, {{"#cloth", 2}, {sig("Qiviut"), 1}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Wool trousers", WOOL_TROUSERS, 1, {{"#cloth", 3}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Felt boots", FELT_BOOTS, 1, {{FELT, 2}, {IT_HIDE, 1}}, AT_HAND, TOOL_KNIFE, 0, "boneneedle"},
    {"Loom", LOOM, 1, {{"#planks", 6}, {IT_STICK, 4}, {IT_CORDAGE, 2}}, AT_BENCH, TOOL_AXE},
    {"Sling", SLING, 1, {{IT_CORDAGE, 2}, {IT_HIDE, 1}}, AT_HAND, TOOL_KNIFE},
    {"Throwing spears", JAVELIN, 2, {{IT_STICK, 2}, {IT_FLINT, 1}, {IT_CORDAGE, 1}}, AT_HAND, TOOL_KNIFE},
    {"Bronze throwing spears", JAVELIN, 4, {{IT_STICK, 4}, {IT_BRONZE_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Club", CLUB, 1, {{"#log", 1}}, AT_BENCH, TOOL_AXE},
    {"Bronze mace", MACE, 1, {{IT_BRONZE_INGOT, 3}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Obsidian dagger", DAGGER_OBS, 1, {{OBSIDIAN_SHARD, 2}, {IT_STICK, 1}, {IT_SINEW, 1}}, AT_HAND},
    {"Bronze dagger", DAGGER_BZ, 1, {{IT_BRONZE_INGOT, 1}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Iron dagger", DAGGER_FE, 1, {{IT_IRON_INGOT, 1}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Iron halberd", HALBERD, 1, {{IT_IRON_INGOT, 3}, {"#log", 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Iron pike", PIKE, 1, {{IT_IRON_INGOT, 1}, {"#log", 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Crossbow", CROSSBOW, 1, {{IT_IRON_INGOT, 2}, {IT_PLANKS, 2}, {IT_CORDAGE, 2}, {"springs", 1}}, AT_BENCH, TOOL_KNIFE},
    {"Crossbow (horn prod)", CROSSBOW, 1, {{IT_IRON_INGOT, 1}, {IT_PLANKS, 2}, {IT_HORN, 2}, {IT_SINEW, 2}, {GLUE, 1}}, AT_BENCH, TOOL_KNIFE, 0, -1, "Horn and sinew glued into a short, stiff bow on a stock."},
    {"Crossbow bolts", BOLTS, 8, {{IT_IRON_INGOT, 1}, {IT_STICK, 4}, {IT_FEATHER, 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Quiver", QUIVER, 1, {{IT_HIDE, 1}, {IT_CORDAGE, 1}}, AT_HAND, TOOL_KNIFE, 0, "boneneedle"},
    {"Leather quiver", QUIVER, 1, {{LEATHER_I, 1}}, AT_HAND, TOOL_KNIFE, 0, "boneneedle"},
    {"Wooden shield", SHIELD_WOOD, 1, {{"#planks", 3}, {IT_HIDE, 1}}, AT_BENCH, TOOL_AXE},
    {"Bronze shield", SHIELD_BZ, 1, {{IT_BRONZE_INGOT, 3}, {"#planks", 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Scale mail", SCALE_MAIL, 1, {{IT_SCALES, 12}, {LEATHER_I, 2}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Pangolin scale mail", SCALE_MAIL, 1, {{sig("Pangolin scale"), 3}, {LEATHER_I, 2}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Chitin scale mail", SCALE_MAIL, 1, {{CHITIN_PLATE, 6}, {LEATHER_I, 2}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Chain mail shirt", CHAIN_MAIL, 1, {{IT_IRON_INGOT, 6}}, AT_ANVIL, TOOL_HAMMER, 0, -1, "Draw iron into wire, coil it, cut rings and rivet them shut."},
    {"Chain mail (galvanised wire)", CHAIN_MAIL, 1, {{7718, 2}, {"nails", 2}}, AT_ANVIL, TOOL_HAMMER},
    {"Mail coif", MAIL_COIF, 1, {{IT_IRON_INGOT, 3}}, AT_ANVIL, TOOL_HAMMER},
    {"Steel helm", STEEL_HELM, 1, {{"steel", 3}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Steel cuirass", STEEL_CUIRASS, 1, {{"steel", 6}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Steel greaves", STEEL_GREAVES, 1, {{"steel", 5}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Steel sabatons", STEEL_SABATONS, 1, {{"steel", 2}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Padded gambeson", GAMBESON, 1, {{"#cloth", 4}, {IT_WOOL, 4}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Feather cloak", FEATHER_CLOAK, 1, {{IT_FEATHER, 16}, {"#cloth", 2}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Snow goggles", GOGGLES, 1, {{IT_BONE, 1}, {IT_CORDAGE, 1}}, AT_HAND, TOOL_KNIFE},
    {"Straw sun hat", SUN_HAT, 1, {{"straw", 4}}, AT_HAND},
    {"Reed sun hat", SUN_HAT, 1, {{IT_REED, 6}}, AT_HAND},
    {"Oilskin coat", OILSKIN, 1, {{"#cloth", 4}, {IT_FISH_OIL, 2}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Sealskin coat", OILSKIN, 1, {{sig("Seal skin"), 2}, {IT_SINEW, 1}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Leather boots", BOOTS, 1, {{LEATHER_I, 2}, {IT_FAT, 1}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Snowshoes", SNOWSHOES, 1, {{IT_STICK, 4}, {IT_CORDAGE, 2}}, AT_HAND, TOOL_KNIFE},
    {"Crampons", CRAMPONS, 1, {{IT_IRON_INGOT, 2}, {LEATHER_I, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Ice axe", ICE_AXE, 1, {{IT_IRON_INGOT, 2}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Bee veil", BEE_VEIL, 1, {{"#cloth", 2}, {IT_STICK, 2}}, AT_BENCH, TOOL_KNIFE},
    {"Bee smoker", BEE_SMOKER, 1, {{"tinplate", 1}, {LEATHER_I, 1}}, AT_BENCH, TOOL_HAMMER},
    {"Bee smoker (copper)", BEE_SMOKER, 1, {{IT_COPPER_INGOT, 1}, {LEATHER_I, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Gas mask", GAS_MASK, 1, {{"actcarbon", 1}, {IT_GLASS, 1}, {LEATHER_I, 1}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Heat suit", HEAT_SUIT, 1, {{"#cloth", 4}, {"mica", 4}, {"alumina", 1}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Heat suit (mica)", HEAT_SUIT, 1, {{"#cloth", 4}, {"mica", 8}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Heat suit (magma eel)", HEAT_SUIT, 1, {{sig("Magma eel skin"), 2}, {"#cloth", 2}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Diving helmet", DIVE_HELM, 1, {{IT_COPPER_INGOT, 6}, {IT_GLASS, 1}, {"bigpump", 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Diving helmet (air bell)", DIVE_HELM, 1, {{IT_COPPER_INGOT, 6}, {IT_GLASS, 2}, {LEAD_SHEET, 2}}, AT_ANVIL, TOOL_HAMMER, 0, -1, "A weighted helmet holding a bubble of air."},
    {"Snare", SNARE, 1, {{IT_CORDAGE, 2}, {IT_STICK, 2}}, AT_HAND, TOOL_KNIFE},
    {"Bear trap", BEAR_TRAP, 1, {{IT_IRON_INGOT, 3}, {"springs", 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Bear trap (leaf spring)", BEAR_TRAP, 1, {{IT_IRON_INGOT, 5}}, AT_ANVIL, TOOL_HAMMER},
    {"Tripwire bell", TRIPWIRE, 1, {{IT_CORDAGE, 4}, {BELL, 1}, {IT_STICK, 1}}, AT_HAND},
    {"Backpack", BACKPACK, 1, {{LEATHER_I, 3}, {BRASS_I, 1}, {"#cloth", 1}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Hide backpack", BACKPACK, 1, {{IT_HIDE, 3}, {IT_CORDAGE, 2}}, AT_BENCH, TOOL_KNIFE, 0, "boneneedle"},
    {"Steel sword", STEEL_SWORD, 1, {{"steel", 3}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Steel spear", STEEL_SPEAR, 1, {{"steel", 2}, {IT_STICK, 2}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Damascus sword", DAMASCUS_SWORD, 1, {{DAMASCUS, 2}, {IT_STICK, 1}}, AT_ANVIL, TOOL_HAMMER, 4},
    {"Venom arrows", VENOM_ARROWS, 4, {{IT_ARROW, 4}, {IT_VENOM, 1}}, AT_HAND},
    // ================= r =================
    {"Mortar and pestle", MORTAR, 1, {{"#rock", 2}}, AT_HAND, TOOL_HAMMER},
    {"Settling tea", SETTLING_TEA, 1, {{"herbs", 1}, {IT_POT_BOILED, 1}}, AT_HAND},
    {"Charcoal draught", CHAR_DRAUGHT, 1, {{CHAR_POWDER, 1}, {IT_POT_BOILED, 1}}, AT_HAND},
    {"Willow bark tea", WILLOW_TEA, 1, {{"bark", 2}, {IT_POT_BOILED, 1}}, AT_HAND},
    {"Cooling draught", COOLING_DRAUGHT, 1, {{"#salt", 1}, {IT_POT_BOILED, 1}}, AT_HAND},
    {"Bandages", BANDAGE, 3, {{"#cloth", 1}}, AT_HAND, TOOL_KNIFE},
    {"Fibre bandage", BANDAGE, 1, {{IT_FIBER, 3}, {"herbs", 1}}, AT_HAND},
    {"Splint", SPLINT, 1, {{IT_STICK, 2}, {IT_CORDAGE, 1}}, AT_HAND, TOOL_KNIFE},
    {"Soap", SOAP, 2, {{IT_FAT, 2}, {"ash", 2}}, AT_HAND, TOOL_NONE, 0, IT_POT, "Boil fat with ash lye in a pot (needed in your pack)."},
    {"Water filter", FILTER, 1, {{IT_SAND, 4}, {IT_CHARCOAL, 2}, {IT_POT, 2}, {IT_CLAY, 2}}, AT_BENCH},
    {"Medical kit", MEDKIT, 1, {{BANDAGE, 2}, {SALVE, 1}, {ANTISEPTIC, 1}, {"pouch", 1}}, AT_HAND},
    {"Sickbed", SICKBED, 1, {{"bed", 1}, {"#cloth", 2}, {SOAP, 1}}, AT_BENCH},
    {"Steam sterilizer", STERILIZER, 1, {{"boiler", 1}, {"plate", 2}}, AT_BENCH, TOOL_HAMMER},
    {"Antibiotics", ANTIBIOTIC, 1, {{"penmould", 2}, {SPIRITS, 1}, {BOTTLE, 1}}, AT_BENCH, TOOL_NONE, 0, "microscope", "Purify the clean colony of a mould culture."},
    {"Vaccine", VACCINE, 1, {{6407, 2}, {SPIRITS, 1}, {BOTTLE, 1}}, AT_BENCH, TOOL_NONE, 0, "microscope"},
    // (v121: hidden for 1.0, nothing to do with it yet) {"Spectacles", SPECTACLES, 1, {{"lens", 2}, {BRASS_I, 1}}, AT_BENCH},
    {"Surgical kit", SURGICAL_KIT, 1, {{"stainless", 1}, {ANTISEPTIC, 2}, {ETHER, 1}, {"catgut", 2}, {"#cloth", 1}}, AT_BENCH},
    {"Pharmacy", PHARMACY, 1, {{"lab", 1}, {REMEDY, 4}, {"#planks", 4}}, AT_BENCH, TOOL_AXE},
    {"Stethoscope", STETHOSCOPE, 1, {{BRASS_I, 1}, {"rubber", 1}}, AT_BENCH},
    {"Prosthetic limb", PROSTHETIC, 1, {{"alum", 2}, {"springs", 1}}, AT_BENCH},
    {"Infirmary ward", INFIRMARY, 1, {{SICKBED, 1}, {STERILIZER, 1}, {"xray", 1}}, AT_BENCH, TOOL_NONE, 0, STETHOSCOPE},
    {"Medical nanobots", NANOMED, 1, {{"graphene", 1}, {"chips", 1}, {ANTIBIOTIC, 1}, {BOTTLE, 1}}, "nanofab"},
    // the mortar
    {"Herbal remedy", REMEDY, 2, {{"herbs", 2}}, MORTAR},
    {"Charcoal powder", CHAR_POWDER, 2, {{IT_CHARCOAL, 1}}, MORTAR},
    {"Aloe and honey salve", SALVE, 3, {{"herbs", 2}, {IT_HONEYCOMB, 1}, {IT_FAT, 1}}, MORTAR},
    {"Antiseptic", ANTISEPTIC, 2, {{SPIRITS, 1}, {"herbs", 1}}, MORTAR},
    {"Grind obsidian", OBSIDIAN_SHARD, 2, {{blockItem(B_OBSIDIAN), 1}}, MORTAR},
    // the pharmacy
    {"Remedies (measured)", REMEDY, 4, {{"herbs", 2}}, PHARMACY},
    {"Salve (measured)", SALVE, 5, {{"herbs", 2}, {IT_HONEYCOMB, 1}, {IT_FAT, 1}}, PHARMACY},
    {"Antiseptic (measured)", ANTISEPTIC, 3, {{SPIRITS, 1}, {"herbs", 1}}, PHARMACY},
    {"Vitamins", VITAMINS, 3, {{DIET_TONIC, 1}, {"#salt", 1}}, PHARMACY},
    {"Vitamins (berries)", VITAMINS, 1, {{IT_BERRIES, 4}, {"herbs", 2}, {IT_ORGAN_MEAT, 1}}, PHARMACY},
    {"Fever bark tincture (measured)", QUININE, 3, {{"bark", 2}, {SPIRITS, 1}}, PHARMACY},
    // ================= v =================
    {"Red dye", DYE_RED, 1, {{PETALS_RED, 3}}, AT_HAND, TOOL_NONE, 0, IT_POT, "Petals simmered in a pot (needed in your pack)."},
    {"Red dye (cochineal)", DYE_RED, 2, {{IT_RED_DYE, 1}}, AT_HAND},
    {"Yellow dye", DYE_YELLOW, 1, {{PETALS_YELLOW, 3}}, AT_HAND, TOOL_NONE, 0, IT_POT},
    {"Blue dye", DYE_BLUE, 1, {{PETALS_BLUE, 3}}, AT_HAND, TOOL_NONE, 0, IT_POT},
    {"Black dye", DYE_BLACK, 2, {{IT_CHARCOAL, 1}}, AT_HAND, TOOL_HAMMER, 0, IT_POT},
    {"White dye", DYE_WHITE, 2, {{"#limestone", 1}}, AT_HAND, TOOL_HAMMER},
    {"Brown dye", DYE_BROWN, 1, {{"bark", 3}}, AT_HAND, TOOL_NONE, 0, IT_POT},
    {"Green dye", DYE_GREEN, 2, {{DYE_YELLOW, 1}, {DYE_BLUE, 1}}, AT_HAND},
    {"Purple dye", DYE_PURPLE, 2, {{DYE_RED, 1}, {DYE_BLUE, 1}}, AT_HAND},
    {"Orange dye", DYE_ORANGE, 2, {{DYE_RED, 1}, {DYE_YELLOW, 1}}, AT_HAND},
    {"Pink dye", DYE_PINK, 2, {{DYE_RED, 1}, {DYE_WHITE, 1}}, AT_HAND},
    {"Ash mordant", MORDANT, 2, {{"ash", 2}}, AT_HAND, TOOL_NONE, 0, IT_POT_WATER},
    {"Iron mordant", MORDANT, 4, {{IT_IRON_INGOT, 1}}, AT_HAND, TOOL_NONE, 0, IT_POT_WATER},
    {"Dyed cloth", DYED_CLOTH, 1, {{"#cloth", 1}, {"dyes", 1}, {MORDANT, 1}}, AT_HAND, TOOL_NONE, 0, IT_POT},
    {"Felt", FELT, 2, {{IT_WOOL, 3}}, AT_HAND, TOOL_NONE, 0, IT_POT_WATER, "Wet the wool and work it until it mats (a pot of water in your pack)."},
    {"Knitting needles", KNIT_NEEDLES, 1, {{IT_STICK, 2}}, AT_HAND, TOOL_KNIFE},
    {"Knitting needles (bone)", KNIT_NEEDLES, 1, {{IT_BONE, 1}}, AT_HAND, TOOL_KNIFE},
    {"Knitted jumper", JUMPER, 1, {{YARN, 5}}, AT_HAND, TOOL_NONE, 0, KNIT_NEEDLES},
    {"Tanning pit", TANNING_PIT, 1, {{IT_CLAY, 4}, {"#planks", 2}}, AT_HAND, TOOL_DIGGER},
    {"Parchment", PARCHMENT, 4, {{IT_HIDE, 1}, {"#limestone", 1}}, AT_HAND, TOOL_NONE, 0, "hidescraper", "Lime the hide, scrape it with a hide scraper and stretch it."},
    {"Leather-bound book", LEATHER_BOOK, 1, {{PARCHMENT, 6}, {LEATHER_I, 1}, {GLUE, 1}}, AT_BENCH, TOOL_KNIFE, 0, "quill"},
    {"Shellac varnish", VARNISH, 2, {{IT_SHELLAC, 2}, {SPIRITS, 1}}, AT_HAND},
    {"Chitin plates", CHITIN_PLATE, 1, {{IT_CHITIN, 3}}, AT_BENCH, TOOL_KNIFE},
    {"Ivory figure", IVORY_FIGURE, 1, {{blockItem(B_IVORY), 1}}, AT_BENCH, TOOL_KNIFE},
    {"Amber figure", IVORY_FIGURE, 1, {{"amber", 2}}, AT_BENCH, TOOL_KNIFE},
    {"Bone figure", IVORY_FIGURE, 1, {{IT_LARGE_BONE, 1}, {IT_BONE, 2}}, AT_BENCH, TOOL_KNIFE},
    {"Mandible blade", MANDIBLE_BLADE, 1, {{IT_MANDIBLE, 1}, {IT_STICK, 1}, {IT_SINEW, 1}}, AT_HAND},
    {"Wing panes", WING_PANE, 2, {{IT_WING, 2}, {IT_STICK, 2}}, AT_BENCH, TOOL_KNIFE},
    {"Etched glass", ETCHED_GLASS, 2, {{IT_GLASS, 2}, {IT_FORMIC_ACID, 1}}, AT_BENCH},
    {"Candle mould", CANDLE_MOULD, 1, {{IT_BRONZE_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Moulded candles", blockItem(B_CANDLE), 8, {{IT_BEESWAX, 2}, {IT_CORDAGE, 1}}, AT_HAND, TOOL_NONE, 0, CANDLE_MOULD},
    {"Tallow candles", blockItem(B_CANDLE), 6, {{"rendering", 2}, {IT_CORDAGE, 1}}, AT_HAND, TOOL_NONE, 0, CANDLE_MOULD},
    {"Net", NET, 1, {{IT_CORDAGE, 6}}, AT_HAND},
    {"Net hammock", HAMMOCK, 1, {{NET, 1}, {IT_STICK, 2}}, AT_HAND},
    {"Tapestry", TAPESTRY, 1, {{DYED_CLOTH, 3}}, AT_BENCH, TOOL_NONE, 0, "boneneedle"},
    {"Wicker chair", WICKER_CHAIR, 1, {{"rods", 8}}, AT_BENCH, TOOL_KNIFE},
    {"Wicker hamper", HAMPER, 1, {{"rods", 6}, {"wicker", 1}}, AT_BENCH, TOOL_KNIFE},
    {"Bone buttons", BUTTONS, 6, {{IT_BONE, 1}}, AT_HAND, TOOL_KNIFE},
    {"Bronze buckles", BUTTONS, 12, {{IT_BRONZE_INGOT, 1}}, AT_ANVIL, TOOL_HAMMER},
    {"Tar-paper roofing", TARPAPER, 4, {{IT_PAPER, 2}, {PITCH, 1}}, AT_BENCH},
    {"Retting pond", RETTING_POND, 1, {{IT_CLAY, 4}, {IT_STONE, 4}}, AT_HAND, TOOL_DIGGER},
    // the loom
    {"Spin wool yarn", YARN, 1, {{IT_WOOL, 1}}, LOOM},
    {"Spin a fleece", YARN, 4, {{sig("Fleece"), 1}}, LOOM},
    {"Spin qiviut", YARN, 6, {{sig("Qiviut"), 1}}, LOOM},
    {"Spin linen thread", LINEN_THREAD, 1, {{FLAX_FIBRE, 1}}, LOOM},
    {"Spin cotton thread", COTTON_THREAD, 1, {{COTTON_BOLLS, 2}}, LOOM},
    {"Weave wool cloth", CLOTH, 1, {{YARN, 3}}, LOOM},
    {"Weave linen", CLOTH, 1, {{LINEN_THREAD, 3}}, LOOM},
    {"Weave sailcloth", SAILCLOTH, 1, {{LINEN_THREAD, 4}}, LOOM},
    {"Weave cotton cloth", COTTON_CLOTH, 1, {{COTTON_THREAD, 3}}, LOOM},
    {"Weave silk", SILK_CLOTH, 1, {{IT_SILK, 4}}, LOOM},
};

static const CStation STATIONS_[] = {
    {STILL, ST_PROCESS, "Copper still", "Mash or liquor in, fuel under it: spirits, medicines, lamp oil and essences come over.", 2, true, 0},
    {GRINDSTONE, ST_MAKE, "Grindstone", "Polish gems and grind hard things."},
    {MINT, ST_MAKE, "Mint", "Strike coins: twice as many from each ingot as at the anvil."},
    {CRUCIBLE_FURNACE, ST_PROCESS, "Crucible furnace", "Two crucibles over a bellows-blown fire, one step hotter than its fuel: charcoal for brass, pewter and nickel, coke for titanium and carbide.", 2, true, 1},
    {WASH_PLANT, ST_PROCESS, "Wash plant", "Put ore in: crushed, jigged and washed, every two ores give three.", 1, false, 0, NEED_WATER, 0, "Needs water beside it"},
    {JEWEL_BENCH, ST_MAKE, "Jeweller's bench", "Rings, necklaces, circlets and brooches, set with gems."},
    {GEM_WHEEL, ST_MAKE, "Gem cutting wheel", "Cut facets on polished gems."},
    {LOOM, ST_MAKE, "Loom", "Spin wool, flax and cotton into yarn and thread; weave cloth, sailcloth and silk."},
    {SNARE, ST_PROCESS, "Snare", "Set and wait: now and then something small is caught. Look in it.", 1, false, 0},
    {BEAR_TRAP, ST_PROCESS, "Bear trap", "Set and wait: now and then something big is caught. Look in it.", 1, false, 0},
    {MORTAR, ST_MAKE, "Mortar and pestle", "Grind herbs, charcoal and rare drops into medicine."},
    {FILTER, ST_PROCESS, "Water filter", "Put in a pot of water from anywhere: it comes out clean.", 1, false, 0},
    {STERILIZER, ST_PROCESS, "Steam sterilizer", "Fuel under the boiler: boils water clean, and cloth into sterile bandages.", 1, true, 0},
    {PHARMACY, ST_MAKE, "Pharmacy", "Medicines made exact: more from the same herbs."},
    {TANNING_PIT, ST_PROCESS, "Tanning pit", "Hide in one side, bark or salt in the other: leather, slowly. Needs water beside it.", 2, false, 0, NEED_WATER, 0, "Needs water beside it"},
    {RETTING_POND, ST_PROCESS, "Retting pond", "Soak flax stalks until the fibre comes free. Needs water beside it.", 1, false, 0, NEED_WATER, 0, "Needs water beside it"},
};

static const CProc PROCS_[] = {
    // the smelter (one input; heat 2: charcoal or coal)
    {AT_SMELTER, {{"zincore", 1}}, ZINC, 1, 25, 2, -1, 0, "Zinc"},
    {AT_SMELTER, {{"merc", 1}}, MERCURY, 1, 20, 1, -1, 0, "Mercury"},
    {AT_SMELTER, {{"bism", 1}}, BISMUTH_I, 1, 20, 1, -1, 0, "Bismuth"},
    // the crucible furnace (heat: its fuel + 1)
    {CRUCIBLE_FURNACE, {{IT_COPPER_INGOT, 3}, {ZINC, 1}}, BRASS_I, 4, 30, 2, -1, 0, "Brass"},
    {CRUCIBLE_FURNACE, {{IT_TIN_INGOT, 4}, {IT_LEAD_INGOT, 1}}, PEWTER, 5, 30, 2, -1, 0, "Pewter"},
    {CRUCIBLE_FURNACE, {{IT_GOLD_INGOT, 1}, {IT_SILVER_INGOT, 1}}, ELECTRUM, 2, 30, 2, -1, 0, "Electrum"},
    {CRUCIBLE_FURNACE, {{IT_COPPER_INGOT, 2}, {IT_TIN_INGOT, 1}}, BELL_METAL, 3, 30, 2, -1, 0, "Bell metal"},
    {CRUCIBLE_FURNACE, {{IT_LEAD_INGOT, 3}, {"antim", 1}}, TYPE_METAL, 4, 30, 2, -1, 0, "Type metal"},
    {CRUCIBLE_FURNACE, {{IT_LEAD_INGOT, 3}, {BISMUTH_I, 1}}, TYPE_METAL, 4, 30, 2, -1, 0, "Type metal (bismuth)"},
    {CRUCIBLE_FURNACE, {{"zincore", 2}}, ZINC, 2, 30, 2, -1, 0, "Zinc"},
    {CRUCIBLE_FURNACE, {{"nickel", 2}}, NICKEL_I, 1, 40, 3, -1, 0, "Nickel"},
    {CRUCIBLE_FURNACE, {{"cobalt", 2}}, COBALT_I, 1, 40, 3, -1, 0, "Cobalt"},
    {CRUCIBLE_FURNACE, {{"tung", 2}, {COBALT_I, 1}}, WC, 2, 60, 3, -1, 0, "Tungsten carbide"},
    {CRUCIBLE_FURNACE, {{"chrome", 2}, {NICKEL_I, 1}}, CRNI, 2, 45, 3, -1, 0, "Chrome-nickel"},
    {CRUCIBLE_FURNACE, {{"magnesite", 2}, {"#salt", 1}}, MAGNESIUM, 1, 45, 3, -1, 0, "Magnesium"},
    {CRUCIBLE_FURNACE, {{"lith", 2}, {"#limestone", 1}}, LITHIUM, 1, 45, 3, -1, 0, "Lithium carbonate"},
    {CRUCIBLE_FURNACE, {{ZINC, 6}, {"#salt", 1}}, INDIUM, 1, 60, 3, ZINC, 5, "Indium"},
    {CRUCIBLE_FURNACE, {{"steel", 3}, {CRNI, 1}}, STAINLESS, 4, 45, 3, -1, 0, "Stainless steel"},
    {CRUCIBLE_FURNACE, {{"ticl4", 2}, {MAGNESIUM, 1}}, TITANIUM, 1, 60, 4, -1, 0, "Titanium"},
    {CRUCIBLE_FURNACE, {{"#limestone", 1}, {"coke", 1}}, CARBIDE, 1, 45, 4, -1, 0, "Calcium carbide"},
    // the still (fuelled, two inputs)
    {STILL, {{IT_BERRIES, 6}, {IT_POT_WATER, 1}}, SPIRITS, 1, 40, 1, IT_POT, 1, "Berry spirits"},
    {STILL, {{IT_HONEYCOMB, 2}, {IT_POT_WATER, 1}}, SPIRITS, 1, 40, 1, IT_POT, 1, "Mead spirits"},
    {STILL, {{"drinks", 1}}, SPIRITS, 2, 30, 1, -1, 0, "Spirits"},
    {STILL, {{IT_VENOM, 1}, {BOTTLE, 1}}, ANTIVENOM, 1, 30, 1, -1, 0, "Antivenom"},
    {STILL, {{IT_BERRIES, 4}, {"herbs", 2}}, DIET_TONIC, 2, 40, 1, -1, 0, "Diet tonic"},
    {STILL, {{"bark", 3}, {SPIRITS, 1}}, QUININE, 2, 40, 1, -1, 0, "Fever bark"},
    {STILL, {{"kelpharv", 3}, {IT_POT_WATER, 1}}, IODINE, 1, 40, 1, IT_POT, 1, "Iodine"},
    {STILL, {{SPIRITS, 2}, {"sulfur", 1}}, ETHER, 1, 45, 2, -1, 0, "Ether"},
    {STILL, {{"#flower", 4}, {SPIRITS, 1}}, PERFUME, 2, 40, 1, -1, 0, "Perfume"},
    {STILL, {{"oil", 2}}, LAMP_OIL, 2, 40, 1, -1, 0, "Lamp oil"},
    // the wash plant: two ores in, three out
    {WASH_PLANT, {{"cuore", 2}}, "cuore", 3, 40, 0, IT_SAND, 1, "Copper ore"},
    {WASH_PLANT, {{"snore", 2}}, "snore", 3, 40, 0, IT_SAND, 1, "Tin ore"},
    {WASH_PLANT, {{"feore", 2}}, "feore", 3, 40, 0, IT_SAND, 1, "Iron ore"},
    {WASH_PLANT, {{"galena", 2}}, "galena", 3, 40, 0, IT_SAND, 1, "Galena"},
    {WASH_PLANT, {{"zincore", 2}}, "zincore", 3, 40, 0, IT_SAND, 1, "Sphalerite"},
    {WASH_PLANT, {{"auore", 2}}, "auore", 3, 40, 0, IT_SAND, 1, "Gold ore"},
    {WASH_PLANT, {{"agore", 2}}, "agore", 3, 40, 0, IT_SAND, 1, "Silver ore"},
    // traps (from nothing, slowly)
    {SNARE, {}, IT_RAW_MEAT, 1, 300, 0, IT_HIDE, 1, "Small game"},
    {BEAR_TRAP, {}, IT_RAW_MEAT, 3, 900, 0, IT_FUR_PELT, 1, "Big game"},
    // medicine and water
    {FILTER, {{IT_POT_WATER, 1}}, IT_POT_BOILED, 1, 25, 0, -1, 0, "Clean water"},
    {STERILIZER, {{IT_POT_WATER, 1}}, IT_POT_BOILED, 1, 8, 1, -1, 0, "Boiled water"},
    {STERILIZER, {{"#cloth", 1}}, BANDAGE, 4, 20, 1, -1, 0, "Sterile bandages"},
    // leather and flax
    {TANNING_PIT, {{IT_HIDE, 1}, {"bark", 2}}, LEATHER_I, 1, 120, 0, -1, 0, "Bark-tanned leather"},
    {TANNING_PIT, {{IT_HIDE, 1}, {"#salt", 1}}, LEATHER_I, 1, 150, 0, -1, 0, "Salt-cured leather"},
    {TANNING_PIT, {{IT_FUR_PELT, 1}, {"bark", 2}}, LEATHER_I, 1, 120, 0, -1, 0, "Leather from a pelt"},
    {RETTING_POND, {{FLAX_STALKS, 3}}, FLAX_FIBRE, 2, 90, 0, -1, 0, "Flax fibre"},
    // the campfire (one input)
    {AT_CAMPFIRE, {{IT_HIDE, 1}}, GLUE, 2, 30, 0, -1, 0, "Hide glue"},
    {AT_CAMPFIRE, {{IT_LARGE_BONE, 1}}, GLUE, 1, 30, 0, -1, 0, "Bone glue"},
    {AT_CAMPFIRE, {{"resin", 1}}, PITCH, 2, 25, 0, -1, 0, "Pitch"},
};

// Breaking blocks: petals from flowers, flax and cotton from their plants, peat bricks with the peat spade, shards from obsidian.
static const CDrop DROPS_[] = {
    {B_POPPY, 0, TOOL_NONE, -1, PETALS_RED, 1, 1.0f, false}, {B_TULIP, 0, TOOL_NONE, -1, PETALS_RED, 1, 1.0f, false},
    {B_PEONY, 0, TOOL_NONE, -1, PETALS_RED, 1, 1.0f, false}, {B_FIREWEED, 0, TOOL_NONE, -1, PETALS_RED, 1, 1.0f, false},
    {B_PROTEA, 0, TOOL_NONE, -1, PETALS_RED, 1, 1.0f, false}, {B_BIRD_OF_PARADISE, 0, TOOL_NONE, -1, PETALS_RED, 1, 1.0f, false},
    {B_SUNFLOWER, 0, TOOL_NONE, -1, PETALS_YELLOW, 2, 1.0f, false}, {B_DESERT_MARIGOLD, 0, TOOL_NONE, -1, PETALS_YELLOW, 1, 1.0f, false},
    {B_BUTTERCUP, 0, TOOL_NONE, -1, PETALS_YELLOW, 1, 1.0f, false}, {B_MARSH_MARIGOLD, 0, TOOL_NONE, -1, PETALS_YELLOW, 1, 1.0f, false},
    {B_PRIMROSE, 0, TOOL_NONE, -1, PETALS_YELLOW, 1, 1.0f, false}, {B_CALIFORNIA_POPPY, 0, TOOL_NONE, -1, PETALS_YELLOW, 1, 1.0f, false},
    {B_TIGER_LILY, 0, TOOL_NONE, -1, PETALS_YELLOW, 1, 1.0f, false},
    {B_CORNFLOWER, B_BLUEBELL, TOOL_NONE, -1, PETALS_BLUE, 1, 1.0f, false}, {B_LUPINE, 0, TOOL_NONE, -1, PETALS_BLUE, 1, 1.0f, false},
    {B_GENTIAN, 0, TOOL_NONE, -1, PETALS_BLUE, 1, 1.0f, false}, {B_IRIS, 0, TOOL_NONE, -1, PETALS_BLUE, 1, 1.0f, false},
    {B_FORGET_ME_NOT, 0, TOOL_NONE, -1, PETALS_BLUE, 1, 1.0f, false}, {B_ASTER, 0, TOOL_NONE, -1, PETALS_BLUE, 1, 1.0f, false},
    {B_FOXGLOVE, 0, TOOL_NONE, -1, PETALS_BLUE, 1, 1.0f, false}, {B_ORCHID, 0, TOOL_NONE, -1, PETALS_BLUE, 1, 1.0f, false},
    {B_HEATH_ORCHID, 0, TOOL_NONE, -1, PETALS_BLUE, 1, 1.0f, false},
    {B_DAISY, 0, TOOL_NONE, -1, PETALS_WHITE, 1, 1.0f, false}, {B_EDELWEISS, 0, TOOL_NONE, -1, PETALS_WHITE, 1, 1.0f, false},
    {B_COTTON_GRASS, 0, TOOL_NONE, -1, PETALS_WHITE, 1, 1.0f, false}, {B_SAXIFRAGE, 0, TOOL_NONE, -1, PETALS_WHITE, 1, 1.0f, false},
    {B_CLOVER, 0, TOOL_NONE, -1, PETALS_WHITE, 1, 1.0f, false}, {B_WINDFLOWER, 0, TOOL_NONE, -1, PETALS_WHITE, 1, 1.0f, false},
    {B_FLAX, 0, TOOL_NONE, -1, FLAX_STALKS, 2, 1.0f, true},
    {B_WILD_COTTON, 0, TOOL_NONE, -1, COTTON_BOLLS, 2, 1.0f, true},
    {B_PEAT, 0, TOOL_NONE, PEAT_SPADE, PEAT_BRICK, 2, 1.0f, true},
    {B_OBSIDIAN, 0, TOOL_HAMMER, -1, OBSIDIAN_SHARD, 2, 1.0f, false},
};

CONTENT_CHUNK(b2, CONTENT_ARR(ITEMS), CONTENT_ARR(BLOCKS_), CONTENT_ARR(RECIPES_), CONTENT_ARR(STATIONS_), CONTENT_ARR(PROCS_));
CONTENT_DROPS(b2, DROPS_);

// ---------------- signature drops (unique_data.h) get their uses ----------------
// Medicine drops are ground at the mortar; dye drops make dyes; armour drops make shields and leather; fangs and teeth
// tip arrows. Built once at start-up from the table, so a new creature's drop finds its use by its kind and words.
static bool hasWord(const UniqueDrop& u, const char* w) { return strstr(u.name, w) || strstr(u.desc, w); }
static std::vector<CRecipe> buildSigRecipes() {
    static std::deque<std::string> names;
    std::vector<CRecipe> out;
    auto add = [&](const UniqueDrop& u, int id, const char* what, int outItem, int n, CIn extra, CRef at, uint8_t tool) {
        names.push_back(std::string(what) + " (" + u.name + ")");
        CRecipe r;
        r.name = names.back().c_str();
        r.out = CRef(outItem); r.outN = n;
        r.in[0] = CIn{CRef(id), 1};
        if (extra.n > 0) r.in[1] = extra;
        r.at = at; r.tool = tool;
        out.push_back(r);
    };
    for (int i = 0; i < UNIQUE_N; i++) {
        const UniqueDrop& u = UNIQUE_DROPS[i];
        int id = ID_UNIQUE + i;
        if (strcmp(u.use, "medicine") == 0) {
            if (hasWord(u, "venom") || hasWord(u, "Venom") || hasWord(u, "fang") || hasWord(u, "tentacle") || hasWord(u, "spur"))
                add(u, id, "Antivenom", ANTIVENOM, 2, CIn{CRef(BOTTLE), 2}, CRef(MORTAR), TOOL_NONE);
            else if (hasWord(u, "burn"))
                add(u, id, "Cooling gel", COOLING_GEL, 3, CIn{}, CRef(MORTAR), TOOL_NONE);
            else if (hasWord(u, "slime") || hasWord(u, "gill") || hasWord(u, "tail") || hasWord(u, "eech") || hasWord(u, "jaws") ||
                     hasWord(u, "tick") || hasWord(u, "skin"))
                add(u, id, "Healing poultice", POULTICE, 2, CIn{"herbs", 1}, CRef(MORTAR), TOOL_NONE);
            else if (hasWord(u, "tonic") || hasWord(u, "liver") || hasWord(u, "oil") || hasWord(u, "fat") || hasWord(u, "seahorse"))
                add(u, id, "Restoring tonic", RESTORING_TONIC, 3, CIn{}, CRef(MORTAR), TOOL_NONE);
            else
                add(u, id, "Fever draught", FEVER_DRAUGHT, 2, CIn{"herbs", 1}, CRef(MORTAR), TOOL_NONE);
        } else if (strcmp(u.use, "dye") == 0) {
            int dye = hasWord(u, "pink") ? DYE_PINK : hasWord(u, "blue") ? DYE_BLUE : hasWord(u, "orange") ? DYE_ORANGE
                    : hasWord(u, "Black") || hasWord(u, "black") ? DYE_BLACK : hasWord(u, "Sepia") || hasWord(u, "sepia") ? DYE_BROWN
                    : hasWord(u, "red") || hasWord(u, "scarlet") || hasWord(u, "crimson") ? DYE_RED
                    : hasWord(u, "brilliant") ? DYE_GREEN : DYE_YELLOW;
            add(u, id, "Dye", dye, 3, CIn{}, CRef(AT_HAND), TOOL_NONE);
        } else if (strcmp(u.use, "armour") == 0) {
            if (!(hasWord(u, "hide") || hasWord(u, "skin") || hasWord(u, "pelt")))  // (hides and pelts go to the tanning pit: below)
                add(u, id, "Scute shield", SHIELD_SCUTE, 1, CIn{"#planks", 1}, CRef(AT_BENCH), TOOL_KNIFE);
        } else if ((strcmp(u.use, "tool") == 0 || strcmp(u.use, "craft") == 0) && (hasWord(u, "fang") || hasWord(u, "tusk") || hasWord(u, "tooth") || hasWord(u, "teeth"))) {
            add(u, id, "Fang-tipped arrows", FANG_ARROWS, 6, CIn{CRef(IT_ARROW), 6}, CRef(AT_HAND), TOOL_KNIFE);
        }
    }
    return out;
}
static std::vector<CProc> buildSigProcs() {
    std::vector<CProc> out;
    for (int i = 0; i < UNIQUE_N; i++) {
        const UniqueDrop& u = UNIQUE_DROPS[i];
        if (strcmp(u.use, "armour") != 0 || !(hasWord(u, "hide") || hasWord(u, "skin") || hasWord(u, "pelt"))) continue;
        CProc p;
        p.at = CRef(TANNING_PIT);
        p.in[0] = CIn{CRef(ID_UNIQUE + i), 1};
        p.in[1] = CIn{"bark", 2};
        p.out = CRef(LEATHER_I); p.outN = 3;
        p.secs = 150;
        p.name = u.name;
        out.push_back(p);
    }
    return out;
}
static const std::vector<CRecipe> SIG_RECIPES = buildSigRecipes();
static const std::vector<CProc> SIG_PROCS = buildSigProcs();
static ContentReg s_contentReg_b2sig(ContentChunk{"b2sig", CONTENT_NONE, CONTENT_NONE, SIG_RECIPES.data(), (int)SIG_RECIPES.size(), CONTENT_NONE,
                                                  SIG_PROCS.data(), (int)SIG_PROCS.size()});

// ================= the game hooks (content_b2.h) =================
struct B2Weapon { int item; float dmg, reach, cd; };
// (the built spears: flint 10, copper 13, bronze 16 at reach 6.5; swords: bronze 18, iron 22 at 5)
static const B2Weapon WEAPONS[] = {
    {CLUB, 9, 4.5f, 0.6f}, {MACE, 19, 4.5f, 0.75f},
    {DAGGER_OBS, 11, 4.0f, 0.3f}, {DAGGER_BZ, 13, 4.0f, 0.3f}, {DAGGER_FE, 16, 4.0f, 0.3f}, {METEOR_KNIFE, 12, 4.5f, 0.35f},
    {HALBERD, 24, 7.0f, 0.8f}, {PIKE, 18, 7.5f, 0.6f}, {JAVELIN, 9, 6.0f, 0.6f},
    {STEEL_SWORD, 26, 5.0f, 0.45f}, {STEEL_SPEAR, 20, 6.5f, 0.6f}, {DAMASCUS_SWORD, 26, 5.0f, 0.4f},
};
bool b2WeaponStats(int item, float& dmg, float& reach, float& cooldown) {
    for (auto& w : WEAPONS) if (w.item == item) { dmg = w.dmg; reach = w.reach; cooldown = w.cd; return true; }
    return false;
}
int b2Launcher(int held) {
    if (held == IT_BOW) return B2_BOW;
    if (held == CROSSBOW) return B2_CROSSBOW;
    if (held == SLING) return B2_SLING;
    if (held == JAVELIN) return B2_JAVELIN;
    return B2_NONE;
}
int b2Ammo(int launcher, int held, Pack& p, float* dmgAdd) {
    if (dmgAdd) *dmgAdd = 0;
    switch (launcher) {
    case B2_BOW:
        if (p.count(VENOM_ARROWS) > 0) { if (dmgAdd) *dmgAdd = 6; return VENOM_ARROWS; }
        if (p.count(FANG_ARROWS) > 0) { if (dmgAdd) *dmgAdd = 3; return FANG_ARROWS; }
        return p.count(IT_ARROW) > 0 ? IT_ARROW : -1;
    case B2_CROSSBOW: return p.count(BOLTS) > 0 ? BOLTS : -1;
    case B2_SLING: return p.count(IT_STONE) > 0 ? IT_STONE : -1;
    case B2_JAVELIN: return p.count(held) > 0 ? held : -1;  // (it throws itself)
    }
    return -1;
}
bool wornTag(const char* tag);
bool b2BeeSafe(Pack& p) { return p.count(BEE_SMOKER) > 0 || wornTag("beeveil"); }  // (v134: stings)
float b2FallMul(Pack& p) { return p.count(PROSTHETIC) > 0 ? 0.5f : 1.0f; }  // (v134: the sprung limb takes the shock)
float b2DrawRate(int launcher, Pack& p) {
    float r = launcher == B2_CROSSBOW ? 0.5f : 1.0f;  // (spanning a crossbow takes two seconds)
    if ((launcher == B2_BOW || launcher == B2_SLING) && p.count(QUIVER) > 0) r *= 1.5f;
    return r;
}
void b2Shot(int launcher, float draw, float& speed, float& dmg) {
    switch (launcher) {
    case B2_CROSSBOW: speed = 20 + 30 * draw; dmg = 8 + 24 * draw; break;
    case B2_SLING: speed = 10 + 22 * draw; dmg = 3 + 9 * draw; break;
    case B2_JAVELIN: speed = 10 + 16 * draw; dmg = 8 + 16 * draw; break;
    default: speed = 12 + 26 * draw; dmg = 5 + 15 * draw; break;  // (the bow, as before)
    }
}
int b2MendMetal(int item) {
    const CItem* c = contentItem(item);
    if (!c || c->kind != CK_TOOL) return -1;
    if (item >= TITAN_KNIFE && item < TITAN_KNIFE + 4) return TITANIUM;
    if (item >= ALLOY_KNIFE && item < ALLOY_KNIFE + 4) return contentResolve(CRef("alloysteel"));
    if (item == STEEL_SWORD || item == STEEL_SPEAR || item == DAMASCUS_SWORD || (item >= STEEL_KNIFE && item < STEEL_KNIFE + 4) ||
        (item >= CARBIDE_KNIFE && item < DIAMOND_KNIFE + 4))
        return contentResolve(CRef("steel"));
    if (item == SLING || item == CLUB || item == DAGGER_OBS || item == MANDIBLE_BLADE) return -1;  // (not metal)
    switch (c->tier) {
    case 2: return IT_COPPER_INGOT;
    case 3: return item == ICE_AXE ? IT_IRON_INGOT : IT_BRONZE_INGOT;
    case 4: return IT_IRON_INGOT;
    }
    return -1;
}

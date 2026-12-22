// The content framework (content.h): the registry of every chunk's items, blocks, recipes and stations, the
// lookups the game's hooks use, recipe crafting from the pack and the PROCESS stations' work. Headless.
#include "lang.h"
#include "content.h"
#include "build.h"
#include "recipes.h"
#include "balance.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <unordered_map>

uint8_t CONTENT_EMIT[CBLOCK_END - CBLOCK0];
uint8_t CONTENT_STATION[CBLOCK_END - CBLOCK0];

// ---------------- item makers ----------------
static CItem base(int id, const char* tree, const char* name, int icon, uint32_t color, const char* desc, int kind) {
    CItem c;
    c.id = id; c.tree = tree ? tree : ""; c.name = name; c.icon = (uint8_t)icon; c.color = color; c.desc = desc; c.kind = (uint8_t)kind;
    return c;
}
CItem cMat(int id, const char* tree, const char* name, int icon, uint32_t color, const char* desc) { return base(id, tree, name, icon, color, desc, CK_MATERIAL); }
CItem cFood(int id, const char* tree, const char* name, int icon, uint32_t color, surv::Food f, const char* desc) {
    CItem c = base(id, tree, name, icon, color, desc, CK_FOOD); c.food = f; return c;
}
CItem cDrink(int id, const char* tree, const char* name, int icon, uint32_t color, surv::Food f, const char* desc) {
    CItem c = base(id, tree, name, icon, color, desc, CK_DRINK); c.food = f; c.stackN = 8; return c;
}
CItem cMed(int id, const char* tree, const char* name, int icon, uint32_t color, int cures, const char* desc) {
    CItem c = base(id, tree, name, icon, color, desc, CK_MEDICINE); c.cures = cures; c.stackN = 16; return c;
}
CItem cFuel(int id, const char* tree, const char* name, int icon, uint32_t color, float secs, int heat, const char* desc) {
    CItem c = base(id, tree, name, icon, color, desc, CK_FUEL); c.burn = secs; c.heat = (uint8_t)heat; return c;
}
CItem cTool(int id, const char* tree, const char* name, int icon, uint32_t color, int toolKind, int tier, int life, const char* desc) {
    CItem c = base(id, tree, name, icon, color, desc, CK_TOOL); c.toolKind = (uint8_t)toolKind; c.tier = (uint8_t)tier; c.life = life; c.stackN = 1; return c;
}
CItem cWear(int id, const char* tree, const char* name, int icon, uint32_t color, int part, float cut, float warmth, const char* desc) {
    CItem c = base(id, tree, name, icon, color, desc, CK_WEAR); c.wearPart = (int8_t)part; c.cut = cut; c.warmth = warmth; c.stackN = 1; return c;
}
CItem cPlace(int id, const char* tree, const char* name, int block, const char* desc) {
    CItem c = base(id, tree, name, IC_BLOCK, 0x808080, desc, CK_PLACE); c.block = block; c.stackN = 16; return c;
}

// ---------------- the registry ----------------
static std::vector<ContentChunk>& chunks() { static std::vector<ContentChunk>* v = new std::vector<ContentChunk>(); return *v; }
static bool s_dirty = true;
static void applyBalance();
ContentReg::ContentReg(const ContentChunk& c) { chunks().push_back(c); s_dirty = true; }
static std::vector<ContentDrops>& dropTables() { static std::vector<ContentDrops>* v = new std::vector<ContentDrops>(); return *v; }
ContentDropReg::ContentDropReg(const ContentDrops& d) { dropTables().push_back(d); s_dirty = true; }

static const CItem* s_item[CONTENT_ITEM_END - CONTENT_ITEM0];
static const CBlock* s_block[CBLOCK_END - CBLOCK0];
static const CStation* s_station[CBLOCK_END - CBLOCK0];
// (function-local, so they exist whatever order the files' start-up code runs in)
template <class T, int N> static T& keepAlive() { static T* v = new T(); return *v; }
#define s_tree keepAlive<std::unordered_map<std::string, int>, 0>()  // tree id -> game id or group
#define s_tags keepAlive<std::vector<std::string>, 1>()               // item tags (groups -200 - index)
#define s_unresolved keepAlive<std::vector<std::string>, 2>()
#define s_recipes keepAlive<std::vector<CRecipeR>, 3>()
#define s_procs keepAlive<std::vector<CProcR>, 4>()
#define s_tiles keepAlive<std::vector<TexRef>, 5>()                   // painted tile k: CONTENT_TILE0 + k
static int s_count = 0;

// Groups (built-in: G_LOG -100 counting up; item tags: G_TAG0 -200 counting down)
enum { G_LOG = -100, G_PLANKS, G_ROCK, G_GEM, G_FLOWER, G_SAPLING, G_ORE, G_DRESSED, G_LIMESTONE, G_SALT, G_GRAIN, G_MUSHROOM, G_TAG0 = -200 };
static const char* GROUP_NAME[] = {TRN("log"), TRN("planks"), TRN("rock"), TRN("gem"), TRN("flower"), TRN("sapling"), TRN("ore"), TRN("dressed stone"), TRN("limestone"), TRN("salt"), TRN("grain"), TRN("mushroom")};  // (also the "#log" keys: translated where shown)

int contentTile(TexRef t) {
    if (t < 0x10000) return (int)t;
    for (size_t k = 0; k < s_tiles.size(); k++) if (s_tiles[k] == t) return CONTENT_TILE0 + (int)k;
    if (CONTENT_TILE0 + (int)s_tiles.size() >= CONTENT_TILE_END) return TX_PLANKS;  // (full: a plain tile)
    s_tiles.push_back(t);
    return CONTENT_TILE0 + (int)s_tiles.size() - 1;
}
int contentTilesUsed() { return (int)s_tiles.size(); }
TexRef contentTileRef(int tile) { int k = tile - CONTENT_TILE0; return k >= 0 && k < (int)s_tiles.size() ? s_tiles[k] : 0; }

static int dropOf(int b) { return BLOCKS[b].drop; }
static void builtAliases() {
    struct A { const char* t; int id; };
    const A L[] = {
        {"stick", IT_STICK}, {"flint", IT_FLINT}, {"fiber", IT_FIBER}, {"stone", IT_STONE}, {"rock", G_ROCK}, {"reed", IT_REED},
        {"clay", IT_CLAY}, {"sand", IT_SAND}, {"log", G_LOG}, {"log2", G_LOG}, {"fireclay", dropOf(B_FIRECLAY)}, {"resin", dropOf(B_RESIN)},
        {"lode", dropOf(B_MAGNETITE)}, {"coal", dropOf(B_COAL_ORE)}, {"cuore", dropOf(B_COPPER_ORE)}, {"snore", dropOf(B_TIN_ORE)},
        {"feore", dropOf(B_IRON_ORE)}, {"galena", dropOf(B_GALENA)}, {"agore", dropOf(B_SILVER_ORE)}, {"auore", dropOf(B_GOLD_ORE)},
        {"water", IT_POT_WATER}, {"berries", IT_BERRIES}, {"roots", blockItem(B_WILD_POTATO)}, {"beans", blockItem(B_WILD_BEANS)},
        {"grain", G_GRAIN}, {"mush", G_MUSHROOM}, {"comb", IT_HONEYCOMB}, {"meat", IT_RAW_MEAT}, {"fowl", IT_WHITE_MEAT},
        {"organ", IT_ORGAN_MEAT}, {"fish", IT_RAW_FISH}, {"grub", IT_GRUB}, {"hide", IT_HIDE}, {"fur", IT_FUR_PELT}, {"fat", IT_FAT},
        {"sinew", IT_SINEW}, {"guts", IT_GUTS}, {"lbone", IT_LARGE_BONE}, {"wool", IT_WOOL}, {"blubber", IT_BLUBBER},
        {"fishoil", IT_FISH_OIL}, {"silk", IT_SILK}, {"glow", IT_GLOW_SAC}, {"feather", IT_FEATHER}, {"cord", IT_CORDAGE},
        {"knife", IT_KNIFE}, {"axe", IT_AXE}, {"hammer", IT_HAMMER}, {"digger", IT_DIGGER}, {"planks", IT_PLANKS}, {"torch", IT_TORCH},
        {"candle", blockItem(B_CANDLE)}, {"wax", IT_BEESWAX}, {"bone", IT_BONE}, {"bedroll", blockItem(B_BEDROLL)},
        {"thatch", cubeItem(B_THATCH)}, {"skin", IT_SKIN_EMPTY}, {"paper", IT_PAPER}, {"study", IT_STUDY}, {"pin", IT_PINBOARD},
        {"map", IT_MAP}, {"compass", IT_COMPASS}, {"workbench", IT_WORKBENCH}, {"bed", blockItem(B_BED)}, {"campfire", blockItem(B_CAMPFIRE)},
        {"cmeat", IT_COOKED_MEAT}, {"cfowl", IT_COOKED_FOWL}, {"corgan", IT_COOKED_ORGAN}, {"cfish", IT_COOKED_FISH},
        {"cgrub", IT_ROAST_GRUBS}, {"croots", IT_ROAST_ROOTS}, {"cbeans", IT_COOKED_BEANS}, {"cgrain", IT_PARCHED_GRAIN},
        {"cmush", IT_COOKED_MUSHROOMS}, {"potwater", IT_POT_WATER}, {"boiled", IT_POT_BOILED}, {"stew", IT_STEW},
        {"skinfull", IT_SKIN_FULL}, {"potbench", IT_POTBENCH}, {"former", IT_FORMER}, {"rack", IT_RACK}, {"kiln", IT_KILN},
        {"wetpot", IT_POT_WET}, {"leatherpot", IT_POT_LEATHER}, {"drypot", IT_POT_DRY}, {"pot", IT_POT}, {"shards", IT_SHARDS},
        {"glass", IT_GLASS}, {"glowjar", blockItem(B_GLOW_JAR)}, {"whaleoil", IT_WHALE_OIL}, {"daub", cubeItem(B_DAUB)},
        {"door", IT_DOOR}, {"trap", IT_TRAPDOOR}, {"ladder", IT_LADDER}, {"chest", IT_CHEST}, {"basket", IT_BASKET}, {"jar", IT_JAR},
        {"pane", IT_PANE}, {"lantern", IT_LANTERN}, {"woodplanks", G_PLANKS}, {"dressed", G_DRESSED},
        {"smelter", blockItem(B_SMELTER)}, {"anvil", blockItem(B_ANVIL)}, {"charcoal", IT_CHARCOAL}, {"cu", IT_COPPER_INGOT},
        {"sn", IT_TIN_INGOT}, {"bz", IT_BRONZE_INGOT}, {"bloom", IT_IRON_BLOOM}, {"fe", IT_IRON_INGOT}, {"pb", IT_LEAD_INGOT},
        {"ag", IT_SILVER_INGOT}, {"au", IT_GOLD_INGOT}, {"lime", G_LIMESTONE}, {"dolo", dropOf(B_DOLOSTONE)},
        {"graphite", dropOf(B_GRAPHITE)}, {"kaolin", dropOf(B_KAOLIN)}, {"mica", dropOf(B_MICA)}, {"quartz", dropOf(B_QUARTZ)},
        {"feldspar", dropOf(B_FELDSPAR)}, {"garnet", dropOf(B_GARNET)}, {"salt", G_SALT}, {"borax", dropOf(B_BORAX)},
        {"phos", dropOf(B_PHOSPHORITE)}, {"fluor", dropOf(B_FLUORITE)}, {"sulfur", dropOf(B_SULFUR)}, {"gypsum", dropOf(B_GYPSUM)},
        {"trona", dropOf(B_TRONA)}, {"potash", dropOf(B_POTASH)}, {"bauxite", dropOf(B_BAUXITE)}, {"nickel", dropOf(B_PENTLANDITE)},
        {"tung", dropOf(B_SCHEELITE)}, {"chrome", dropOf(B_CHROMITE)}, {"mang", dropOf(B_MANGANESE)}, {"moly", dropOf(B_MOLYBDENITE)},
        {"magnesite", dropOf(B_MAGNESITE)}, {"lith", dropOf(B_SPODUMENE)}, {"ree", dropOf(B_BASTNASITE)}, {"niob", dropOf(B_PYROCHLORE)},
        {"titan", dropOf(B_ILMENITE_SAND)}, {"uran", dropOf(B_URANINITE)}, {"diamond", dropOf(B_KIMBERLITE)}, {"gemstone", G_GEM},
        {"zincore", dropOf(B_SPHALERITE)}, {"merc", dropOf(B_CINNABAR)}, {"antim", dropOf(B_STIBNITE)}, {"cobalt", dropOf(B_COBALTITE)},
        {"plat", dropOf(B_PLATINUM)}, {"bism", dropOf(B_BISMUTH)}, {"oil", dropOf(B_OIL_SAND)}, {"gas", dropOf(B_GAS_ROCK)},
        {"hotrock", dropOf(B_HOT_ROCK)}, {"obsidian", dropOf(B_OBSIDIAN)}, {"pumice", dropOf(B_PUMICE)}, {"tuff", dropOf(B_TUFF)},
        {"peat", dropOf(B_PEAT)}, {"amber", dropOf(B_AMBER)}, {"meteor", dropOf(B_METEORITE)}, {"flax", blockItem(B_FLAX)},
        {"oilseed", blockItem(B_SUNFLOWER)}, {"sapl", G_SAPLING}, {"flowers", G_FLOWER}, {"rubbertree", dropOf(B_RUBBER_LOG)},
        {"brewp", blockItem(B_HOPS)}, {"beenest", dropOf(B_BEE_NEST)}, {"nest", dropOf(B_BIRD_NEST)},
        // (B2: the weapons and armour the survival thread built, v85)
        {"fspear", IT_FLINT_SPEAR}, {"mspear", IT_BRONZE_SPEAR}, {"sword", IT_IRON_SWORD}, {"bow", IT_BOW}, {"arrow", IT_ARROW},
        {"hidearm", armorItem(0, 1)}, {"furarm", armorItem(1, 1)}, {"shellarm", armorItem(2, 1)}, {"metalarm", armorItem(4, 1)},
        // (the farming thread's field tools, which the tree lists under metal goods)
        {"compost", IT_COMPOST}, {"habitat", IT_HABITAT}, {"fillmap", IT_MAP}, {"scarecrow", IT_SCARECROW}, {"bucket", IT_BUCKET}, {"shears", IT_SHEARS}, {"sickle", IT_SICKLE}, {"saw", IT_SAW}, {"chisel", IT_CHISEL},
        {"gravel", IT_GRAVEL}, {"watch", IT_WATCH}, {"thermometer", IT_THERMOMETER}, {"needle", IT_COMPASS}, {"compass2", IT_COMPASS},  // (B4: built items the tree lists as planned)
    };
    for (auto& a : L) if (a.id != -1) s_tree[a.t] = a.id;
    for (int g = 0; g < (int)(sizeof(GROUP_NAME) / sizeof(*GROUP_NAME)); g++) s_tree[std::string("#") + GROUP_NAME[g]] = G_LOG + g;
    s_tree["#dressed"] = G_DRESSED;
}

static int resolve(const CRef& r) {
    if (!r.tree) return r.id == ANY_LOG ? G_LOG : r.id;
    auto it = s_tree.find(r.tree);
    if (it != s_tree.end()) return it->second;
    it = s_tree.find(std::string("#") + r.tree);  // (no item has the tree id, but items carry it as a tag: any of them, e.g. "dyes")
    if (r.tree[0] != '#' && it != s_tree.end()) return it->second;
    if (r.tree[0] == '#') {  // a tag no item declares (yet)
        return -1;
    }
    return -1;
}
int contentResolve(const CRef& r) { contentInit(); return resolve(r); }
static std::string refText(const CRef& r) { return r.tree ? std::string(r.tree) : std::to_string(r.id); }

static uint16_t shapeOf(const CBlock& b) {
    if (b.form == CF_CUBE) return SH_CUBE;
    if (b.form == CF_CROSS) return SH_CROSS;
    return b.solid && b.form != CF_CARPET ? SH_PART : SH_PART_OPEN;
}

// The balance pass (balance.h): a later stage's station or machine is a bigger build, and its processes take longer.
// Worked out from the tables' own numbers, so it can be applied again when the difficulty changes.
static bool bulkMaterial(int id);
static void applyBalance() {
    for (auto& q : s_recipes) {
        int st = balanceStage(q.out);
        for (int k = 0; k < 6; k++) {
            if (q.inN[k] <= 0) continue;
            q.inN[k] = q.src->in[k].n;
            if (st >= 0 && bulkMaterial(q.in[k])) q.inN[k] = balanceScaleIn(st, q.inN[k], q.in[k] >= 0 ? stackMax(q.in[k]) : 64);
        }
    }
    for (auto& q : s_procs) {
        int st = balanceStage(q.at);
        q.secs = std::max(0.5f, q.src->secs) * (st >= 0 ? balanceTimeMul(st) : 1.0f);
    }
}
void contentRebalance() { if (!s_dirty) applyBalance(); }  // (balance.cpp: the difficulty changed)

// A recipe input the balance pass grows: a bulk material (built-in materials, and content materials that come out of
// a process or from the land: ingots, steel, glass, brick, cement). Assembled parts (bellows, racks, chips), stations,
// machines, tools and clothing keep their counts, so a bigger machine takes more stuff, not more machines.
static bool bulkMaterial(int id) {
    if (id < 0) return id < -10 || id == ANY_LOG;  // a group (any log, any rock ...)
    if (balanceStage(id) >= 0) return false;
    if (!isContentItem(id)) {
        BlockId b = itemBlock(id);
        return !(b != B_AIR && isStation(b)) && toolKind(id) == TOOL_NONE;
    }
    const CItem* c = s_item[id - CONTENT_ITEM0];
    if (!c || (c->kind != CK_MATERIAL && c->kind != CK_FUEL)) return false;
    // (v132) assembled parts that also come out of a process (the Seed makes seed kits) stay as written: a seed kit
    // is four controllers and two battery packs, not ore
    static const char* PARTS[] = {"seedkit", "scwire", "tinplate", "abrasive", "indu", "actcarbon", "chlorine", "ironware"};
    for (const char* p : PARTS) if (resolve(CRef(p)) == id) return false;
    static std::vector<uint8_t> made;  // 1: made by a recipe, 2: by a process
    if (made.empty()) {
        made.assign(CONTENT_ITEM_END - CONTENT_ITEM0, 0);
        for (auto& r : s_recipes) if (isContentItem(r.out)) made[r.out - CONTENT_ITEM0] |= 1;
        for (auto& r : s_procs) if (isContentItem(r.out)) made[r.out - CONTENT_ITEM0] |= 2;
    }
    uint8_t m = made[id - CONTENT_ITEM0];
    return m == 0 || (m & 2);
}

// v128: the hand list kept short. Things you set down in the world (stations, beds, earthworks, decorations) are
// made at the workbench, not in the hand; dyes, mordants and abrasives are ground in the mortar and pestle. The
// few placeables a newcomer needs before a bench (a pouch, a basket, a windbreak, a snare, a drying frame, a
// charcoal clamp, small lights) and plain conversions of one material into another ("Clay from silt") stay by hand.
static bool startsWith(const char* s, const char* p) { return s && strncmp(s, p, strlen(p)) == 0; }
static void relocateHandRecipes() {
    static const char* KEEP[] = {"Belt pouch", "Pack frame", "Travois", "Wicker basket", "Brush windbreak", "Snare", "Drying frame",
                                 "Rushlights", "Tallow candles", "Moulded candles", "Signal fire", "Hide tent walls", "Charcoal clamp",
                                 "Kite", "Rubber balls", "Latex tap", "Crack a geode", "Fill ", "Glow jar", "Woven reed mat"};
    int mortar = -1;
    for (auto& c : chunks())
        for (int i = 0; i < c.nStations; i++)
            if (c.stations[i].type == ST_MAKE && c.stations[i].name && !strcmp(c.stations[i].name, "Mortar and pestle")) mortar = resolve(c.stations[i].item);
    for (auto& q : s_recipes) {
        if (q.at != AT_HAND) continue;
        const char* nm = q.src->name;
        if (mortar >= 0 && q.out != mortar && (strstr(nm, " dye") || startsWith(nm, "Dye (") || strstr(nm, "mordant") || startsWith(nm, "Abrasive"))) { q.at = mortar; continue; }
        const CItem* ci = isContentItem(q.out) ? s_item[q.out - CONTENT_ITEM0] : nullptr;
        bool place = ci ? (ci->kind == CK_PLACE || ci->block >= 0) : itemBlockId(q.out) != 0;
        if (!place || strstr(nm, " from ")) continue;
        bool keep = false;
        for (const char* k : KEEP) if (startsWith(nm, k)) keep = true;
        if (!keep) q.at = AT_BENCH;
    }
}

void contentInit() {
    if (!s_dirty) return;
    s_dirty = false;
    s_tree.clear(); s_tags.clear(); s_unresolved.clear(); s_recipes.clear(); s_procs.clear(); s_count = 0;
    for (auto& p : s_item) p = nullptr;
    for (auto& p : s_block) p = nullptr;
    for (auto& p : s_station) p = nullptr;
    builtAliases();
    auto warn = [](const std::string& s) { s_unresolved.push_back(s); };
    // items
    for (auto& c : chunks())
        for (int i = 0; i < c.nItems; i++) {
            const CItem& it = c.items[i];
            if (!isContentItem(it.id)) { warn(std::string(c.name) + ": item id out of range: " + it.name); continue; }
            if (s_item[it.id - CONTENT_ITEM0]) { warn(std::string(c.name) + ": duplicate item id " + std::to_string(it.id)); continue; }
            s_item[it.id - CONTENT_ITEM0] = &it;
            s_count++;
            if (it.tree && it.tree[0] && !s_tree.count(it.tree)) s_tree[it.tree] = it.id;
            // tags
            std::string t = it.tags ? it.tags : "";
            size_t p = 0;
            while (p < t.size()) {
                size_t e = t.find(' ', p);
                if (e == std::string::npos) e = t.size();
                std::string tag = t.substr(p, e - p);
                if (!tag.empty() && !s_tree.count("#" + tag)) { s_tags.push_back(tag); s_tree["#" + tag] = G_TAG0 - ((int)s_tags.size() - 1); }
                p = e + 1;
            }
        }
    // blocks
    for (int b = CBLOCK0; b < CBLOCK_END; b++) { CONTENT_EMIT[b - CBLOCK0] = 0; CONTENT_STATION[b - CBLOCK0] = 0; }
    for (auto& c : chunks())
        for (int i = 0; i < c.nBlocks; i++) {
            const CBlock& d = c.blocks[i];
            if (!isContentBlock(d.id)) { warn(std::string(c.name) + ": block id out of range: " + d.name); continue; }
            if (s_block[d.id - CBLOCK0]) { warn(std::string(c.name) + ": duplicate block id " + std::to_string(d.id)); continue; }
            s_block[d.id - CBLOCK0] = &d;
            uint16_t top = (uint16_t)contentTile(d.top), side = (uint16_t)contentTile(d.side);
            BLOCKS[d.id] = BlockDef{d.name, (Shape)shapeOf(d), top, side, top, d.hardness, d.tool, TOOL_NONE, d.item, 1, d.flammable};
            CONTENT_EMIT[d.id - CBLOCK0] = d.emit;
            CONTENT_STATION[d.id - CBLOCK0] = d.use != CU_NONE;
        }
    // stations
    for (auto& c : chunks())
        for (int i = 0; i < c.nStations; i++) {
            const CStation& st = c.stations[i];
            int item = resolve(st.item);
            const CItem* ci = isContentItem(item) ? s_item[item - CONTENT_ITEM0] : nullptr;
            if (!ci || ci->block < CBLOCK0 || ci->block >= CBLOCK_END || !s_block[ci->block - CBLOCK0]) { warn(std::string(c.name) + ": station without a content block: " + st.name); continue; }
            s_station[ci->block - CBLOCK0] = &st;
            CONTENT_STATION[ci->block - CBLOCK0] = 1;
        }
    // recipes
    for (auto& c : chunks())
        for (int i = 0; i < c.nRecipes; i++) {
            const CRecipe& r = c.recipes[i];
            CRecipeR q{};
            q.src = &r;
            bool ok = true;
            std::string why;
            q.out = resolve(r.out); q.outN = r.outN;
            if (q.out < 0 || !validItem(q.out)) { ok = false; why = refText(r.out); }
            q.at = r.at.tree ? resolve(r.at) : r.at.id;
            if (r.at.tree && q.at < 0) { ok = false; why = refText(r.at); }
            q.tool = r.tool; q.tier = r.tier;
            q.toolItem = r.toolItem.tree || r.toolItem.id >= 0 ? resolve(r.toolItem) : -1;
            if ((r.toolItem.tree || r.toolItem.id >= 0) && q.toolItem == -1) { ok = false; why = refText(r.toolItem); }
            for (int k = 0; k < 6; k++) {
                q.in[k] = -1; q.inN[k] = 0;
                if (r.in[k].n <= 0) continue;
                q.in[k] = resolve(r.in[k].item); q.inN[k] = r.in[k].n;
                if (q.in[k] == -1) { ok = false; why = refText(r.in[k].item); }
            }
            if (ok) s_recipes.push_back(q);
            else warn(std::string(c.name) + ": recipe '" + r.name + "' waits for " + why);
        }
    for (auto& c : chunks())
        for (int i = 0; i < c.nProcs; i++) {
            const CProc& r = c.procs[i];
            CProcR q{};
            q.src = &r;
            bool ok = true;
            std::string why;
            q.at = r.at.tree ? resolve(r.at) : r.at.id;
            if (q.at == -1) { ok = false; why = refText(r.at); }
            for (int k = 0; k < 2; k++) {
                q.in[k] = -1; q.inN[k] = 0;
                if (r.in[k].n <= 0) continue;
                q.in[k] = resolve(r.in[k].item); q.inN[k] = r.in[k].n;
                if (q.in[k] == -1) { ok = false; why = refText(r.in[k].item); }
            }
            q.out = resolve(r.out); q.outN = r.outN;
            if (q.out < 0) { ok = false; why = refText(r.out); }
            q.out2 = r.out2N > 0 ? resolve(r.out2) : -1; q.out2N = r.out2N;
            if (r.out2N > 0 && q.out2 < 0) { ok = false; why = refText(r.out2); }
            q.secs = std::max(0.5f, r.secs); q.heat = r.heat;
            if (ok) s_procs.push_back(q);
            else warn(std::string(c.name) + ": process '" + (r.name ? r.name : "?") + "' waits for " + why);
        }
    relocateHandRecipes();
    applyBalance();
}

const CItem* contentItem(int id) { contentInit(); return isContentItem(id) ? s_item[id - CONTENT_ITEM0] : nullptr; }
const CBlock* contentBlockDef(int b) { contentInit(); return isContentBlock(b) ? s_block[b - CBLOCK0] : nullptr; }
const CStation* contentStationAt(int b) { contentInit(); return isContentBlock(b) ? s_station[b - CBLOCK0] : nullptr; }
int contentStationItem(const CStation& s) { return resolve(s.item); }
const std::vector<std::string>& contentUnresolved() { contentInit(); return s_unresolved; }
int contentCount() { contentInit(); return s_count; }
bool contentValid(int id) { return contentItem(id) != nullptr; }
const char* contentName(int id) { const CItem* c = contentItem(id); return c ? c->name : "?"; }
int contentStack(int id) { const CItem* c = contentItem(id); return c ? std::max(1, std::min(64, c->stackN)) : 64; }
BlockId contentItemBlock(int id) { const CItem* c = contentItem(id); return c && c->block >= 0 && contentBlockDef(c->block) ? (BlockId)c->block : B_AIR; }
int contentToolKind(int id) { const CItem* c = contentItem(id); return c ? c->toolKind : TOOL_NONE; }
int contentToolTier(int id) { const CItem* c = contentItem(id); return c ? c->tier : 0; }
int contentToolLife(int id) { const CItem* c = contentItem(id); return c && c->kind == CK_TOOL ? c->life : 0; }
const surv::Food* contentFood(int id) {
    const CItem* c = contentItem(id);
    return c && (c->kind == CK_FOOD || c->kind == CK_DRINK || c->kind == CK_MEDICINE) ? &c->food : nullptr;
}
int contentLeftover(int id) { const CItem* c = contentItem(id); return c ? c->leftover : -1; }
int contentCures(int id) { const CItem* c = contentItem(id); return c ? c->cures : -1; }
int contentWearPart(int id) { const CItem* c = contentItem(id); return c && c->kind == CK_WEAR ? c->wearPart : -1; }
float contentWearCut(int id) { const CItem* c = contentItem(id); return c && c->kind == CK_WEAR ? c->cut : 0; }
float contentWearWarmth(int id) { const CItem* c = contentItem(id); return c && c->kind == CK_WEAR ? c->warmth : 0; }

float contentFuelSecs(int item, int* heat) {
    int h = 0; float t = 0;
    if (const CItem* c = contentItem(item)) { t = c->burn; h = c->heat; }
    else if (item == IT_CHARCOAL) { t = 60; h = 2; }
    else if (item == B_COAL_ORE || item == blockItem(B_ANTHRACITE)) { t = 90; h = 2; }
    else if (item == blockItem(B_LIGNITE)) { t = 50; h = 2; }
    else if (item == IT_PLANKS || (isBuildItem(item) && buildItemBlock(item) >= B_PLANKS0 && buildItemBlock(item) < B_PLANKS0 + BUILD_WOODS)) { t = 15; h = 1; }
    else if (item == IT_STICK) { t = 6; h = 1; }
    else if (item == IT_FAT || item == IT_BLUBBER || item == IT_WHALE_OIL || item == IT_FISH_OIL) { t = 20; h = 1; }
    else if (item == dropOf(B_PEAT) && item >= 0) { t = 40; h = 1; }
    else if (itemBlockId(item) && isLog((BlockId)itemBlockId(item))) { t = 40; h = 1; }
    if (heat) *heat = t > 0 ? h : 0;
    return t;
}

// ---------------- groups and counting ----------------
bool contentInGroup(int g, int item) {
    if (g >= 0) return g == item;
    if (item < 0) return false;
    if (g >= G_LOG && g < G_LOG + (int)(sizeof(GROUP_NAME) / sizeof(*GROUP_NAME)) && isContentItem(item)) {  // a content item joins a built-in group by its tag ("log", "salt" ...)
        const CItem* c = contentItem(item);
        int k = g - G_LOG;  // (the built-in groups count up from G_LOG)
        if (!c || !c->tags || k >= (int)(sizeof(GROUP_NAME) / sizeof(*GROUP_NAME))) return false;
        std::string tags = std::string(" ") + c->tags + " ", want = std::string(" ") + GROUP_NAME[k] + " ";
        return tags.find(want) != std::string::npos;
    }
    int b = itemBlockId(item);
    BlockId bb = (BlockId)b;
    switch (g) {
    case G_LOG: return b && isLog(bb);
    case G_PLANKS: return item == IT_PLANKS || (isBuildItem(item) && buildItemBlock(item) >= B_PLANKS0 && buildItemBlock(item) < B_PLANKS0 + BUILD_WOODS);
    case G_ROCK: return item == IT_COBBLE || (b && isHostRock(bb));
    case G_GEM: return b && ((b >= B_GEMS_FIRST && b <= B_GEMS_LAST && b != B_GEM_GRAVEL) || b == B_AMETHYST);
    case G_FLOWER: return b && isFlowerPlant(bb);
    case G_SAPLING: return b && isSaplingBlock(bb);
    case G_ORE: return b && isDeposit(bb);
    case G_DRESSED: return isBuildItem(item) && buildItemBlock(item) >= CUBE0 && buildItemBlock(item) < CUBE0 + 3 * BUILD_STONES;
    case G_LIMESTONE: return b == B_LIMESTONE || b == B_CHALK || b == B_MARL || b == B_SHELLS || b == B_COQUINA || b == B_CALCITE || b == B_TRAVERTINE
        || b == B_DRIPSTONE || b == B_STALACTITE || b == B_CORAL_RED || b == B_CORAL_YELLOW || b == B_BRANCH_CORAL || b == B_BRAIN_CORAL || b == B_TABLE_CORAL;
    case G_SALT: return b == B_HALITE || b == B_SALT;
    case G_GRAIN: return b == B_WILD_WHEAT || b == B_WILD_BARLEY || b == B_WILD_RICE || b == B_WILD_MAIZE;
    case G_MUSHROOM: return b == B_BUTTON_MUSHROOM || b == B_FIELD_MUSHROOM || b == B_MOREL || b == B_CHANTERELLE || b == B_PORCINI || b == B_OYSTER_MUSHROOM || b == B_INKCAP || b == B_PUFFBALL;
    default: break;
    }
    if (g <= G_TAG0 && G_TAG0 - g < (int)s_tags.size()) {
        const CItem* c = contentItem(item);
        if (!c || !c->tags) return false;
        const std::string& tag = s_tags[G_TAG0 - g];
        const char* t = c->tags;
        size_t n = tag.size();
        for (const char* p = strstr(t, tag.c_str()); p; p = strstr(p + 1, tag.c_str()))
            if ((p == t || p[-1] == ' ') && (p[n] == 0 || p[n] == ' ')) return true;
    }
    return false;
}
int contentHave(Pack& p, int ref) {
    if (ref >= 0) return p.count(ref);
    int n = 0;
    for (auto& s : p.s) if (s.item >= 0 && contentInGroup(ref, s.item)) n += s.count;
    return n;
}
bool contentTake(Pack& p, int ref, int n) {
    if (contentHave(p, ref) < n) return false;
    if (ref >= 0) return p.remove(ref, n);
    for (auto& s : p.s) {
        if (n <= 0) break;
        if (s.item < 0 || !contentInGroup(ref, s.item)) continue;
        int k = std::min(n, (int)s.count);
        n -= k;
        s.count = (int16_t)(s.count - k);
        if (s.count <= 0) s = Slot{};
    }
    return n == 0;
}
std::string contentRefName(int ref) {
    if (ref >= 0) return TR(itemName(ref));  // (for showing: translated)
    if (ref >= G_LOG && ref < G_LOG + (int)(sizeof(GROUP_NAME) / sizeof(*GROUP_NAME))) return TRF("any %s", TR(GROUP_NAME[ref - G_LOG]));
    if (ref <= G_TAG0 && G_TAG0 - ref < (int)s_tags.size()) return TRF("any %s", TR(s_tags[G_TAG0 - ref].c_str()));
    return "?";
}

// ---------------- recipes ----------------
const std::vector<CRecipeR>& contentRecipes() { contentInit(); return s_recipes; }
void contentRecipesAt(int at, std::vector<int>& out) {
    contentInit();
    for (size_t i = 0; i < s_recipes.size(); i++) if (s_recipes[i].at == at) out.push_back((int)i);
}
static bool hasToolTier(Pack& p, int kind, int tier) {
    for (auto& s : p.s) if (s.item >= 0 && toolKind(s.item) == kind && toolTier(s.item) >= tier) return true;
    return false;
}
static const char* toolNeedText(int kind) {
    return TR(kind == TOOL_AXE ? "Needs an axe" : kind == TOOL_KNIFE ? "Needs a knife" : kind == TOOL_HAMMER ? "Needs a hammer" : kind == TOOL_DIGGER ? "Needs a digging tool" : "Needs a tool");
}
const char* contentCraftBlocked(Pack& p, int i) {
    contentInit();
    if (i < 0 || i >= (int)s_recipes.size()) return "Unknown recipe";
    const CRecipeR& r = s_recipes[i];
    if (r.tool != TOOL_NONE && !hasToolTier(p, r.tool, r.tier)) {
        static std::string s;
        s = toolNeedText(r.tool);
        if (r.tier > 1) s += TRF(" (%s or better)", TR(tierName(r.tier)));
        return s.c_str();
    }
    if (r.toolItem != -1 && contentHave(p, r.toolItem) <= 0) {
        static std::string s;
        s = TRF("Needs %s", contentRefName(r.toolItem).c_str());
        return s.c_str();
    }
    Pack t = p;
    for (int k = 0; k < 6; k++)
        if (r.inN[k] > 0 && !contentTake(t, r.in[k], r.inN[k])) return "Missing materials";
    if (t.room(r.out) < r.outN) return "No room in your pack";
    return nullptr;
}
bool contentCraft(Pack& p, int i, std::string& msg) {
    if (const char* why = contentCraftBlocked(p, i)) { msg = why; return false; }
    const CRecipeR& r = s_recipes[i];
    for (int k = 0; k < 6; k++) if (r.inN[k] > 0) contentTake(p, r.in[k], r.inN[k]);
    p.add(r.out, r.outN);
    msg = r.outN > 1 ? TRF("Made %d %s.", r.outN, TR(r.src->name)) : TRF("Made %s.", TR(r.src->name));
    return true;
}
std::string contentInputsText(int i) {
    const CRecipeR& r = s_recipes[i];
    std::string s;
    for (int k = 0; k < 6; k++) {
        if (r.inN[k] <= 0) continue;
        if (!s.empty()) s += ", ";
        s += std::to_string(r.inN[k]) + " " + contentRefName(r.in[k]);
    }
    if (r.tool) s += TR(r.tool == TOOL_AXE ? "  (axe)" : r.tool == TOOL_KNIFE ? "  (knife)" : r.tool == TOOL_HAMMER ? "  (hammer)" : "  (digger)");
    if (r.toolItem != -1) s += "  (" + contentRefName(r.toolItem) + ")";
    return s;
}

// ---------------- processes ----------------
static bool runsAt(const CStation& st, int at);
const std::vector<CProcR>& contentProcs() { contentInit(); return s_procs; }
int contentCampfireOut(int item, float* secs) {
    contentInit();
    for (auto& r : s_procs)
        if (r.at == AT_CAMPFIRE && contentInGroup(r.in[0], item)) { if (secs) *secs = r.secs; return r.out; }
    return -1;
}
int contentSmeltOut(int item, bool* needHot) {
    contentInit();
    for (auto& r : s_procs)
        if (r.at == AT_SMELTER && contentInGroup(r.in[0], item)) { if (needHot) *needHot = r.heat >= 2; return r.out; }
    return -1;
}
bool contentProcInput(int st, int item) {
    contentInit();
    const CItem* c = contentItem(st);
    const CStation* sd = c ? contentStationAt(c->block) : nullptr;
    for (auto& r : s_procs)
        if ((sd ? runsAt(*sd, r.at) : r.at == st) && r.inN[0] > 0 && (contentInGroup(r.in[0], item) || (r.inN[1] > 0 && contentInGroup(r.in[1], item)))) return true;
    return false;
}
// ---------------- drops, tags, warmth ----------------
bool contentDrops(BlockId b, int held, float (*rnd)(), std::vector<std::pair<int, int>>& out) {
    contentInit();
    bool replace = false;
    for (auto& t : dropTables())
        for (int i = 0; i < t.n; i++) {
            const CDrop& d = t.drops[i];
            int last = d.last > 0 ? d.last : d.first;
            if (b < d.first || b > last) continue;
            if (d.tool != TOOL_NONE && toolKind(held) != d.tool) continue;
            if (d.held.tree || d.held.id >= 0) { int h = resolve(d.held); if (h == -1 || !contentInGroup(h, held)) continue; }
            int item = resolve(d.item);
            if (item < 0 || !validItem(item)) continue;
            if (rnd() >= d.chance) continue;
            out.push_back({item, std::max(1, d.n)});
            if (d.replace) replace = true;
        }
    return replace;
}
bool contentHasTag(int item, const char* tag) {
    contentInit();
    auto it = s_tree.find(std::string("#") + tag);
    return it != s_tree.end() && it->second <= G_TAG0 && contentInGroup(it->second, item);
}
int contentBlockWarmth(BlockId b) { const CBlock* d = contentBlockDef(b); return d ? d->warmth : 0; }
static bool fits(const Slot& o, int item, int n) { return n <= 0 || o.item < 0 || (o.item == item && o.count + n <= stackMax(item)); }
static bool slotHas(const Slot& s, int ref, int n) { return n <= 0 || (s.item >= 0 && contentInGroup(ref, s.item) && s.count >= n); }
// Which input slot feeds each of the recipe's inputs: returns false if it doesn't match.
static bool match(const CProcR& r, const CProcState& s, int nIn, int& a, int& b) {
    if (r.inN[0] <= 0) { a = b = -1; return true; }  // (made from nothing over time)
    for (int x = 0; x < nIn; x++) {
        if (!slotHas(s.in[x], r.in[0], r.inN[0])) continue;
        if (r.inN[1] <= 0) { a = x; b = -1; return true; }
        for (int y = 0; y < nIn; y++)
            if (y != x && slotHas(s.in[y], r.in[1], r.inN[1])) { a = x; b = y; return true; }
    }
    return false;
}
static bool runsAt(const CStation& st, int at) { return at >= 0 && (at == resolve(st.item) || ((st.also.tree || st.also.id >= 0) && at == resolve(st.also))); }
int contentProcJob(const CStation& st, const CProcState& s) {
    // Recipes with inputs first (a well's water waits while something is worked). Of those the inputs fit, the most
    // particular runs: two inputs before one, then the most of them (v116: before, the first listed always won, so
    // clay and sand in a kiln made bricks, never a mould, and three planks on the lathe made bowls, never a chair).
    int best = -1, bestScore = -1;
    for (size_t i = 0; i < s_procs.size(); i++) {
        const CProcR& r = s_procs[i];
        if (r.inN[0] <= 0) continue;
        int a, b;
        if (!runsAt(st, r.at) || !match(r, s, std::max(1, std::min(2, (int)st.inputs)), a, b)) continue;
        int score = (r.inN[1] > 0 ? 1000 : 0) + r.inN[0] + std::max(0, r.inN[1]);
        if (score > bestScore) { best = (int)i; bestScore = score; }
    }
    if (best >= 0) return best;
    for (size_t i = 0; i < s_procs.size(); i++) {
        const CProcR& r = s_procs[i];
        int a, b;
        if (r.inN[0] <= 0 && runsAt(st, r.at) && match(r, s, 1, a, b)) return (int)i;
    }
    return -1;
}
bool contentStationRuns(const CStation& st, int at) { return runsAt(st, at); }
const char* contentProcTick(const CStation& st, CProcState& s, float dt, bool ok) {
    contentInit();
    int j = contentProcJob(st, s);
    if (j != s.job) {  // (a station just loaded keeps its progress: its job wasn't saved, -2, and is the one its inputs pick)
        if (s.job != -2 || j < 0) s.prog = 0;
        s.job = (int16_t)j;
    }
    if (st.heater && st.fuel && (j < 0 || !ok)) {  // a hearth: it burns whatever it has
        if (s.burn <= 0 && s.fuel.item >= 0) {
            int h = 0;
            float secs = contentFuelSecs(s.fuel.item, &h);
            if (secs > 0) { s.burn = s.burnMax = secs; s.heat = (uint8_t)h; if (--s.fuel.count <= 0) s.fuel = Slot{}; }
        }
        if (s.burn > 0) { s.burn = std::max(0.0f, s.burn - dt); return j < 0 ? "Burning" : st.needText && st.needText[0] ? st.needText : "It can't work here"; }
        return "Needs fuel";
    }
    if (j < 0) return "Put in something to work";
    const CProcR& r = s_procs[j];
    if (!ok) return st.needText && st.needText[0] ? st.needText : "It can't work here";
    if (!fits(s.out[0], r.out, r.outN) || (r.out2N > 0 && !fits(s.out[1], r.out2, r.out2N))) return "Take out what it made";
    if (st.fuel) {
        if (s.burn <= 0) {
            int h = 0;
            float secs = s.fuel.item >= 0 ? contentFuelSecs(s.fuel.item, &h) : 0;
            if (secs <= 0) return "Needs fuel";
            if (h + st.heatBonus < r.heat) return "Not hot enough: needs a hotter fuel";
            s.burn = s.burnMax = secs; s.heat = (uint8_t)h;
            if (--s.fuel.count <= 0) s.fuel = Slot{};
        }
        if (s.heat + st.heatBonus < r.heat) { s.burn = std::max(0.0f, s.burn - dt); return "Not hot enough: needs a hotter fuel"; }
        s.burn -= dt;
    } else if (st.heatBonus < r.heat) {
        return "Not hot enough here";
    }
    s.prog += dt / r.secs;
    if (s.prog < 1) return nullptr;
    s.prog = 0;
    int a, b;
    if (!match(r, s, std::max(1, std::min(2, (int)st.inputs)), a, b)) return nullptr;
    auto take = [&](Slot& sl, int n) { sl.count = (int16_t)(sl.count - n); if (sl.count <= 0) sl = Slot{}; };
    if (a >= 0) take(s.in[a], r.inN[0]);
    if (b >= 0) take(s.in[b], r.inN[1]);
    s.out[0] = Slot{(int16_t)r.out, (int16_t)(s.out[0].item < 0 ? r.outN : s.out[0].count + r.outN)};
    if (r.out2N > 0) s.out[1] = Slot{(int16_t)r.out2, (int16_t)(s.out[1].item < 0 ? r.out2N : s.out[1].count + r.out2N)};
    return nullptr;
}
void contentProcSlots(CProcState& s, std::vector<Slot>& out) {
    for (auto& x : s.in) if (x.item >= 0) out.push_back(x);
    for (auto& x : s.out) if (x.item >= 0) out.push_back(x);
    if (s.fuel.item >= 0) out.push_back(s.fuel);
}

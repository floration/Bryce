#pragma once
// The block world: Y -3071..+1024 inclusive (4096 layers), Y 0 is the top ocean water block. Columns of 16x16
// hold up to 128 sections of 32 layers each, created only where something is looked at; a section that is all one
// block (sky, deep rock) stores just that block. Generation is deterministic from the seed and only edited
// sections are saved. No GPU here: mesh.cpp meshes it, and tests use it headless.
#include "blocks.h"
#include "bmath.h"
#include "genknobs.h"
#include "biomes.h"
#include <cstdio>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

constexpr int CS = 16;              // column width (x and z)
constexpr int SH = 32;              // section height
constexpr int YMIN = -3071, YMAX = 1024;
constexpr int YBIAS = 3071;         // Y + YBIAS = 0..4095
constexpr int NSEC = 128;           // sections per column
constexpr int YFLOOR = -3064;       // Y -3071..-3064 are unmineable basal rock (bedrock)
constexpr int SEA = 0;              // ocean surface
// The world is a square 2,000,000 blocks across: X and Z from -1,000,000 to 999,999. Beyond it there is nothing
// (empty chunks, no distant terrain) and an invisible wall stops the player at the edge. The edge falls on chunk
// borders (1,000,000 = 62,500 chunks of 16).
constexpr int WORLD_R = 1000000;
constexpr int WORLD_CR = WORLD_R / CS;  // in chunks: -62,500 .. 62,499
inline bool inWorld(int x, int z) { return x >= -WORLD_R && x < WORLD_R && z >= -WORLD_R && z < WORLD_R; }
inline bool chunkInWorld(int cx, int cz) { return cx >= -WORLD_CR && cx < WORLD_CR && cz >= -WORLD_CR && cz < WORLD_CR; }
inline int secOf(int y) { return (y + YBIAS) / SH; }
inline int secY0(int s) { return s * SH - YBIAS; }

inline int64_t colKey(int x, int z) { return ((int64_t)x << 32) ^ (int64_t)(uint32_t)z; }
// One key per block: x and z 24 bits each (signed), biased y 12 bits.
inline int64_t blockKey(int x, int y, int z) { return ((int64_t)(x & 0xFFFFFF) << 36) | ((int64_t)((y + YBIAS) & 0xFFF) << 24) | (int64_t)(z & 0xFFFFFF); }
inline void unpackKey(int64_t k, int& x, int& y, int& z) {
    x = (int)((k >> 36) & 0xFFFFFF); if (x & 0x800000) x -= 0x1000000;
    y = (int)((k >> 24) & 0xFFF) - YBIAS;
    z = (int)(k & 0xFFFFFF); if (z & 0x800000) z -= 0x1000000;
}
inline int fdiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

struct Section {
    std::vector<BlockId> b;   // CS*SH*CS blocks; or empty when uniform or packed
    std::vector<uint8_t> pk;  // packed (16 kinds or fewer, as most deep rock is): 4 bits a block into pal
    BlockId pal[16] = {};
    BlockId uniform = B_AIR;
    bool edited = false;
    bool isUniform() const { return b.empty() && pk.empty(); }
    BlockId get(int x, int ly, int z) const {
        int i = (ly * CS + z) * CS + x;
        if (!b.empty()) return b[i];
        if (!pk.empty()) return pal[(pk[i >> 1] >> ((i & 1) << 2)) & 15];
        return uniform;
    }
    void expand() {
        if (!b.empty()) return;
        b.assign(CS * SH * CS, uniform);
        if (!pk.empty()) {
            for (int i = 0; i < CS * SH * CS; i++) b[i] = pal[(pk[i >> 1] >> ((i & 1) << 2)) & 15];
            std::vector<uint8_t>().swap(pk);
        }
    }
    // after generating: one block all through becomes uniform; 16 kinds or fewer are packed to a quarter the size
    void compact() {
        if (b.empty()) return;
        BlockId P[16]; int np = 0;
        auto find = [&](BlockId v) { for (int j = 0; j < np; j++) if (P[j] == v) return j; return -1; };
        BlockId last = b[0]; int li = -1;
        for (BlockId v : b) {
            if (li >= 0 && v == last) continue;
            int j = find(v);
            if (j < 0) { if (np == 16) return; j = np; P[np++] = v; }  // (too many kinds: keep it as it is)
            last = v; li = j;
        }
        if (np == 1) { uniform = P[0]; std::vector<BlockId>().swap(b); return; }
        for (int j = 0; j < 16; j++) pal[j] = j < np ? P[j] : 0;
        pk.assign(CS * SH * CS / 2, 0);
        li = -1;
        for (int i = 0; i < CS * SH * CS; i++) {
            if (li < 0 || b[i] != last) { last = b[i]; li = find(last); }
            pk[i >> 1] |= (uint8_t)(li << ((i & 1) << 2));
        }
        std::vector<BlockId>().swap(b);
    }
};

struct Chunk {
    int cx = 0, cz = 0;
    std::unique_ptr<Section> sec[NSEC];  // null: not generated yet
    struct Col { int16_t ground, water, lowN; BlockId top, sub; uint8_t soil, clay; BlockId cover, liq = B_WATER; int16_t iceLo = 1, iceHi = 0; BlockId ice = 0; BlockId floatP = 0; };  // floatP: what floats on shallow fresh water here (lily pads, lotus, duckweed; 0 lily pads)  // lowN: lowest ground within 3; ice: a run of ice blocks (sea ice, shelves, bergs, spikes)
    Col col[CS * CS];      // generated ground top, water top (< ground: none), surface blocks and ground cover
    struct Deco { uint8_t lx, lz; BlockId b; uint8_t over; int16_t y; };
    std::vector<Deco> deco;  // trees and anything else laid over the ground, in placement order
    int skyTop[CS * CS];   // highest light-blocking block per column (kept up to date with edits)
    int minGround = 0, maxTop = 0;  // generated range: lowest ground, highest ground/water/tree top
    bool edited = false;
    bool outside = false;        // beyond the world's edge: empty, never generated or edited
    bool meshDirty = true;
    int deepSec = -1000;         // the player's section when the deep caverns around it were meshed
    bool meshDeep = false;       // the mesh includes the caves under the ground (built near the player only)
    int mesh = -1;               // renderer mesh id (owned by mesh.cpp), -1 none: solid faces
    int meshOre = -1;            // ore faces only, for the spectator's ore view
    uint32_t oreQuads = 0;
    int meshCave = -1;           // underground space as blocks, for the spectator's caves view
    uint32_t caveQuads = 0;
    int meshCut = -1;            // plants and other cut-out sprites (drawn with a slower shader)
    void markDirty(int) { meshDirty = true; }  // (per section, should meshing ever go per section)
};

// Terrain generation (gen.cpp).
constexpr int CAVE_DEPTH = 180;  // caves wind through the top this many blocks under the ground
struct Gen {
    uint32_t seed = 1;
    GenKnobs k;        // the shaping numbers (genknobs.h); build\worldgen.ini overrides them live
    uint32_t ver = 0;  // bumped whenever the knobs change, so everything cached by key() refills
    uint32_t key() const { return seed ^ ver * 0x9E3779B1u; }
    int biome(float x, float z, float h) const;    // climate (temperature, moisture, height) -> biome
    // The blocks at a column's surface: top block, the soil under it and how deep that soil goes.
    void surfaceBlocks(int x, int z, int h, int slope, int water, BlockId& top, BlockId& sub, int& soil) const;
    // Ice standing on the ground or the water here (sea ice, shelves, bergs, spikes): its block and run lo..hi, or false.
    bool iceRun(int x, int z, int h, int water, int& lo, int& hi, BlockId& block) const;
    float treeChance(float x, float z, float h, BlockId& leaf) const;  // 0..1 forest cover, and its leaves
    BlockId rockAt(int x, int y, int z) const;     // the bedrock (named rock, in provinces and tilted strata)
    // The nearest river to a point: distance from its centre line, half width, water surface, the centre-line
    // point and the unit direction from it toward the point; d is huge where there is none.
    struct River { float d, hw, level, cx, cz, nx, nz; float strength = 1; float fallH = 0, fallD = 0, damH = 0, damX = 0; };  // damH: a landslide dam's height on this link (fallD then runs past the dam), damX: the lake's extra depth here  // fallH: a waterfall's drop on this link (0 none), fallD: blocks along the river past its lip
    River river(float x, float z) const;
    float rainfall(float x, float z) const;   // yearly rain here 0..1 (climate, windward slopes, forests feeding it)
    float windiness(float x, float z) const;
    // Wildlife habitat 0..1 per animal group: 0 grazers (open grass), 1 forest, 2 wetland, 3 mountain,
    // 4 tropical giants, 5 desert, 6 cold; rich: how many kinds the place can hold (biodiversity).
    enum { WILD_GRAZE, WILD_FOREST, WILD_WET, WILD_MOUNTAIN, WILD_TROPIC, WILD_DESERT, WILD_COLD, WILD_N };
    void habitat(float x, float z, float out[WILD_N], float* rich = nullptr) const;
    // Cave types: every cave (old and new) belongs to a themed region, ~96x64x96 blocks with ragged edges, picked
    // from what lies around it (climate and life above, depth, rock, volcanism, salt). Tubes and geodes are their
    // own features. caveTheme gives the type at a point (whether or not there is a cave there).
    enum CaveTheme : uint8_t {
        CT_PLAIN,
        CT_MOSS, CT_ROOT, CT_VINE, CT_GLOWPLANT, CT_LICHEN,              // vegetated: moss grotto, root, vine/jungle, glow-plant, lichen
        CT_GIANT_MUSH, CT_MYCELIUM, CT_GLOWFUNGUS, CT_SPORE, CT_ROT,     // mushroom: giant forest, mycelium mat, glowing, spore/puffball, rot
        CT_GLACIER, CT_FROST, CT_FROZEN,                                 // ice: glacier (blue ice), icicle/frost, frozen lake/permafrost
        CT_SULFUR, CT_DRIP, CT_SALT, CT_FOSSIL, CT_SHARD, CT_RICH, CT_BARREN,
        CT_NEST, CT_LAIR, CT_BLIGHT,                                     // infested: nest/hive, lair (bones, an alpha), blight
        // the deep underground by layer (1 near .. 5 the floor; see Gen::caveLayer): docs/underground_biomes.md
        CT_AQUIFER, CT_FLOODED_KARST, CT_COAL_GALLERY, CT_CLAY_PIT, CT_BONE_CAVE, CT_TAR_SEEP,
        CT_ROOT_LABYRINTH, CT_BAT_ROOST, CT_FUNGAL_FOREST, CT_GLOWCAP_HOLLOW, CT_MARBLE_HALL, CT_SCHIST_SLOT,
        CT_UNDER_LAKE, CT_UNDER_RIVER, CT_VEIN_GALLERY, CT_SALT_HALL, CT_GAS_POCKET, CT_WARM_SPRING,
        CT_CRYSTAL_DEPTHS, CT_GEODE_FIELD, CT_SELENITE, CT_GNEISS_CANYON, CT_STEAM_VENTS, CT_MAGMA_LIT,
        CT_OBSIDIAN_HALL, CT_DEEP_FUNGAL, CT_PEGMATITE_POCKET, CT_ORE_CAVERN, CT_LAVA_SHORE, CT_BASALT_HALL,
        CT_SERPENTINE, CT_CHROMITE_SEAM, CT_SULFUR_VENT, CT_ABYSS, CT_INFESTED_DEPTHS, CT_DIAMOND_PIPE,
        CT_HOT_ROCK_TUNNEL, CT_BURIED_FOREST, CT_MAGMA_OCEAN, CT_BEDROCK_SHELF, CT_MANTLE_WINDOW, CT_CRYSTAL_CATHEDRAL,
        CT_PRESSURE_CAVE, CT_ANCIENT_VOID, CT_IRON_NICKEL, CT_EMBER_FIELD,
        CT_GLOW_WORM, CT_ICE_RIBBON, CT_HOLLOW_TREE, CT_FALLEN_STAR, CT_RIBCAGE, CT_UPSIDE_DOWN, CT_MIRROR_LAKE,
        CT_CLOCKWORK, CT_RAINBOW_POOL, CT_SILENT, CT_FLOATING_BOULDERS, CT_SINGING_CRYSTAL, CT_BUBBLE, CT_GLASS,
        CT_MUD, CT_OCHRE, CT_WIND, CT_PEARL, CT_RIMSTONE, CT_HELICTITE, CT_GYPSUM_FLOWER, CT_MINERAL_RAINBOW, CT_ECHO,
        // the cave shapes (carved as their own sites: gen.cpp ShapeSite) and the last two linings
        CT_CATHEDRAL, CT_MAZE, CT_SPIRAL, CT_PIT, CT_FISSURE, CT_SEA_CAVE, CT_TALUS, CT_TUBE_NET, CT_BRIDGE, CT_COLLAPSE,
        CT_SKYLIGHT, CT_STEPPED, CT_GUANO, CT_HOT_SPRING,
        CT_GEODE, CT_LAVA_TUBE, CT_WATER_TUBE, CT_OIL_TUBE, CT_GAS_TUBE,
        CT_N
    };
    // Food webs, for the mob system: how much of each feeding level a place can carry 0..1 (producers: plant
    // growth; grazers on grass, browsers on shrubs and trees, pollinators on flowers; predators follow the prey,
    // scavengers the predators; decomposers the fungi and dead wood), and endemism 0..1 (islands and shut-in
    // valleys keep their own kinds): variant names the local form, sizeMul its build (island dwarfs and giants).
    struct FoodWeb { float producers, grazers, browsers, pollinators, predators, scavengers, decomposers, endemism, sizeMul; uint32_t variant; };
    FoodWeb foodWeb(float x, float z) const;
    // A name for the region around a point, from its geology and land (e.g. "Red Basalt Rift", "Glowmoss Karst"),
    // written into buf (64 bytes is plenty); the same for a whole region a couple of kilometres across.
    void regionName(float x, float z, char* buf, int len) const;
    // a region's standout feature (crater, volcano, giant sinkhole, blue hole, neck, gorge, dune sea, highest peak):
    // its name and where it stands. kind 9 crater .. 1 peak, 0 none. Slow: call it rarely (a few hundred height samples).
    struct Landmark { int x, y, z, kind; char name[40]; };
    Landmark landmark(float x, float z) const;
    // The nearest site of a rare kind to (x, z), searching out to maxDist blocks: true and its spot (y: the ground,
    // or the body's middle for the ores) if one is found. For checking placement; slow-ish over long distances.
    enum SiteKind { SITE_HOT_SPRING, SITE_GEYSER, SITE_TAR_PIT, SITE_REACTOR, SITE_KIMBERLITE, SITE_SPODUMENE, SITE_BORAX,
        // rare natural sights, anywhere the ground suits (not biome-locked)
        SITE_DINO, SITE_WHALE, SITE_MAMMOTH, SITE_AMMONITE, SITE_METEORITE, SITE_CRYSTAL, SITE_ARCH, SITE_GIANT_TREE, SITE_LIGHTNING_TREE, SITE_PETRIFIED, SITE_AMBER, SITE_ERRATIC,
        SITE_COUNT };
    static const char* siteName(int kind);
    bool findSite(int kind, float x, float z, float maxDist, int& ox, int& oy, int& oz) const;
    // ---- seasons. The year: yearT 0 midwinter, 0.25 spring, 0.5 midsummer, 0.75 autumn (see yearAt for world time).
    // At a place: the season's name, the temperature on the same scale as the climate's (base + the season's swing;
    // continental interiors swing most, coasts and the tropics least), snow lying, standing water frozen, the
    // deciduous trees' stage, how fast plants grow, the length of daylight and the rain against the year's mean
    // (the tropics have a wet and a dry season instead of a cold one).
    enum { SEASON_WINTER, SEASON_SPRING, SEASON_SUMMER, SEASON_AUTUMN };
    enum { LEAF_GREEN, LEAF_TURNING, LEAF_BARE, LEAF_BUDDING };
    struct Season { int season; float temp, tempBase, swing; bool snow, frozen; int leaf; float growth, daylight, rain; };
    float yearAt(double worldSeconds, float dayLen = 1440.0f) const;
    Season seasonAt(float x, float z, float h, float yearT) const;
    static const char* seasonName(int s);
    // A tree's leaf block in a season: deciduous leaves turn (oak red-brown, birch and aspen gold) and fall; needles,
    // jungle, palm and mushroom caps stay. Returns 0 (no leaves) when bare.
    static BlockId seasonalLeaf(BlockId leaf, int leafStage, uint32_t h);
    // Trees from saplings (phase 8): a sapling's log, leaves and tree shape (kind: 0 oak, 1 birch, 2 pine, 4 acacia,
    // 5 jungle, 6 willow, 7 palm); and the sapling a leaf block can drop (B_AIR: none).
    static bool saplingTree(BlockId sapling, BlockId& log, BlockId& leaf, int& kind);
    static BlockId leafSapling(BlockId leaf);
    // ---- surface mob spawning rules. The kinds the game can put in the world, and where, when, how many.
    enum Mob : uint8_t {
        MOB_CHICKEN, MOB_RABBIT, MOB_DEER, MOB_BOAR, MOB_WOLF, MOB_FOX, MOB_RAT, MOB_BEAR, MOB_BEAVER, MOB_HERD,
        MOB_GOAT, MOB_EAGLE, MOB_SNOW_LEOPARD, MOB_CROCODILE, MOB_CRAB, MOB_FISH, MOB_CAMEL, MOB_LIZARD, MOB_FROG, MOB_BAT,
        MOB_CENTIPEDE, MOB_SALAMANDER, MOB_CAVE_SPIDER, MOB_FUNGAL_CRAWLER, MOB_ICE_BEETLE, MOB_MAGMA_SLUG, MOB_CRYSTAL_MITE, MOB_CAVE_STALKER,
        MOB_N
    };
    // budget: 0 ambient (small, many, no threat), 1 resident wildlife, 2 predator (territorial; kept off the start);
    // active: 1 day, 2 night, 3 dawn and dusk, 7 any time; aquatic: in water; seasons: bit per season it is about.
    struct MobDef { const char* name; uint8_t budget, active; bool aquatic, hostile; uint8_t groupLo, groupHi; uint8_t seasons; };
    static const MobDef& mobDef(int m);
    // What may spawn at a spot: up to cap kinds with a weight each (0..1, how well it fits here and now) and a group
    // size; nothing near the spawn point's first-night ground for predators. y below the ground: the cave rules
    // (caveHabitat). tod: time of day 0..1 (0.25 sunrise, 0.5 noon). Spots: on solid ground with air above, or in water
    // for aquatic kinds; the caller checks light, distance from the player and the budgets.
    struct SpawnOption { uint16_t mob; float weight; uint8_t group; };
    int spawnRules(int x, int y, int z, float yearT, float tod, SpawnOption* out, int cap) const;
    // The full roster (src/mob_data.h, from the biome descriptions): what may spawn at a surface spot, as species
    // indexes into SPECIES[] in SpawnOption::mob, with a weight 0..1 and a group size. Land kinds on dry ground, water
    // kinds where there is water over the spot, fliers anywhere; by the time of day, the season, rarity; no
    // predators within 250 blocks of the start. Returns 0 underground (use spawnRules for caves).
    int spawnSpecies(int x, int y, int z, float yearT, float tod, SpawnOption* out, int cap) const;
    // Underground: the roster's cave kinds (CAVE_MOBS in src/mob_data.h: moles, worms, giant insects, cave fish, bats,
    // and bigger, deadlier things deeper down), as species indexes like spawnSpecies, by depth, cave type, nests and
    // danger. Returns 0 above ground.
    int spawnCave(int x, int y, int z, float yearT, float tod, SpawnOption* out, int cap) const;
    static const char* caveThemeName(int t);
    static int caveLayer(int t);  // a cave type's layer: 0 any (the older types and tubes), 1..5 the deep layers
    int caveTheme(int x, int y, int z) const;
    // Cave mob spawning: the type here, danger 0..1.5 (rises with depth; infested caves far more), a spawn-rate
    // multiplier (infested 4-7x, barren and gas tubes near none), the chance a spawn is an alpha/queen, and how
    // well each mob group fits 0..1.
    enum { CMOB_FLYER, CMOB_AQUATIC, CMOB_FUNGAL, CMOB_COLD, CMOB_HEAT, CMOB_CRYSTAL, CMOB_BEAST, CMOB_N };  // bats and insects; blind fish and salamanders; fungal; cold; heat; crystal; beasts (lair predators)
    struct CaveHab { uint8_t theme; float depth, danger, spawn, alpha; float fit[CMOB_N]; };
    CaveHab caveHabitat(int x, int y, int z) const;
    float fungi(float x, float z) const;      // the mycological layer 0..1 (damp shade, dead wood, sour soil)  // how windy 0..1 (coasts, high ground, big forests' storms)
    static void lodCell(int cell);  // this thread samples for far terrain at this cell size (0: full detail); rivers drop out when coarse
    // Tectonics at a point: distance to the nearest plate edge, how the plates meet there, and what that makes.
    struct Tect {
        float edge;       // blocks to the plate edge
        float conv;       // > 0 plates closing, < 0 parting
        float level;      // -1 oceanic .. 1 continental (blended across edges)
        float uplift;     // 0..1 mountain range strength (crest along the edge or the coastal range)
        float trench, rift, fault, volcanic, interior;  // 0..1 each
        float great;      // 0..1 where the giant peaks may rise (continent-continent collisions only, rare)
        bool continental;
        float crust;      // 0 ocean floor .. 1 continental crust, on this plate here
    };
    Tect tect(float x, float z) const;
    float landBase(float x, float z) const;        // broad lowland level (below 0: ocean)
    float height0(float x, float z) const;  // (before the ponds and cirques)
    float height(float x, float z) const;          // ground height, before water fills
    int waterTop(int x, int z, int ground) const;  // generated water surface over a column (< ground: dry)
    int surface(int x, int z) const { return (int)std::floor(height((float)x, (float)z)); }
    void column(Chunk& c) const;                   // per-column ground and water tops of a new chunk
    void fill(const Chunk& c, int s, Section& out) const;  // one section's blocks
    v3 spawnPoint() const;                         // on the riverbank, standing height
    void clayBank(int& x, int& y, int& z) const;   // the guaranteed starter clay patch near spawn
    // The world-gen fields at a point, for maps: continentalness (lowland base height), uplift 0..1, plains 0..1,
    // temperature, moisture, biome, ground height and water surface (< ground: dry).
    struct Fields { float cont, uplift, plains, temp, moist; int biome; float height; int water; Tect t; float erosion, weird, volcanism; int weirdKind; float age; float veg, salt, ph, soil, rain, wind, fungi, sand, clay, org; float wild[7], rich; };  // wild: habitat per animal group (see Gen::habitat)
    Fields fields(float x, float z) const;
};

// Called after every block change (set): the game hangs its flowing liquids on it (fluids.cpp). Null in the tests.
extern void (*g_blockChanged)(int x, int y, int z);

struct VoxelWorld {
    Gen gen;
    std::unordered_map<int64_t, std::unique_ptr<Chunk>> chunks;
    uint64_t edits = 0;  // counts block changes (the mesher skips its scan while nothing changed)
    uint32_t epoch = 0;  // bumped by reset: background generation started before it is thrown away (stream.cpp)

    void reset(uint32_t seed) { chunks.clear(); gen.seed = seed; epoch++; }
    Chunk* chunk(int cx, int cz, bool create = true);
    Section* section(Chunk& c, int s);  // generates on demand
    BlockId get(int x, int y, int z);
    void set(int x, int y, int z, BlockId b);  // marks meshes dirty (with neighbours at borders)
    bool solid(int x, int y, int z) { return solidBlock(get(x, y, z)); }
    int topSolid(int x, int z);   // highest solid block, scanning down from the generated top
    int skyTop(int x, int z);     // highest light-blocking block
    bool roofOver(int x, int y, int z);  // anything that keeps the rain off (slabs and stairs too) above this block
    // Drop what's farther than r chunks: whole chunks never edited, and unedited sections of edited ones.
    // Meshes of dropped chunks are listed in freedMeshes for the renderer to release.
    void unloadFar(int cx, int cz, int r, std::vector<int>& freedMeshes);

    bool raycast(dv3 o, v3 d, float maxDist, int& hx, int& hy, int& hz, int& nx, int& ny, int& nz, bool cover = true);
    bool boxHits(dv3 mn, dv3 mx);  // (the world's edge counts as solid)
    // The top of the highest thing the box overlaps (whole blocks and the boxes of built pieces), -1e30 if none:
    // where something falling into it comes to rest.
    double boxTop(dv3 mn, dv3 mx);

    void save(FILE* f);  // edited sections only
    bool load(FILE* f, uint32_t ver);
};

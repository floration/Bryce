// Crops and trees in the world (phase 8): tilling with a shovel, planting wild seed on tilled soil, crops growing by
// the climate, season and water where they stand (worked out from the time that passed, so a field far away has
// grown when you come back), saplings growing into their trees, leaves dropping saplings, and the quern.
// The rules (what each crop likes, how fast it grows) are in farm_core.cpp.
#include "bryce.h"
#include "content.h"
#include <algorithm>
#include <cmath>

struct Plot { float prog = 0; double last = 0; };
static std::unordered_map<int64_t, Plot> g_plots;  // planted crops and saplings, by block
static float g_farmAcc = 0;
static std::unordered_map<int64_t, double> g_wetUntil;  // tilled soil watered from a bucket, until this world time
static std::unordered_map<int64_t, float> g_fert;        // tilled soil's fertility where it isn't fresh (1)
struct Compost { int greens = 0; double start = 0; int ready = 0; };
static std::unordered_map<int64_t, Compost> g_compost;   // compost bins
static std::unordered_map<int64_t, double> g_picked;     // a fruiting branch or coppiced log: when it was last taken
static float fertAt(int x, int y, int z) { auto it = g_fert.find(blockKey(x, y, z)); return it == g_fert.end() ? 1.0f : it->second; }
struct Hive { float honey = 0; double last = 0; };
static std::unordered_map<int64_t, Hive> g_hives;  // skeps with bees in them, by block

void farmClear() { g_plots.clear(); g_hives.clear(); g_wetUntil.clear(); g_fert.clear(); g_compost.clear(); g_picked.clear(); g_farmAcc = 0; }
void farmWater(int x, int y, int z) {
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++)
            if (isFarmland(W.get(x + dx, y, z + dz))) {
                g_wetUntil[blockKey(x + dx, y, z + dz)] = g_time + surv::DAY_LEN;
                W.set(x + dx, y, z + dz, B_FARMLAND_WET);
            }
}
static bool bucketWet(int x, int y, int z, double t) {
    auto it = g_wetUntil.find(blockKey(x, y, z));
    return it != g_wetUntil.end() && it->second > t;
}

// Bees from a skep within 8 blocks make crops set better: they grow a quarter faster.
static bool beesNear(int x, int y, int z) {
    for (auto& kv : g_hives) {
        int hx, hy, hz;
        unpackKey(kv.first, hx, hy, hz);
        if (std::abs(hx - x) <= 8 && std::abs(hz - z) <= 8 && std::abs(hy - y) <= 4) return true;
    }
    return false;
}
static int flowersNear(int x, int y, int z) {
    int n = 0;
    for (int dy = -2; dy <= 2; dy++)
        for (int dz = -5; dz <= 5; dz++)
            for (int dx = -5; dx <= 5; dx++) {
                BlockId b = W.get(x + dx, y + dy, z + dz);
                if (isFlowerPlant(b) || isShrubPlant(b) || (isCrop(b) && cropStage(b) >= 2)) n++;
            }
    return n;
}

static bool loadedAt(int x, int y, int z) {
    if (y <= YMIN || y >= YMAX) return false;
    Chunk* c = W.chunk((int)std::floor(x / (double)CS), (int)std::floor(z / (double)CS), false);
    return c && c->sec[secOf(y)];
}
// Water within 4 blocks across, on the field's level or the one below it (a ditch or a stream).
static bool waterNear(int x, int y, int z) {
    for (int dy = -1; dy <= 0; dy++)
        for (int dz = -4; dz <= 4; dz++)
            for (int dx = -4; dx <= 4; dx++)
                if (isWaterLike(W.get(x + dx, y + dy, z + dz))) return true;
    return false;
}
static GrowCond condAt(int x, int y, int z, double t) {
    GrowCond c{};
    Gen::Season se = W.gen.seasonAt((float)x, (float)z, (float)y, W.gen.yearAt(t, surv::DAY_LEN));
    c.temp = se.temp;
    c.frost = se.frozen;
    c.rain = std::min(1.0f, W.gen.rainfall((float)x, (float)z) * se.rain);
    c.fert = isFarmland(W.get(x, y - 1, z)) ? fertAt(x, y - 1, z) : 1.0f;
    c.watered = waterNear(x, y - 1, z) || bucketWet(x, y - 1, z, t) || (g_rain > 0.5f && !W.roofOver(x, y, z));
    // the day's length (v124): crops rest through midwinter outside the tropics, unless a lit grow light is close
    c.light = smoothstepf(0.36f, 0.44f, se.daylight);
    if (c.light < 1)
        for (int dy = -1; dy <= 3 && c.light < 1; dy++)
            for (int dz = -3; dz <= 3 && c.light < 1; dz++)
                for (int dx = -3; dx <= 3 && c.light < 1; dx++)
                    if (W.get(x + dx, y + dy, z + dz) == 3919) c.light = 1;  // (the Grow light, lit: content_b5.cpp)
    return c;
}
static int cropOf(BlockId b) { return isCrop(b) ? cropKind(b) : -1; }

// A sapling has grown: put its tree there, in its own shape, as far as there's room (never through blocks).
static void growTree(int x, int y, int z, BlockId sap) {
    BlockId log, leaf;
    int kind;
    if (!Gen::saplingTree(sap, log, leaf, kind)) return;
    uint32_t h = (uint32_t)(x * 73856093 ^ y * 19349663 ^ z * 83492791);
    int trunk = kind == 2 ? 7 + (int)(h % 3) : kind == 7 ? 6 + (int)(h % 2) : kind == 5 ? 8 + (int)(h % 3) : 4 + (int)(h % 3);
    auto room = [&](int a, int b, int c) { BlockId q = W.get(a, b, c); return q == B_AIR || isCover(q) || isLeaves(q); };
    for (int i = 1; i <= trunk; i++)
        if (!room(x, y + i, z)) { trunk = i - 1; break; }
    if (trunk < 3) return;  // (no room: it stays a sapling for now)
    for (int i = 0; i < trunk; i++) W.set(x, y + i, z, log);
    auto leafAt = [&](int a, int b, int c) { if (room(a, b, c) && W.get(a, b, c) != log) W.set(a, b, c, leaf); };
    int top = y + trunk;
    if (kind == 2) {  // a cone
        for (int ly = 0; ly < trunk - 1; ly++) {
            int r = std::max(0, (trunk - 1 - ly) / 2 - (ly % 2));
            int yy = y + 2 + ly;
            for (int dz = -r; dz <= r; dz++)
                for (int dx = -r; dx <= r; dx++)
                    if (std::abs(dx) + std::abs(dz) <= r + 1 && (dx || dz)) leafAt(x + dx, yy, z + dz);
        }
        leafAt(x, top, z); leafAt(x, top + 1, z);
    } else if (kind == 7) {  // fronds from the top
        leafAt(x, top, z);
        for (int d = 1; d <= 3; d++) {
            int yy = top - (d == 3 ? 1 : 0);
            leafAt(x + d, yy, z); leafAt(x - d, yy, z); leafAt(x, yy, z + d); leafAt(x, yy, z - d);
        }
    } else {  // a round crown (acacia flatter, willow hanging)
        int r = kind == 5 ? 3 : 2, y0 = top - (kind == 4 ? 1 : 2), y1 = top + (kind == 4 ? 0 : 1);
        for (int yy = y0; yy <= y1; yy++)
            for (int dz = -r; dz <= r; dz++)
                for (int dx = -r; dx <= r; dx++) {
                    float d = std::sqrt((float)(dx * dx + dz * dz)) + (yy == y1 ? 1.0f : 0.0f);
                    if (d <= r + 0.3f && ((h >> ((dx + dz * 5 + 12) & 15)) & 7) != 0) leafAt(x + dx, yy, z + dz);
                }
        if (kind == 6)
            for (int d = -r; d <= r; d += 2) { leafAt(x + d, y0 - 1, z + r); leafAt(x + d, y0 - 1, z - r); }
    }
}

// Grow one plot through dt seconds of world time (in steps, so a long absence crosses the seasons).
static bool growPlot(int x, int y, int z, Plot& p, double now) {
    BlockId b = W.get(x, y, z);
    int crop = cropOf(b);
    bool sap = isSaplingBlock(b);
    if (crop < 0 && !sap) return false;  // (broken or replaced)
    bool bees = crop >= 0 && beesNear(x, y, z);
    double t = p.last;
    while (t < now) {
        double step = std::min(now - t, (double)surv::DAY_LEN / 4);
        GrowCond c = condAt(x, y, z, t + step * 0.5);
        GrowRate r = cropRate(crop, c);
        if (crop >= 0 && bees) r.perDay *= 1.25f;
        t += step;
        if (r.dies && crop >= 0 && cropStage(b) < 3) {  // (a ripe crop has done its growing)
            W.set(x, y, z, B_AIR);
            p.last = now;
            return false;
        }
        p.prog = std::min(1.0f, p.prog + r.perDay * (float)(step / surv::DAY_LEN));
    }
    p.last = now;
    // the ground shows whether it's watered
    BlockId g = W.get(x, y - 1, z);
    if (isFarmland(g)) {
        BlockId want = waterNear(x, y - 1, z) || bucketWet(x, y - 1, z, now) ? (BlockId)B_FARMLAND_WET : (BlockId)B_FARMLAND;
        if (want != g) W.set(x, y - 1, z, want);
    }
    // birds raid ripe grain (wheat, barley, rice, maize) unless a scarecrow stands within 8 blocks
    if (crop >= 0 && p.prog >= 1 && (crop == 0 || crop == 1 || crop == 7 || crop == 8)) {
        uint32_t h = (uint32_t)(x * 73856093 ^ z * 19349663) ^ (uint32_t)(now / 60);
        h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        float pDay = 0.25f;  // (the chance of a raid on an unguarded ripe crop in a day, checked once a minute)
        if ((h % 100000) / 100000.0f < pDay / (surv::DAY_LEN / 60)) {  // (one roll a minute: the hash changes each minute)
            bool guarded = mobsMouserNear(blockCentre(x, y, z), 12);  // (v106: a tame fox or lynx keeps birds off too)
            for (int dy = -2; dy <= 2 && !guarded; dy++)
                for (int dz = -8; dz <= 8 && !guarded; dz++)
                    for (int dx = -8; dx <= 8 && !guarded; dx++) guarded = W.get(x + dx, y + dy, z + dz) == B_SCARECROW;
            if (!guarded) {
                p.prog = 0.7f;
                if (len(PL.pos - blockCentre(x, y, z)) < 40) say(TRF("Birds are at your ripe %s. A scarecrow or a tame fox keeps them off.", TR(CROP_DEF[crop].name)), false);
            }
        }
    }
    if (crop >= 0) {
        int st = p.prog >= 1 ? 3 : std::min(2, (int)(p.prog * 3));
        if (st != cropStage(b)) W.set(x, y, z, cropBlock(crop, st));
        return true;
    }
    if (p.prog >= 1) { growTree(x, y, z, b); return !isSaplingBlock(W.get(x, y, z)) ? false : true; }
    return true;
}

// Honey: a skep with flowers around it fills with comb over the days (up to 4), worked out from the time passed.
static void growHive(int x, int y, int z, Hive& h, double now) {
    float days = (float)((now - h.last) / surv::DAY_LEN);
    h.last = now;
    Gen::Season se = W.gen.seasonAt((float)x, (float)z, (float)y, W.gen.yearAt(now, surv::DAY_LEN));
    int fl = std::min(12, flowersNear(x, y, z));
    float perDay = fl == 0 ? 0 : (0.25f + 0.06f * fl) * se.growth;  // (little in winter)
    h.honey = std::min(4.0f, h.honey + perDay * days);
}

void updateFarm(float dt) {
    g_farmAcc += dt;
    if (g_farmAcc < 2.0f) return;
    g_farmAcc = 0;
    for (auto it = g_hives.begin(); it != g_hives.end();) {
        int x, y, z;
        unpackKey(it->first, x, y, z);
        if (!loadedAt(x, y, z)) { ++it; continue; }
        if (W.get(x, y, z) != B_SKEP_FULL) { it = g_hives.erase(it); continue; }
        growHive(x, y, z, it->second, g_time);
        ++it;
    }
    for (auto it = g_plots.begin(); it != g_plots.end();) {
        int x, y, z;
        unpackKey(it->first, x, y, z);
        if (!loadedAt(x, y, z)) { ++it; continue; }  // (worked out when you come back)
        if (!growPlot(x, y, z, it->second, g_time)) it = g_plots.erase(it);
        else ++it;
    }
}

static void plant(int x, int y, int z, BlockId b) {
    W.set(x, y, z, b);
    g_plots[blockKey(x, y, z)] = Plot{0, g_time};
    sndAt(SND_PLACE, blockCentre(x, y, z), 0.5f, 1.3f);
}

// Right click for the farm: till with a shovel, plant seed on tilled soil, set a sapling, ask a crop how it's doing,
// grind grain at a quern. True when it did something.
bool farmUse(int held, int x, int y, int z, int nx, int ny, int nz, bool crouch) {
    BlockId b = W.get(x, y, z);
    // a crop or sapling you look at says how it's doing
    if ((isCrop(b) || (isSaplingBlock(b) && g_plots.count(blockKey(x, y, z)))) && cropOfSeed(held) < 0) {
        auto it = g_plots.find(blockKey(x, y, z));
        float prog = it != g_plots.end() ? it->second.prog : (cropStage(b) == 3 ? 1.0f : 0.0f);
        say(growReason(cropOf(b), condAt(x, y, z, g_time), prog), true);
        return true;
    }
    // fruit and nuts from a fruiting tree's leaves, in season (the tropics all year); a branch gives once a day
    bool places = itemBlock(held) != B_AIR || (isBuildItem(held) && buildItemBlock(held));
    if (isLeaves(b) && !places) {
        int fruit = b == B_APPLE_LEAVES ? IT_APPLE : b == B_CHERRY_BLOSSOM ? IT_CHERRIES : b == B_OLIVE_LEAVES ? IT_OLIVES :
                    (b == B_CHESTNUT_LEAVES || b == B_WALNUT_LEAVES || b == B_HAZEL_LEAVES) ? IT_NUTS : b == B_DATE_PALM_FRONDS ? IT_DATES :
                    b == B_COCONUT_FRONDS ? IT_COCONUT : b == B_BANANA_LEAVES ? IT_BANANA : -1;
        if (fruit < 0) return false;
        Gen::Season se = W.gen.seasonAt((float)x, (float)z, (float)y, W.gen.yearAt(g_time, surv::DAY_LEN));
        bool inSeason = se.tempBase > 0.66f || se.season == Gen::SEASON_SUMMER || se.season == Gen::SEASON_AUTUMN;
        if (!inSeason) { say(TRF("No %s now: they come in summer and autumn.", TR(itemName(fruit))), false); return true; }
        int64_t k = blockKey(x, y, z);
        auto it = g_picked.find(k);
        uint32_t h = (uint32_t)(x * 92837111 ^ y * 689287499 ^ z * 283923481);
        if ((it != g_picked.end() && g_time - it->second < surv::DAY_LEN) || (h % 3) == 0) { say("Nothing ripe on this branch. Try another.", false); return true; }
        g_picked[k] = g_time;
        giveOrDrop(fruit, fruit == IT_NUTS || fruit == IT_CHERRIES || fruit == IT_OLIVES || fruit == IT_DATES ? 3 : 1, blockCentre(x, y, z));
        sndAt(SND_BREAK, blockCentre(x, y, z), 0.3f, 1.8f);
        return true;
    }
    // coppicing: a knife on a hazel, ash, alder or poplar trunk takes straight rods (sticks) once a day, leaving the tree
    if (toolKind(held) == TOOL_KNIFE && (b == B_HAZEL_LOG || b == B_ASH_LOG || b == B_ALDER_LOG || b == B_POPLAR_LOG)) {
        int64_t k = blockKey(x, y, z);
        auto it = g_picked.find(k);
        if (it != g_picked.end() && g_time - it->second < surv::DAY_LEN) { say("You've cut the rods here today. They grow back by tomorrow.", false); return true; }
        g_picked[k] = g_time;
        giveOrDrop(IT_STICK, 3, blockCentre(x, y, z));
        wearHeld(1);
        sndAt(SND_BREAK, blockCentre(x, y, z), 0.4f, 1.4f);
        return true;
    }
    // compost: plant waste goes in the bin and rots down in a day, 4 to 1; compost dug into tilled soil restores it
    if (b == B_COMPOST_BIN) {
        Compost& c = g_compost[blockKey(x, y, z)];
        if (c.greens >= 4 && g_time - c.start >= surv::DAY_LEN) { c.ready += c.greens / 4; c.greens %= 4; c.start = g_time; }
        bool green = held == IT_FIBER || held == IT_REED || cropOfSeed(held) >= 0 || held == IT_BERRIES || held == IT_GUTS ||
                     (held >= IT_APPLE && held <= IT_BANANA) || held == IT_PARCHED_GRAIN || isSaplingBlock((BlockId)itemBlock(held)) ||
                     (isCover((BlockId)itemBlock(held)) && itemBlock(held) != B_AIR);
        if (green && c.greens < 16) {
            int n = crouch ? std::min(16 - c.greens, PK.count(held)) : 1;
            if (c.greens == 0) c.start = g_time;
            for (int i = 0; i < n && takeHeld(1); i++) c.greens++;
            say(TRF("In the bin: %d (every 4 make 1 compost in about a day).", (int)c.greens));
            return true;
        }
        if (c.ready > 0) {
            giveOrDrop(IT_COMPOST, c.ready, blockCentre(x, y, z));
            say(TRF("You dig out %d compost.", (int)c.ready));
            c.ready = 0;
            return true;
        }
        say(c.greens ? "It's still rotting down. Come back in a day." : "Put plant waste in it: fibre, reeds, crop leftovers, fruit, guts.", false);
        return true;
    }
    // (v132) the late farm items: mixed fertiliser feeds a wide patch, the spraying drone waters and feeds every field
    // around you, gene-edited seed makes a growing crop ripen at once
    {
        static int npk = -2, drone = -2, gene = -2;
        if (npk == -2) { npk = contentResolve(CRef("npk")); drone = contentResolve(CRef("spraydrone")); gene = contentResolve(CRef("geneng")); }
        bool onField = isFarmland(b) || (isCrop(b) && isFarmland(W.get(x, y - 1, z)));
        int fy = isFarmland(b) ? y : y - 1;
        if (held >= 0 && held == npk && onField) {
            for (int dz = -2; dz <= 2; dz++)
                for (int dx = -2; dx <= 2; dx++)
                    if (isFarmland(W.get(x + dx, fy, z + dz))) g_fert[blockKey(x + dx, fy, z + dz)] = 1.2f;
            takeHeld(1);
            say("You spread the fertiliser over the field round it. The soil is as rich as it gets.");
            return true;
        }
        if (held >= 0 && held == drone) {
            int n = 0;
            int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
            for (int dy = -4; dy <= 3; dy++)
                for (int dz = -12; dz <= 12; dz++)
                    for (int dx = -12; dx <= 12; dx++) {
                        BlockId g = W.get(px + dx, py + dy, pz + dz);
                        if (!isFarmland(g)) continue;
                        int64_t k = blockKey(px + dx, py + dy, pz + dz);
                        g_wetUntil[k] = g_time + surv::DAY_LEN;
                        if (fertAt(px + dx, py + dy, pz + dz) < 1.0f) g_fert[k] = 1.0f;
                        if (g != B_FARMLAND_WET) W.set(px + dx, py + dy, pz + dz, B_FARMLAND_WET);
                        n++;
                    }
            say(n ? TRF("The drone sprays %d blocks of field within 12 blocks: watered for a day and fed.", n) : std::string(TR("The drone finds no tilled field within 12 blocks.")));
            return true;
        }
        static int habbot = contentResolve(CRef("habitatbot"));
        if (held >= 0 && held == habbot) {  // (a habitat post set down where you aim, surveyed at once; the builder is kept)
            int px = x + nx, py = y + ny, pz = z + nz;
            if (W.get(px, py, pz) != B_AIR || !solidBlock(W.get(px, py - 1, pz))) { say("Aim at open ground to set a habitat post down.", false); return true; }
            W.set(px, py, pz, B_HABITAT);
            habitatPlaced(px, py, pz);
            habitatUse(px, py, pz);
            return true;
        }
        if (held >= 0 && held == gene && isCrop(b)) {
            if (cropStage(b) >= 3) { say("That crop is ripe already.", false); return true; }
            int crop = cropOf(b);
            Plot& p = g_plots[blockKey(x, y, z)];
            p.prog = 1; p.last = g_time;
            W.set(x, y, z, cropBlock(crop, 3));
            takeHeld(1);
            say("You graft in the fast strain: the crop ripens before your eyes.");
            return true;
        }
    }
    if (held == IT_COMPOST && (isFarmland(b) || (isCrop(b) && isFarmland(W.get(x, y - 1, z))))) {
        int fy = isFarmland(b) ? y : y - 1;
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++)
                if (isFarmland(W.get(x + dx, fy, z + dz))) g_fert[blockKey(x + dx, fy, z + dz)] = 1.2f;
        takeHeld(1);
        say("You dig compost into the soil around it. It's rich again.");
        return true;
    }
    if (b == B_SKEP && held == IT_SWARM) {
        W.set(x, y, z, B_SKEP_FULL);
        g_hives[blockKey(x, y, z)] = Hive{0, g_time};
        takeHeld(1);
        say("The bees settle in. With flowers nearby they'll make honey, and crops within 8 blocks will grow faster.");
        return true;
    }
    if (b == B_SKEP) { say("An empty skep. Catch a swarm from a wild bee nest with a bug net and put it in.", false); return true; }
    if (b == B_SKEP_FULL) {
        Hive& h = g_hives[blockKey(x, y, z)];
        if (h.last == 0) h.last = g_time;
        growHive(x, y, z, h, g_time);
        int combs = (int)h.honey;
        if (combs <= 0) {
            int fl = flowersNear(x, y, z);
            say(fl == 0 ? "The bees have no flowers to work: plant some within 5 blocks." : "No comb ready yet. Come back in a day or so.", false);
            return true;
        }
        h.honey -= combs;
        giveOrDrop(IT_HONEYCOMB, combs, blockCentre(x, y, z));
        if (combs >= 2) giveOrDrop(IT_BEESWAX, 1, blockCentre(x, y, z));
        say(combs > 1 ? TRF("You take %d honeycombs from the skep.", (int)combs) : TRF("You take %d honeycomb from the skep.", (int)combs));
        return true;
    }
    if (b == B_QUERN) {
        int grains[4] = {blockItem(B_WILD_WHEAT), blockItem(B_WILD_BARLEY), blockItem(B_WILD_RICE), blockItem(B_WILD_MAIZE)};
        if (std::find(grains, grains + 4, held) == grains + 4) { say("Hold wheat, barley, rice or maize and right click to grind it into flour. Crouch to grind the whole stack.", false); return true; }
        int n = crouch ? PK.count(held) : 1, made = 0;
        for (int i = 0; i < n && PK.room(IT_FLOUR) > 0 && takeHeld(1); i++) { PK.add(IT_FLOUR, 1); made++; }
        if (made) { say(TRF("Ground %d flour. Bake it on a campfire for bread.", (int)made)); sndAt(SND_BREAK, blockCentre(x, y, z), 0.4f, 0.6f); }
        else say("No room in your pack for flour.", false);
        return true;
    }
    bool topFace = ny > 0;
    BlockId above = W.get(x, y + 1, z);
    bool open = above == B_AIR || (isCover(above) && !isCrop(above) && !isSaplingBlock(above));
    // tilling: a hoe on the top of grass or dirt with nothing on it (metal hoes till a row of three across your way)
    if (isHoe(held) && topFace && open) {
        auto soilAt = [](BlockId q) {
            return q == B_GRASS || q == B_DIRT || q == B_LUSH_GRASS || q == B_SANDY_GRASS || q == B_DRY_GRASS || q == B_PEAT || q == B_MUD ||
                   (q >= B_SOILS_FIRST && q <= B_SOILS_LAST) || q == B_LOAM || q == B_SILT || q == B_CLAY_SOIL;
        };
        auto till = [&](int tx, int tz) {
            BlockId g = W.get(tx, y, tz), up = W.get(tx, y + 1, tz);
            if (!soilAt(g) || !(up == B_AIR || (isCover(up) && !isCrop(up) && !isSaplingBlock(up)))) return false;
            if (up != B_AIR) W.set(tx, y + 1, tz, B_AIR);
            W.set(tx, y, tz, waterNear(tx, y, tz) ? (BlockId)B_FARMLAND_WET : (BlockId)B_FARMLAND);
            return true;
        };
        if (!till(x, z)) return false;
        if (hoeTier(held) >= 2) {  // a metal hoe: a row of three, across the way you look
            bool alongX = std::fabs(g_fwd.z) > std::fabs(g_fwd.x);
            till(x + (alongX ? 1 : 0), z + (alongX ? 0 : 1));
            till(x - (alongX ? 1 : 0), z - (alongX ? 0 : 1));
        }
        wearHeld(1);
        sndAt(SND_STEP_GRASS, blockCentre(x, y, z), 0.7f, 0.8f);
        return true;
    }
    // planting seed on tilled soil
    int crop = cropOfSeed(held);
    if (crop >= 0) {
        if (!isFarmland(b)) return false;  // (elsewhere it's eaten or set down as a wild plant)
        if (!topFace || !open) return true;
        plant(x, y + 1, z, cropBlock(crop, 0));
        takeHeld(1);
        return true;
    }
    // a sapling: on grass, dirt or tilled soil, and it grows
    if (isSaplingBlock((BlockId)itemBlock(held)) && topFace && open) {
        bool soil = b == B_GRASS || b == B_DIRT || b == B_LUSH_GRASS || b == B_SANDY_GRASS || b == B_DRY_GRASS || b == B_PEAT || isFarmland(b) ||
                    (b >= B_SOILS_FIRST && b <= B_SOILS_LAST) || b == B_LOAM || b == B_SILT || b == B_SAND;
        if (!soil) { say("A sapling needs soil under it.", false); return true; }
        plant(x, y + 1, z, itemBlock(held));
        takeHeld(1);
        return true;
    }
    return false;
}

// After a block is broken: leaves sometimes drop their sapling.
void farmBroken(int x, int y, int z, BlockId b) {
    // harvesting wears the soil; beans put back what they take, and more (rotation)
    if (isCrop(b) && cropStage(b) == 3 && isFarmland(W.get(x, y - 1, z))) {
        int64_t k = blockKey(x, y - 1, z);
        float f = fertAt(x, y - 1, z);
        f = cropKind(b) == 6 ? std::min(1.0f, f + 0.3f) : std::max(0.1f, f - 0.25f);
        g_fert[k] = f;
    }
    if (isLeaves(b)) {
        BlockId sap = Gen::leafSapling(b);
        uint32_t h = (uint32_t)(x * 73856093 ^ y * 19349663 ^ z * 83492791) ^ (uint32_t)(g_time * 7);
        if (sap && (h % 10) == 0) giveOrDrop(blockItem(sap), 1, blockCentre(x, y, z));
    }
    g_plots.erase(blockKey(x, y, z));
}

void farmSave(FILE* f) {
    uint32_t n = (uint32_t)g_plots.size();
    fwrite(&n, 4, 1, f);
    for (auto& kv : g_plots) { fwrite(&kv.first, 8, 1, f); fwrite(&kv.second.prog, 4, 1, f); fwrite(&kv.second.last, 8, 1, f); }
    n = (uint32_t)g_hives.size();  // (v89 on: skeps with bees)
    fwrite(&n, 4, 1, f);
    for (auto& kv : g_hives) { fwrite(&kv.first, 8, 1, f); fwrite(&kv.second.honey, 4, 1, f); fwrite(&kv.second.last, 8, 1, f); }
    n = (uint32_t)g_fert.size();  // (v98 on: soil fertility and compost bins)
    fwrite(&n, 4, 1, f);
    for (auto& kv : g_fert) { fwrite(&kv.first, 8, 1, f); fwrite(&kv.second, 4, 1, f); }
    n = (uint32_t)g_compost.size();
    fwrite(&n, 4, 1, f);
    for (auto& kv : g_compost) { fwrite(&kv.first, 8, 1, f); fwrite(&kv.second.greens, 4, 1, f); fwrite(&kv.second.start, 8, 1, f); fwrite(&kv.second.ready, 4, 1, f); }
    // (v117, appended: watered soil and picked branches, which a reload used to forget: dry soil, fruit back at once)
    if (saveChainedNow()) return;
    for (auto* m : {&g_wetUntil, &g_picked}) {
        n = (uint32_t)m->size();
        fwrite(&n, 4, 1, f);
        for (auto& kv : *m) { fwrite(&kv.first, 8, 1, f); fwrite(&kv.second, 8, 1, f); }
    }
}
bool farmLoad(FILE* f) {
    g_plots.clear();
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 1000000) return false;
    for (uint32_t i = 0; i < n; i++) {
        int64_t k; Plot p;
        if (fread(&k, 8, 1, f) != 1 || fread(&p.prog, 4, 1, f) != 1 || fread(&p.last, 8, 1, f) != 1) return false;
        g_plots[k] = p;
    }
    g_hives.clear();
    if (fread(&n, 4, 1, f) != 1 || n > 100000) return true;  // (a v87 or v88 save: no hives yet)
    for (uint32_t i = 0; i < n; i++) {
        int64_t k; Hive h;
        if (fread(&k, 8, 1, f) != 1 || fread(&h.honey, 4, 1, f) != 1 || fread(&h.last, 8, 1, f) != 1) return true;
        g_hives[k] = h;
    }
    g_fert.clear(); g_compost.clear();
    if (fread(&n, 4, 1, f) != 1 || n > 1000000) return true;  // (older saves: no fertility yet)
    for (uint32_t i = 0; i < n; i++) {
        int64_t k; float v;
        if (fread(&k, 8, 1, f) != 1 || fread(&v, 4, 1, f) != 1) return true;
        g_fert[k] = v;
    }
    if (fread(&n, 4, 1, f) != 1 || n > 100000) return true;
    for (uint32_t i = 0; i < n; i++) {
        int64_t k; Compost c;
        if (fread(&k, 8, 1, f) != 1 || fread(&c.greens, 4, 1, f) != 1 || fread(&c.start, 8, 1, f) != 1 || fread(&c.ready, 4, 1, f) != 1) return true;
        g_compost[k] = c;
    }
    g_wetUntil.clear(); g_picked.clear();
    for (auto* m : {&g_wetUntil, &g_picked}) {  // (v117 on; older saves' farm part ends before these)
        if (!savePartHasMore(f)) return true;
        if (fread(&n, 4, 1, f) != 1 || n > 1000000) return false;
        for (uint32_t i = 0; i < n; i++) {
            int64_t k; double t;
            if (fread(&k, 8, 1, f) != 1 || fread(&t, 8, 1, f) != 1) return false;
            (*m)[k] = t;
        }
    }
    return true;
}

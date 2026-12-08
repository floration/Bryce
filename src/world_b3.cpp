// Tech tree chunk B3 in the world (content_b3.cpp holds the data): the needs of the animal, hive, mushroom,
// plantation and water stations; putting out fires (sand bucket, extinguisher, fire engine, sprinklers); the
// bath, the flush toilet, the rain gauge and the salt lick.
#include "bryce.h"
#include "content.h"
#include <cmath>
#include <cstring>

namespace {
// ids (content_b3.cpp)
constexpr int I_FRAMEHIVE = 6309, I_MUSHLOGS = 6311, I_PLANTATION = 6326;
constexpr int I_COOP = 6402, I_HUTCH = 6403, I_STY = 6404, I_MILKSTAND = 6405, I_SHEARSTAND = 6406;
constexpr int I_TAP = 6501, I_WATERTOWER = 6506, I_TREATMENT = 6507, I_HYDRANT = 6517;
constexpr int I_SANDBUCKET = 6515, I_FIREENGINE = 6516, I_EXTINGUISHER = 6519, I_EXT_EMPTY = 6520;
constexpr int K_RAINGAUGE = 3425, K_SALTLICK = 3455, K_TOILET = 3472, K_BATH = 3473, K_WATERTOWER = 3476, K_SPRINKLER = 3485;
constexpr int B1_WELL = 3062, B1_BARREL = 3063, B1_FOUNTAIN = 3114;

bool nameHas(const char* name, const char* const* keys) {
    for (; *keys; keys++) if (name && strstr(name, *keys)) return true;
    return false;
}
// A live creature whose kind's name holds one of keys within r blocks of the block's centre.
bool animalsNear(int x, int y, int z, float r, const char* const* keys) {
    dv3 c = blockCentre(x, y, z);
    for (int i = 0, n = mobCount(); i < n; i++) {
        dv3 p;
        if (!mobPosAt(i, p)) continue;
        double dx = p.x - c.x, dy = p.y - c.y, dz = p.z - c.z;
        if (dx * dx + dy * dy + dz * dz < r * r && nameHas(mobKindName(mobKindAt(i)), keys)) return true;
    }
    return false;
}
template <class F> bool anyBlockNear(int x, int y, int z, int r, F f) {
    for (int dy = -r; dy <= r; dy++)
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++)
                if (f(W.get(x + dx, y + dy, z + dz))) return true;
    return false;
}
bool waterSource(BlockId b) { return isWaterLike(b) || b == B1_WELL || b == B1_BARREL || b == B1_FOUNTAIN || b == K_WATERTOWER; }

int need(const CStation& st, int x, int y, int z) {
    static const char* const BIRDS[] = {"chicken", "duck", "goose", "turkey", "pheasant", nullptr};
    static const char* const RABBITS[] = {"rabbit", "hare", nullptr};
    static const char* const PIGS[] = {"boar", nullptr};
    static const char* const MILKERS[] = {"cattle", "goat", "sheep", "camel", "llama", "reindeer", nullptr};
    static const char* const FLOCK[] = {"sheep", "goat", "llama", "musk ox", nullptr};
    switch (contentStationItem(st)) {
    case I_COOP: return animalsNear(x, y, z, 8, BIRDS);
    case I_HUTCH: return animalsNear(x, y, z, 8, RABBITS);
    case I_STY: return animalsNear(x, y, z, 8, PIGS);
    case I_MILKSTAND: return animalsNear(x, y, z, 8, MILKERS);
    case I_SHEARSTAND: return animalsNear(x, y, z, 8, FLOCK);
    case I_FRAMEHIVE: return anyBlockNear(x, y, z, 4, [](BlockId b) { return isFlowerPlant(b); });
    case I_MUSHLOGS: return W.skyTop(x, z) > y;  // (something over it: shade)
    case I_PLANTATION: {
        if (W.skyTop(x, z) > y) return 0;
        auto se = W.gen.seasonAt((float)x, (float)z, (float)y, W.gen.yearAt(g_time));
        return se.temp >= 0.45f && !se.frozen;
    }
    case I_TAP: case I_WATERTOWER: case I_TREATMENT: case I_HYDRANT:
        return anyBlockNear(x, y, z, 5, [](BlockId b) { return waterSource(b); }) || waterByLine(x, y, z, 5, waterSource);  // (v121: or down a water line)
    default: return -1;
    }
}

// Put out whatever burns in the block: a campfire, a smelter, a content station's fuel. True: something was out.
bool douse(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    int64_t k = blockKey(x, y, z);
    if (b == B_CAMPFIRE_LIT) { W.set(x, y, z, B_CAMPFIRE); g_fires[k].burn = 0; return true; }
    if (b == B_SMELTER_LIT) { auto& s = g_smelters[k]; s.burn = 0; s.prog = 0; W.set(x, y, z, B_SMELTER); return true; }
    if (isContentBlock(b)) {
        auto it = g_cproc.find(k);
        if (it != g_cproc.end() && it->second.burn > 0) {  // (the doused fuel comes out, or it would catch again)
            CProcState& s = it->second;
            s.burn = 0; s.prog = 0;
            if (s.fuel.item >= 0) { giveOrDrop(std::vector<Slot>{s.fuel}, blockCentre(x, y, z)); s.fuel = Slot{}; }
            return true;
        }
    }
    return false;
}
int douseAround(int x, int y, int z, int r) {
    int n = 0;
    for (int dy = -r; dy <= r; dy++)
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++) n += douse(x + dx, y + dy, z + dz);
    return n;
}

bool useOn(int held, int x, int y, int z) {
    if (held == I_SANDBUCKET) {
        if (!douse(x, y, z)) return false;
        takeHeld(1);
        giveOrDrop(IT_BUCKET, 1, PL.pos);
        sndAt(SND_STEP_SAND, blockCentre(x, y, z), 0.8f, 0.7f);
        say("You smother the fire with sand.");
        return true;
    }
    if (held == I_EXTINGUISHER || held == I_FIREENGINE) {
        int n = douseAround(x, y, z, held == I_FIREENGINE ? 8 : 3);
        if (n == 0) return false;
        if (held == I_EXTINGUISHER) { takeHeld(1); giveOrDrop(I_EXT_EMPTY, 1, PL.pos); }
        sndAt(SND_SPLASH, blockCentre(x, y, z), 1.0f, 0.8f);
        say(n == 1 ? std::string(TR("The fire is out.")) : TRF("%d fires are out.", (int)n));
        return true;
    }
    return false;
}

bool useBlock(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    switch (b) {
    case K_TOILET:
        if (surv::hasSick(g_surv, surv::S_UPSET)) { surv::cure(g_surv, surv::S_UPSET); say("Clean water carries it all away. Your stomach settles."); }
        else say("Clean water carries it all away, far from any well.");
        sndAt(SND_SPLASH, blockCentre(x, y, z), 0.7f, 1.2f);
        return true;
    case K_BATH:
        g_surv.rest = std::min(100.0f, g_surv.rest + 20);
        g_surv.wet = 0;
        g_surv.temp = std::max(g_surv.temp, 52.0f);
        sndAt(SND_SPLASH, blockCentre(x, y, z), 0.8f, 0.9f);
        say("A long warm bath: you climb out rested, warm and towelled dry.");
        return true;
    case K_RAINGAUGE: {
        if (W.skyTop(x, z) > y + 1) { say("The rain gauge is under cover: it needs the open sky.", false); return true; }
        float yearly = W.gen.rainfall((float)x, (float)z);
        auto se = W.gen.seasonAt((float)x, (float)z, (float)y, W.gen.yearAt(g_time));
        const char* now = g_rain > 0.6f ? "pouring" : g_rain > 0.3f ? "raining" : g_rain > 0.05f ? "drizzling" : "dry";
        const char* land = yearly > 0.66f ? "a wet country" : yearly > 0.4f ? "moderately wet" : yearly > 0.2f ? "a dry country" : "desert-dry";
        const char* season = se.rain > 1.15f ? "wetter than usual" : se.rain < 0.85f ? "drier than usual" : "about usual";
        char s[200];
        snprintf(s, sizeof s, "Rain gauge: %s now. About %d mm a year here (%s); this season is %s.", now, (int)(yearly * 2000), land, season);
        say(s);
        return true;
    }
    case K_SALTLICK:
        if (g_surv.salt > 90) { say("You don't need salt now.", false); return true; }
        g_surv.salt = std::min(100.0f, g_surv.salt + 8);
        say("A lick of salt.");
        return true;
    default: return false;
    }
}

// Sprinklers and smoke alarms: when the air near you turns smoky, every sprinkler within 8 blocks sounds and puts out
// the fires within 5 blocks of itself.
void update(float dt) {
    static float t = 0;
    if ((t -= dt) > 0) return;
    t = 1.0f;
    if (g_surv.air > 92) return;
    int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
    int put = 0, alarms = 0;
    for (int dy = -4; dy <= 4; dy++)
        for (int dz = -8; dz <= 8; dz++)
            for (int dx = -8; dx <= 8; dx++)
                if (W.get(px + dx, py + dy, pz + dz) == K_SPRINKLER) { alarms++; put += douseAround(px + dx, py + dy, pz + dz, 5); }
    if (!alarms) return;
    if (put) { sndPlay(SND_SPLASH, 0.8f, 0.7f); say("The smoke alarm shrieks and the sprinklers put the fires out.", false); }
}
}  // namespace

CONTENT_HOOKS(b3, need, useBlock, useOn, nullptr, update);

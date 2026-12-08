// Winter's rules (v123). The seasons were drawn only (mesh.cpp: snow on the grass, ice on still water, bare trees);
// now what you see is what you get:
//   - Ice: still water drawn frozen holds you up. You walk across a frozen lake; under it you can't come up for air.
//     Ice is slippery underfoot unless you wear crampons.
//   - Snow: deep snow slows you to three quarters unless you wear snowshoes.
//   - Berries: bushes and canes give berries in summer and autumn only (the tropics all year).
//   - Crops rest in midwinter's short days unless a lit grow light stands close (farm.cpp: GrowCond::light).
// Tips for the first autumn and winter are in tutorial.cpp.
#include "bryce.h"
#include "content.h"
#include <cmath>

bool chunkSeason(int wx, int wz, bool* snow, bool* frozen);  // (mesh.cpp: the season the chunk is drawn in)
bool snowyGroundBlock(BlockId b);
extern float g_yearT;

// Still water drawn as ice: water-like (not a hot spring), open air over it, in a chunk drawn frozen.
bool seasonIce(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    if (!isWaterLike(b) || b == B_HOT_WATER) return false;
    if (W.get(x, y + 1, z) != B_AIR) return false;
    bool fr = false;
    chunkSeason(x, z, nullptr, &fr);
    return fr;
}
// Any seasonal ice cell overlapping the box.
bool seasonIceInBox(dv3 mn, dv3 mx) {
    int x0 = (int)std::floor(mn.x), x1 = (int)std::floor(mx.x), y0 = (int)std::floor(mn.y), y1 = (int)std::floor(mx.y);
    int z0 = (int)std::floor(mn.z), z1 = (int)std::floor(mx.z);
    for (int y = y0; y <= y1; y++)
        for (int z = z0; z <= z1; z++)
            for (int x = x0; x <= x1; x++)
                if (seasonIce(x, y, z)) return true;
    return false;
}
// What the feet stand on in winter: 1 deep snow, 2 ice, 0 neither.
int winterGround(dv3 feet) {
    int x = (int)std::floor(feet.x), y = (int)std::floor(feet.y - 0.05), z = (int)std::floor(feet.z);
    BlockId b = W.get(x, y, z);
    if (b == B_ICE || b == B_PACKED_ICE || b == B_BLUE_ICE || seasonIce(x, y, z)) return 2;
    if (b == B_SNOW) return 1;
    if (snowyGroundBlock(b)) {
        BlockId up = W.get(x, y + 1, z);
        if (solidBlock(up) || isLiquid(up)) return 0;
        bool sn = false;
        chunkSeason(x, z, &sn, nullptr);
        return sn ? 1 : 0;
    }
    return 0;
}
// Walking speed in snow (snowshoes undo it).
float winterMoveMul(int ground) {
    if (ground == 1 && !wornTag("snowshoes")) return 0.75f;
    return 1.0f;
}
// How well your feet grip: ice is slippery without crampons (a fraction of the usual grip).
float winterGrip(int ground) {
    if (ground == 2 && !wornTag("crampons")) return 0.18f;
    return 1.0f;
}
// Berries in season here: summer and autumn, and all year in the warm lands.
bool berriesInSeason(int x, int y, int z) {
    Gen::Season se = W.gen.seasonAt((float)x, (float)z, (float)y, g_yearT);
    return se.tempBase > 0.66f || se.season == Gen::SEASON_SUMMER || se.season == Gen::SEASON_AUTUMN;
}

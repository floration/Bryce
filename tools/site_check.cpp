// For each rare site kind (hot spring, geyser, tar pit, natural reactor, kimberlite pipe, spodumene pegmatite,
// borax playa): the nearest one to the spawn (Gen::findSite), then the chunks around it generated for real and
// searched for its signature block. Prints one line per kind; exits 1 if any is missing.
// Usage: site_check <seed> [max distance, 64000]
#include "voxel.h"
#include "blocks.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>

int main(int argc, char** argv) {
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    float maxD = argc > 2 ? (float)atof(argv[2]) : 64000.0f;
    VoxelWorld W;
    W.reset(seed);
    v3 sp = W.gen.spawnPoint();
    static const uint8_t SIG[Gen::SITE_COUNT] = {B_HOT_WATER, B_GEYSER, B_TAR_POOL, B_REACTOR_ORE, B_DIAMOND_GRAVEL, B_SPODUMENE, B_BORAX};
    int bad = 0;
    for (int k = 0; k < Gen::SITE_COUNT; k++) {
        int x, y, z;
        if (!W.gen.findSite(k, sp.x, sp.z, maxD, x, y, z)) { printf("%-20s none within %.0f\n", Gen::siteName(k), maxD); bad++; continue; }
        // search the generated blocks around it (a box sized to the kind)
        int R = k == Gen::SITE_REACTOR ? 20 : k == Gen::SITE_KIMBERLITE ? 400 : k >= Gen::SITE_SPODUMENE ? 90 : 10;
        int ylo = k == Gen::SITE_KIMBERLITE ? y - 300 : y - (k >= Gen::SITE_REACTOR ? 60 : 6), yhi = k == Gen::SITE_KIMBERLITE ? y : y + 60;
        long n = 0; int fx = 0, fy = 0, fz = 0;
        int st = R > 100 ? 3 : 1;
        for (int dz = -R; dz <= R; dz += st)
            for (int dx = -R; dx <= R; dx += st)
                for (int yy = ylo; yy <= yhi; yy++)
                    if (W.get(x + dx, yy, z + dz) == SIG[k]) { if (!n) { fx = x + dx; fy = yy; fz = z + dz; } n++; }
        printf("%-20s at %d %d %d (%.0f from spawn): %s %ld%s", Gen::siteName(k), x, y, z, std::hypot(x - sp.x, z - sp.z), BLOCKS[SIG[k]].name, n, n ? "" : "  MISSING");
        if (n) printf(" (first at %d %d %d)", fx, fy, fz);
        printf("\n");
        if (!n) bad++;
        W.reset(seed);  // (free the chunks)
    }
    return bad ? 1 : 0;
}

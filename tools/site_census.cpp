// Every special site kind (hot springs, geysers, tar pits, reactor ore, mineral sites, and the rare natural sights:
// dinosaur, whale and mammoth skeletons, ammonite beds, meteorites, giant crystals, arches, giant and lightning-struck
// trees, petrified logs, amber, erratics) through Gen::findSite: the nearest one to the spawn within the radius,
// flagged MISSING if there is none. Prints a spots file line for tools\biomeshots.ps1 too ("name x z y").
// Usage: site_census <seed> [radius blocks, 64000] [spots out file]
#include "voxel.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    float R = argc > 2 ? (float)atof(argv[2]) : 64000;
    FILE* spots = argc > 3 ? fopen(argv[3], "w") : nullptr;
    v3 sp = g.spawnPoint();
    int missing = 0;
    printf("seed %u, spawn %d %d, sites within %.0f km\n", g.seed, (int)sp.x, (int)sp.z, R / 1000);
    for (int k = 0; k < Gen::SITE_COUNT; k++) {
        int x, y, z;
        bool ok = g.findSite(k, sp.x, sp.z, R, x, y, z);
        if (!ok) { printf("  %-26s MISSING\n", Gen::siteName(k)); missing++; continue; }
        printf("  %-26s %6.1f km  at %d %d %d\n", Gen::siteName(k), std::hypot(x - sp.x, z - sp.z) / 1000, x, y, z);
        if (spots) {
            std::string n = Gen::siteName(k);
            for (auto& c : n) if (c == ' ' || c == '/') c = '_';
            int top = (int)std::floor(g.height((float)x, (float)z));
            fprintf(spots, "%s %d %d %d\n", n.c_str(), x, z, std::max(top, y) + 30);
        }
    }
    printf("%d of %d site kinds present\n", Gen::SITE_COUNT - missing, Gen::SITE_COUNT);
    fflush(stdout);
    if (spots) fclose(spots);
    return 0;
}

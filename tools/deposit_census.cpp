// Deposit bodies within 128 km of the spawn, straight from the generator's own body lists (it includes gen.cpp to
// reach depIn): for every deposit kind, how many bodies exist in rings 0-8, 8-32, 32-64 and 64-128 km, and how far
// the nearest one is. Sampling chunks misses rare bodies; this counts every one.
// Usage: deposit_census <seed> [radius km, 128]
#include "../src/gen.cpp"
#include <cstdio>
#include <cstdlib>
#include <string>

static const char* KIND_NAME[DK_COUNT] = {
    "gold lode", "silver vein", "ultramafic body", "nickel sulfide", "nickel laterite", "scheelite", "wolframite",
    "bauxite cap", "bauxite (karst)", "magnesite", "manganese", "pegmatite (Li, mica, feldspar)", "carbonatite (REE, Nb)",
    "uranium front", "kaolin", "silica sand", "garnet schist", "graphite", "evaporite (salt, potash, gypsum)",
    "playa (borax, trona)", "phosphorite", "fluorite vein", "native sulfur", "kimberlite (diamond)", "oil reservoir",
    "gas reservoir (He)", "brine", "hot rock", "dolostone", "REE clay", "deep iron", "deep copper", "deep nickel",
    "deep REE", "deep tin/tungsten", "fireclay"};

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    float R = (argc > 2 ? atof(argv[2]) : 128) * 1000;
    v3 sp = g.spawnPoint();
    const float ring[5] = {0, 8000, 32000, 64000, 1e9f};
    printf("seed %u, spawn %d %d; deposit bodies within %.0f km\n", g.seed, (int)sp.x, (int)sp.z, R / 1000);
    printf("%-34s %8s %8s %8s %8s %10s  %s\n", "kind", "0-8km", "8-32", "32-64", "64-128", "nearest", "depth of nearest");
    int missing = 0;
    for (int k = 0; k < DK_COUNT; k++) {
        float cell = DEP[k].cell;
        int c0x = (int)std::floor((sp.x - R) / cell), c1x = (int)std::floor((sp.x + R) / cell);
        int c0z = (int)std::floor((sp.z - R) / cell), c1z = (int)std::floor((sp.z + R) / cell);
        long n[4] = {};
        float best = 1e9f;
        int bestDepth = 0;
        for (int cz = c0z; cz <= c1z; cz++)
            for (int cx = c0x; cx <= c1x; cx++) {
                float px = (cx + 0.5f) * cell, pz = (cz + 0.5f) * cell;
                if ((px - sp.x) * (px - sp.x) + (pz - sp.z) * (pz - sp.z) > (R + cell) * (R + cell)) continue;
                DepBody b = depIn(g, k, cx, cz);
                if (!b.ok) continue;
                float d = std::sqrt((b.x - sp.x) * (b.x - sp.x) + (b.z - sp.z) * (b.z - sp.z));
                if (d > R) continue;
                int r = 0;
                while (r < 3 && d >= ring[r + 1]) r++;
                n[r]++;
                if (d < best) { best = d; bestDepth = (int)(b.surf - b.y); }
            }
        bool none = !(n[0] + n[1] + n[2] + n[3]);
        missing += none;
        printf("%-34s %8ld %8ld %8ld %8ld %9.1fkm  %s\n", KIND_NAME[k], n[0], n[1], n[2], n[3], none ? 0.0f : best / 1000,
               none ? "MISSING" : (std::to_string(bestDepth) + " blocks down").c_str());
    }
    printf("%d of %d deposit kinds have at least one body within %.0f km\n", DK_COUNT - missing, DK_COUNT, R / 1000);
    return 0;
}

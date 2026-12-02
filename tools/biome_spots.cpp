// Finds one good example spot of each biome near the spawn, for biome screenshots (tools\biomeshots.ps1):
// the nearest place where the biome covers a patch about 200 blocks across on dry land. Prints, per biome:
// <index> <name> <x> <z> <highest ground within 120 blocks>, or "<index> <name> none".
// Usage: biome_spots <seed> [search radius blocks, 12000]
#include "voxel.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int R = argc > 2 ? atoi(argv[2]) : 12000;
    v3 sp = g.spawnPoint();
    const char* names[10] = {"meadow", "forest", "taiga", "heath", "marsh", "savanna", "desert", "tundra", "warm_forest", "mushroom"};
    auto biomeAt = [&](float x, float z, bool& dry) {
        float h = g.height(x, z);
        int gr = (int)std::floor(h);
        dry = g.waterTop((int)std::floor(x), (int)std::floor(z), gr) < gr;
        return g.biome(x, z, h);
    };
    for (int b = 0; b < 10; b++) {
        bool found = false;
        // rings outward from the spawn, 64 blocks apart
        for (int r = 0; r <= R && !found; r += 64) {
            int steps = std::max(1, (int)(2 * 3.14159f * r / 64));
            for (int s = 0; s < steps && !found; s++) {
                float a = s * 6.28318f / steps;
                float x = sp.x + std::cos(a) * r, z = sp.z + std::sin(a) * r;
                bool dry;
                if (biomeAt(x, z, dry) != b || !dry) continue;
                // the whole patch: a 5x5 grid 50 apart, mostly this biome and dry
                int ok = 0;
                for (int j = -2; j <= 2; j++)
                    for (int i = -2; i <= 2; i++) {
                        bool d;
                        if (biomeAt(x + i * 50, z + j * 50, d) == b && d) ok++;
                    }
                if (ok < 22) continue;
                float top = -1e9f;
                for (int j = -12; j <= 12; j++)
                    for (int i = -12; i <= 12; i++) top = std::max(top, g.height(x + i * 10, z + j * 10));
                printf("%d %s %d %d %d\n", b, names[b], (int)x, (int)z, (int)std::ceil(top));
                fflush(stdout);
                found = true;
            }
        }
        if (!found) printf("%d %s none\n", b, names[b]);
    }
    return 0;
}

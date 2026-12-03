// Every creature of the roster: can it spawn anywhere in the area around the spawn? Samples surface spots on a
// grid (dry ground and the water over it) at four times of year and three times of day through Gen::spawnSpecies,
// and the underground kinds through Gen::spawnCave at depths every 200 blocks; counts how often each kind is offered and where the
// nearest spot is. Flags any kind never offered.
// Usage: mob_census <seed> [half-size blocks, 65536] [step blocks, 512]
#include "voxel.h"
#include "biomes.h"
#include "mob_data.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int half = argc > 2 ? atoi(argv[2]) : 65536, step = argc > 3 ? atoi(argv[3]) : 512;
    v3 sp = g.spawnPoint();
    int n = 2 * half / step;
    unsigned T = std::max(1u, std::thread::hardware_concurrency());
    const float YEARS[4] = {0.0f, 0.25f, 0.5f, 0.75f}, TODS[3] = {0.5f, 0.24f, 0.95f};
    struct Acc { std::vector<long> c; std::vector<float> best; std::vector<int> bx, bz; };
    std::vector<Acc> acc(T);
    std::vector<std::thread> th;
    for (unsigned t = 0; t < T; t++)
        th.emplace_back([&, t] {
            Acc& a = acc[t];
            a.c.assign(SPECIES_N, 0); a.best.assign(SPECIES_N, 1e30f); a.bx.assign(SPECIES_N, 0); a.bz.assign(SPECIES_N, 0);
            for (int j = t; j < n; j += T)
                for (int i = 0; i < n; i++) {
                    int x = (int)(sp.x - half + (i + 0.5f) * step), z = (int)(sp.z - half + (j + 0.5f) * step);
                    int h = (int)std::floor(g.height((float)x, (float)z));
                    float d = (x - sp.x) * (x - sp.x) + (z - sp.z) * (z - sp.z);
                    for (float yt : YEARS)
                        for (float tod : TODS) {
                            Gen::SpawnOption o[8];
                            int k = g.spawnSpecies(x, h + 1, z, yt, tod, o, 8);
                            for (int q = 0; q < k; q++) {
                                int s = o[q].mob;
                                if (s >= SPECIES_N) continue;
                                a.c[s]++;
                                if (d < a.best[s]) { a.best[s] = d; a.bx[s] = x; a.bz[s] = z; }
                            }
                        }
                    // a few depths below: the cave creatures
                    for (int y = h - 40; y > YMIN + 64; y -= 200) {
                        Gen::SpawnOption o[8];
                        int k = g.spawnCave(x, y, z, 0.5f, 0.5f, o, 8);
                        for (int q = 0; q < k; q++) {
                            int s = o[q].mob;
                            if (s >= SPECIES_N) continue;
                            a.c[s]++;
                            if (d < a.best[s]) { a.best[s] = d; a.bx[s] = x; a.bz[s] = z; }
                        }
                    }
                }
        });
    for (auto& x : th) x.join();
    printf("seed %u, %d km square around the spawn, a spot every %d blocks, 4 seasons x 3 times of day\n", g.seed, 2 * half / 1000, step);
    int missing = 0;
    for (int s = 0; s < SPECIES_N; s++) {
        long c = 0; float best = 1e30f; int bx = 0, bz = 0;
        for (auto& a : acc) { c += a.c[s]; if (a.best[s] < best) { best = a.best[s]; bx = a.bx[s]; bz = a.bz[s]; } }
        if (!c) { printf("  %-28s MISSING\n", SPECIES[s].name); missing++; }
        else printf("  %-28s %8ld offers, nearest %6.1f km at %d %d\n", SPECIES[s].name, c, std::sqrt(best) / 1000, bx, bz);
    }
    printf("%d of %d roster species (surface and underground) can spawn in the area\n", SPECIES_N - missing, SPECIES_N);
    fflush(stdout);
    return missing ? 1 : 0;
}

// Every biome in the area around the spawn: its share of samples, how many 16x16 chunks (by sample) it covers, and
// the nearest spot, flagging any biome with no chunk at all. Rule: every biome exists in at least one chunk within
// the 128 km x 128 km square around the spawn.
// Samples one point per chunk on a grid (every <step> blocks; 16 = every chunk, slow; 64 default).
// Usage: biome_census <seed> [half-size blocks, 65536] [step blocks, 64]
#include "voxel.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int half = argc > 2 ? atoi(argv[2]) : 65536, step = argc > 3 ? atoi(argv[3]) : 64;
    v3 sp = g.spawnPoint();
    int n = 2 * half / step;
    unsigned T = std::max(1u, std::thread::hardware_concurrency());
    struct Acc { std::vector<long> cnt; std::vector<float> best; std::vector<int> bx, bz; };
    std::vector<Acc> acc(T);
    std::vector<std::thread> th;
    for (unsigned t = 0; t < T; t++)
        th.emplace_back([&, t] {
            Acc& a = acc[t];
            a.cnt.assign(BI_COUNT, 0); a.best.assign(BI_COUNT, 1e30f); a.bx.assign(BI_COUNT, 0); a.bz.assign(BI_COUNT, 0);
            for (int j = t; j < n; j += T)
                for (int i = 0; i < n; i++) {
                    float x = sp.x - half + (i + 0.5f) * step, z = sp.z - half + (j + 0.5f) * step;
                    int b = g.biome(x, z, g.height(x, z));
                    if (b < 0 || b >= BI_COUNT) continue;
                    a.cnt[b]++;
                    float d = (x - sp.x) * (x - sp.x) + (z - sp.z) * (z - sp.z);
                    if (d < a.best[b]) { a.best[b] = d; a.bx[b] = (int)x; a.bz[b] = (int)z; }
                }
        });
    for (auto& x : th) x.join();
    long total = (long)n * n;
    int missing = 0;
    printf("seed %u, %d x %d km square around spawn %d %d, a sample every %d blocks (%ld samples)\n", g.seed, 2 * half / 1000,
           2 * half / 1000, (int)sp.x, (int)sp.z, step, total);
    printf("%-22s %9s %12s %10s  %s\n", "biome", "share", "chunks(est)", "nearest", "at");
    for (int b = 0; b < BI_COUNT; b++) {
        long c = 0; float best = 1e30f; int bx = 0, bz = 0;
        for (auto& a : acc) { c += a.cnt[b]; if (a.best[b] < best) { best = a.best[b]; bx = a.bx[b]; bz = a.bz[b]; } }
        double chunks = (double)c * step * step / 256.0;
        if (!c) { missing++; printf("%-22s %9s %12s %10s  MISSING\n", biomeDef(b).name, "0", "0", "-"); continue; }
        printf("%-22s %8.3f%% %12.0f %8.1fkm  %d %d\n", biomeDef(b).name, 100.0 * c / total, chunks, std::sqrt(best) / 1000, bx, bz);
    }
    printf("%d of %d biomes present (%s)\n", BI_COUNT - missing, BI_COUNT, missing ? "FAIL" : "all present");
    return missing ? 1 : 0;
}

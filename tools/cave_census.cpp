// Underground biomes (cave themes) around the spawn: each theme's share of the underground by depth band, and its
// nearest point, flagging any theme missing from the 128 km square. Samples Gen::caveTheme on a 3D grid below the
// ground (the theme of the rock there, whether or not a cave is open at that point).
// Usage: cave_census <seed> [half-size blocks, 65536] [xz step, 256] [y step, 32]
#include "voxel.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int half = argc > 2 ? atoi(argv[2]) : 65536, step = argc > 3 ? atoi(argv[3]) : 256, ys = argc > 4 ? atoi(argv[4]) : 32;
    v3 sp = g.spawnPoint();
    const int NB = 4;  // depth bands under the ground: 0-300, 300-1000, 1000-2000, 2000+
    const char* BN[NB] = {"0-300", "300-1000", "1000-2000", "2000+"};
    int n = 2 * half / step;
    unsigned T = std::max(1u, std::thread::hardware_concurrency());
    struct Acc { std::vector<long> c; std::vector<float> best; std::vector<int> bx, by, bz; long tot[NB] = {}; };
    std::vector<Acc> acc(T);
    std::vector<std::thread> th;
    for (unsigned t = 0; t < T; t++)
        th.emplace_back([&, t] {
            Acc& a = acc[t];
            a.c.assign(Gen::CT_N * NB, 0); a.best.assign(Gen::CT_N, 1e30f); a.bx.assign(Gen::CT_N, 0); a.by.assign(Gen::CT_N, 0); a.bz.assign(Gen::CT_N, 0);
            for (int j = t; j < n; j += T)
                for (int i = 0; i < n; i++) {
                    float x = sp.x - half + (i + 0.5f) * step, z = sp.z - half + (j + 0.5f) * step;
                    int ground = (int)std::floor(g.height(x, z));
                    for (int y = ground - 8; y > YMIN + 8; y -= ys) {
                        int d = ground - y, b = d < 300 ? 0 : d < 1000 ? 1 : d < 2000 ? 2 : 3;
                        int th = g.caveTheme((int)x, y, (int)z);
                        if (th < 0 || th >= Gen::CT_N) continue;
                        a.c[th * NB + b]++; a.tot[b]++;
                        float dd = (x - sp.x) * (x - sp.x) + (z - sp.z) * (z - sp.z);
                        if (dd < a.best[th]) { a.best[th] = dd; a.bx[th] = (int)x; a.by[th] = y; a.bz[th] = (int)z; }
                    }
                }
        });
    for (auto& x : th) x.join();
    long tot[NB] = {};
    for (auto& a : acc) for (int b = 0; b < NB; b++) tot[b] += a.tot[b];
    printf("seed %u, %d km square around the spawn, xz every %d, y every %d\n", g.seed, 2 * half / 1000, step, ys);
    printf("%-26s", "cave type");
    for (int b = 0; b < NB; b++) printf(" %10s", BN[b]);
    printf(" %9s  %s\n", "nearest", "at (x y z)");
    int missing = 0;
    for (int t = 0; t < Gen::CT_N; t++) {
        long c[NB] = {}, all = 0; float best = 1e30f; int bx = 0, by = 0, bz = 0;
        for (auto& a : acc) { for (int b = 0; b < NB; b++) c[b] += a.c[t * NB + b]; if (a.best[t] < best) { best = a.best[t]; bx = a.bx[t]; by = a.by[t]; bz = a.bz[t]; } }
        for (int b = 0; b < NB; b++) all += c[b];
        printf("%-26s", Gen::caveThemeName(t));
        for (int b = 0; b < NB; b++) printf(" %9.3f%%", tot[b] ? 100.0 * c[b] / tot[b] : 0.0);
        if (!all) { printf(" %9s  MISSING\n", "-"); missing++; continue; }
        printf(" %7.1fkm  %d %d %d\n", std::sqrt(best) / 1000, bx, by, bz);
    }
    printf("%d of %d cave types present\n", Gen::CT_N - missing, Gen::CT_N);
    fflush(stdout);
    return 0;
}

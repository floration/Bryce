// Surface-type census for Bryce world gen: mountain / hilly / flat / water shares and the share of land in each
// biome, over a square centred on the spawn (or on CENTER=x,z). Run after every world-gen test (tools\viewshots.ps1
// does). Usage: terrain_stats <seed> [half-size blocks, 8192] [step blocks, 16]
#include "voxel.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <algorithm>

int main(int argc, char** argv) {
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int half = argc > 2 ? atoi(argv[2]) : 8192;    // half-size of the sampled square, blocks
    int step = argc > 3 ? atoi(argv[3]) : 16;      // grid spacing, blocks
    Gen g; g.seed = seed;
    v3 sp = g.spawnPoint();
    int CX = (int)sp.x, CZ = (int)sp.z;
    const char* cc = getenv("CENTER"); if (cc) sscanf(cc, "%d,%d", &CX, &CZ);
    int n = 2 * half / step + 1;
    std::vector<float> H(n * n);
    std::vector<int> wet(n * n);
    std::vector<int> bio(n * n);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            int x = CX - half + i * step, z = CZ - half + j * step;
            float h = g.height((float)x, (float)z);
            int gr = (int)std::floor(h);
            H[j * n + i] = h;
            wet[j * n + i] = g.waterTop(x, z, gr) >= gr ? 1 : 0;
            bio[j * n + i] = g.biome((float)x, (float)z, h);
        }
    // local relief: max - min height within +-R samples (R*step blocks), land only
    int R = std::max(1, 48 / step);  // ~96-block window
    long cnt[6] = {0};  // 0 ocean, 1 lake/river, 2 flat, 3 hilly, 4 mountainous
    long bc[10] = {0}; long land = 0;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            int k = j * n + i;
            float h = H[k];
            if (wet[k]) { cnt[h < SEA ? 0 : 1]++; continue; }
            land++; bc[bio[k]]++;
            float lo = 1e9f, hi = -1e9f;
            for (int dj = -R; dj <= R; dj++)
                for (int di = -R; di <= R; di++) {
                    int a = i + di, b = j + dj;
                    if (a < 0 || b < 0 || a >= n || b >= n) continue;
                    float v = H[b * n + a]; lo = std::min(lo, v); hi = std::max(hi, v);
                }
            float rel = hi - lo;
            if (h > 200 || rel > 80) cnt[4]++;
            else if (rel > 20) cnt[3]++;
            else cnt[2]++;
        }
    double tot = (double)n * n;
    printf("seed %u, spawn %d %d %d; %dx%d blocks around %d,%d, every %d blocks (%d samples)\n", seed, (int)sp.x, (int)sp.y, (int)sp.z, 2 * half, 2 * half, CX, CZ, step, n * n);
    printf("ocean/sea %.1f%%  lakes/rivers %.1f%%  flat %.1f%%  hilly %.1f%%  mountainous %.1f%%\n",
           100 * cnt[0] / tot, 100 * cnt[1] / tot, 100 * cnt[2] / tot, 100 * cnt[3] / tot, 100 * cnt[4] / tot);
    const char* bn[10] = {"meadow", "forest", "taiga", "heath", "marsh", "savanna", "desert", "tundra", "warm forest", "mushroom"};
    printf("climate biomes (share of land):");
    for (int b = 0; b < 10; b++) printf(" %s %.1f%%", bn[b], land ? 100.0 * bc[b] / land : 0.0);
    printf("\n");
    return 0;
}

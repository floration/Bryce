// Surface cover census: what the top block of dry land is (bare rock, gravel, grass, sand, snow/ice, ...) over a
// square around the spawn, from the real chunk generator (Gen::column), sampling one chunk in every few.
// Usage: surface_stats <seed> [half-size blocks, 8192] [chunk step, 4]
#include "voxel.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <map>
#include <algorithm>
#include <string>

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int half = argc > 2 ? atoi(argv[2]) : 8192, step = argc > 3 ? atoi(argv[3]) : 4;
    v3 sp = g.spawnPoint();
    int c0x = (int)std::floor((sp.x - half) / CS), c1x = (int)std::floor((sp.x + half) / CS);
    int c0z = (int)std::floor((sp.z - half) / CS), c1z = (int)std::floor((sp.z + half) / CS);
    long land = 0, cliff = 0, rock = 0, gravel = 0, grass = 0, sand = 0, cold = 0, other = 0;
    std::map<int, long> rockKinds;
    for (int cz = c0z; cz <= c1z; cz += step)
        for (int cx = c0x; cx <= c1x; cx += step) {
            Chunk c;
            c.cx = cx; c.cz = cz;
            g.column(c);
            for (int ci = 0; ci < CS * CS; ci++) {
                auto& k = c.col[ci];
                if (k.water >= k.ground) continue;  // (under water)
                land++;
                BlockId t = k.top;
                int lx = ci % CS, lz = ci / CS, slope = 0;
                const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& d : D) {
                    int ax = lx + d[0], az = lz + d[1];
                    if (ax < 0 || az < 0 || ax >= CS || az >= CS) continue;
                    slope = std::max(slope, std::abs(c.col[az * CS + ax].ground - k.ground));
                }
                if ((isRock(t) || t == B_GRAVEL || t == B_COBBLE) && slope >= 3) { cliff++; continue; }
                if (isRock(t)) { rock++; rockKinds[t]++; }
                else if (t == B_GRAVEL || t == B_COBBLE) gravel++;
                else if (t == B_GRASS || t == B_DIRT) grass++;
                else if (t == B_SAND) sand++;
                else if (t == B_SNOW || t == B_ICE || t == B_PACKED_ICE) cold++;
                else other++;
            }
        }
    auto pc = [&](long n) { return land ? 100.0 * n / land : 0.0; };
    printf("seed %u, surface of dry land within %d blocks of spawn %d %d (every %d chunks):\n", g.seed, half, (int)sp.x, (int)sp.z, step);
    printf("steep rock faces %.1f%%  bare rock on gentle ground %.1f%%  gravel %.1f%%  (rock + gravel %.1f%%)  grass/dirt %.1f%%  sand %.1f%%  snow/ice %.1f%%  other %.1f%%\n",
           pc(cliff), pc(rock), pc(gravel), pc(rock + gravel), pc(grass), pc(sand), pc(cold), pc(other));
    printf("rock kinds:");
    for (auto& [b, n] : rockKinds) printf(" %s %.1f%%", BLOCKS[b].name, pc(n));
    printf("\n");
    return 0;
}

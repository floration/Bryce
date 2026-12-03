// Every ore and resource as a percent of ALL blocks (air included) at each Y, over a square around the spawn, from
// whole chunk columns of the real generator (random chunks inside the square). Writes a CSV: y_bin, then one column
// per block kind found, values in percent of all blocks in that Y bin.
// Usage: ore_by_y <seed> <out.csv> [square size blocks, 16384] [chunks, 160] [Y bin, 16]
#include "voxel.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <map>
#include <vector>
#include <string>

static bool isResource(BlockId b) {
    if (isOre(b)) return true;
    switch (b) {
    case B_AIR: case B_WATER: case B_STONE: case B_DIRT: case B_GRASS: case B_SAND: case B_GRAVEL: case B_SNOW: case B_BEDROCK:
    case B_GRANITE: case B_LIMESTONE: case B_SANDSTONE: case B_SLATE: case B_BASALT: case B_COBBLE:
        return false;
    default:
        return solidBlock(b) && !isLeaves(b) && !isLog(b);
    }
}

int main(int argc, char** argv) {
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    const char* out = argc > 2 ? argv[2] : "ore_by_y.csv";
    int size = argc > 3 ? atoi(argv[3]) : 16384, nch = argc > 4 ? atoi(argv[4]) : 160, bin = argc > 5 ? atoi(argv[5]) : 16;
    VoxelWorld W;
    W.reset(seed);
    v3 sp = W.gen.spawnPoint();
    int nb = (YMAX - YMIN + bin) / bin;
    std::map<int, std::vector<long>> cnt;
    std::vector<long> total(nb, 0), lava(nb, 0);
    uint32_t h = seed * 2246822519u + 3;
    auto rnd = [&]() { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return (h & 0xFFFFFF) / 16777216.0f; };
    for (int i = 0; i < nch; i++) {
        float x = sp.x + (rnd() - 0.5f) * size, z = sp.z + (rnd() - 0.5f) * size;
        int cx = (int)std::floor(x / CS), cz = (int)std::floor(z / CS);
        Chunk* c = W.chunk(cx, cz, true);
        for (int si = 0; si < NSEC; si++) {
            Section* sec = W.section(*c, si);
            for (int ly = 0; ly < SH; ly++) {
                int y = YMIN + si * SH + ly, yb = (y - YMIN) / bin;
                if (yb < 0 || yb >= nb) continue;
                total[yb] += CS * CS;
                if (!sec) continue;
                if (sec->isUniform()) {
                    BlockId u = sec->uniform;
                    if (isResource(u)) { auto& v = cnt[u]; if (v.empty()) v.assign(nb, 0); v[yb] += CS * CS; }
                    continue;
                }
                for (int lz = 0; lz < CS; lz++)
                    for (int lx = 0; lx < CS; lx++) {
                        BlockId b = sec->get(lx, ly, lz);
                        if (!isResource(b)) continue;
                        auto& v = cnt[b];
                        if (v.empty()) v.assign(nb, 0);
                        v[yb]++;
                    }
            }
        }
        std::vector<int> freed;
        W.unloadFar(INT32_MIN / 2, INT32_MIN / 2, 0, freed);
        fprintf(stderr, "\rchunk %d/%d", i + 1, nch);
    }
    fprintf(stderr, "\n");
    FILE* f = fopen(out, "w");
    fprintf(f, "y");
    for (auto& [b, v] : cnt) fprintf(f, ",%s", BLOCKS[b].name);
    fprintf(f, "\n");
    for (int yb = nb - 1; yb >= 0; yb--) {
        fprintf(f, "%d", YMIN + yb * bin);
        for (auto& [b, v] : cnt) fprintf(f, ",%.6f", total[yb] ? 100.0 * v[yb] / total[yb] : 0.0);
        fprintf(f, "\n");
    }
    fclose(f);
    printf("seed %u, %d chunks in a %d x %d square around spawn %d %d, Y bins of %d -> %s (%zu kinds)\n", seed, nch, size, size,
           (int)sp.x, (int)sp.z, bin, out, cnt.size());
    return 0;
}

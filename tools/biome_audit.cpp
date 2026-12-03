// Biome distinctness audit: for each biome, the nearest patch to the spawn where it covers a 3x3-chunk area,
// generated for real; what its surface is made of (top block, the cover on it, logs and leaves). Then flags pairs
// of biomes whose surface mixes are nearly the same (they'd look alike in the game).
// Writes a CSV of every biome's mix (build\biome_audit.csv) and prints the look-alike pairs.
// Usage: biome_audit <seed> [search radius blocks, 40000] [similarity to flag, 0.85]
#include "voxel.h"
#include "biomes.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int R = argc > 2 ? atoi(argv[2]) : 40000;
    float flag = argc > 3 ? (float)atof(argv[3]) : 0.85f;
    VoxelWorld W;
    W.reset(seed);
    Gen& g = W.gen;
    v3 sp = g.spawnPoint();
    // nearest spot of each biome whose 3x3 chunks are mostly that biome
    std::vector<int> sx(BI_COUNT, 0), sz(BI_COUNT, 0);
    std::vector<bool> got(BI_COUNT, false);
    int left = BI_COUNT;
    for (int r = 0; r <= R && left; r += 64) {
        int steps = std::max(1, (int)(6.2832f * r / 64));
        for (int s = 0; s < steps && left; s++) {
            float a = s * 6.2832f / steps, x = sp.x + r * std::cos(a), z = sp.z + r * std::sin(a);
            int b = g.biome(x, z, g.height(x, z));
            if (b < 0 || b >= BI_COUNT || got[b]) continue;
            int same = 0;
            for (int j = -1; j <= 1; j++)
                for (int i = -1; i <= 1; i++) same += g.biome(x + i * 16, z + j * 16, g.height(x + i * 16, z + j * 16)) == b;
            if (same < 6) continue;
            got[b] = true; left--; sx[b] = (int)x; sz[b] = (int)z;
        }
    }
    // the surface mix: top block, cover above it, and tree blocks, over the 3x3 chunks
    std::vector<std::map<int, double>> mix(BI_COUNT);
    for (int b = 0; b < BI_COUNT; b++) {
        if (!got[b]) continue;
        int ccx = (int)std::floor(sx[b] / 16.0), ccz = (int)std::floor(sz[b] / 16.0);
        long n = 0;
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) W.chunk(ccx + dx, ccz + dz, true);
        for (int z = ccz * 16 - 16; z < ccz * 16 + 32; z++)
            for (int x = ccx * 16 - 16; x < ccx * 16 + 32; x++) {
                int top = W.topSolid(x, z);
                BlockId t = W.get(x, top, z), c = W.get(x, top + 1, z);
                if (isLeaves(t) || isLog(t)) {  // a tree: count it, then find the ground under it
                    mix[b][1000 + t] += 1;
                    int y = top;
                    while (y > top - 40 && (isLeaves(W.get(x, y, z)) || isLog(W.get(x, y, z)) || !solidBlock(W.get(x, y, z)))) y--;
                    t = W.get(x, y, z); c = W.get(x, y + 1, z);
                }
                mix[b][t] += 1;
                if (c != B_AIR) mix[b][500 + c] += 1;
                n++;
            }
        for (auto& [k, v] : mix[b]) v /= n;
        std::vector<int> freed;
        W.unloadFar(INT32_MIN / 2, INT32_MIN / 2, 0, freed);
        fprintf(stderr, "\r%d/%d", b + 1, BI_COUNT);
    }
    fprintf(stderr, "\n");
    auto name = [](int k) {
        std::string s = k >= 1000 ? "tree:" : k >= 500 ? "cover:" : "top:";
        int id = k >= 1000 ? k - 1000 : k >= 500 ? k - 500 : k;
        return s + (id < B_COUNT ? BLOCKS[id].name : "?");
    };
    FILE* f = fopen("build/biome_audit.csv", "w");
    fprintf(f, "biome,x,z,mix\n");
    for (int b = 0; b < BI_COUNT; b++) {
        std::vector<std::pair<double, int>> v;
        for (auto& [k, w] : mix[b]) v.push_back({w, k});
        std::sort(v.rbegin(), v.rend());
        fprintf(f, "\"%s\",%d,%d,\"", biomeDef(b).name, sx[b], sz[b]);
        for (size_t i = 0; i < v.size() && i < 8; i++) fprintf(f, "%s %.0f%%; ", name(v[i].second).c_str(), v[i].first * 100);
        fprintf(f, "\"\n");
    }
    fclose(f);
    // similarity: overlap of the mixes (sum of min shares over the top+cover+tree keys, normalised)
    auto sim = [&](int a, int b) {
        double s = 0, ta = 0, tb = 0;
        for (auto& [k, w] : mix[a]) { ta += w; auto it = mix[b].find(k); if (it != mix[b].end()) s += std::min(w, it->second); }
        for (auto& [k, w] : mix[b]) tb += w;
        return s / std::max(1e-9, std::max(ta, tb));
    };
    int pairs = 0, notFound = 0;
    std::vector<int> partners(BI_COUNT, 0);
    printf("look-alike pairs (surface mix overlap >= %.0f%%):\n", flag * 100);
    for (int a = 0; a < BI_COUNT; a++) {
        if (!got[a]) { notFound++; continue; }
        for (int b = a + 1; b < BI_COUNT; b++) {
            if (!got[b]) continue;
            double s = sim(a, b);
            if (s >= flag) { printf("  %3.0f%%  %s  ~  %s\n", s * 100, biomeDef(a).name, biomeDef(b).name); pairs++; partners[a]++; partners[b]++; }
        }
    }
    int distinct = 0;
    for (int b = 0; b < BI_COUNT; b++) distinct += got[b] && !partners[b];
    printf("%d biomes audited (%d with no 3x3-chunk patch within %d blocks), %d look-alike pairs; %d biomes distinct from all others\n",
           BI_COUNT - notFound, notFound, R, pairs, distinct);
    return 0;
}

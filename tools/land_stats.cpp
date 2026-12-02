// Buildable land and ruggedness around the spawn, from ground heights on an 8-block grid.
//  - flat: dry ground whose height changes by at most 2 blocks between neighbouring grid points (16 blocks apart
//    across a point), i.e. land you can build on with little levelling
//  - buildable: flat ground in connected areas of at least 64x64 blocks; reports the share of dry land that is
//    buildable, how many such areas there are, the largest one, and the nearest one to the spawn
//  - ruggedness: of 64 straight 1 km walks out from the spawn, how many cross a step of 3+ blocks or water
// Usage: land_stats <seed> [radius blocks, 2048]
#include "voxel.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <algorithm>

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int R = argc > 2 ? atoi(argv[2]) : 2048;
    const int S = 8;  // grid spacing, blocks
    v3 sp = g.spawnPoint();
    int n = 2 * R / S + 1;
    std::vector<float> H(n * n);
    std::vector<char> dry(n * n);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            float x = sp.x - R + i * S, z = sp.z - R + j * S;
            float h = g.height(x, z);
            int gr = (int)std::floor(h);
            H[j * n + i] = h;
            dry[j * n + i] = g.waterTop((int)std::floor(x), (int)std::floor(z), gr) < gr;
        }
    std::vector<char> flat(n * n, 0);
    long land = 0, flatN = 0;
    for (int j = 1; j < n - 1; j++)
        for (int i = 1; i < n - 1; i++) {
            int k = j * n + i;
            if (!dry[k]) continue;
            land++;
            float h = H[k], d = 0;
            d = std::max({std::fabs(H[k + 1] - h), std::fabs(H[k - 1] - h), std::fabs(H[k + n] - h), std::fabs(H[k - n] - h)});
            if (d <= 2.0f) { flat[k] = 1; flatN++; }
        }
    // connected flat areas
    std::vector<int> comp(n * n, -1), stack;
    std::vector<long> sizes;
    std::vector<int> nearest;
    for (int k0 = 0; k0 < n * n; k0++) {
        if (!flat[k0] || comp[k0] >= 0) continue;
        int id = (int)sizes.size();
        long sz = 0;
        int near = 1 << 30;
        stack.push_back(k0);
        comp[k0] = id;
        while (!stack.empty()) {
            int k = stack.back();
            stack.pop_back();
            sz++;
            int i = k % n, j = k / n;
            int dist = (int)std::sqrt((float)((i - n / 2) * (i - n / 2) + (j - n / 2) * (j - n / 2))) * S;
            near = std::min(near, dist);
            const int D[4] = {1, -1, n, -n};
            for (int d : D) {
                int q = k + d;
                if (q < 0 || q >= n * n || !flat[q] || comp[q] >= 0) continue;
                if ((d == 1 || d == -1) && q / n != j) continue;
                comp[q] = id;
                stack.push_back(q);
            }
        }
        sizes.push_back(sz);
        nearest.push_back(near);
    }
    const long minCells = (64 / S) * (64 / S);  // 64x64 blocks
    long buildN = 0, areas = 0, largest = 0;
    int nearestArea = -1;
    for (size_t c = 0; c < sizes.size(); c++) {
        if (sizes[c] < minCells) continue;
        areas++;
        buildN += sizes[c];
        largest = std::max(largest, sizes[c]);
        if (nearestArea < 0 || nearest[c] < nearestArea) nearestArea = nearest[c];
    }
    // ruggedness: straight walks
    int blocked = 0;
    for (int w = 0; w < 64; w++) {
        float a = w * 6.28318f / 64, dx = std::cos(a), dz = std::sin(a);
        float prev = g.height(sp.x, sp.z);
        bool bad = false;
        for (int s = 1; s <= 1000 && !bad; s++) {
            float x = sp.x + dx * s, z = sp.z + dz * s, h = g.height(x, z);
            int gr = (int)std::floor(h);
            if (std::floor(h) - std::floor(prev) >= 3 || g.waterTop((int)std::floor(x), (int)std::floor(z), gr) >= gr) bad = true;
            prev = h;
        }
        blocked += bad;
    }
    double blk = (double)S * S;
    printf("seed %u, within %d blocks of spawn %d %d (grid %d):\n", g.seed, R, (int)sp.x, (int)sp.z, S);
    printf("flat %.1f%% of dry land; buildable (flat areas >= 64x64) %.1f%% of dry land in %ld areas; largest %.0f x %.0f blocks equivalent (%.2f km2); nearest buildable area %d blocks from spawn\n",
           land ? 100.0 * flatN / land : 0.0, land ? 100.0 * buildN / land : 0.0, areas, std::sqrt(largest * blk), std::sqrt(largest * blk), largest * blk / 1e6,
           nearestArea);
    printf("ruggedness: %d of 64 straight 1 km walks from spawn hit a 3+ block step or water\n", blocked);
    return 0;
}

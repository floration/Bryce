// Which block kinds the generator actually makes: every block id counted over whole chunk columns at random
// spots around the spawn (plus one chunk at each biome's nearest spot and each landmark, so rare surface
// things are reached). Lists each block with its count, and every block id never generated (except the ones the
// player makes: stations, planks, cobble). Usage: block_census <seed> [chunks, 300] [square blocks, 32768]
#include "voxel.h"
#include "biomes.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

static bool playerMade(int b) { return b == B_AIR || b == B_PLANKS || b == B_COBBLE || (b >= B_STUDY && b <= B_PINBOARD); }

int main(int argc, char** argv) {
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int nch = argc > 2 ? atoi(argv[2]) : 300, size = argc > 3 ? atoi(argv[3]) : 32768;
    VoxelWorld W;
    W.reset(seed);
    v3 sp = W.gen.spawnPoint();
    std::vector<std::pair<float, float>> spots;
    uint32_t h = seed * 2246822519u + 7;
    auto rnd = [&]() { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return (h & 0xFFFFFF) / 16777216.0f; };
    for (int i = 0; i < nch; i++) spots.push_back({sp.x + (rnd() - 0.5f) * size, sp.z + (rnd() - 0.5f) * size});
    // the nearest spot of each biome (rings out to 24 km, every 128 blocks)
    std::vector<bool> got(BI_COUNT, false);
    int left = BI_COUNT;
    for (int r = 0; r <= 24000 && left; r += 128) {
        int steps = std::max(1, (int)(6.2832f * r / 128));
        for (int s = 0; s < steps && left; s++) {
            float a = s * 6.2832f / steps, x = sp.x + r * std::cos(a), z = sp.z + r * std::sin(a);
            int b = W.gen.biome(x, z, W.gen.height(x, z));
            if (b >= 0 && b < BI_COUNT && !got[b]) { got[b] = true; left--; spots.push_back({x, z}); }
        }
    }
    // landmarks on a 2 km grid out to 16 km
    for (int j = -16000; j <= 16000; j += 2000)
        for (int i = -16000; i <= 16000; i += 2000) {
            Gen::Landmark m = W.gen.landmark(sp.x + i, sp.z + j);
            if (m.kind > 0) spots.push_back({(float)m.x, (float)m.z});
        }
    // the nearest of each special site (springs, tar pits, reactor ore, fossils, meteorites, crystals ...): its chunk
    // and the ring around it
    for (int k = 0; k < Gen::SITE_COUNT; k++) {
        int x, y, z;
        if (!W.gen.findSite(k, sp.x, sp.z, 64000, x, y, z)) continue;
        for (int dz = -16; dz <= 16; dz += 16)
            for (int dx = -16; dx <= 16; dx += 16) spots.push_back({(float)(x + dx), (float)(z + dz)});
    }
    std::vector<long long> cnt(B_COUNT, 0);
    for (size_t k = 0; k < spots.size(); k++) {
        int cx = (int)std::floor(spots[k].first / CS), cz = (int)std::floor(spots[k].second / CS);
        Chunk* c = W.chunk(cx, cz, true);
        for (int si = 0; si < NSEC; si++) {
            Section* sec = W.section(*c, si);
            if (!sec) { cnt[B_AIR] += CS * CS * SH; continue; }
            for (int ly = 0; ly < SH; ly++)
                for (int lz = 0; lz < CS; lz++)
                    for (int lx = 0; lx < CS; lx++) cnt[sec->get(lx, ly, lz)]++;
        }
        std::vector<int> freed;
        W.unloadFar(INT32_MIN / 2, INT32_MIN / 2, 0, freed);
        fprintf(stderr, "\rchunk %zu/%zu", k + 1, spots.size());
    }
    fprintf(stderr, "\n");
    int missing = 0, made = 0;
    printf("seed %u: %zu chunks (%d random in a %d square, plus each biome's nearest spot, the landmarks and the special sites)\n", seed, spots.size(), nch, size);
    for (int b = 0; b < B_COUNT; b++) {
        if (playerMade(b)) continue;
        made++;
        if (cnt[b]) printf("  %-30s %14lld\n", BLOCKS[b].name, cnt[b]);
    }
    printf("never generated:\n");
    for (int b = 0; b < B_COUNT; b++)
        if (!playerMade(b) && !cnt[b]) { printf("  %s\n", BLOCKS[b].name); missing++; }
    printf("%d of %d natural block kinds generated (%d never seen)\n", made - missing, made, missing);
    return 0;
}

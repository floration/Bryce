// Ore and resource census from the real generator: samples whole chunk columns (every section, surface to the
// world floor) on a sparse grid in rings around the spawn and counts every block that is an ore or resource.
// For each kind: share of solid rock by depth band, the nearest sampled occurrence to the spawn, and which rings
// (0-8, 8-32, 32-64, 64-128 km) it was found in, counting only blocks at least 2 under the surface; kinds missing from the rings inside 128 km are flagged.
// Usage: ore_census <seed> [chunks per ring, 24] [deepest Y to scan, -3071]
#include "voxel.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <map>
#include <vector>
#include <algorithm>
#include <string>
#include <cstring>

static bool isResource(uint8_t b) {
    if (isOre(b)) return true;
    // anything that is not plain host rock, soil, air or water counts (so new resource blocks show up here
    // without editing this tool)
    switch (b) {
    case B_AIR: case B_WATER: case B_STONE: case B_DIRT: case B_GRASS: case B_SAND: case B_GRAVEL: case B_SNOW:
        return false;
    default: return !isRock(b) && solidBlock(b);
    }
}

int main(int argc, char** argv) {
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int perRing = argc > 2 ? atoi(argv[2]) : 24;
    int deepest = argc > 3 ? atoi(argv[3]) : YMIN;
    VoxelWorld W;
    W.reset(seed);
    v3 sp = W.gen.spawnPoint();
    const float rings[5] = {0, 8000, 32000, 64000, 128000};
    const int bands[6] = {1024, 0, -64, -256, -1024, YMIN - 1};  // depth bands by Y
    const char* bandName[5] = {"above sea", "0..-64", "-64..-256", "-256..-1024", "below -1024"};
    struct Stat { long n[5] = {}; long ring[4] = {}; float nearest = 1e9f; int nx = 0, ny = 0, nz = 0; };
    std::map<int, Stat> st;
    long solid[5] = {};
    uint32_t h = seed * 2654435761u + 7;
    auto rnd = [&]() { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return (h & 0xFFFFFF) / 16777216.0f; };
    int sampled = 0;
    for (int r = 0; r < 4; r++)
        for (int s = 0; s < perRing; s++) {
            float a = rnd() * 6.28318f, d = std::sqrt(rings[r] * rings[r] + rnd() * (rings[r + 1] * rings[r + 1] - rings[r] * rings[r]));
            float x = sp.x + std::cos(a) * d, z = sp.z + std::sin(a) * d;
            if (!inWorld((int)x, (int)z)) continue;
            int cx = (int)std::floor(x / CS), cz = (int)std::floor(z / CS);
            Chunk* c = W.chunk(cx, cz, true);
            for (int si = 0; si < NSEC; si++) {
                int y0 = YMIN + si * SH;
                if (y0 + SH <= deepest) continue;
                Section* sec = W.section(*c, si);
                if (!sec) continue;
                if (sec->isUniform() && !isResource(sec->uniform) && !solidBlock(sec->uniform)) continue;
                for (int ly = 0; ly < SH; ly++) {
                    int y = y0 + ly;
                    int band = 0;
                    while (band < 5 && !(y <= bands[band] && y > bands[band + 1])) band++;
                    if (band >= 5) continue;
                    for (int lz = 0; lz < CS; lz++)
                        for (int lx = 0; lx < CS; lx++) {
                            uint8_t b = sec->get(lx, ly, lz);
                            if (!solidBlock(b)) continue;
                            if (y >= c->col[lz * CS + lx].ground - 1) continue;  // (underground only: no trees, grass or topsoil)
                            solid[band]++;
                            if (!isResource(b)) continue;
                            Stat& t = st[b];
                            t.n[band]++;
                            t.ring[r]++;
                            int wx = cx * CS + lx, wz = cz * CS + lz;
                            float dd = std::sqrt((wx - sp.x) * (wx - sp.x) + (wz - sp.z) * (wz - sp.z));
                            if (dd < t.nearest) { t.nearest = dd; t.nx = wx; t.ny = y; t.nz = wz; }
                        }
                }
            }
            sampled++;
            W.unloadFar(INT32_MIN / 2, INT32_MIN / 2, 0, *new std::vector<int>());  // (keep memory down)
        }
    printf("seed %u, spawn %d %d; %d chunk columns sampled (%d per ring: 0-8, 8-32, 32-64, 64-128 km), down to Y %d\n",
           seed, (int)sp.x, (int)sp.z, sampled, perRing, deepest);
    printf("%-22s", "resource");
    for (auto& b : bandName) printf(" %12s", b);
    printf(" %10s  %s\n", "nearest", "rings found (0-8/8-32/32-64/64-128 km)");
    for (auto& [b, t] : st) {
        printf("%-22s", BLOCKS[b].name);
        for (int k = 0; k < 5; k++) printf(" %11.4f%%", solid[k] ? 100.0 * t.n[k] / solid[k] : 0.0);
        printf(" %8.0f m  %ld/%ld/%ld/%ld%s\n", t.nearest, t.ring[0], t.ring[1], t.ring[2], t.ring[3],
               (t.ring[0] + t.ring[1] + t.ring[2] + t.ring[3]) == 0 ? "  MISSING" : "");
        printf("%-22s nearest at %d %d %d\n", "", t.nx, t.ny, t.nz);
    }
    // the design catalog: which items have a block in the game, and whether the census found them
    if (FILE* f = fopen("tools/catalog.txt", "r")) {
        char line[512];
        int items = 0, inGame = 0, found = 0;
        printf("\ncatalog check (tools/catalog.txt):\n");
        while (fgets(line, sizeof line, f)) {
            if (line[0] == '#' || !strchr(line, '|')) continue;
            std::string s(line);
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            size_t bar = s.find('|');
            std::string item = s.substr(0, bar), names = s.substr(bar + 1);
            while (!item.empty() && item.back() == ' ') item.pop_back();
            items++;
            bool exists = false;
            float nearest = 1e9f;
            long total = 0;
            size_t p = 0;
            while (p < names.size()) {
                size_t q = names.find(',', p);
                std::string n = names.substr(p, q == std::string::npos ? std::string::npos : q - p);
                while (!n.empty() && n.front() == ' ') n.erase(0, 1);
                while (!n.empty() && n.back() == ' ') n.pop_back();
                for (int b = 0; b < B_COUNT && !n.empty(); b++)
                    if (n == BLOCKS[b].name) {
                        exists = true;
                        auto it = st.find(b);
                        if (it != st.end()) {
                            nearest = std::min(nearest, it->second.nearest);
                            for (long r : it->second.ring) total += r;
                        }
                    }
                if (q == std::string::npos) break;
                p = q + 1;
            }
            inGame += exists;
            found += total > 0;
            if (!exists) printf("  %-38s NOT IN GAME\n", item.c_str());
            else if (!total) printf("  %-38s in game, not found underground in the sample\n", item.c_str());
            else printf("  %-38s found, nearest %.1f km\n", item.c_str(), nearest / 1000);
        }
        fclose(f);
        printf("catalog: %d items, %d have blocks in the game, %d found underground within 128 km\n", items, inGame, found);
    }
    return 0;
}

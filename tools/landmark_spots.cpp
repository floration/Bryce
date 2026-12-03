// The nearest landmark of each kind around the spawn (Gen::landmark: crater, volcano, giant sinkhole, blue hole,
// volcanic neck, gorge, dune sea, highest peak ...), for screenshots with tools\biomeshots.ps1 (spots file lines
// "name x z y", y = the landmark's height + a margin).
// Usage: landmark_spots <seed> [radius blocks, 32000] [grid step, 2000] > spots.txt
#include "voxel.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    int R = argc > 2 ? atoi(argv[2]) : 32000, step = argc > 3 ? atoi(argv[3]) : 2000;
    v3 sp = g.spawnPoint();
    struct Best { float d; Gen::Landmark m; };
    std::map<int, Best> best;
    for (int j = -R; j <= R; j += step)
        for (int i = -R; i <= R; i += step) {
            Gen::Landmark m = g.landmark(sp.x + i, sp.z + j);
            if (m.kind <= 0) continue;
            float d = std::hypot(m.x - sp.x, m.z - sp.z);
            auto it = best.find(m.kind);
            if (it == best.end() || d < it->second.d) best[m.kind] = {d, m};
        }
    for (auto& [k, b] : best) {
        std::string nm = b.m.name;
        for (auto& c : nm) if (c == ' ' || c == '/') c = '_';
        printf("%d_%s %d %d %d\n", k, nm.c_str(), b.m.x, b.m.z, b.m.y + 150);
        fprintf(stderr, "kind %d %s at %d %d (y %d), %.1f km from spawn\n", k, b.m.name, b.m.x, b.m.z, b.m.y, b.d / 1000);
    }
    return 0;
}

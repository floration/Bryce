// World generation benchmark (headless): generates the chunks a player at the spawn would mesh, out to
// R chunks (the surface band of every chunk, like the mesher), and times columns and sections apart.
//   g++ -std=c++17 -O2 -Isrc tools/genbench.cpp src/voxel.cpp src/gen.cpp src/blocks.cpp -o build/genbench.exe
//   build/genbench.exe [seed] [R] [threads]
#include "../src/voxel.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <atomic>
#include <vector>
#include <cmath>
#include <algorithm>

static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

__attribute__((noinline)) static void warm(VoxelWorld& w, int pcx, int pcz, int R0) {
    for (int dz = -R0; dz <= R0; dz++)
        for (int dx = -R0; dx <= R0; dx++)
            if (dx * dx + dz * dz <= R0 * R0) w.chunk(pcx + dx, pcz + dz);
}

int main(int argc, char** argv) {
    uint32_t seed = argc > 1 ? (uint32_t)atoi(argv[1]) : 1;
    int R = argc > 2 ? atoi(argv[2]) : 12;
    int nth = argc > 3 ? atoi(argv[3]) : 1;
    int R0 = argc > 4 ? atoi(argv[4]) : -1;  // warm up: chunks within R0 first, untimed (the timed set is the ring R0 < r <= R)
    VoxelWorld w;
    w.reset(seed);
    v3 sp = w.gen.spawnPoint();
    int pcx = (int)std::floor(sp.x) >> 4, pcz = (int)std::floor(sp.z) >> 4;
    std::vector<std::pair<int, int>> list;
    for (int dz = -R; dz <= R; dz++)
        for (int dx = -R; dx <= R; dx++)
            if (dx * dx + dz * dz <= R * R && dx * dx + dz * dz > R0 * R0) list.push_back({pcx + dx, pcz + dz});
    if (R0 >= 0) warm(w, pcx, pcz, R0);
    // columns (serial: the world map isn't thread safe)
    double t0 = now();
    std::vector<Chunk*> cs;
    for (auto& p : list) cs.push_back(w.chunk(p.first, p.second));
    double t1 = now();
    // sections: the surface band (as meshing asks for it), one thread per slice of the list
    std::atomic<int> next{0};
    std::atomic<long> secs{0};
    auto work = [&]() {
        for (;;) {
            int i = next++;
            if (i >= (int)cs.size()) break;
            Chunk& c = *cs[i];
            int lo = std::max(0, secOf(std::max(YMIN, c.minGround - 9))), hi = std::min(NSEC - 1, secOf(std::min(YMAX, c.maxTop + 1)));
            for (int s = lo; s <= hi; s++) {
                c.sec[s] = std::make_unique<Section>();
                w.gen.fill(c, s, *c.sec[s]);
                c.sec[s]->compact();
                secs++;
            }
        }
    };
    std::vector<std::thread> th;
    for (int t = 0; t < nth; t++) th.emplace_back(work);
    for (auto& t : th) t.join();
    double t2 = now();
    printf("seed %u R %d: %zu chunks, %ld sections | columns %.3f s (%.2f ms each) | sections %.3f s (%.2f ms each, %d threads) | total %.3f s\n",
           seed, R, cs.size(), secs.load(), t1 - t0, (t1 - t0) * 1000 / cs.size(), t2 - t1, (t2 - t1) * 1000 * nth / std::max(1L, secs.load()), nth, t2 - t0);
    return 0;
}

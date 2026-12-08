// A hillshaded height map of a square (for checking landforms): writes a PPM in the biomes' map colours, water blue.
// Usage: shade_map <seed> <cx> <cz> <size blocks> <pixels> <out.ppm>
// Build: g++ -std=c++17 -O2 -Isrc tools/shade_map.cpp src/gen.cpp src/blocks.cpp <stubs for the content hooks> -o build/shade_map -pthread
#include "voxel.h"
#include "biomes.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <thread>
int main(int argc, char** argv) {
    if (argc < 7) { fprintf(stderr, "usage\n"); return 1; }
    Gen g; g.seed = (uint32_t)strtoul(argv[1], 0, 10);
    float cx = atof(argv[2]), cz = atof(argv[3]), S = atof(argv[4]); int N = atoi(argv[5]);
    float st = S / N;
    std::vector<float> H(N * N); std::vector<int> W(N * N), B(N * N);
    std::vector<std::thread> th;
    int T = std::thread::hardware_concurrency();
    for (int t = 0; t < T; t++) th.emplace_back([&, t] {
        for (int j = t; j < N; j += T) for (int i = 0; i < N; i++) {
            float x = cx - S / 2 + i * st, z = cz - S / 2 + j * st;
            float h = g.height(x, z); H[j * N + i] = h;
            int gr = (int)std::floor(h);
            W[j * N + i] = g.waterTop((int)std::floor(x), (int)std::floor(z), gr) >= gr;
            B[j * N + i] = g.biome(x, z, h);
        } });
    for (auto& t : th) t.join();
    FILE* f = fopen(argv[6], "wb"); fprintf(f, "P6 %d %d 255\n", N, N);
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        int k = j * N + i;
        float dx = (H[j * N + std::min(i + 1, N - 1)] - H[j * N + std::max(i - 1, 0)]) / (2 * st);
        float dz = (H[std::min(j + 1, N - 1) * N + i] - H[std::max(j - 1, 0) * N + i]) / (2 * st);
        float nl = (-dx * -0.6f + -dz * -0.6f + 0.53f) / std::sqrt(dx * dx + dz * dz + 1);
        float sh = std::max(0.15f, std::min(1.2f, 0.25f + nl));
        float r, gg, b;
        if (W[k]) { r = 40; gg = 90; b = 170; sh = 0.7f + 0.3f * sh; }
        else { const BiomeDef& d = biomeDef(B[k]); r = d.r; gg = d.g; b = d.b; }
        unsigned char px[3] = {(unsigned char)std::min(255.f, r * sh), (unsigned char)std::min(255.f, gg * sh), (unsigned char)std::min(255.f, b * sh)};
        fwrite(px, 1, 3, f);
    }
    fclose(f);
}

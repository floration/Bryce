// One sheet per world-gen layer, at four scales around the spawn, each above the finished map at the same scale:
// top row the layer, bottom row height + water, columns 128 km, 32 km, 8 km and 1 km across.
// Usage: layer_maps <seed> <outdir> [tile pixels, 400]. Writes <outdir>\layer_<name>.ppm (tools\layer_maps.ps1
// labels them and makes PNGs).
#include "voxel.h"
#include "biomes.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>

struct RGB { float r, g, b; };
static RGB ramp(float t) {  // dark blue -> cyan -> green -> yellow -> red
    t = std::max(0.f, std::min(1.f, t));
    const float c[5][3] = {{20, 30, 110}, {30, 140, 200}, {120, 200, 120}, {240, 220, 70}, {200, 50, 40}};
    float s = t * 4; int k = std::min(3, (int)s); float f = s - k;
    return {c[k][0] + (c[k + 1][0] - c[k][0]) * f, c[k][1] + (c[k + 1][1] - c[k][1]) * f, c[k][2] + (c[k + 1][2] - c[k][2]) * f};
}
static RGB mix(RGB a, RGB b, float t) { t = std::max(0.f, std::min(1.f, t)); return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

static const char* LAYERS[] = {"tectonics", "continentalness", "uplift", "plains", "erosion", "weirdness", "volcanism",
                               "rivers", "temperature", "moisture", "biomes"};
static const int NL = sizeof(LAYERS) / sizeof(LAYERS[0]);

int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    std::string out = argc > 2 ? argv[2] : ".";
    int T = argc > 3 ? atoi(argv[3]) : 400, gap = 6;
    v3 sp = g.spawnPoint();
    const float spans[4] = {128000, 32000, 8000, 1000};
    int W = 4 * T + 5 * gap, H = 2 * T + 3 * gap;
    std::vector<std::vector<unsigned char>> sheet(NL, std::vector<unsigned char>(W * H * 3, 26));
    auto put = [&](int l, int ox, int oy, int i, int j, RGB c) {
        unsigned char* p = &sheet[l][((oy + j) * W + ox + i) * 3];
        p[0] = (unsigned char)std::max(0.f, std::min(255.f, c.r)); p[1] = (unsigned char)std::max(0.f, std::min(255.f, c.g));
        p[2] = (unsigned char)std::max(0.f, std::min(255.f, c.b));
    };
    std::vector<Gen::Fields> F(T * T);
    std::vector<float> riv(T * T);
    for (int s = 0; s < 4; s++) {
        float bpp = spans[s] / T;
        for (int j = 0; j < T; j++)
            for (int i = 0; i < T; i++) {
                float x = sp.x + (i - T / 2 + 0.5f) * bpp, z = sp.z + (j - T / 2 + 0.5f) * bpp;
                F[j * T + i] = g.fields(x, z);
                Gen::River r = g.river(x, z);
                // river strength at this pixel: inside the channel, or within half a pixel of it at coarse scales
                riv[j * T + i] = r.hw >= 1 && r.d < std::max(r.hw, bpp * 0.6f) ? std::min(1.0f, r.hw / 6) : 0;
            }
        int ox = gap + s * (T + gap);
        for (int j = 0; j < T; j++)
            for (int i = 0; i < T; i++) {
                const Gen::Fields& f = F[j * T + i];
                bool wet = f.water >= (int)std::floor(f.height);
                // the finished map: water by depth, land by height, with hill shading
                RGB full;
                if (wet) full = mix({70, 130, 215}, {12, 30, 100}, (f.water - f.height) / 80);
                else {
                    float h = f.height;
                    full = h < 60 ? mix({215, 205, 140}, {80, 140, 65}, h / 12) : h < 250 ? mix({80, 140, 65}, {115, 100, 75}, (h - 60) / 190)
                         : h < 550 ? mix({115, 100, 75}, {140, 140, 140}, (h - 250) / 300) : mix({140, 140, 140}, {248, 248, 255}, (h - 550) / 200);
                    int in = std::max(0, i - 1), jn = std::max(0, j - 1);
                    float dh = f.height - F[jn * T + in].height;
                    float sh = std::max(0.55f, std::min(1.35f, 1 + dh / (bpp * 1.5f + 4)));
                    full = {full.r * sh, full.g * sh, full.b * sh};
                }
                if (riv[j * T + i] > 0 && !wet) full = mix(full, {60, 120, 220}, 0.8f);
                for (int l = 0; l < NL; l++) put(l, ox, gap * 2 + T, i, j, full);
                // the layers
                const Gen::Tect& t = f.t;
                RGB c;
                c = t.continental ? RGB{78, 78, 84} : RGB{8, 8, 12};
                c = mix(c, {235, 40, 25}, t.uplift); c = mix(c, {40, 90, 245}, t.trench);
                c = mix(c, {25, 140, 40}, t.rift); c = mix(c, {90, 255, 60}, t.fault);
                if (t.edge < bpp * 0.75f + 20) c = {255, 255, 255};
                put(0, ox, gap, i, j, c);
                c = ramp((f.cont + 150) / 300); if (std::fabs(f.cont) < std::max(2.5f, bpp * 0.02f)) c = {255, 255, 255};
                put(1, ox, gap, i, j, c);
                put(2, ox, gap, i, j, ramp(f.uplift));
                put(3, ox, gap, i, j, ramp(f.plains));
                put(4, ox, gap, i, j, ramp(f.erosion));
                {
                    int kind = std::max(0, std::min(2, f.weirdKind));
                    float st = f.weird > 0 ? std::min(1.0f, f.weird / (1 + kind)) : 0;
                    const RGB K[3] = {{255, 140, 25}, {240, 30, 25}, {25, 205, 190}};
                    put(5, ox, gap, i, j, st > 0 ? RGB{K[kind].r * (0.25f + 0.75f * st), K[kind].g * (0.25f + 0.75f * st), K[kind].b * (0.25f + 0.75f * st)} : RGB{0, 0, 0});
                }
                {
                    float v = std::max(0.f, std::min(1.f, f.volcanism));
                    put(6, ox, gap, i, j, v < 0.5f ? mix({0, 0, 0}, {230, 25, 12}, v * 2) : mix({230, 25, 12}, {255, 248, 190}, v * 2 - 1));
                }
                {
                    RGB base = wet ? RGB{18, 30, 70} : RGB{40, 44, 40};
                    put(7, ox, gap, i, j, riv[j * T + i] > 0 ? mix({80, 150, 255}, {200, 230, 255}, riv[j * T + i]) : base);
                }
                put(8, ox, gap, i, j, ramp(f.temp));
                put(9, ox, gap, i, j, mix({140, 90, 40}, {40, 90, 230}, f.moist));
                if (wet) c = {40, 70, 160};
                else { const BiomeDef& b = biomeDef(f.biome); c = {(float)b.r, (float)b.g, (float)b.b}; }
                put(10, ox, gap, i, j, c);
            }
        fprintf(stderr, "scale %d done\n", s);
    }
    for (int l = 0; l < NL; l++) {
        FILE* fo = fopen((out + "/layer_" + LAYERS[l] + ".ppm").c_str(), "wb");
        fprintf(fo, "P6 %d %d 255\n", W, H);
        fwrite(sheet[l].data(), 1, sheet[l].size(), fo);
        fclose(fo);
    }
    printf("spawn %d %d\n", (int)sp.x, (int)sp.z);
    return 0;
}

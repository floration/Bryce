// Many world-gen variations side by side, without the game: each variation's knobs are a random draw around
// the base (genknobs.h ranges), and it gets a small shaded height map centred on its spawn plus terrain shares.
// Build and run through tools\genvary.ps1. Usage: genvary <count> <seed> <amount 0..1> <outdir> [base knobs file]
// Writes <outdir>\var_NNN.txt (knobs, loadable as build\worldgen.ini), sheet.ppm (numbered tiles, 0 = the base)
// and stats.csv.
#include "voxel.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>

static const int T = 160;      // tile pixels
static const float BPP = 48;   // blocks per pixel (7680 blocks across)

static void digit(std::vector<unsigned char>& img, int W, int x, int y, int d, int s) {
    static const char* F[10] = {"111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001",
                                "111100111001111", "111100111101111", "111001001001001", "111101111101111", "111101111001111"};
    for (int r = 0; r < 5; r++)
        for (int c = 0; c < 3; c++)
            if (F[d][r * 3 + c] == '1')
                for (int a = 0; a < s; a++)
                    for (int b = 0; b < s; b++) {
                        unsigned char* p = &img[((y + r * s + a) * W + x + c * s + b) * 3];
                        p[0] = 255; p[1] = 255; p[2] = 255;
                    }
}

int main(int argc, char** argv) {
    int count = argc > 1 ? atoi(argv[1]) : 100;
    uint32_t seed = argc > 2 ? (uint32_t)strtoul(argv[2], 0, 10) : 1;
    float amount = argc > 3 ? (float)atof(argv[3]) : 0.35f;
    std::string out = argc > 4 ? argv[4] : ".";
    GenKnobs base;
    if (argc > 5 && !base.load(argv[5])) { fprintf(stderr, "can't read %s\n", argv[5]); return 1; }
    int cols = std::min(count, 10), rows = (count + cols - 1) / cols, gap = 4;
    int W = cols * (T + gap) + gap, H = rows * (T + gap) + gap;
    std::vector<unsigned char> img(W * H * 3, 24);
    FILE* csv = fopen((out + "/stats.csv").c_str(), "w");
    fprintf(csv, "variant,spawn_x,spawn_z,ocean,lakes_rivers,flat,hilly,mountainous\n");
    for (int v = 0; v < count; v++) {
        Gen g;
        g.seed = seed;
        g.k = base;
        g.ver = v + 1;  // (a fresh cache key per variation: spawn and lakes are cached by key)
        if (v > 0) g.k.vary(v * 7919u + seed, amount);
        char name[64];
        snprintf(name, sizeof name, "/var_%03d.txt", v);
        char hdr[120];
        snprintf(hdr, sizeof hdr, "genvary variation %d (seed %u, amount %.2f)", v, seed, amount);
        g.k.save((out + name).c_str(), hdr);
        v3 sp = g.spawnPoint();
        std::vector<float> Hs(T * T);
        std::vector<char> wet(T * T);
        for (int j = 0; j < T; j++)
            for (int i = 0; i < T; i++) {
                float x = sp.x + (i - T / 2 + 0.5f) * BPP, z = sp.z + (j - T / 2 + 0.5f) * BPP;
                float h = g.height(x, z);
                Hs[j * T + i] = h;
                wet[j * T + i] = g.waterTop((int)std::floor(x), (int)std::floor(z), (int)std::floor(h)) >= (int)std::floor(h);
            }
        long cnt[5] = {};
        int ox = gap + (v % cols) * (T + gap), oy = gap + (v / cols) * (T + gap);
        for (int j = 0; j < T; j++)
            for (int i = 0; i < T; i++) {
                int k = j * T + i;
                float h = Hs[k], r, gg, b;
                if (wet[k]) {
                    cnt[h < SEA ? 0 : 1]++;
                    float d = std::min(1.0f, std::max(0.0f, -h / 80));
                    r = 60 - 40 * d; gg = 120 - 80 * d; b = 210 - 90 * d;
                } else {
                    float lo = 1e9f, hi = -1e9f;
                    for (int dj = -1; dj <= 1; dj++)
                        for (int di = -1; di <= 1; di++) {
                            int a = std::max(0, std::min(T - 1, i + di)), bb = std::max(0, std::min(T - 1, j + dj));
                            lo = std::min(lo, Hs[bb * T + a]); hi = std::max(hi, Hs[bb * T + a]);
                        }
                    float rel = hi - lo;
                    cnt[(h > 200 || rel > 80) ? 4 : rel > 20 ? 3 : 2]++;
                    float t = std::min(1.0f, h / 900);
                    if (t < 0.08f) { r = 90; gg = 160; b = 70; }
                    else if (t < 0.3f) { float f = (t - 0.08f) / 0.22f; r = 90 + 60 * f; gg = 160 - 40 * f; b = 70 + 10 * f; }
                    else if (t < 0.6f) { float f = (t - 0.3f) / 0.3f; r = 150 - 10 * f; gg = 120 + 10 * f; b = 80 + 50 * f; }
                    else { float f = (t - 0.6f) / 0.4f; r = 140 + 110 * f; gg = 130 + 120 * f; b = 130 + 120 * f; }
                    int ia = std::min(T - 1, i + 1), ja = std::min(T - 1, j + 1);
                    float sh = std::max(0.45f, std::min(1.3f, 0.9f - (Hs[j * T + ia] - h + Hs[ja * T + i] - h) / (BPP * 1.5f)));
                    r *= sh; gg *= sh; b *= sh;
                }
                unsigned char* p = &img[((oy + j) * W + ox + i) * 3];
                p[0] = (unsigned char)std::min(255.0f, r); p[1] = (unsigned char)std::min(255.0f, gg); p[2] = (unsigned char)std::min(255.0f, b);
            }
        // spawn marker and the number
        for (int a = -2; a <= 2; a++)
            for (int b = -2; b <= 2; b++) {
                unsigned char* p = &img[((oy + T / 2 + a) * W + ox + T / 2 + b) * 3];
                p[0] = 255; p[1] = 40; p[2] = 200;
            }
        std::string num = std::to_string(v);
        for (int a = 0; a < 19; a++)
            for (int b = 0; b < (int)num.size() * 12 + 6; b++) {
                unsigned char* p = &img[((oy + 2 + a) * W + ox + 2 + b) * 3];
                p[0] /= 3; p[1] /= 3; p[2] /= 3;
            }
        for (size_t c = 0; c < num.size(); c++) digit(img, W, ox + 5 + (int)c * 12, oy + 5, num[c] - '0', 3);
        double tot = (double)T * T;
        fprintf(csv, "%d,%d,%d,%.1f,%.1f,%.1f,%.1f,%.1f\n", v, (int)sp.x, (int)sp.z, 100 * cnt[0] / tot, 100 * cnt[1] / tot,
                100 * cnt[2] / tot, 100 * cnt[3] / tot, 100 * cnt[4] / tot);
        fflush(csv);
        printf("variant %d: spawn %d %d  ocean %.0f%% mountainous %.0f%%\n", v, (int)sp.x, (int)sp.z, 100 * cnt[0] / tot, 100 * cnt[4] / tot);
        fflush(stdout);
    }
    fclose(csv);
    FILE* f = fopen((out + "/sheet.ppm").c_str(), "wb");
    fprintf(f, "P6 %d %d 255\n", W, H);
    fwrite(img.data(), 1, img.size(), f);
    fclose(f);
    return 0;
}

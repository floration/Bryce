// Photographs every roster creature's model alone (a small software renderer: textured, lit boxes), for checking
// the models by eye. Writes one PPM per species, 3/4 front view, framed to the model's size.
// Usage: mob_photo <out dir> [size 256] [first species] [last species] [pose: 0 walking, 1 grazing]
// Build: g++ -std=c++17 -O2 -Isrc tools/mob_photo.cpp src/mob_models.cpp -o mob_photo
#define ATLAS_PIXELS
#include "../src/atlas_data.h"
#include "../src/mob_models.h"
#include "../src/biomes.h"
#include "../src/mob_data.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <algorithm>

static v3 rot(v3 p, float yaw, float pitch) {  // pitch about X, then yaw about Y (the game's rotY: local -Z -> (sin, 0, -cos))
    float c = std::cos(pitch), s = std::sin(pitch);
    v3 q{p.x, c * p.y - s * p.z, s * p.y + c * p.z};
    c = std::cos(yaw); s = std::sin(yaw);
    return {c * q.x - s * q.z, q.y, s * q.x + c * q.z};
}

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : ".";
    int N = argc > 2 ? atoi(argv[2]) : 256;
    int s0 = argc > 3 ? atoi(argv[3]) : 0, s1 = argc > 4 ? atoi(argv[4]) : SPECIES_N - 1;
    bool graze = argc > 5 && atoi(argv[5]);
    const float camYaw = 0.75f + PI;  // view from the front-left, a little above (flyers from higher, to show the spread wings)
    for (int sp = s0; sp <= s1 && sp < SPECIES_N; sp++) {
        MobLook lk = speciesLook(sp);
        const float camPitch = getenv("CAMP") ? (float)atof(getenv("CAMP")) : lk.plan == PN_FLYER ? -0.8f : -0.30f;
        MobPose pose{dv3{0, 0, 0}, 0, 1.0f, 0.4f, false, graze};
        std::vector<MobBox> bx;
        mobModel(lk, pose, bx);
        // world-space faces; each box: rotY(yaw+pi) * T(off) * rotX(pitch) * S(half) on the unit cube [-1,1]
        struct Tri { v3 p[3]; v3 uv[3]; v3 col; int tex; v3 n; };
        std::vector<Tri> tris;
        v3 mn{1e9, 1e9, 1e9}, mx{-1e9, -1e9, -1e9};
        static const int F[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
        for (auto& b : bx) {
            v3 c[8];
            for (int i = 0; i < 8; i++) {
                v3 l{(i & 1 ? 1.f : -1.f) * b.half.x, (i & 2 ? 1.f : -1.f) * b.half.y, (i & 4 ? 1.f : -1.f) * b.half.z};
                v3 q = rot(l, 0, b.pitch) + b.off;
                q = rot(q, b.yaw + PI, 0);
                // the game's +Z ahead after rotY(yaw+pi): show the model facing the camera's right-front
                c[i] = q;
                mn = {std::min(mn.x, q.x), std::min(mn.y, q.y), std::min(mn.z, q.z)};
                mx = {std::max(mx.x, q.x), std::max(mx.y, q.y), std::max(mx.z, q.z)};
            }
            for (int f = 0; f < 6; f++) {
                v3 a = c[F[f][0]], bq = c[F[f][1]], cq = c[F[f][2]], d = c[F[f][3]];
                v3 n = cross(bq - a, d - a); float nl = len(n); if (nl > 0) n = n * (1 / nl);
                v3 uv0{0, 0, 0}, uv1{1, 0, 0}, uv2{1, 1, 0}, uv3{0, 1, 0};
                tris.push_back({{a, bq, cq}, {uv0, uv1, uv2}, b.col, b.tex, n});
                tris.push_back({{a, cq, d}, {uv0, uv2, uv3}, b.col, b.tex, n});
            }
        }
        v3 ctr = (mn + mx) * 0.5f;
        float ext = std::max(mx.x - mn.x, std::max(mx.y - mn.y, mx.z - mn.z));
        std::vector<float> zb(N * N, 1e30f);
        std::vector<uint8_t> img(N * N * 3);
        for (int i = 0; i < N * N; i++) { int y = i / N; img[i * 3] = 200 - y * 40 / N; img[i * 3 + 1] = 208 - y * 40 / N; img[i * 3 + 2] = 214 - y * 30 / N; }
        auto view = [&](v3 p) { v3 q = rot(p - ctr, -camYaw, 0); float c = std::cos(-camPitch), s = std::sin(-camPitch); return v3{q.x, c * q.y - s * q.z, s * q.y + c * q.z}; };
        float sc = N * 0.8f / ext;
        v3 light = v3{0.4f, 0.8f, 0.45f} * (1 / len(v3{0.4f, 0.8f, 0.45f}));
        for (auto& t : tris) {
            v3 v[3];
            for (int k = 0; k < 3; k++) { v3 q = view(t.p[k]); v[k] = {N * 0.5f + q.x * sc, N * 0.5f - q.y * sc, q.z}; }
            float area = (v[1].x - v[0].x) * (v[2].y - v[0].y) - (v[2].x - v[0].x) * (v[1].y - v[0].y);
            if (std::fabs(area) < 1e-6f) continue;
            float shade = 0.55f + 0.5f * std::max(0.0f, dot(t.n, light));
            int x0 = std::max(0, (int)std::floor(std::min({v[0].x, v[1].x, v[2].x}))), x1 = std::min(N - 1, (int)std::ceil(std::max({v[0].x, v[1].x, v[2].x})));
            int y0 = std::max(0, (int)std::floor(std::min({v[0].y, v[1].y, v[2].y}))), y1 = std::min(N - 1, (int)std::ceil(std::max({v[0].y, v[1].y, v[2].y})));
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    float px = x + 0.5f, py = y + 0.5f;
                    float w0 = ((v[1].x - px) * (v[2].y - py) - (v[2].x - px) * (v[1].y - py)) / area;
                    float w1 = ((v[2].x - px) * (v[0].y - py) - (v[0].x - px) * (v[2].y - py)) / area;
                    float w2 = 1 - w0 - w1;
                    if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                    float z = w0 * v[0].z + w1 * v[1].z + w2 * v[2].z;  // (larger z: nearer the camera)
                    float& zz = zb[y * N + x];
                    if (-z >= zz) continue;
                    zz = -z;
                    v3 col = t.col;
                    if (t.tex >= 0) {
                        float u = w0 * t.uv[0].x + w1 * t.uv[1].x + w2 * t.uv[2].x, w = w0 * t.uv[0].y + w1 * t.uv[1].y + w2 * t.uv[2].y;
                        int tx = std::min(15, (int)(u * 16)), ty = std::min(15, (int)(w * 16));
                        int tile = t.tex, ax = (tile % 16) * 16 + tx, ay = (tile / 16) * 16 + ty;
                        const uint8_t* a = &ATLAS_RGBA[(ay * 256 + ax) * 4];
                        col = col * v3{a[0] * 2 / 255.0f, a[1] * 2 / 255.0f, a[2] * 2 / 255.0f};
                    }
                    col = col * shade;
                    img[(y * N + x) * 3] = (uint8_t)std::min(255.0f, col.x * 255);
                    img[(y * N + x) * 3 + 1] = (uint8_t)std::min(255.0f, col.y * 255);
                    img[(y * N + x) * 3 + 2] = (uint8_t)std::min(255.0f, col.z * 255);
                }
        }
        char fn[512]; snprintf(fn, sizeof fn, "%s/%03d.ppm", dir.c_str(), sp);
        FILE* f = fopen(fn, "wb"); fprintf(f, "P6 %d %d 255\n", N, N); fwrite(img.data(), 1, img.size(), f); fclose(f);
    }
}

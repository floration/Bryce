// Classic block lighting: see lightmap.h. Breadth-first flood fills, one per light kind.
#include "lightmap.h"
#include <cmath>
#include <vector>

static void flood(int sx, int sy, int sz, const uint8_t* opaque, uint8_t* L, std::vector<int>& queue) {
    const int stride[6] = {1, -1, sx, -sx, sx * sz, -sx * sz};
    size_t head = 0;
    while (head < queue.size()) {
        int i = queue[head++];
        int v = L[i];
        if (v <= 1) continue;
        int x = i % sx, z = (i / sx) % sz, y = i / (sx * sz);
        for (int d = 0; d < 6; d++) {
            if ((d == 0 && x == sx - 1) || (d == 1 && x == 0) || (d == 2 && z == sz - 1) || (d == 3 && z == 0) || (d == 4 && y == sy - 1) || (d == 5 && y == 0)) continue;
            int j = i + stride[d];
            if (opaque[j] || L[j] >= v - 1) continue;
            L[j] = (uint8_t)(v - 1);
            queue.push_back(j);
        }
    }
}

void computeLight(int sx, int sy, int sz, const uint8_t* opaque, const uint8_t* emit, uint8_t* sky, uint8_t* block) {
    const int layer = sx * sz;
    std::vector<int> top(layer, -1);
    for (int c = 0; c < layer; c++)
        for (int y = sy - 1; y >= 0; y--)
            if (opaque[y * layer + c]) { top[c] = y; break; }
    computeLightSeeded(sx, sy, sz, opaque, emit, top.data(), sky, block);
}

void computeLightSeeded(int sx, int sy, int sz, const uint8_t* opaque, const uint8_t* emit, const int* skyTop, uint8_t* sky, uint8_t* block) {
    const int n = sx * sy * sz, layer = sx * sz;
    static thread_local std::vector<int> queue;
    queue.clear();
    // Sky: straight down every column to the first light-blocking cell, at full strength.
    for (int i = 0; i < n; i++) sky[i] = 0;
    for (int c = 0; c < layer; c++)
        for (int y = sy - 1; y > skyTop[c] && y >= 0; y--) sky[y * layer + c] = opaque[y * layer + c] ? 0 : 15;
    // Then spread sideways into shade: seed only sky cells next to a darker open cell (keeps the queue small).
    for (int i = 0; i < n; i++) {
        if (sky[i] != 15) continue;
        int x = i % sx, z = (i / sx) % sz, y = i / layer;
        bool edge = (x > 0 && !opaque[i - 1] && sky[i - 1] < 14) || (x < sx - 1 && !opaque[i + 1] && sky[i + 1] < 14) ||
                    (z > 0 && !opaque[i - sx] && sky[i - sx] < 14) || (z < sz - 1 && !opaque[i + sx] && sky[i + sx] < 14) ||
                    (y > 0 && !opaque[i - layer] && sky[i - layer] < 14);
        if (edge) queue.push_back(i);
    }
    flood(sx, sy, sz, opaque, sky, queue);
    // Block light from the sources.
    queue.clear();
    for (int i = 0; i < n; i++) {
        block[i] = emit[i];
        if (emit[i] > 1) queue.push_back(i);
    }
    flood(sx, sy, sz, opaque, block, queue);
}

float lightBrightness(float level) {
    if (level < 0) level = 0;
    if (level > 15) level = 15;
    return 0.035f + 0.965f * std::pow(0.8f, 15.0f - level);
}

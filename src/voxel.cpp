#include "voxel.h"
#include <cmath>
#include <cstring>

Chunk* VoxelWorld::chunk(int cx, int cz, bool create) {
    auto it = chunks.find(colKey(cx, cz));
    if (it != chunks.end()) return it->second.get();
    if (!create) return nullptr;
    auto c = std::make_unique<Chunk>();
    c->cx = cx; c->cz = cz;
    gen.fill(*c);
    Chunk* p = c.get();
    chunks[colKey(cx, cz)] = std::move(c);
    return p;
}

uint8_t VoxelWorld::get(int x, int y, int z) {
    if (y < 0) return B_BEDROCK;
    if (y >= CH) return B_AIR;
    Chunk* c = chunk(fdiv(x, CS), fdiv(z, CS));
    return c->get(x - c->cx * CS, y, z - c->cz * CS);
}

void VoxelWorld::set(int x, int y, int z, uint8_t b) {
    if (y < 0 || y >= CH) return;
    int cx = fdiv(x, CS), cz = fdiv(z, CS);
    Chunk* c = chunk(cx, cz);
    int lx = x - cx * CS, lz = z - cz * CS;
    if (c->at(lx, y, lz) == b) return;
    c->at(lx, y, lz) = b;
    c->edited = true;
    c->meshDirty = true;
    // Neighbours share faces (and light) across the border: remesh any chunk within one block.
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dz) continue;
            int nx = fdiv(x + dx, CS), nz = fdiv(z + dz, CS);
            if (nx == cx && nz == cz) continue;
            if (Chunk* n = chunk(nx, nz, false)) n->meshDirty = true;
        }
}

int VoxelWorld::topSolid(int x, int z) {
    for (int y = CH - 1; y >= 0; y--)
        if (solidBlock(get(x, y, z))) return y;
    return -1;
}

void VoxelWorld::unloadFar(int cx, int cz, int r, std::vector<int>& freed) {
    for (auto it = chunks.begin(); it != chunks.end();) {
        Chunk& c = *it->second;
        if (!c.edited && (std::abs(c.cx - cx) > r || std::abs(c.cz - cz) > r)) {
            if (c.mesh >= 0) freed.push_back(c.mesh);
            it = chunks.erase(it);
        } else {
            ++it;
        }
    }
}

bool VoxelWorld::raycast(v3 o, v3 d, float maxDist, int& hx, int& hy, int& hz, int& nx, int& ny, int& nz, bool cover) {
    int x = (int)std::floor(o.x), y = (int)std::floor(o.y), z = (int)std::floor(o.z);
    int sx = d.x > 0 ? 1 : -1, sy = d.y > 0 ? 1 : -1, sz = d.z > 0 ? 1 : -1;
    float tdx = d.x != 0 ? std::fabs(1 / d.x) : 1e30f, tdy = d.y != 0 ? std::fabs(1 / d.y) : 1e30f, tdz = d.z != 0 ? std::fabs(1 / d.z) : 1e30f;
    float tx = d.x != 0 ? ((sx > 0 ? x + 1 - o.x : o.x - x) * tdx) : 1e30f;
    float ty = d.y != 0 ? ((sy > 0 ? y + 1 - o.y : o.y - y) * tdy) : 1e30f;
    float tz = d.z != 0 ? ((sz > 0 ? z + 1 - o.z : o.z - z) * tdz) : 1e30f;
    nx = ny = nz = 0;
    float t = 0;
    while (t <= maxDist) {
        uint8_t b = get(x, y, z);
        if (cover ? targetable(b) : solidBlock(b)) { hx = x; hy = y; hz = z; return true; }
        if (tx < ty && tx < tz) { t = tx; tx += tdx; x += sx; nx = -sx; ny = nz = 0; }
        else if (ty < tz) { t = ty; ty += tdy; y += sy; ny = -sy; nx = nz = 0; }
        else { t = tz; tz += tdz; z += sz; nz = -sz; nx = ny = 0; }
    }
    return false;
}

bool VoxelWorld::boxHits(v3 mn, v3 mx) {
    for (int y = (int)std::floor(mn.y); y <= (int)std::floor(mx.y - 1e-4f); y++)
        for (int z = (int)std::floor(mn.z); z <= (int)std::floor(mx.z - 1e-4f); z++)
            for (int x = (int)std::floor(mn.x); x <= (int)std::floor(mx.x - 1e-4f); x++)
                if (solid(x, y, z)) return true;
    return false;
}

// Edited chunks, run-length encoded: count, then (cx, cz, runs...).
void VoxelWorld::save(FILE* f) {
    uint32_t n = 0;
    for (auto& kv : chunks) n += kv.second->edited;
    fwrite(&n, 4, 1, f);
    for (auto& kv : chunks) {
        Chunk& c = *kv.second;
        if (!c.edited) continue;
        int32_t h[2] = {c.cx, c.cz};
        fwrite(h, 4, 2, f);
        std::vector<uint8_t> out;
        int i = 0, N = CS * CS * CH;
        while (i < N) {
            uint8_t b = c.b[i];
            int r = 1;
            while (i + r < N && c.b[i + r] == b && r < 65535) r++;
            out.push_back(b); out.push_back((uint8_t)(r & 255)); out.push_back((uint8_t)(r >> 8));
            i += r;
        }
        uint32_t len = (uint32_t)out.size();
        fwrite(&len, 4, 1, f);
        fwrite(out.data(), 1, len, f);
    }
}

bool VoxelWorld::load(FILE* f) {
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 1000000) return false;
    for (uint32_t k = 0; k < n; k++) {
        int32_t h[2];
        uint32_t len;
        if (fread(h, 4, 2, f) != 2 || fread(&len, 4, 1, f) != 1 || len > CS * CS * CH * 3u) return false;
        std::vector<uint8_t> in(len);
        if (fread(in.data(), 1, len, f) != len) return false;
        auto c = std::make_unique<Chunk>();
        c->cx = h[0]; c->cz = h[1];
        int i = 0, N = CS * CS * CH;
        for (uint32_t p = 0; p + 2 < len + 0u && i < N; p += 3) {
            int r = in[p + 1] | (in[p + 2] << 8);
            uint8_t b = in[p] < B_COUNT ? in[p] : B_AIR;
            for (int q = 0; q < r && i < N; q++) c->b[i++] = b;
        }
        if (i != N) return false;
        c->edited = true;
        chunks[colKey(h[0], h[1])] = std::move(c);
    }
    return true;
}

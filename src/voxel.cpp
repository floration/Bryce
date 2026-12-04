#include "voxel.h"
#include "build.h"
#include <algorithm>
#include <cmath>
#include <cstring>

Chunk* VoxelWorld::chunk(int cx, int cz, bool create) {
    auto it = chunks.find(colKey(cx, cz));
    if (it != chunks.end()) return it->second.get();
    if (!create) return nullptr;
    auto c = std::make_unique<Chunk>();
    c->cx = cx; c->cz = cz;
    if (chunkInWorld(cx, cz)) gen.column(*c);
    else {  // beyond the edge: nothing at all
        c->outside = true;
        for (auto& k : c->col) { k = Chunk::Col{}; k.ground = (int16_t)(YMIN - 1); k.lowN = k.ground; k.water = (int16_t)(YMIN - 2); k.top = k.sub = k.cover = B_AIR; }
        for (int& t : c->skyTop) t = YMIN - 1;
        c->minGround = c->maxTop = YMIN;
        c->meshDirty = false;
    }
    Chunk* p = c.get();
    chunks[colKey(cx, cz)] = std::move(c);
    return p;
}

Section* VoxelWorld::section(Chunk& c, int s) {
    if (!c.sec[s]) {
        c.sec[s] = std::make_unique<Section>();
        if (!c.outside) gen.fill(c, s, *c.sec[s]);  // (outside: uniform air)
        c.sec[s]->compact();  // (stored small: uniform, or packed when there are few kinds of block)
    }
    return c.sec[s].get();
}

BlockId VoxelWorld::get(int x, int y, int z) {
    if (y < YMIN) return B_BEDROCK;
    if (y > YMAX) return B_AIR;
    Chunk* c = chunk(fdiv(x, CS), fdiv(z, CS));
    int s = secOf(y);
    Section* sc = section(*c, s);
    return sc->get(x - c->cx * CS, y - secY0(s), z - c->cz * CS);
}

static void lightBlockerChanged(VoxelWorld& w, Chunk& c, int lx, int y, int lz, BlockId b) {
    int& top = c.skyTop[lz * CS + lx];
    int x = c.cx * CS + lx, z = c.cz * CS + lz;
    if (opaqueBlock(b)) { if (y > top) top = y; return; }
    if (y != top) return;
    int yy = y - 1;
    while (yy > YMIN && !opaqueBlock(w.get(x, yy, z))) yy--;
    top = yy;
}

void (*g_blockChanged)(int x, int y, int z) = nullptr;

void VoxelWorld::set(int x, int y, int z, BlockId b) {
    if (y <= YFLOOR || y > YMAX || !inWorld(x, z)) return;
    int cx = fdiv(x, CS), cz = fdiv(z, CS);
    Chunk* c = chunk(cx, cz);
    int s = secOf(y), ly = y - secY0(s);
    int lx = x - cx * CS, lz = z - cz * CS;
    Section* sc = section(*c, s);
    if (sc->get(lx, ly, lz) == b) return;
    sc->expand();
    sc->b[(ly * CS + lz) * CS + lx] = b;
    sc->edited = true;
    c->edited = true;
    edits++;
    int oldTop = c->skyTop[lz * CS + lx];
    lightBlockerChanged(*this, *c, lx, y, lz, b);
    int newTop = c->skyTop[lz * CS + lx];
    // Remesh this section, and neighbours that share a face or the light that changed.
    c->markDirty(s);
    if (ly == 0) c->markDirty(s - 1);
    if (ly == SH - 1) c->markDirty(s + 1);
    (void)oldTop; (void)newTop;
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            if (!dx && !dz) continue;
            int nx = fdiv(x + dx, CS), nz = fdiv(z + dz, CS);
            if (nx == cx && nz == cz) continue;
            if (Chunk* n = chunk(nx, nz, false)) { n->markDirty(s); if (ly == 0) n->markDirty(s - 1); if (ly == SH - 1) n->markDirty(s + 1); }
        }
    if (g_blockChanged) g_blockChanged(x, y, z);
}

int VoxelWorld::topSolid(int x, int z) {
    Chunk* c = chunk(fdiv(x, CS), fdiv(z, CS));
    int i = (z - c->cz * CS) * CS + (x - c->cx * CS);
    int y = std::max(c->maxTop + 1, c->skyTop[i] + 1);
    // edits above the generated top (a tower) are found by the sky top; walk down from there
    for (; y >= YMIN; y--)
        if (solidBlock(get(x, y, z))) return y;
    return YMIN;
}

// Rain cover: anything solid overhead (full blocks, slabs, stairs, roof pieces, glass, stations), not leaves or
// open pieces like fences and torches. The sky top only counts full blocks (it is the sunlight), so a slab or
// glass roof is found by looking up a little way.
bool VoxelWorld::roofOver(int x, int y, int z) {
    if (skyTop(x, z) > y) return true;
    for (int yy = y + 1; yy <= y + 48 && yy <= YMAX; yy++)
        if (solidBlock(get(x, yy, z))) return true;
    return false;
}

int VoxelWorld::skyTop(int x, int z) {
    Chunk* c = chunk(fdiv(x, CS), fdiv(z, CS));
    return c->skyTop[(z - c->cz * CS) * CS + (x - c->cx * CS)];
}

void VoxelWorld::unloadFar(int cx, int cz, int r, std::vector<int>& freed) {
    for (auto it = chunks.begin(); it != chunks.end();) {
        Chunk& c = *it->second;
        if (std::abs(c.cx - cx) <= r && std::abs(c.cz - cz) <= r) { ++it; continue; }
        if (c.mesh >= 0) { freed.push_back(c.mesh); c.mesh = -1; c.meshDirty = true; }
        if (c.meshCut >= 0) { freed.push_back(c.meshCut); c.meshCut = -1; c.meshDirty = true; }
        if (c.meshOre >= 0) { freed.push_back(c.meshOre); c.meshOre = -1; c.meshDirty = true; }
        if (c.meshCave >= 0) { freed.push_back(c.meshCave); c.meshCave = -1; c.meshDirty = true; }
        if (!c.edited) { it = chunks.erase(it); continue; }
        for (auto& sc : c.sec) if (sc && !sc->edited) sc.reset();
        ++it;
    }
}

// (in doubles: a million blocks out a float can't tell where in its block the eye is)
bool VoxelWorld::raycast(dv3 o, v3 d, float maxDist, int& hx, int& hy, int& hz, int& nx, int& ny, int& nz, bool cover) {
    int x = (int)std::floor(o.x), y = (int)std::floor(o.y), z = (int)std::floor(o.z);
    int sx = d.x > 0 ? 1 : -1, sy = d.y > 0 ? 1 : -1, sz = d.z > 0 ? 1 : -1;
    double tdx = d.x != 0 ? std::fabs(1.0 / d.x) : 1e30, tdy = d.y != 0 ? std::fabs(1.0 / d.y) : 1e30, tdz = d.z != 0 ? std::fabs(1.0 / d.z) : 1e30;
    double tx = d.x != 0 ? ((sx > 0 ? x + 1 - o.x : o.x - x) * tdx) : 1e30;
    double ty = d.y != 0 ? ((sy > 0 ? y + 1 - o.y : o.y - y) * tdy) : 1e30;
    double tz = d.z != 0 ? ((sz > 0 ? z + 1 - o.z : o.z - z) * tdz) : 1e30;
    nx = ny = nz = 0;
    double t = 0;
    while (t <= maxDist) {
        if (!inWorld(x, z)) return false;  // the world's edge: nothing to aim at past it
        BlockId b = get(x, y, z);
        if (cover ? targetable(b) : solidBlock(b)) { hx = x; hy = y; hz = z; return true; }
        if (tx < ty && tx < tz) { t = tx; tx += tdx; x += sx; nx = -sx; ny = nz = 0; }
        else if (ty < tz) { t = ty; ty += tdy; y += sy; ny = -sy; nx = nz = 0; }
        else { t = tz; tz += tdz; z += sz; nz = -sz; nx = ny = 0; }
    }
    return false;
}

// Whole blocks fill their cell; built pieces (slabs, stairs, walls, doors ...) bump only where their boxes are,
// and walls, fences and shut gates reach half a block above their cell, so the row below is looked at too.
template <class F> static bool forBoxes(VoxelWorld& w, dv3 mn, dv3 mx, F f) {
    int y0 = (int)std::floor(mn.y), y1 = (int)std::floor(mx.y - 1e-4);
    for (int y = y0 - 1; y <= y1; y++)
        for (int z = (int)std::floor(mn.z); z <= (int)std::floor(mx.z - 1e-4); z++)
            for (int x = (int)std::floor(mn.x); x <= (int)std::floor(mx.x - 1e-4); x++) {
                if (!inWorld(x, z)) { if (y >= y0 && f((double)y + 1)) return true; continue; }
                BlockId b = w.get(x, y, z);
                if (BLOCKS[b].shape == SH_PART) {
                    PBox bx[8];
                    int n = partBoxes(b, [&](int dx, int dz) { return w.get(x + dx, y, z + dz); }, true, bx);
                    for (int i = 0; i < n; i++) {
                        const PBox& q = bx[i];
                        if (x + q.x0 < mx.x && x + q.x1 > mn.x && y + q.y0 < mx.y && y + q.y1 > mn.y && z + q.z0 < mx.z && z + q.z1 > mn.z)
                            if (f((double)y + q.y1)) return true;
                    }
                } else if (y >= y0 && solidBlock(b)) {
                    if (f((double)y + 1)) return true;
                }
            }
    return false;
}
bool VoxelWorld::boxHits(dv3 mn, dv3 mx) {
    return forBoxes(*this, mn, mx, [](double) { return true; });
}
double VoxelWorld::boxTop(dv3 mn, dv3 mx) {
    double top = -1e30;
    forBoxes(*this, mn, mx, [&](double t) { top = std::max(top, t); return false; });
    return top;
}

// Edited sections, run-length encoded: count, then (cx, cz, section, runs...). Format version is the game save's:
// from version 4 a run is block (2 bytes) and length (2 bytes); before, block (1 byte) and length (2 bytes).
void VoxelWorld::save(FILE* f) {
    uint32_t n = 0;
    for (auto& kv : chunks)
        for (auto& sc : kv.second->sec) n += sc && sc->edited;
    fwrite(&n, 4, 1, f);
    for (auto& kv : chunks) {
        Chunk& c = *kv.second;
        for (int s = 0; s < NSEC; s++) {
            Section* sc = c.sec[s].get();
            if (!sc || !sc->edited) continue;
            int32_t h[3] = {c.cx, c.cz, s};
            fwrite(h, 4, 3, f);
            std::vector<uint8_t> out;
            const int N = CS * SH * CS;
            int i = 0;
            while (i < N) {
                BlockId b = sc->get(i % CS, i / (CS * CS), (i / CS) % CS);
                int r = 1;
                while (i + r < N && r < 65535 && sc->get((i + r) % CS, (i + r) / (CS * CS), ((i + r) / CS) % CS) == b) r++;
                out.push_back((uint8_t)(b & 255)); out.push_back((uint8_t)(b >> 8)); out.push_back((uint8_t)(r & 255)); out.push_back((uint8_t)(r >> 8));
                i += r;
            }
            uint32_t len = (uint32_t)out.size();
            fwrite(&len, 4, 1, f);
            fwrite(out.data(), 1, len, f);
        }
    }
}

bool VoxelWorld::load(FILE* f, uint32_t ver) {
    const uint32_t RB = ver >= 4 ? 4 : 3;  // bytes a run
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 10000000) return false;
    std::vector<Chunk*> touched;
    for (uint32_t k = 0; k < n; k++) {
        int32_t h[3];
        uint32_t len;
        if (fread(h, 4, 3, f) != 3 || h[2] < 0 || h[2] >= NSEC || fread(&len, 4, 1, f) != 1 || len > CS * SH * CS * RB) return false;
        std::vector<uint8_t> in(len);
        if (fread(in.data(), 1, len, f) != len) return false;
        auto sc = std::make_unique<Section>();
        sc->b.resize(CS * SH * CS);
        int i = 0, N = CS * SH * CS;
        for (uint32_t p = 0; p + RB - 1 < len && i < N; p += RB) {
            int id = RB == 4 ? in[p] | (in[p + 1] << 8) : in[p];
            int r = in[p + RB - 2] | (in[p + RB - 1] << 8);
            BlockId b = validBlock(id) ? (BlockId)id : (BlockId)B_AIR;  // (built blocks too: build.h)
            for (int q = 0; q < r && i < N; q++) sc->b[i++] = b;
        }
        if (i != N) return false;
        sc->edited = true;
        Chunk* c = chunk(h[0], h[1]);
        c->sec[h[2]] = std::move(sc);
        c->edited = true;
        touched.push_back(c);
    }
    // Sunlight tops follow the edits.
    std::sort(touched.begin(), touched.end());
    touched.erase(std::unique(touched.begin(), touched.end()), touched.end());
    for (Chunk* c : touched)
        for (int lz = 0; lz < CS; lz++)
            for (int lx = 0; lx < CS; lx++) {
                int x = c->cx * CS + lx, z = c->cz * CS + lz;
                int top = c->maxTop + 1;
                for (int s = NSEC - 1; s >= 0; s--)
                    if (c->sec[s] && c->sec[s]->edited) { top = std::max(top, secY0(s) + SH - 1); break; }
                int y = top;
                while (y > YMIN && !opaqueBlock(get(x, y, z))) y--;
                c->skyTop[lz * CS + lx] = y;
            }
    return true;
}

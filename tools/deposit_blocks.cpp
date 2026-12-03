// For every deposit kind: find its nearest body to the spawn (from the generator's own body lists), generate the
// chunks around that body for real, and list the resource blocks that actually come out. Confirms that each
// deposit's blocks are placed, which random chunk samples can't for rare bodies.
// Usage: deposit_blocks <seed> [search radius km, 128]
#include "../src/gen.cpp"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

int main(int argc, char** argv) {
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    float R = (argc > 2 ? atof(argv[2]) : 128) * 1000;
    VoxelWorld W;
    W.reset(seed);
    Gen& g = W.gen;
    v3 sp = g.spawnPoint();
    std::map<int, long> seenAll;
    for (int k = 0; k < DK_COUNT; k++) {
        float cell = DEP[k].cell;
        DepBody best{}; float bd = 1e30f; bool found = false;
        int ring = (int)(R / cell) + 1;
        int scx = (int)std::floor(sp.x / cell), scz = (int)std::floor(sp.z / cell);
        for (int r = 0; r <= ring && !found; r++)  // rings of cells outward; stop at the first ring with a body
            for (int dz = -r; dz <= r; dz++)
                for (int dx = -r; dx <= r; dx++) {
                    if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
                    DepBody b = depIn(g, k, scx + dx, scz + dz);
                    if (!b.ok) continue;
                    float d = (b.x - sp.x) * (b.x - sp.x) + (b.z - sp.z) * (b.z - sp.z);
                    if (d < bd) { bd = d; best = b; found = true; }
                }
        if (!found) { printf("%-3d MISSING: no body within %.0f km\n", k, R / 1000); continue; }
        // the chunks around the body's centre (3x3)
        std::map<int, long> seen;
        int ccx = (int)std::floor(best.x / CS), ccz = (int)std::floor(best.z / CS);
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                Chunk* c = W.chunk(ccx + dx, ccz + dz, true);
                for (int si = 0; si < NSEC; si++) {
                    Section* s = W.section(*c, si);
                    if (!s || s->isUniform()) continue;
                    for (int i = 0; i < CS * SH * CS; i++) {
                        BlockId b = s->get(i % CS, i / (CS * CS), (i / CS) % CS);
                        if (isDeposit(b) || isGas(b) || b == B_CRUDE_OIL || b == B_REACTOR_ORE) seen[b]++;
                    }
                }
            }
        std::vector<int> freed;
        W.unloadFar(INT32_MIN / 2, INT32_MIN / 2, 0, freed);
        std::string list;
        for (auto& [b, n] : seen) { list += std::string(BLOCKS[b].name) + " " + std::to_string(n) + ", "; seenAll[b] += n; }
        printf("%-3d body at %d %d (%.1f km, Y %d): %s\n", k, (int)best.x, (int)best.z, std::sqrt(bd) / 1000, (int)best.y,
               list.empty() ? "NO RESOURCE BLOCKS" : list.c_str());
        fflush(stdout);
    }
    printf("resource blocks seen at the nearest bodies: %zu kinds\n", seenAll.size());
    for (int b = 0; b < B_COUNT; b++)
        if ((isDeposit(b) || b == B_CRUDE_OIL || b == B_GAS_ROCK || b == B_REACTOR_ORE) && !seenAll.count(b)) printf("  not seen: %s\n", BLOCKS[b].name);
    return 0;
}

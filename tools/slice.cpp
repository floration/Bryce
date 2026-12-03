// A vertical cross-section of the world through the spawn: one block thick, along X, the full height (Y -3071 to
// +1024), from the real chunk generator. Every block is coloured by kind (ores and resources bright, rock types
// muted, air and water dark). Writes a PPM.
// Usage: slice <seed> <out.ppm> [length blocks, 65536] [blocks per pixel across, 16] [blocks per pixel down, 2] [centre x,z or "mountain"]
#include "voxel.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>

struct RGB { unsigned char r, g, b; };
static RGB colourOf(uint8_t b, int y) {
    switch (b) {
    case B_AIR: return y > 0 ? RGB{150, 190, 230} : RGB{12, 12, 14};  // sky above sea level; caves dark
    case B_WATER: return {40, 90, 200};
    case B_LAVA: return {255, 140, 20};   // four kinds of lava by depth: orange to deep red to white-hot
    case B_LAVA2: return {255, 70, 10};
    case B_LAVA3: return {200, 20, 20};
    case B_LAVA4: return {255, 240, 200};
    case B_MOSS: case B_GLOW_MOSS: case B_LICHEN: case B_HANGING_ROOTS: case B_CAVE_VINES: return {120, 230, 60};  // vegetated caves
    case B_MYCELIUM: case B_GLOWCAP: case B_PUFFBALL: return {180, 120, 255};                                    // mushroom caves
    case B_ICICLE: case B_BLUE_ICE: case B_PERMAFROST: case B_FROST_CRYSTAL: return {160, 220, 255};              // ice caves
    case B_AMETHYST: case B_CRYSTAL_SHARD: case B_CALCITE: return {230, 90, 255};                                // geodes, shards
    case B_DRIPSTONE: case B_STALACTITE: case B_FOSSIL: return {235, 225, 200};
    case B_SULFUR_CRYSTAL: case B_ACID: return {230, 255, 0};
    case B_WEB: case B_RESIN: case B_EGGS: case B_BONES: case B_BLIGHT: return {255, 60, 160};                   // infested caves
    case B_STONE: case B_COBBLE: return {118, 118, 118};
    case B_GRANITE: return {160, 120, 110};
    case B_LIMESTONE: return {200, 195, 170};
    case B_SANDSTONE: return {205, 180, 120};
    case B_SLATE: return {80, 85, 100};
    case B_BASALT: return {55, 55, 60};
    case B_BEDROCK: return {20, 20, 20};
    case B_SCHIST: return {120, 135, 120};
    case B_GNEISS: return {150, 140, 150};
    case B_MARBLE: return {225, 225, 230};
    case B_GABBRO: return {40, 50, 45};
    case B_SERPENTINITE: return {60, 100, 70};
    case B_DOLOSTONE: return {190, 175, 160};
    case B_CARBONATITE: return {170, 160, 120};
    case B_PAHOEHOE: case B_AA: return {45, 35, 35};             // young lava rock
    case B_COLUMN_BASALT: case B_PILLOW_BASALT: return {70, 75, 85};
    case B_PUMICE: return {215, 210, 195};
    case B_HORNFELS: return {95, 70, 70};                         // baked rock round intrusions
    case B_SAPROLITE: return {190, 130, 80};                      // rotted rock
    case B_RED_SANDSTONE: return {180, 80, 50};
    case B_METHANE: case B_CO2: case B_SOUR_GAS: return {0, 255, 255};  // gas pockets: bright cyan-white
    case B_OIL_SAND: return {150, 70, 10};
    case B_DIRT: case B_GRASS: case B_MUD: return {110, 80, 50};
    case B_SAND: case B_GRAVEL: return {220, 205, 150};
    case B_SNOW: case B_ICE: case B_PACKED_ICE: return {240, 245, 255};
    default: break;
    }
    if (isLeaves(b) || isLog(b) || !solidBlock(b)) return y > 0 ? RGB{150, 190, 230} : RGB{12, 12, 14};
    // ores and resources: strong colours that no rock uses
    switch (b) {
    case B_COAL_ORE: return {255, 0, 255};        // magenta
    case B_IRON_ORE: case B_MAGNETITE: case B_BOG_IRON: return {255, 0, 0};  // red
    case B_COPPER_ORE: case B_NATIVE_COPPER: case B_MALACHITE: return {0, 255, 120};  // green
    case B_TIN_ORE: case B_TIN_GRAVEL: return {0, 220, 255};  // cyan
    case B_GALENA: case B_SPHALERITE: return {255, 255, 0};    // yellow
    case B_CLAY: case B_FIRECLAY: return {255, 150, 200};      // pink
    case B_QUARTZ: return {255, 255, 255};                      // white
    case B_OBSIDIAN: return {60, 0, 90};
    default: break;
    }
    // any other resource: bright orange-gold family by id
    unsigned h = b * 2654435761u;
    return RGB{255, (unsigned char)(140 + (h >> 16) % 100), (unsigned char)((h >> 24) % 80)};
}

int main(int argc, char** argv) {
    uint32_t seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    const char* out = argc > 2 ? argv[2] : "slice.ppm";
    int len = argc > 3 ? atoi(argv[3]) : 65536, sx = argc > 4 ? atoi(argv[4]) : 16, sy = argc > 5 ? atoi(argv[5]) : 2;
    VoxelWorld W;
    W.reset(seed);
    v3 sp = W.gen.spawnPoint();
    // [6]: centre "x,z", or "mountain" (the strongest mountain belt on land within 32 km of the spawn)
    if (argc > 6 && strcmp(argv[6], "mountain") == 0) {
        float best = -1, bx = sp.x, bz = sp.z;
        for (int j = -32; j <= 32; j++)
            for (int i = -32; i <= 32; i++) {
                float x = sp.x + i * 1000.0f, zz = sp.z + j * 1000.0f;
                Gen::Tect t = W.gen.tect(x, zz);
                if (W.gen.height(x, zz) < 20) continue;
                if (t.uplift > best) { best = t.uplift; bx = x; bz = zz; }
            }
        sp.x = bx; sp.z = bz;
        fprintf(stderr, "mountain belt: uplift %.2f at %d %d\n", best, (int)bx, (int)bz);
    } else if (argc > 6) sscanf(argv[6], "%f,%f", &sp.x, &sp.z);
    int z = (int)std::floor(sp.z), x0 = (int)std::floor(sp.x) - len / 2;
    int wpx = len / sx, hpx = (YMAX - YMIN + 1) / sy;
    std::vector<RGB> img((size_t)wpx * hpx);
    for (int i = 0; i < wpx; i++) {
        int x = x0 + i * sx;
        int cx = (int)std::floor((double)x / CS), cz = (int)std::floor((double)z / CS);
        Chunk* c = W.chunk(cx, cz, true);
        int lz = z - cz * CS;
        for (int j = 0; j < hpx; j++) {
            int y = YMAX - j * sy;
            int si = (y - YMIN) / SH;
            // the pixel covers sx x sy blocks: show an ore or resource if any is in it, else the first block
            uint8_t b = B_AIR, pick = 0;
            for (int dy = 0; dy < sy && !pick; dy++) {
                int yy = y - dy, ssi = (yy - YMIN) / SH;
                if (ssi < 0) break;
                Section* sec = W.section(*c, ssi);
                if (!sec) continue;
                for (int dx = 0; dx < sx; dx++) {
                    int xx = x + dx, ccx = (int)std::floor((double)xx / CS);
                    Section* s2 = ccx == cx ? sec : W.section(*W.chunk(ccx, cz, true), ssi);
                    uint8_t q = s2 ? s2->get(xx - ccx * CS, (yy - YMIN) % SH, lz) : B_AIR;
                    if (dx == 0 && dy == 0) b = q;
                    if (q >= B_MOSS && q <= B_BLIGHT) { pick = q; break; }  // cave decor (some of it not solid)
                    bool plainRock = q == B_PAHOEHOE || q == B_AA || q == B_COLUMN_BASALT || q == B_PILLOW_BASALT || q == B_PUMICE || q == B_HORNFELS || q == B_SAPROLITE || q == B_RED_SANDSTONE;
                    bool res = solidBlock(q) && !plainRock && !isHostRock(q) && !isLeaves(q) && !isLog(q) && q != B_STONE && q != B_COBBLE && q != B_DIRT &&
                               q != B_GRASS && q != B_SAND && q != B_GRAVEL && q != B_SNOW && q != B_BEDROCK && q != B_MUD;
                    if (res) { pick = q; break; }
                }
            }
            img[(size_t)j * wpx + i] = colourOf(pick ? pick : b, y);
        }
        if (i % 64 == 63) { std::vector<int> f; W.unloadFar(INT32_MIN / 2, INT32_MIN / 2, 0, f); fprintf(stderr, "\r%d/%d", i + 1, wpx); }
    }
    fprintf(stderr, "\n");
    FILE* f = fopen(out, "wb");
    fprintf(f, "P6 %d %d 255\n", wpx, hpx);
    fwrite(img.data(), 3, img.size(), f);
    fclose(f);
    printf("slice through %d %d along X, %d blocks long, %d x %d px (%d blocks/px across, %d down) -> %s\n",
           (int)sp.x, (int)sp.z, len, wpx, hpx, sx, sy, out);
    return 0;
}

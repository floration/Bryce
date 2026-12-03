// Spots file for tools\biomeshots.ps1 from "name x z" lines on stdin: adds the highest ground within 120 blocks
// plus 50, as "name x z y". Usage: spot_heights <seed> < names_xz.txt > spots.txt
#include "voxel.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
int main(int argc, char** argv) {
    Gen g;
    g.seed = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 10) : 1;
    char name[128]; int x, z;
    while (scanf("%127s %d %d", name, &x, &z) == 3) {
        float top = -1e9f;
        for (int j = -120; j <= 120; j += 12)
            for (int i = -120; i <= 120; i += 12) top = std::max(top, g.height((float)x + i, (float)z + j));
        printf("%s %d %d %d\n", name, x, z, std::max(0, (int)top) + 50);
    }
    return 0;
}

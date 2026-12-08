// The paper map (phase 9): it fills in as you walk with a map in your pack (the land within about 48 blocks),
// keeps what it saw (ground colour and height, four samples a chunk side), and holds your own pins. M opens it.
// Drawing is in ui.cpp (mapScreen); the HUD band shows pin distances.
#include "bryce.h"
#include <algorithm>
#include <cmath>
#include <cstring>

std::unordered_map<int64_t, MapCell> g_mapCells;
std::vector<MapPin> g_pins;
static float g_mapAcc = 0;

static int64_t cellKey(int cx, int cz) { return ((int64_t)cx << 32) ^ (int64_t)(uint32_t)cz; }
const MapCell* mapCellAt(int cx, int cz) {
    auto it = g_mapCells.find(cellKey(cx, cz));
    return it == g_mapCells.end() ? nullptr : &it->second;
}
void mapClear() { g_mapCells.clear(); g_pins.clear(); g_mapAcc = 0; }

static bool carriesMap() {
    for (auto& s : PK.s) if (s.item == IT_MAP) return true;
    return false;
}
// Sample one chunk the player can see: ground colour and height on a 4 by 4 grid.
static void survey(Chunk* c, int cx, int cz) {
    MapCell m{};
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
            const Chunk::Col& co = c->col[(j * 4 + 2) * CS + (i * 4 + 2)];
            int k = j * 4 + i;
            bool wet = co.water > co.ground;
            m.h[k] = (int16_t)(wet ? co.water : co.ground);
            m.col[k] = wet ? (uint16_t)(0x8000 | std::min(15, co.water - co.ground)) : (uint16_t)std::min<int>(co.top, 0x7FFF);  // (water: its depth)
        }
    g_mapCells[cellKey(cx, cz)] = m;
}

void updateMap(float dt) {
    g_mapAcc += dt;
    if (g_mapAcc < 1.0f) return;
    g_mapAcc = 0;
    if (!carriesMap() || g_spectator) return;
    int pcx = (int)std::floor(PL.pos.x / CS), pcz = (int)std::floor(PL.pos.z / CS);
    const int R = 3;  // (chunks: about 48 blocks round)
    for (int dz = -R; dz <= R; dz++)
        for (int dx = -R; dx <= R; dx++) {
            if (dx * dx + dz * dz > R * R + 1) continue;
            int cx = pcx + dx, cz = pcz + dz;
            if (g_mapCells.count(cellKey(cx, cz))) continue;
            Chunk* c = W.chunk(cx, cz, false);
            if (c) survey(c, cx, cz);
        }
}

void mapSurveyAround(int r) {  // (v121: the survey drone)
    int pcx = (int)std::floor(PL.pos.x / CS), pcz = (int)std::floor(PL.pos.z / CS);
    for (int dz = -r; dz <= r; dz++)
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dz * dz > r * r + 1) continue;
            Chunk* c = W.chunk(pcx + dx, pcz + dz, false);
            if (c) survey(c, pcx + dx, pcz + dz);
        }
}

bool mapAddPin(int x, int z) {
    if (g_pins.size() >= 40) { say("The map has no room for more pins. Right click one to take it off.", false); return false; }
    MapPin p{};
    p.x = x; p.z = z;
    static const char* names[] = {"camp", "mine", "clay", "field", "ore", "lake", "cave", "hill", "ruin", "marker"};
    int n = (int)g_pins.size();
    snprintf(p.name, sizeof p.name, "%s %d", names[n % 10], n / 10 + 1);
    p.colour = (uint8_t)(n % 6);
    g_pins.push_back(p);
    return true;
}
void mapRemovePin(int i) { if (i >= 0 && i < (int)g_pins.size()) g_pins.erase(g_pins.begin() + i); }

void mapSave(FILE* f) {
    uint32_t n = (uint32_t)g_mapCells.size();
    fwrite(&n, 4, 1, f);
    for (auto& kv : g_mapCells) { fwrite(&kv.first, 8, 1, f); fwrite(&kv.second, sizeof(MapCell), 1, f); }
    n = (uint32_t)g_pins.size();
    fwrite(&n, 4, 1, f);
    for (auto& p : g_pins) fwrite(&p, sizeof p, 1, f);
}
bool mapLoad(FILE* f) {
    mapClear();
    uint32_t n = 0;
    if (fread(&n, 4, 1, f) != 1 || n > 4000000) return false;
    for (uint32_t i = 0; i < n; i++) {
        int64_t k; MapCell m;
        if (fread(&k, 8, 1, f) != 1 || fread(&m, sizeof m, 1, f) != 1) return false;
        g_mapCells[k] = m;
    }
    if (fread(&n, 4, 1, f) != 1 || n > 1000) return false;
    for (uint32_t i = 0; i < n; i++) {
        MapPin p;
        if (fread(&p, sizeof p, 1, f) != 1) return false;
        p.name[sizeof p.name - 1] = 0;
        g_pins.push_back(p);
    }
    return true;
}

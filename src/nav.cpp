// Knowing where you are (v92). Exact X/Y/Z only with GPS (satellites in orbit: a world flag the tech tree sets,
// and, if it names one, a receiver carried). Before that, a nav tower: a beacon set on top of something tall gives
// your chunk while you are in its range. The higher it stands above the ground, the further it reaches.
#include "bryce.h"
#include <algorithm>
#include <cmath>
#include <set>

static std::set<int64_t> g_beacons;
bool (*g_beaconPowered)(int x, int y, int z) = nullptr;
bool g_gpsLaunched = false;
int g_gpsReceiverItem = -1;

bool gpsOn() {
    if (g_spectator) return true;
    if (!g_gpsLaunched) return false;
    if (g_gpsReceiverItem < 0) return true;
    for (auto& s : PK.s) if (s.item == g_gpsReceiverItem) return true;
    return PK.cursor.item == g_gpsReceiverItem;
}

constexpr int BEACON_MIN_RISE = 12;  // blocks above the ground before a tower works
// How far a beacon at this spot reaches (0: too low to work).
float beaconRange(int x, int y, int z) {
    float rise = y - W.gen.height((float)x + 0.5f, (float)z + 0.5f);
    if (rise < BEACON_MIN_RISE) return 0;
    if (g_beaconPowered && !g_beaconPowered(x, y, z)) return 0;  // (no power, no signal)
    return std::min(3000.0f, 32.0f * rise);
}
int beaconRise(int x, int y, int z) { return (int)std::floor(y - W.gen.height((float)x + 0.5f, (float)z + 0.5f)); }

void beaconPlaced(int x, int y, int z) {
    g_beacons.insert(blockKey(x, y, z));
    float r = beaconRange(x, y, z);
    if (r <= 0 && g_beaconPowered && !g_beaconPowered(x, y, z) && beaconRise(x, y, z) >= BEACON_MIN_RISE) { say("The radio beacon is dark: it needs power.", false); return; }
    if (r > 0) say("The nav tower hums. Within " + std::to_string((int)r) + " blocks of it you'll know your chunk.");
    else say("The beacon is too low to reach anyone: set it at least " + std::to_string(BEACON_MIN_RISE) + " blocks above the ground, on a tall tower.", false);
}
void beaconGone(int x, int y, int z) { g_beacons.erase(blockKey(x, y, z)); }

// The chunk you are in, if a working tower reaches you.
bool navChunk(int& cx, int& cz) {
    if (gpsOn()) { cx = fdiv((int)std::floor(PL.pos.x), CS); cz = fdiv((int)std::floor(PL.pos.z), CS); return true; }
    for (int64_t k : g_beacons) {
        int x, y, z;
        unpackKey(k, x, y, z);
        float r = beaconRange(x, y, z);
        if (r <= 0) continue;
        double dx = x + 0.5 - PL.pos.x, dz = z + 0.5 - PL.pos.z;
        if (dx * dx + dz * dz > (double)r * r) continue;
        cx = fdiv((int)std::floor(PL.pos.x), CS);
        cz = fdiv((int)std::floor(PL.pos.z), CS);
        return true;
    }
    return false;
}

template <class T> static void putv(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool getv(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }
void beaconsSave(FILE* f) {
    putv(f, (uint8_t)g_gpsLaunched);
    putv(f, (uint32_t)g_beacons.size());
    for (int64_t k : g_beacons) putv(f, k);
}
bool beaconsLoad(FILE* f) {
    g_beacons.clear();
    uint8_t gps = 0;
    uint32_t n = 0;
    if (!getv(f, gps) || !getv(f, n) || n > 100000) return false;
    g_gpsLaunched = gps != 0;
    for (uint32_t i = 0; i < n; i++) {
        int64_t k;
        if (!getv(f, k)) return false;
        g_beacons.insert(k);
    }
    return true;
}
void beaconsClear() { g_beacons.clear(); g_gpsLaunched = false; }

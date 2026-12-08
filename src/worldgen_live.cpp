// Live world-generation tuning: build\worldgen.ini holds the knobs (genknobs.h); saving it while the game runs
// regenerates the world around the player. Keys: F9 reload now, Shift+F9 a random variation (saved to the file
// and to build\worldgen_vars\), Ctrl+F9 back to defaults, F10 next seed with the same knobs, M the map overlay
// (cycles continentalness, uplift, plains, temperature, moisture, biome, height + water, tectonics, erosion, weirdness, volcanism, age, then off).
// The map is sampled on a worker thread (256x256 at 32 blocks a pixel) and drawn by the HUD (ui.cpp).
#include "bryce.h"
#include <sys/stat.h>
#include <cmath>
#include <cstring>

static std::string g_knobPath;
static long long g_knobTime = 0;
static float g_knobCheckT = 0;
static bool g_knobsFromFile = false;

static long long fileTime(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 ? (long long)st.st_mtime : 0;
}

// ---------------- the map ----------------
static const char* MAP_NAMES[12] = {"continentalness", "uplift (mountain belts)", "plains", "temperature", "moisture", "biome",
                                   "height + water", "tectonics (plates and edges)", "erosion (young sharp .. old worn)",
                                    "weirdness (orange mesas, red hoodoos, teal karst)", "volcanism", "age (recent, aged, old, older)"};
static const int MAP_N = 256;
static const float MAP_BPP = 32;  // blocks per pixel
struct MapJob {
    Gen gen;
    float cx, cz;
    std::vector<Gen::Fields> f;
    volatile LONG done = 0;
};
static MapJob* g_job = nullptr;     // running
static MapJob* g_have = nullptr;    // the last finished one
static HANDLE g_jobThread = nullptr;
static int g_mapMode = -1;          // -1 off
static bool g_mapDirty = true;      // knobs or seed changed: sample again
static GenMapImage g_img;

static DWORD WINAPI mapWorker(void* p) {
    MapJob& j = *(MapJob*)p;
    j.f.resize(MAP_N * MAP_N);
    for (int y = 0; y < MAP_N; y++)
        for (int x = 0; x < MAP_N; x++)
            j.f[y * MAP_N + x] = j.gen.fields(j.cx + (x - MAP_N / 2 + 0.5f) * MAP_BPP, j.cz + (y - MAP_N / 2 + 0.5f) * MAP_BPP);
    InterlockedExchange(&j.done, 1);
    return 0;
}

static v3 ramp(float t) {  // dark blue -> cyan -> green -> yellow -> red
    t = clampf(t, 0, 1);
    static const float c[5][3] = {{20, 30, 110}, {30, 140, 200}, {120, 200, 120}, {240, 220, 70}, {200, 50, 40}};
    float s = t * 4;
    int k = std::min(3, (int)s);
    float f = s - k;
    return v3{c[k][0] + (c[k + 1][0] - c[k][0]) * f, c[k][1] + (c[k + 1][1] - c[k][1]) * f, c[k][2] + (c[k + 1][2] - c[k][2]) * f} * (1 / 255.0f);
}
static v3 biomeCol(int b) {
    const BiomeDef& d = biomeDef(b);
    return v3{(float)d.r, (float)d.g, (float)d.b} * (1 / 255.0f);
}
static const v3 SEA_COL{0.13f, 0.25f, 0.62f};

static void colourMap() {
    g_img.valid = false;
    if (!g_have || g_mapMode < 0) return;
    const auto& F = g_have->f;
    g_img.n = MAP_N;
    g_img.bpp = MAP_BPP;
    g_img.cx = g_have->cx;
    g_img.cz = g_have->cz;
    g_img.name = MAP_NAMES[g_mapMode];
    g_img.mode = g_mapMode;
    g_img.rgb.resize(MAP_N * MAP_N);
    for (int y = 0; y < MAP_N; y++)
        for (int x = 0; x < MAP_N; x++) {
            const Gen::Fields& f = F[y * MAP_N + x];
            bool wet = f.water >= (int)std::floor(f.height);
            v3 c;
            switch (g_mapMode) {
            case 0: c = ramp((f.cont + 150) / 300); if (std::fabs(f.cont) < 2.5f) c = {1, 1, 1}; break;
            case 1: c = ramp(f.uplift); break;
            case 2: c = ramp(f.plains); break;
            case 3: c = ramp(f.temp); break;
            case 4: c = lerp3(v3{0.55f, 0.35f, 0.15f}, v3{0.15f, 0.35f, 0.9f}, clampf(f.moist, 0, 1)); break;
            case 5: c = wet ? SEA_COL : biomeCol(f.biome); break;
            case 7: {
                const Gen::Tect& p = f.t;
                c = p.continental ? v3{0.30f, 0.30f, 0.32f} : v3{0.03f, 0.03f, 0.04f};
                c = lerp3(c, v3{0.92f, 0.15f, 0.10f}, clampf(p.uplift, 0, 1));
                c = lerp3(c, v3{0.15f, 0.35f, 0.95f}, clampf(p.trench, 0, 1));
                c = lerp3(c, v3{0.10f, 0.55f, 0.15f}, clampf(p.rift, 0, 1));
                c = lerp3(c, v3{0.35f, 1.0f, 0.25f}, clampf(p.fault, 0, 1));
                if (p.edge < 60) c = {1, 1, 1};
                break;
            }
            case 8: c = ramp(f.erosion); break;
            case 9: {
                float w = f.weird;
                if (w <= 0) { c = {0, 0, 0}; break; }
                int kind = std::max(0, std::min(2, f.weirdKind));
                float s = clampf(w / (1 + kind), 0, 1);
                static const v3 K[3] = {{1.0f, 0.55f, 0.1f}, {0.95f, 0.12f, 0.1f}, {0.1f, 0.8f, 0.75f}};
                c = K[kind] * (0.25f + 0.75f * s);
                break;
            }
            case 10: {  // black -> red -> yellow-white
                float v = clampf(f.volcanism, 0, 1);
                c = v < 0.5f ? lerp3(v3{0, 0, 0}, v3{0.9f, 0.1f, 0.05f}, v * 2) : lerp3(v3{0.9f, 0.1f, 0.05f}, v3{1, 0.97f, 0.75f}, v * 2 - 1);
                break;
            }
            case 11: {  // four bands: recent green, aged tan, old brown, older dark purple
                static const v3 A[4] = {{0.45f, 0.8f, 0.35f}, {0.85f, 0.75f, 0.45f}, {0.6f, 0.4f, 0.2f}, {0.35f, 0.15f, 0.4f}};
                int band = f.age < 0.25f ? 0 : f.age < 0.5f ? 1 : f.age < 0.75f ? 2 : 3;
                c = wet ? A[band] * 0.45f : A[band];
                break;
            }
            default: {
                if (wet) {
                    float depth = f.water - f.height;
                    c = lerp3(v3{0.25f, 0.5f, 0.85f}, v3{0.05f, 0.12f, 0.4f}, clampf(depth / 60, 0, 1));
                    break;
                }
                float h = f.height;
                if (h < 60) c = lerp3(v3{0.85f, 0.8f, 0.55f}, v3{0.3f, 0.55f, 0.25f}, clampf(h / 12, 0, 1));
                else if (h < 250) c = lerp3(v3{0.3f, 0.55f, 0.25f}, v3{0.45f, 0.4f, 0.3f}, (h - 60) / 190);
                else if (h < 550) c = lerp3(v3{0.45f, 0.4f, 0.3f}, v3{0.55f, 0.55f, 0.55f}, (h - 250) / 300);
                else c = lerp3(v3{0.55f, 0.55f, 0.55f}, v3{0.97f, 0.97f, 1}, clampf((h - 550) / 200, 0, 1));
                // hill shading from the north-west neighbour
                int xn = std::max(0, x - 1), yn = std::max(0, y - 1);
                float dh = f.height - F[yn * MAP_N + xn].height;
                c = c * clampf(1 + dh / 120, 0.55f, 1.35f);
            }
            }
            g_img.rgb[y * MAP_N + x] = c;
        }
    g_img.valid = true;
}

const GenMapImage* genMapImage() { return g_mapMode >= 0 && g_img.valid ? &g_img : nullptr; }
bool genMapOn() { return g_mapMode >= 0; }

static void mapUpdate() {
    if (g_mapMode < 0) return;
    // collect a finished job
    if (g_job && g_job->done) {
        WaitForSingleObject(g_jobThread, INFINITE);
        CloseHandle(g_jobThread);
        g_jobThread = nullptr;
        bool stale = g_job->gen.key() != W.gen.key();
        delete g_have;
        g_have = g_job;
        g_job = nullptr;
        if (stale) g_mapDirty = true;
        colourMap();
    }
    if (g_job) return;
    // sample again when the world changed or the player walked a quarter of the map away from its centre
    float span = MAP_N * MAP_BPP;
    bool moved = !g_have || std::fabs(PL.pos.x - g_have->cx) > span / 4 || std::fabs(PL.pos.z - g_have->cz) > span / 4;
    if (g_mapDirty || moved) {
        g_mapDirty = false;
        g_job = new MapJob;
        g_job->gen = W.gen;
        g_job->cx = std::floor(PL.pos.x / MAP_BPP) * MAP_BPP;
        g_job->cz = std::floor(PL.pos.z / MAP_BPP) * MAP_BPP;
        g_jobThread = CreateThread(nullptr, 0, mapWorker, g_job, 0, nullptr);
    }
}

// ---------------- reload and regenerate ----------------
// A new world from the current knobs and seed; the camera stays where it is (on the ground when walking).
static void regenerate(const char* why) {
    W.gen.ver++;
    dv3 pos = PL.pos;
    float yaw = PL.yaw, pitch = PL.pitch;
    newWorld(W.gen.seed, false);
    if (!g_spectator) {
        int x = (int)std::floor(pos.x), z = (int)std::floor(pos.z);
        pos.y = (float)std::max(W.topSolid(x, z), 0) + 1.01f;
    }
    PL.pos = pos;
    PL.fallFrom = pos.y;
    PL.yaw = yaw;
    PL.pitch = pitch;
    g_mapDirty = true;
    say(why);
}

void genLiveInit(const char* cmdLine) {
    g_knobPath = g_dir + "worldgen.ini";
#ifdef BRYCE_RELEASE
    (void)cmdLine;
    return;  // a release always uses the built-in world-gen knobs (no worldgen.ini)
#endif
    if (const char* t = strstr(cmdLine, "-map ")) g_mapMode = std::max(-1, std::min(11, atoi(t + 5)));  // (shots: map overlay on)
    // shots and smoke runs use the built-in defaults unless given a knob file (-gen path)
    if (const char* t = strstr(cmdLine, "-gen ")) {
        char buf[260] = {};
        sscanf(t + 5, "%259s", buf);
        g_knobPath = buf;
    } else if (g_smoke) {
        return;
    }
    if (fileTime(g_knobPath) == 0) {
        GenKnobs d;
        d.save(g_knobPath.c_str());
    }
    char err[256];
    if (W.gen.k.load(g_knobPath.c_str(), err, sizeof err)) {
        g_knobsFromFile = true;
        if (err[0]) logf("worldgen.ini: %s\n", err);
    }
    g_knobTime = fileTime(g_knobPath);
    logf("world-gen knobs from %s\n", g_knobPath.c_str());
}

void genLiveUpdate(float dt, bool f9, bool f10, bool mapKey, bool shift, bool ctrl) {
    if (mapKey) {
        if (shift) g_mapMode = -1;
        else g_mapMode = g_mapMode >= 11 ? -1 : g_mapMode + 1;
        colourMap();
    }
    if (f10) {
        W.gen.seed++;
        char b[80];
        snprintf(b, sizeof b, "World gen: seed %u (same knobs).", W.gen.seed);
        regenerate(b);
    }
    if (f9) {
        if (ctrl) {
            W.gen.k = GenKnobs{};
            W.gen.k.save(g_knobPath.c_str(), "reset to defaults (Ctrl+F9)");
            g_knobTime = fileTime(g_knobPath);
            regenerate("World gen: knobs back to defaults (saved to worldgen.ini).");
        } else if (shift) {
            static unsigned n = 0;
            n++;
            unsigned rs = GetTickCount() ^ (n * 7919);
            W.gen.k.vary(rs, 0.35f);
            CreateDirectoryA((g_dir + "worldgen_vars").c_str(), nullptr);
            char name[300], hdr[120];
            snprintf(hdr, sizeof hdr, "random variation %u (Shift+F9), seed %u", rs, W.gen.seed);
            snprintf(name, sizeof name, "%sworldgen_vars\\var_%u.txt", g_dir.c_str(), rs);
            W.gen.k.save(name, hdr);
            W.gen.k.save(g_knobPath.c_str(), hdr);
            g_knobTime = fileTime(g_knobPath);
            char b[200];
            snprintf(b, sizeof b, "World gen: random variation %u (saved to worldgen.ini and worldgen_vars).", rs);
            regenerate(b);
        } else {
            char err[256];
            if (W.gen.k.load(g_knobPath.c_str(), err, sizeof err)) {
                g_knobTime = fileTime(g_knobPath);
                regenerate(err[0] ? err : "World gen: worldgen.ini reloaded.");
            } else say("World gen: can't read worldgen.ini.", false);
        }
    }
    // the file was saved: reload, and regenerate if anything changed
    g_knobCheckT -= dt;
    if (g_knobCheckT <= 0 && !g_knobPath.empty() && (g_knobsFromFile || !g_smoke)) {
        g_knobCheckT = 0.5f;
        long long t = fileTime(g_knobPath);
        if (t && t != g_knobTime) {
            g_knobTime = t;
            GenKnobs k = W.gen.k;
            char err[256];
            if (k.load(g_knobPath.c_str(), err, sizeof err) && !(k == W.gen.k)) {
                W.gen.k = k;
                regenerate(err[0] ? err : "World gen: worldgen.ini changed, world regenerated.");
            } else if (err[0]) say(err, false);
        }
    }
    mapUpdate();
}

// The game's side of sound (the audio pass): which music fits the moment, the screens opening and closing, the work
// going on near the player (campfires, smelters, the tech tree's stations and machines), batches finishing, and the
// vehicle in hand. All of it is sent to the mixer in audio.cpp; soundTick runs every frame (app.cpp).
#include "bryce.h"
#include "content.h"
#include "content_b4.h"
#include <cmath>
#include <cstring>
#include <unordered_map>

extern float g_wxTemp;

static uint32_t s_rng = 0x9E3779B9u;
float sndRand() { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return (s_rng & 0xFFFFFF) / 16777216.0f; }

static double s_clock = 0;
// An interface sound, at most once per short moment (shift-click making sixteen is one sound, not sixteen).
void uiSnd(int snd, float vol, float pitch) {
    static double last[SND_COUNT] = {};
    if (snd < 0 || snd >= SND_COUNT || s_clock - last[snd] < 0.06) return;
    last[snd] = s_clock;
    sndPlay(snd, vol, pitch);
}

// What a tool striking this block sounds like.
int digSound(BlockId b) {
    if (b >= B_COUNT) return SND_DIG_SOFT;
    const char* n = BLOCKS[b].name;
    if (isLeaves(b) || isCover(b)) return SND_DIG_LEAF;
    if (isLog(b) || b == B_PLANKS || strstr(n, "plank") || strstr(n, "wood") || strstr(n, "Wood") || strstr(n, "log")) return SND_DIG_WOOD;
    if (isRock(b) || isHostRock(b) || b == B_COBBLE || strstr(n, "stone") || strstr(n, "Stone") || strstr(n, "ore") || strstr(n, "brick") ||
        strstr(n, "ite") || strstr(n, "Ice") || strstr(n, "ice") || strstr(n, "glass") || strstr(n, "metal") || strstr(n, "iron"))
        return SND_DIG_STONE;
    return SND_DIG_SOFT;
}

// ---------------- the music's mood ----------------
static int moodNow() {
    if (g_screen == SCR_TITLE) return MUS_TITLE;
    if (g_screen == SCR_ENDING) return MUS_ENDING;
    if (PL.hp <= 0) return MUS_NONE;
    float depth, lava;
    bool roofed;
    weatherSoundPlace(depth, roofed, lava);
    static bool under = false;  // (with some give, so a cave mouth doesn't flip it back and forth)
    under = under ? (depth > 5 && roofed) : (depth > 12 && roofed);
    if (under) return g_eye.y < -400 || lava > 0.04f ? MUS_DEEP : MUS_CAVE;
    float t = g_sunT;
    if (t > 0.2f && t < 0.33f) return MUS_DAWN;
    if (t >= 0.33f && t < 0.71f) return g_wxTemp < 0.22f ? MUS_COLD : MUS_DAY;
    if (t >= 0.71f && t < 0.8f) return MUS_DUSK;
    return MUS_NIGHT;
}

// ---------------- the work around ----------------
static void addWork(WorkScene& w, int kind, dv3 at, float strength) {
    v3 d{(float)(at.x - g_eye.x), (float)(at.y - g_eye.y), (float)(at.z - g_eye.z)};
    float dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    float v = strength / (1 + dist * dist * 0.012f);  // (about half at 9 blocks)
    if (v < 0.01f) return;
    v3 right{std::cos(PL.yaw), 0, std::sin(PL.yaw)};
    float pan = dist > 0.5f ? (d.x * right.x + d.z * right.z) / dist * 0.8f : 0;
    if (v > w.lvl[kind]) w.pan[kind] = pan;           // (heard from the loudest)
    w.lvl[kind] = 1 - (1 - w.lvl[kind]) * (1 - v);    // (several together are louder, never past 1)
}
static int workKind(const CStation& st, const char* status) {
    auto has = [](const char* s, const char* w) { return s && strstr(s, w) != nullptr; };
    bool steam = has(st.name, "team") || has(st.needText, "team");
    if (status && has(status, "Burning")) return WK_FIRE;  // (a hearth or brazier burning with nothing to do)
    if (status) return -1;                                 // (idle, or waiting on something)
    if (steam) return WK_STEAM;
    if (has(st.needText, "lectric") || has(st.help, "lectric")) return WK_HUM;
    if (st.need == NEED_POWER) return WK_GEARS;
    if (st.fuel) return has(st.name, "earth") || has(st.name, "razier") || has(st.name, "oven") || has(st.name, "Oven") ? WK_FIRE : WK_FURNACE;
    return -1;
}
static int outCount(const Slot* s, int n) { int c = 0; for (int i = 0; i < n; i++) if (s[i].item >= 0) c += s[i].count; return c; }
static void scanWork(WorkScene& w) {
    static std::unordered_map<int64_t, int> made;  // what each was holding made, last look: more means a batch finished
    const double R2 = 40.0 * 40.0;
    auto nearOf = [&](int64_t k, int& x, int& y, int& z) {
        unpackKey(k, x, y, z);
        double dx = x + 0.5 - g_eye.x, dy = y + 0.5 - g_eye.y, dz = z + 0.5 - g_eye.z;
        return dx * dx + dy * dy + dz * dz < R2 && W.chunk(fdiv(x, CS), fdiv(z, CS), false) != nullptr;
    };
    auto done = [&](int64_t k, int now, dv3 at, float pitch) {
        auto it = made.find(k);
        if (it != made.end() && now > it->second) sndAt(SND_STATION_DONE, at, 0.6f, pitch);
        made[k] = now;
    };
    int x, y, z;
    for (auto& kv : g_fires) {
        if (!nearOf(kv.first, x, y, z)) continue;
        if (W.get(x, y, z) == B_CAMPFIRE_LIT) addWork(w, WK_FIRE, blockCentre(x, y, z), 0.8f);
        done(kv.first, outCount(kv.second.out, FIRE_LANES), blockCentre(x, y, z), 0.85f);
    }
    for (auto& kv : g_smelters) {
        if (!nearOf(kv.first, x, y, z)) continue;
        if (W.get(x, y, z) == B_SMELTER_LIT) addWork(w, WK_FURNACE, blockCentre(x, y, z), 0.9f);
        done(kv.first, outCount(&kv.second.out, 1), blockCentre(x, y, z), 0.9f);
    }
    for (auto& kv : g_cproc) {
        if (!nearOf(kv.first, x, y, z)) continue;
        const CStation* st = contentStationAt(W.get(x, y, z));
        if (!st || st->type != ST_PROCESS) continue;
        int k = workKind(*st, contentStatus(kv.first));
        if (k >= 0) addWork(w, k, blockCentre(x, y, z), k == WK_HUM ? 0.7f : 0.8f);
        done(kv.first, outCount(kv.second.out, 2), blockCentre(x, y, z), 1.0f);
    }
    if (made.size() > 4096) made.clear();
}
// The vehicle in hand: what drives it.
static int engineOf(int item) {
    switch (item) {
    case 6978: case 6996: case 6979: case 7160: case 7008: return ENG_STEAM;  // steam tractor, steamroller, locomotive, paddle steamer, log skidder
    case 7111: case 7146: case 7458: case 7459: case 7460: case 7474: case 7466: case 7504: case 7149: case 7157: case 7463: return ENG_MOTOR;
    case 7556: case 7624: case 7147: case 7165: case 7164: return ENG_ELECTRIC;  // electric vehicle, rover, powered rail, tram, submarine
    case 7527: case 7622: return ENG_JET;
    case 7505: return ENG_ROTOR;  // helicopter
    }
    return ENG_NONE;
}

void soundTick(float dt) {
    s_clock += dt;
    // the music's mood, held a few seconds before a change counts (dawn into day, a short dip underground)
    {
        static int sent = -1, cand = -1;
        static float candT = 0;
        int m = moodNow();
        if (m != cand) { cand = m; candT = 0; }
        candT += dt;
        bool now = m == MUS_TITLE || m == MUS_ENDING || m == MUS_NONE || sent < 0;
        if (m != sent && (now || candT > 6)) { sent = m; sndMusic(m); }
    }
    // dying: a sting
    {
        static float lastHp = 100;
        if (lastHp > 0 && PL.hp <= 0 && g_screen != SCR_TITLE) sndSting(STING_DEATH);
        lastHp = PL.hp;
    }
    // screens opening and closing
    {
        static int last = SCR_TITLE;
        if (g_screen != last) {
            bool quiet = g_screen == SCR_TITLE || last == SCR_TITLE || g_screen == SCR_ENDING;
            if (!quiet) {
                if (last == SCR_NONE) uiSnd(SND_UI_OPEN, 0.5f, 0.95f + 0.1f * sndRand());
                else if (g_screen == SCR_NONE) uiSnd(SND_UI_CLOSE, 0.45f, 0.95f + 0.1f * sndRand());
                else uiSnd(SND_UI_OPEN, 0.35f, 1.15f);
            }
            last = g_screen;
        }
    }
    if (g_screen == SCR_TITLE || g_smoke) { sndWork(WorkScene{}); return; }
    // the work around, looked over a few times a second
    static WorkScene ws;
    static float scanT = 0;
    if ((scanT -= dt) <= 0) {
        scanT = 0.25f;
        WorkScene w;
        scanWork(w);
        for (int i = 0; i < WK_COUNT; i++) { ws.lvl[i] = w.lvl[i]; ws.pan[i] = w.pan[i]; }
    }
    // the vehicle in hand
    ws.engine = ENG_NONE; ws.load = 0;
    if (!g_spectator && PL.hp > 0) {
        int e = engineOf(heldItem());
        if (e != ENG_NONE) {
            float sp = std::sqrt(PL.vel.x * PL.vel.x + PL.vel.z * PL.vel.z);
            float mul = 1;
            if (contentAirMode(heldItem(), &mul) == 1 && !PL.onGround) sp = std::max(sp, 6.0f);
            ws.engine = e;
            ws.load = std::min(1.0f, sp / 14.0f);
        }
    }
    sndWork(ws);
}

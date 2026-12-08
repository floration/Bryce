// Sound: every sound is synthesized here, nothing is read from files. A mixer thread feeds Windows' waveOut
// (44.1 kHz stereo) with
//   - beds that fade with the Ambience the game sends (wind, rain on open ground or on a roof, the sea's waves,
//     running water, the cave's drips and hum, lava's rumble), muffled when the head is under water, with an echo
//     that grows underground;
//   - a living chorus scheduled from the same Ambience: birdsong phrases by day, crickets at dusk and night,
//     cicadas in warm daytime, frogs by water at night, owls in night woods;
//   - one-shot sounds the game asks for (sndPlay, sndAt): footsteps by ground, splashes, hits, the player hurt,
//     deaths, thunder, blocks breaking and placed, and the creatures' voices (lowing, bleats, howls, roars,
//     grunts, squeaks, birdcalls, caws, hoots, croaks, hisses, buzzing, chirps, whale song).
#include "bryce.h"
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

float g_volume = 0.8f;
float g_fxVol = 1.0f, g_ambVol = 1.0f;
float g_musicVol = 1.0f;

namespace {
const int SR = 44100, BUF = 1024, NBUF = 4;
const float TAU = 6.2831853f;
HWAVEOUT g_wo = nullptr;
WAVEHDR g_hdr[NBUF];
int16_t g_pcm[NBUF][BUF * 2];
HANDLE g_event = nullptr, g_thread = nullptr;
volatile bool g_run = false;
CRITICAL_SECTION g_cs;

struct Cmd { int snd; float vol, pitch, pan, delay; };
Cmd g_cmds[128];
int g_ncmd = 0;
Ambience g_ambShared, g_amb, g_cur;  // set by the game; copied in; faded toward
float g_volShared = 0.8f;

uint32_t g_rng = 0x2545F491u;
inline float frand() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (g_rng & 0xFFFFFF) / 16777216.0f; }
inline float noise() { return frand() * 2 - 1; }
inline float sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
inline float env(float t, float a, float d) { return t < 0 ? 0 : t < a ? t / a : std::exp(-(t - a) / d); }  // attack, then exponential decay
inline float hump(float u) { return u <= 0 || u >= 1 ? 0 : std::sin(3.1415927f * u); }

// ---------------- one-shot voices ----------------
// Voice kinds: the game's sounds (Snd) and the chorus's own (birdsong phrases, cricket trains ...).
enum { V_BIRDSONG = SND_COUNT, V_CRICKETS, V_CICADA, V_FROG, V_OWL, V_DRIP, V_BLOOP, V_BUBBLE, V_COUNT };
struct Voice {
    bool on = false;
    int kind = 0;
    float t = 0, dur = 1, vol = 1, pitch = 1, pan = 0, delay = 0;
    float ph = 0, ph2 = 0, lp = 0, lp2 = 0, lp3 = 0, hp = 0;
    uint32_t seed = 0;
    float p[6] = {};  // per kind
};
Voice g_v[64];

float durationOf(int k, const Voice& v) {
    switch (k) {
    case SND_STEP_GRASS: case SND_STEP_STONE: case SND_STEP_SAND: case SND_STEP_SNOW: case SND_STEP_WOOD: return 0.12f;
    case SND_STEP_WATER: return 0.3f;
    case SND_SPLASH: return 0.8f;
    case SND_HIT: return 0.18f;
    case SND_HURT: return 0.35f;
    case SND_MOB_DIE: return 0.7f;
    case SND_THUNDER: return 5.5f;
    case SND_THUNDER_NEAR: return 5.0f;
    case SND_BREAK: return 0.35f;
    case SND_PLACE: return 0.15f;
    case SND_CALL_LOW: return 1.5f;
    case SND_CALL_BLEAT: return 0.7f;
    case SND_CALL_HOWL: return 3.2f;
    case SND_CALL_ROAR: return 1.4f;
    case SND_CALL_GRUNT: return 0.55f;
    case SND_CALL_SQUEAK: return 0.45f;
    case SND_CALL_BIRD: return 1.4f;
    case SND_CALL_CAW: return 1.1f;
    case SND_CALL_HOOT: return 1.8f;
    case SND_CALL_CROAK: return 0.7f;
    case SND_CALL_HISS: return 1.0f;
    case SND_CALL_BUZZ: return 1.0f;
    case SND_CALL_CHIRP: return 1.4f;
    case SND_CALL_WHALE: return 3.5f;
    case V_BIRDSONG: return v.p[0] * v.p[1] + 0.2f;
    case V_CRICKETS: return 1.5f + v.p[0];
    case V_CICADA: return 3.5f;
    case V_FROG: return 0.25f + 0.28f * v.p[0];
    case V_OWL: return 0.5f + 0.75f * v.p[0];
    case V_DRIP: return 0.9f;
    case V_BLOOP: return 0.9f;
    case V_BUBBLE: return 0.25f;
    default: return 0.5f;
    }
}

void startVoice(int k, float vol, float pitch, float pan, float delay) {
    Voice* best = nullptr;
    for (auto& v : g_v) if (!v.on) { best = &v; break; }
    if (!best) {  // all busy: replace the quietest that is furthest along
        float bs = 1e9f;
        for (auto& v : g_v) { float sc = v.vol * (1 - v.t / v.dur); if (sc < bs) { bs = sc; best = &v; } }
    }
    Voice& v = *best;
    v = Voice{};
    v.on = true; v.kind = k; v.vol = vol; v.pitch = pitch; v.pan = std::max(-1.0f, std::min(1.0f, pan)); v.delay = delay;
    v.seed = (uint32_t)(frand() * 4e9f);
    switch (k) {  // the chorus picks its own variety
    case V_BIRDSONG: v.p[0] = (float)(3 + (int)(frand() * 6)); v.p[1] = 0.07f + frand() * 0.12f; v.p[2] = 1800 + frand() * 3200; v.p[3] = (float)(int)(frand() * 4); v.p[4] = 0.5f + frand(); break;  // notes, note gap, base pitch, pattern, sweep
    case V_CRICKETS: v.p[0] = frand() * 1.5f; v.p[1] = 3800 + frand() * 1400; v.p[2] = 0.35f + frand() * 0.4f; break;  // extra length, carrier, chirp period
    case V_FROG: v.p[0] = (float)(1 + (int)(frand() * 3)); v.p[1] = 160 + frand() * 260; break;  // croaks, pitch
    case V_OWL: v.p[0] = (float)(2 + (int)(frand() * 3)); v.p[1] = 330 + frand() * 120; break;  // hoots, pitch
    case V_DRIP: v.p[1] = 1400 + frand() * 2200; break;
    case V_BLOOP: v.p[1] = 50 + frand() * 40; break;
    case V_BUBBLE: v.p[1] = 500 + frand() * 900; break;
    case SND_THUNDER: case SND_THUNDER_NEAR: for (int i = 0; i < 6; i++) v.p[i] = frand(); break;
    case SND_CALL_BIRD: v.p[0] = 2200 + frand() * 2400; v.p[1] = (float)(int)(frand() * 3); break;
    default: break;
    }
    v.dur = durationOf(k, v);
}

// One sample of a voice (mono); time-based shapes, with a little state for oscillators and filters.
float voiceSample(Voice& v) {
    float t = v.t, P = v.pitch, o = 0;
    auto sine = [&](float& ph, float f) { ph += f / SR; ph -= std::floor(ph); return std::sin(TAU * ph); };
    auto saw = [&](float& ph, float f) { ph += f / SR; ph -= std::floor(ph); return ph * 2 - 1; };
    auto lowp = [](float& s, float x, float a) { s += a * (x - s); return s; };
    switch (v.kind) {
    // footsteps: a short filtered burst, its colour by the ground
    case SND_STEP_GRASS: o = lowp(v.lp, noise(), 0.22f) * env(t, 0.004f, 0.03f) * 1.6f; break;
    case SND_STEP_STONE: { float n = noise(); float h = n - lowp(v.lp, n, 0.3f); o = (h * 0.5f + lowp(v.lp2, n, 0.5f) * 0.4f) * env(t, 0.001f, 0.018f); break; }
    case SND_STEP_SAND: o = lowp(v.lp, noise(), 0.12f) * env(t, 0.02f, 0.04f) * 1.8f; break;
    case SND_STEP_SNOW: o = (lowp(v.lp, noise(), 0.35f) * (frand() < 0.3f ? 1.4f : 0.5f)) * env(t, 0.015f, 0.05f) * 1.2f; break;
    case SND_STEP_WOOD: o = (sine(v.ph, 170 * P) * 0.7f + lowp(v.lp, noise(), 0.3f) * 0.5f) * env(t, 0.002f, 0.03f); break;
    case SND_STEP_WATER: o = lowp(v.lp, noise(), 0.08f + 0.2f * hump(t / 0.3f)) * hump(t / 0.3f) * 1.4f; break;
    case SND_SPLASH: { float e = env(t, 0.01f, 0.18f); o = (lowp(v.lp, noise(), 0.05f + 0.4f * e) * 1.6f + sine(v.ph, 90 + 200 * e) * 0.2f * e) * e; break; }
    case SND_HIT: o = (sine(v.ph, (130 * std::exp(-t * 18) + 55) * P) * 0.9f + lowp(v.lp, noise(), 0.4f) * 0.6f * std::exp(-t * 60)) * env(t, 0.002f, 0.05f); break;
    case SND_HURT: { float f = (190 - 80 * t / 0.35f) * P; float s = saw(v.ph, f); o = lowp(v.lp2, lowp(v.lp, s, 0.18f), 0.3f) * hump(t / 0.35f) * 1.4f; break; }
    case SND_MOB_DIE: { float f = (420 * std::exp(-t * 3) + 70) * P; o = lowp(v.lp, saw(v.ph, f), 0.15f) * hump(t / 0.7f) * 1.2f; break; }
    case SND_THUNDER: case SND_THUNDER_NEAR: {  // a crack (near), then the roll: rumbling noise with slow random swells
        bool nearb = v.kind == SND_THUNDER_NEAR;
        float roll = 0;
        for (int i = 0; i < 4; i++) roll += hump((t - v.p[i] * 2.2f) / (1.2f + v.p[i + 1] * 1.6f)) * (0.5f + v.p[i] * 0.5f);
        v.lp2 += (noise() - v.lp2) * 0.015f;  // (brown noise)
        float rumble = lowp(v.lp, v.lp2 * 6, 0.03f) * (roll * 0.8f + 0.3f) * std::min(1.0f, t * 4) * std::exp(-t * 0.45f);
        float crack = nearb ? lowp(v.lp3, noise(), 0.6f) * std::exp(-t * 9) * 1.4f + noise() * std::exp(-t * 30) * 0.6f : 0;
        o = rumble * 2.2f + crack;
        break;
    }
    case SND_BREAK: o = (lowp(v.lp, noise(), 0.15f + 0.3f * std::exp(-t * 10)) * 1.4f + sine(v.ph, 90 * P) * 0.5f * std::exp(-t * 20)) * env(t, 0.002f, 0.08f); break;
    case SND_PLACE: o = (sine(v.ph, 140 * P) * 0.8f + lowp(v.lp, noise(), 0.25f) * 0.4f) * env(t, 0.002f, 0.035f); break;
    // creature voices
    case SND_CALL_LOW: {  // lowing, bellowing: a buzzy low tone rising then falling, through a soft mouth
        float u = t / 1.5f, f = (95 + 35 * hump(u * 0.8f) - 15 * u) * P;
        o = lowp(v.lp2, lowp(v.lp, saw(v.ph, f * (1 + 0.01f * std::sin(t * 30))), 0.08f), 0.25f) * hump(std::min(1.0f, u * 1.15f)) * 3.0f;
        break;
    }
    case SND_CALL_BLEAT: {  // bleat: a nasal tone with a fast tremble
        float u = t / 0.7f, f = (330 + 40 * hump(u)) * P;
        o = lowp(v.lp, saw(v.ph, f), 0.25f) * hump(u) * (0.65f + 0.35f * std::sin(t * TAU * 17)) * 1.6f;
        break;
    }
    case SND_CALL_HOWL: {  // a howl: rises, holds with vibrato, falls away
        float u = t / 3.2f, f = (330 + 260 * hump(std::min(1.0f, u * 1.3f)) + 8 * std::sin(t * TAU * 5)) * P;
        o = (sine(v.ph, f) * 0.8f + sine(v.ph2, f * 2) * 0.15f) * hump(u) * 0.9f;
        break;
    }
    case SND_CALL_ROAR: {  // a roar or growl: rough low noise and tone, beating
        float u = t / 1.4f, f = (80 + 50 * hump(u)) * P;
        float rough = 0.6f + 0.4f * std::sin(t * TAU * 28);
        o = lowp(v.lp2, lowp(v.lp, saw(v.ph, f) * 0.7f + noise() * 0.6f, 0.12f), 0.3f) * hump(std::min(1.0f, u * 1.1f)) * rough * 3.2f;
        break;
    }
    case SND_CALL_GRUNT: {  // two short grunts
        float u = std::fmod(t, 0.27f) / 0.2f;
        o = lowp(v.lp, saw(v.ph, 110 * P) * 0.7f + noise() * 0.4f, 0.15f) * hump(std::min(u, 1.0f)) * 2.4f;
        break;
    }
    case SND_CALL_SQUEAK: {  // a few squeaks
        int n = (int)(t / 0.13f); float u = std::fmod(t, 0.13f) / 0.07f;
        o = n < 3 ? sine(v.ph, (2600 + 600 * (n & 1) + 900 * u) * P) * hump(std::min(u, 1.0f)) * 0.5f : 0;
        break;
    }
    case SND_CALL_BIRD: {  // a birdcall: two or three swept whistles
        int n = (int)(t / 0.3f); float u = std::fmod(t, 0.3f) / 0.18f;
        float sweep = v.p[1] < 1 ? u : v.p[1] < 2 ? 1 - u : hump(u);
        o = n < 3 + (int)v.p[1] % 2 && u < 1 ? sine(v.ph, (v.p[0] + 1200 * sweep) * P) * hump(u) * 0.45f : 0;
        break;
    }
    case SND_CALL_CAW: {  // caw, quack, honk: harsh nasal bursts
        int n = (int)(t / 0.35f); float u = std::fmod(t, 0.35f) / 0.22f;
        float f = (620 - 120 * u) * P;
        o = n < 3 && u < 1 ? lowp(v.lp, saw(v.ph, f) + noise() * 0.25f, 0.35f) * hump(u) * 1.0f : 0;
        break;
    }
    case SND_CALL_HOOT: case V_OWL: {  // hoo hoo: soft round tones
        float per = 0.55f; int n = (int)(t / per); float u = std::fmod(t, per) / 0.38f;
        float f = (v.kind == V_OWL ? v.p[1] : 380.0f) * P * (1 - 0.06f * u);
        int cnt = v.kind == V_OWL ? (int)v.p[0] : 3;
        o = n < cnt && u < 1 ? (sine(v.ph, f) + 0.1f * noise()) * std::pow(hump(u), 0.6f) * 0.8f : 0;
        break;
    }
    case SND_CALL_CROAK: case V_FROG: {  // croaks: pulsed buzzy tones (a ribbit)
        float per = 0.28f; int n = (int)(t / per); float u = std::fmod(t, per) / 0.17f;
        int cnt = v.kind == V_FROG ? (int)v.p[0] : 2;
        float f = (v.kind == V_FROG ? v.p[1] : 220.0f) * P;
        float pulse = 0.5f + 0.5f * std::sin(t * TAU * 55);
        o = n < cnt && u < 1 ? lowp(v.lp, saw(v.ph, f * (1 + 0.15f * u)), 0.3f) * hump(u) * pulse * 1.6f : 0;
        break;
    }
    case SND_CALL_HISS: { float n = noise(); o = (n - lowp(v.lp, n, 0.35f)) * hump(t / 1.0f) * 0.5f; break; }
    case SND_CALL_BUZZ: o = lowp(v.lp, saw(v.ph, 210 * P * (1 + 0.04f * std::sin(t * 9))), 0.4f) * hump(t / 1.0f) * 0.35f; break;
    case SND_CALL_CHIRP: case V_CRICKETS: {  // cricket chirps: trains of short carrier pulses
        float per = v.kind == V_CRICKETS ? v.p[2] : 0.4f, car = v.kind == V_CRICKETS ? v.p[1] : 4500.0f;
        float ct = std::fmod(t, per);
        int pn = (int)(ct / 0.035f); float pu = std::fmod(ct, 0.035f) / 0.022f;
        float a = pn < 4 && pu < 1 ? hump(pu) : 0;
        o = sine(v.ph, car * P) * a * 0.35f * hump(t / v.dur);
        break;
    }
    case SND_CALL_WHALE: {  // whale song (lower) or dolphin whistles (higher): slow sweeping tones
        float u = t / 3.5f, f = (240 + 180 * std::sin(u * 5.0f + v.seed % 7) + 60 * std::sin(u * 13)) * P;
        o = lowp(v.lp, sine(v.ph, f) + 0.3f * sine(v.ph2, f * 1.5f), 0.4f) * hump(u) * 0.6f;
        break;
    }
    case V_BIRDSONG: {  // a phrase of notes: rising, falling, a trill or warbling, on its own pitch
        int notes = (int)v.p[0]; float gap = v.p[1];
        int n = (int)(t / gap); float u = std::fmod(t, gap) / (gap * 0.75f);
        if (n < notes && u < 1) {
            float base = v.p[2] * P * (1 + 0.08f * ((v.seed >> (n % 16)) & 3));
            int pat = (int)v.p[3];
            float sweep = pat == 0 ? u : pat == 1 ? 1 - u : pat == 2 ? 0.5f + 0.5f * std::sin(u * TAU * 3) : (n & 1 ? u : 1 - u);
            o = sine(v.ph, base * (1 + 0.35f * v.p[4] * sweep)) * hump(u) * 0.4f;
        }
        break;
    }
    case V_CICADA: {  // a cicada's rising, falling buzz
        float u = t / 3.5f, a = hump(u) * (0.6f + 0.4f * std::sin(t * TAU * 160));
        float n = noise();
        o = (sine(v.ph, 5200 * P) * 0.5f + (n - lowp(v.lp, n, 0.5f)) * 0.4f) * a * 0.3f;
        break;
    }
    case V_DRIP: {  // a drop into a pool: a quick downward plink, and its echoes off the walls
        auto drip = [&](float tt) { if (tt < 0) return 0.0f; float f = v.p[1] * P; float ph = f * tt + f * 1.5f * (1 - std::exp(-tt * 50)) / 50; return std::sin(TAU * ph) * std::exp(-tt * 28); };
        o = (drip(t) + 0.35f * drip(t - 0.17f) + 0.15f * drip(t - 0.39f)) * 0.5f;
        break;
    }
    case V_BLOOP: { float f = v.p[1] * (1 + std::exp(-t * 6)); o = (sine(v.ph, f) * 0.8f + lowp(v.lp, noise(), 0.05f) * 1.5f) * hump(t / 0.9f) * 0.8f; break; }
    case V_BUBBLE: { float f = v.p[1] * (1 + 2 * t); o = sine(v.ph, f) * hump(t / 0.25f) * 0.25f; break; }
    }
    return o;
}

// ---------------- the beds ----------------
struct Bed { float lp = 0, lp2 = 0, lp3 = 0, hp = 0, a = 0, b = 0; };
Bed bWindL, bWindR, bRainL, bRainR, bRoof, bSurf, bStream, bCave, bLava;
float g_gust = 0.5f, g_gustT = 0, g_swellPh = 0, g_burble = 0, g_t = 0;
// echo (underground) and the under-water muffle
const int ECHO = SR / 4;
float g_echoL[ECHO], g_echoR[ECHO];
int g_echoI = 0;
float g_muffL = 0, g_muffR = 0;
// the chorus's timers
float g_nextBird = 1, g_nextCricket = 2, g_nextCicada = 4, g_nextFrog = 3, g_nextOwl = 8, g_nextDrip = 2, g_nextBloop = 3, g_nextBubble = 1;

void chorus(float dt) {
    const Ambience& A = g_cur;
    auto due = [&](float& timer, float rate, float jitter) {  // rate: events a second at full strength
        if (rate <= 0.001f) { timer = std::max(timer, 0.5f); return false; }
        timer -= dt;
        if (timer > 0) return false;
        timer = (0.3f + frand() * jitter) / rate;
        return true;
    };
    if (due(g_nextBird, A.birds * 0.9f, 1.4f)) startVoice(V_BIRDSONG, 0.25f + 0.55f * frand(), 1, noise() * 0.9f, 0);
    if (due(g_nextCricket, A.crickets * 1.4f, 1.2f)) startVoice(V_CRICKETS, 0.15f + 0.35f * frand(), 0.95f + 0.1f * frand(), noise() * 0.9f, 0);
    if (due(g_nextCicada, A.cicadas * 0.35f, 1.5f)) startVoice(V_CICADA, 0.2f + 0.3f * frand(), 0.9f + 0.2f * frand(), noise() * 0.8f, 0);
    if (due(g_nextFrog, A.frogs * 1.2f, 1.3f)) startVoice(V_FROG, 0.3f + 0.4f * frand(), 0.85f + 0.3f * frand(), noise() * 0.9f, 0);
    if (due(g_nextOwl, A.owls * 0.12f, 1.5f)) startVoice(V_OWL, 0.3f + 0.3f * frand(), 1, noise() * 0.8f, 0);
    if (due(g_nextDrip, A.cave * 0.7f, 1.6f)) startVoice(V_DRIP, 0.2f + 0.5f * frand(), 0.9f + 0.3f * frand(), noise() * 0.9f, 0);
    if (due(g_nextBloop, A.lava * 0.5f, 1.5f)) startVoice(V_BLOOP, 0.4f + 0.4f * frand(), 1, noise() * 0.6f, 0);
    if (due(g_nextBubble, A.under * 1.5f, 1.2f)) startVoice(V_BUBBLE, 0.3f * frand() + 0.1f, 1, noise() * 0.6f, 0);
}

void mix(int16_t* out, int frames) {
    // take what the game sent
    EnterCriticalSection(&g_cs);
    g_amb = g_ambShared;
    float vol = g_volShared;
    for (int i = 0; i < g_ncmd; i++) startVoice(g_cmds[i].snd, g_cmds[i].vol, g_cmds[i].pitch, g_cmds[i].pan, g_cmds[i].delay);
    g_ncmd = 0;
    LeaveCriticalSection(&g_cs);
    // fade the beds toward the new ambience (about a second)
    float k = std::min(1.0f, frames / (float)SR * 1.2f);
    float* c = &g_cur.wind; const float* a = &g_amb.wind;
    for (size_t i = 0; i < sizeof(Ambience) / sizeof(float); i++) c[i] += (a[i] - c[i]) * k;
    float dt = frames / (float)SR;
    chorus(dt);
    const Ambience& A = g_cur;
    // gusts wander
    g_gustT -= dt;
    if (g_gustT <= 0) { g_gustT = 1 + frand() * 4; g_gust = 0.25f + frand() * (0.6f + 0.4f * A.gust); }
    for (int s = 0; s < frames; s++) {
        g_t += 1.0f / SR;
        float L = 0, R = 0;
        // wind: low rushing noise, brighter and gustier in storms
        static float gustNow = 0.5f;
        gustNow += (g_gust - gustNow) * 0.00004f;
        if (A.wind > 0.002f) {
            float cut = 0.006f + 0.03f * gustNow * (0.5f + A.gust);
            float wl = bWindL.lp2 += cut * ((bWindL.lp += cut * (noise() - bWindL.lp)) - bWindL.lp2);
            float wr = bWindR.lp2 += cut * ((bWindR.lp += cut * (noise() - bWindR.lp)) - bWindR.lp2);
            float g = A.wind * (0.4f + gustNow) * 9.0f;
            L += wl * g; R += wr * g;
        }
        // rain on open ground: a fizz and the patter of drops; on a roof: a duller drumming
        if (A.rain > 0.002f) {
            float nl = noise(), nr = noise();
            float hl = nl - (bRainL.lp += 0.25f * (nl - bRainL.lp)), hr = nr - (bRainR.lp += 0.25f * (nr - bRainR.lp));
            float drops = frand() < 0.002f * A.rain ? noise() * 2 : 0;
            L += (hl * 0.35f + drops) * A.rain; R += (hr * 0.35f + (frand() < 0.002f * A.rain ? noise() * 2 : 0)) * A.rain;
        }
        if (A.roof > 0.002f) {
            float n = noise() * (frand() < 0.02f ? 3.0f : 0.4f);
            float r = bRoof.lp2 += 0.05f * ((bRoof.lp += 0.08f * (n - bRoof.lp)) - bRoof.lp2);
            L += r * A.roof * 2.2f; R += r * A.roof * 2.2f;
        }
        // the sea: deep waves that swell and break every 6-10 s
        if (A.surf > 0.002f) {
            g_swellPh += 1.0f / (SR * 8.0f);
            float sw = std::pow(0.5f + 0.5f * std::sin(TAU * g_swellPh), 3.0f);
            bSurf.lp3 += (noise() - bSurf.lp3) * 0.02f;
            float w = bSurf.lp += (0.02f + 0.08f * sw) * (bSurf.lp3 * 5 + noise() * 0.3f - bSurf.lp);
            L += w * A.surf * (0.2f + sw) * 1.6f; R += w * A.surf * (0.25f + sw * 0.9f) * 1.6f;
        }
        // running water: a bubbling band of noise
        if (A.stream > 0.002f) {
            g_burble += (noise() * 0.5f - g_burble) * 0.0008f;
            float n = noise();
            float bp = (bStream.lp += 0.2f * (n - bStream.lp)) - (bStream.lp2 += 0.03f * (n - bStream.lp2));
            float st = bp * (0.6f + 4 * std::fabs(g_burble));
            L += st * A.stream * 0.9f; R += st * A.stream * 0.8f;
        }
        // caves: a faint deep hum
        if (A.cave > 0.002f) {
            bCave.a += 41.0f / SR; bCave.a -= std::floor(bCave.a);
            bCave.lp2 += (noise() - bCave.lp2) * 0.004f;
            float h = std::sin(TAU * bCave.a) * 0.05f + bCave.lp2 * 0.8f;
            L += h * A.cave; R += h * A.cave;
        }
        // lava: a low churning rumble
        if (A.lava > 0.002f) {
            bLava.lp3 += (noise() - bLava.lp3) * 0.01f;
            float r = bLava.lp += 0.01f * (bLava.lp3 * 6 - bLava.lp);
            L += r * A.lava * 1.5f; R += r * A.lava * 1.5f;
        }
        // the one-shots and the chorus
        for (auto& v : g_v) {
            if (!v.on) continue;
            if (v.delay > 0) { v.delay -= 1.0f / SR; continue; }
            float o = voiceSample(v) * v.vol;
            v.t += 1.0f / SR;
            if (v.t >= v.dur) v.on = false;
            float pl = std::sqrt(0.5f * (1 - v.pan)), pr = std::sqrt(0.5f * (1 + v.pan));
            L += o * pl; R += o * pr;
        }
        // underground echo: a stereo feedback delay that grows with the cave
        if (A.cave > 0.01f) {
            int j = g_echoI, jr = (g_echoI + ECHO / 3) % ECHO;
            float el = g_echoL[j], er = g_echoR[jr];
            g_echoL[j] = L + er * 0.42f;  // (cross-fed: a wide, soft tail)
            g_echoR[jr] = R + el * 0.42f;
            L += el * 0.45f * A.cave; R += er * 0.45f * A.cave;
            g_echoI = (g_echoI + 1) % ECHO;
        }
        // under water: muffled
        if (A.under > 0.01f) {
            float m = 0.05f + 0.95f * (1 - A.under);
            g_muffL += m * (L - g_muffL); g_muffR += m * (R - g_muffR);
            L = g_muffL; R = g_muffR;
        }
        // soft limit and out
        L *= vol * 0.5f; R *= vol * 0.5f;
        L = L / (1 + std::fabs(L)); R = R / (1 + std::fabs(R));
        out[s * 2] = (int16_t)(L * 32000); out[s * 2 + 1] = (int16_t)(R * 32000);
    }
}

DWORD WINAPI audioThread(LPVOID) {
    while (g_run) {
        WaitForSingleObject(g_event, 100);
        for (int i = 0; i < NBUF; i++) {
            if (!(g_hdr[i].dwFlags & WHDR_DONE)) continue;
            mix(g_pcm[i], BUF);
            g_hdr[i].dwFlags &= ~WHDR_DONE;
            waveOutWrite(g_wo, &g_hdr[i], sizeof(WAVEHDR));
        }
    }
    return 0;
}
}  // namespace

void sndInit() {
    if (g_run) return;
    InitializeCriticalSection(&g_cs);
    WAVEFORMATEX wf{};
    wf.wFormatTag = WAVE_FORMAT_PCM; wf.nChannels = 2; wf.nSamplesPerSec = SR; wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4; wf.nAvgBytesPerSec = SR * 4;
    g_event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (waveOutOpen(&g_wo, WAVE_MAPPER, &wf, (DWORD_PTR)g_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) { logf("sound: no audio device\n"); g_wo = nullptr; return; }
    memset(g_pcm, 0, sizeof g_pcm);
    for (int i = 0; i < NBUF; i++) {
        g_hdr[i] = WAVEHDR{};
        g_hdr[i].lpData = (LPSTR)g_pcm[i];
        g_hdr[i].dwBufferLength = BUF * 4;
        waveOutPrepareHeader(g_wo, &g_hdr[i], sizeof(WAVEHDR));
        g_hdr[i].dwFlags |= WHDR_DONE;
    }
    g_run = true;
    g_thread = CreateThread(nullptr, 0, audioThread, nullptr, 0, nullptr);
    SetThreadPriority(g_thread, THREAD_PRIORITY_ABOVE_NORMAL);
    SetEvent(g_event);
}
void sndShutdown() {
    if (!g_run) return;
    g_run = false;
    SetEvent(g_event);
    WaitForSingleObject(g_thread, 1000);
    CloseHandle(g_thread);
    waveOutReset(g_wo);
    for (int i = 0; i < NBUF; i++) waveOutUnprepareHeader(g_wo, &g_hdr[i], sizeof(WAVEHDR));
    waveOutClose(g_wo);
    CloseHandle(g_event);
    DeleteCriticalSection(&g_cs);
}
// ---------------- captions (v117: Subtitles in the settings) ----------------
// What a sound is, in words; nullptr for sounds left out (footsteps: too many). New sound ids default to none.
static const char* captionOf(int snd) {
    switch (snd) {
    case SND_SPLASH: return "Splash";
    case SND_HIT: return "Hit";
    case SND_HURT: return "You are hurt";
    case SND_MOB_DIE: return "Creature dies";
    case SND_THUNDER: return "Distant thunder";
    case SND_THUNDER_NEAR: return "Thunder";
    case SND_BREAK: return "Block breaks";
    case SND_PLACE: return "Block placed";
    case SND_CALL_LOW: return "Animal lows";
    case SND_CALL_BLEAT: return "Animal bleats";
    case SND_CALL_HOWL: return "Howling";
    case SND_CALL_ROAR: return "Roar";
    case SND_CALL_GRUNT: return "Grunting";
    case SND_CALL_SQUEAK: return "Squeaking";
    case SND_CALL_BIRD: return "Bird calls";
    case SND_CALL_CAW: return "Crow caws";
    case SND_CALL_HOOT: return "Owl hoots";
    case SND_CALL_CROAK: return "Croaking";
    case SND_CALL_HISS: return "Hissing";
    case SND_CALL_BUZZ: return "Buzzing";
    case SND_CALL_CHIRP: return "Chirping";
    case SND_CALL_WHALE: return "Whale song";
    default: return nullptr;
    }
}
struct Caption { std::string s; float pan, t; };
static std::vector<Caption> g_caps;  // (main thread only: sounds are asked for and captions drawn there)
static void caption(const char* s, float pan, float hold = 3.0f) {
    if (!g_subtitles || !s) return;
    for (auto& c : g_caps) if (c.s == s) { c.pan = pan; c.t = std::max(c.t, hold); return; }
    if (g_caps.size() >= 8) g_caps.erase(g_caps.begin());
    g_caps.push_back({s, pan, hold});
}
void captionsDraw(float W_, float H_, float U, float dt) {
    if (!g_subtitles) { g_caps.clear(); return; }
    float size = 16 * U * g_textMul, lh = size * 1.55f;
    float y = H_ * 0.80f;
    for (int i = (int)g_caps.size() - 1; i >= 0; i--) {  // newest at the bottom
        Caption& c = g_caps[i];
        c.t -= dt;
        float a = std::min(1.0f, c.t);
        if (a <= 0) continue;
        std::string l = c.pan < -0.3f ? "<" : " ", r = c.pan > 0.3f ? ">" : " ";
        float tw = uiHudW(c.s, size), aw = uiHudW("<", size) + 10 * U;
        float bw = tw + 2 * aw + 16 * U, bx = W_ - bw - 14 * U;
        uiRect(bx, y, bw, lh, {0.05f, 0.04f, 0.03f, 0.75f * a});
        v4 col{0.95f, 0.91f, 0.80f, a};
        uiHudText(bx + 8 * U, y + size * 0.22f, size, l, col);
        uiHudText(bx + 8 * U + aw, y + size * 0.22f, size, c.s, col);
        uiHudText(bx + bw - 8 * U - uiHudW(">", size), y + size * 0.22f, size, r, col);
        y -= lh + 3 * U;
    }
    g_caps.erase(std::remove_if(g_caps.begin(), g_caps.end(), [](const Caption& c) { return c.t <= 0; }), g_caps.end());
}

static void queueSnd(int snd, float vol, float pitch, float pan, float delay) {
    vol *= g_fxVol;
    if (!g_run || snd < 0 || snd >= SND_COUNT || vol < 0.01f) return;
    EnterCriticalSection(&g_cs);
    if (g_ncmd < 128) g_cmds[g_ncmd++] = {snd, vol, pitch, pan, delay};
    LeaveCriticalSection(&g_cs);
}
void sndPlay(int snd, float vol, float pitch, float pan, float delay) {
    if (vol >= 0.05f) caption(captionOf(snd), pan);  // (captioned even with effects turned down or no sound device)
    queueSnd(snd, vol, pitch, pan, delay);
}
void sndAt(int snd, dv3 at, float vol, float pitch, float delay) {
    v3 d{(float)(at.x - g_eye.x), (float)(at.y - g_eye.y), (float)(at.z - g_eye.z)};
    float dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    float v = vol / (1 + dist * dist * 0.006f);  // (about half at 13 blocks, a tenth at 40)
    if (v < 0.02f) return;
    v3 right{std::cos(PL.yaw), 0, std::sin(PL.yaw)};
    float pan = dist > 0.5f ? (d.x * right.x + d.z * right.z) / dist * 0.85f : 0;
    if (v >= 0.05f) caption(captionOf(snd), pan);
    queueSnd(snd, v, pitch, pan, delay);
}
void sndAmbience(const Ambience& a) {
    if (g_subtitles) {  // the steady sounds, as long as they are loud enough to notice
        struct { float v; const char* s; } bed[] = {
            {a.rain, "Rain"}, {a.roof, "Rain on the roof"}, {a.gust > 0.5f ? a.wind : 0, "Wind howls"}, {a.surf, "Waves"},
            {a.stream, "Running water"}, {a.cave, "Dripping water"}, {a.lava, "Lava rumbles"}, {a.birds, "Birdsong"},
            {a.crickets, "Crickets"}, {a.cicadas, "Cicadas"}, {a.frogs, "Frogs croak"}, {a.owls, "Owls hoot"}};
        for (auto& b : bed) if (b.v > 0.3f && a.under < 0.5f) caption(b.s, 0, 1.2f);
    }
    if (!g_run) return;
    EnterCriticalSection(&g_cs);
    g_ambShared = a;
    for (float* v : {&g_ambShared.wind, &g_ambShared.rain, &g_ambShared.roof, &g_ambShared.surf, &g_ambShared.stream, &g_ambShared.cave, &g_ambShared.lava,
                     &g_ambShared.birds, &g_ambShared.crickets, &g_ambShared.cicadas, &g_ambShared.frogs, &g_ambShared.owls}) *v *= g_ambVol;
    g_volShared = g_volume;
    LeaveCriticalSection(&g_cs);
}

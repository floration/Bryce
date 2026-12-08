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
    case SND_UI_CLICK: return 0.07f;
    case SND_UI_OPEN: return 0.24f;
    case SND_UI_CLOSE: return 0.2f;
    case SND_UI_TICK: return 0.06f;
    case SND_CRAFT: return 0.75f;
    case SND_DENY: return 0.26f;
    case SND_CHIME: return 1.6f;
    case SND_PICKUP: return 0.13f;
    case SND_SWING: return 0.26f;
    case SND_DIG_STONE: return 0.22f;
    case SND_DIG_WOOD: return 0.26f;
    case SND_DIG_SOFT: return 0.2f;
    case SND_DIG_LEAF: return 0.25f;
    case SND_TOOL_BREAK: return 0.9f;
    case SND_EAT: return 0.16f;
    case SND_DRINK: return 0.32f;
    case SND_BOW: return 0.45f;
    case SND_ANVIL: return 1.6f;
    case SND_FIRE_LIGHT: return 1.1f;
    case SND_FIRE_OUT: return 1.2f;
    case SND_STATION_DONE: return 0.9f;
    case SND_STEAM: return 1.2f;
    case SND_DOOR: return 0.4f;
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
    case SND_EAT: case SND_DIG_LEAF: case SND_TOOL_BREAK: case SND_DOOR: for (int i = 0; i < 6; i++) v.p[i] = frand(); break;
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
    // ---- (audio pass) the interface ----
    case SND_UI_CLICK: { float n = noise(); o = (sine(v.ph, 1750 * P) * std::exp(-t * 140) * 0.5f + (n - lowp(v.lp, n, 0.5f)) * std::exp(-t * 400) * 0.5f + sine(v.ph2, 420 * P) * std::exp(-t * 90) * 0.35f); break; }
    case SND_UI_TICK: o = (sine(v.ph, 980 * P) * 0.45f + sine(v.ph2, 2300 * P) * 0.15f) * std::exp(-t * 110); break;
    case SND_UI_OPEN: case SND_UI_CLOSE: {  // a satchel flap: a soft thump and a brush of cloth, rising (open) or falling (close)
        bool op = v.kind == SND_UI_OPEN; float u = t / (op ? 0.24f : 0.2f);
        float cut = op ? 0.05f + 0.35f * u : 0.4f - 0.33f * u;
        o = lowp(v.lp2, lowp(v.lp, noise(), cut), 0.5f) * hump(u) * 1.1f + sine(v.ph, (op ? 120 : 95) * P) * std::exp(-t * (op ? 30 : 45)) * (op ? 0.25f : 0.4f);
        break;
    }
    case SND_CRAFT: {  // two quick knocks of work, then a little two-note chime
        auto knock = [&](float tt, float f) { return tt < 0 ? 0.0f : std::sin(TAU * f * tt) * std::exp(-tt * 55); };
        float k = (knock(t, 230 * P) + knock(t - 0.085f, 260 * P)) * 0.55f + lowp(v.lp, noise(), 0.3f) * (std::exp(-t * 80) + (t > 0.085f ? std::exp(-(t - 0.085f) * 80) : 0)) * 0.3f;
        float c1 = t > 0.17f ? std::sin(TAU * 784 * P * (t - 0.17f)) * std::exp(-(t - 0.17f) * 7) : 0;
        float c2 = t > 0.27f ? (std::sin(TAU * 1175 * P * (t - 0.27f)) + 0.2f * std::sin(TAU * 2350 * P * (t - 0.27f))) * std::exp(-(t - 0.27f) * 5) : 0;
        o = k + (c1 + c2) * 0.18f;
        break;
    }
    case SND_DENY: {  // two short dull buzzes
        float u = std::fmod(t, 0.13f) / 0.09f; int n = (int)(t / 0.13f);
        o = n < 2 && u < 1 ? lowp(v.lp, saw(v.ph, (150 - 20 * n) * P) * 0.8f, 0.12f) * hump(u) * 1.1f : 0;
        break;
    }
    case SND_CHIME: {  // a goal done: three rising bell notes
        o = 0;
        const float NT[3] = {659.3f, 830.6f, 987.8f};
        for (int i = 0; i < 3; i++) {
            float tt = t - i * 0.12f; if (tt < 0) continue;
            float f = NT[i] * P, ix = 1.6f * std::exp(-tt * 3);
            o += std::sin(TAU * f * tt + ix * std::sin(TAU * f * 3.5f * tt)) * std::exp(-tt * 2.6f) * 0.22f;
        }
        break;
    }
    case SND_PICKUP: { float f = (380 + 900 * (t / 0.13f)) * P; o = sine(v.ph, f) * hump(t / 0.13f) * 0.35f; break; }
    // ---- tools and the body ----
    case SND_SWING: {  // a whoosh: band of noise swept past
        float u = t / 0.26f, n = noise();
        float a = 0.04f + 0.25f * hump(u);
        float bp = lowp(v.lp, n, a) - lowp(v.lp2, n, a * 0.25f);
        o = bp * hump(u) * 2.2f;
        break;
    }
    case SND_DIG_STONE: {  // a pick on rock: a bright clink and grit
        float f = 1900 * P;
        o = (std::sin(TAU * f * t) * std::exp(-t * 45) * 0.35f + std::sin(TAU * f * 1.63f * t) * std::exp(-t * 60) * 0.22f + std::sin(TAU * f * 2.47f * t) * std::exp(-t * 80) * 0.15f +
             lowp(v.lp, noise(), 0.45f) * std::exp(-t * 35) * 0.5f + sine(v.ph, 110 * P) * std::exp(-t * 40) * 0.3f);
        break;
    }
    case SND_DIG_WOOD: {  // an axe in wood: a hollow chop
        o = (sine(v.ph, (210 * std::exp(-t * 6)) * P) * 0.7f + sine(v.ph2, 640 * P) * 0.25f * std::exp(-t * 50) + lowp(v.lp, noise(), 0.25f) * 0.6f * std::exp(-t * 45)) * env(t, 0.002f, 0.06f) * 1.2f;
        break;
    }
    case SND_DIG_SOFT: o = (lowp(v.lp2, lowp(v.lp, noise(), 0.1f), 0.3f) * 2.2f + sine(v.ph, 75 * P) * 0.5f) * env(t, 0.004f, 0.05f); break;
    case SND_DIG_LEAF: {  // a rustle: crackly bright noise in grains
        float n = noise(); float g = 0.4f + 0.6f * std::fabs(std::sin(t * 90 + v.p[0] * 6));
        o = (n - lowp(v.lp, n, 0.2f)) * g * hump(t / 0.25f) * 0.55f;
        break;
    }
    case SND_TOOL_BREAK: {  // a crack, a falling ring, two small clatters
        float crack = lowp(v.lp, noise(), 0.7f) * std::exp(-t * 25) * 1.2f;
        float ring = std::sin(TAU * (1400 - 500 * t) * P * t) * std::exp(-t * 6) * 0.25f;
        auto clat = [&](float tt) { return tt < 0 ? 0.0f : lowp(v.lp2, noise(), 0.5f) * std::exp(-tt * 40) * 0.6f; };
        o = crack + ring + clat(t - 0.28f - 0.05f * v.p[0]) + clat(t - 0.45f - 0.08f * v.p[1]) * 0.6f;
        break;
    }
    case SND_EAT: {  // a bite: crunchy grains of noise
        float n = noise(); float g = frand() < 0.25f ? 1.0f : 0.25f;
        o = lowp(v.lp2, n - lowp(v.lp, n, 0.08f), 0.45f) * g * hump(t / 0.16f) * 1.3f;
        break;
    }
    case SND_DRINK: {  // a gulp: a falling round tone and a bubble
        float u = t / 0.32f, f = (420 - 230 * u) * P;
        o = (sine(v.ph, f) * 0.5f + lowp(v.lp, noise(), 0.05f) * 0.8f) * hump(u) + sine(v.ph2, (700 + 900 * u) * P) * (u > 0.6f ? hump((u - 0.6f) / 0.4f) : 0) * 0.15f;
        break;
    }
    case SND_BOW: {  // a bowstring: a thwip, then a low twang
        float thwip = lowp(v.lp, noise(), 0.4f) * std::exp(-t * 60) * 0.8f;
        float f = (98 + 30 * std::exp(-t * 20)) * P;
        o = thwip + lowp(v.lp2, saw(v.ph, f), 0.15f) * std::exp(-t * 9) * 0.9f;
        break;
    }
    // ---- stations and machines ----
    case SND_ANVIL: {  // a hammer on an anvil: an inharmonic clang that rings
        float f = 640 * P;
        o = std::sin(TAU * f * t) * std::exp(-t * 3.5f) * 0.28f + std::sin(TAU * f * 2.76f * t) * std::exp(-t * 5) * 0.2f + std::sin(TAU * f * 5.40f * t) * std::exp(-t * 9) * 0.14f +
            std::sin(TAU * f * 8.93f * t) * std::exp(-t * 16) * 0.08f + lowp(v.lp, noise(), 0.6f) * std::exp(-t * 70) * 0.9f;
        break;
    }
    case SND_FIRE_LIGHT: {  // a whoomp as the fire takes, and its first crackles
        float u = t / 1.1f;
        float roar = lowp(v.lp2, lowp(v.lp, noise(), 0.02f + 0.2f * std::min(1.0f, t * 6)), 0.3f) * env(t, 0.05f, 0.35f) * 2.6f;
        float pop = frand() < 0.004f * (1 - u) ? noise() * 2.5f : 0;
        o = (roar + lowp(v.lp3, pop, 0.6f)) * 0.6f;
        break;
    }
    case SND_FIRE_OUT: case SND_STEAM: {  // a hiss: steam off a doused fire, or let out of a boiler
        float n = noise(); float h = n - lowp(v.lp, n, 0.3f);
        o = h * (v.kind == SND_STEAM ? env(t, 0.03f, 0.35f) * 0.8f : env(t, 0.02f, 0.4f) * 0.6f);
        break;
    }
    case SND_STATION_DONE: {  // a station finished a batch: a soft clunk and a small bell
        float clunk = sine(v.ph, 160 * P) * std::exp(-t * 30) * 0.5f + lowp(v.lp, noise(), 0.2f) * std::exp(-t * 50) * 0.4f;
        float tt = t - 0.08f;
        float bell = tt > 0 ? (std::sin(TAU * 1046.5f * P * tt) + 0.35f * std::sin(TAU * 2511.6f * P * tt)) * std::exp(-tt * 4.5f) * 0.18f : 0;
        o = clunk + bell;
        break;
    }
    case SND_DOOR: {  // a hinge's creak and the door's knock
        float u = t / 0.4f;
        float f = (110 + 40 * std::sin(u * 7 + v.p[0] * 5)) * P;
        float creak = lowp(v.lp, saw(v.ph, f) * (0.5f + 0.5f * (frand() < 0.3f)), 0.2f) * (u < 0.7f ? hump(u / 0.7f) : 0) * 0.45f;
        float tt = t - 0.26f;
        float knock = tt > 0 ? (std::sin(TAU * 140 * P * tt) * 0.7f + lowp(v.lp2, noise(), 0.3f) * 0.5f) * std::exp(-tt * 40) : 0;
        o = creak + knock;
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

// ---------------- (audio pass) the work around: fires, furnaces, machines, and the vehicle in hand ----------------
WorkScene g_workShared, g_work, g_workCur;
struct WorkBed { float lp = 0, lp2 = 0, lp3 = 0, ph = 0, ph2 = 0, ph3 = 0, e = 0, e2 = 0; int alt = 0; };
WorkBed wFire, wFurn, wGears, wHum, wSteam, wEng, wEng2;
float g_engLoad = 0, g_engLvl = 0;
int g_engKind = ENG_NONE;
inline void panGains(float pan, float& l, float& r) { l = std::sqrt(0.5f * (1 - pan)); r = std::sqrt(0.5f * (1 + pan)); }

void workSample(float& L, float& R) {
    const WorkScene& w = g_workCur;
    float l, r, o;
    auto wrap = [](float& ph, float f) { ph += f / SR; if (ph >= 1) { ph -= std::floor(ph); return true; } return false; };
    if (w.lvl[WK_FIRE] > 0.002f) {  // a campfire: a soft breathing flutter, and crackles
        wFire.lp2 += 0.0004f * (noise() - wFire.lp2);
        float n = noise();
        float body = (wFire.lp += 0.025f * (n - wFire.lp)) * (0.5f + 3 * std::fabs(wFire.lp2));
        if (frand() < 0.00028f) wFire.e = 0.5f + frand();
        float pop = 0;
        if (wFire.e > 0.001f) { pop = noise() * wFire.e; wFire.e *= 0.992f; }
        float hp = pop - (wFire.lp3 += 0.25f * (pop - wFire.lp3));
        o = (body * 2.0f + hp * 0.8f) * w.lvl[WK_FIRE];
        panGains(w.pan[WK_FIRE], l, r); L += o * l; R += o * r;
    }
    if (w.lvl[WK_FURNACE] > 0.002f) {  // a fuelled furnace, kiln or forge: a deep roar that flickers
        wFurn.lp3 += (noise() - wFurn.lp3) * 0.02f;
        float roar = wFurn.lp += 0.04f * (wFurn.lp3 * 4 + noise() * 0.2f - wFurn.lp);
        float flick = 0.75f + 0.25f * std::sin(g_t * TAU * 0.37f) * std::sin(g_t * TAU * 1.13f + 1);
        if (frand() < 0.00012f) wFurn.e = 0.4f + frand() * 0.6f;
        float pop = 0;
        if (wFurn.e > 0.001f) { pop = noise() * wFurn.e; wFurn.e *= 0.99f; }
        o = (roar * flick * 1.1f + pop * 0.25f) * w.lvl[WK_FURNACE];
        panGains(w.pan[WK_FURNACE], l, r); L += o * l; R += o * r;
    }
    if (w.lvl[WK_GEARS] > 0.002f) {  // shafts and gears: a wooden clack of teeth, a slow thump of the shaft, a grinding
        if (wrap(wGears.ph, 5.2f)) { wGears.e = (wGears.alt ^= 1) ? 1.0f : 0.55f; wGears.ph2 = 0; }
        if (wrap(wGears.ph3, 0.65f)) wGears.e2 = 1;
        wGears.ph2 += 760.0f / SR;
        float knock = wGears.e * (std::sin(TAU * wGears.ph2) * 0.6f + noise() * 0.35f);
        wGears.e *= 0.9975f;
        wGears.lp2 += 62.0f / SR; wGears.lp2 -= std::floor(wGears.lp2);
        float thump = wGears.e2 * std::sin(TAU * wGears.lp2); wGears.e2 *= 0.9992f;
        float grind = (wGears.lp += 0.05f * (noise() - wGears.lp)) * (0.6f + 0.4f * std::sin(g_t * TAU * 1.3f));
        o = (knock * 0.55f + thump * 0.35f + grind * 0.7f) * w.lvl[WK_GEARS];
        panGains(w.pan[WK_GEARS], l, r); L += o * l; R += o * r;
    }
    if (w.lvl[WK_HUM] > 0.002f) {  // electric machines: mains hum and a faint buzz
        wHum.ph += 100.0f / SR; wHum.ph -= std::floor(wHum.ph);
        float p = TAU * wHum.ph;
        float buzz = wHum.ph * 2 - 1;
        float hum = std::sin(p) + 0.5f * std::sin(2 * p) + 0.3f * std::sin(3 * p) + 0.12f * (wHum.lp += 0.3f * (buzz - wHum.lp));
        o = hum * 0.07f * (0.9f + 0.1f * std::sin(g_t * TAU * 0.5f)) * w.lvl[WK_HUM];
        panGains(w.pan[WK_HUM], l, r); L += o * l; R += o * r;
    }
    if (w.lvl[WK_STEAM] > 0.002f) {  // a steam engine: chuffs, and a faint hiss between
        if (wrap(wSteam.ph, 2.3f)) wSteam.e = 1;
        float n = noise();
        float bp = (wSteam.lp += 0.25f * (n - wSteam.lp)) - (wSteam.lp2 += 0.03f * (n - wSteam.lp2));
        float hiss = n - (wSteam.lp3 += 0.4f * (n - wSteam.lp3));
        o = (bp * wSteam.e * 1.5f + hiss * 0.04f) * w.lvl[WK_STEAM];
        wSteam.e *= 0.99985f;
        panGains(w.pan[WK_STEAM], l, r); L += o * l; R += o * r;
    }
    // the vehicle in hand: its engine, by how hard it is going
    if (g_engLvl > 0.002f) {
        float ld = g_engLoad, e = 0;
        switch (g_engKind) {
        case ENG_MOTOR: {  // cylinders firing: a pulse train through a muffler
            wrap(wEng.ph, 26 + 74 * ld);
            float pulse = std::exp(-wEng.ph * 7) * 2 - 0.5f;
            e = (wEng.lp2 += (0.06f + 0.12f * ld) * ((wEng.lp += 0.3f * (pulse + noise() * 0.3f - wEng.lp)) - wEng.lp2)) * 0.5f;
            break;
        }
        case ENG_STEAM: {
            if (wrap(wEng.ph, 1.2f + 5 * ld)) wEng.e = 1;
            float n = noise();
            float bp = (wEng.lp += 0.25f * (n - wEng.lp)) - (wEng.lp2 += 0.03f * (n - wEng.lp2));
            e = bp * wEng.e * 2.0f + (wEng2.lp += 0.004f * (noise() - wEng2.lp)) * 3;
            wEng.e *= 0.9998f;
            break;
        }
        case ENG_ELECTRIC: {  // a motor's whine and the tyres on the ground
            wEng.ph += (160 + 720 * ld) / SR; wEng.ph -= std::floor(wEng.ph);
            float wh = std::sin(TAU * wEng.ph) + 0.3f * std::sin(TAU * 2 * wEng.ph);
            e = wh * 0.12f + (wEng.lp += 0.02f * (noise() - wEng.lp)) * 3 * ld;
            break;
        }
        case ENG_JET: {  // a roar and a turbine's whine
            float n = noise();
            float roar = (wEng.lp += (0.08f + 0.2f * ld) * (n - wEng.lp)) - (wEng.lp2 += 0.01f * (n - wEng.lp2));
            wEng.ph += (1800 + 1600 * ld) / SR; wEng.ph -= std::floor(wEng.ph);
            e = roar * 1.0f + std::sin(TAU * wEng.ph) * 0.04f;
            break;
        }
        case ENG_ROTOR: {  // blades: low thumps, and the turbine
            if (wrap(wEng.ph, 4.5f + 3 * ld)) wEng.e = 1;
            float th = (wEng.lp += 0.05f * (noise() - wEng.lp)) * wEng.e * 5;
            wEng.e *= 0.9993f;
            wEng.ph2 += 1300.0f / SR; wEng.ph2 -= std::floor(wEng.ph2);
            e = th + std::sin(TAU * wEng.ph2) * 0.03f + (wEng2.lp += 0.01f * (noise() - wEng2.lp)) * 1.5f;
            break;
        }
        }
        o = e * g_engLvl * (0.45f + 0.55f * ld) * 0.6f;
        L += o; R += o;
    }
}

// ---------------- (audio pass) music: composed as it plays ----------------
// Pieces are written on the spot from the mood: a scale, a chord progression, a pad, a bass, an arpeggio and a melody
// built from a two-bar motif that is repeated, varied and answered. A piece runs 1.5-3 minutes; in the world a quiet
// gap of a few minutes follows (the title and the ending play on). Everything goes through a small reverb.
enum { INS_PAD, INS_EPIANO, INS_PLUCK, INS_BELL, INS_FLUTE, INS_BASS, INS_DRONE, INS_CHOIR, INS_NONE };
struct MNote { bool on = false; int ins = 0; float f = 0, t = 0, dur = 1, life = 1, vol = 1, pan = 0, delay = 0; float ph[4] = {}; float lp = 0, lp2 = 0, lp3 = 0, lp4 = 0; };
MNote g_mn[72];
float g_mGain = 0, g_mTarget = 0;

float noteLife(int ins, float dur) {
    switch (ins) {
    case INS_PAD: return dur + 2.5f;
    case INS_CHOIR: return dur + 2.0f;
    case INS_EPIANO: return std::min(dur, 2.5f) + 0.6f;
    case INS_PLUCK: return 1.8f;
    case INS_BELL: return 5.0f;
    case INS_FLUTE: return dur + 0.4f;
    case INS_BASS: return dur + 0.4f;
    case INS_DRONE: return dur + 6.0f;
    }
    return dur;
}
void playNote(int ins, float midi, float dur, float vol, float pan, float delay) {
    MNote* best = nullptr;
    for (auto& n : g_mn) if (!n.on) { best = &n; break; }
    if (!best) { float bs = 1e9f; for (auto& n : g_mn) { float sc = n.vol * (1 - n.t / n.life); if (sc < bs) { bs = sc; best = &n; } } }
    MNote& n = *best;
    n = MNote{};
    n.on = true; n.ins = ins; n.f = 440.0f * std::pow(2.0f, (midi - 69) / 12.0f); n.dur = dur; n.life = noteLife(ins, dur);
    n.vol = vol; n.pan = pan; n.delay = delay;
    for (auto& p : n.ph) p = frand();
}
float noteSample(MNote& n) {
    float t = n.t, f = n.f;
    auto osc = [&](int i, float fr) { n.ph[i] += fr / SR; n.ph[i] -= std::floor(n.ph[i]); return n.ph[i]; };
    auto rel = [&](float tc) { return t > n.dur ? std::exp(-(t - n.dur) / tc) : 1.0f; };
    switch (n.ins) {
    case INS_PAD: {  // three detuned saws, softened twice
        float a = std::min(1.0f, t / 1.4f);
        float s = (osc(0, f * 0.996f) * 2 - 1) + (osc(1, f * 1.004f) * 2 - 1) + (osc(2, f * 0.5f) * 2 - 1) * 0.6f;
        float c = 0.035f + 0.02f * std::sin(t * 0.7f);
        n.lp += c * (s - n.lp); n.lp2 += c * (n.lp - n.lp2);
        return n.lp2 * 0.11f * a * rel(0.7f);
    }
    case INS_CHOIR: {  // a sung "ah": a buzzy tone through two vowel bands
        float a = std::min(1.0f, t / 0.9f);
        float vib = 1 + 0.006f * std::sin(TAU * 5.0f * t + n.ph[3] * 6) * std::min(1.0f, t);
        float s = (osc(0, f * vib) * 2 - 1) + (osc(1, f * vib * 1.003f) * 2 - 1);
        n.lp += 0.12f * (s - n.lp); n.lp2 += 0.06f * (s - n.lp2);   // a band near 700 Hz
        n.lp3 += 0.2f * (s - n.lp3); n.lp4 += 0.14f * (s - n.lp4);  // and near 1100 Hz
        return ((n.lp - n.lp2) + 0.6f * (n.lp3 - n.lp4)) * 0.12f * a * rel(0.6f);
    }
    case INS_EPIANO: {  // an electric piano: FM with a bell-like tine
        float e = std::exp(-t * 1.6f) * rel(0.12f) * std::min(1.0f, t * 500);
        float idx = 1.3f * std::exp(-t * 4) + 0.25f;
        float m = std::sin(TAU * osc(1, f));
        float c = std::sin(TAU * osc(0, f) + idx * m);
        float tine = std::sin(TAU * osc(2, f * 7.03f)) * std::exp(-t * 22) * 0.18f;
        return (c + tine) * e * 0.2f;
    }
    case INS_PLUCK: {  // a kalimba: a round tone with a quick metallic overtone
        float e = std::exp(-t * 2.8f) * std::min(1.0f, t * 400);
        float s = std::sin(TAU * osc(0, f)) + 0.32f * std::sin(TAU * osc(1, f * 5.95f)) * std::exp(-t * 16) + 0.1f * std::sin(TAU * osc(2, f * 2)) * std::exp(-t * 5);
        return s * e * 0.24f;
    }
    case INS_BELL: {  // a glassy bell: FM at an odd ratio, a long ring
        float idx = 2.0f * std::exp(-t * 1.6f) + 0.2f;
        float c = std::sin(TAU * osc(0, f) + idx * std::sin(TAU * osc(1, f * 3.5f)));
        return c * std::exp(-t * 0.85f) * std::min(1.0f, t * 300) * 0.13f;
    }
    case INS_FLUTE: {  // a wooden flute: a breathy, nearly pure tone, vibrato as it holds
        float a = std::min(1.0f, t / 0.07f);
        float vib = 1 + 0.005f * std::sin(TAU * 5.2f * t) * std::min(1.0f, std::max(0.0f, (t - 0.25f) * 3));
        float fr = f * vib;
        float s = std::sin(TAU * osc(0, fr)) + 0.16f * std::sin(TAU * osc(1, fr * 2)) + 0.05f * std::sin(TAU * osc(2, fr * 3));
        n.lp += 0.08f * (noise() - n.lp);
        float breath = n.lp * (1.2f * std::exp(-t * 14) + 0.25f);
        return (s + breath) * 0.17f * a * rel(0.09f);
    }
    case INS_BASS: {  // a soft round bass
        float a = std::min(1.0f, t / 0.02f);
        float s = std::sin(TAU * osc(0, f)) + 0.28f * std::sin(TAU * osc(1, f * 2)) + 0.08f * std::sin(TAU * osc(2, f * 3));
        return s * (0.6f + 0.4f * std::exp(-t * 3)) * a * rel(0.15f) * 0.26f;
    }
    case INS_DRONE: {  // a cave drone: two beating low tones, a fifth, and a breath of brown noise
        float a = std::min(1.0f, t / 4.0f);
        float s = std::sin(TAU * osc(0, f)) + std::sin(TAU * osc(1, f * 1.0035f)) + 0.35f * std::sin(TAU * osc(2, f * 1.5f));
        n.lp += 0.002f * (noise() - n.lp);
        n.lp2 += 0.01f * (n.lp * 30 - n.lp2);
        return (s * 0.6f + n.lp2 * 0.5f) * 0.09f * a * rel(2.5f);
    }
    }
    return 0;
}

// the reverb: four damped combs and two all-passes a side
struct Comb { float* b; int n, i = 0; float st = 0; float run(float x, float fb, float damp) { float y = b[i]; st = y * (1 - damp) + st * damp; b[i] = x + st * fb; if (++i >= n) i = 0; return y; } };
struct AllP { float* b; int n, i = 0; float run(float x) { float o = b[i]; float y = -x + o; b[i] = x + o * 0.5f; if (++i >= n) i = 0; return y; } };
float g_rvMem[1557 + 1617 + 1491 + 1422 + 1580 + 1640 + 1514 + 1445 + 556 + 341 + 579 + 364];
Comb g_cL[4], g_cR[4];
AllP g_aL[2], g_aR[2];
void reverbInit() {
    float* p = g_rvMem;
    const int CL[4] = {1557, 1617, 1491, 1422}, CR[4] = {1580, 1640, 1514, 1445}, AL[2] = {556, 341}, AR[2] = {579, 364};
    for (int i = 0; i < 4; i++) { g_cL[i].b = p; g_cL[i].n = CL[i]; p += CL[i]; g_cR[i].b = p; g_cR[i].n = CR[i]; p += CR[i]; }
    for (int i = 0; i < 2; i++) { g_aL[i].b = p; g_aL[i].n = AL[i]; p += AL[i]; g_aR[i].b = p; g_aR[i].n = AR[i]; p += AR[i]; }
}

const int SC_MAJOR[7] = {0, 2, 4, 5, 7, 9, 11}, SC_LYDIAN[7] = {0, 2, 4, 6, 7, 9, 11}, SC_MIXO[7] = {0, 2, 4, 5, 7, 9, 10},
          SC_DORIAN[7] = {0, 2, 3, 5, 7, 9, 10}, SC_AEOLIAN[7] = {0, 2, 3, 5, 7, 8, 10}, SC_PHRYG[7] = {0, 1, 3, 5, 7, 8, 10};
struct MotifNote { int pos, len, rel; };
struct Piece {
    int mood = MUS_NONE;
    float step = 0.2f;          // seconds a sixteenth
    float swing = 0;            // how late the off sixteenths fall (0..0.3 of a step)
    int root = 50;              // the tonic, MIDI, in the bass octave
    const int* sc = SC_MAJOR;
    int avoid1 = -1, avoid2 = -1;  // scale degrees the melody steps around (a pentatonic flavour)
    int prog[8] = {}; int nProg = 4, bpc = 1;  // chords (scale degrees), bars a chord
    int bars = 32;
    int pad = INS_PAD, arp = INS_NONE, mel = INS_NONE, mel2 = INS_NONE, drone = INS_NONE;
    bool bass = true;
    int arpPat = 0; float arpDens = 1, melDens = 0.8f;
    int melOct = 2, arpOct = 1;
    MotifNote motif[2][16]; int nMotif[2] = {};
    int phrase[8] = {};         // the melody's two-bar slots: 0 motif A, 1 A varied, 2 motif B, 3 rest
};
Piece g_pc;
bool g_mPlaying = false, g_mFading = false;
double g_mClock = 0, g_mNext = 0, g_mGapUntil = 6, g_mFadeEnd = 0;
int g_mStep = 0, g_mWant = MUS_NONE, g_mWantShared = MUS_NONE, g_mLastGroup = 0;
int g_stingQ[4], g_nSting = 0, g_stingShared[4], g_nStingShared = 0;

int moodGroup(int m) {
    switch (m) {
    case MUS_TITLE: return 1;
    case MUS_DAWN: case MUS_DAY: case MUS_COLD: return 2;
    case MUS_DUSK: case MUS_NIGHT: return 3;
    case MUS_CAVE: case MUS_DEEP: return 4;
    case MUS_ENDING: return 5;
    }
    return 0;
}
float degMidi(const Piece& p, int deg, int oct) {
    int o = (int)std::floor(deg / 7.0f);
    int i = deg - o * 7;
    return (float)(p.root + 12 * (o + oct) + p.sc[i]);
}
int ipick(int n) { return std::min(n - 1, (int)(frand() * n)); }
void makeMotif(Piece& p, int which, int ryth) {
    static const int R[7][8][2] = {
        {{0, 6}, {6, 2}, {8, 8}, {16, 6}, {22, 2}, {24, 8}, {-1, 0}},
        {{0, 4}, {4, 4}, {8, 4}, {12, 4}, {16, 12}, {28, 4}, {-1, 0}},
        {{0, 12}, {12, 4}, {16, 8}, {24, 8}, {-1, 0}},
        {{2, 2}, {4, 4}, {8, 2}, {10, 6}, {16, 4}, {20, 4}, {24, 8}, {-1, 0}},
        {{0, 16}, {16, 16}, {-1, 0}},
        {{0, 8}, {8, 8}, {16, 4}, {20, 4}, {24, 8}, {-1, 0}},
        {{0, 3}, {3, 3}, {6, 10}, {16, 3}, {19, 3}, {22, 10}, {-1, 0}},
    };
    const auto& r = R[ryth];
    static const int START[4] = {0, 2, 4, 7};
    int n = 0, rel = START[ipick(4)];
    static const int STEPS[9] = {-2, -1, -1, 0, 1, 1, 2, 3, -3};
    for (int i = 0; i < 8 && r[i][0] >= 0; i++) {
        if (i > 0) rel += STEPS[ipick(9)];
        rel = std::max(-3, std::min(9, rel));
        bool strong = r[i][0] % 8 == 0;
        bool last = i + 1 >= 8 || r[i + 1][0] < 0;
        if (strong || last) {  // land on a chord tone
            int best = rel, bd = 99;
            for (int c : {-3, 0, 2, 4, 7, 9}) if (std::abs(c - rel) < bd) { bd = std::abs(c - rel); best = c; }
            rel = best;
        }
        p.motif[which][n++] = {r[i][0], r[i][1], rel};
    }
    p.nMotif[which] = n;
}
void newPiece(int mood) {
    Piece p;
    p.mood = mood;
    auto bpm = [&](float lo, float hi) { p.step = 60.0f / (lo + frand() * (hi - lo)) / 4; };
    static const int PMAJ[6][4] = {{0, 5, 3, 4}, {0, 3, 5, 4}, {0, 4, 5, 3}, {5, 3, 0, 4}, {0, 3, 0, 4}, {0, 2, 3, 4}};
    static const int PMIN[5][4] = {{0, 5, 6, 4}, {0, 3, 4, 0}, {0, 6, 5, 6}, {0, 5, 3, 4}, {0, 3, 6, 2}};
    auto prog = [&](const int (*bank)[4], int n) { int k = ipick(n); for (int i = 0; i < 4; i++) p.prog[i] = bank[k][i]; p.nProg = 4; };
    int roots[6] = {45, 47, 48, 50, 52, 43};
    p.root = roots[ipick(6)];
    switch (mood) {
    case MUS_TITLE:
        p.sc = frand() < 0.5f ? SC_MAJOR : SC_LYDIAN; bpm(68, 76); prog(PMAJ, 6); p.bpc = 2; p.bars = 32;
        p.arp = INS_EPIANO; p.arpPat = ipick(2); p.mel = frand() < 0.6f ? INS_FLUTE : INS_BELL; p.melDens = 0.85f; break;
    case MUS_DAWN:
        p.sc = frand() < 0.5f ? SC_MAJOR : SC_LYDIAN; bpm(82, 92); prog(PMAJ, 6); p.bpc = 2; p.bars = 28;
        p.arp = INS_PLUCK; p.arpPat = 1; p.mel = INS_FLUTE; p.avoid1 = 3; p.avoid2 = 6; p.melDens = 0.7f; break;
    case MUS_DAY:
        p.sc = frand() < 0.6f ? SC_MAJOR : SC_MIXO; bpm(86, 100); prog(PMAJ, 6); p.bpc = frand() < 0.5f ? 1 : 2; p.bars = 32;
        p.arp = frand() < 0.6f ? INS_PLUCK : INS_EPIANO; p.arpPat = ipick(3); { static const int MI[3] = {INS_FLUTE, INS_EPIANO, INS_PLUCK}; p.mel = MI[ipick(3)]; }
        p.avoid1 = frand() < 0.5f ? 3 : -1; p.avoid2 = p.avoid1 >= 0 ? 6 : -1; p.swing = frand() < 0.4f ? 0.18f : 0; p.melDens = 0.75f; break;
    case MUS_COLD:
        p.sc = frand() < 0.5f ? SC_LYDIAN : SC_MAJOR; bpm(64, 72); prog(PMAJ, 6); p.bpc = 2; p.bars = 28;
        p.pad = INS_CHOIR; p.arp = INS_BELL; p.arpPat = 2; p.arpDens = 0.7f; p.arpOct = 2; p.mel = INS_FLUTE; p.melDens = 0.6f; break;
    case MUS_DUSK:
        p.sc = frand() < 0.5f ? SC_DORIAN : SC_MIXO; bpm(68, 78); prog(p.sc == SC_DORIAN ? PMIN : PMAJ, p.sc == SC_DORIAN ? 5 : 6); p.bpc = 2; p.bars = 28;
        p.arp = INS_EPIANO; p.arpPat = 1; p.mel = INS_FLUTE; p.melDens = 0.7f; break;
    case MUS_NIGHT:
        p.sc = frand() < 0.5f ? SC_AEOLIAN : SC_DORIAN; bpm(56, 66); prog(PMIN, 5); p.bpc = 2; p.bars = 24;
        p.arp = INS_PLUCK; p.arpPat = 3; p.arpDens = 0.8f; p.mel = INS_BELL; p.melDens = 0.5f; p.avoid1 = 1; p.avoid2 = 5; break;
    case MUS_CAVE:
        p.sc = frand() < 0.5f ? SC_PHRYG : SC_AEOLIAN; bpm(46, 54); p.prog[0] = 0; p.prog[1] = frand() < 0.5f ? 1 : 6; p.prog[2] = 0; p.prog[3] = 5; p.bpc = 4; p.bars = 24;
        p.root = 38 + ipick(5); p.drone = INS_DRONE; p.pad = frand() < 0.5f ? INS_PAD : INS_CHOIR; p.bass = false;
        p.arp = INS_PLUCK; p.arpPat = 3; p.arpDens = 0.35f; p.mel = INS_BELL; p.melDens = 0.35f; break;
    case MUS_DEEP:
        p.sc = SC_PHRYG; bpm(40, 46); p.prog[0] = 0; p.prog[1] = 1; p.prog[2] = 0; p.prog[3] = 4; p.bpc = 4; p.bars = 20;
        p.root = 33 + ipick(4); p.drone = INS_DRONE; p.pad = INS_CHOIR; p.bass = true; p.arp = INS_NONE; p.mel = INS_BELL; p.melDens = 0.25f; p.melOct = 3; break;
    case MUS_ENDING:
        p.sc = SC_MAJOR; bpm(70, 74); p.prog[0] = 0; p.prog[1] = 4; p.prog[2] = 5; p.prog[3] = 3; p.bpc = 2; p.bars = 40; p.root = 48;
        p.pad = INS_PAD; p.arp = INS_EPIANO; p.arpPat = 0; p.mel = INS_FLUTE; p.mel2 = INS_BELL; p.melDens = 1; break;
    }
    makeMotif(p, 0, ipick(7));
    makeMotif(p, 1, ipick(7));
    static const int PLANS[4][8] = {{0, 1, 0, 2, 0, 1, 2, 1}, {0, 0, 2, 1, 0, 3, 2, 0}, {3, 0, 1, 3, 2, 2, 0, 1}, {0, 1, 2, 3, 0, 1, 2, 1}};
    int pl = ipick(4);
    for (int i = 0; i < 8; i++) p.phrase[i] = PLANS[pl][i];
    g_pc = p;
    g_mStep = 0;
    g_mPlaying = true; g_mFading = false;
    g_mTarget = 1;
    if (g_mGain < 0.05f) g_mGain = 1;  // (notes fade in on their own)
}
// One sixteenth of the piece, at `delay` seconds into this block.
void musicStep(float delay) {
    const Piece& p = g_pc;
    int bar = g_mStep / 16, pos = g_mStep % 16;
    int chord = p.prog[(bar / p.bpc) % p.nProg];
    bool intro = bar < 4, outro = bar >= p.bars - 4;
    bool chordStart = pos == 0 && bar % p.bpc == 0;
    float barSecs = p.step * 16;
    // the drone holds the tonic all through
    if (p.drone != INS_NONE && pos == 0 && bar % 8 == 0 && !outro) playNote(p.drone, (float)p.root, barSecs * 8, 1, 0, delay);
    // pad: the chord, held
    if (chordStart) {
        float dur = barSecs * p.bpc * (outro && bar + p.bpc >= p.bars ? 2.0f : 1.0f);
        int seventh = frand() < 0.3f ? 6 : -100;
        for (int i : {0, 2, 4, seventh}) if (i > -100) playNote(p.pad, degMidi(p, chord + i, 1), dur, i == 6 ? 0.5f : 0.8f, (i - 2) * 0.2f, delay);
        if (p.mel2 != INS_NONE && !intro && !outro) playNote(p.mel2, degMidi(p, chord + 4, 2), 1, 0.6f, 0.4f, delay);
    }
    // bass
    if (p.bass && pos == 0 && !(outro && bar >= p.bars - 2)) {
        int d = chord >= 4 ? chord - 7 : chord;
        bool cave = p.mood == MUS_DEEP;
        if (!cave || bar % 2 == 0) playNote(INS_BASS, degMidi(p, d, 0), barSecs * (cave ? 1.5f : 0.9f), cave ? 0.9f : 0.75f, 0, delay);
    } else if (p.bass && pos == 8 && !intro && !outro && p.step < 0.2f && frand() < 0.4f) {
        int d = chord >= 4 ? chord - 7 : chord;
        playNote(INS_BASS, degMidi(p, d + 4, 0), barSecs * 0.4f, 0.55f, 0, delay);
    }
    // arpeggio
    if (p.arp != INS_NONE && bar >= 2 && !outro) {
        static const int P0[16] = {0, -1, 1, -1, 2, -1, 3, -1, 2, -1, 1, -1, 2, -1, 3, -1};
        static const int P1[16] = {0, -1, -1, 2, -1, -1, 1, -1, 3, -1, -1, 2, -1, -1, 1, -1};
        static const int P2[16] = {0, -1, -1, -1, 1, -1, -1, -1, 2, -1, -1, -1, 3, -1, -1, -1};
        static const int P3[16] = {0, -1, -1, -1, -1, -1, 2, -1, -1, -1, 3, -1, -1, -1, -1, -1};
        const int* pat = p.arpPat == 0 ? P0 : p.arpPat == 1 ? P1 : p.arpPat == 2 ? P2 : P3;
        int k = pat[pos];
        if (k >= 0 && frand() < p.arpDens) {
            static const int TONES[4] = {0, 2, 4, 7};
            float pan = std::sin(g_mStep * 0.7f) * 0.5f;
            playNote(p.arp, degMidi(p, chord + TONES[k], p.arpOct), p.step * 3, 0.55f + 0.2f * (pos == 0), pan, delay);
        }
    }
    // melody: two-bar slots after the intro
    if (p.mel != INS_NONE && !intro && !outro) {
        int slot = ((bar - 4) / 2) % 8;
        int kind = p.phrase[slot];
        int sp = ((bar - 4) % 2) * 16 + pos;
        if (kind != 3) {
            int m = kind == 2 ? 1 : 0;
            for (int i = 0; i < p.nMotif[m]; i++) {
                const MotifNote& mn = p.motif[m][i];
                if (mn.pos != sp) continue;
                if (p.melDens < 1 && frand() > p.melDens + (i == 0 ? 0.3f : 0)) continue;
                int rel = mn.rel;
                static const int VAR[4] = {-2, 2, 1, -1};
                if (kind == 1 && i >= p.nMotif[m] - 2) rel += VAR[ipick(4)];  // the answer: the end changed
                int deg = chord + rel;
                int dm = ((deg % 7) + 7) % 7;
                if (dm == p.avoid1 || dm == p.avoid2) deg += (dm == p.avoid1 ? 1 : -1);
                float dur = mn.len * p.step * (p.mel == INS_FLUTE ? 0.95f : 1.0f);
                playNote(p.mel, degMidi(p, deg, p.melOct), dur, 0.8f, -0.15f, delay);
            }
        }
    }
}
void musicSting(int s, float delay) {
    switch (s) {
    case STING_DEATH:  // falling bells over a low minor chord
        { static const int D[4] = {0, 3, 7, 12}; for (int i = 0; i < 4; i++) playNote(INS_BELL, (float)(69 - D[i]), 1, 0.7f, (i - 1.5f) * 0.3f, delay + i * 0.42f); }
        for (int m : {45, 48, 52}) playNote(INS_PAD, (float)m, 3.0f, 0.8f, 0, delay);
        break;
    case STING_GOAL:  // a little rising arpeggio
        { static const int U[4] = {0, 4, 7, 12}; for (int i = 0; i < 4; i++) playNote(INS_PLUCK, (float)(72 + U[i]), 0.5f, 0.6f, (i - 1.5f) * 0.25f, delay + i * 0.09f); }
        break;
    }
}
// Once a block: follow the mood, start and end pieces, play the sixteenths that fall in this block.
void musicBlock(float secs) {
    double t0 = g_mClock, t1 = g_mClock + secs;
    int want = g_mWant;
    for (int i = 0; i < g_nSting; i++) musicSting(g_stingQ[i], 0);
    g_nSting = 0;
    int wg = moodGroup(want);
    if (wg != g_mLastGroup) {  // the place or the hour changed in kind: a new piece sooner
        bool prompt = want == MUS_TITLE || want == MUS_ENDING || g_mLastGroup == 1 || g_mLastGroup == 0;
        g_mGapUntil = std::min(g_mGapUntil, t0 + (want == MUS_ENDING ? 1.5 : prompt ? 3.0 + frand() * 3 : 15.0 + frand() * 20));
        g_mLastGroup = wg;
    }
    if (g_mPlaying && !g_mFading && moodGroup(g_pc.mood) != wg) { g_mFading = true; g_mTarget = 0; g_mFadeEnd = t0 + 4.0; }
    if (g_mPlaying && g_mFading && t0 >= g_mFadeEnd) {
        g_mPlaying = false; g_mFading = false;
        for (auto& n : g_mn) n.on = false;
    }
    if (!g_mPlaying && want != MUS_NONE && t0 >= g_mGapUntil) { newPiece(want); g_mNext = t0; }
    while (g_mPlaying && !g_mFading && g_mNext < t1) {
        musicStep((float)std::max(0.0, g_mNext - t0));
        g_mStep++;
        float st = g_pc.step * (g_mStep % 2 ? 1 + g_pc.swing : 1 - g_pc.swing);
        g_mNext += st;
        if (g_mStep >= g_pc.bars * 16) {  // the piece is done: a gap (the title and the ending carry on soon)
            g_mPlaying = false;
            bool loop = g_pc.mood == MUS_TITLE || g_pc.mood == MUS_ENDING;
            g_mGapUntil = g_mNext + (loop ? 4.0 + frand() * 3 : 70.0 + frand() * 150);
        }
    }
    g_mClock = t1;
}

void mix(int16_t* out, int frames) {
    // take what the game sent
    EnterCriticalSection(&g_cs);
    g_amb = g_ambShared;
    float vol = g_volShared;
    for (int i = 0; i < g_ncmd; i++) startVoice(g_cmds[i].snd, g_cmds[i].vol, g_cmds[i].pitch, g_cmds[i].pan, g_cmds[i].delay);
    g_ncmd = 0;
    g_work = g_workShared;
    g_mWant = g_mWantShared;
    for (int i = 0; i < g_nStingShared && g_nSting < 4; i++) g_stingQ[g_nSting++] = g_stingShared[i];
    g_nStingShared = 0;
    LeaveCriticalSection(&g_cs);
    // fade the beds toward the new ambience (about a second)
    float k = std::min(1.0f, frames / (float)SR * 1.2f);
    float* c = &g_cur.wind; const float* a = &g_amb.wind;
    for (size_t i = 0; i < sizeof(Ambience) / sizeof(float); i++) c[i] += (a[i] - c[i]) * k;
    float dt = frames / (float)SR;
    for (int i = 0; i < WK_COUNT; i++) { g_workCur.lvl[i] += (g_work.lvl[i] - g_workCur.lvl[i]) * k; g_workCur.pan[i] += (g_work.pan[i] - g_workCur.pan[i]) * k; }
    if (g_work.engine != ENG_NONE) g_engKind = g_work.engine;
    g_engLvl += ((g_work.engine != ENG_NONE ? 1.0f : 0.0f) - g_engLvl) * std::min(1.0f, dt * 3);
    g_engLoad += (g_work.load - g_engLoad) * std::min(1.0f, dt * 1.5f);
    if (g_engLvl < 0.002f) g_engKind = ENG_NONE;
    musicBlock(dt);
    float mvol = g_musicVol;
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
        workSample(L, R);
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
        // the music: its own bus, through the reverb (not muffled or echoed by the place)
        {
            float ml = 0, mr = 0;
            g_mGain += (g_mTarget - g_mGain) * (1.0f / (1.2f * SR));
            for (auto& n : g_mn) {
                if (!n.on) continue;
                if (n.delay > 0) { n.delay -= 1.0f / SR; continue; }
                float o = noteSample(n) * n.vol;
                n.t += 1.0f / SR;
                if (n.t >= n.life) n.on = false;
                float pl, pr; panGains(n.pan, pl, pr);
                ml += o * pl; mr += o * pr;
            }
            float in = (ml + mr) * 0.03f, wl = 0, wr = 0;
            for (int i = 0; i < 4; i++) { wl += g_cL[i].run(in, 0.84f, 0.25f); wr += g_cR[i].run(in, 0.84f, 0.25f); }
            for (int i = 0; i < 2; i++) { wl = g_aL[i].run(wl); wr = g_aR[i].run(wr); }
            float mg = g_mGain * mvol * 0.75f;
            L += (ml + wl * 0.9f) * mg; R += (mr + wr * 0.9f) * mg;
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
    reverbInit();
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
    case SND_SPLASH: return TRN("Splash");
    case SND_HIT: return TRN("Hit");
    case SND_HURT: return TRN("You are hurt");
    case SND_MOB_DIE: return TRN("Creature dies");
    case SND_THUNDER: return TRN("Distant thunder");
    case SND_THUNDER_NEAR: return TRN("Thunder");
    case SND_BREAK: return TRN("Block breaks");
    case SND_PLACE: return TRN("Block placed");
    case SND_CALL_LOW: return TRN("Animal lows");
    case SND_CALL_BLEAT: return TRN("Animal bleats");
    case SND_CALL_HOWL: return TRN("Howling");
    case SND_CALL_ROAR: return TRN("Roar");
    case SND_CALL_GRUNT: return TRN("Grunting");
    case SND_CALL_SQUEAK: return TRN("Squeaking");
    case SND_CALL_BIRD: return TRN("Bird calls");
    case SND_CALL_CAW: return TRN("Crow caws");
    case SND_CALL_HOOT: return TRN("Owl hoots");
    case SND_CALL_CROAK: return TRN("Croaking");
    case SND_CALL_HISS: return TRN("Hissing");
    case SND_CALL_BUZZ: return TRN("Buzzing");
    case SND_CALL_CHIRP: return TRN("Chirping");
    case SND_CALL_WHALE: return TRN("Whale song");
    case SND_CRAFT: return TRN("Crafting");
    case SND_CHIME: return TRN("Chime");
    case SND_TOOL_BREAK: return TRN("Tool breaks");
    case SND_EAT: return TRN("Eating");
    case SND_DRINK: return TRN("Drinking");
    case SND_BOW: return TRN("Bowstring");
    case SND_ANVIL: return TRN("Anvil rings");
    case SND_FIRE_LIGHT: return TRN("Fire catches");
    case SND_FIRE_OUT: return TRN("Fire hisses out");
    case SND_STATION_DONE: return TRN("Station finished");
    case SND_STEAM: return TRN("Steam hisses");
    case SND_DOOR: return TRN("Door");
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
            {a.rain, TRN("Rain")}, {a.roof, TRN("Rain on the roof")}, {a.gust > 0.5f ? a.wind : 0, TRN("Wind howls")}, {a.surf, TRN("Waves")},
            {a.stream, TRN("Running water")}, {a.cave, TRN("Dripping water")}, {a.lava, TRN("Lava rumbles")}, {a.birds, TRN("Birdsong")},
            {a.crickets, TRN("Crickets")}, {a.cicadas, TRN("Cicadas")}, {a.frogs, TRN("Frogs croak")}, {a.owls, TRN("Owls hoot")}};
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

// ---------------- (audio pass) the work around, music, stings ----------------
void sndWork(const WorkScene& w) {
    if (g_subtitles) {
        static const char* const CAP[WK_COUNT] = {TRN("Fire crackles"), TRN("Furnace roars"), TRN("Machinery clatters"), TRN("Electric hum"), TRN("Steam engine chuffs")};
        for (int i = 0; i < WK_COUNT; i++) if (w.lvl[i] > 0.3f) caption(CAP[i], w.pan[i], 1.2f);
        if (w.engine != ENG_NONE && w.load > 0.1f) caption(TRN("Engine"), 0, 1.2f);
    }
    if (!g_run) return;
    EnterCriticalSection(&g_cs);
    g_workShared = w;
    for (float& v : g_workShared.lvl) v *= g_ambVol;
    LeaveCriticalSection(&g_cs);
}
void sndMusic(int mood) {
    if (!g_run) return;
    EnterCriticalSection(&g_cs);
    g_mWantShared = mood;
    LeaveCriticalSection(&g_cs);
}
void sndSting(int s) {
    if (!g_run) return;
    EnterCriticalSection(&g_cs);
    if (g_nStingShared < 4) g_stingShared[g_nStingShared++] = s;
    LeaveCriticalSection(&g_cs);
}
